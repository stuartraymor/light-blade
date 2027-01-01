#include "Encounters/DBOutlaws.h"

#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Encounters/DBPatrols.h"
#include "Encounters/DBTitans.h"
#include "Engine/World.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "World/DBDeepwood.h"
#include "World/DBMarchPlan.h"
#include "World/DBOutlawCamp.h"
#include "World/DBSpiderLair.h"
#include "World/DBTitanArenas.h"
#include "World/DBWorld.h"
#if __has_include("World/DBGallowsFort.h")
#include "World/DBGallowsFort.h"
#define DB_HAS_GALLOWS 1
#else
#define DB_HAS_GALLOWS 0
#endif

using namespace dblade;

namespace
{
	enum class EHaunt : uint8 { Road, Wood, Lone, Camp, Fort, Den, March };
	struct FBandPlan
	{
		EHaunt Haunt;
		float Dusk;		// how dark it must be, 0 at noon to 1 at midnight
		int32 Tougher;
		int32 Count;
		Species Members[8];
	};
	// The order is saved. Add new bands at the end.
	constexpr FBandPlan Bands[] = {
		{ EHaunt::Road, 0.f,  0, 3, { Species::Reaver, Species::Cutthroat, Species::Archer } },
		{ EHaunt::Road, 0.f,  0, 3, { Species::Shieldman, Species::Reaver, Species::Axeman } },
		{ EHaunt::Wood, 0.f,  0, 3, { Species::Axeman, Species::Archer, Species::Cutthroat } },
		{ EHaunt::Wood, .45f, 1, 4, { Species::Cutthroat, Species::Cutthroat, Species::Archer, Species::Reaver } },
		{ EHaunt::Lone, 0.f,  1, 1, { Species::Reaver } },
		{ EHaunt::Lone, 0.f,  2, 1, { Species::Captain } },
		{ EHaunt::Road, .50f, 1, 4, { Species::Captain, Species::Axeman, Species::Archer, Species::Shieldman } },
		{ EHaunt::Camp, 0.f,  1, 0, {} },
		{ EHaunt::Fort, 0.f,  2, 0, {} },
		{ EHaunt::Den, 0.f,  0, 0, {} },
		{ EHaunt::March, 0.f, 0, 8, { Species::Wolf, Species::Wolf, Species::Bark, Species::Boar, Species::Knight, Species::Ghoul, Species::Wendigo, Species::Knight } },
	};
	constexpr int32 BandCount = UE_ARRAY_COUNT(Bands);
	static_assert(DBOutlaws::FirstBand + BandCount <= DBTitans::FirstTitan);
	static_assert(Bands[DBOutlaws::DenBand - DBOutlaws::FirstBand].Haunt == EHaunt::Den && Bands[DBOutlaws::MarchBand - DBOutlaws::FirstBand].Haunt == EHaunt::March);
	bool Fixed(const FBandPlan& Plan) { return Plan.Haunt == EHaunt::Camp || Plan.Haunt == EHaunt::Fort || Plan.Haunt == EHaunt::Den; }

	struct FStation { FVector Place; float Yaw; Species Kind; bool bWalks; };
	Species StationKind(const FName& Name)
	{
		static const TMap<FName, Species> Kinds = {
			{ TEXT("reaver"), Species::Reaver }, { TEXT("cutthroat"), Species::Cutthroat }, { TEXT("axeman"), Species::Axeman }, { TEXT("archer"), Species::Archer },
			{ TEXT("shield"), Species::Shieldman }, { TEXT("captain"), Species::Captain }, { TEXT("guard"), Species::Guard }, { TEXT("hound"), Species::Wolf },
			{ TEXT("spinner"), Species::Spinner }, { TEXT("bark"), Species::Bark }, { TEXT("moss"), Species::Moss }, { TEXT("grub"), Species::Grub }, { TEXT("centipede"), Species::Centipede } };
		const Species* Found = Kinds.Find(Name);
		return Found ? *Found : Species::Guard;
	}
	TArray<FStation> Stations(const ADBWorld& Land, EHaunt Haunt)
	{
		TArray<FStation> Out;
		if (Haunt == EHaunt::Camp)
			for (const auto& Post : DBOutlawCamp::Posts(Land)) Out.Add({ Post.Place, Post.Yaw, StationKind(Post.Kind), Post.bWalks });
		if (Haunt == EHaunt::Den && Land.HasSpiderLair())
			for (const auto& One : DBSpiderLair::Brood())
			{
				const FVector2D At = DBSpiderLair::Spot(One.Deep, One.Wide);
				Out.Add({ FVector(At.X, At.Y, 0.), float(DBSpiderLair::Yaw) + One.Faces, StationKind(One.Kind), false });
			}
#if DB_HAS_GALLOWS
		if (Haunt == EHaunt::Fort)
			for (const auto& Post : DBGallowsFort::Posts()) Out.Add({ Post.Place, Post.Yaw, StationKind(Post.Kind), Post.bWalks });
#endif
		if (Out.Num() > 14) Out.SetNum(14);
		for (FStation& Post : Out) Post.Place.Z = Land.Elevation(Post.Place.X, Post.Place.Y);
		return Out;
	}

	double Nightfall(const ADBWorld& Land)
	{
		const double Hour = Land.GetHour();
		return Hour > 12. ? FMath::SmoothStep(16.5, 21.5, Hour) : 1. - FMath::SmoothStep(4.5, 7., Hour);
	}
	bool RoadNear(const ADBWorld& Land, const FVector& P)
	{
		for (int32 I = 0; I < 12; ++I)
		{
			const double Turn = I * UE_TWO_PI / 12.;
			const FVector Way(FMath::Cos(Turn), FMath::Sin(Turn), 0.);
			for (double Reach : { 1100., 1900. }) if (Land.RoadWear(P + Way * Reach) > 60) return true;
		}
		return false;
	}
	// A sleeper has no home. One who was killed keeps the place where he fell,
	// so a camp that is half cleared stays half cleared, also after loading.
	bool Asleep(const FDBMonsterRecord& Record) { return Record.bDead && Record.Home.IsNearlyZero(); }
}

void DBOutlaws::AddBands(const ADBWorld& Land, TArray<FDBMonsterRecord>& Records, int32 HeroLevel)
{
	FRandomStream Random(int32(uint32(Records[0].Seed) * 3266489917u ^ 0x27d4eb2fu));
	for (int32 Band = 0; Band < BandCount; ++Band)
	{
		const uint8 Pack = uint8(FirstBand + Band);
		if (Records.ContainsByPredicate([Pack](const FDBMonsterRecord& R) { return R.Pack == Pack; })) continue;
		TArray<Species> Members(Bands[Band].Members, Bands[Band].Count);
		if (Fixed(Bands[Band])) for (const FStation& Post : Stations(Land, Bands[Band].Haunt)) Members.Add(Post.Kind);
		for (Species Kind : Members)
		{
			auto& Enemy = Records.AddDefaulted_GetRef();
			Enemy.Id = FGuid::NewGuid();
			Enemy.Seed = Random.GetUnsignedInt();
			Enemy.Species = uint8(Kind);
			Enemy.Level = FMath::Clamp(HeroLevel, 1, 30);
			Enemy.Pack = Pack;
			Enemy.bDead = true;
			Enemy.Health = 0.f;
		}
	}
}

bool DBOutlaws::Garrison(int32 Pack) { return IsBand(Pack) && Pack < FirstBand + BandCount && (Fixed(Bands[Pack - FirstBand]) || Pack == MarchBand); }

bool DBOutlaws::Duel(int32 Pack) { return IsBand(Pack) && Pack < FirstBand + BandCount && Bands[Pack - FirstBand].Haunt == EHaunt::Lone; }

float DBOutlaws::HealthShare(int32 Pack) { return Duel(Pack) ? 1.f : .72f; }

bool DBOutlaws::Stands(int32 Pack, int64 Seed) { return IsBand(Pack) && (Duel(Pack) || (Seed & 3) != 0); }

FString DBOutlaws::Challenge(Species Kind, int32 Pack, int32 Dice)
{
	static const TCHAR* Robbers[] = { TEXT("Your coin or your life."), TEXT("Wrong road, traveller."), TEXT("Take him. Mind the sword."), TEXT("Nobody walks through here for free."), TEXT("That cloak will fetch a price.") };
	static const TCHAR* Duellists[] = { TEXT("Draw. One of us walks away."), TEXT("I have waited for someone worth the trouble."), TEXT("No words. Show me your guard.") };
	static const TCHAR* Campers[] = { TEXT("Someone at the stakes! To arms!"), TEXT("We have company. Get up!"), TEXT("Kill the light and kill the stranger.") };
	static const TCHAR* Guards[] = { TEXT("Halt. The gallows has room for one more."), TEXT("No one passes the thorn road."), TEXT("Intruder! Close ranks!") };
	auto Say = [Dice](const auto& Lines) { return FString(Lines[FMath::Abs(Dice) % UE_ARRAY_COUNT(Lines)]); };
	if (Duel(Pack)) return Say(Duellists);
	const EHaunt Haunt = IsBand(Pack) && Pack < FirstBand + BandCount ? Bands[Pack - FirstBand].Haunt : EHaunt::Road;
	return Haunt == EHaunt::Fort || Kind == Species::Guard ? Say(Guards) : Haunt == EHaunt::Camp ? Say(Campers) : Say(Robbers);
}

int32 DBOutlaws::Purse(Species Kind, int32 Level, int64 Seed)
{
	if (!IsOutlaw(Kind)) return 0;
	return (Kind == Species::Captain ? 34 : 7) + int32(uint64(Seed) % 9u) + Level;
}

// Three times a second outside a fight: wake the camp and the fort when the
// hero comes near, and now and then settle robbers or a duellist ahead.
void ADBGameMode::StepBands()
{
	if (!World->bFrontier || !DBPatrols::PacksEnabled() || Hero->Rules.State == HeroState::Dead) return;
	if (InFight()) { BandWait = FMath::Max(BandWait, 75 * TicksPerSecond); return; }
	if (BandWait > 0) --BandWait;
	constexpr int32 Beat = 20;
	if (StepCount % Beat != 7) return;
	const FVector Here = Hero->GetActorLocation();
	const FVector Went = (Here - BandLooked) * FVector(1., 1., 0.);
	const bool Arrived = Went.SizeSquared() > FMath::Square(5000.);
	const FVector Heading = !Arrived && Went.SizeSquared() > FMath::Square(60.) ? Went.GetSafeNormal() : FVector::ZeroVector;
	BandLooked = Here;
	const double Sky = Nightfall(*World), Dark = FMath::Max(Sky, .5 * DBDeepwood::Depth(Here));

	auto Wake = [&](ADBMonster& M, const FVector& P, float Yaw, uint32 Mark, int32 Tougher)
	{
		FDBMonsterRecord Enemy = M.Capture();
		Enemy.Id = FGuid::NewGuid();
		Enemy.Seed = Mark;
		Enemy.Level = FMath::Clamp(Hero->Record.Level + Tougher, 1, 30);
		Enemy.Home = Enemy.Location = P;
		Enemy.Yaw = Yaw;
		Enemy.Health = 1.e9f;
		Enemy.bDead = Enemy.bReturning = false;
		M.Apply(Enemy, Hero->Record.Level, bNight);
		M.Rules.Health = M.Rules.MaxHealth = FMath::RoundToFloat(M.Rules.MaxHealth * DBPatrols::PackHealth(DBPatrols::PackOf(M.Rank), bNight));
	};

	int32 Roaming = 0;
	TArray<int32, TInlineAllocator<BandCount>> Ready;
	for (int32 Band = 0; Band < BandCount; ++Band)
	{
		const FBandPlan& Plan = Bands[Band];
		if (Plan.Haunt == EHaunt::March) continue;	// StepMarch
		const auto* Members = RankMembers.Find(FIntPoint(DBPatrols::PackSite, DBPatrols::PackRank + DBOutlaws::FirstBand - 1 + Band));
		if (!Members) continue;
		int32 Living = 0, Sleeping = 0;
		bool Calm = true, Shown = false;
		double Closest = DBL_MAX;
		for (int32 I : *Members)
		{
			const ADBMonster& M = *Monsters[I];
			Shown |= !M.IsHidden();
			if (!M.Alive()) { Sleeping += Asleep(M.Capture()) ? 1 : 0; continue; }
			++Living;
			Calm &= !M.Rules.InFight();
			Closest = FMath::Min(Closest, FVector::DistSquared2D(M.GetActorLocation(), Here));
		}
		if (Living)
		{
			if (!Calm || Closest < FMath::Square(Fixed(Plan) ? 21000. : 15000.)) { Roaming += Fixed(Plan) ? 0 : 1; continue; }
			for (int32 I : *Members)
			{
				if (!Monsters[I]->Alive()) continue;
				FDBMonsterRecord Gone = Monsters[I]->Capture();
				Gone.bDead = true;
				Gone.Health = 0.f;
				Gone.Home = FVector::ZeroVector;
				Monsters[I]->Apply(Gone, Hero->Record.Level, bNight);
			}
			continue;
		}
		if (Shown) continue;
		if (!Fixed(Plan)) { if (Plan.Dusk <= Dark) Ready.Add(Band); continue; }
		if (!Sleeping) continue;
		const TArray<FStation> Posts = Stations(*World, Plan.Haunt);
		if (Posts.IsEmpty()) continue;
		const double Gap = FVector::Dist2D(Posts[0].Place, Here);
		if (Gap > 15500. || (Gap < 3200. && !Arrived)) continue;
		int32 Woken = 0;
		for (int32 K = 0; K < FMath::Min(Members->Num(), Posts.Num()); ++K)
		{
			ADBMonster& M = *Monsters[(*Members)[K]];
			if (!Asleep(M.Capture()) || M.Rules.Kind != Posts[K].Kind) continue;
			// The last two bits of the mark say whether he walks a beat.
			const uint32 Mark = (PackDice.GetUnsignedInt() & ~3u) | (Posts[K].bWalks ? 0u : 1u);
			const FVector P = World->MoveOnGround(Posts[K].Place, Posts[K].Place, 60.f);
			Wake(M, P, Posts[K].Yaw, Mark, Plan.Tougher + PackDice.RandRange(-1, 1));
			++Woken;
		}
		UE_LOG(LogTemp, Display, TEXT("Outlaws: band %d stands to, %d of %d"), Band, Woken, Members->Num());
		if (Woken > 2) ADBHud::Notify(this, EDBPanel::Danger, Plan.Haunt == EHaunt::Camp ? TEXT("Smoke above the trees") : Plan.Haunt == EHaunt::Den ? TEXT("Silk between the trees") : TEXT("Dead lamps and thorns"),
			Plan.Haunt == EHaunt::Camp ? TEXT("A bandit camp is close. They keep a strongbox.") : Plan.Haunt == EHaunt::Den ? TEXT("The queen's cave is ahead, and her brood is awake.") : TEXT("The gallows fort is ahead, and it is held."));
	}

	if (BandWait > 0 || Ready.IsEmpty() || Roaming >= (Dark > .5 ? 2 : 1) || Grace > 0 || Safe()) return;
	TArray<FDBMonsterRecord> Homes;
	for (const ADBMonster* M : Monsters)
		if (M->Alive() && FVector::DistSquared2D(M->GetActorLocation(), Here) < FMath::Square(20000.)) Homes.Add(M->Capture());
	const bool InWood = World->WoodCover(Here) > 85;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		const double Course = Heading.IsNearlyZero() || PackDice.FRand() < .2f ? PackDice.FRandRange(0.f, 360.f) : Heading.Rotation().Yaw + PackDice.FRandRange(-40.f, 40.f);
		const bool Lurk = InWood && (Try & 1);
		const FVector Axis = FRotator(0., Course, 0.).Vector();
		FVector Centre = Here + Axis * double(Lurk ? PackDice.FRandRange(5200.f, 7800.f) : PackDice.FRandRange(9100.f, 12300.f));
		if (FMath::Max(FMath::Abs(Centre.X), FMath::Abs(Centre.Y)) > 395000.) continue;
		Centre.Z = World->Elevation(Centre.X, Centre.Y);
		// The road battles, the hollows and the darkest woods belong to other things.
		if (FVector::DistSquared2D(Centre, World->Stops[26].Position) < FMath::Square(9500.) || FVector::DistSquared2D(Centre, World->Stops[27].Position) < FMath::Square(9500.) ||
			DBOutlawCamp::Inside(Centre, 6000.) || (World->HasArenas() && DBTitanArenas::Gap(Centre) < 8500.) || DBDeepwood::LairGap(Centre.X, Centre.Y) < 3000. || DBDeepwood::Depth(Centre) > .55 || DBFlooded(*World, Centre) || World->RoadWear(Centre) > 20) continue;
		const bool Wood = World->WoodCover(Centre) > 85, Road = RoadNear(*World, Centre);
		int32 Pick = INDEX_NONE;
		float Best = -1.f;
		for (int32 Band : Ready)
		{
			const FBandPlan& Plan = Bands[Band];
			if (Band == LastBand || (Plan.Haunt == EHaunt::Wood ? !Wood : !Road)) continue;
			const float Score = Plan.Dusk + PackDice.FRand();
			if (Score > Best) { Best = Score; Pick = Band; }
		}
		if (Pick == INDEX_NONE) continue;
		const auto& Members = RankMembers.FindChecked(FIntPoint(DBPatrols::PackSite, DBPatrols::PackRank + DBOutlaws::FirstBand - 1 + Pick));
		int32 Placed = 0;
		for (int32 K = 0; K < Members.Num(); ++K) for (int32 Attempt = 0; Attempt < 6; ++Attempt)
		{
			const double Turn = (K + PackDice.FRandRange(-.15f, .15f)) * UE_TWO_PI / Members.Num();
			FVector P = Centre + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.) * (Members.Num() == 1 ? 0. : double(PackDice.FRandRange(480.f, 640.f)));
			P.Z = World->Elevation(P.X, P.Y);
			if (Lurk && !AttackBlocked(Here + FVector(0., 0., 170.), P + FVector(0., 0., 110.))) continue;
			if (!DBPatrols::Fits(*World, Here, P, Axis, Homes) || DBFlooded(*World, P)) continue;
			// They face the way the hero comes from.
			Wake(*Monsters[Members[K]], P, float((Here - P).Rotation().Yaw) + PackDice.FRandRange(-35.f, 35.f), PackDice.GetUnsignedInt(), Bands[Pick].Tougher + PackDice.RandRange(-1, 0));
			Homes.Add(Monsters[Members[K]]->Capture());
			++Placed;
			break;
		}
		if (!Placed) continue;
		LastBand = Pick;
		BandWait = int32(FMath::Lerp(200., 110., Dark) * TicksPerSecond);
		UE_LOG(LogTemp, Display, TEXT("Outlaws: band %d of %d placed %.0f m away, wood=%d road=%d"), Pick, Placed, FVector::Dist2D(Centre, Here) * .01, int32(Wood), int32(Road));
		break;
	}
}

// The host on Blackthorn Moor is drawn, not fought. Where the hero walks into it, a few of a small reserve step into the
// places of the nearest marchers, and march on as part of the host once he has gone.
void ADBGameMode::StepMarch()
{
	constexpr int32 Beat = 12;
	constexpr double Near = 3400., Far = 7200.;
	if (!World->bFrontier || !DBPatrols::PacksEnabled() || StepCount % Beat != 5 || Hero->Rules.State == HeroState::Dead) return;
	const auto* Members = RankMembers.Find(FIntPoint(DBPatrols::PackSite, DBPatrols::PackRank + DBOutlaws::MarchBand - 1));
	if (!Members) return;
	const FVector Here = Hero->GetActorLocation();
	auto Walker = [](Species Kind)
	{
		switch (Kind)
		{
		case Species::Wolf: return DBMarch::Wolf;
		case Species::Bark: return DBMarch::Spider;
		case Species::Boar: return DBMarch::Boar;
		case Species::Ghoul: return DBMarch::Ghoul;
		case Species::Wendigo: return DBMarch::Wendigo;
		default: return DBMarch::Axeman;
		}
	};
	int32 Awake = 0;
	for (int32 I : *Members)
	{
		ADBMonster& M = *Monsters[I];
		const bool Fell = !M.Alive();
		if (Fell && Asleep(M.Capture())) continue;
		Awake += Fell ? 0 : 1;
		if ((!Fell && M.Rules.InFight()) || FVector::DistSquared2D(M.GetActorLocation(), Here) < FMath::Square(Far)) continue;
		FDBMonsterRecord Gone = M.Capture();
		Gone.bDead = true;
		Gone.Health = 0.f;
		Gone.Home = FVector::ZeroVector;
		M.Apply(Gone, Hero->Record.Level, bNight);
		// The place of one who fell stays empty for the rest of the night. Another steps in for him later.
		if (const int32* Place = Fell ? nullptr : MarchPlaces.Find(I)) World->TakeMarcher(*Place, false);
		MarchPlaces.Remove(I);
		Awake -= Fell ? 0 : 1;
	}
	if (InFight() || Grace > 0 || Safe() || Awake >= 5) return;
	for (int32 I : *Members)
	{
		ADBMonster& M = *Monsters[I];
		if (M.Alive() || !Asleep(M.Capture())) continue;
		int32 Index = INDEX_NONE;
		FVector Place;
		float Yaw = 0.f;
		if (!World->NearestMarcher(Walker(M.Rules.Kind), Here, Near, Index, Place, Yaw)) continue;
		// Never in front of his nose.
		if (FVector::DistSquared2D(Place, Here) < FMath::Square(1900.)) continue;
		const FVector P = World->MoveOnGround(Place, Place, 60.f);
		FDBMonsterRecord Enemy = M.Capture();
		Enemy.Id = FGuid::NewGuid();
		Enemy.Seed = PackDice.GetUnsignedInt() & ~3u;	// it keeps walking
		Enemy.Level = FMath::Clamp(Hero->Record.Level + PackDice.RandRange(-1, 1), 1, 30);
		Enemy.Home = Enemy.Location = P;
		Enemy.Yaw = Yaw;
		Enemy.Health = 1.e9f;
		Enemy.bDead = Enemy.bReturning = false;
		M.Apply(Enemy, Hero->Record.Level, bNight);
		M.Rules.Health = M.Rules.MaxHealth = FMath::RoundToFloat(M.Rules.MaxHealth * DBPatrols::PackHealth(DBOutlaws::MarchBand, bNight));
		World->TakeMarcher(Index, true);
		MarchPlaces.Add(I, Index);
		UE_LOG(LogTemp, Display, TEXT("Night march: walker %d steps out of the ranks, %d awake"), Index, Awake + 1);
		break;
	}
}
