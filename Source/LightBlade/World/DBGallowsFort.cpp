// The thorn-lantern road, the palisade camp and the fort with the hanging tree, on the moor east of
// Ironridge. After Reference Art "Thorn Lantern Road and Gallows Fort". Pieces, places and collision boxes
// come from tools/tables.py in handover/gallows-fort; the models from build-gallows.bat.
#include "World/DBGallowsFort.h"
#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "DBAssets.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

using namespace DBFrontier;

namespace
{
	struct FGallowsBox { double Centre[3], Half[3], Turn; };
	struct FGallowsMark { TCHAR Kind; double At[3]; };
	struct FGallowsPiece { const TCHAR* Name; int32 Box, Boxes, Mark, Marks; };
	struct FGallowsLot { int32 Piece; double Along, Across, Turn, Scale, Lift; };
	struct FGallowsProp { const TCHAR* Name; double Along, Across, Turn; };
	struct FGallowsLane { int32 First, Count; double Half; };
	struct FGallowsPost { double Along, Across, Yaw; const TCHAR* Kind; bool bWalks; };
#include "World/DBGallowsPlan.inl"

	constexpr double FortX=-189900., FortY=-41200., FortYaw=180.;
	const TCHAR* LedgeName=TEXT("gallows_ledge");

	TArray<DBGallowsFort::FPost>& PostList()
	{
		static TArray<DBGallowsFort::FPost> List;
		return List;
	}

	UStaticMesh* GallowsModel(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/Gallows/%s/StaticMeshes/%s"),Name,Name));
	}

	// The stop faces straight down the X axis, so its own forward and right are world minus X and minus Y.
	FVector FortPoint(double Along,double Across)
	{
		return FVector(FortX-Along,FortY-Across,0.);
	}

	double LaneGap(const FVector2D& Local)
	{
		double Best=1.e9;
		for(const FGallowsLane& Lane:GallowsLanes)
			for(int32 I=Lane.First;I<Lane.First+Lane.Count-1;++I)
			{
				const FVector2D A(GallowsTrail[I][0],GallowsTrail[I][1]), Way=FVector2D(GallowsTrail[I+1][0],GallowsTrail[I+1][1])-A;
				const double T=FMath::Clamp(((Local-A)|Way)/FMath::Max(1.,Way.SizeSquared()),0.,1.);
				Best=FMath::Min(Best,(Local-A-Way*T).Size()-Lane.Half);
			}
		return Best;
	}

	uint8 Channel(double Value) { return static_cast<uint8>(FMath::RoundToInt(255.*FMath::Clamp(Value,0.,1.))); }

	// A sheet of worn earth in the cart track's own material. Points come row by row.
	struct FEarth
	{
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Triangles;
		TArray<FColor> Colours;

		// M_Cart reads dampness, shoulder soil, loose stones and coverage.
		void Vertex(const ADBWorld& Land,FVector P,double Damp,double Shoulder,double Coverage,double Lift)
		{
			const FVector2D Tile(P);
			P.Z=Land.Elevation(P.X,P.Y)+1.1+Lift;
			Points.Add(P);
			Colours.Add(FColor(Channel(Damp),Channel(Shoulder),0,Channel(Coverage)));
			UV.Add((Tile-FVector2D(FortX,FortY)+FVector2D(16.*FMath::PerlinNoise2D(Tile*.006),12.*FMath::PerlinNoise2D(Tile*.004)))/273.);
		}
		// M_fort_mud reads shade, damp, standing water and coverage.
		void Mire(const ADBWorld& Land,const FVector& P,double Dim,double Damp,double Water,double Coverage,double Lift)
		{
			Vertex(Land,P,0.,0.,Coverage,Lift);
			Colours.Last()=FColor(Channel(Dim),Channel(Damp),Channel(Water),Channel(Coverage));
		}
		void Lay(ADBWorld& Land,int32 Stride,UMaterialInterface* Surface)
		{
			const int32 Rows=Points.Num()/Stride;
			if(Rows<2) return;
			for(int32 Row=0;Row<Rows-1;++Row) for(int32 Col=0;Col<Stride-1;++Col)
			{
				const int32 A=Row*Stride+Col,B=A+Stride;
				if(FMath::Max(FMath::Max(Colours[A].A,Colours[A+1].A),FMath::Max(Colours[B].A,Colours[B+1].A))<60) continue;
				Triangles.Append({A,A+1,B,B,A+1,B+1});
			}
			for(int32 A=0;A<Points.Num();++A)
			{
				const FVector Along=Points[A/Stride==Rows-1 ? A : A+Stride]-Points[A<Stride ? A : A-Stride];
				const FVector Across=Points[A%Stride==Stride-1 ? A : A+1]-Points[A%Stride==0 ? A : A-1];
				const FVector N=(Along^Across).GetSafeNormal();
				Normals.Add(N);
				Tangents.Add(FProcMeshTangent(FVector(N.Z,0,-N.X).GetSafeNormal(),false));
			}
			auto* Sheet=NewObject<UProceduralMeshComponent>(&Land);
			Sheet->SetupAttachment(Land.GetRootComponent());
			Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sheet->SetCanEverAffectNavigation(false);
			Sheet->SetCastShadow(false);
			Sheet->SetCullDistance(13500);
			Sheet->CreateMeshSection(0,Points,Triangles,Normals,UV,Colours,Tangents,false);
			Sheet->SetMaterial(0,Surface);
			Sheet->RegisterComponent();
		}
	};

	void WearLane(ADBWorld& Land,const FGallowsLane& Lane,UMaterialInterface* Surface)
	{
		constexpr int32 Reach=10, Stride=2*Reach+1, Fine=7;      // a row every 29 cm
		constexpr int32 Sheet=140;                                // about 40 m to a sheet
		const int32 Rows=(Lane.Count-1)*Fine;
		const double Scale=Lane.Half/190., Length=Rows*200./Fine;
		FRandomStream Noise(5521+Lane.First);
		TArray<FEarth> Sheets;
		Sheets.SetNum(FMath::DivideAndRoundUp(Rows,Sheet));
		for(int32 Row=0;Row<=Rows;++Row)
		{
			const int32 I=FMath::Min(Row/Fine,Lane.Count-2);
			const double T=double(Row)/Fine-I, Done=Row*200./Fine;
			auto Point=[&](int32 K)
			{
				K=Lane.First+FMath::Clamp(K,0,Lane.Count-1);
				return FortPoint(GallowsTrail[K][0],GallowsTrail[K][1]);
			};
			const FVector Middle=FMath::Lerp(Point(I),Point(I+1),T);
			const FVector Way=FMath::Lerp(Point(I+1)-Point(I-1),Point(I+2)-Point(I),T).GetSafeNormal2D();
			const FVector Side(-Way.Y,Way.X,0.);
			const double Fade=FMath::SmoothStep(0.,300.,FMath::Min(Done,Length-Done)+90.);
			const double Gauge=76.+10.*FMath::PerlinNoise1D(Done*.005);
			FEarth Line;
			for(int32 Strip=-Reach;Strip<=Reach;++Strip)
			{
				const double Y=Strip*24.+Noise.FRandRange(-4.f,4.f), Distance=FMath::Abs(Y);
				const FVector P=Middle+Side*(Y*Scale);
				const FVector2D Tile(P);
				const double Patch=FMath::PerlinNoise2D(Tile*.006), Grit=FMath::PerlinNoise2D(Tile*.037);
				const double Rut=1.-FMath::SmoothStep(5.,48.,FMath::Abs(Distance-Gauge+9.*Patch));
				const double Shoulder=FMath::SmoothStep(90.,204.,Distance+41.*Patch);
				const double Fray=1.-FMath::SmoothStep(186.,235.,Distance);
				const double Wear=.41+.33*Rut-.15*Shoulder+.16*Patch+.16*Grit+Noise.FRandRange(-.09f,.09f);
				Line.Vertex(Land,P,.24+Rut*(.61+.46*Patch)+.23*Patch+.12*Grit,Shoulder,Wear*Fray*Fade,(1.-Rut)*(1.-Shoulder)*2.1+.86*Grit);
			}
			// Neighbouring sheets share the row where they meet.
			for(int32 S=0;S<Sheets.Num();++S)
				if(Row>=S*Sheet && Row<=(S+1)*Sheet)
				{
					Sheets[S].Points.Append(Line.Points);
					Sheets[S].Colours.Append(Line.Colours);
					Sheets[S].UV.Append(Line.UV);
				}
		}
		for(FEarth& Part:Sheets) Part.Lay(Land,Stride,Surface);
	}

	// Trodden mud inside the palisade, wettest round the fire.
	void WearYard(ADBWorld& Land,UMaterialInterface* Surface)
	{
		auto* Mud=DBAssets::Find<UMaterialInterface>(TEXT("World/Gallows/Materials/M_fort_mud"));
		constexpr int32 Reach=36, Stride=2*Reach+1;
		constexpr double Step=42.;
		const FVector Middle=FortPoint(GallowsYard[0],GallowsYard[1]);
		FEarth Yard;
		for(int32 Row=-Reach;Row<=Reach;++Row) for(int32 Col=-Reach;Col<=Reach;++Col)
		{
			// Rows and columns run so that the faces look up.
			const FVector P=Middle+FVector(Row*Step,Col*Step,0.);
			const FVector2D Tile(P);
			const double Drift=FMath::PerlinNoise2D(Tile*.0031), Patch=FMath::PerlinNoise2D(Tile*.0085), Grit=FMath::PerlinNoise2D(Tile*.037);
			const double Range=FVector::Dist2D(P,Middle)+170.*Drift+60.*Patch;
			const double Rim=1.-FMath::SmoothStep(GallowsYard[2]-330.,GallowsYard[2]+60.,Range);
			if(Mud)
			{
				const double Water=Rim*FMath::SmoothStep(.31,.54,Drift+.42*Patch+.10*Grit);
				Yard.Mire(Land,P,.82+.20*Patch+.10*Grit,.56+.45*Patch+.3*Drift+.5*Water,Water,Rim*(1.+.45*Patch+.25*Grit),.5+(1.-Water)*1.6*FMath::Max(0.,.3+Grit));
				continue;
			}
			Yard.Vertex(Land,P,.34+.55*Patch+.25*Drift+.14*Grit,.25+.5*(1.-Rim),(.62+.16*Patch+.18*Grit)*Rim,1.2+.9*Grit);
		}
		Yard.Lay(Land,Stride,Mud ? Mud : Surface);
	}
}

const TArray<DBGallowsFort::FPost>& DBGallowsFort::Posts() { return PostList(); }

/** Adds the stop and the rock edge, before the woods are sown. */
void ADBWorld::SurveyGallows()
{
	PostList().Reset();
	const FVector Gate(FortX,FortY,Elevation(FortX,FortY));
	if(!ensure(Stops.Num()==DBGallowsFort::FortStop)) return;
	Stops.Add({TEXT("Gallows Fort"),Gate,float(FortYaw)});
	if(!GallowsModel(TEXT("gallows_tree")) || !GallowsModel(TEXT("gallows_palisade_a")))
	{
		UE_LOG(LogTemp,Warning,TEXT("Gallows Fort: models missing, run build-gallows.bat"));
		return;
	}
	// A step off the rock ledge would be a fall of six metres. HoldEdge keeps feet on it.
	for(double Along=200.;Along<=8300.;Along+=400.) for(double Across:{4400.,5000.,5900.})
	{
		const FVector P=FortPoint(Along,Across);
		CliffCells.Add(FIntPoint(FMath::FloorToInt(P.X/3200.),FMath::FloorToInt(P.Y/3200.)));
	}
}

/** Where no tree may grow: the fort, its camp and seven metres either side of the tracks. */
bool ADBWorld::OnGallows(const FVector& P) const
{
	const FVector2D Local(FortX-P.X,FortY-P.Y);
	if(Local.X<-32500. || Local.X>15500. || Local.Y<-50000. || Local.Y>12000.) return false;
	if(!Stops.IsValidIndex(DBGallowsFort::FortStop)) return false;
	return (Local.X>-1500. && Local.Y>-2200.) || LaneGap(Local)<700.;
}

/** One piece with its walls, lamps and fire. Also used by the forest camp. */
bool ADBWorld::GallowsPiece(const TCHAR* Name,const FTransform& Where,bool bLights)
{
	const FGallowsPiece* Piece=nullptr;
	for(const FGallowsPiece& Entry:GallowsPieces) if(FCString::Stricmp(Entry.Name,Name)==0) Piece=&Entry;
	auto* Mesh=Piece ? GallowsModel(Piece->Name) : nullptr;
	if(!Mesh) return false;
	auto& Batch=Batches.FindOrAdd(FString(TEXT("Gallows/"))+Piece->Name);
	if(!Batch)
	{
		Batch=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batch->SetupAttachment(RootComponent);
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCastShadow(true);
		const double Size=Mesh->GetBounds().SphereRadius;
		const int32 Far=Size>700. ? 90000 : Size>300. ? 42000 : 19000;
		Batch->SetCullDistances(Far*9/10,Far);
		Batch->RegisterComponent();
	}
	Batch->AddInstance(Where,true);
	const FVector Scale=Where.GetScale3D();
	const bool bLedge=FCString::Strcmp(Piece->Name,LedgeName)==0;
	for(int32 I=Piece->Box;I<Piece->Box+Piece->Boxes;++I)
	{
		const FGallowsBox& Box=GallowsBoxes[I];
		const FTransform Frame(Where.GetRotation()*FRotator(0,Box.Turn,0).Quaternion(),
			Where.TransformPosition(FVector(Box.Centre[0],Box.Centre[1],Box.Centre[2])));
		const FVector Extent=FVector(Box.Half[0],Box.Half[1],Box.Half[2])*Scale;
		auto* Wall=NewObject<UBoxComponent>(this);
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeTransform(Frame.GetRelativeTransform(GetActorTransform()));
		Wall->InitBoxExtent(Extent);
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
		Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
		Wall->SetGenerateOverlapEvents(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->RegisterComponent();
		// Towers, walls and the great trunk also free a hero whose save lies inside. The ledge is walked on.
		if(!bLedge && Extent.Z>180. && FMath::Min(Extent.X,Extent.Y)>45.) GuildWings.Add(FHallWing{Frame,Extent});
	}
	if(!bLights) return true;
	for(int32 I=Piece->Mark;I<Piece->Mark+Piece->Marks;++I)
	{
		const FGallowsMark& Mark=GallowsMarks[I];
		const FVector P=Where.TransformPosition(FVector(Mark.At[0],Mark.At[1],Mark.At[2]));
		if(Mark.Kind==TEXT('T'))
		{
			// Not a safe waylamp: these lights are the fort's own, so InLamplight never counts them.
			StreetLight(P);
			continue;
		}
		Fires.Add(FHearth{P,float(1.15*Scale.Z)});
		if(!TownSmoke)
		{
			if(auto* Plume=DBAssets::Find<UStaticMesh>(TEXT("Towns/Buildings/town_smoke/StaticMeshes/town_smoke")))
			{
				TownSmoke=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
				TownSmoke->SetupAttachment(RootComponent);
				TownSmoke->SetStaticMesh(Plume);
				TownSmoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				TownSmoke->SetCastShadow(false);
				TownSmoke->SetCullDistances(17000,24000);
				TownSmoke->RegisterComponent();
			}
		}
		if(TownSmoke) TownSmoke->AddInstance(FTransform(FRotator(0,24.,0),P+FVector(0,0,95.*Scale.Z),FVector(1.1)),true);
	}
	return true;
}

/** The road, the camp and the fort. After the woods, before the street lamps are gathered. */
void ADBWorld::RaiseGallows()
{
	if(!Stops.IsValidIndex(DBGallowsFort::FortStop) || !GallowsModel(TEXT("gallows_tree")) || !GallowsModel(TEXT("gallows_palisade_a"))) return;
	auto Foot=[&](double Along,double Across,double Lift=0.)
	{
		FVector P=FortPoint(Along,Across);
		P.Z=Elevation(P.X,P.Y)+Lift;
		return P;
	};
	int32 Count=0;
	for(const FGallowsLot& Lot:GallowsLots)
		if(GallowsPiece(GallowsPieces[Lot.Piece].Name,FTransform(FRotator(0,FortYaw+Lot.Turn,0),
			Foot(Lot.Along,Lot.Across,Lot.Lift),FVector(Lot.Scale)))) ++Count;
	int32 Extras=0;
	for(const FGallowsProp& Prop:GallowsProps)
	{
		auto* Mesh=DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("Outlaws/Camp/%s/StaticMeshes/%s"),Prop.Name,Prop.Name));
		if(!Mesh) Mesh=DBAssets::Find<UStaticMesh>(FString(TEXT("Outlaws/Camp/"))+Prop.Name);
		if(!Mesh) continue;
		auto* Item=NewObject<UStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		Item->SetRelativeTransform(FTransform(FRotator(0,FortYaw+Prop.Turn,0),Foot(Prop.Along,Prop.Across)).GetRelativeTransform(GetActorTransform()));
		Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Item->SetCanEverAffectNavigation(false);
		Item->SetCullDistance(12000.f);
		Item->RegisterComponent();
		++Extras;
	}
	// Values up to 18 keep the grass and stop trees and boulders. Higher ones are bare tracks.
	auto Stamp=[&](double X,double Y,uint8 Value)
	{
		uint8& Mark=RoadMask[Index(X,Y)];
		Mark=FMath::Max(Mark,Value);
	};
	for(double Along=-1800.;Along<=15200.;Along+=200.) for(double Across=-2400.;Across<=11800.;Across+=200.)
	{
		const FVector P=FortPoint(Along,Across);
		Stamp(P.X,P.Y,FVector2D::Distance(FVector2D(Along,Across),FVector2D(GallowsYard[0],GallowsYard[1]))<GallowsYard[2]-120. ? 200 : 16);
	}
	for(const FGallowsLane& Lane:GallowsLanes)
		for(int32 I=Lane.First;I<Lane.First+Lane.Count;++I)
			for(double A=-800.;A<=800.;A+=200.) for(double B=-800.;B<=800.;B+=200.)
			{
				const FVector2D Local(GallowsTrail[I][0]+A,GallowsTrail[I][1]+B);
				const FVector P=FortPoint(Local.X,Local.Y);
				Stamp(P.X,P.Y,LaneGap(Local)<20. ? 200 : 16);
			}
	if(auto* Surface=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart")))
	{
		for(const FGallowsLane& Lane:GallowsLanes) WearLane(*this,Lane,Surface);
		WearYard(*this,Surface);
	}
	auto& Watch=PostList();
	Watch.Reset();
	for(const FGallowsPost& Guard:GallowsPosts)
		Watch.Add({Foot(Guard.Along,Guard.Across),float(FRotator::NormalizeAxis(FortYaw+Guard.Yaw)),FName(Guard.Kind),Guard.bWalks});
	UE_LOG(LogTemp,Display,TEXT("Gallows Fort: %d of %d pieces, %d camp things, %d posts"),Count,int32(UE_ARRAY_COUNT(GallowsLots)),Extras,Watch.Num());
}
