// Rocks, heather, field walls, standing stones and the hill watchtower of the
// open country, after Meadow Watchtower, Sunfield Meadow Road and Rolling Meadow
// and Distant Ruins. DBOpenCountryPlan.h decides where everything goes.
// Start with -PlainCountry to see the land without it.

#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "World/DBOpenCountryPlan.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace DBCountrySide
{
	using namespace DBOpenCountry;

	constexpr int32 SunfieldStop=1, WatchStop=10, StoneStop=11, ValeStop=22;
	constexpr int32 PieceKinds=int32(EPiece::Count), Surfaces=int32(ESurface::Count);

	UStaticMesh* Sunfield(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString(TEXT("ArtExpansion/Grasslands/Sunfield/Sunfield/StaticMeshes/"))+Name);
	}
	UMaterialInterface* Granite()
	{
		return DBAssets::Find<UMaterialInterface>(TEXT("ArtExpansion/Grasslands/Sunfield/Sunfield/Materials/Sunfield_Granite"));
	}
	// The granite came in without leave to be drawn in batches. Unreal shows
	// plain grey then, so build-open-country.bat has to be run once first.
	bool GraniteReady()
	{
		auto* Stone=Granite();
		const UMaterial* Parent=Stone ? Stone->GetMaterial() : nullptr;
		return Parent && Parent->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes);
	}
	bool Switched()
	{
		return !FParse::Param(FCommandLine::Get(),TEXT("PlainCountry"));
	}

	struct FLand
	{
		TFunction<double(double,double)> Height;
		TFunction<bool(double,double,double)> Free;
		TFunction<double(double,double)> Track,Parched;
		double Elevation(double X,double Y) const { return Height(X,Y); }
		bool Open(double X,double Y,double Room) const { return Free(X,Y,Room); }
		double Road(double X,double Y) const { return Track(X,Y); }
		double Dry(double X,double Y) const { return Parched(X,Y); }
	};

	FVector Vec(const FPoint& P) { return FVector(P.X,P.Y,P.Z); }
	FPoint Pt(const FVector& P) { FPoint Out; Out.X=P.X; Out.Y=P.Y; Out.Z=P.Z; return Out; }
}

bool ADBWorld::HasOpenCountry() const
{
	return bFrontier && DBCountrySide::Switched() && DBCountrySide::Sunfield(TEXT("SF_SplitStone")) && DBCountrySide::Granite();
}

void ADBWorld::DressOpenCountry()
{
	using namespace DBCountrySide;
	if(!HasOpenCountry()) return;
	const double Begun=FPlatformTime::Seconds();
	const bool Fast=FParse::Param(FCommandLine::Get(),TEXT("FastFrontier"));

	// Places that keep their own look. The first two numbers are the centre.
	struct FKeep { FVector2D At; double Reach; };
	TArray<FKeep> Keeps;
	const double Reaches[]={0,6500,6000,16000,16000,8000,8000,9000,9000,5000,6500,6500,5000,6500,5500,6000,7500};
	for(int32 I=1;I<UE_ARRAY_COUNT(Reaches);++I) if(Stops.IsValidIndex(I))
		Keeps.Add({FVector2D(Stops[I].Position),Reaches[I]});
	for(int32 I:{20,21,23,24,25}) if(Stops.IsValidIndex(I))
		Keeps.Add({FVector2D(Stops[I].Position),7500.});
	// The gallows fort and its thorn road are laid by their own code.
	Keeps.Add({FVector2D(-193500.,-46000.),17500.});
	// So is the lamp track from the fort to the high road.
	constexpr double FortTrack[][2]={
		{-187600.,-41200.},{-184841.,-39313.},{-183410.,-36153.},{-183224.,-32687.},{-182261.,-29373.},{-180530.,-26357.},
		{-178113.,-23870.},{-175749.,-21321.},{-173151.,-19032.},{-170337.,-16995.},{-168045.,-14376.},{-165788.,-11726.},
		{-163699.,-8947.},{-161948.,-5939.},{-160533.,-2767.},{-160000.,646.},{-159931.,4124.},{-158670.,7350.}};
	for(const auto& Step:FortTrack) Keeps.Add({FVector2D(Step[0],Step[1]),2200.});
	if(Stops.IsValidIndex(ValeStop))
	{
		const FRotator Bearing(0.,Stops[ValeStop].Yaw,0.);
		Keeps.Add({FVector2D(Stops[ValeStop].Position+Bearing.RotateVector(FVector(15500.,4050.,0.))),2300.});
	}
	bool Authored=true;

	FLand Land;
	Land.Height=[this](double X,double Y){ return double(Elevation(X,Y)); };
	Land.Track=[this](double X,double Y){ return double(RoadMask[DBFrontier::Index(X,Y)]); };
	Land.Parched=[](double X,double Y){ return double(DBFrontier::ValeDryness(FVector(X,Y,0.))); };
	Land.Free=[this,&Keeps,&Authored](double X,double Y,double Room)
	{
		if(FMath::Abs(X)>392000. || FMath::Abs(Y)>392000.) return false;
		const FVector P(X,Y,Elevation(X,Y));
		if(P.Z<620. || P.Z>31000.) return false;
		for(int32 K=0;K<9;++K)
		{
			const double R=K==8 ? 0. : Room;
			const int32 I=DBFrontier::Index(X+R*FMath::Cos(K*UE_DOUBLE_PI/4.),Y+R*FMath::Sin(K*UE_DOUBLE_PI/4.));
			if(ForestMask[I]>70 || RoadMask[I]>18 || (SnowMask.IsValidIndex(I) && SnowMask[I]>70)) return false;
		}
		if(!Authored) for(const FKeep& Keep:Keeps)
			if(FVector2D::DistSquared(FVector2D(X,Y),Keep.At)<FMath::Square(Keep.Reach+Room)) return false;
		if(InTown(P) || WaterDepth(P)>-25. || OnBrink(P,Room+150.)) return false;
		for(const FBox& Farm:FarmClearings)
			if(X>Farm.Min.X-Room && X<Farm.Max.X+Room && Y>Farm.Min.Y-Room && Y<Farm.Max.Y+Room) return false;
		// Wheel ruts, and the ground where the packs on the moor and in the pines fight.
		for(const auto& Lane:DBFrontier::Cartways)
		{
			if(!Stops.IsValidIndex(Lane.Stop)) continue;
			const FStop& Site=Stops[Lane.Stop];
			const FVector Local=FRotator(0.,-Site.Yaw,0.).RotateVector(P-Site.Position);
			if(Local.X<Lane.Start-Room || Local.X>Lane.End+Room || FMath::Abs(Local.Y)>2600.+Room) continue;
			const double Beside=FMath::Abs(Local.Y-Lane.Centre(Local.X));
			if(Beside<(Lane.Stop==26 || Lane.Stop==27 ? 2400. : 250.)+Room) return false;
		}
		const FIntPoint Home=DBFrontier::Cell(P);
		for(int32 A=-1;A<=1;++A) for(int32 B=-1;B<=1;++B)
			if(const auto* Near=Trunks.Find(Home+FIntPoint(A,B)))
				for(const FObstacle& Tree:*Near)
					if(FVector2D::DistSquared(FVector2D(X,Y),Tree.Centre)<FMath::Square(double(Tree.Radius)+Room)) return false;
		return true;
	};

	TPlanner<FLand> Planner(Land);
	if(Stops.IsValidIndex(SunfieldStop)) Planner.Fields(Pt(Stops[SunfieldStop].Position),Stops[SunfieldStop].Yaw);
	if(Stops.IsValidIndex(WatchStop))
	{
		Planner.Stones(Pt(Stops[WatchStop].Position),Stops[WatchStop].Yaw);
		Planner.Watchtower(Pt(Stops[WatchStop].Position),Stops[WatchStop].Yaw);
		if(Planner.Plan.bTower) Keeps.Add({FVector2D(Planner.Plan.Tower.X,Planner.Plan.Tower.Y),2200.});
	}
	if(Stops.IsValidIndex(StoneStop)) Planner.Ring(Pt(Stops[StoneStop].Position),Stops[StoneStop].Yaw);
	Authored=false;
	Planner.Scatter();
	const FPlan& Plan=Planner.Plan;

	// Models. Whatever is missing falls back to the older boulder or stays out.
	const bool Batched=GraniteReady();
	if(!Batched) UE_LOG(LogTemp,Warning,TEXT("Open country: run build-open-country.bat once. Until then the old boulder stands in for the granite."));
	auto* Boulder=DBAssets::Mesh(TEXT("boulder_01"));
	UStaticMesh* Models[PieceKinds]={};
	const TCHAR* Names[PieceKinds]={TEXT("SF_Erratic"),TEXT("SF_SplitStone"),nullptr,TEXT("SF_SplitStone"),TEXT("SF_Heather"),
		TEXT("SF_RoseHeather"),TEXT("SF_Yarrow"),TEXT("SF_Bilberry"),TEXT("SF_Blackthorn"),nullptr};
	for(int32 K=0;K<PieceKinds;++K) if(Names[K]) Models[K]=Sunfield(Names[K]);
	Models[int32(EPiece::Boulder)]=Boulder;
	if(!Batched) for(EPiece K:{EPiece::Erratic,EPiece::SplitStone,EPiece::Menhir}) Models[int32(K)]=Boulder;
	auto* Leaves=DBFrontier::TuftMaterial();

	TArray<FTransform> Poses[PieceKinds];
	const FQuat OnEnd(FVector::YAxisVector,-UE_DOUBLE_HALF_PI); // the long X axis points up
	for(const FPiece& Piece:Plan.Pieces)
	{
		const int32 K=int32(Piece.Kind);
		const FVector Foot=Vec(Piece.Foot);
		const FRotator Turn(Piece.Pitch,Piece.Yaw,Piece.Roll);
		if(Piece.Kind==EPiece::Wheat)
		{
			Place(TEXT("wheat"),TEXT("Cone"),FVector(35.,35.,80.),FTransform(Turn,Foot-FVector(0.,0.,8.),FVector(Piece.Half.X)),6500.f);
			continue;
		}
		if(!Models[K]) continue;
		if(Piece.Kind<EPiece::Heather)
		{
			const FBoxSphereBounds Bounds=Models[K]->GetBounds();
			if(Bounds.BoxExtent.GetMin()<1.) continue;
			const bool Upright=Piece.Kind==EPiece::Menhir && Batched;
			const FQuat Pose=Upright ? Turn.Quaternion()*OnEnd : Turn.Quaternion();
			const FVector Half=Upright ? FVector(Piece.Half.Z,Piece.Half.Y,Piece.Half.X) : Vec(Piece.Half);
			const FVector Scale=Half/FVector(Bounds.BoxExtent);
			const FVector Middle=Foot+FVector(0.,0.,Piece.Half.Z-Piece.Sunk);
			Poses[K].Emplace(Pose,Middle-Pose.RotateVector(FVector(Bounds.Origin)*Scale),Scale);
			if(Piece.Block>0.) AddTree(Foot,float(Piece.Block),float(Piece.Height));
		}
		else Poses[K].Emplace(Turn,Foot-FVector(0.,0.,Piece.Sunk),FVector(Piece.Half.X));
	}
	// Where each kind disappears, cm. Heather is the costly one: 4392 triangles.
	const int32 Sight[PieceKinds]={14500,14500,8500,24000,3000,3000,2600,5200,5200,0};
	int32 Total=0;
	for(int32 K=0;K<PieceKinds;++K)
	{
		const bool Rock=K<int32(EPiece::Heather);
		if(Poses[K].IsEmpty() || !Models[K] || (!Rock && !Leaves)) continue;
		auto* Layer=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batches.Add(FString::Printf(TEXT("OpenCountry%d"),K),Layer);
		Layer->SetupAttachment(RootComponent);
		Layer->SetStaticMesh(Models[K]);
		if(!Rock) Layer->SetMaterial(0,Leaves);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetCastShadow(Rock && K!=int32(EPiece::Boulder) && !Fast);
		const int32 Far=Fast ? Sight[K]*7/10 : Sight[K];
		Layer->SetCullDistances(Far*8/10,Far);
		Layer->RegisterComponent();
		Layer->AddInstances(Poses[K],false,true,false);
		Total+=Poses[K].Num();
	}

	// Walls, rails and the tower: one component each, one section per surface.
	UMaterialInterface* Finish[Surfaces]={Granite(),DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak_grey")),
		DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak")),DBAssets::Material(TEXT("castle_wall")),
		DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak_grey"))};
	int32 Triangles=0;
	for(const FBuilt& Built:Plan.Built)
	{
		auto* Part=NewObject<UProceduralMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetRelativeLocation(Vec(Built.Origin));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(Built.Shadow);
		Part->SetCullDistance(float(Built.See));
		int32 Section=0;
		for(int32 S=0;S<Surfaces;++S)
		{
			const FShape& Shape=Built.Shape[S];
			const int32 Count=int32(Shape.Points.size());
			if(Shape.Faces.empty() || !Finish[S]) continue;
			TArray<FVector> Points,Normals;
			TArray<FVector2D> UV;
			TArray<FProcMeshTangent> Tangents;
			TArray<int32> Faces;
			Points.Reserve(Count); Normals.Reserve(Count); UV.Reserve(Count); Tangents.Reserve(Count);
			for(int32 I=0;I<Count;++I)
			{
				Points.Add(Vec(Shape.Points[I]));
				Normals.Add(Vec(Shape.Normals[I]));
				UV.Emplace(Shape.U[I],Shape.V[I]);
				Tangents.Emplace(Vec(Shape.Along[I]),false);
			}
			Faces.Append(Shape.Faces.data(),int32(Shape.Faces.size()));
			Triangles+=Faces.Num()/3;
			Part->CreateMeshSection(Section,Points,Faces,Normals,UV,TArray<FColor>(),Tangents,false);
			Part->SetMaterial(Section++,Finish[S]);
		}
		Part->RegisterComponent();
	}
	for(const FStopper& Stop:Plan.Stoppers) AddTree(Vec(Stop.At),float(Stop.Radius),float(Stop.Height));
	for(const FLampPost& Lamp:Plan.Lamps) Waylamp(Vec(Lamp.At)-FVector(0.,0.,7.),Lamp.Yaw);
	UE_LOG(LogTemp,Display,TEXT("Open country: %d stones and plants, %d walls and buildings with %d triangles, tower=%d at %s, %.0f ms"),
		Total,int32(Plan.Built.size()),Triangles,Plan.bTower ? 1 : 0,*Vec(Plan.Tower).ToCompactString(),1000.*(FPlatformTime::Seconds()-Begun));
}
