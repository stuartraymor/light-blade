#include "World/DBWorld.h"
#include "World/DBDeepwood.h"
#include "World/DBFrontierLayout.h"
#include "Settlement/DBHavenSquare.h"
#include "Async/ParallelFor.h"
#include "CoreGlobals.h"
#include "HAL/PlatformTime.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

using namespace DBFrontier;

namespace
{
	// The grazed strip between the wheat and the cart road is visible
	// all the way to the coppice. Follow its curves with low windrows
	// that persist past the rolling tile and instanced tuft cutoffs.
	double GreenvaleWidth(double D)
	{
		return 915.+1890.*FMath::SmoothStep(1200.,6800.,D);
	}

	double GreenvaleCover(double D,double W)
	{
		if(D< -510. || D>11000.) return 0.;
		// Leave the wheat plot, smithy apron, tower and house clear.
		if((D<3260. && W<-835.) || (D>2850. && D<4290. && FMath::Abs(W)>1110.) ||
			(D>4320. && D<5520. && W>340. && W<1460.)) return 0.;
		const double Outer=1.-FMath::SmoothStep(.78,1.,FMath::Abs(W)/GreenvaleWidth(D));
		return Outer*FMath::SmoothStep(-510.,-130.,D)*(1.-FMath::SmoothStep(9550.,11000.,D));
	}

	void GreenvalePasture(ADBWorld& Land,const TArray<FBox>& Farms,const TArray<uint8>& Roads)
	{
		if(!Land.Stops.IsValidIndex(6)) return;
		const FCartway* Lane=nullptr;
		for(const auto& Route:Cartways) if(Route.Stop==6) Lane=&Route;
		if(!Lane) return;
		auto* Wind=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTile"));
		if(!Wind) return;
		const auto& Site=Land.Stops[6];
		const FVector Axis=FRotator(0,Site.Yaw,0).Vector(),Across(-Axis.Y,Axis.X,0);
		const FVector Anchor=Site.Position+Axis*4500.;
		TArray<FVector> V,Normals;
		TArray<int32> Faces;
		TArray<FColor> Colour;
		constexpr int MaxVertices=150000;
		V.Reserve(MaxVertices);Normals.Reserve(MaxVertices);
		Faces.Reserve(MaxVertices);Colour.Reserve(MaxVertices);
		FRandomStream Hay(662791);
		for(double Row=-510.;Row<11000.;)
		{
			const double Far=FMath::SmoothStep(1200.,6800.,Row);
			const double Step=32.+54.*Far;
			const double Reach=GreenvaleWidth(Row);
			const double Start=Row;
			Row+=Step;
			for(double Col=-Reach;Col<Reach && V.Num()<MaxVertices;Col+=Step)
			{
				const double D=Start+Hay.FRand()*Step;
				const double W=Col+Hay.FRand()*Step;
				if(Hay.FRand()>=GreenvaleCover(D,W)) continue;
				const double Margin=FMath::Abs(W-Lane->Centre(D))-Lane->Width(D)*146.;
				if(D<Lane->End+350. && Margin<.40*Step) continue;
				const FVector P=Site.Position+Axis*D+Across*W;
				if(Roads[Index(P.X,P.Y)]>32 || Farms.ContainsByPredicate(
					[&](const FBox& Area){return Area.IsInsideXY(P);})) continue;
				const double Verge=FMath::SmoothStep(0.,177.,Margin+FMath::Max(0.,D-Lane->End));
				const double Sweep=ValeSweep(P);
				const FVector Flow=ValeWind(Sweep);
				const double Rise=FMath::PerlinNoise2D(FVector2D(D*.0013,W*.0038));
				const double Growth=FMath::Clamp(.56+.43*Rise+.32*Sweep,.12,1.);
				const double Straw=FMath::Clamp(.70+.31*Sweep-.51*Rise+Hay.FRandRange(-.14f,.14f),.1,1.);
				const double H=(24.+35.*Growth)*(1.+.48*Far)*(.29+.71*Verge)*Hay.FRandRange(.67f,1.17f);
				const double Tint=Hay.FRandRange(.73f,1.f)*(.77+.23*Growth);
				const FColor Foot(uint8((34+29*Straw)*Tint),uint8(47*Tint),uint8(14*Tint),0);
				const FColor Tip(uint8((71+106*Straw)*Tint),uint8((92+47*Straw)*Tint),uint8((23+33*Straw)*Tint));
				const double Twist=Hay.FRandRange(-1.18f,1.18f);
				const FVector Fan=Across*FMath::Cos(Twist)+Axis*FMath::Sin(Twist);
				const FVector Normal=(FVector::UpVector-Flow*.42+Fan*.21).GetSafeNormal();
				// Stagger the bases and hug the actual slope even at the
				// broad end of a spray. Budget one triangle per blade.
				for(int J=0;J<5;++J)
				{
					const double F=(J-2.)*.19;
					FVector Base=P+Fan*(Step*F)+Axis*(Step*Hay.FRandRange(-.21f,.21f));
					Base.Z=Land.Elevation(Base.X,Base.Y)-3.;
					Base-=Anchor;
					const double Length=H*Hay.FRandRange(.52f,1.16f);
					const FVector Bend=Flow*(Length*(.34+.27*Sweep))+Fan*(Length*F);
					const FVector Wing=Fan*(Step*Hay.FRandRange(.042f,.087f));
					const int I=V.Num();
					V.Append({Base-Wing,Base+Wing,Base+Bend+FVector(0,0,Length)});
					Faces.Append({I,I+2,I+1});
					Normals.Append({Normal,Normal,Normal});
					Colour.Append({Foot,Foot,Tip});
				}
			}
		}
		if(V.IsEmpty()) return;
		auto* Lea=NewObject<UProceduralMeshComponent>(&Land);
		Lea->SetupAttachment(Land.GetRootComponent());
		Lea->SetRelativeLocation(Anchor);
		Lea->SetCanEverAffectNavigation(false);
		Lea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lea->SetCastShadow(false);
		Lea->SetCullDistance(16400.f);
		Lea->CreateMeshSection(0,V,Faces,Normals,TArray<FVector2D>(),Colour,TArray<FProcMeshTangent>(),false);
		Lea->SetMaterial(0,Wind);
		Lea->RegisterComponent();
		UE_LOG(LogTemp,Display,TEXT("Greenvale pasture triangles=%d"),Faces.Num()/3);
	}

	// These two grids have different radii. Only generate the crescent that
	// entered the window, and retire the opposite edge in one tree update.
	struct FMeadowDelta
	{
		TArray<FTransform> Added;
		TArray<FIntPoint> Cells;
#if !UE_BUILD_SHIPPING
		int32 RemovedCount=0;
#endif

		template<class Predicate>
		void Apply(UHierarchicalInstancedStaticMeshComponent& Layer,TArray<FIntPoint>& Live,Predicate Keep)
		{
			check(Live.Num()==Layer.GetInstanceCount() && Cells.Num()==Added.Num());
			TArray<int32> Gone;
			for(int32 I=Live.Num()-1; I>=0; --I)
			{
				if(Keep(Live[I])) continue;
				Gone.Add(I);
				Live.RemoveAtSwap(I,1,EAllowShrinking::No);
			}
			if(Gone.IsEmpty() && Added.IsEmpty()) return;
#if !UE_BUILD_SHIPPING
			RemovedCount=Gone.Num();
#endif
			const bool AutoBuild=Layer.bAutoRebuildTreeOnInstanceChanges;
			Layer.bAutoRebuildTreeOnInstanceChanges=false;
			if(!Gone.IsEmpty()) Layer.RemoveInstances(Gone,true);
			if(!Added.IsEmpty()) Layer.AddInstances(Added,false,true,false);
			Live.Append(Cells);
			Layer.bAutoRebuildTreeOnInstanceChanges=AutoBuild;
			Layer.BuildTreeIfOutdated(true,false);
			check(Live.Num()==Layer.GetInstanceCount());
		}
	};

	struct FBladeCell
	{
		FVector P;
		int X,Y;
		float Patch,Bloom,Straw,Shade,Height,Thick,Verge,GroundScale,Wood,Dryness,Overlap,Sweep;
		bool Vale,ByTrail;
		float GradeX,GradeY;
	};

	struct FBladeTile
	{
		TArray<FBladeCell> Roots;
		FVector Anchor;
		UProceduralMeshComponent* Mesh=nullptr;
		TArray<FVector> Blades,BladeNormals;
		TArray<FVector2D> RootXY,RootZ;
		TArray<FColor> Pigment;
		TArray<int32> Indices;
		// UV0.xy + UV1.x store the vector FROM the plant root in cm. Every
		// vertex of a plant (including its flowers) shrinks to that same point.
		void RecordRoot(const FVector& Base)
		{
			for(int32 I=RootXY.Num();I<Blades.Num();++I)
			{
				const FVector Delta=Blades[I]-Base;
				RootXY.Emplace(Delta.X,Delta.Y);
				RootZ.Emplace(Delta.Z,0.);
			}
		}
		void Blade(FVector Root,FVector Tip,FVector Lean,FVector Wing,FColor Dye,const FVector& Base,bool bSeedHead=false,double Arc=.22)
		{
			const int J=Blades.Num();
			// Taper and twist the flag leaf as it bends. Keep the broad
			// seed heads and petals on their original stems and wind weights.
			const FVector Knee=Root+(Tip-Root)*.58+Lean*Arc;
			const FVector Mid=bSeedHead ? Wing*.64 : Wing*.45+FVector(-Wing.Y,Wing.X,0.)*.12;
			Blades.Append({Root-Wing,Root+Wing,Knee-Mid,Knee+Mid,Tip+Lean});
			RecordRoot(Base);
			Indices.Append({J,J+2,J+1,J+1,J+2,J+3,J+2,J+4,J+3});
			const FVector Normal=(FVector::UpVector-Lean.GetSafeNormal()*.56).GetSafeNormal();
			for(int K=0;K<5;++K)
			{
				const float Tone=K<2 ? .66f : K<4 ? .86f : 1.f;
				const uint8 Bend=bSeedHead || K==4 ? 255 : K<2 ? 0 : 102;
				Pigment.Emplace(uint8(Tone*Dye.R),uint8(Tone*Dye.G),uint8(Tone*Dye.B),Bend);
				BladeNormals.Add(Normal);
			}
		}
		// Short blades need only a single triangle. They occupy the space between
		// tussocks, including the transition from the tall stalks to the trail.
		void Shoot(const FVector& P,const FVector& Reach,const FVector& Wing,FColor Tint)
		{
			const int J=Blades.Num();
			Blades.Append({P-Wing,P+Wing,P+Reach});
			RecordRoot(P);
			Indices.Append({J,J+2,J+1});
			const FVector N=(FVector::UpVector*2.-Reach.GetSafeNormal()).GetSafeNormal();
			BladeNormals.Append({N,N,N});
			const FColor RootColour(uint8(Tint.R*.68),uint8(Tint.G*.68),uint8(Tint.B*.68),0);
			Tint.A=128;
			Pigment.Append({RootColour,RootColour,Tint});
		}

		// A shallow folded leaf follows the local slope. Alpha is wind
		// displacement in M_WindgrassTile, so keep the fallen leaves still.
		void FallenLeaf(FVector Root,FVector Reach,FVector Wing,const FVector& Grade,FColor Tint)
		{
			const int I=Blades.Num();
			Root.Z+=4.7; // shoot origins are 2.5 cm below the landscape
			Reach.Z=(Reach|Grade)+.6;
			Wing.Z=(Wing|Grade);
			const FVector Mid=Root+Reach*.43;
			const FVector N=(FVector::UpVector-Grade).GetSafeNormal();
			const FVector Fold=Wing.GetSafeNormal()*.25;
			Blades.Append({Root,Mid-Wing,Mid+FVector(0,0,1.4),Mid+Wing*.85,Root+Reach});
			RecordRoot(Root);
			BladeNormals.Append({N,(N-Fold).GetSafeNormal(),N,(N+Fold).GetSafeNormal(),N});
			Indices.Append({I,I+2,I+1,I,I+3,I+2,I+2,I+4,I+1,I+2,I+3,I+4});
			const FColor Edge(Tint.R*2/3,Tint.G*2/3,Tint.B*2/3,0);
			Tint.A=0;
			Pigment.Append({Edge,Edge,Tint,Edge,Tint});
		}

		void Upload()
		{
			if(!Mesh) return;
			Mesh->SetWorldLocation(Anchor,false,nullptr,ETeleportType::TeleportPhysics);
			if(Blades.IsEmpty()) Mesh->ClearAllMeshSections();
			else Mesh->CreateMeshSection(0,Blades,Indices,BladeNormals,RootXY,RootZ,
				TArray<FVector2D>(),TArray<FVector2D>(),Pigment,TArray<FProcMeshTangent>(),false);
		}
	};
}

void ADBWorld::RefreshMeadow(const FVector& At)
{
	// Ten-metre tiles with a small dead band to prevent repeated uploads at a seam.
	const FIntPoint Prev=MeadowCentre;
	auto NextAxis=[this](double P,int32 Old)
	{
		return bHasMeadow && FMath::Abs(P-Old*1000.)<630. ? Old : FMath::RoundToInt(P/1000.);
	};
	MeadowCentre=FIntPoint(NextAxis(At.X,Prev.X),NextAxis(At.Y,Prev.Y));
	if(bHasMeadow && MeadowCentre==Prev) return;
#if !UE_BUILD_SHIPPING
	// One sample per window change. Upload and tree times are game-thread
	// submission costs only. Do not flush render work or wait for HISM builds.
	static const bool TraceMeadow=FParse::Param(FCommandLine::Get(),TEXT("MeadowTiming"));
	auto MeadowClock=[](){return TraceMeadow ? FPlatformTime::Seconds() : 0.;};
	const double WindowStart=MeadowClock();
#endif
	const bool HadWindow=bHasMeadow;
	bHasMeadow=true;
	if(!HadWindow && bFrontier) GreenvalePasture(*this,FarmClearings,RoadMask);
	const int CX=MeadowCentre.X*10,CY=MeadowCentre.Y*10;
	const int OldX=Prev.X*10,OldY=Prev.Y*10;
	// Use a local mean so continuous woodland between the named stops has
	// its own atmospheric transition too.
	float Cover=0;
	for (int A=-1;A<=1;++A) for (int B=-1;B<=1;++B)
		Cover+=ForestMask[Index(At.X+A*1150.,At.Y+B*1150.)];
	ForestWeight=InTown(At) ? 0.f : .58f*FMath::SmoothStep(36.f,185.f,Cover/9.f);
	for (int I:{2,7,9,12,13,14,17,20,21,23,24,25,26})
		if (Stops.IsValidIndex(I))
			ForestWeight=FMath::Max(ForestWeight,float(1.-FMath::SmoothStep(3800.,19500.,FVector::Dist2D(At,Stops[I].Position))));
	const bool Deepwood=HasDeepwood();
	if(Deepwood) ForestWeight=FMath::Max(ForestWeight,float(FMath::SmoothStep(.02,.45,DBDeepwood::Depth(At))));
	HighWeight=FMath::SmoothStep(14500.f,35500.f,float(At.Z));

	// Reject distant settlements once per window instead of once per plant.
	// Loose props reach farther than the 81 m grass radius: half a 7 m
	// grid step, twelve full steps, jitter and the outermost cluster offset.
	constexpr double ReachCM=350.+12.*700.+315.+166.;
	const double CentreX=CX*100.,CentreY=CY*100.;
	TArray<const FBox*,TInlineAllocator<8>> LocalFarms;
	for(const auto& Area:FarmClearings)
	{
		if(Area.Max.X<CentreX-ReachCM || Area.Min.X>CentreX+ReachCM ||
			Area.Max.Y<CentreY-ReachCM || Area.Min.Y>CentreY+ReachCM) continue;
		LocalFarms.Add(&Area);
	}
	auto InFarm=[&LocalFarms](const FVector& Point)
	{
		for(const FBox* Area:LocalFarms) if(Area->IsInsideXY(Point)) return true;
		return false;
	};
	const bool NearAlder=Stops.IsValidIndex(AlderStop) && FVector::Dist2D(At,Stops[AlderStop].Position)<16500.;
	TArray<int32,TInlineAllocator<5>> LocalPaving;
	for(int StopIndex:{3,4,7,8,16})
	{
		if(!Stops.IsValidIndex(StopIndex)) continue;
		const FVector& Site=Stops[StopIndex].Position;
		if(Site.X+7000.<CentreX-ReachCM || Site.X-1200.>CentreX+ReachCM ||
			FMath::Abs(Site.Y-CentreY)>ReachCM+1100.) continue;
		LocalPaving.Add(StopIndex);
	}
	const FString Names[]={TEXT("grass0"),TEXT("grass1"),TEXT("grass_dry0"),TEXT("weed0"),TEXT("buttercup"),TEXT("daisy"),TEXT("bellflower"),TEXT("grass2")};
	FMeadowDelta Rows[UE_ARRAY_COUNT(Names)];
	// Weight by the plant's world position, so both retained and regenerated
	// cells get the same cover. The gate is off the main Vale trail.
	const bool HasGate=Stops.IsValidIndex(22);
	const bool HasMoor=Stops.IsValidIndex(27);
	const FVector Gate=HasGate ? Stops[22].Position+FRotator(0,Stops[22].Yaw,0).RotateVector(FVector(15500,4050,0))
		: FVector::ZeroVector;
	const FVector Through=HasGate ? FRotator(0,Stops[22].Yaw+8.,0).Vector() : FVector::ForwardVector;
	const FVector ValeAxis=HasGate ? FRotator(0,Stops[22].Yaw,0).Vector() : FVector::ForwardVector;
	const FVector Moor=HasMoor ? Stops[27].Position : FVector::ZeroVector;
	const bool HasPines=Stops.IsValidIndex(26);
	const FVector Pines=HasPines ? Stops[26].Position+FRotator(0,Stops[26].Yaw,0).Vector()*2350. : FVector::ZeroVector;
	// The checkpoint also sits under dense canopy. Apply its verge mask
	// in world space so a renewed tile and retained tufts always agree.
	const bool NearTrail=Stops.IsValidIndex(2) &&
		FVector::DistSquared2D(Stops[2].Position,FVector(CentreX,CentreY,0.))<FMath::Square(17600.);
	const bool NearGreenvale=Stops.IsValidIndex(6) &&
		FVector::DistSquared2D(Stops[6].Position,FVector(CentreX,CentreY,0.))<FMath::Square(17400.);
	const FVector FarmAxis=NearGreenvale ? FRotator(0,Stops[6].Yaw,0).Vector() : FVector::ForwardVector;
	auto Lush=[](const FVector& P,const FVector& Centre,double Core,double Outside)
	{
		return float(1.-FMath::SmoothStep(Core*Core,Outside*Outside,FVector::DistSquared2D(P,Centre)));
	};
	const FCartway* Lane=nullptr;
	FVector Origin=FVector::ZeroVector,Forward=FVector::ZeroVector;
	for (const auto& Track:Cartways)
	{
		if (!Stops.IsValidIndex(Track.Stop)) continue;
		const auto& S=Stops[Track.Stop];
		const FVector Axis=FRotator(0,S.Yaw,0).Vector();
		const double D=(At-S.Position)|Axis;
		if (D<Track.Start-9200 || D>Track.End+9200 || FMath::Abs((At-S.Position)|FVector(-Axis.Y,Axis.X,0))>9200) continue;
		Lane=&Track;Origin=S.Position;Forward=Axis;break;
	}

	// Loose scree, sheltering shrubs and rotting wood extend beyond the
	// authored groves. Use world cells so returning to a slope restores it.
	const FString Understory[]={TEXT("rock_moss_set_02"),TEXT("boulder_01"),TEXT("shrub_03"),
		TEXT("fern_02"),TEXT("root_cluster_01"),TEXT("dead_tree_trunk_02")};
	FMeadowDelta Loose[UE_ARRAY_COUNT(Understory)];
	const int GX=FMath::RoundToInt(CX/7.),GY=FMath::RoundToInt(CY/7.);
	const int LastGX=FMath::RoundToInt(OldX/7.),LastGY=FMath::RoundToInt(OldY/7.);
	for (int Y=GY-12;Y<=GY+12;++Y) for(int X=GX-12;X<=GX+12;++X)
	{
		if(HadWindow && FMath::Abs(X-LastGX)<=12 && FMath::Abs(Y-LastGY)<=12) continue;
		FRandomStream Drift(int32(uint32(X)*2654435761u ^ uint32(Y)*2246822519u ^ 39u));
		const FVector Centre(X*700.+Drift.FRandRange(-315,315),Y*700.+Drift.FRandRange(-315,315),0);
		if (InFarm(Centre) || InTown(Centre) || RoadMask[Index(Centre.X,Centre.Y)]>18) continue;
		const float Bank=.5f+.5f*FMath::PerlinNoise2D(FVector2D(Centre)*.00063);
		if (Drift.FRand()>Bank*.52f) continue;
		const bool Forest=ForestMask[Index(Centre.X,Centre.Y)]>95;
		const int Patchwork=Index(Centre.X,Centre.Y);
		const int Type=Elevation(Centre.X,Centre.Y)>31600 || (SnowMask.IsValidIndex(Patchwork) && SnowMask[Patchwork]>150) ? 1 :
			Forest ? Drift.RandRange(2,5) : Drift.RandRange(0,2);
		const int Count=Type==5 ? 1 : Drift.RandRange(2,4);
		const double Direction=Drift.FRandRange(-180,180);
		for(int J=0;J<Count;++J)
		{
			FVector P=Centre+FVector(Drift.FRandRange(-166,166),Drift.FRandRange(-95,95),0);
			P.Z=Elevation(P.X,P.Y);
			if(InFarm(P) || P.Z<540 || RoadMask[Index(P.X,P.Y)]>24 || FMath::Abs(P.Z-Elevation(P.X+120,P.Y))>71) continue;
			if(Lane)
			{
				const double D=(P-Origin)|Forward;
				if(D>Lane->Start-220 && D<Lane->End+220 &&
					FMath::Abs((P.Y-Origin.Y)*Forward.X-(P.X-Origin.X)*Forward.Y-Lane->Centre(D))<320) continue;
			}
			bool InLane=false;
			for(const auto& Stop:Stops)
			{
				const FVector Delta=P-Stop.Position;
				if(Delta.SizeSquared2D()>FMath::Square(5000.)) continue;
				const FVector Axis=FRotator(0,Stop.Yaw,0).Vector();
				if(FMath::Abs(Delta.Y*Axis.X-Delta.X*Axis.Y)<490) {InLane=true;break;}
			}
			if(InLane) continue;
			const float Scale=Drift.FRandRange(.42f,.91f)/(1.f+.34f*J);
			const int K=J>0 && Type==1 ? 0 : Type;
			Loose[K].Cells.Emplace(X,Y);
			// Embed the wider shrub stems into the downhill edge. The
			// imported clump has disconnected low branches on steeper banks.
			const double Sink=K<2 ? 16. : K==2 && NearGreenvale ?
				4.+7.*Lush(P,Stops[6].Position,5200.,7900.) : 4.;
			Loose[K].Added.Emplace(FRotator(0,Direction+Drift.FRandRange(-38,38),0),
				P-FVector(0,0,Sink*Scale),FVector(Scale,Scale,Scale*(K<2?.66:.93)));
		}
	}
#if !UE_BUILD_SHIPPING
	const double UnderstoryReady=MeadowClock();
#endif
	for(int K=0;K<int(UE_ARRAY_COUNT(Understory));++K)
	{
		auto& Layer=Batches.FindOrAdd(TEXT("Understory_")+Understory[K]);
		if(!Layer)
		{
			Layer=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Layer->SetupAttachment(RootComponent);
			if(K==3)
			{
				// Share the authored banks' validated mesh (or fallback) on
				// this world without retaining any UObject across reloads.
				const auto Banks=Batches.FindRef(TEXT("Slope_fern_02"));
				Layer->SetStaticMesh(Banks ? Banks->GetStaticMesh().Get() : FrontierFern());
			}
			else Layer->SetStaticMesh(DBAssets::Mesh(Understory[K]));
			Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Layer->SetCastShadow(K==1);
			Layer->SetCullDistances(4800,6750);
			Layer->RegisterComponent();
		}
		if(K==3 && !Loose[K].Added.IsEmpty()) FitFrontierFern(Layer->GetStaticMesh(),Loose[K].Added);
		Loose[K].Apply(*Layer,MeadowCells.FindOrAdd(Understory[K]),[=](FIntPoint P)
		{
			return FMath::Abs(P.X-GX)<=12 && FMath::Abs(P.Y-GY)<=12;
		});
	}
#if !UE_BUILD_SHIPPING
	const double UnderstoryApplied=MeadowClock();
#endif
	// A 5x5 ring of fixed, world-aligned meshes. Only recycle tiles that
	// exited the window. Retained blades keep their wind phase and velocity.
	constexpr int Side=5;
	FBladeTile Tiles[Side*Side];
	TArray<FBladeTile*,TInlineAllocator<Side*Side>> Incoming;
	MeadowTiles.SetNum(Side*Side);
	UMaterialInterface* RollingGrass=nullptr;
	for(int Y=-2;Y<=2;++Y) for(int X=-2;X<=2;++X)
	{
		const FIntPoint T=MeadowCentre+FIntPoint(X,Y);
		if(HadWindow && FMath::Abs(T.X-Prev.X)<=2 && FMath::Abs(T.Y-Prev.Y)<=2) continue;
		const int Slot=((T.Y%Side+Side)%Side)*Side+(T.X%Side+Side)%Side;
		auto& Mesh=MeadowTiles[Slot];
		if(!Mesh)
		{
			Mesh=NewObject<UProceduralMeshComponent>(this);
			Mesh->SetupAttachment(RootComponent);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			if(!RollingGrass)
			{
				RollingGrass=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassRolling"));
				if(!RollingGrass) RollingGrass=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTile"));
			}
			Mesh->SetMaterial(0,RollingGrass);
			// Rolling blades already collapse to zero at 17.25 m. Allow
			// 10 m for the corner, height variation and wind, then skip
			// submitting the fully collapsed back rows to the GPU.
			if(RollingGrass && RollingGrass->GetFName()==FName(TEXT("M_WindgrassRolling")))
				Mesh->SetCullDistance(2725.f);
			Mesh->RegisterComponent();
		}
		FBladeTile& Tile=Tiles[(Y+2)*Side+X+2];
		Tile.Mesh=Mesh;
		Tile.Roots.Reserve(100);
		Incoming.Add(&Tile);
		Tile.Anchor=FVector(T.X*1000.,T.Y*1000.,Elevation(T.X*1000.,T.Y*1000.));
		// Only incoming tiles require buffers. The lush areas use additional
		// one-triangle leaves in the existing sections, never more mesh draws.
		const bool Dense=(HasGate && FVector::DistSquared2D(Tile.Anchor,Gate)<FMath::Square(11900.)) ||
			(HasMoor && FVector::DistSquared2D(Tile.Anchor,Moor)<FMath::Square(15300.));
		const bool PineFloor=HasPines && FVector::DistSquared2D(Tile.Anchor,Pines)<FMath::Square(9200.);
		const bool ValeFloor=HasGate && FVector::DistSquared2D(Tile.Anchor,Stops[22].Position)<FMath::Square(14350.);
		const int Capacity=Dense ? 16800 : ValeFloor ? 12800 : PineFloor ? 12200 : 8000;
		Tile.Blades.Reserve(Capacity);
		Tile.RootXY.Reserve(Capacity);
		Tile.RootZ.Reserve(Capacity);
		Tile.BladeNormals.Reserve(Capacity);
		Tile.Pigment.Reserve(Capacity);
		Tile.Indices.Reserve(Dense ? 22500 : (ValeFloor || PineFloor) ? 18600 : 13500);
	}
	// The new square's street is paved wider than the old one.
	const double HavenRoad=DBHaven::Ready() ? 630. : 380.;
	// Sample the painted roads continuously. Nearest-neighbour samples of
	// the two metre raster used to cut rectangular holes out of the sward.
	auto TrackWear=[&](const FVector& P)
	{
		const double X=FMath::FloorToDouble(P.X/200.)*200.;
		const double Y=FMath::FloorToDouble(P.Y/200.)*200.;
		const float A=float((P.X-X)*.005),B=float((P.Y-Y)*.005);
		auto Row=[&](double North)
		{
			return FMath::Lerp(float(RoadMask[Index(X,North)]),float(RoadMask[Index(X+200.,North)]),A);
		};
		return FMath::Lerp(Row(Y),Row(Y+200.),B);
	};
#if !UE_BUILD_SHIPPING
	const double TilesReady=MeadowClock();
#endif
	// A separate low grass layer extends past the seed heads. Sample it on
	// a coarser world grid so walking never relocates the surviving clumps.
	for (int Y=CY-81;Y<=CY+81;++Y) for (int X=CX-81;X<=CX+81;++X)
	{
		const int RangeSq=FMath::Square(X-CX)+FMath::Square(Y-CY);
		const bool LowLayer=(Y%2==0 && (X+Y/2)%2==0);
		if (RangeSq>(LowLayer ? 81*81 : 47*47)) continue;
		const int OldRange=HadWindow ? FMath::Square(X-OldX)+FMath::Square(Y-OldY) : MAX_int32;
		const int U=X-CX+25,V=Y-CY+25;
		FBladeTile* Tile=(U>=0 && U<50 && V>=0 && V<50) ? &Tiles[(V/10)*Side+U/10] : nullptr;
		const bool Sow=Tile && Tile->Mesh;
		const bool NewGrass=RangeSq<=47*47 && OldRange>47*47;
		const bool NewSward=LowLayer && OldRange>81*81;
		if(!NewGrass && !NewSward && !Sow) continue;
		FRandomStream R(int32(uint32(X)*73856093u ^ uint32(Y)*19349663u));
		FVector P(X*100+R.FRandRange(-48,48),Y*100+R.FRandRange(-48,48),0);
		// Hearthhaven's paved courtyard only. The outlying settlements share
		// InTown for combat but their own local tracks govern ground cover.
		if (FVector::DistSquared2D(P,FVector(225474,23718,0))<FMath::Square(5500.)
			&& (P.X>222850. || FMath::Abs(P.Y-23718.)<HavenRoad)) continue;
		bool Paved=false;
		for (int StopIndex:LocalPaving)
		{
			const FVector Offset=P-Stops[StopIndex].Position;
			if (Offset.X<=-1200 || Offset.X>=(StopIndex==3 ? 7000 : 4600) || FMath::Abs(Offset.Y)>=1100.) continue;
			const double Edge=StopIndex==16 ? 1100. : 620.+44.*FMath::PerlinNoise1D(Offset.X*.0035);
			if (FMath::Abs(Offset.Y)<Edge) { Paved=true; break; }
		}
		if (NearAlder && !Paved)
		{
			const FVector Offset=P-Stops[AlderStop].Position;
			if (Offset.X>-1500. && Offset.X<6200. && FMath::Abs(Offset.Y)<2500.) Paved=AlderWear(FVector2D(Offset))>.42;
		}
		if (Paved || InFarm(P) || OnRoomFloor(P)) continue;
		if (Deepwood)
		{
			// Grass gives way to litter as the crowns close. Decide from the
			// cell alone so a renewed tile and its kept tufts always agree.
			const double Deep=DBDeepwood::Depth(P);
			if(Deep>.02 && (((uint32(X)*2246822519u ^ uint32(Y)*3266489917u)>>12)&1023u)<
				1023.*FMath::SmoothStep(.02,.55,Deep)) continue;
			if(Deep>.02 && DBDeepwood::TrailGap(P.X,P.Y)<170.) continue;
		}
		const double RootElevation=Elevation(P.X,P.Y);
		P.Z=RootElevation-4;
		const int I=Index(P.X,P.Y);
		const float DX=Elevation(P.X+50,P.Y)-Elevation(P.X-50,P.Y);
		const float DY=Elevation(P.X,P.Y+50)-Elevation(P.X,P.Y-50);
		if (P.Z<350 || P.Z>32300 || DX*DX+DY*DY>64.f*64.f) continue;
		// Grass does not stand on lying snow.
		// Nor on the bare rims beside it, where the snow has only slid off.
		bool SnowBeside=false;
		for (int Corner=0; Corner<4 && !SnowBeside; ++Corner)
		{
			const int Beside=Index(P.X+(Corner&1 ? 320. : -320.),P.Y+(Corner&2 ? 320. : -320.));
			SnowBeside=SnowMask.IsValidIndex(Beside) && SnowMask[Beside]>150;
		}
		if (SnowBeside || (SnowMask.IsValidIndex(I) && SnowMask[I]>150)) continue;
		float Verge=1.f;
		bool ByTrail=false;
		if (Lane)
		{
			const FVector Delta=P-Origin;
			const double D=Delta|Forward;
			if (D>Lane->Start && D<Lane->End)
			{
				const double Offset=FMath::Abs(Delta.Y*Forward.X-Delta.X*Forward.Y-Lane->Centre(D))/Lane->Width(D)
					+345.*(1.-Lane->Fade(D));
				// Looking up a nearby trail must not advance the cell's plant RNG.
				if (Offset<127.+15.*FMath::PerlinNoise1D(D*.02)) continue;
				ByTrail=Offset<345.;
				Verge=float(FMath::SmoothStep(120.,263.,Offset));
			}
		}
		const FVector2D XY(P);
		const float Patch=.5f+.5f*FMath::PerlinNoise2D(XY*.0024);
		if(!ByTrail)
		{
			const float Wear=TrackWear(P)+47.f*(Patch-.5f);
			if(Wear>=156.f) continue;
			Verge=1.f-FMath::SmoothStep(38.f,158.f,Wear);
		}
		const float GateCover=HasGate ? Lush(P,Gate,6100.,11100.) : 0.f;
		const float MoorCover=HasMoor ? Lush(P,Moor,9000.,14500.) : 0.f;
		const float RoadPines=HasPines ? Lush(P,Pines,4550.,8400.) : 0.f;
		const float PineWeight=FMath::Max(RoadPines,
			NearTrail ? .68f*Lush(P,Stops[2].Position,4600.,8900.) : 0.f);
		const float Wood=PineWeight*Verge;
		if (GateCover>0.f)
		{
			const FVector ToGate=P-Gate;
			const double Across=FMath::Abs(ToGate.Y*Through.X-ToGate.X*Through.Y);
			const double Approach=FMath::Abs(ToGate|Through);
			// Low trampled grass under the arch, merging into the heath on
			// either side. Keep it continuous instead of cutting a bare strip.
			const double Tread=(1.-FMath::SmoothStep(60.,184.,Across))*
				(1.-FMath::SmoothStep(370.,1550.,Approach));
			Verge*=float(1.-.94*Tread);
		}
		// Windswept turf should reach the Vale arrival, not just the ruins.
		// Use continuous cover for the instance layer, keeping the additional
		// ribbon geometry below limited to the densest patches.
		// The grazed margins at Greenvale use shorter, greener clumps
		// than the Vale. Paved ground, farm bounds and the ruts have
		// already been discarded by the same mask as the regular tufts.
		const float Pasture=NearGreenvale ? Lush(P,Stops[6].Position,4300.,8600.)*Verge : 0.f;
		const float ValeFloor=HasGate ? Lush(P,Stops[22].Position,7900.,13600.) : 0.f;
		const float Meadow=FMath::Max(ValeFloor,.87f*Pasture);
		float Windrow=0.f;
		if(Pasture>0.f && RoadMask[I]<=32)
		{
			const FVector Offset=P-Stops[6].Position;
			Windrow=Pasture*float(GreenvaleCover(Offset|FarmAxis,Offset.Y*FarmAxis.X-Offset.X*FarmAxis.Y));
		}
		// Elongated crosswind bands in world space. A retained tuft gets
		// the same lean as the ribbons when its tile is recycled.
		const float Sweep=Meadow>0.f ? Meadow*ValeSweep(P) : 0.f;
		float Overlap=0.f;
		if(ValeFloor>0.f)
		{
			const FVector Local=P-Stops[22].Position;
			const double D=Local|ValeAxis,W=Local.Y*ValeAxis.X-Local.X*ValeAxis.Y;
			// The shorter shoots beyond the seed heads only replace
			// part of a tuft. Cross-fade over the last eight metres of
			// each shoulder, leaving the scattered grass beyond intact.
			const double Shoulder=RoadMask[I]<30 ? .55*ValeBankCover(D,W*.42) : 0.;
			Overlap=float(FMath::Max(ValeBankCover(D,W),Shoulder));
		}
		// Vary the moor sward with the same world-space noise used to
		// place the flowers. This changes the silhouette without more blades.
		const float HeathPatch=MoorCover*FMath::SmoothStep(.23f,.74f,Patch);
		const float PinePatch=Wood*FMath::SmoothStep(.24f,.78f,Patch);
		// Keep the forest floor low with patches of broad, raked blades between ferns.
		const float Thick=FMath::Max3(GateCover,.68f*MoorCover+.32f*HeathPatch,
			FMath::Max3(Meadow*(.25f+.31f*Patch),Wood*(.19f+.35f*Patch),Pasture*(.39f+.50f*Patch)))*Verge;
		const float GroundScale=.48f+.52f*Verge;
		// The low, broad grass2 and narrower grass0 share exactly the same
		// root in every fourth cell. Consolidate that pair in the two dense
		// fields, independently of the tile or direction of approach. Both
		// masks use world-space keys, including when the two rings renew on
		// different frames. Do not remove grass0 if grass2 was thinned.
		const uint32 RootKey=uint32(X)*2246822519u ^ uint32(Y)*3266489917u;
		auto RootMask=[RootKey](uint32 Kind){return (RootKey^(Kind*2654435761u))>>16;};
		// Wide dark fans under the pines are broken up by patches of
		// lighter litter. A thinned fan keeps the narrower tuft at its root.
		const bool BroadRoot=LowLayer && RootMask(7)>=FMath::Max3(Overlap*51700.,Wood*11800.,Windrow*18300.);
		const float MergeWeight=FMath::Max(Meadow*Verge,Wood);
		const bool MergeRoot=BroadRoot && (RootKey&65535u)<MergeWeight*48700.f;
		const FQuat Slope=(NewGrass || NewSward)
			? FQuat::FindBetweenNormals(FVector::UpVector,FVector(-DX,-DY,100.).GetSafeNormal())
			: FQuat::Identity;
		FQuat GrassSlope=Slope;
		if((Meadow>0.f || Wood>0.f) && (NewGrass || NewSward))
		{
			const FVector Flow=ValeWind(Sweep);
			// A forest grass2 fan can span two metres after scaling. A
			// whole-clump lean of .23 radians exposed its black basal edge
			// by ~20 cm. Keep roots on the slope and bend individual tips.
			const double Lean=Meadow*Verge*(.079+.061*Sweep)+Wood*(.009+.006*Patch);
			GrassSlope=Slope*FQuat(FVector(-Flow.Y,Flow.X,0.),Lean);
		}
		auto Tuft=[&](int Kind,double A,double B,float Span,float Height)
		{
			// Consume the same random sequence even when retaining the old instance.
			const float Yaw=R.FRandRange(0,360);
			const bool Grazed=ValeFloor>0.f && (Kind==7 || Kind==0);
			const float Tilt=(1.f-.79f*Thick)*(1.f-.92f*PineWeight)*(Grazed ? 1.f-.83f*ValeFloor : 1.f);
			const float Pitch=R.FRandRange(-6,6)*Tilt;
			const float Roll=R.FRandRange(-5,5)*Tilt;
			// The two broad fan meshes become flat strips at shoulder height.
			// Keep their length downwind but compress the cross section.
			const float CrossScale=Kind==7 ? .72f : Kind==3 ? .76f : Kind<=2 ? .91f : 1.f;
			// Avoid stretching the 31 cm grass2 plant across two metres
			// on Hollowpine. Narrow the wide basal triangles; the arched
			// sedges below cover the gaps between them at walking distance.
			const float Taper=(Kind==7 || Kind==0) ? RoadPines*Verge : 0.f;
			Span*=1.f-.27f*Taper;
			const float Width=Span*R.FRandRange(.62f,1.04f)*(1.f+.15f*Thick)*CrossScale;
			Height*=1.f+Taper*(.08f+.20f*Patch);
			if(!(Kind==7 ? NewSward : NewGrass)) return;
			if(Kind==7 && !BroadRoot) return;
			if(Kind==0 && (MergeRoot || (!LowLayer && RootMask(0)<Wood*(13300.+RoadPines*5600.)))) return;
			// Trade overlapping dark foot clumps for lighter distributed
			// blades. Keep flowers and the bent dry stems above the carpet.
			if(Windrow>0.f && Kind<4 && Kind!=2 &&
				RootMask(Kind)<Windrow*(Kind==0 ? 43800.f : 21000.f)) return;
			if(Kind==3 && PineWeight>0.f)
			{
				// Replace the broad weed0 fan with short, narrow bent sedges.
				// grass1 has 272 vs 96 source triangles, so leave more room
				// between its clumps and let litter show through the gaps.
				const uint32 Pick=RootMask(3);
				if(Pick<Wood*51800.) return;
				if(Pick<PineWeight*65536.f)
				{
					Kind=1;
					Height*=.58f;
				}
			}
			// Keep flowers but remove redundant clumps where the permanent
			// ribbons and moving grass overlap, independent of camera position.
			if (Overlap>0.f && Kind<=3)
			{
				// Retain thin dry stalks and all flowering plants. The short,
				// dark grass and weeds are covered by the bowed ribbons here.
				const float Thin=Kind==0 ? 58400.f : Kind==1 ? 36400.f : Kind==2 ? 36600.f : 57200.f;
				if (RootMask(Kind)<Overlap*Thin) return;
			}
			// Both centre tufts use the slope sample already taken for this
			// cell. Offset stems and flowers still follow their own ground.
			const double Soil=(Kind==0 || Kind==7) ? RootElevation : Elevation(A,B);
			const FVector Root(A,B,Soil-(Kind==7 ? 5.5 : 3.5));
			const FQuat Turn=FRotator(Pitch,Yaw,Roll).Quaternion();
			Rows[Kind].Cells.Emplace(X,Y);
			// Broad roots receive the terrain frame. The tip shader
			// supplies their sway without lifting the uphill basal edge.
			const FQuat& Grade=!Grazed && (Kind<=3 || Kind==7) ? GrassSlope : Slope;
			Rows[Kind].Added.Emplace(Grade*Turn,Root,FVector(Span,Width,Height));
		};
		if (LowLayer)
		{
			const float Fan=R.FRandRange(3.46f,4.58f)*GroundScale*(1.f+.34f*Thick+.16f*Wood-.10f*PinePatch);
			Tuft(7,P.X,P.Y,Fan*(MergeRoot ? 1.055f : 1.f),
				(1.16f+Patch+.63f*Thick)*GroundScale*(1.f-.29f*Wood-.16f*Meadow)*(MergeRoot ? 1.08f : 1.f));
		}
		if (RangeSq>47*47) continue;
		const float Bloom=.5f+.5f*FMath::PerlinNoise2D(FVector2D(P.X*.00155,P.Y*.00078));
		const bool Vale=Meadow>0.f;
		const float Dryness=Vale ? FMath::Lerp(.5f,ValeDryness(P),Meadow) : .5f;
		const float Shade=ForestMask[I]/255.f;
		const float Baseline=FMath::Lerp((.08f+.37f*Patch)*(1.f-Shade),
			FMath::Min(1.f,.14f+.39f*Patch+.61f*Dryness),Meadow);
		const float Straw=FMath::Lerp(Baseline,.25f+.43f*Patch,GateCover)+.22f*HeathPatch*Bloom+
			.29f*(Wood-PinePatch)*Bloom;
		const float Height=(.74f+.83f*Patch+(Vale ? .42f*(Bloom-.37f) : 0.f)+
			Thick*(.20f+.26f*Bloom))*GroundScale*(1.f+.21f*HeathPatch-.14f*MoorCover)*
			(1.f+.21f*(Dryness-.5f)+.29f*PinePatch-.44f*Wood+.24f*Sweep+Pasture*(.04f+.33f*Patch));
		// Place the understory and the seed heads on opposite halves of the
		// cell instead of making all the stems sprout from the same point.
		const float BaseWidth=R.FRandRange(2.34f,3.27f)*GroundScale*(1.f+.28f*Thick+.26f*Wood);
		Tuft(0,P.X,P.Y,BaseWidth,Height*R.FRandRange(.77f,1.43f)*(1.f-.27f*Wood-.18f*Meadow));
		if(Sow) Tile->Roots.Add(FBladeCell{P,X,Y,Patch,Bloom,Straw,Shade,Height,Thick,Verge,GroundScale,Wood,Dryness,Overlap,Sweep,Vale,ByTrail,
			DX*.01f,DY*.01f});
		if (!NewGrass || Verge<.19f) continue;
		const double Spread=ByTrail ? .22 : .77;
		const double A=P.X+(X*100.-P.X)*1.85*Spread;
		const double B=P.Y+(Y*100.-P.Y)*1.85*Spread;
		const int Head=R.FRand()<Straw ? 2 : (R.FRand()<.12f+.26f*Shade ? 3 : 1);
		const float HeadWidth=R.FRandRange(1.24f,2.13f)*GroundScale*(1.f+.26f*Thick);
		// Scattered old ochre stems catch the lantern light among the green.
		const bool OldStem=Head==1 && RootMask(1)<Wood*(7200.f+6200.f*Bloom);
		Tuft(OldStem ? 2 : Head,A,B,HeadWidth,Height*R.FRandRange(.77f,1.24f)*(1.f-.08f*Meadow-.19f*Sweep));

		// Bellflowers form drifts in cooler ground. Sunny margins carry
		// smaller mixed colonies of daisies and buttercups above the blades.
		const float Flowers=(.035f+(Vale ? .47f : .38f)*FMath::SmoothStep(.43f,.75f,Bloom)
			+(ByTrail ? .13f : 0.f))*(1.f-.57f*Shade);
		if (R.FRand()>=Flowers) continue;
		const int SpeciesIndex=(Bloom>.62f || Shade>.56f) ? 6 : (Patch>.5f ? 4 : 5);
		const int Count=R.RandRange(2,SpeciesIndex==6 ? 5 : 3);
		const float Radius=ByTrail ? 19.f : 44.f;
		for (int K=0;K<Count;++K)
		{
			const double FX=P.X+R.FRandRange(-Radius,Radius),FY=P.Y+R.FRandRange(-Radius,Radius);
			const float Size=(.72f+.47f*Height)*R.FRandRange(.86f,1.31f);
			Tuft(SpeciesIndex,FX,FY,Size*1.21f,Size);
		}
	}
	// Each job writes one tile in its original world-cell order. Elevation
	// reads only the stable height raster in frontier mode. Join before any
	// component updates so all replacement geometry lands in the same frame.
#if !UE_BUILD_SHIPPING
	const double RootsReady=MeadowClock();
#endif
	ParallelFor(Incoming.Num(),[&](int32 TileIndex)
	{
		FBladeTile* Tile=Incoming[TileIndex];
		const bool Hollowpine=HasPines && FVector::DistSquared2D(Tile->Anchor,Pines)<FMath::Square(9200.);
		for(const FBladeCell& CellData:Tile->Roots)
		{
			const auto& [P,X,Y,Patch,Bloom,Straw,Shade,Height,Thick,Verge,GroundScale,Wood,Dryness,Overlap,Sweep,Vale,ByTrail,GradeX,GradeY]=CellData;
			const FVector2D XY(P);
			FRandomStream SeedHeads(int32(uint32(X)*3133721u ^ uint32(Y)*486187739u));
			const bool Heath=Patch>.44f && Bloom>.54f && SeedHeads.FRand()<(Vale ? .49f : .2f+Shade*.2f);
			const float Gold=FMath::Clamp(.24f+Straw*.68f+SeedHeads.FRandRange(-.18f,.17f),0.f,1.f);
			// Soft pockets of olive shade vary with the existing ground cover.
			const float Tone=SeedHeads.FRandRange(.68f,1.f)*(1.f-.35f*Shade+.12f*Wood*Shade)*
				(Vale ? .67f+.31f*Dryness : 1.f)*(1.f-Wood*(.20f-.18f*Patch));
			const FColor Green(uint8(((Vale ? 29+40*Dryness : 43)+127*Gold)*Tone),uint8(((Vale ? 90 : 79)+55*Gold)*Tone),
				uint8(((Vale ? 28 : 19)+34*Gold)*Tone));
			// Distribute sixteen roots over a jittered grid per square metre.
			// Interleave full ribbons and short shoots. Vary the prevailing
			// direction in long waves so the tips read as a windblown field.
			const double Drift=Vale ? 0. : FMath::PerlinNoise2D(XY*.00087)*1.65+.41;
			const FVector Breeze=Vale ? ValeWind(Sweep) : FVector(cos(Drift),sin(Drift),0);
			const FColor Underleaf=Vale ? FColor(uint8(Green.R*.72),uint8(Green.G*.81),uint8(Green.B*.72)) : Green;
			const double Press=Vale ? FMath::Clamp(.53+.65*Sweep,.15,.93)*Verge : Wood*(.38+.35*Patch);
			const double Span=ByTrail ? 9.+14.*Verge : 25.;
			const FVector Centre(X*100.,Y*100.,0);
			// Pull a loose part of the carpet toward each random tuft.
			// The other roots still overlap adjacent cells over uneven ground.
			const FVector Source=ByTrail ? ((Vale || Wood>.25f) ? FMath::Lerp(P,Centre,double(Verge*.87f)) : P)
				: FMath::Lerp(Centre,P,.09+.24*Patch);
			const uint32 FrondMask=(uint32(X)*2654435761u ^ uint32(Y)*2246822519u)>>9;
			for(int K=0;K<16;++K)
			{
				const double A=SeedHeads.FRand()*UE_TWO_PI;
				const FVector Fan(cos(A),sin(A),0);
				const FVector Cross(-Fan.Y,Fan.X,0);
				const int Col=K%4,Row=K/4;
				const double JitterX=SeedHeads.FRandRange(-.49f,.49f);
				FVector Base=Source+FVector(Col-1.5+JitterX,Row-1.5+SeedHeads.FRandRange(-.49f,.49f),0)*Span;
				Base.Z=Elevation(Base.X,Base.Y)-2.5;
				Base-=Tile->Anchor;
				// Flatten an alternate set of leaves across the pine litter.
				// The shallow fan fills gaps without obscuring the pack's feet.
				// Choose one of each adjacent pair instead of repeating
				// alternating columns of identical upright fronds.
				if (Wood>.06f && (K%2)==int((FrondMask>>(K/2))&1u))
				{
					const double Fallen=Wood*(.62-.41*Patch);
					if(JitterX+.5 < Fallen*(Hollowpine ? .48 : 1.))
					{
						const double Reach=(12.+8.*Bloom+JitterX*6.)*Wood;
						const FColor Litter(uint8((73+54*Gold)*Tone),uint8((55+47*Patch)*Tone),uint8((21+21*Bloom)*Tone));
						Tile->FallenLeaf(Base,Fan*Reach,Cross*(Reach*.235),FVector(GradeX,GradeY,0),Litter);
					}
					else if(!Hollowpine)
					{
						const double Reach=(23.+13.*Patch+JitterX*9.)*Wood;
						const FColor Frond(uint8(Green.R*(.78+.23*Patch)),uint8(Green.G*.97),uint8(Green.B*.93));
						Tile->Shoot(Base,(Fan*.79+Breeze*.54)*Reach+FVector(0,0,Reach*(.22+.31*Bloom)),
							Cross*((2.5+1.6*Bloom+JitterX*1.2)*Wood),Frond);
					}
					else
					{
						const double Reach=(30.+16.*Patch+JitterX*11.)*Wood;
						const FVector SweepOut=(Fan*.79+Breeze*.54)*Reach;
						const double SlopeZ=SweepOut.X*GradeX+SweepOut.Y*GradeY;
						const FColor Frond(uint8(Green.R*(.59+.27*Patch)),uint8(Green.G*.97),uint8(Green.B*1.16));
						// Fold a pair of tapering leaves out from one buried
						// root. Vary the second leaf with the cell, independent
						// of the camera and the flower stream. Dropping a few
						// 272-triangle grass0 plants pays for these small fans.
						const FVector Tip=Base+FVector(0.,0.,Reach*(.39+.32*Bloom));
						const FVector Wing=Cross*((1.45+1.19*Bloom)*Wood);
						Tile->Blade(Base,Tip,SweepOut+FVector(0.,0.,SlopeZ),Wing,Frond,Base,false,.28);
						if(((FrondMask>>(K/2+8))&1u) && Verge>.44f)
						{
							FVector Sideways=SweepOut*.35+Cross*(Reach*(K%2 ? .66 : -.66));
							Sideways.Z=Sideways.X*GradeX+Sideways.Y*GradeY;
							const FVector LowTip=Base+FVector(0.,0.,Reach*(.28+.13*Patch));
							Tile->Blade(Base,LowTip,Sideways,Fan*(1.74*Wood),Frond,Base,false,.32);
						}
					}
				}
				// Keep a single broader shoot between the tall stalks. The
				// former overlapping dark triangles read as stubble on slopes.
				// Draw the same two random values to preserve the flower layout.
				if((Col+Row)%2)
				{
					const double H=Height*SeedHeads.FRandRange(12,28);
					FVector Reach=(Fan*.52+Breeze*(.31+.26*Press))*H;
					Reach.Z=FMath::Max(H,5.)+Reach.X*GradeX+Reach.Y*GradeY;
					const double Width=SeedHeads.FRandRange(.62f,1.19f)*(1.+.24*Wood);
					Tile->Shoot(Base,Reach,Cross*(Width*(1.+.29*Thick)),Underleaf);
					continue;
				}
				// Splay short companion blades outwards beneath the taller
				// stalks. Their bases share the exact sampled height and zero
				// wind weight of the parent. Keep jitter independent of flowers.
				if (Thick>.55f || (Thick>.19f && (K%3)==0) || (Vale && Overlap<.58f && Verge>.25f && (K%2)==0))
				{
					const double Length=Height*(13.+14.*Patch+JitterX*7.)*(.58+.42*Thick);
					const FVector Lean=(Breeze*.33-Fan*.61)*Length;
					const FVector Wing=Cross*((.89+.61*Bloom)*((Vale ? .89 : .55)+.35*Thick));
					const FColor Low=Vale ? Underleaf : FColor(uint8(Green.R*.71f),uint8(Green.G*.85f),uint8(Green.B*.81f));
					Tile->Shoot(Base,Lean+FVector(0,0,Length),Wing,Low);
					if (Thick>.55f && ((K%3)!=0 || Patch>.56f))
					{
						const FVector Out=Cross*((K%2 ? .64 : -.64)*Length);
						Tile->Shoot(Base,Out+Breeze*(Length*.26)+FVector(0,0,Length*.73),
							Fan*((1.45+.64*Patch)*Thick),Low);
					}
				}
				const bool Flower=Heath && (K==5 || K==10 || K==8);
				const bool Plume=!Heath && K==10 && SeedHeads.FRand()<Gold*(Vale ? .79f-.55f*Overlap : 1.f);
				const double H=Height*(Plume ? 53. : Flower ? 38. : SeedHeads.FRandRange(16,39));
				// Taller stems catch the gust and bow, keeping the flowers
				// more upright and a strip of olive blades visible beneath.
				const double Flex=Press*(Flower ? .32 : 1.);
				const FVector Bend=(Fan*(SeedHeads.FRandRange(7,24)*(1.-.57*Flex))+
					Breeze*(6.+9.*Bloom))*GroundScale+Breeze*(H*.55*Flex);
				const FVector Tip=Base+FVector(0,0,H*(1.-.23*Flex));
				Tile->Blade(Base,Tip,Bend,Cross*(Flower || Plume ? .55 : SeedHeads.FRandRange(.63f,1.27f)),Green,Base,false,.24+.16*Flex);
				if(!Flower && !Plume) continue;
				const FVector Axis=(Tip+Bend-Base).GetSafeNormal();
				if (Vale && Plume)
				{
					// One tapered head holds its shape at 720p. Four crossing
					// seedlets used to flash almost white against the dark sward.
					const FVector End=Tip+Bend;
					const FColor Tint(uint8(126+39*Dryness),uint8(96+32*Dryness),49);
					Tile->Blade(End-Axis*2.,End+Axis*9.,Breeze*1.2,Cross*1.36,Tint,Base,true);
					continue;
				}
				for(int L=0;L<(Flower ? 6 : 4);++L)
				{
					const FVector Stem=Tip+Bend+Axis*(L*1.93-4.);
					const FVector Branch=(L%2 ? Fan : Cross)*(L%4<2 ? 1. : -1.);
					const FColor Tint=Plume ? FColor(174,137,75) : (L<3 ? FColor(99,56,78) :
						Bloom>.62f ? FColor(185,127,149) : FColor(147,96,132));
					Tile->Blade(Stem,Stem+Axis*(Plume ? 6. : 3.6),Branch*(Plume ? 1.2 : 2.8),
						(FVector::UpVector^Branch)*(Plume ? .98 : 2.14),Tint,Base,true);
				}
			}
		}
	},bFrontier ? EParallelForFlags::None : EParallelForFlags::ForceSingleThread);
#if !UE_BUILD_SHIPPING
	const double BladesReady=MeadowClock();
#endif
	for(FBladeTile* Tile:Incoming) Tile->Upload();
#if !UE_BUILD_SHIPPING
	const double TilesSubmitted=MeadowClock();
#endif
	for (int I=0;I<int(UE_ARRAY_COUNT(Names));++I)
	{
		auto& Plants=Batches.FindOrAdd(TEXT("Patch_")+Names[I]);
		if (!Plants)
		{
			Plants=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Plants->SetupAttachment(RootComponent);
			Plants->SetStaticMesh(Piece(Names[I]));
			auto* Grass=TuftMaterial();
			Plants->SetMaterial(0,Grass ? Grass : DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Plants->SetCastShadow(false);
			Plants->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// Hand the tall clumps off to the low fans over a longer ramp.
			// The outer edge still fits inside the retained 47 m window.
			Plants->SetCullDistances(I==7 ? 4900 : 2260,I==7 ? 6840 : (I<=3 ? 3820 : 3500));
			Plants->RegisterComponent();
		}
		const int Radius=I==7 ? 81 : 47;
		Rows[I].Apply(*Plants,MeadowCells.FindOrAdd(Names[I]),[=](FIntPoint P)
		{
			return FMath::Square(P.X-CX)+FMath::Square(P.Y-CY)<=Radius*Radius;
		});
	}
#if !UE_BUILD_SHIPPING
	if(TraceMeadow)
	{
		const double End=MeadowClock();
		int32 Vertices=0,Added=0,Removed=0;
		for(const FBladeTile* Tile:Incoming) Vertices+=Tile->Blades.Num();
		auto Count=[&](const FMeadowDelta& Delta)
		{
			Added+=Delta.Added.Num();
			Removed+=Delta.RemovedCount;
		};
		for(const auto& Delta:Loose) Count(Delta);
		for(const auto& Delta:Rows) Count(Delta);
		UE_LOG(LogTemp,Display,TEXT("MeadowTiming frame=%llu start=%.6f initial=%d centre=%d,%d tiles=%d vertices=%d added=%d removed=%d ms understory=%.3f understoryApply=%.3f setup=%.3f roots=%.3f blades=%.3f upload=%.3f grassApply=%.3f total=%.3f"),
			static_cast<unsigned long long>(GFrameCounter),WindowStart,int32(!HadWindow),MeadowCentre.X,MeadowCentre.Y,
			Incoming.Num(),Vertices,Added,Removed,(UnderstoryReady-WindowStart)*1000.,(UnderstoryApplied-UnderstoryReady)*1000.,
			(TilesReady-UnderstoryApplied)*1000.,(RootsReady-TilesReady)*1000.,(BladesReady-RootsReady)*1000.,
			(TilesSubmitted-BladesReady)*1000.,(End-TilesSubmitted)*1000.,(End-WindowStart)*1000.);
	}
#endif
}
