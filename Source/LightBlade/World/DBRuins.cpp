// The graveyard at Bonewood, the fallen cloister at Veiled Ruins, the mossy arch
// and the rapids on the Alder Water, and the broken gateway on Blackthorn Moor,
// after Graveyard Revenant, Veiled Ruin Wraith, Forest Ruins and Stream and
// Ruined Road and the Lantern Patrol. DBRuinsPlan.h decides where everything goes.
// Start with -PlainRuins to see the land without it.

#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "World/DBRuinsPlan.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace DBRuinSite
{
	using namespace DBRuins;

	constexpr int32 GraveStop=23,CloisterStop=25,MoorStop=27;
	constexpr int32 GrowthKinds=int32(EGrowth::Count),Covers=int32(ECover::Count);
	constexpr double RiverLap=160.;      // as Overlap in DBWaters.cpp

	UMaterialInterface* Town(const TCHAR* Name)
	{
		return DBAssets::Find<UMaterialInterface>(FString(TEXT("Towns/Buildings/Materials/"))+Name);
	}
	FVector Spot(const FPoint& P) { return FVector(P.X,P.Y,P.Z); }
	FPoint From(const FVector& P) { FPoint Out; Out.X=P.X; Out.Y=P.Y; Out.Z=P.Z; return Out; }

	struct FLand
	{
		TFunction<double(double,double)> Height;
		TFunction<bool(double,double,double)> Free;
		double Elevation(double X,double Y) const { return Height(X,Y); }
		bool Clear(double X,double Y,double Room) const { return Free(X,Y,Room); }
	};
	struct FSprout { const TCHAR* Mesh; int32 Far; };
	constexpr FSprout Sprouts[]={
		{TEXT("HauntedTrees/StaticMeshes/deadtree0"),42000},{TEXT("HauntedTrees/StaticMeshes/haunted0"),42000},{TEXT("HauntedTrees/StaticMeshes/haunted2"),42000},
		{TEXT("GiantTrees/StaticMeshes/ancient0"),42000},{TEXT("GiantTrees/StaticMeshes/ancient2"),42000},{TEXT("GiantTrees/StaticMeshes/canopy0"),42000},
		{TEXT("GiantTrees/StaticMeshes/canopy2"),42000},{TEXT("GiantTrees/StaticMeshes/titan0"),90000},
		{TEXT("GiantTrees/StaticMeshes/fernbig0"),5200},{TEXT("GiantTrees/StaticMeshes/fernbig1"),4200},{TEXT("GiantTrees/StaticMeshes/ivybed"),6500},
		{TEXT("GiantTrees/StaticMeshes/creeper0"),5200},{TEXT("GiantTrees/StaticMeshes/mosstuft0"),3200},{TEXT("GiantTrees/StaticMeshes/tangle0"),4200},
		{TEXT("GiantTrees/StaticMeshes/tangle1"),4200},{TEXT("GiantTrees/StaticMeshes/rootscan0"),4200},{TEXT("GiantTrees/StaticMeshes/rootscan1"),4200},
		{TEXT("GiantTrees/StaticMeshes/log0"),7600},{TEXT("GiantTrees/StaticMeshes/debris0"),3000},{TEXT("GiantTrees/StaticMeshes/litter0"),3400},
		{TEXT("GiantTrees/StaticMeshes/shrub0"),6000}};
	static_assert(UE_ARRAY_COUNT(Sprouts)==GrowthKinds);
}

bool ADBWorld::HasRuins() const
{
	using namespace DBRuinSite;
	if(RuinsKnown<0)
		RuinsKnown=bFrontier && !FParse::Param(FCommandLine::Get(),TEXT("PlainRuins")) && Town(TEXT("M_town_stone")) &&
			Town(TEXT("M_town_wood")) && Town(TEXT("M_town_iron")) ? 1 : 0;
	return RuinsKnown==1;
}

// Ground that the forest leaves to the graveyard and to the arch by the stream.
bool ADBWorld::InRuins(const FVector& P) const
{
	if(!HasRuins()) return false;
	if(DBRuins::NoTree(P.X,P.Y)) return true;
	if(!Stops.IsValidIndex(DBRuinSite::GraveStop)) return false;
	const FStop& Site=Stops[DBRuinSite::GraveStop];
	const FVector Local=FRotator(0.,-Site.Yaw,0.).RotateVector(P-Site.Position);
	return DBRuins::InGraveyard(Local.X,Local.Y);
}

// Called for every reach of every river. True: the steps of water are laid here instead.
bool ADBWorld::TakeRapids(const FReach& Reach)
{
	if(!DBRuins::OnRapids(Reach.Start.X,Reach.Start.Y) || !DBRuins::OnRapids(Reach.End.X,Reach.End.Y) || !HasRuins()) return false;
	RuinStream.Add(Reach);
	return true;
}

void ADBWorld::DressRuins()
{
	using namespace DBRuinSite;
	if(!HasRuins()) return;
	const double Begun=FPlatformTime::Seconds();
	const bool Fast=FParse::Param(FCommandLine::Get(),TEXT("FastFrontier"));

	FLand Land;
	Land.Height=[this](double X,double Y){ return double(Elevation(X,Y)); };
	Land.Free=[this](double X,double Y,double Room)
	{
		for(int32 K=0;K<9;++K)
		{
			const double R=K==8 ? 0. : Room,A=K*UE_DOUBLE_PI/4.;
			const FVector P(X+R*FMath::Cos(A),Y+R*FMath::Sin(A),0.);
			if(RoadMask[DBFrontier::Index(P.X,P.Y)]>60 || WaterDepth(FVector(P.X,P.Y,Elevation(P.X,P.Y)))>0.) return false;
		}
		const FVector Here(X,Y,0.);
		const FIntPoint Home=DBFrontier::Cell(Here);
		for(int32 A=-1;A<=1;++A) for(int32 B=-1;B<=1;++B)
			if(const auto* Near=Trunks.Find(Home+FIntPoint(A,B)))
				for(const FObstacle& Tree:*Near)
					if(FVector2D::DistSquared(FVector2D(X,Y),Tree.Centre)<FMath::Square(double(Tree.Radius)+Room)) return false;
		return true;
	};
	TPlanner<FLand> Planner(Land);
	if(Stops.IsValidIndex(GraveStop)) Planner.Graveyard(From(Stops[GraveStop].Position),Stops[GraveStop].Yaw);
	if(Stops.IsValidIndex(CloisterStop)) Planner.Cloister(From(Stops[CloisterStop].Position),Stops[CloisterStop].Yaw);
	if(Stops.IsValidIndex(MoorStop)) Planner.Moor(From(Stops[MoorStop].Position),Stops[MoorStop].Yaw);
	const bool Stream=RuinStream.Num()>3;
	if(Stream)
	{
		std::vector<TPlanner<FLand>::FBend> River;
		for(const FReach& R:RuinStream) River.push_back({From(R.Start),R.StartBank.Size2D()-RiverLap});
		River.push_back({From(RuinStream.Last().End),RuinStream.Last().EndBank.Size2D()-RiverLap});
		Planner.Arch(River);
	}
	else UE_LOG(LogTemp,Warning,TEXT("Ruins: the Alder Water has moved. The mossy arch stays out."));
	const FPlan& Plan=Planner.Plan;

	// Masonry, planks and iron: one component a part, one section a surface.
	UMaterialInterface* Finish[Covers]={Town(TEXT("M_town_stone")),Town(TEXT("M_town_wood")),Town(TEXT("M_town_iron"))};
	int32 Triangles=0;
	auto Piece=[&](const FPoint& Origin,double See,bool Shadow)
	{
		auto* Made=NewObject<UProceduralMeshComponent>(this);
		Made->SetupAttachment(RootComponent);
		Made->SetRelativeLocation(Spot(Origin));
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(Shadow);
		Made->SetCullDistance(float(Fast ? See*.7 : See));
		return Made;
	};
	for(const FPart& Part:Plan.Parts)
	{
		auto* Made=Piece(Part.Origin,Part.See,Part.Shadow);
		int32 Section=0;
		for(int32 S=0;S<Covers;++S)
		{
			const FSkin& Skin=Part.Skin[S];
			const int32 Count=int32(Skin.Points.size());
			if(Skin.Faces.empty()) continue;
			TArray<FVector> Points,Normals;
			TArray<FVector2D> UV,Dye;
			TArray<FProcMeshTangent> Tangents;
			TArray<int32> Faces;
			Points.Reserve(Count); Normals.Reserve(Count); UV.Reserve(Count); Dye.Reserve(Count); Tangents.Reserve(Count);
			for(int32 I=0;I<Count;++I)
			{
				Points.Add(Spot(Skin.Points[I]));
				Normals.Add(Spot(Skin.Normals[I]));
				UV.Emplace(Skin.U[I],Skin.V[I]);
				Dye.Emplace(Skin.TU[I],Skin.TV[I]);
				Tangents.Emplace(Spot(Skin.Along[I]),false);
			}
			Faces.Append(Skin.Faces.data(),int32(Skin.Faces.size()));
			Triangles+=Faces.Num()/3;
			Made->CreateMeshSection(Section,Points,Faces,Normals,UV,Dye,TArray<FVector2D>(),TArray<FVector2D>(),TArray<FColor>(),Tangents,false);
			Made->SetMaterial(Section++,Finish[S]);
		}
		Made->RegisterComponent();
	}

	// The stepped stream, with the same surface as the other rivers.
	UMaterialInterface* Surface=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Water"));
	if(!Surface) Surface=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Current"));
	for(const FSheet& Sheet:Plan.Sheets)
	{
		auto* Made=Piece(Sheet.Origin,60000.,false);
		const int32 Count=int32(Sheet.Points.size());
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV,Flow;
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		for(int32 I=0;I<Count;++I)
		{
			Points.Add(Spot(Sheet.Points[I]));
			Normals.Add(Spot(Sheet.Normals[I]));
			UV.Add(FVector2D(Points.Last())/720.);
			Flow.Emplace(Sheet.Across[I],Sheet.Down[I]);
			Colours.Add(FColor(uint8(Sheet.Depth[I]),uint8(Sheet.Broken[I]),0,255));
			Tangents.Add(FProcMeshTangent(1.f,0.f,0.f));
		}
		Faces.Append(Sheet.Faces.data(),int32(Sheet.Faces.size()));
		Made->CreateMeshSection(0,Points,Faces,Normals,UV,Flow,TArray<FVector2D>(),TArray<FVector2D>(),Colours,Tangents,false);
		Made->SetMaterial(0,Surface);
		Made->RegisterComponent();
	}
	if(Stream)
	{
		// Wading follows the new water, and the log bridges can be walked.
		RiverReaches.RemoveAll([this](const FReach& R)
		{
			return RuinStream.ContainsByPredicate([&R](const FReach& Old){ return Old.Start.Equals(R.Start,1.) && Old.End.Equals(R.End,1.); });
		});
		for(const FPool& Pool:Plan.Pools) RiverReaches.Add({Spot(Pool.Start),Spot(Pool.End),Spot(Pool.StartBank),Spot(Pool.EndBank)});
		for(const FBridge& Bridge:Plan.Bridges)
		{
			FDeck Deck;
			Deck.Start=Spot(Bridge.Start);
			Deck.Way=FVector2D(Spot(Bridge.End)-Deck.Start).GetSafeNormal();
			Deck.Length=FVector::Dist2D(Deck.Start,Spot(Bridge.End));
			Deck.StartZ=Bridge.Start.Z; Deck.EndZ=Bridge.End.Z;
			Deck.Half=Bridge.Half; Deck.Crown=Bridge.Crown; Deck.Apron=100.;
			Decks.Add(Deck);
		}
	}

	TArray<FTransform> Poses[GrowthKinds];
	for(const FGrowth& G:Plan.Growths)
		Poses[int32(G.Kind)].Emplace(FRotator(G.Pitch,G.Yaw,G.Roll),Spot(G.Foot),FVector(G.Scale));
	int32 Grown=0,Missing=0;
	for(int32 K=0;K<GrowthKinds;++K)
	{
		if(Poses[K].IsEmpty()) continue;
		auto* Mesh=DBAssets::Find<UStaticMesh>(FString(TEXT("World/Deepwood/"))+Sprouts[K].Mesh);
		if(!Mesh) { ++Missing; continue; }
		const bool Tree=K<=int32(EGrowth::Redwood);
		auto* Layer=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batches.Add(FString::Printf(TEXT("Ruins%d"),K),Layer);
		Layer->SetupAttachment(RootComponent);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->SetStaticMesh(Mesh);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetCastShadow((Tree || K==int32(EGrowth::Log)) && !Fast);
		const int32 Far=Fast ? Sprouts[K].Far*7/10 : Sprouts[K].Far;
		Layer->SetCullDistances(Far*8/10,Far);
		// Value 0 tells the giant bark how wet this tree stands.
		Layer->NumCustomDataFloats=1;
		Layer->RegisterComponent();
		Layer->AddInstances(Poses[K],false,true);
		for(int32 I=0;I<Poses[K].Num();++I) Layer->SetCustomDataValue(I,0,.3f,I==Poses[K].Num()-1);
		Grown+=Poses[K].Num();
	}
	for(const FStopper& Bar:Plan.Stoppers) AddTree(Spot(Bar.At),float(Bar.Radius),float(Bar.Height));
	for(const FLampPost& Lamp:Plan.Lamps) Waylamp(Spot(Lamp.At)-FVector(0.,0.,7.),Lamp.Yaw);

	// Last of all, so that no other stop changes its number.
	if(Stream) Stops.Add({TEXT("Mosswater Arch"),FVector(ArchX,ArchY,Elevation(ArchX,ArchY)),float(ArchYaw)});
	UE_LOG(LogTemp,Display,TEXT("Ruins: %d parts with %d triangles, %d plants and trees, %d missing models, %d pools, %d log bridges, %.0f ms"),
		int32(Plan.Parts.size()),Triangles,Grown,Missing,int32(Plan.Pools.size()),int32(Plan.Bridges.size()),1000.*(FPlatformTime::Seconds()-Begun));
}
