#include "Encounters/DBGameMode.h"
#include "Encounters/DBOutlaws.h"
#include "Encounters/DBPatrols.h"
#include "Encounters/DBTitans.h"

#include "DBAssets.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "World/DBWorld.h"
#include "Engine/World.h"
#include "Effects/DBBladeImpact.h"
#if !UE_BUILD_SHIPPING
#include "UnrealClient.h"
#endif

using namespace dblade;

bool ADBGameMode::WouldNotice(const ADBMonster* Monster, bool bLamplit) const
{
	if (IsTitan(Monster->Rules.Kind))
		return FVector::DistSquared2D(Monster->GetActorLocation(), Hero->GetActorLocation()) < FMath::Square(Monster->Rules.Data().NoticeRange * 100.);
	// The great ones share their ground with nobody.
	if (World->bFrontier && World->InArena(Hero->GetActorLocation())) return false;
	if (Monster->HordeSite!=INDEX_NONE)
	{
		// People keep a better watch than beasts, and see a light in the dark.
		const bool Post=DBOutlaws::Garrison(DBPatrols::PackOf(Monster->Rank));
		const double Watch=DBOutlaws::IsBand(DBPatrols::PackOf(Monster->Rank)) ? (bNight && !bLamplit ? 1090. : 1500.) : 1090.;
		// Query the current states, since earlier members can move during this tick.
		for (int32 Index : RankMembers.FindChecked(FIntPoint(Monster->HordeSite, Monster->Rank)))
		{
			const ADBMonster* Mate = Monsters[Index];
			if (!Mate->Alive()) continue;
			if (Post)
			{
				// Everyone sees for himself, not through the stakes, and a shout carries fourteen metres.
				if (Mate == Monster ? FVector::DistSquared2D(Mate->GetActorLocation(),Hero->GetActorLocation())<FMath::Square(Watch) && !AttackBlocked(Mate->Chest(),Hero->Chest())
					: Mate->Rules.InFight() && FVector::DistSquared2D(Mate->GetActorLocation(),Monster->GetActorLocation())<FMath::Square(1400.)) return true;
				continue;
			}
			if (Mate->Rules.InFight() || FVector::DistSquared2D(Mate->GetActorLocation(),Hero->GetActorLocation())<FMath::Square(Watch))
				return true;
		}
		return false;
	}
	// Whoever rests in lamplight is left alone beyond seven metres. Noticing them from further off would
	// only send the creature home again at once, growling several times a second.
	if (LamplitFrames > 5 * TicksPerSecond && FVector::DistSquared2D(Monster->GetActorLocation(), Hero->GetActorLocation()) > FMath::Square(700.)) return false;
	float Range = Monster->Rules.Data().NoticeRange * (1.f + 0.03f * (Monster->Rules.Level - Hero->Record.Level));
	if (bNight) Range *= bLamplit || Hero->Rules.State == HeroState::Attacking ? 1.2f : 0.7f;
	return FVector::Dist2D(Monster->GetActorLocation(), Hero->GetActorLocation()) < Range * 100.f;
}

bool ADBGameMode::RedGlintNear() const
{
	for (const ADBMonster* Monster : Monsters)
	{
		if (Monster->GlintLeft > 0.f && !Monster->bGlintWardable) return true;
	}
	return false;
}

ADBMonster* ADBGameMode::WorstEnemy() const
{
	ADBMonster* Worst = nullptr;
	for (ADBMonster* Monster : Monsters)
	{
		if (Monster->DamageDealt > 0.f && (!Worst || Monster->DamageDealt > Worst->DamageDealt)) Worst = Monster;
	}
	return Worst;
}

void ADBGameMode::BeginEncounter()
{
	if (InFight()) return;
	Encounter = ResumedEncounter.IsValid() ? ResumedEncounter : FGuid::NewGuid();
	// A routine collection can consume an entire parry window. Give the
	// opening exchange up to 15 s, with at least 45 s between grace periods.
	const double Now=FPlatformTime::Seconds();
	if (GetWorld()->WorldType==EWorldType::Game && Now>=CombatGraceEnd+45.)
	{
		CombatGraceEnd=Now+15.;
		NextGraceCheck=Now;
	}
	ResumedEncounter.Invalidate();
	LastAttacker = nullptr;
	Rewards = FRewards();
	Snapshot = NewObject<UDBSnapshotSave>(this);
	Snapshot->Encounter = Encounter;
	Snapshot->Hero = Hero->Capture();
	Snapshot->bNight = bNight;
	if (ClockRuns()) { Snapshot->Hour = World->GetHour(); Snapshot->Day = World->GetDay(); }
	Snapshot->Outings = Outings;
	Snapshot->Monsters.Reserve(Monsters.Num());
	for (ADBMonster* Monster : Monsters)
	{
		Monster->DamageDealt = 0.f;
		Snapshot->Monsters.Add(Monster->Capture());
	}
	DBFiles::Write(Snapshot, Slot(TEXT("snapshot")), 1);
}

void ADBGameMode::EndEncounter()
{
	// The only place where anything won in a fight becomes permanent.
	Encounter.Invalidate();
	Snapshot = nullptr;
	DBFiles::Remove(Slot(TEXT("snapshot")));
	if (Rewards.Kills == 0 && Rewards.Forfeited == 0) return;

	const int32 Before = Hero->Record.Level;
	Hero->Record.Scales += Rewards.Scales;
	Hero->Record.Silk += Rewards.Silk;
	const int32 GoldEarned = Rewards.Kills * 8 + Rewards.Scales + Rewards.Silk + Rewards.Purse;
	const int32 CrystalsEarned = (Hero->Record.Kills + Rewards.Kills) / 3 - Hero->Record.Kills / 3;
	Hero->Record.Gold += GoldEarned;
	Hero->Record.Crystals += CrystalsEarned;
	Hero->Record.Kills += Rewards.Kills;
	Hero->AddExperience(Rewards.Experience);

	FString Text;
	if (Rewards.Kills > 0) Text = FString::Printf(TEXT("%d experience"), Rewards.Experience);
	if (GoldEarned > 0) Text += FString::Printf(TEXT(", %d gold"), GoldEarned);
	if (CrystalsEarned > 0) Text += FString::Printf(TEXT(", %d crystal%s"), CrystalsEarned, CrystalsEarned == 1 ? TEXT("") : TEXT("s"));
	if (Rewards.Scales > 0) Text += FString::Printf(TEXT(", %d %s"), Rewards.Scales, World->bFrontier ? TEXT("hunting materials") : TEXT("snake scales"));
	if (Rewards.Silk > 0) Text += FString::Printf(TEXT(", %d spider silk"), Rewards.Silk);
	if (Rewards.Forfeited > 0) Text += (Text.IsEmpty() ? TEXT("") : TEXT(". ")) + FString(TEXT("The creature that defeated you yields no trophies until you rest"));
	ADBHud::Notify(this, EDBPanel::Reward, Hero->Record.Level > Before ? FString::Printf(TEXT("Level %d"), Hero->Record.Level) : FString(TEXT("The trail is safer")), Text);
}

void ADBGameMode::OnKilled(ADBMonster* Monster)
{
	const bool Person = IsOutlaw(Monster->Rules.Kind);
	DBAssets::Play(this, Person ? TEXT("hurt3") : TEXT("growl2"), Monster->GetActorLocation(), 1.f, Person ? .86f : .7f);
	if (Profile->Forfeited.Contains(Monster->Id)) { ++Rewards.Forfeited; return; }
	// Rolled from the monster's own seed, so a retry gives the same result.
	Rng Random(static_cast<uint64>(Monster->Capture().Seed) ^ 0x10072ull);
	const Species Kind = Monster->Rules.Kind;
	// Centipedes and grubs sit among the spiders in the list, but spin no silk.
	const bool bSilk = Kind == Species::Weaver || Kind == Species::Bark || Kind == Species::Queen || Kind == Species::Moss || Kind == Species::Spinner;
	++Rewards.Kills;
	Rewards.Experience += FMath::RoundToInt(ExperienceForKill(ExperienceBase(Kind), Monster->Rules.Level, Hero->Record.Level, bNight));
	if (Person)
	{
		// Coins instead of trophies, and the strongbox when the last of a camp has fallen.
		Rewards.Purse += DBOutlaws::Purse(Kind, Monster->Rules.Level, Monster->Capture().Seed);
		const auto* Band = RankMembers.Find(FIntPoint(Monster->HordeSite, Monster->Rank));
		if (Band && Band->Num() >= 6 && !Band->ContainsByPredicate([this](int32 I) { return Monsters[I]->Alive(); }))
		{
			Rewards.Purse += 90;
			ADBHud::Notify(this, EDBPanel::Reward, TEXT("The camp is broken"), TEXT("Their strongbox is yours."));
		}
		return;
	}
	if (IsTitan(Kind))
	{
		Rewards.Purse += DBTitans::Hoard + 6 * Monster->Rules.Level;
		Rewards.Scales += 6;
		ADBHud::Notify(this, EDBPanel::Reward, FString::Printf(TEXT("%s slain"), UTF8_TO_TCHAR(Monster->Rules.Data().Name)), TEXT("Its hoard is yours. The place is quiet now."));
		return;
	}
	(bSilk ? Rewards.Silk : Rewards.Scales) += 1 + static_cast<int32>(Random.Unit() * 3.f);
}

void ADBGameMode::Strike(ADBMonster* Monster, float Damage, float Posture, int32 Hitstop, bool bEarnsFocus)
{
	BeginEncounter();
	const bool bWasBroken = Monster->Rules.State == MonsterState::Broken;
	const float Dealt = Monster->Rules.TakeHit(Damage, Posture);
	Monster->Flash();
	Monster->Freeze = FMath::Max(Monster->Freeze, Hitstop);
	if (bEarnsFocus)
	{
		Hero->Rules.LandedHit();
		Hero->Freeze = FMath::Max(Hero->Freeze, Hitstop);
		Hero->Kick(Hero->GetActorRightVector(), Hitstop >= 7 ? 0.8f : 0.2f);
	}
	ADBHud::Number(this, Monster->Chest(), Dealt, bWasBroken);
	DBAssets::Play(this, FString::Printf(TEXT("clash%d"), FMath::RandRange(1, 6)), Monster->Chest(), Hitstop >= 7 ? 1.f : 0.7f, Hitstop >= 7 ? 0.8f : 1.05f);
	// Turned aside: the ring of the steel says that this one got nowhere.
	if (Monster->Rules.ParryFrames == Monster::ParryDuration && Damage > 0.f) DBAssets::Play(this, TEXT("anvil"), Monster->Chest(), .8f, 1.25f);
	if (!bWasBroken && Monster->Rules.State == MonsterState::Broken) DBAssets::Play(this, TEXT("hurt2"), Monster->Chest(), 1.f, 0.6f);
	if (!Monster->Alive()) OnKilled(Monster);
}

float ADBGameMode::AttackReach(const FVector& From,const FVector& Direction,float Range) const
{
	const float Limit=Range*World->TrunkFraction(From,From+Direction*Range);
	FHitResult Wall;
	if(GetWorld()->LineTraceSingleByChannel(Wall,From,From+Direction*Limit,ECC_Visibility,FCollisionQueryParams(NAME_None,true,Hero)))
		return Wall.Distance;
	return Limit;
}

bool ADBGameMode::AttackBlocked(const FVector& From, const FVector& To) const
{
	return World->TrunkFraction(From,To)<1. || GetWorld()->LineTraceTestByChannel(From,To,ECC_Visibility,FCollisionQueryParams(NAME_None,true,Hero));
}

void ADBGameMode::ResolveHeroAttack(bool bRelease)
{
#if !UE_BUILD_SHIPPING
	static const bool bTraceContacts = FParse::Param(FCommandLine::Get(),TEXT("ContactTest"))
		&& FParse::Param(FCommandLine::Get(),TEXT("FrontierTest"));
	static int32 SwingSequence = 0;
	if (bTraceContacts && bRelease) ++SwingSequence;
#endif
	if (bRelease) { SwingHits.Reset(); ++BlowCount; }
	const MoveData& Move = GetMove(Hero->Rules.Current);
	if (Hero->Rules.Current == Move::Mend || Hero->Rules.Current == Move::DawnSurge)
	{
		DBAssets::Play(this, TEXT("heal"), Hero->Chest());
		return;
	}
	const bool Imbued=Hero->Rules.Current==Move::Crescent || Hero->Rules.Current==Move::LightLance ||
		(Hero->Rules.Held==dblade::Weapon::Sword && Hero->Rules.Current!=Move::Kick && Hero->Rules.Current!=Move::Palm);
	const auto& ElementStats=DBElementProfile(Imbued?Hero->Element:EDBElement::Arcane);
	const float Damage = Hero->Rules.OutgoingDamage()*ElementStats.Damage;
	const FVector Forward = Hero->GetActorForwardVector();
	if (bRelease) DBAssets::Play(this, FString::Printf(TEXT("swing%d"), FMath::RandRange(1, 6)), Hero->Chest(), 0.8f);

	if (Hero->Rules.Current == Move::Crescent)
	{
		if (AttackBlocked(Hero->Chest(),Hero->Chest()+Forward*170.f)) return;
		ADBWave* Wave = GetWorld()->SpawnActor<ADBWave>();
		Wave->Element=Hero->Element;
		Wave->Blow=BlowCount;
		Wave->Launch(Hero->Chest() + Forward * 90.f, Forward, Damage);
		Waves.Add(Wave);
		DBAssets::Play(this, TEXT("fire"), Hero->Chest(), 1.f, 1.3f);
		return;
	}

	const bool bBeam = Hero->Rules.Current == Move::LightLance;
	float Reach = Move.Range * 100.f;
	if (bBeam)
	{
		Hero->ShowDefence(true);
		Reach=AttackReach(Hero->Chest(),Forward,Reach);
		if(Reach>12.f)
		{
			auto* Beam=GetWorld()->SpawnActor<ADBWave>();
			Beam->Element=Hero->Element;
			Beam->CastLance(Hero->Chest(),Forward,Reach);
		}
		DBAssets::Play(this, TEXT("electric"), Hero->Chest());
	}
	if (World->bFrontier && Move.Damage > 0.f)
	{
		// The same arc and beam as for monsters, a little wider for the girth
		// of the animal. Hunting never starts an encounter.
		Hunted(World->StrikeWildlife([&](const FVector& Body, double Girth)
		{
			const FVector Offset = (Body - Hero->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
			const double Along = Offset | Forward, Across = (Offset - Forward * Along).Size();
			const bool bHit = bBeam ? Along > 0. && Along < Reach && Across < 70. + Girth
				: Offset.Size() < Move.Range * 100. + Girth && (Offset.GetSafeNormal() | Forward) > .35;
			return bHit && !AttackBlocked(Hero->Chest(), Body);
		}, Hero->GetActorLocation(), BlowCount, Move.Damage >= 30.f ? 2 : 1));
	}
	for (ADBMonster* Monster : Monsters)
	{
		if (!Monster->Alive()) continue;
		const FVector Offset = (Monster->GetActorLocation() - Hero->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
		const float Along = Offset | Forward, Across = (Offset - Forward * Along).Size();
		const bool bHit = bBeam ? Along > 0.f && Along < Reach && Across < 110.f
			: Offset.Size() < Move.Range * 100.f + (Monster->Rules.Kind == Species::Dragon ? 190.f : IsTitan(Monster->Rules.Kind) ? 105.f : 40.f) && (Offset.GetSafeNormal() | Forward) > 0.35f;
		if (!bHit || SwingHits.Contains(Monster->Id)) continue;
		if (AttackBlocked(Hero->Chest(),Monster->Chest())) continue;
		// A lunging enemy can enter the arc after release. A second contact
		// with the same target must not repeat damage, stagger or focus.
		SwingHits.Add(Monster->Id);
		if (!bBeam && Imbued)
			UDBBladeImpact::Burst(Monster, Hero, bNight);
#if !UE_BUILD_SHIPPING
		const float HealthBefore = Monster->Rules.Health;
#endif
		Strike(Monster, Damage, Move.Posture*ElementStats.Posture, Move.Hitstop, true);
#if !UE_BUILD_SHIPPING
		if (bTraceContacts && !bBeam)
		{
			UE_LOG(LogTemp, Display, TEXT("DBContact swing=%d target=%s move=%d frame=%d distance=%.2f facing=%.4f hp=%.2f->%.2f"),
				SwingSequence, *Monster->Id.ToString(EGuidFormats::Digits), int32(Hero->Rules.Current),
				Hero->Rules.Frame, Offset.Size(), Offset.GetSafeNormal() | Forward, HealthBefore, Monster->Rules.Health);
			// Capture the first live hit of each kind rather than guessing at hitstop timing.
			static TSet<FString> Captured;
			const FString Key=FString::Printf(TEXT("Contact%s%d"),bNight?TEXT("Night"):TEXT("Day"),int32(Hero->Rules.Current));
			if (!Captured.Contains(Key) && !FScreenshotRequest::IsScreenshotRequested())
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Test")/(Key+TEXT(".png")),true,false);
				Captured.Add(Key);
			}
		}
#endif
	}
}

void ADBGameMode::Hunted(const TArray<FDBQuarry>& Quarry)
{
	for (const FDBQuarry& Prey : Quarry)
	{
		DBAssets::Play(this, FString::Printf(TEXT("clash%d"), FMath::RandRange(1, 6)), Prey.At, .5f, .75f);
		if (Prey.Gold <= 0) continue;
		// During a fight the snapshot still owns the purse, so losing the
		// fight takes this back along with everything else.
		Hero->Record.Gold += Prey.Gold;
		ADBHud::Notify(this, EDBPanel::Reward, Prey.Name, FString::Printf(TEXT("+%d gold"), Prey.Gold));
	}
}

void ADBGameMode::StepWaves()
{
	for (int32 I = Waves.Num() - 1; I >= 0; --I)
	{
		ADBWave* Wave = Waves[I];
		const FVector Tip=Wave->GetActorLocation()+Wave->GetActorForwardVector()*80.f;
		if(AttackBlocked(Tip,Tip+Wave->Velocity))
		{
			Wave->Destroy();
			Waves.RemoveAt(I);
			continue;
		}
		Wave->SetActorLocation(Wave->GetActorLocation() + Wave->Velocity);
		for (ADBMonster* Monster : Monsters)
		{
			if (!Monster->Alive() || FVector::DistSquared2D(Monster->GetActorLocation(), Wave->GetActorLocation()) > 170. * 170.
				|| Wave->Struck.Contains(Monster->Id)) continue;
			const FVector Offset=Monster->GetActorLocation()-Wave->GetActorLocation();
			if((Offset|Wave->GetActorForwardVector())>80. ||
				AttackBlocked(Wave->GetActorLocation(),Monster->Chest())) continue;
			Wave->Struck.Add(Monster->Id);
			Strike(Monster, Wave->Damage, GetMove(Move::Crescent).Posture*DBElementProfile(Wave->Element).Posture, 3, false);
		}
		if (World->bFrontier)
			Hunted(World->StrikeWildlife([&](const FVector& Body, double Girth)
			{
				return FVector::DistSquared2D(Body, Wave->GetActorLocation()) < FMath::Square(130. + Girth)
					&& !AttackBlocked(Wave->GetActorLocation(), Body);
			}, Hero->GetActorLocation(), Wave->Blow, 2));
		if (--Wave->FramesLeft <= 0) { Wave->Destroy(); Waves.RemoveAt(I); }
	}
}
