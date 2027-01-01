#include "Encounters/DBGameMode.h"
#include "Encounters/DBOutlaws.h"
#include "Encounters/DBPatrols.h"

#include "DBAssets.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "World/DBWorld.h"
#include "Engine/World.h"

using namespace dblade;

namespace
{
	/** Warning cue and pitch for each kind of creature, from the sounds the game already has. */
	struct FVoice { const TCHAR* Warn; const TCHAR* Strike; float Pitch; };
	FVoice VoiceOf(Species Kind)
	{
		switch (Kind)
		{
		case Species::Weaver: case Species::Bark: case Species::Centipede: case Species::Grub:
		case Species::Queen: case Species::Moss: case Species::Spinner:
			return { TEXT("bug1"), TEXT("bug2"), Kind==Species::Queen ? .7f : Kind==Species::Moss || Kind==Species::Grub ? 1.3f : 1.f };
		case Species::Rootcoil: case Species::Croc: case Species::Crawler: case Species::Toad:
			return { TEXT("hiss"), TEXT("hiss"), Kind==Species::Croc ? .75f : 1.f };
		case Species::Wraith: case Species::Sorcerer:
			return { TEXT("hiss"), TEXT("hiss"), .55f };
		case Species::Reaver: case Species::Axeman: case Species::Archer: return { TEXT("hurt2"), TEXT("hurt1"), Kind==Species::Axeman ? .74f : .9f };
		case Species::Cutthroat: return { TEXT("hurt2"), TEXT("hurt1"), 1.04f };
		case Species::Shieldman: case Species::Captain: case Species::Guard: return { TEXT("hurt2"), TEXT("hurt2"), Kind==Species::Captain ? .6f : .7f };
		case Species::Knight: case Species::Reaper:
			return { TEXT("hurt2"), TEXT("hurt2"), .55f };
		case Species::Golem: case Species::Walker: return { TEXT("growl2"), TEXT("growl2"), .5f };
		case Species::Drake: case Species::Stag: case Species::Wendigo: return { TEXT("growl2"), TEXT("growl2"), .75f };
		case Species::Dragon: case Species::Stormwing: case Species::HornedDemon:
			return { TEXT("growl2"), TEXT("growl2"), Kind==Species::Dragon ? .40f : Kind==Species::Stormwing ? .50f : .58f };
		default: return { TEXT("growl2"), TEXT("growl2"), 1.1f };
		}
	}
}

void ADBGameMode::Step()
{
	++StepCount;
	if (Grace > 0) --Grace;
	if (Hero->Record.WardFrames > 0) --Hero->Record.WardFrames;
	StepPatrols();
	StepPacks();
	StepBands();
	StepMarch();
	StepTitans();

	// The snapshot is taken on the tick before anything becomes aware of the hero.
	if (!InFight() && Grace == 0 && Hero->Rules.State != HeroState::Dead && !Safe())
	{
		const bool bWasLamplit = bNight && World->InLamplight(Hero->GetActorLocation());
		for (const ADBMonster* Monster : Monsters)
		{
			if (Monster->Rules.State == MonsterState::Rest && WouldNotice(Monster, bWasLamplit)) { BeginEncounter(); break; }
		}
	}

	const HeroEvents Mine = Hero->Step(*World, InFight());
	// Whoever strikes gives up the peace. Mending wounds does not.
	if (Mine.ActiveStarted && Hero->Rules.Current != Move::Mend) Grace = 0;
	if (Mine.ActiveStarted || Mine.MeleeActive) ResolveHeroAttack(Mine.ActiveStarted);
	if (Mine.DefenceResolved)
	{
		const bool bPerfect = Mine.Result == Defence::PerfectWard;
		if (bPerfect || Mine.Result == Defence::HeldWard || Mine.Result == Defence::AutoBlock) Hero->ShowDefence(bPerfect);
		if (bPerfect)
		{
			Hero->Freeze = 8;
			if (LastAttacker && LastAttacker->Alive()) LastAttacker->Rules.TakeHit(0.f, 25.f);
		}
		if (Mine.DamageTaken > 0.f && LastAttacker) LastAttacker->DamageDealt += Mine.DamageTaken;
		const bool bHurt=Mine.Result==Defence::Hit && Mine.DamageTaken>0.f;
		if (bHurt) { Hero->Freeze = 4; Hero->Kick(-Hero->GetActorForwardVector(), 0.8f); }
		if (LastAttacker && Mine.Result != Defence::Dodged)
			Hero->Jolt(Hero->GetActorLocation() - LastAttacker->GetActorLocation(),
				bHurt ? FMath::Clamp(.55f + 2.2f * Mine.DamageTaken / FMath::Max(1.f, Hero->Rules.MaxHealth), .55f, 1.3f) : bPerfect ? .3f : .5f);
		DBAssets::Play(this, bPerfect ? TEXT("anvil") : bHurt ? TEXT("hurt1") : TEXT("clash3"), Hero->Chest(), Mine.Result == Defence::Dodged ? 0.f : 1.f);
	}

	int32 Tokens = bNight ? 3 : 2;
	int32 PackFighters=0;
	bool PackWindup=false;
	for (const ADBMonster* Monster : Monsters)
	{
		Tokens -= Monster->Rules.HasToken ? 1 : 0;
		if(Monster->HordeSite==INDEX_NONE || !Monster->Rules.InFight()) continue;
		++PackFighters;
		if(Monster->Rules.State==MonsterState::Windup &&
			Monster->Rules.FramesToContact()+Monster->Freeze>4) PackWindup=true;
	}

	bool bAnyFighting = false;
	// Sample again after movement. Boundary crossings change safety and visibility immediately.
	const bool bInTown = Safe();
	const bool bLamplit = World->InLamplight(Hero->GetActorLocation());
	// Nothing follows the hero into the places of the great ones.
	const bool bInArena = World->bFrontier && World->InArena(Hero->GetActorLocation());
	for (ADBMonster* Monster : Monsters)
	{
		const bool bCanFight = Hero->Rules.State != HeroState::Dead;
		const bool bNotices = bCanFight && !bInTown && Grace == 0 &&
			Monster->Rules.State == MonsterState::Rest && WouldNotice(Monster, bLamplit);
		// The hero has moved since the check above, so this may be the first moment that anything notices.
		if (bNotices) BeginEncounter();
		// Large packs used to land several blows during a single flinch.
		// A new tell takes at least 24 ticks. Leave 20 ticks to react while
		// the rest of the pack keeps moving and earlier attacks finish.
		const bool InPack=Monster->HordeSite!=INDEX_NONE;
		const bool WaitForOpening=InPack && PackFighters>=3 && PackWindup;
		const MonsterEvents Theirs = Monster->Step(Hero->GetActorLocation(), bNotices,
			Tokens > 0 && bCanFight && Grace == 0 && !WaitForOpening, *World);
		if (Theirs.AttackStarted)
		{
			Tokens = FMath::Max(0, Tokens - 1);
			if(InPack) PackWindup=true;
		}
		if (!Monster->Alive() || (!Theirs.Warned && !Theirs.Glint && !Theirs.Contact && !Monster->Rules.InFight())) continue;
		const FVoice Voice = VoiceOf(Monster->Rules.Kind);
		if (Theirs.Warned && IsOutlaw(Monster->Rules.Kind) && StepCount - LastBark > 12 * TicksPerSecond)
		{
			LastBark = StepCount;
			ADBHud::Notify(this, EDBPanel::Danger, Monster->Title(), DBOutlaws::Challenge(Monster->Rules.Kind, DBPatrols::PackOf(Monster->Rank), StepCount / 7));
		}
		const bool Lord = IsTitan(Monster->Rules.Kind);
		if (Theirs.Contact && Lord && Monster->Rules.Attack().Shot)
			DBAssets::Play(this, Monster->Rules.Kind == Species::Dragon && Monster->Rules.AttackIndex == 4 ? TEXT("fire") : TEXT("electric"), FMath::Lerp(Monster->GetActorLocation(), Hero->Chest(), .6), 1.5f, .62f);
		else if (Theirs.Contact && Monster->Rules.Attack().Shot) DBAssets::Play(this, TEXT("swing2"), Hero->Chest(), .8f, 1.5f);
		if (Theirs.Warned) DBAssets::Play(this, Voice.Warn, Monster->GetActorLocation(), Lord ? 2.f : 1.2f, Voice.Pitch);
		if (Theirs.Warned && Lord)
		{
			// The roar is felt as much as heard.
			Hero->Kick(-Hero->GetActorForwardVector(), 1.3f);
			if (Theirs.Enraged) ADBHud::Notify(this, EDBPanel::Danger, Monster->Title(), Monster->Rules.Rage() > 1 ? TEXT("It is close to falling, and it fights like it.") : TEXT("Its wounds only make it angrier."));
		}
		const FVector ToMonster = (Monster->GetActorLocation() - Hero->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
		const float Angle = (Theirs.Glint || Theirs.Contact)
			? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(ToMonster.GetSafeNormal() | Hero->GetActorForwardVector()), -1.f, 1.f)))
			: 0.f;
		if (Theirs.Glint)
		{
			Hero->Rules.NotifyGlint(18, Monster->Rules.Attack().Wardable, Angle);
			DBAssets::Play(this, Voice.Strike, Monster->GetActorLocation(), 0.7f, 1.4f * Voice.Pitch);
		}
		// Use the same chest ray as the player. Recheck at impact so stepping
		// behind a jamb during the wind-up protects against the incoming hit.
		if (Theirs.Contact && Monster->StrikeCovers(Hero->GetActorLocation())
			&& !AttackBlocked(Hero->Chest(),Monster->Chest()))
		{
			IncomingAttack Attack;
			Attack.Damage = Monster->Rules.AttackDamage() * (Hero->Record.WardFrames > 0 ? 0.5f : 1.f)
				* (DBOutlaws::Duel(DBPatrols::PackOf(Monster->Rank)) ? .85f : Lord ? 1.f : Monster->HordeSite!=INDEX_NONE ? .58f : 1.f);
			Attack.Wardable = Monster->Rules.Attack().Wardable;
			Attack.Webs = Monster->Rules.Attack().Webs;
			Attack.AngleFromFacing = Angle;
			Hero->Rules.Receive(Attack);
			LastAttacker = Monster;
		}

		if (Monster->Rules.InFight())
		{
			const bool bSafe = bInTown || (Monster->HordeSite==INDEX_NONE && LamplitFrames > 5 * TicksPerSecond);
			if (ToMonster.SizeSquared() > FMath::Square(bSafe ? 700. : 6000.) || (bInArena && !IsTitan(Monster->Rules.Kind)) ||
				(World->bFrontier ? bInTown : Hero->GetActorLocation().X < 0.f)) Monster->Rules.SendHome();
			else bAnyFighting = true;
		}
	}
	// Keep neighbours apart without displacing a windup or lunging attacker.
	for(ADBMonster* M:Monsters)
	{
		if(M->HordeSite==INDEX_NONE || M->Rules.State!=MonsterState::Engage) continue;
		const FVector P=M->GetActorLocation();
		FVector Push=FVector::ZeroVector;
		for (int32 Index : PackMembers.FindChecked(M->HordeSite))
		{
			const ADBMonster* Other = Monsters[Index];
			if(Other==M || !Other->Alive()) continue;
			const FVector Delta=P-Other->GetActorLocation();
			if(Delta.SizeSquared2D()<196.*196.) Push+=Delta.GetSafeNormal2D()*(196.-Delta.Size2D())*.13;
		}
		if(!Push.IsNearlyZero()) M->SetActorLocation(World->MoveOnGround(P,P+Push.GetClampedToMaxSize(6.),60.f));
	}
	LamplitFrames = bLamplit ? LamplitFrames + 1 : 0;

	// Kept on disk so that leaving twice in one fight can name the enemy that did the most harm.
	if (const ADBMonster* Worst = Snapshot && InFight() ? WorstEnemy() : nullptr; Worst && Snapshot->WorstEnemy != Worst->Id)
	{
		Snapshot->WorstEnemy = Worst->Id;
		DBFiles::Write(Snapshot, Slot(TEXT("snapshot")), 1);
	}

	StepWaves();
	if (Mine.Died) HeroDied();
	if (Hero->Rules.State == HeroState::Dead)
	{
		if (++DeadFrames > 150) Restore(true);
	}
	else if (InFight() && !bAnyFighting && Waves.Num() == 0 && !Hero->Rules.BlowPending()) EndEncounter();
}

void ADBGameMode::HeroDied()
{
	DeadFrames = 0;
	++Profile->Deaths;
	if (const ADBMonster* Killer = LastAttacker) Profile->Forfeited.AddUnique(Killer->Id);
	DBFiles::Write(Profile, Slot(TEXT("profile")), 2);
	DBAssets::Play(this, TEXT("hurt3"), Hero->Chest(), 1.f, 0.8f);
}

// The nearest dry ground that the hero could walk to from here, out of every creature's notice.
FVector ADBGameMode::QuietPlace(const FVector& From) const
{
	constexpr double Clear = 4000., Stride = 90.;
	constexpr int32 Ways = 32, Strides = 165;
	TArray<FVector> Foes;
	for (const ADBMonster* Monster : Monsters)
		if (Monster->Alive() && FVector::DistSquared2D(Monster->GetActorLocation(), From) < FMath::Square(Clear + Stride * Strides)) Foes.Add(Monster->GetActorLocation());
	auto Gap = [&Foes](const FVector& P)
	{
		double Nearest = DBL_MAX;
		for (const FVector& Foe : Foes) Nearest = FMath::Min(Nearest, FVector::DistSquared2D(Foe, P));
		return FMath::Sqrt(Nearest);
	};
	const bool bStartsWet = DBFlooded(*World, From);
	if (!bStartsWet && !World->InArena(From, 4.) && Gap(From) >= Clear) return From;
	FVector Best = From;
	double BestGap = Gap(From);
	int32 Shortest = Strides + 1;
	for (int32 Way = 0; Way < Ways; ++Way)
	{
		const FVector Ahead = FRotator(0., Way * 360. / Ways, 0.).Vector();
		FVector P = From;
		bool bWet = bStartsWet;
		// A longer way than the best one so far is of no use.
		for (int32 Step = 1; Step < Shortest && Step <= Strides; ++Step)
		{
			const FVector To = P + Ahead * Stride, Next = World->MoveOnGround(P, To, 60.f);
			if (FVector::DistSquared2D(Next, To) > 1.) break;
			const bool bNowWet = DBFlooded(*World, Next);
			if (bNowWet && !bWet) break;
			bWet = bNowWet;
			P = Next;
			if (Step % 4 || bWet || World->InArena(P, 4.) || !World->MoveOnGround(P, P, 110.f).Equals(P, 1.)) continue;
			const double Room = Gap(P);
			if (Room >= Clear) { Shortest = Step; Best = P; break; }
			// Hemmed in: the emptiest place that was found.
			if (Shortest > Strides && Room > BestGap) { BestGap = Room; Best = P; }
		}
	}
	return Best;
}

void ADBGameMode::WakeAway()
{
	Grace = 10 * TicksPerSecond;
	PackCalm = FMath::Max(PackCalm, 20 * TicksPerSecond);
	if (!World->bFrontier) return;
	const FVector Fell = Hero->GetActorLocation(), Place = QuietPlace(Fell);
	const double Away = FVector::Dist2D(Fell, Place);
	UE_LOG(LogTemp, Display, TEXT("Woke %.0f m from where the fight began, at %s"), Away * .01, *Place.ToString());
	if (Away < 1.) return;
	// He looks back to where he fell.
	const float Yaw = float((Fell - Place).Rotation().Yaw);
	Hero->SetActorLocationAndRotation(Place, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Hero->CameraYaw = Yaw;
	ADBHud::Notify(this, EDBPanel::Info, TEXT("You wake some way off"), TEXT("Nothing has your scent yet. Mend your wounds before you go back."));
}

void ADBGameMode::Restore(bool bFell)
{
	if (!Snapshot)
	{
		// Without a saved start of the fight, stand up again here instead of staying dead for good.
		FDBHeroRecord Risen = Hero->Capture();
		Risen.Health = Hero->Rules.MaxHealth;
		Hero->Apply(Risen);
		LastAttacker = nullptr;
		DeadFrames = 0;
		Grace = 3 * TicksPerSecond;
		if (bFell) WakeAway();
		return;
	}
	for (ADBWave* Wave : Waves) Wave->Destroy();
	Waves.Reset();
	bNight = Snapshot->bNight;
	SavedHour = Snapshot->Hour;
	SavedDay = Snapshot->Day;
	if (World->bFrontier) ResumeClock();
	Outings = Snapshot->Outings;
	Hero->Apply(Snapshot->Hero);
	SetMonsters(Snapshot->Monsters);
	Rewards = FRewards();
	Encounter.Invalidate();
	LastAttacker = nullptr;
	DBFiles::Remove(Slot(TEXT("snapshot")));
	DeadFrames = 0;
	Grace = 3 * TicksPerSecond;
	if (bFell) WakeAway();
}
