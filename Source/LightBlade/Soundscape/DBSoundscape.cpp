#include "Soundscape/DBSoundscape.h"

#include "Soundscape/DBSoundList.h"
#include "DBAssets.h"
#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Player/DBHero.h"
#include "World/DBDeepwood.h"
#include "World/DBWorld.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

using namespace dblade;

namespace
{
	TAutoConsoleVariable<float> MusicVolume(TEXT("db.Sound.Music"), .62f, TEXT("Loudness of the score, 0 to 1."));
	TAutoConsoleVariable<float> WorldVolume(TEXT("db.Sound.World"), 1.f, TEXT("Loudness of places, weather and creatures at rest, 0 to 1."));
	TAutoConsoleVariable<float> EffectVolume(TEXT("db.Sound.Effects"), .9f, TEXT("Loudness of combat, magic and footsteps, 0 to 1."));
	TWeakObjectPtr<ADBSoundscape> Active;

	const TCHAR* Family(Species Kind)
	{
		switch (Kind)
		{
		case Species::Rootcoil: case Species::Drake: case Species::Croc: case Species::Toad: return TEXT("serpent");
		case Species::Weaver: case Species::Crawler: case Species::Bark: case Species::Centipede: case Species::Grub:
		case Species::Queen: case Species::Moss: case Species::Spinner: return TEXT("insect");
		case Species::Golem: case Species::Walker: case Species::Stag: case Species::Wendigo:
		case Species::Dragon: case Species::Stormwing: case Species::HornedDemon: return TEXT("giant");
		case Species::Reaper: case Species::Wraith: case Species::Ghoul: case Species::Graveyard: case Species::Sorcerer: return TEXT("undead");
		case Species::Knight: case Species::Reaver: case Species::Cutthroat: case Species::Axeman: case Species::Archer:
		case Species::Shieldman: case Species::Captain: case Species::Guard: return TEXT("knight");
		default: return TEXT("beast");
		}
	}
	/** Each creature keeps its own pitch, so a pack never sounds like one animal copied. */
	float Throat(const ADBMonster* Monster)
	{
		const float Own = .90f + .20f * (GetTypeHash(Monster->Id) % 1000) / 1000.f;
		switch (Monster->Rules.Kind)
		{
		case Species::Queen: return Own * .74f;
		case Species::Dragon: return .62f;
		case Species::Stormwing: return .74f;
		case Species::HornedDemon: return .80f;
		case Species::Golem: return Own * .84f;
		case Species::Wendigo: case Species::Reaper: return Own * .92f;
		case Species::Grub: case Species::Cat: case Species::Toad: return Own * 1.16f;
		default: return Own;
		}
	}
	const TCHAR* ElementName(EDBElement Element)
	{
		static const TCHAR* Names[] = { TEXT("arcane"), TEXT("lightning"), TEXT("fire"), TEXT("water"), TEXT("ice") };
		return Names[static_cast<uint8>(Element)];
	}
	// The terrain work adds weather and water. Compile, and fall silent, without them.
	template <typename T> float RainIn(const T& W)
	{
		if constexpr (requires { W.GetRain(); }) return W.GetRain(); else return 0.f;
	}
	template <typename T> float DepthAt(const T& W, const FVector& P)
	{
		if constexpr (requires { W.WaterDepth(P); }) return static_cast<float>(W.WaterDepth(P)); else return 0.f;
	}
	template <typename T> float FlashIn(const T& W)
	{
		if constexpr (requires { W.GetFlash(); }) return W.GetFlash(); else return -1.f; // no lightning in this build
	}
	/** Uneven waits. Mostly short of the mean, now and then far beyond it. */
	float Wait(float Least, float Mean) { return Least - Mean * FMath::Loge(FMath::FRandRange(.03f, 1.f)); }
}

ADBSoundscape::ADBSoundscape()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void ADBSoundscape::BeginPlay()
{
	Super::BeginPlay();
	Active = this;
	Game = GetWorld()->GetAuthGameMode<ADBGameMode>();
	bLog = FParse::Param(FCommandLine::Get(), TEXT("SoundLog"));
	auto Shape = [this](float Inner, float Falloff, float Quietest, float Muffle)
	{
		USoundAttenuation* A = NewObject<USoundAttenuation>(this);
		A->Attenuation.bAttenuate = true;
		A->Attenuation.bSpatialize = true;
		A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		A->Attenuation.AttenuationShapeExtents = FVector(Inner, 0., 0.);
		A->Attenuation.FalloffDistance = Falloff;
		A->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		A->Attenuation.dBAttenuationAtMax = Quietest;
		A->Attenuation.bAttenuateWithLPF = true;
		A->Attenuation.LPFRadiusMin = Inner;
		A->Attenuation.LPFRadiusMax = Falloff;
		A->Attenuation.LPFFrequencyAtMax = Muffle;
		return A;
	};
	Close = Shape(420.f, 5200.f, -42.f, 1800.f);
	Distant = Shape(2600.f, 15000.f, -30.f, 1400.f);

	TArray<FSoftObjectPath> Paths;
	int32 Missing = 0;
	for (const auto& Entry : DBSoundList::All) for (int32 I = 1; I <= FMath::Max(1, Entry.Count); ++I)
	{
		const FString Name = Entry.Count ? FString::Printf(TEXT("%s_%d"), Entry.Name, I) : FString(Entry.Name);
		Paths.Emplace(FString::Printf(TEXT("/Game/LightBlade/Sound/%s.%s"), *Name, *Name));
	}
	Loaded = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
	if (!Find(TEXT("amb_deep_night"))) ++Missing;
	Say(FString::Printf(TEXT("ready, imported=%d"), int32(Missing == 0)));
}

void ADBSoundscape::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto& Pair : Beds) if (UAudioComponent* Voice = Pair.Value.Voice.Get()) Voice->Stop();
	if (UAudioComponent* Voice = Score.Get()) Voice->Stop();
	if (Active.Get() == this) Active.Reset();
	Loaded.Reset();
	Super::EndPlay(Reason);
}

void ADBSoundscape::Say(const FString& Text) const
{
	if (bLog) UE_LOG(LogTemp, Display, TEXT("DBSound %.1f %s"), Clock, *Text);
}

USoundBase* ADBSoundscape::Find(const FString& Name) const { return DBAssets::Find<USoundBase>(TEXT("Sound/") + Name); }

/** One of the takes, never the same one twice running. */
FString ADBSoundscape::Pick(const TCHAR* Name)
{
	const int32 Count = DBSoundList::Takes(Name);
	if (Count <= 0) return Name;
	int32& Was = Last.FindOrAdd(Name);
	int32 Next = FMath::RandRange(1, Count);
	if (Next == Was && Count > 1) Next = Next % Count + 1;
	Was = Next;
	return FString::Printf(TEXT("%s_%d"), Name, Next);
}

void ADBSoundscape::Shot(const TCHAR* Name, const FVector& At, float Volume, float Pitch, bool Far)
{
	const FString Take = Pick(Name);
	Say(FString::Printf(TEXT("shot %s %.2f at %.0f"), *Take, Volume, Game && Game->Hero ? FVector::Dist(At, Game->Hero->GetActorLocation()) : 0.));
	if (USoundBase* Sound = Find(Take))
		UGameplayStatics::PlaySoundAtLocation(this, Sound, At, FRotator::ZeroRotator, Volume, Pitch * FMath::FRandRange(.965f, 1.035f), 0.f, Far ? Distant : Close);
}

void ADBSoundscape::Flat(const TCHAR* Name, float Volume)
{
	Say(FString::Printf(TEXT("flat %s"), Name));
	if (USoundBase* Sound = Find(Name)) UGameplayStatics::PlaySound2D(this, Sound, Volume);
}

FVector ADBSoundscape::Around(double Near, double Far, bool Behind) const
{
	double Turn = FMath::FRandRange(0., 360.);
	if (Behind) Turn = Game->Hero->CameraYaw + 180. + FMath::FRandRange(-65., 65.);
	return Game->Hero->GetActorLocation() + FRotator(0., Turn, 0.).Vector() * FMath::FRandRange(Near, Far) + FVector(0., 0., 80.);
}

const ADBMonster* ADBSoundscape::Nearest(const FVector& At, double Reach) const
{
	const ADBMonster* Best = nullptr;
	double Least = FMath::Square(Reach);
	for (const ADBMonster* Monster : Game->Monsters)
	{
		const double D = Monster ? FVector::DistSquared2D(Monster->GetActorLocation(), At) : Least;
		if (D < Least) { Least = D; Best = Monster; }
	}
	return Best;
}

void ADBSoundscape::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game || !Game->Hero || !Game->World) return;
	Clock += DeltaSeconds;
	if ((NextLook -= DeltaSeconds) <= 0.f) { NextLook = .2f; Look(); }
	Moments();
	Feet(DeltaSeconds);
	Creatures(DeltaSeconds);
	Frights(DeltaSeconds);
	Daily(DeltaSeconds);
	MixBeds(DeltaSeconds);
	PlayScore(DeltaSeconds);
}

// ---------------------------------------------------------------- Where are we?

void ADBSoundscape::Look()
{
	const FVector P = Game->Hero->GetActorLocation();
	const ADBWorld& World = *Game->World;
	FPlace Now;
	Now.Night = Game->bNight;
	Now.Fight = Game->InFight();
	Now.Town = Game->Safe();
	Now.Rain = RainIn(World);
	if (World.bFrontier)
	{
		Now.Name = World.Region(P);
		Now.Deep = static_cast<float>(DBDeepwood::Depth(P));
		auto Has = [&Now](const TCHAR* Part) { return Now.Name.Contains(Part); };
		Now.Snow = P.Z > 32000. || Has(TEXT("Frost")) || Has(TEXT("Snow"));
		Now.Wood = !Now.Snow && (Now.Deep > .08f || Has(TEXT("wood")) || Has(TEXT("Whisper")) || Has(TEXT("pine")));
		Now.Moor = !Now.Snow && !Now.Wood && (P.Z > 15000. || Has(TEXT("Moor")) || Has(TEXT("Blight")) || Has(TEXT("Ruin")) || Has(TEXT("Reaper")));
		for (int32 I = 0; I < 10; ++I)
		{
			const double Reach = I < 1 ? 0. : I < 5 ? 700. : 1700.;
			FVector Spot = P + FRotator(0., I * 90. + (I >= 5 ? 45. : 0.), 0.).Vector() * Reach;
			if (I > 0) Spot.Z = World.Elevation(Spot.X, Spot.Y); // the bed there, not the height of this bank
			if (DepthAt(World, Spot) > 12.f) Now.Water = FMath::Max(Now.Water, I < 1 ? 1.f : I < 5 ? .7f : .32f);
		}
	}
	else
	{
		const auto Zone = DBPath::ZoneAt(P.X);
		Now.Name = DBPath::ZoneName(Zone);
		Now.Wood = Zone == DBPath::EZone::Trail || Zone == DBPath::EZone::Forest;
		Now.Deep = Zone == DBPath::EZone::Forest ? .6f : 0.f;
	}
	Now.Dark = !Now.Town && (Now.Night || Now.Deep > .45f);
	if (!bStarted || Now.Town != Place.Town || Now.Wood != Place.Wood || Now.Night != Place.Night || Now.Dark != Place.Dark || Now.Snow != Place.Snow || Now.Moor != Place.Moor || Now.Name != Place.Name)
		Say(FString::Printf(TEXT("place '%s' town=%d night=%d wood=%d deep=%.2f moor=%d snow=%d dark=%d rain=%.2f water=%.2f"), *Now.Name,
			int32(Now.Town), int32(Now.Night), int32(Now.Wood), Now.Deep, int32(Now.Moor), int32(Now.Snow), int32(Now.Dark), Now.Rain, Now.Water));
	if (bStarted && Now.Name != Place.Name && !Visited.Contains(Now.Name) && Clock > 20. && !Now.Fight && !Now.Night && Now.Deep < .3f)
	{
		Flat(TEXT("sting_found"), .7f * MusicVolume.GetValueOnGameThread());
		Rest = FMath::Max(Rest, 9.f);
	}
	Visited.Add(Now.Name);
	Place = Now;
}

// ---------------------------------------------------------------- Air

void ADBSoundscape::MixBeds(float DeltaSeconds)
{
	// The wood goes quiet at once when a creature lies near, and takes its time to trust again.
	const float Threat = Place.Dark && !Place.Fight ? 1.f - FMath::SmoothStep(2600.f, 4400.f, Lurk) : 0.f;
	Hush = FMath::FInterpConstantTo(Hush, Threat, DeltaSeconds, Threat > Hush ? 1.3f : .13f);
	for (auto& Pair : Beds) Pair.Value.Want = 0.f;
	auto Want = [this](const TCHAR* Name, float Volume) { Beds.FindOrAdd(Name).Want = Volume; };
	const float Air = 1.f - .90f * Hush, Dry = 1.f - .65f * Place.Rain;
	const float Core = FMath::SmoothStep(.35f, .75f, Place.Deep);
	if (Place.Town) Want(Place.Night ? TEXT("amb_town_night") : TEXT("amb_town_day"), .9f * Dry);
	else if (Place.Snow) Want(TEXT("amb_snow"), Air);
	else if (Place.Wood)
	{
		Want(Place.Night ? TEXT("amb_deep_night") : TEXT("amb_deep_day"), Core * (1.f - .82f * Hush));
		Want(Place.Night ? TEXT("amb_wood_night") : TEXT("amb_wood_day"), (1.f - .88f * Core) * Air * Dry);
	}
	else if (Place.Moor) Want(TEXT("amb_moor"), Air);
	else Want(Place.Night ? TEXT("amb_meadow_night") : TEXT("amb_meadow_day"), Air * Dry);
	if (Place.Rain > .03f) Want(Place.Wood ? TEXT("amb_rain_leaves") : TEXT("amb_rain"), FMath::Sqrt(Place.Rain) * (Place.Wood ? .9f : 1.f));
	if (Place.Water > 0.f) Want(TEXT("amb_river"), .45f * Place.Water);
	const float Fire = 1.f - FMath::Clamp(float(FVector::Dist(Game->Hero->GetActorLocation(), Game->World->Hearth())) / 1500.f, 0.f, 1.f);
	if (Fire > 0.f) Want(TEXT("amb_fire"), .55f * Fire * Fire);
	// Your own heart, and a sound under hearing, once something is truly close or you are nearly dead.
	const float Hurt = Game->Hero->Rules.State == HeroState::Dead ? 0.f : 1.f - FMath::SmoothStep(.12f, .34f, Game->Hero->Rules.Health / FMath::Max(1.f, Game->Hero->Rules.MaxHealth));
	const float Near = Place.Dark && !Place.Fight ? 1.f - FMath::SmoothStep(1300.f, 2700.f, Lurk) : 0.f;
	if (Near > 0.f) Want(TEXT("dread_near"), .5f * Near);
	if (FMath::Max(Hurt, Near * Near) > .02f) Want(TEXT("dread_heart"), .75f * FMath::Max(Hurt, .8f * Near * Near));

	const float Master = WorldVolume.GetValueOnGameThread();
	for (auto& Pair : Beds)
	{
		FBed& Bed = Pair.Value;
		const bool Quick = Hush > .02f || Pair.Key.StartsWith(TEXT("dread"));
		const float Was = Bed.Now;
		Bed.Now = FMath::FInterpConstantTo(Bed.Now, Bed.Want, DeltaSeconds, Quick ? .9f : .28f);
		if (Was <= .004f && Bed.Now > .004f)
		{
			Say(FString::Printf(TEXT("bed+ %s"), *Pair.Key));
			// Start anywhere in the loop, so an arrival never sounds like the last one.
			if (USoundBase* Sound = Find(Pair.Key))
				Bed.Voice = UGameplayStatics::SpawnSound2D(this, Sound, Bed.Now * Master, 1.f, Pair.Key.StartsWith(TEXT("dread_heart")) ? 0.f : FMath::FRandRange(0.f, 25.f), nullptr, false, false);
		}
		UAudioComponent* Voice = Bed.Voice.Get();
		if (Was > .004f && Bed.Now <= .004f)
		{
			Say(FString::Printf(TEXT("bed- %s"), *Pair.Key));
			if (Voice) { Voice->Stop(); Voice->DestroyComponent(); }
			Bed.Voice.Reset();
		}
		else if (Voice)
		{
			Voice->SetVolumeMultiplier(FMath::Max(.001f, Bed.Now * Master));
			if (Pair.Key == TEXT("dread_heart")) Voice->SetPitchMultiplier(1.f + .35f * FMath::Max(Hurt, Near));
		}
	}
}

// ---------------------------------------------------------------- Score

void ADBSoundscape::PlayScore(float DeltaSeconds)
{
	const bool Dead = Game->Hero->Rules.State == HeroState::Dead;
	FString Want;
	float Length = 0.f, Pause = 0.f, Volume = 1.f;
	if (Dead) Want.Reset();
	else if (Place.Fight) { Want = Place.Dark ? TEXT("mus_battle_dark") : TEXT("mus_battle"); Length = 1.e6f; }
	else if (Place.Town) { Want = Place.Night ? TEXT("mus_town_night") : TEXT("mus_town_day"); Length = 135.f; Pause = 22.f; Volume = .8f; }
	else if (Place.Deep > .40f) { Want = Place.Night ? TEXT("mus_deep_night") : TEXT("mus_deep_day"); Length = 105.f; Pause = Place.Night ? 95.f : 70.f; Volume = .75f; }
	else if (Place.Snow || Place.Moor) { Want = Place.Night ? TEXT("mus_field_night") : TEXT("mus_high"); Length = 112.f; Pause = 60.f; }
	else if (Place.Night) { Want = TEXT("mus_field_night"); Length = 88.f; Pause = 85.f; Volume = .85f; }
	else if (Place.Wood) { Want = TEXT("mus_wood_day"); Length = 80.f; Pause = 50.f; }
	else { Want = TEXT("mus_meadow_day"); Length = 108.f; Pause = 45.f; }
	// Nothing plays over the hush.
	if (Hush > .35f && !Place.Fight) Want.Reset();

	TrackLeft -= DeltaSeconds;
	const bool Over = !Track.IsEmpty() && TrackLeft <= 0.f;
	if (!Track.IsEmpty() && (Track != Want || Over))
	{
		const bool WasFight = Track.StartsWith(TEXT("mus_battle"));
		Say(FString::Printf(TEXT("music- %s"), *Track));
		if (UAudioComponent* Voice = Score.Get()) Voice->FadeOut(Place.Fight ? .5f : Hush > .35f ? 1.4f : WasFight ? 2.5f : 5.f, 0.f);
		Score.Reset();
		Track.Reset();
		Rest = Place.Fight ? .05f : FMath::Max(Rest, Over ? Pause * FMath::FRandRange(.7f, 1.5f) : WasFight ? 14.f : Hush > .35f ? 25.f : 4.f);
	}
	if (Place.Fight && !Dead) Rest = FMath::Min(Rest, .05f);
	Rest -= DeltaSeconds;
	if (Track.IsEmpty() && !Want.IsEmpty() && Rest <= 0.f)
	{
		Track = Want;
		TrackLeft = Length;
		Say(FString::Printf(TEXT("music+ %s"), *Track));
		if (USoundBase* Sound = Find(Track))
			if (UAudioComponent* Voice = UGameplayStatics::SpawnSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, true))
			{
				Voice->FadeIn(Place.Fight ? .25f : 3.f, Volume * MusicVolume.GetValueOnGameThread());
				Score = Voice;
			}
	}
}

/** Things that happen once: a level, a dawn, a first blow, a won fight. */
void ADBSoundscape::Moments()
{
	const ADBHero& Hero = *Game->Hero;
	const bool Fight = Game->InFight();
	if (bStarted)
	{
		const float Music = MusicVolume.GetValueOnGameThread(), Hits = EffectVolume.GetValueOnGameThread();
		if (Hero.Record.Level > LevelWas) { Flat(TEXT("sting_level"), Music); Rest = FMath::Max(Rest, 9.f); }
		else if (bFightWas && !Fight && Hero.Record.Kills > KillsWas) { Flat(TEXT("sting_victory"), .8f * Music); Rest = FMath::Max(Rest, 12.f); }
		if (Game->bNight != bNightWas && !Fight)
		{
			Flat(Game->bNight ? TEXT("sting_dusk") : TEXT("sting_dawn"), .9f * Music);
			if (Place.Town) Shot(Game->bNight ? TEXT("tower_bell") : TEXT("rooster"), Around(2500., 4000.), .7f, 1.f, true);
			Rest = FMath::Max(Rest, 11.f);
		}
		if (Hero.Rules.ShieldFrames > 0 && ShieldWas == 0) Shot(TEXT("ward_up"), Hero.Chest(), Hits);
		if (Hero.Rules.ShieldImpact > ImpactWas) Shot(Hero.Rules.ShieldPoints > 0.f ? TEXT("ward_hit") : TEXT("ward_break"), Hero.Chest(), Hits);
		if (Hero.Rules.State == HeroState::Dodging && HeroWas != uint8(HeroState::Dodging)) Shot(TEXT("dodge"), Hero.GetActorLocation(), Hits);
	}
	LevelWas = Hero.Record.Level;
	if (!Fight || !bFightWas) KillsWas = Hero.Record.Kills;
	bNightWas = Game->bNight;
	bFightWas = Fight;
	ShieldWas = Hero.Rules.ShieldFrames;
	ImpactWas = Hero.Rules.ShieldImpact;
	HeroWas = uint8(Hero.Rules.State);
	bStarted = true;
}

void ADBSoundscape::Feet(float DeltaSeconds)
{
	const FVector P = Game->Hero->GetActorLocation();
	const double Moved = FVector::Dist2D(P, Before);
	Before = P;
	if (Moved > 250. || DeltaSeconds <= 0.f) { Stride = 0.f; Speed = 0.f; return; } // travelled or restored
	Speed = FMath::FInterpTo(Speed, float(Moved / DeltaSeconds), DeltaSeconds, 10.f);
	if (Speed < 25.f || Game->Hero->Rules.State == HeroState::Dodging) { Stride = FMath::Min(Stride, 40.f); return; }
	Stride += float(Moved);
	const float Pace = FMath::GetMappedRangeValueClamped(FVector2f(120.f, 720.f), FVector2f(74.f, 188.f), Speed);
	if (Stride < Pace) return;
	Stride = 0.f;
	const float Wet = DepthAt(*Game->World, P);
	const TCHAR* Ground = Wet > 6.f ? TEXT("step_water") : Place.Town ? TEXT("step_stone_b") : Place.Snow ? TEXT("step_snow")
		: Place.Wood ? TEXT("step_leaves") : Place.Moor ? TEXT("step_dirt_b") : TEXT("step_grass");
	// In the hush your own steps are the loudest thing in the wood.
	const float Loud = FMath::GetMappedRangeValueClamped(FVector2f(120.f, 720.f), FVector2f(.40f, .75f), Speed) * (1.f + .35f * Hush);
	Shot(Ground, P, Loud * EffectVolume.GetValueOnGameThread());
}

// ---------------------------------------------------------------- Creatures

void ADBSoundscape::Creatures(float DeltaSeconds)
{
	const FVector P = Game->Hero->GetActorLocation();
	Lurk = 1.e6f;
	NextTell -= DeltaSeconds;
	NextAlarm -= DeltaSeconds;
	const ADBMonster* Teller = nullptr;
	for (auto It = Voices.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
	for (const ADBMonster* Monster : Game->Monsters)
	{
		if (!Monster || !Monster->Alive()) continue;
		const float Gap = float(FVector::Dist2D(P, Monster->GetActorLocation()));
		if (Gap > 7000.f) continue;
		FVoice& Voice = Voices.FindOrAdd(Monster);
		Voice.Quiet -= DeltaSeconds;
		const MonsterState State = Monster->Rules.State;
		const bool Roused = Monster->Rules.InFight(), Was = Voice.State == 1;
		if (!Roused && State != MonsterState::Return && Gap < Lurk) { Lurk = Gap; Teller = Monster; }
		if (Roused && !Was && Gap < 5000.f && Voice.Quiet <= 0.f)
		{
			Shot(*FString::Printf(TEXT("%s_alert"), Family(Monster->Rules.Kind)), Monster->Chest(), 1.f, Throat(Monster), true);
			Voice.Quiet = 3.f;
			// Only the first sight of danger earns the brass, and not often.
			if (NextAlarm <= 0.f && Place.Dark && !Place.Town) { Flat(TEXT("sting_alert"), .85f * MusicVolume.GetValueOnGameThread()); NextAlarm = 75.f; }
		}
		Voice.State = Roused;
	}
	if (!Teller || Place.Fight || Place.Town || NextTell > 0.f) return;
	// The truth, told before anything is seen: a breath, a step or a snapped branch, from where it really is.
	if (Lurk < (Place.Dark ? 4200.f : 2600.f))
	{
		const FVector From = Teller->Chest();
		const float Loud = WorldVolume.GetValueOnGameThread(), Roll = FMath::FRand();
		if (Roll < .5f) Shot(*FString::Printf(TEXT("%s_idle"), Family(Teller->Rules.Kind)), From, .95f * Loud, Throat(Teller));
		else if (Roll < .78f) Shot(TEXT("twig"), From, Loud);
		else Shot(TEXT("near_breath"), From, Loud, .9f * Throat(Teller));
		NextTell = Wait(Place.Dark ? 5.f : 11.f, Place.Dark ? 6.f : 12.f);
	}
	else NextTell = 1.f;
}

// ---------------------------------------------------------------- The dark plays tricks

void ADBSoundscape::Frights(float DeltaSeconds)
{
	// Footsteps that are not yours stop just after you do.
	if (UAudioComponent* Voice = Follower.Get(); Voice && Speed < 30.f) { Voice->FadeOut(.45f, 0.f); Follower.Reset(); Say(TEXT("follower stops")); }
	NextNear -= DeltaSeconds;
	if (!Place.Dark || Place.Fight || Hush > .25f || Game->Hero->Rules.State == HeroState::Dead) { NextFright = FMath::Max(NextFright, 7.f); return; }
	if ((NextFright -= DeltaSeconds) > 0.f) return;

	const float Loud = WorldVolume.GetValueOnGameThread(), Deep = Place.Deep;
	const bool Trees = Place.Wood;
	// 0 to 5 far away, 6 to 9 close by. The close ones are rare, and only under trees.
	const float Odds[] = { Place.Night ? 1.3f : .15f, Place.Night ? .25f + .6f * Deep : .05f, .5f + .7f * Deep, Trees ? 1.4f : 0.f, .3f + .6f * Deep, Place.Night ? 1.1f : .3f,
		Trees && NextNear <= 0.f ? .9f : 0.f, Trees && NextNear <= 0.f && Speed > 150.f ? 1.1f : 0.f, NextNear <= 0.f ? .7f * Deep : 0.f, Trees && NextNear <= 0.f ? .35f * Deep : 0.f };
	float Sum = 0.f;
	for (int32 I = 0; I < 10; ++I) if (I != LastFright) Sum += Odds[I];
	float Roll = FMath::FRand() * Sum;
	int32 Chosen = 3;
	for (int32 I = 0; I < 10; ++I) if (I != LastFright && (Roll -= Odds[I]) <= 0.f) { Chosen = I; break; }
	LastFright = Chosen;
	const FVector Off = Around(4500., 11000.), Beside = Around(700., 1500., true);
	switch (Chosen)
	{
	case 0: Shot(TEXT("far_howl"), Off, .8f * Loud, 1.f, true); break;
	case 1: Shot(TEXT("far_shriek"), Off, .6f * Loud, FMath::FRandRange(.8f, 1.f), true); break;
	case 2: Shot(TEXT("far_growl"), Off, .8f * Loud, FMath::FRandRange(.8f, 1.05f), true); break;
	case 3: Shot(TEXT("creak"), Around(900., 3500.), .8f * Loud, FMath::FRandRange(.75f, 1.05f), true); break;
	case 4: Shot(TEXT("moan"), Off, .75f * Loud, 1.f, true); break;
	case 5: Shot(Place.Night ? TEXT("owl") : TEXT("crow"), Around(1800., 4500.), .6f * Loud, FMath::FRandRange(.85f, 1.f), true); break;
	case 6: Shot(TEXT("twig"), Beside, .9f * Loud); break;
	case 7:
	{
		const FString Take = Pick(TEXT("prowl"));
		Say(FString::Printf(TEXT("follower %s"), *Take));
		if (USoundBase* Sound = Find(Take)) Follower = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Beside, FRotator::ZeroRotator, .85f * Loud, 1.f, 0.f, Close);
		break;
	}
	case 8: Shot(TEXT("whisper"), Around(350., 800., true), .5f * Loud, FMath::FRandRange(.85f, 1.f)); break;
	default: Shot(TEXT("knock"), Around(2500., 4500.), .8f * Loud, 1.f, true); break;
	}
	if (Chosen >= 6) NextNear = Wait(80.f, 70.f);
	// Long quiet. Now and then an answer comes too soon, and that is worse.
	NextFright = FMath::FRand() < .16f ? FMath::FRandRange(1.8f, 4.5f) : Wait(FMath::Lerp(22.f, 13.f, Deep), FMath::Lerp(26.f, 17.f, Deep));
}

// ---------------------------------------------------------------- Ordinary life

void ADBSoundscape::Daily(float DeltaSeconds)
{
	const float Loud = WorldVolume.GetValueOnGameThread();
	// Thunder follows its lightning by a few seconds. Without a flash to follow, it keeps its own time.
	const float Flash = FlashIn(*Game->World);
	if (Flash > .25f && FlashWas <= .25f) NextThunder = FMath::FRandRange(2.f, 5.f);
	FlashWas = Flash;
	if ((Place.Rain > .55f || (Flash >= 0.f && NextThunder < 5.1f)) && (NextThunder -= DeltaSeconds) <= 0.f)
	{
		NextThunder = Flash >= 0.f && Place.Night ? 1.e5f : Wait(16.f, 30.f);
		Shot(TEXT("thunder"), Around(3000., 9000.) + FVector(0., 0., 2500.), .9f * Loud, FMath::FRandRange(.85f, 1.05f), true);
	}
	if (Hammer > 0 && (HammerIn -= DeltaSeconds) <= 0.f)
	{
		HammerIn = FMath::FRandRange(.62f, .78f);
		Shot(TEXT("smith"), Anvil, (Hammer % 3 ? .55f : .4f) * Loud, 1.f, true);
		--Hammer;
	}
	if (Place.Fight || Place.Dark || (NextDaily -= DeltaSeconds) > 0.f) return;
	if (Place.Town)
	{
		NextDaily = Place.Night ? Wait(9.f, 14.f) : Wait(2.5f, 4.5f);
		if (Place.Night) { Shot(FMath::FRand() < .4f ? TEXT("dog") : TEXT("owl"), Around(2500., 5000.), .4f * Loud, 1.f, true); return; }
		switch (FMath::RandRange(0, 8))
		{
		case 0: case 1: if (Hammer == 0) { Hammer = FMath::RandRange(4, 9); Anvil = Around(1800., 3600.); } break;
		case 2: case 3: Shot(TEXT("hen"), Around(700., 1800.), .5f * Loud); break;
		case 4: Shot(TEXT("dog"), Around(1500., 3800.), .5f * Loud, 1.f, true); break;
		case 5: Shot(TEXT("laugh"), Around(900., 2000.), .45f * Loud); break;
		case 6: Shot(FMath::RandBool() ? TEXT("horse") : TEXT("pig"), Around(1200., 2600.), .5f * Loud); break;
		case 7: Shot(TEXT("bird"), Around(800., 2000.) + FVector(0., 0., 500.), .5f * Loud); break;
		default: Shot(FMath::FRand() < .25f ? TEXT("tower_bell") : TEXT("rooster"), Around(2500., 4500.), .5f * Loud, 1.f, true); break;
		}
		return;
	}
	NextDaily = Wait(5.f, 9.f);
	if (Place.Rain > .3f) return;
	if (Place.Snow || Place.Moor) { NextDaily += 14.f; Shot(TEXT("crow"), Around(2500., 5500.), .5f * Loud, 1.f, true); return; }
	Shot(TEXT("bird"), Around(900., 2600.) + FVector(0., 0., 400.), .55f * Loud, FMath::FRandRange(.94f, 1.08f));
}

// ---------------------------------------------------------------- Combat's older cues

bool ADBSoundscape::Cue(const UObject* Context, const FString& Old, const FVector& At, float Volume, float Pitch)
{
	ADBSoundscape* Here = Active.Get();
	return Here && Here->Game && Here->Game->Hero && Context && Context->GetWorld() == Here->GetWorld() && Here->Translate(Old, At, Volume, Pitch);
}

bool ADBSoundscape::Translate(const FString& Old, const FVector& At, float Volume, float Pitch)
{
	if (!Find(TEXT("blade_hit_1")) && !bLog) return false; // not imported yet
	if (Volume <= 0.f) return true;
	const ADBHero& Hero = *Game->Hero;
	const float Loud = EffectVolume.GetValueOnGameThread();
	const FString Element = ElementName(Hero.Element);
	using dblade::Move; // Windows has a Move of its own
	const Move Now = Hero.Rules.Current;
	if (Old.StartsWith(TEXT("swing")))
	{
		const bool Heavy = Now == Move::Heavy || Now == Move::ChargedHeavy || Now == Move::Finisher;
		const bool Bare = Now == Move::Palm || Now == Move::Kick;
		if (Now != Move::Crescent && Now != Move::LightLance) Shot(Heavy ? TEXT("blade_heavy") : TEXT("blade_swing"), At, (Bare ? .45f : .85f) * Loud, Bare ? .8f : 1.f);
		return true;
	}
	if (Old == TEXT("clash3") && FMath::IsNearlyEqual(Pitch, 1.f)) { Shot(TEXT("block"), At, Loud); return true; }
	if (Old.StartsWith(TEXT("clash")))
	{
		const ADBMonster* Struck = Nearest(At, 130.);
		const FString Kind = Struck ? Family(Struck->Rules.Kind) : TEXT("beast");
		const bool Heavy = Pitch < .9f && Volume > .9f;
		Shot(Kind == TEXT("knight") ? TEXT("blade_plate") : Kind == TEXT("undead") ? TEXT("blade_bone") : TEXT("blade_hit"), At, Loud * FMath::Max(.7f, Volume));
		if (Heavy) Shot(TEXT("blade_heavyhit"), At, Loud);
		const bool Magic = Now == Move::Crescent || Now == Move::LightLance;
		if (Magic || Hero.Element != EDBElement::Arcane) Shot(*(TEXT("burst_") + Element), At, (Magic ? .9f : .5f) * Loud);
		if (Struck && Struck->Alive() && (Heavy || FMath::FRand() < .4f)) Shot(*(Kind + TEXT("_hurt")), At, .8f * Loud, Throat(Struck));
		return true;
	}
	if (Old == TEXT("anvil")) { Shot(Pitch < .8f ? TEXT("tower_bell") : TEXT("parry"), At, Loud); return true; }
	if (Old == TEXT("hurt1")) { Shot(TEXT("hero_hurt"), At, Loud); return true; }
	if (Old == TEXT("hurt3")) { Shot(TEXT("hero_death"), At, Loud); Flat(TEXT("sting_death"), MusicVolume.GetValueOnGameThread()); return true; }
	const bool Throaty = Old == TEXT("bug1") || Old == TEXT("bug2") || Old == TEXT("hiss") || Old == TEXT("growl2") || Old == TEXT("hurt2");
	if (Throaty)
	{
		if (Old == TEXT("hurt2") && FMath::IsNearlyEqual(Volume, 1.f)) { Shot(TEXT("stagger"), At, Loud); return true; }
		const ADBMonster* Speaker = Nearest(At, 130.);
		if (!Speaker) { Shot(TEXT("beast_alert"), At, .7f * Loud); return true; }
		const FString Kind = Family(Speaker->Rules.Kind);
		if (!Speaker->Alive()) { Shot(*(Kind + TEXT("_death")), At, Loud, Throat(Speaker)); return true; }
		if (Volume < 1.f) { Shot(*(Kind + TEXT("_attack")), At, Loud, Throat(Speaker)); return true; } // the glint: the last warning
		FVoice& Voice = Voices.FindOrAdd(Speaker);
		if (Voice.Quiet <= 0.f) { Shot(*(Kind + TEXT("_idle")), At, 1.1f * Loud, 1.08f * Throat(Speaker)); Voice.Quiet = 1.5f; }
		return true;
	}
	if (Old == TEXT("fire")) { if (Pitch > 1.1f) Shot(*(TEXT("cast_") + Element), At, Loud); else Shot(TEXT("burst_fire"), At, .6f * Loud); return true; }
	if (Old == TEXT("electric")) { Shot(*(TEXT("beam_") + Element), At, Loud); return true; }
	if (Old == TEXT("heal") && Pitch > 1.2f) return true; // the shield, which Moments answers
	if (Old == TEXT("heal"))
	{
		if (Now == Move::DawnSurge) Shot(TEXT("dawn_surge"), At, Loud);
		else
		{
			if (At.Z < Hero.Chest().Z - 60.) Shot(TEXT("drink"), At, Loud);
			Shot(TEXT("heal"), At, .8f * Volume * Loud, Pitch);
		}
		return true;
	}
	if (Old == TEXT("creak")) { Shot(TEXT("creak"), At, Volume * Loud, Pitch); return true; } // a house door
	if (Old == TEXT("wind") && Volume > .18f && Volume < .3f) { Shot(TEXT("prowl"), At, .8f * WorldVolume.GetValueOnGameThread()); return true; } // a shape crosses the moonlight
	if (Old == TEXT("wind") && Volume >= .3f) { Shot(TEXT("gust"), At, WorldVolume.GetValueOnGameThread(), 1.f, true); return true; } // the lamps go out
	// The forest's older growls: the frights above have taken their place.
	return Volume < .2f && (Old.StartsWith(TEXT("growl")) || Old == TEXT("wind"));
}
