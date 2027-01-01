#include "Encounters/DBGameMode.h"
#include "Encounters/DBPatrols.h"
#include "Encounters/DBOutlaws.h"
#include "Encounters/DBTitans.h"

#include "DBAssets.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "World/DBSpiderLair.h"
#include "World/DBTitanArenas.h"
#include "World/DBWorld.h"
#include "Engine/World.h"

using namespace dblade;

namespace
{
	// Existing solo records keep their indices, including in old encounter snapshots.
	constexpr int FirstPack=21;
	struct FOutrider { Species Wood,Moor; int X,Y,Rank; };
	constexpr FOutrider Horde[]={
		{Species::Wolf,Species::Wolf,1460,-342,0},
		{Species::Bark,Species::Spinner,1660,493,0},
		{Species::Spineback,Species::Wolf,2350,-915,1},
		{Species::Knight,Species::Knight,2480,125,1},
		{Species::Wolf,Species::Bark,2780,1030,1},
		{Species::Spinner,Species::Wolf,3420,-1260,2},
		{Species::Wendigo,Species::Wendigo,3590,-317,2},
		{Species::Wolf,Species::Knight,3910,766,2},
		{Species::Knight,Species::Spineback,4440,1450,3},
		{Species::Graveyard,Species::Wolf,4620,-1140,3},
		{Species::Wolf,Species::Bark,4900,320,3}
	};
	constexpr int PackSize=UE_ARRAY_COUNT(Horde);
	static_assert(FirstPack+2*PackSize==DBPatrols::First);
}

void ADBGameMode::Hunt()
{
	if (!World->bFrontier || InFight()) return;
	for (int I=0;I<Monsters.Num();++I)
	{
		if (!Monsters[I]->Alive() || DBPatrols::PackOf(Monsters[I]->Rank)) continue;
		// Village sites 17–19 and the overlook at 22 have no dedicated solo hunt.
		Travel(I>=FirstPack ? Monsters[I]->HordeSite : I<16 ? I+1 : I<18 ? I+4 : I+5);
		ADBHud::Notify(this,EDBPanel::Info,Monsters[I]->Title(),TEXT("Click to attack. Right-click when the enemy flashes. Hold left-click for skills."));
		return;
	}
	ADBHud::Notify(this,EDBPanel::Info,TEXT("The roads are clear"),TEXT("Press H to return and B to rest for another hunt."));
}

void ADBGameMode::FillWilds()
{
	struct FNest { Species Kind; float X, Side; };
	const FNest Nests[] = {
		{ Species::Rootcoil, 14000.f, 420.f }, { Species::Rootcoil, 20500.f, -380.f },
		{ Species::Rootcoil, 24500.f, -420.f }, { Species::Weaver, 27500.f, 300.f },
		{ Species::Rootcoil, 31500.f, -350.f }, { Species::Weaver, 36500.f, -200.f },
		{ Species::Rootcoil, 38500.f, 320.f },
	};
	TArray<FDBMonsterRecord> Records;
	if (World->bFrontier)
	{
		for (int I=1;I<FMath::Min(17,World->Stops.Num());++I)
		{
			const auto& Site=World->Stops[I];
			FDBMonsterRecord Enemy;
			Enemy.Id=FGuid::NewGuid();
			constexpr Species Day[]={Species::Rootcoil,Species::Bark,Species::Boar,Species::Golem,
				Species::Drake,Species::Stag,Species::Croc,Species::Crawler,Species::Cat,Species::Toad,
				Species::Centipede,Species::Walker,Species::Wendigo,Species::Queen,Species::Wolf,Species::Spinner};
			constexpr Species Night[]={Species::Grub,Species::Wolf,Species::Spinner,Species::Crawler,
				Species::Golem,Species::Cat,Species::Moss,Species::Croc,Species::Bark,Species::Boar,
				Species::Stag,Species::Wendigo,Species::Drake,Species::Queen,Species::Walker,Species::Weaver};
			const int Habitat=(I-1)%UE_ARRAY_COUNT(Day);
			Enemy.Species=static_cast<uint8>(bNight?Night[Habitat]:Day[Habitat]);
			Enemy.Seed=Enemy.Id.A;
			Enemy.Level=FMath::Clamp(Hero->Record.Level+(I%4)-2+(bNight?1:0),1,30);
			Enemy.Home=Site.Position+FRotator(0,Site.Yaw,0).Vector()*1850;
			Enemy.Home.Z=World->Elevation(Enemy.Home.X,Enemy.Home.Y);
			Enemy.Yaw=Site.Yaw+180;
			// The queen waits in front of her eggs and looks at the way in.
			if(I==14 && World->HasSpiderLair())
			{
				const FVector2D Nest=DBSpiderLair::Spot(39.5,1.);
				Enemy.Home=FVector(Nest.X,Nest.Y,World->Elevation(Nest.X,Nest.Y));
				Enemy.Yaw=DBSpiderLair::Yaw+180.;
			}
			if(DBPatrols::Enabled())
				DBPatrols::PlaceRoadHunt(*World,I,Enemy,Hero->GetActorLocation(),bNight,Outings);
			// The great ones share their ground with nobody.
			if(World->InArena(Enemy.Home,8.))
			{
				Enemy.Home=Site.Position+FRotator(0,Site.Yaw,0).RotateVector(FVector(-3400.,2900.,0.));
				Enemy.Home.Z=World->Elevation(Enemy.Home.X,Enemy.Home.Y);
			}
			Enemy.Location=Enemy.Home;
			Enemy.Health=1.e9f;
			Records.Add(Enemy);
		}
		SetMonsters(Records);
		return;
	}
	for (const FNest& Nest : Nests)
	{
		FDBMonsterRecord Record;
		Record.Id = FGuid::NewGuid();
		Record.Species = static_cast<uint8>(Nest.Kind);
		Record.Seed = static_cast<int64>((static_cast<uint64>(Record.Id.A) << 31) ^ Record.Id.C);
		Rng Random(static_cast<uint64>(Record.Seed));
		const LevelBand Band = BandFor(Hero->Record.Level, Outings == 0, Nest.X > 33000.f ? 2 : 0, bNight, 1, 30);
		// The first walk stays inside the level 3 to 5 band.
		Record.Level = Outings == 0 ? FMath::Min(RollLevel(Band, Random), Hero->Record.Level) : RollLevel(Band, Random);
		Record.Home = Record.Location = DBPath::OnGround(Nest.X, Nest.Side);
		Record.Yaw = Nest.Side > 0.f ? -120.f : 120.f;
		Record.Health = 1.e9f; // clamped to full when it is applied
		Records.Add(Record);
	}
	SetMonsters(Records);
}

void ADBGameMode::SetMonsters(const TArray<FDBMonsterRecord>& Original)
{
	// Older profiles and encounter snapshots have sixteen hunts. Preserve their order and kills.
	TArray<FDBMonsterRecord> Records=Original;
	if (World->bFrontier && World->Stops.Num()>=22 && Records.Num()==16)
	{
		for (int I=20;I<=21;++I)
		{
			const auto& Site=World->Stops[I];
			auto& Enemy=Records.AddDefaulted_GetRef();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=Enemy.Id.A;
			Enemy.Species=static_cast<uint8>(I==20?Species::Knight:Species::Sorcerer);
			Enemy.Level=FMath::Clamp(Hero->Record.Level+1+(bNight?1:0),1,30);
			Enemy.Home=Site.Position+FVector(1850,0,0);
			Enemy.Home.Z=World->Elevation(Enemy.Home.X,Enemy.Home.Y);
			Enemy.Location=Enemy.Home;
			Enemy.Yaw=180;
			Enemy.Health=1.e9f;
		}
	}
	if (World->bFrontier && World->Stops.Num()>=26 && Records.Num()==18)
	{
		const Species Haunts[]={bNight?Species::Graveyard:Species::Spineback,
			Species::Reaper,bNight?Species::Ghoul:Species::Wraith};
		for (int I=0;I<UE_ARRAY_COUNT(Haunts);++I)
		{
			const auto& Site=World->Stops[23+I];
			auto& Enemy=Records.AddDefaulted_GetRef();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=Enemy.Id.A;
			Enemy.Species=static_cast<uint8>(Haunts[I]);
			Enemy.Level=FMath::Clamp(Hero->Record.Level+(bNight?1:0),1,30);
			Enemy.Home=Site.Position+FRotator(0,Site.Yaw,0).Vector()*1850;
			Enemy.Home.Z=World->Elevation(Enemy.Home.X,Enemy.Home.Y);
			Enemy.Location=Enemy.Home;
			Enemy.Yaw=Site.Yaw+180;
			Enemy.Health=1.e9f;
		}
	}
	// Saves from before the three great places were built still have hunts inside them.
	if (World->bFrontier && World->HasArenas()) for (FDBMonsterRecord& Enemy : Records)
	{
		if (Enemy.bDead || DBTitans::IsLord(Enemy.Pack)) continue;
		for (int32 Site=0;Site<DBTitanArenas::Count;++Site)
		{
			const bool Lives=DBTitanArenas::Inside(Site,Enemy.Home,8.);
			if (!Lives && !DBTitanArenas::Inside(Site,Enemy.Location,2.)) continue;
			if (Lives)
			{
				const FVector2D Out=DBTitanArenas::Spot(Site,FMath::Max(29.,DBTitanArenas::Sites[Site].Wide+9.),-34.);
				Enemy.Home=FVector(Out.X,Out.Y,World->Elevation(Out.X,Out.Y));
			}
			Enemy.Location=Enemy.Home;
			Enemy.bReturning=false;
			UE_LOG(LogTemp,Display,TEXT("Arena %d: moved %s out of it"),Site,*Enemy.Id.ToString());
		}
	}
	const bool Patrols=World->bFrontier && World->Stops.Num()>=28 && DBPatrols::Enabled();
	if (World->bFrontier && World->Stops.Num()>=28 && Records.Num()==FirstPack)
	{
		for (int Bank=0;Bank<2;++Bank) for(const auto& Member:Horde)
		{
			auto& Enemy=Records.AddDefaulted_GetRef();
			Enemy.Id=FGuid::NewGuid();
			Enemy.Seed=Enemy.Id.A;
			Enemy.Species=static_cast<uint8>(Bank?Member.Moor:Member.Wood);
			Enemy.Level=FMath::Clamp(Hero->Record.Level-2+Member.Rank/2+(bNight?1:0),1,30);
			if(Patrols && bNight)
				Enemy.Level=FMath::Clamp(Hero->Record.Level+1+Member.Rank/2,1,30);
			Enemy.Home=World->Stops[26+Bank].Position+FVector(Member.X,Member.Y+(Bank?Member.X*.29:0.),0);
			Enemy.Home.Z=World->Elevation(Enemy.Home.X,Enemy.Home.Y);
			Enemy.Location=Enemy.Home;
			Enemy.Yaw=180.+FMath::RadiansToDegrees(FMath::Atan2(double(Member.Y),double(Member.X)));
			Enemy.Health=1.e9f;
		}
	}
	// Append once to a fresh outing or a legacy save. Later loads and fight
	// restores keep each saved patrol's identity, position, wounds and kills.
	if(Patrols && Records.Num()==DBPatrols::First)
		DBPatrols::Populate(*World,Records,Hero->GetActorLocation(),Hero->Record.Level,bNight,Outings);
	if(Patrols && DBPatrols::PacksEnabled() && !Records.ContainsByPredicate([](const FDBMonsterRecord& R) { return R.Pack>0 && !DBOutlaws::IsBand(R.Pack) && !DBTitans::IsLord(R.Pack); }))
	{
		DBPatrols::AddPacks(Records,Hero->Record.Level);
		PackRest.Reset();
		PackLooked=FVector(1.e9);
	}
	if(Patrols && DBPatrols::PacksEnabled())
	{
		DBOutlaws::AddBands(*World,Records,Hero->Record.Level);
		DBTitans::AddTitans(Records,Hero->Record.Level);
		TitansTold=0;
		BandLooked=FVector(1.e9);
	}
	if(Records.Num()) PackDice.Initialize(int32(Records.Last().Seed));
	PackMembers.Reset();
	RankMembers.Reset();
	for (int32 I = 0; I < Records.Num(); ++I)
	{
		FIntPoint Group(INDEX_NONE,INDEX_NONE);
		if(World->bFrontier && I>=FirstPack)
		{
			Group=I<DBPatrols::First
				? FIntPoint(26+(I-FirstPack)/PackSize,Horde[(I-FirstPack)%PackSize].Rank)
				: Records[I].Pack>0 ? FIntPoint(DBPatrols::PackSite,DBPatrols::PackRank+Records[I].Pack-1)
				: DBPatrols::Group(*World,Records[I].Home);
		}
		// Body, equipment and animation clips can differ with species or role.
		if (Monsters.IsValidIndex(I) && (static_cast<uint8>(Monsters[I]->Rules.Kind) != Records[I].Species ||
			Monsters[I]->HordeSite!=Group.X || Monsters[I]->Rank!=Group.Y))
		{
			Monsters[I]->Destroy();
			Monsters[I] = GetWorld()->SpawnActor<ADBMonster>();
		}
		if (!Monsters.IsValidIndex(I)) Monsters.Add(GetWorld()->SpawnActor<ADBMonster>());
		Monsters[I]->Terrain=World;
		// Apply constructs the outfit, including the pack-specific helmet.
		Monsters[I]->HordeSite=Group.X;
		Monsters[I]->Rank=Group.Y;
		Monsters[I]->Apply(Records[I], Hero->Record.Level, bNight);
		if(World->bFrontier && I>=FirstPack)
		{
			auto& M=*Monsters[I];
			PackMembers.FindOrAdd(M.HordeSite).Add(I);
			RankMembers.FindOrAdd(FIntPoint(M.HordeSite, M.Rank)).Add(I);
			const float HealthScale=Records[I].Pack>0 ? DBPatrols::PackHealth(Records[I].Pack,bNight) : I>=DBPatrols::First ? (bNight?.52f:.70f) : M.Rules.Kind==Species::Wendigo?.65f:.33f;
			M.Rules.MaxHealth=FMath::RoundToFloat(M.Rules.MaxHealth*HealthScale);
			M.Rules.Health=FMath::Min(M.Rules.Health,M.Rules.MaxHealth);
		}
	}
	while (Monsters.Num() > Records.Num()) Monsters.Pop()->Destroy();
}
