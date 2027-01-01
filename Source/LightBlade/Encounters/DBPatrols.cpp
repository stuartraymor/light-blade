#include "Encounters/DBPatrols.h"

#include "CollisionShape.h"
#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Encounters/DBOutlaws.h"
#include "Encounters/DBTitans.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Player/DBHero.h"
#include "World/DBDeepwood.h"
#include "World/DBFrontierLayout.h"
#include "World/DBOutlawCamp.h"
#include "World/DBTitanArenas.h"
#include "World/DBWorld.h"

using namespace dblade;

namespace
{
	// Patrols stay on the verges of the cart roads. Distances in centimetres.
	// Keep the Vale's first 40 m open for the herd. Spread the moor flanks
	// across the field to the right, leaving its lantern path unobstructed.
	struct FRoute
	{
		int32 Stop, DayCount, NightCount, Start;
		bool Forest;
	};
	constexpr FRoute Routes[]={
		{1, 1,3,5650,false}, {2, 1,3,3000,true},
		{9, 1,3,3100,true}, {10,1,3,3450,false},
		{22,1,3,4500,false}, {23,1,3,3200,true},
		{25,0,3,3100,true}, {26,0,4,2450,true}, {27,0,5,2550,false}
	};
	constexpr double TurnRadius=245.;

	// One company per row. The daytime ones are beasts, wolves and spiders in
	// twos and threes, as in the Forest Edge picture. The rest wait for the
	// light to go: Dusk is how dark it must be, from noon (0) to midnight (1).
	// The last ones are the revenants and antlered horrors of the monster art.
	struct FPackPlan { int32 Count; bool Wood; float Dusk; int32 Tier; };
	constexpr FPackPlan Packs[]={
		{2,false,0.f,0}, {1,false,0.f,0}, {3,false,0.f,0}, {3,false,.30f,1}, {3,false,.60f,1}, {2,false,.85f,2},
		{2,true,0.f,0},  {2,true,0.f,0},  {3,true,0.f,0},  {3,true,.30f,1},  {3,true,.55f,1},
		{1,true,.70f,2}, {3,true,.85f,2}, {2,true,.85f,2}
	};
	static_assert(UE_ARRAY_COUNT(Packs)<=32);

	// Follow the clock where the world has one. Otherwise night is simply on.
	template<class T> double Darkness(const T& Land,bool Night)
	{
		if constexpr(requires { Land.GetHour(); })
		{
			const double Hour=Land.GetHour();
			return Hour>12. ? FMath::SmoothStep(16.5,21.5,Hour) : 1.-FMath::SmoothStep(4.5,7.,Hour);
		}
		else return Night ? 1. : 0.;
	}
	// Under the oldest trees it is dusk at noon.
	double Gloom(double Sky,const FVector& P) { return FMath::Max(Sky,.5*DBDeepwood::Depth(P)); }

	bool TracePatrols()
	{
		static const bool Trace=FParse::Param(FCommandLine::Get(),TEXT("FrontierTest"))
			&& FParse::Param(FCommandLine::Get(),TEXT("PatrolTest"));
		return Trace;
	}

	// Seed zero reproduces the original benchmark. Only isolated patrol
	// runs can change it. Live outings always draw from the saved hunt.
	int32 PatrolTestSeed()
	{
		static const int32 Offset=[] {
			int32 Value=0;
			if(TracePatrols()) FParse::Value(FCommandLine::Get(),TEXT("PatrolSeed="),Value);
			return FMath::Clamp(Value,0,10000000);
		}();
		return Offset;
	}

	Species PickKind(const FRoute& Route, bool Night, FRandomStream& Random)
	{
		// These use the ordinary combat rigs and their walk cycles. The rank
		// leaders remain unique: no extra bosses or shadow-casting lanterns.
		constexpr Species Meadow[]={Species::Boar,Species::Cat,Species::Stag,Species::Crawler};
		constexpr Species Wood[]={Species::Bark,Species::Moss,Species::Wolf,Species::Centipede};
		constexpr Species Moon[]={Species::Wolf,Species::Bark,Species::Spinner,Species::Cat};
		constexpr Species Dark[]={Species::Bark,Species::Spinner,Species::Wolf,Species::Moss};
		const int32 Pick=Random.RandRange(0,3);
		if(Night) return Route.Forest?Dark[Pick]:Moon[Pick];
		return Route.Forest?Wood[Pick]:Meadow[Pick];
	}

	double LaneCentre(int32 Stop, double Along)
	{
		for(const auto& Way:DBFrontier::Cartways)
			if(Way.Stop==Stop) return Way.Centre(Along);
		return 0.;
	}

	struct FClearance
	{
		double Arrival=DBL_MAX, Village=DBL_MAX, Player=0., Road=0.;
	};

	bool OpenPatch(const ADBWorld& Land, const FVector& HeroPosition, const FVector& P,
		const FVector& Axis, const TArray<FDBMonsterRecord>& Records, FClearance& Gap)
	{
		if(P.Z<600. || Land.InTown(P) || Land.InLamplight(P) || DBOutlawCamp::Inside(P,1500.) || (Land.HasArenas() && DBTitanArenas::Gap(P)<7800.)) return false;
		Gap.Player=FVector::Dist2D(HeroPosition,P);
		if(Gap.Player<2750.) return false;
		for(int32 I=0;I<Land.Stops.Num();++I)
		{
			const double D=FVector::Dist2D(Land.Stops[I].Position,P);
			Gap.Arrival=FMath::Min(Gap.Arrival,D);
			if(I==0 || (I>=17 && I<=19)) Gap.Village=FMath::Min(Gap.Village,D);
		}
		if(Gap.Arrival<2750. || Gap.Village<10000.) return false;
		for(int32 I=0;I<Records.Num();++I)
		{
			const double MinGap=I<DBPatrols::First?470.:735.;
			if(FVector::DistSquared2D(Records[I].Home,P)<FMath::Square(MinGap)) return false;
		}
		// A market wall can be hollow. Reject occupied space even if a ray
		// from the inside would miss the face of the building.
		if(Land.GetWorld()->OverlapBlockingTestByChannel(P+FVector(0.,0.,135.),FQuat::Identity,
			ECC_Visibility,FCollisionShape::MakeCapsule(100.f,120.f),FCollisionQueryParams(NAME_None,true))) return false;
		// Check the complete short patrol, not just the spawn point. A zero
		// delta also detects actors centred on a registered tree or stake.
		if(!Land.MoveOnGround(P,P,105.f).Equals(P,1.)) return false;
		for(double Sign:{-1.,1.})
		{
			const FVector End=P+Axis*(Sign*TurnRadius);
			if(Land.InLamplight(End) || FMath::Abs(Land.Elevation(End.X,End.Y)-P.Z)>43.) return false;
			if(FVector::DistSquared2D(End,Land.MoveOnGround(P,End,105.f))>1.) return false;
		}
		return true;
	}
}

bool DBPatrols::Enabled()
{
	// Existing contact and restoration tests rely on exact counts and ranks.
	return !FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) || TracePatrols();
}

bool DBPatrols::PacksEnabled()
{
	static const bool Test=FParse::Param(FCommandLine::Get(),TEXT("FrontierTest"));
	static const bool Roam=FParse::Param(FCommandLine::Get(),TEXT("RoamTest"));
	return !Test || Roam;
}

float DBPatrols::PackHealth(int32 Pack, bool Night)
{
	if(DBTitans::IsLord(Pack)) return 1.f;
	if(DBOutlaws::IsBand(Pack)) return DBOutlaws::HealthShare(Pack);
	return Pack>0 && Pack<=UE_ARRAY_COUNT(Packs) && Packs[Pack-1].Tier==2 ? .85f : Night ? .60f : .70f;
}

bool DBPatrols::Fits(const ADBWorld& Land, const FVector& HeroPosition, const FVector& P, const FVector& Axis, const TArray<FDBMonsterRecord>& Records)
{
	FClearance Gap;
	return OpenPatch(Land,HeroPosition,P,Axis,Records,Gap);
}

void DBPatrols::AddPacks(TArray<FDBMonsterRecord>& Records, int32 HeroLevel)
{
	FRandomStream Random(int32(uint32(Records[0].Seed)*2246822519u ^ 0x3c6ef372u));
	for(int32 Pack=0;Pack<UE_ARRAY_COUNT(Packs);++Pack)
	{
		const auto& Plan=Packs[Pack];
		constexpr Species Kindred[][5]={
			{Species::Boar,Species::Cat,Species::Stag,Species::Crawler,Species::Wolf},
			{Species::Wolf,Species::Bark,Species::Cat,Species::Spinner,Species::Wolf},
			{Species::Graveyard,Species::Wendigo,Species::Reaper,Species::Ghoul,Species::Spineback},
			{Species::Wolf,Species::Moss,Species::Bark,Species::Centipede,Species::Cat},
			{Species::Bark,Species::Wolf,Species::Spinner,Species::Walker,Species::Wolf},
			{Species::Wendigo,Species::Wraith,Species::Reaper,Species::Spineback,Species::Ghoul}};
		const Species* Kinds=Kindred[Plan.Tier+(Plan.Wood ? 3 : 0)];
		const Species Leader=Kinds[Random.RandRange(0,4)];
		for(int32 Member=0;Member<Plan.Count;++Member)
		{
			auto& Enemy=Records.AddDefaulted_GetRef();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=Random.GetUnsignedInt();
			const int32 Other=Random.RandRange(0,4);
			Enemy.Species=uint8(Random.FRand()<.25f ? Kinds[Other] : Leader);
			Enemy.Level=FMath::Clamp(HeroLevel,1,30);
			Enemy.Pack=uint8(Pack+1);
			// Asleep until the hero comes near a suitable place.
			Enemy.bDead=true;
			Enemy.Health=0.f;
		}
	}
}

void DBPatrols::PlaceRoadHunt(const ADBWorld& Land, int32 Site, FDBMonsterRecord& Record,
	const FVector& HeroPosition, bool Night, int32 Outing)
{
	// Only fresh hunts can move. Keep the original creature, level and slot.
	// The market walls at Rivers Bend reach 30 m either side of the street.
	const double Edge=Land.TownEdge(Land.Stops[Site].Label,Site==3 ? 33.:10.,Site==3 ? 85.:88.);
	const bool Market=Site==3 || Site==7 || Site==8 || (Site==4 && Edge>0.);
	const bool Farm=Site==1 || Site==6 || Site==10;
	if(!Market && !Farm && Site!=2 && Site!=9) return;
	const auto& Stop=Land.Stops[Site];
	const FVector Axis=FRotator(0.,Stop.Yaw,0.).Vector();
	const FVector Side(-Axis.Y,Axis.X,0.);
	const float Start=Site==1?5350.f:Farm?4800.f:Site==3?4550.f:Site==4?-16500.f:2260.f;
	const float Verge=Site==4 ? 4500.f:FMath::Max(Site==3?4080.f:Market?3140.f:2610.f,Edge>0. ? float(Edge*100.+800.):0.f);
	FRandomStream Random(TracePatrols()?3257+Site*31+Outing*79+PatrolTestSeed():int32(Record.Seed));
	const int Sign=Random.RandRange(0,1)?1:-1;
	for(int Probe=0;Probe<80;++Probe)
	{
		const double Along=Start+Random.FRandRange(0.f,Probe<40?1400.f:2700.f);
		const double Across=(Probe%2?Sign:-Sign)*Random.FRandRange(Verge,Verge+1090.f);
		FVector P=Stop.Position+Axis*Along+Side*Across;
		P.Z=Land.Elevation(P.X,P.Y);
		FClearance Gap;
		Gap.Road=FMath::Abs(Across-LaneCentre(Site,Along));
		if(Gap.Road<2400. || !OpenPatch(Land,HeroPosition,P,Axis,{},Gap)) continue;
		Record.Home=P;
		Record.Yaw=(Stop.Position-P).Rotation().Yaw;
		if(TracePatrols())
			UE_LOG(LogTemp,Display,TEXT("PatrolSolo night=%d outing=%d site=%d arrival=%.1f village=%.1f player=%.1f road=%.1f"),
				int32(Night),Outing,Site,Gap.Arrival,Gap.Village,Gap.Player,Gap.Road);
		return;
	}
	UE_LOG(LogTemp,Warning,TEXT("PatrolSolo no clear flank at stop %d, kept original hunt"),Site);
}

FIntPoint DBPatrols::Group(const ADBWorld& Land, const FVector& Home)
{
	// Each hollow in the deep forest wakes on its own.
	for(int32 I=0;I<UE_ARRAY_COUNT(DBDeepwood::Lairs);++I)
	{
		const auto& Lair=DBDeepwood::Lairs[I];
		if(FMath::Square(Home.X-Lair.X)+FMath::Square(Home.Y-Lair.Y)<FMath::Square(1100.))
			return FIntPoint(DBDeepwood::LairSite,DBDeepwood::FirstRank+I);
	}
	int32 Site=INDEX_NONE;
	double Best=DBL_MAX;
	for(const auto& Route:Routes)
	{
		const double Delta=FVector::DistSquared2D(Home,Land.Stops[Route.Stop].Position);
		if(Delta<Best) { Site=Route.Stop; Best=Delta; }
	}
	const auto& Stop=Land.Stops[Site];
	const FVector Axis=FRotator(0.,Stop.Yaw,0.).Vector();
	const FVector Offset=Home-Stop.Position;
	// Only a nearby small group is alerted. Ranks 0 to 3 are the original waves.
	const bool Outer=Site==27 ? (Offset|Axis)>4150. : (Offset|FVector(-Axis.Y,Axis.X,0.))<0.;
	return FIntPoint(Site,Outer?5:4);
}

void DBPatrols::Populate(const ADBWorld& Land, TArray<FDBMonsterRecord>& Records,
	const FVector& HeroPosition, int32 HeroLevel, bool Night, int32 Outing)
{
	// The first hunt's seed survives saves but changes when the player rests.
	// Test placement is repeatable without changing any real campaign seeds.
	const int32 Seed=TracePatrols() ? 4217+Outing*137+PatrolTestSeed() : int32(Records[0].Seed);
	if(TracePatrols())
		UE_LOG(LogTemp,Display,TEXT("PatrolSeed offset=%d outing=%d seed=%d"),PatrolTestSeed(),Outing,Seed);
	FRandomStream Random(Seed);
	for(const auto& Route:Routes)
	{
		const auto& Stop=Land.Stops[Route.Stop];
		const FVector Axis=FRotator(0.,Stop.Yaw,0.).Vector();
		const FVector Side(-Axis.Y,Axis.X,0.);
		const int Count=Night?Route.NightCount:Route.DayCount;
		// Scout opposite the house and watchtower at each inhabited verge.
		const int Sign=Route.Stop==22 || Route.Stop==1 || Route.Stop==2 || Route.Stop==9 || Route.Stop==10
			? -1 : Random.RandRange(0,1)?1:-1;
		for(int Member=0;Member<Count;++Member)
		{
			const bool Moor=Route.Stop==27;
			const bool Road=Route.Stop==26;
			const int Bank=Moor ? 1 : Road && Member>=2 ? -Sign : Sign;
			const int Position=Road ? Member%2 : Member;
			for(int Attempt=0;Attempt<28;++Attempt)
			{
				const double Along=Route.Start+Position*(Moor?710.:965.)+Random.FRandRange(-155.f,245.f);
				const double Across=Bank*Random.FRandRange(1390.f,Road?1930.f:Moor?3530.f:2270.f);
				FVector P=Stop.Position+Axis*Along+Side*Across;
				P.Z=Land.Elevation(P.X,P.Y);
				FClearance Gap;
				Gap.Road=FMath::Abs(Across-LaneCentre(Route.Stop,Along));
				if(Gap.Road<1300. || !OpenPatch(Land,HeroPosition,P,Axis,Records,Gap)) continue;

				auto& Enemy=Records.AddDefaulted_GetRef();
				Enemy.Id=FGuid::NewGuid();
				Enemy.Seed=Random.GetUnsignedInt();
				Enemy.Species=uint8(PickKind(Route,Night,Random));
				const int Delta=Night?Random.RandRange(1,4):Random.RandRange(-2,0);
				Enemy.Level=FMath::Clamp(HeroLevel+Delta,1,30);
				Enemy.Location=Enemy.Home=P;
				Enemy.Yaw=Stop.Yaw+((Enemy.Seed&1)?180.f:0.f);
				Enemy.Health=1.e9f;
				if(TracePatrols())
					UE_LOG(LogTemp,Display,TEXT("PatrolSpawn night=%d outing=%d site=%d kind=%d level=%d arrival=%.1f village=%.1f player=%.1f road=%.1f"),
						int32(Night),Outing,Route.Stop,int32(Enemy.Species),Enemy.Level,Gap.Arrival,Gap.Village,Gap.Player,Gap.Road);
				break;
			}
		}
	}
	UE_LOG(LogTemp,Display,TEXT("PatrolPopulation night=%d outing=%d hero=%d regular=%d roaming=%d total=%d"),
		int32(Night),Outing,HeroLevel,First,Records.Num()-First,Records.Num());
	if(!Land.Stops.IsValidIndex(DBDeepwood::LairSite)) return;
	// Lairs follow every patrol in the save and draw from their own stream.
	// Existing positions and seeds stay as they were, and an older save keeps
	// its population until the next rest rolls a new outing.
	FRandomStream Den(int32(uint32(Seed)*2654435761u ^ 0x5ea71a1fu));
	int32 Occupied=0,Dwellers=0;
	const FVector Axis=FRotator(0.,Land.Stops[DBDeepwood::LairSite].Yaw,0.).Vector();
	for(int32 I=0;I<UE_ARRAY_COUNT(DBDeepwood::Lairs);++I)
	{
		const auto& Lair=DBDeepwood::Lairs[I];
		const bool Home=Den.FRand()<(Night ? .62f : .40f);
		const int32 Count=Den.RandRange(2,Night ? 4 : 3);
		// One kind keeps each den, with the odd straggler.
		constexpr Species Brood[]={Species::Spinner,Species::Bark,Species::Wolf,Species::Moss};
		const Species Master=Brood[Den.RandRange(0,3)];
		int32 Placed=0;
		for(int32 Member=0;Member<Count;++Member) for(int32 Attempt=0;Attempt<24;++Attempt)
		{
			const double Turn=(Member+Den.FRandRange(-.3f,.3f))*2.*PI/Count;
			const double Reach=Den.FRandRange(390.f,640.f);
			const bool Straggler=Den.FRand()<.2f;
			const int32 Other=Den.RandRange(0,3);
			const uint32 Bones=Den.GetUnsignedInt();
			const int32 Rise=Night ? Den.RandRange(1,4) : Den.RandRange(0,2);
			if(!Home) break;
			FVector P(Lair.X+Reach*FMath::Cos(Turn),Lair.Y+Reach*FMath::Sin(Turn),0.);
			P.Z=Land.Elevation(P.X,P.Y);
			FClearance Gap;
			if(!OpenPatch(Land,HeroPosition,P,Axis,Records,Gap)) continue;
			auto& Enemy=Records.AddDefaulted_GetRef();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=Bones;
			Enemy.Species=uint8(Straggler ? Brood[Other] : Master);
			Enemy.Level=FMath::Clamp(HeroLevel+Rise,1,30);
			Enemy.Location=Enemy.Home=P;
			Enemy.Yaw=float(FMath::RadiansToDegrees(Turn));
			Enemy.Health=1.e9f;
			++Placed;
			break;
		}
		Occupied+=Placed>0 ? 1 : 0;
		Dwellers+=Placed;
		if(TracePatrols())
			UE_LOG(LogTemp,Display,TEXT("LairState night=%d outing=%d lair=%d chosen=%d monsters=%d"),int32(Night),Outing,I,int32(Home),Placed);
	}
	UE_LOG(LogTemp,Display,TEXT("LairPopulation night=%d outing=%d occupied=%d of=%d monsters=%d"),
		int32(Night),Outing,Occupied,int32(UE_ARRAY_COUNT(DBDeepwood::Lairs)),Dwellers);
}

void ADBGameMode::StepPatrols()
{
	if(!World->bFrontier || Monsters.Num()<=DBPatrols::First) return;
	const FVector Player=Hero->GetActorLocation();
	for(int32 I=DBPatrols::First;I<Monsters.Num();++I)
	{
		auto& Scout=*Monsters[I];
		if(Scout.IsHidden() || Scout.Rules.State!=MonsterState::Rest || Scout.Freeze>0) continue;
		if(FVector::DistSquared2D(Player,Scout.GetActorLocation())>FMath::Square(8200.)) continue;
		// A company that has the hero's scent leaves its patch and closes in,
		// spread a few metres abreast. Lamplight and towns hold it off.
		const int32 Pack=DBPatrols::PackOf(Scout.Rank);
		if(DBTitans::IsLord(Pack) || DBOutlaws::Stands(Pack,Scout.Capture().Seed)) continue;
		const FVector Way=(Player-Scout.GetActorLocation()).GetSafeNormal2D();
		const FVector Trail=Player+FVector(-Way.Y,Way.X,0.)*((I%3-1)*330.);
		const double Walked=Scout.WalkPatrol(*World,TurnRadius,Pack>0 && Pack<=32 && (Stalking & (1u<<(Pack-1))) ? &Trail : nullptr);
		if(TracePatrols() && Walked>.01 && StepCount%30==0)
			UE_LOG(LogTemp,Display,TEXT("PatrolMotion night=%d site=%d index=%d step=%.2f"),
				int32(bNight),Scout.HordeSite,I,Walked);
	}
}

// Three times a second outside a fight, put away the companies left behind
// and settle new ones. In the open they appear beyond the distance at which
// creatures are drawn. Among trees they step out from behind the trunks.
void ADBGameMode::StepPacks()
{
	if(!World->bFrontier || !DBPatrols::PacksEnabled() || Hero->Rules.State==HeroState::Dead) return;
	const double Sky=Darkness(*World,bNight);
	if(InFight())
	{
		// Time to breathe before the next company picks up the trail.
		PackCalm=int32(FMath::Lerp(14.,6.,Sky)*TicksPerSecond);
		Stalking=0;
		return;
	}
	if(PackCalm>0) --PackCalm;
	const FVector Here=Hero->GetActorLocation();
	const bool Arrived=FVector::DistSquared2D(Here,PackLooked)>FMath::Square(5000.);
	constexpr int32 Beat=20;
	if(!Arrived && StepCount%Beat) return;
	const FVector Went=(Here-PackLooked)*FVector(1.,1.,0.);
	PackHeading=!Arrived && Went.SizeSquared()>FMath::Square(60.) ? Went.GetSafeNormal() : FVector::ZeroVector;
	PackLooked=Here;
	const bool InWood=World->WoodCover(Here)>85;
	const double Dark=Gloom(Sky,Here);
	const int32 RestTicks=int32(FMath::Lerp(InWood ? 90. : 150.,45.,Dark)*TicksPerSecond);

	int32 Near=0,Awake=0;
	for(const ADBMonster* M:Monsters)
		if(M->Alive() && FVector::DistSquared2D(M->GetActorLocation(),Here)<FMath::Square(9000.)) ++Near;
	constexpr int32 PackCount=UE_ARRAY_COUNT(Packs);
	TArray<int32,TInlineAllocator<PackCount>> Ready;
	TArray<TPair<double,int32>,TInlineAllocator<PackCount>> Scent;
	for(int32 Pack=0;Pack<PackCount;++Pack)
	{
		const auto* Members=RankMembers.Find(FIntPoint(DBPatrols::PackSite,DBPatrols::PackRank+Pack));
		if(!Members) continue;
		int32 Living=0;
		bool Calm=true,Shown=false;
		double Closest=DBL_MAX;
		FVector Leader=Here;
		for(int32 I:*Members)
		{
			const ADBMonster& M=*Monsters[I];
			Shown|=!M.IsHidden();
			if(!M.Alive()) continue;
			++Living;
			Calm&=!M.Rules.InFight();
			const double D=FVector::DistSquared2D(M.GetActorLocation(),Here);
			if(D<Closest) { Closest=D; Leader=M.GetActorLocation(); }
		}
		if(Living)
		{
			// At dawn the night's companies slip away once out of sight.
			const bool Late=Gloom(Sky,Leader)+.1<Packs[Pack].Dusk;
			const double Leash=Arrived || Late ? 8800. : 15000.;
			if(!Calm || Closest<FMath::Square(Leash))
			{
				++Awake;
				PackRest.Add(Pack,RestTicks);
				if(!Late && (Packs[Pack].Wood ? InWood : Sky>.5)) Scent.Emplace(Closest,Pack);
				continue;
			}
			for(int32 I:*Members)
			{
				FDBMonsterRecord Gone=Monsters[I]->Capture();
				Gone.bDead=true;
				Gone.Health=0.f;
				Monsters[I]->Apply(Gone,Hero->Record.Level,bNight);
			}
			PackRest.Add(Pack,0);
		}
		else if(int32* Pause=PackRest.Find(Pack)) *Pause-=Beat;
		if(!Shown && PackRest.FindRef(Pack)<=0) Ready.Add(Pack);
	}

	// In the forest one company at a time comes for the hero by day, and up
	// to three once it is fully dark. In open country they only do so at night.
	Stalking=0;
	if(PackCalm<=0 && Grace==0 && !Safe() && !World->InLamplight(Here) && !World->InArena(Here,8.))
	{
		Scent.Sort([](const TPair<double,int32>& A,const TPair<double,int32>& B) { return A.Key<B.Key; });
		const int32 Hunters=1+FMath::RoundToInt(2.*Dark);
		for(int32 I=0;I<FMath::Min(Hunters,Scent.Num());++I) Stalking|=1u<<Scent[I].Value;
	}

	const int32 MostPacks=FMath::RoundToInt(InWood ? 4.+4.*Dark : 3.+3.*Dark);
	const int32 MostNear=FMath::RoundToInt(InWood ? 12.+10.*Dark : 9.+9.*Dark);
	if(Ready.IsEmpty() || Awake>=MostPacks) return;
	TArray<FDBMonsterRecord> Homes;
	for(const ADBMonster* M:Monsters)
		if(M->Alive() && FVector::DistSquared2D(M->GetActorLocation(),Here)<FMath::Square(20000.)) Homes.Add(M->Capture());

	// After fast travel fill the whole neighbourhood at once. Otherwise look
	// for one place at a time, mostly in the direction of travel.
	for(int32 Try=0;Try<(Arrived ? 48 : 6) && Awake<MostPacks && !Ready.IsEmpty();++Try)
	{
		const double Course=PackHeading.IsNearlyZero() || PackDice.FRand()<.25f
			? PackDice.FRandRange(0.f,360.f) : PackHeading.Rotation().Yaw+PackDice.FRandRange(-48.f,48.f);
		const bool Lurk=InWood && !Arrived && (Try&1);
		const double Range=Lurk ? PackDice.FRandRange(4800.f,7600.f) :
			Arrived ? PackDice.FRandRange(4300.f,8300.f) : PackDice.FRandRange(9100.f,12300.f);
		const FVector Axis=FRotator(0.,Course,0.).Vector();
		FVector Centre=Here+Axis*Range;
		if(FMath::Max(FMath::Abs(Centre.X),FMath::Abs(Centre.Y))>395000.) continue;
		Centre.Z=World->Elevation(Centre.X,Centre.Y);
		// The two road battles and the forest hollows keep their own numbers.
		if(FVector::DistSquared2D(Centre,World->Stops[26].Position)<FMath::Square(9500.) ||
			FVector::DistSquared2D(Centre,World->Stops[27].Position)<FMath::Square(9500.) ||
			DBDeepwood::LairGap(Centre.X,Centre.Y)<3000. || DBFlooded(*World,Centre)) continue;
		bool Lane=false;
		for(const FVector& Side:{FVector(0.,0.,0.),FVector(1300.,0.,0.),FVector(-1300.,0.,0.),FVector(0.,1300.,0.),FVector(0.,-1300.,0.)})
			Lane|=World->RoadWear(Centre+Side)>20;
		if(Lane) continue;
		const bool Wood=World->WoodCover(Centre)>85;
		const double Shade=Gloom(Sky,Centre);
		// Prefer the darkest company this place allows, so that nightfall
		// brings out worse things instead of only more of the same.
		int32 Pick=INDEX_NONE;
		double Best=-1.;
		for(int32 Pack:Ready)
		{
			const auto& Plan=Packs[Pack];
			if(Plan.Wood!=Wood || Plan.Dusk>Shade || Near+Plan.Count>MostNear) continue;
			const double Score=Plan.Dusk+PackDice.FRandRange(0.f,.75f);
			if(Score>Best) { Best=Score; Pick=Pack; }
		}
		if(Pick==INDEX_NONE) continue;
		const auto& Plan=Packs[Pick];
		const FVector Walk=FRotator(0.,World->Stops[DBPatrols::PackSite].Yaw,0.).Vector();
		const FVector Eye=Here+FVector(0.,0.,170.);
		int32 Placed=0;
		const auto& Members=RankMembers.FindChecked(FIntPoint(DBPatrols::PackSite,DBPatrols::PackRank+Pick));
		for(int32 K=0;K<Members.Num();++K) for(int32 Attempt=0;Attempt<6;++Attempt)
		{
			const double Turn=(K+PackDice.FRandRange(-.12f,.12f))*UE_TWO_PI/Members.Num();
			const double Reach=Members.Num()==1 ? 0. : PackDice.FRandRange(480.f,690.f);
			FVector P=Centre+FVector(FMath::Cos(Turn),FMath::Sin(Turn),0.)*Reach;
			P.Z=World->Elevation(P.X,P.Y);
			// Nothing may appear in plain sight at this range.
			if(Lurk && !AttackBlocked(Eye,P+FVector(0.,0.,110.))) continue;
			FClearance Gap;
			if(!OpenPatch(*World,Here,P,Walk,Homes,Gap) || DBFlooded(*World,P)) continue;
			ADBMonster& M=*Monsters[Members[K]];
			FDBMonsterRecord Enemy=M.Capture();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=PackDice.GetUnsignedInt();
			const int32 Tougher=Plan.Tier==2 ? PackDice.RandRange(2,5) : Plan.Tier==1 ? PackDice.RandRange(0,3) : PackDice.RandRange(-2,0);
			Enemy.Level=FMath::Clamp(Hero->Record.Level+Tougher,1,30);
			Enemy.Home=Enemy.Location=P;
			Enemy.Yaw=PackDice.FRandRange(-180.f,180.f);
			Enemy.Health=1.e9f;
			Enemy.bDead=Enemy.bReturning=false;
			M.Apply(Enemy,Hero->Record.Level,bNight);
			M.Rules.Health=M.Rules.MaxHealth=FMath::RoundToFloat(M.Rules.MaxHealth*DBPatrols::PackHealth(Pick+1,bNight));
			Homes.Add(Enemy);
			++Placed;
			break;
		}
		if(!Placed) continue;
		Ready.Remove(Pick);
		Near+=Placed;
		++Awake;
		PackRest.Add(Pick,RestTicks);
		if(TracePatrols())
			UE_LOG(LogTemp,Display,TEXT("PackPlaced night=%d pack=%d tier=%d size=%d wood=%d range=%.0f awake=%d near=%d arrived=%d"),
				int32(bNight),Pick,Plan.Tier,Placed,int32(Wood),Range,Awake,Near,int32(Arrived));
		if(!Arrived) break;
	}
}
