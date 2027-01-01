#include "Encounters/DBGameMode.h"

#include "DBAssets.h"
#include "Soundscape/DBSoundscape.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "Player/DBPlayerController.h"
#include "World/DBWorld.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "HAL/PlatformMemory.h"
#include "UObject/GarbageCollection.h"
#include "Engine/StreamableManager.h"
#include "Kismet/GameplayStatics.h"

using namespace dblade;

ADBGameMode::ADBGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ADBPlayerController::StaticClass();
	HUDClass = ADBHud::StaticClass();
}

namespace
{
	TSharedPtr<FStreamableHandle> StreamGameplayAssets()
	{
		// Preload the small shared assets used by first encounters. Keep the
		// handle until shutdown so travel does not evict the next area's cues.
		TArray<FSoftObjectPath> Paths;
		auto Add=[&Paths](const TCHAR* Folder,const FString& Name)
		{
			Paths.Emplace(FString::Printf(TEXT("/Game/LightBlade/%s/%s.%s"),Folder,*Name,*Name));
		};
		// Load both coat materials and their shared mask before the first
		// wildlife group comes into range on the highland road.
		Add(TEXT("World"),TEXT("M_FieldFur"));
		Add(TEXT("World"),TEXT("M_FieldFleece"));
		for(const TCHAR* Clip:{TEXT("idle"),TEXT("walk"),TEXT("jog"),TEXT("sprint"),TEXT("guard"),
			TEXT("light1"),TEXT("light2"),TEXT("light3"),TEXT("heavy"),TEXT("palm"),TEXT("kick"),
			TEXT("crescent"),TEXT("cast"),TEXT("surge"),TEXT("ward"),TEXT("roll"),TEXT("hit"),TEXT("death")})
			Add(TEXT("Hero"),FString(TEXT("A_"))+Clip);
		for(const TCHAR* Cue:{TEXT("fire"),TEXT("electric"),TEXT("heal"),TEXT("growl2"),TEXT("anvil"),
			TEXT("hurt1"),TEXT("hurt2"),TEXT("hurt3"),TEXT("hiss"),TEXT("bug1"),TEXT("bug2")})
			Add(TEXT("Audio"),Cue);
		for(int I=1;I<=6;++I)
		{
			Add(TEXT("Audio"),FString::Printf(TEXT("swing%d"),I));
			Add(TEXT("Audio"),FString::Printf(TEXT("clash%d"),I));
		}
		return UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
	}
}

void ADBGameMode::BeginPlay()
{
	Super::BeginPlay();
	GameplayAssets=StreamGameplayAssets();
	World = GetWorld()->SpawnActor<ADBWorld>();
	World->Build();
	Hero = GetWorld()->SpawnActor<ADBHero>();
	Load();
	// The normal campaign and the art previews start in the green travelling
	// coat. Tests that compare both outfits can still switch with T.
	if(World->bFrontier && Hero->IsChampion() &&
		(FParse::Param(FCommandLine::Get(),TEXT("StartTraveller")) ||
		 FParse::Param(FCommandLine::Get(),TEXT("FieldPreview"))) &&
		FParse::Param(FCommandLine::Get(),TEXT("KaelenPreview")))
		Hero->ChangeAppearance();
	// Optional launch destination. Never interrupt a saved encounter.
	if(World->bFrontier && FParse::Param(FCommandLine::Get(),TEXT("HollowpineNight")) &&
		!ResumedEncounter.IsValid() && World->Stops.IsValidIndex(26))
	{
		if(!bNight)
		{
			Travel(0);
			Rest();
		}
		Travel(26);
		UE_LOG(LogTemp,Display,TEXT("Hollowpine night arrival: night=%d, in combat=%d"),int32(bNight),int32(InFight()));
	}
	else if(World->bFrontier && FParse::Param(FCommandLine::Get(),TEXT("ForestStart")) && !ResumedEncounter.IsValid())
		Travel(2);
	ResumeClock();
	GetWorld()->SpawnActor<ADBSoundscape>();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->Possess(Hero);
		// Consume this frame's releases before any fixed movement steps.
		AddTickPrerequisiteActor(Player);
	}
	if (World->bFrontier)
	{
		ADBHud::Notify(this, EDBPanel::Info, TEXT("The Frontier"), TEXT("Arrows move. Mouse looks. Hold Left Alt for the cursor. J tracks a hunt, M opens travel. Use 1-4 to fight, Tab to switch skills and B to rest in town."));
		return;
	}
	ADBHud::Notify(this, EDBPanel::Info, Outings == 0 ? TEXT("Welcome to Light Blade") : TEXT("Welcome back to Hearthhaven"),
		TEXT("Rest at the hearth, follow the lantern trail, and help keep the forest paths safe. The city is always a place to return to."));
}

FString ADBGameMode::Slot(const TCHAR* Name) const
{
	if (!World->bFrontier) return Name;
	if (FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) &&
		FParse::Param(FCommandLine::Get(),TEXT("PatrolTest"))) return FString(TEXT("test_patrol_"))+Name;
	// Interactive previews use ordinary mouse input and their own persistent
	// profile, separate from both automated test slots and campaign saves.
	if (FParse::Param(FCommandLine::Get(),TEXT("FieldPreview")) &&
		!FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")))
	{
		// The new encounter must never replace a player's existing preview save.
		if (FParse::Param(FCommandLine::Get(),TEXT("VillageRoads"))) return FString(TEXT("roads_preview_"))+Name;
		const bool bWolf=FParse::Param(FCommandLine::Get(),TEXT("WolfVI"));
		return FString(bWolf ? TEXT("diremaw_preview_") : TEXT("preview_"))+Name;
	}
	if (FParse::Param(FCommandLine::Get(),TEXT("HordeTest"))) return FString(TEXT("test_horde_"))+Name;
	if (FParse::Param(FCommandLine::Get(),TEXT("HauntTest"))) return FString(TEXT("test_haunts_"))+Name;
	if (FParse::Param(FCommandLine::Get(),TEXT("ControlsTest"))) return FString(TEXT("test_controls_"))+Name;
	const TCHAR* Prefix=FParse::Param(FCommandLine::Get(), TEXT("FrontierTest")) ? TEXT("test_frontier_") : TEXT("frontier_");
	return FString(Prefix)+Name;
}

bool ADBGameMode::ClockRuns() const
{
	// Scripted runs compare fixed light, so time stands still in them.
	static const bool Still=(FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) &&
		!FParse::Param(FCommandLine::Get(),TEXT("DayClock"))) || FParse::Param(FCommandLine::Get(),TEXT("StillClock"));
	return World->bFrontier && !Still;
}

void ADBGameMode::ResumeClock()
{
	// Older saves only know day or night.
	const bool Known=ClockRuns() && SavedHour>=0.f && SavedHour<24.f && DBDaylight::IsNight(SavedHour)==bNight;
	if(!ClockRuns())
	{
		World->SetNight(bNight);
		return;
	}
	World->SetDay(SavedDay);
	World->SetHour(Known ? SavedHour : bNight ? DBDaylight::Evening : DBDaylight::Morning);
}

bool ADBGameMode::Safe() const
{
	return World->bFrontier ? World->InTown(Hero->GetActorLocation()) : Hero->GetActorLocation().X < 1500.f;
}

void ADBGameMode::Travel(int32 Index)
{
	if (!World->Stops.IsValidIndex(Index) || InFight() || Hero->Rules.State==HeroState::Dead) return;
	const auto& Site=World->Stops[Index];
	Hero->Disengage();
	Hero->SetActorLocationAndRotation(Site.Position,FRotator(0,Site.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
	Hero->CameraYaw=Site.Yaw;
	Grace=3*TicksPerSecond;
	SaveCity();
	UE_LOG(LogTemp,Display,TEXT("Frontier arrived %s %s"),*Site.Label,*Hero->GetActorLocation().ToString());
}

void ADBGameMode::ResumeSnapshot(UDBSnapshotSave* Saved)
{
	Snapshot = Saved;
	if (const UDBWorldSave* City = DBFiles::Read<UDBWorldSave>(Slot(TEXT("world")), 3)) SaveCounter = City->Counter;
	if (Profile->LastExitEncounter == Saved->Encounter && Saved->WorstEnemy.IsValid()) Profile->Forfeited.AddUnique(Saved->WorstEnemy);
	Profile->LastExitEncounter = Saved->Encounter;
	DBFiles::Write(Profile, Slot(TEXT("profile")), 2);
	World->RecoverGuildHall(Saved->Hero.Location);
	Restore();
	ResumedEncounter = Saved->Encounter;
}

void ADBGameMode::Load()
{
	const bool bNewTest=World->bFrontier && FParse::Param(FCommandLine::Get(), TEXT("FrontierTest")) && FParse::Param(FCommandLine::Get(), TEXT("FreshFrontierTest"));
	if (bNewTest) DBFiles::Remove(Slot(TEXT("snapshot")));
	Profile = bNewTest ? nullptr : DBFiles::Read<UDBProfileSave>(Slot(TEXT("profile")), 2);
	if (!Profile) Profile = NewObject<UDBProfileSave>(this);

	// A fight was running when the game closed: go back to the moment before it.
	if (UDBSnapshotSave* Saved = bNewTest ? nullptr : DBFiles::Read<UDBSnapshotSave>(Slot(TEXT("snapshot")), 1))
	{
		ResumeSnapshot(Saved);
		return;
	}

	if (const UDBWorldSave* City = bNewTest ? nullptr : DBFiles::Read<UDBWorldSave>(Slot(TEXT("world")), 3))
	{
		bNight = City->bNight;
		SavedHour = City->Hour;
		SavedDay = City->Day;
		Outings = City->Outings;
		SaveCounter = City->Counter;
		FDBHeroRecord Loaded=City->Hero;
		World->RecoverGuildHall(Loaded.Location);
		Hero->Apply(Loaded);
		SetMonsters(City->Monsters);
		return;
	}

	FDBHeroRecord Fresh;
	const bool RoadPreview=World->bFrontier && World->Stops.IsValidIndex(22) &&
		FParse::Param(FCommandLine::Get(),TEXT("FieldPreview")) && FParse::Param(FCommandLine::Get(),TEXT("VillageRoads"));
	const int Start=RoadPreview ? 22 : 0;
	Fresh.Location = World->bFrontier ? World->Stops[Start].Position : FVector(-1900.f, -250.f, 0.f);
	if (World->bFrontier) Fresh.Yaw = World->Stops[Start].Yaw;
	Fresh.Health = dblade::Hero::MaxHealthAtLevel(Fresh.Level);
	Hero->Apply(Fresh);
	FillWilds();
	SaveCity();
}

bool ADBGameMode::SaveCity()
{
	UDBWorldSave* Save = NewObject<UDBWorldSave>(this);
	Save->Counter = SaveCounter+1;
	Save->Hero = Hero->Capture();
	Save->bNight = bNight;
	if (World->bFrontier && ClockRuns()) { Save->Hour = World->GetHour(); Save->Day = World->GetDay(); }
	Save->Outings = Outings;
	for (const ADBMonster* Monster : Monsters) Save->Monsters.Add(Monster->Capture());
	if (!DBFiles::Write(Save, Slot(TEXT("world")), 3))
	{
		ADBHud::Notify(this, EDBPanel::Danger, TEXT("Save failed"), TEXT("Your journey could not be saved. Check that the disk has space, then try again at the hearth."));
		return false;
	}
	SaveCounter=Save->Counter;
	return true;
}

// ---------------------------------------------------------------- Frame

void ADBGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hero || !World) return;

	Accumulator = FMath::Min(Accumulator + DeltaSeconds, 6.0 / TicksPerSecond);
	while (Accumulator >= 1.0 / TicksPerSecond)
	{
		Accumulator -= 1.0 / TicksPerSecond;
		Step();
	}
	const double Now=FPlatformTime::Seconds();
	if (InFight() && Now<CombatGraceEnd)
	{
		if (Now>=NextGraceCheck)
		{
			NextGraceCheck=Now+1.;
			if (FPlatformMemory::GetStats().AvailablePhysical < 1024ull*1024*1024)
				CombatGraceEnd=Now;
		}
		// Leave active collections and engine-forced purges alone.
		if (Now<CombatGraceEnd && !IsIncrementalPurgePending() && !IsIncrementalReachabilityAnalysisPending())
			GEngine->DelayGarbageCollection();
	}
	Hero->Animate(DeltaSeconds, *World);
	for (ADBMonster* Monster : Monsters)
	{
		const bool Far = World->bFrontier && FVector::DistSquared2D(Hero->GetActorLocation(), Monster->GetActorLocation()) > FMath::Square(8500.);
		if (Far) { if (!Monster->IsHidden()) Monster->SetActorHiddenInGame(true); continue; }
		if (Monster->IsHidden() && Monster->Alive()) Monster->SetActorHiddenInGame(false);
		Monster->Animate(DeltaSeconds, Hero->GetActorLocation());
	}

	const float X = Hero->GetActorLocation().X;
	if (World->bFrontier)
	{
		const FVector P=Hero->GetActorLocation();
		World->RefreshMeadow(P);
		if (World->NearbyCaravan(P)!=INDEX_NONE && !InFight())
		{
			if (auto* PC=GetWorld()->GetFirstPlayerController())
				if (const auto* Hud=Cast<ADBHud>(PC->GetHUD()); Hud && Hud->ActiveTab()==1)
					World->HailCaravan();
		}
		if(ClockRuns())
		{
			World->AdvanceClock(DeltaSeconds);
			if(bNight!=World->IsNight())
			{
				bNight=World->IsNight();
				if(!bNight) RenewWork(); // a new morning, as after a rest
				ADBHud::Notify(this, EDBPanel::Info, bNight ? TEXT("Dusk settles") : TEXT("The sun is up"),
					bNight ? TEXT("The lanterns are lit. Creatures press harder in the dark.") : TEXT("The lanterns are put out and the roads are quieter."));
			}
		}
		World->UpdateRoadTraffic(P, DeltaSeconds);
		if(Hero->Record.ParcelOrigin!=INDEX_NONE || Escort.Route!=INDEX_NONE)
			UpdateEscort(DeltaSeconds);
		World->UpdateWake(P, DeltaSeconds);
		TArray<FVector> Prowlers;
		for (const ADBMonster* Monster : Monsters)
			if (Monster->Alive() && FVector::DistSquared2D(P, Monster->GetActorLocation()) < FMath::Square(4500.))
				Prowlers.Add(Monster->GetActorLocation());
		World->SetProwlers(MoveTemp(Prowlers));
		World->UpdateDread(P, DeltaSeconds, ClockRuns());
		World->UpdateZone(P.Y>140000 ? 26000 : 0, DeltaSeconds);
		if(Hero->Record.bSurveyOpen) UpdateSurvey(DeltaSeconds);
	}
	else World->UpdateZone(X, DeltaSeconds);
	DeathFade = FMath::FInterpConstantTo(DeathFade, Hero->Rules.State == HeroState::Dead && DeadFrames > 90 ? 1.f : 0.f, DeltaSeconds, 1.6f);

	if (!World->bFrontier && !bWarnedThisOuting && X > -1200.f)
	{
		bWarnedThisOuting = true;
		DBAssets::Play(this, TEXT("anvil"), FVector(0.f, 0.f, 900.f), 1.5f, 0.5f);
		ADBHud::Warn(this, TEXT("Forest boundary ahead. Snakes and monsters hunt beyond the lanterns; keep an escape route to the light."));
	}
	else if (bWarnedThisOuting && X < -2000.f) bWarnedThisOuting = false;
}

void ADBGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hero && World && !InFight())
	{
		if (World->bFrontier || CityCanBeUsed()) SaveCity();
		else
		{
			// Leaving the game on the path: come back to the same spot. No enemy is named, so nothing is forfeited.
			BeginEncounter();
		}
	}
	GameplayAssets.Reset();
	Super::EndPlay(Reason);
}

void ADBGameMode::DBTestRestore(int32 Count)
{
	if (InFight()) return;
	auto Describe = [this]()
	{
		const FDBHeroRecord Me = Hero->Capture();
		FString Text = FString::Printf(TEXT("%s %.3f %.3f %.3f %.3f %d %d %d %d %d %d"), *Me.Location.ToString(), Me.Yaw, Me.Health, Me.Stamina, Me.Focus,
			Me.Level, Me.Experience, Me.Draughts, Me.Scales, Me.Silk, Me.Kills);
		for (const ADBMonster* Monster : Monsters)
		{
			const FDBMonsterRecord It = Monster->Capture();
			Text += FString::Printf(TEXT(" | %s %d %d %s %.3f %.3f %d"), *It.Id.ToString(), It.Species, It.Level, *It.Location.ToString(), It.Yaw, It.Health, It.bDead);
		}
		return Text;
	};
	const TArray<FGuid> Ledger = Profile->Forfeited;
	const int32 Deaths = Profile->Deaths;
	int32 Differences = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Before = Describe();
		BeginEncounter();
		ADBMonster* Foe = Monsters[I % Monsters.Num()];
		Hero->SetActorLocation(Foe->GetActorLocation() + FVector(200.f, 0.f, 0.f));
		Hero->Record.Draughts = 0;
		Hero->Record.Silk += 9;
		if (Foe->Alive()) Strike(Foe, FMath::FRandRange(5.f, 60.f), 20.f, 0, true);
		for (int32 Frame = 0; Frame < 90; ++Frame) Step();
		Hero->Rules.Health = 0.f;
		Restore();
		if (Describe() != Before) ++Differences;
	}
	Profile->Forfeited = Ledger;
	Profile->Deaths = Deaths;
	DBFiles::Write(Profile, Slot(TEXT("profile")), 2);
	DBFiles::Remove(Slot(TEXT("snapshot")));
	UE_LOG(LogTemp, Display, TEXT("DBTestRestore: %d fights, %d differences"), Count, Differences);
}
