// Going inside the town houses. The rooms, their walls and what stands in them come from tools/interiors.
// A house stays one solid block until the hero is near. Then its room is loaded, thin walls take the
// block's place, and the door swings open as the hero walks up to it. There is no loading screen.
#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace
{
	struct FTownBox { double Centre[3], Half[3], Turn; };
	struct FRoomLamp { double At[3]; int32 Brew; };
	struct FRoomPlan
	{
		const TCHAR* Piece; const TCHAR* Name; const TCHAR* Leaf; const TCHAR* Trade;
		int32 Part, Variant, Skip[2], Box, Boxes, Lamp, Lamps;
		double Hinge[3], Turn, DoorWide, DoorHigh;
		double Fire[3]; int32 Hearth;        // 0 none, 1 a fireplace, 2 a forge
		int32 Stilts;
		double Origin[3];
		double Inner[4];                     // from and to across, from and to towards the street
		double Porch, Top, Upper, Deep;
	};
#include "Settlement/DBRoomPlans.inl"

	TAutoConsoleVariable<float> RoomFire(TEXT("db.Rooms.Fire"),.70f,TEXT("Brightness of fire and candle light baked into the rooms"));
	TAutoConsoleVariable<float> RoomDay(TEXT("db.Rooms.Day"),3.2f,TEXT("Brightness of daylight that falls through the windows"));
	TAutoConsoleVariable<float> RoomNight(TEXT("db.Rooms.Night"),.02f,TEXT("The same for moonlight"));
	TAutoConsoleVariable<float> RoomLampPower(TEXT("db.Rooms.Lamps"),26.f,TEXT("Light the room's lanterns throw on people, in lumens"));
	TAutoConsoleVariable<float> RoomHearth(TEXT("db.Rooms.Hearth"),1.f,TEXT("Strength of the moving hearth light"));

	constexpr int32 RoomsAwake=4;                 // rooms held ready at once
	constexpr double LoadReach=4500., LeaveReach=6200., WakeReach=2600., SleepReach=3400.;

	FString RoomPath(const TCHAR* Name) { return FString::Printf(TEXT("/Game/LightBlade/Towns/Rooms/SM_Room_%s/StaticMeshes/SM_Room_%s"),Name,Name); }

	bool RoomReady(const FRoomPlan& Plan)
	{
		static TMap<FString,bool> Known;
		if(const bool* Seen=Known.Find(Plan.Name)) return *Seen;
		return Known.Add(Plan.Name,FPackageName::DoesPackageExist(RoomPath(Plan.Name)));
	}

	// Houses are stretched along their front, and a second house in the same piece may stand turned.
	// A plain FTransform would stretch a turned one along the wrong axis, so each point is taken through by hand.
	FVector RoomToWorld(const FRoomPlan& Plan,const FTransform& House,const FVector& P)
	{
		return House.TransformPosition(FVector(Plan.Origin[0],Plan.Origin[1],Plan.Origin[2])+P.RotateAngleAxis(Plan.Turn,FVector::UpVector));
	}
	FVector WorldToRoom(const FRoomPlan& Plan,const FTransform& House,const FVector& P)
	{
		return (House.InverseTransformPosition(P)-FVector(Plan.Origin[0],Plan.Origin[1],Plan.Origin[2])).RotateAngleAxis(-Plan.Turn,FVector::UpVector);
	}
	FQuat RoomFacing(const FTransform& House,double Turn) { return House.GetRotation()*FRotator(0,Turn,0).Quaternion(); }

	/** The house's stretch as seen along the axes of something turned inside it. */
	FVector Stretch(const FTransform& House,double Turn)
	{
		const FVector Scale=House.GetScale3D(), Along=FRotator(0,Turn,0).Vector();
		return FVector(FVector(Along.X*Scale.X,Along.Y*Scale.Y,0).Size(),FVector(Along.Y*Scale.X,Along.X*Scale.Y,0).Size(),Scale.Z);
	}

	/** Inside the walls, anywhere from the ground floor to the rafters. */
	bool Within(const FRoomPlan& Plan,const FTransform& House,const FVector& P,double Margin)
	{
		const FVector L=WorldToRoom(Plan,House,P);
		return L.X>Plan.Inner[0]-Margin && L.X<Plan.Inner[1]+Margin && L.Y>Plan.Inner[2]-Margin && L.Y<Plan.Inner[3]+Margin
			&& L.Z>-60. && L.Z<Plan.Top+60.;
	}
}

/** The rooms that open at this house. Lifts the house a little where the ground would come through its floor. */
TArray<int32> ADBWorld::HouseRooms(const FString& Piece,FTransform& House) const
{
	TArray<int32> Chosen;
	const uint32 Chance=GetTypeHash(FIntPoint(FMath::RoundToInt32(House.GetLocation().X),FMath::RoundToInt32(House.GetLocation().Y)));
	for(int32 Part=0;Part<2;++Part)
	{
		TArray<int32> Choice;
		for(int32 I=0;I<UE_ARRAY_COUNT(RoomPlans);++I)
			if(RoomPlans[I].Part==Part && Piece==RoomPlans[I].Piece && RoomReady(RoomPlans[I])) Choice.Add(I);
		if(Choice.Num()) Chosen.Add(Choice[(Chance>>(3*Part))%Choice.Num()]);
	}
	double Poke=0.;
	for(int32 I:Chosen)
	{
		const FRoomPlan& Plan=RoomPlans[I];
		for(double X=Plan.Inner[0];X<=Plan.Inner[1];X+=70.) for(double Y=Plan.Inner[2];Y<=Plan.Inner[3]+30.;Y+=70.)
		{
			const FVector P=RoomToWorld(Plan,House,FVector(X,Y,8.));
			Poke=FMath::Max(Poke,Elevation(P.X,P.Y)+4.-P.Z);
		}
	}
	// On the steepest slopes the hillside fills the ground floor. Those doors stay shut.
	if(Poke>44.) return {};
	if(Poke>0.) House.AddToTranslation(FVector(0,0,Poke));
	return Chosen;
}

bool ADBWorld::RoomOpens(int32 PlanIndex,int32 Box) const
{
	return RoomPlans[PlanIndex].Skip[0]==Box || RoomPlans[PlanIndex].Skip[1]==Box;
}

void ADBWorld::OpenHouse(int32 PlanIndex,const FTransform& House,const TArray<UBoxComponent*>& SolidParts)
{
	const FRoomPlan& Plan=RoomPlans[PlanIndex];
	const FString LeafPath=FString::Printf(TEXT("Towns/Rooms/%s/StaticMeshes/%s"),Plan.Leaf,Plan.Leaf);
	FRoomSite& Site=RoomSites.AddDefaulted_GetRef();
	Site.Plan=PlanIndex;
	Site.House=House;
	Site.Block=SolidParts;
	const FRotator Facing(0,Plan.Turn,0);
	const FVector Hinge(Plan.Hinge[0],Plan.Hinge[1],Plan.Hinge[2]);
	Site.Door=House.TransformPosition(Hinge+Facing.RotateVector(FVector(Plan.DoorWide*.5,0,0)));
	auto& Mesh=Kit.FindOrAdd(LeafPath);
	if(!Mesh) Mesh=DBAssets::Find<UStaticMesh>(LeafPath);
	if(Mesh)
	{
		Site.Leaf=NewObject<UStaticMeshComponent>(this);
		Site.Leaf->SetupAttachment(RootComponent);
		Site.Leaf->SetMobility(EComponentMobility::Movable);
		Site.Leaf->SetStaticMesh(Mesh);
		Site.Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Site.Leaf->SetLightingChannels(true,true,false);
		Site.Leaf->SetCullDistance(12000.f);
		Site.Leaf->RegisterComponent();
		TurnLeaf(Site);
	}
	for(double X=Plan.Inner[0]-35.;X<=Plan.Inner[1]+35.;X+=25.) for(double Y=Plan.Inner[2]-35.;Y<=Plan.Inner[3]+35.;Y+=25.)
	{
		const FVector P=RoomToWorld(Plan,House,FVector(X,Y,0.));
		RoomFloor.Add(FIntPoint(FMath::FloorToInt32(P.X/50.),FMath::FloorToInt32(P.Y/50.)));
	}
	// Steps down to the street wherever the threshold stands above it.
	const FQuat Front=RoomFacing(House,Plan.Turn);
	const double Middle=WorldToRoom(Plan,House,Site.Door).X;
	const double First=(Plan.Stilts ? 35. : 57.)+Plan.Porch;
	const FVector Foot=RoomToWorld(Plan,House,FVector(Middle,First+70.,0));
	const double Sill=RoomToWorld(Plan,House,FVector(Middle,First,8.)).Z;
	const double Drop=Sill-Elevation(Foot.X,Foot.Y);
	const int32 Steps=Drop>30. ? FMath::Min(12,FMath::CeilToInt32(Drop/19.)-1) : 0;
	for(int32 I=0;I<Steps;++I)
	{
		const double Tall=Drop*(1.-(I+1.)/(Steps+1.));
		FVector P=RoomToWorld(Plan,House,FVector(Middle,First+16.+32.*I,0));
		P.Z=Sill-Drop-30.;
		if(Plan.Stilts && I<4)
		{
			// The plank stair is part of the model. Only its treads need to carry the hero.
			P.Z=Sill-Drop*(I+1.)/(Steps+1.)-10.;
			RoomWall(FTransform(Front,P),FVector(85,17,10));
		}
		else Landmark(TEXT("Cube"),P,Front.Rotator().Yaw,FVector(1.75+.12*I,.36,(Tall+30.)*.01),true,TEXT("castle_wall"));
	}
}

UBoxComponent* ADBWorld::RoomWall(const FTransform& Frame,const FVector& Extent)
{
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
	return Wall;
}

void ADBWorld::TurnLeaf(const FRoomSite& Site)
{
	if(!Site.Leaf) return;
	const FRoomPlan& Plan=RoomPlans[Site.Plan];
	const double Swing=-88.*FMath::SmoothStep(0.,1.,double(Site.Open));
	Site.Leaf->SetWorldTransform(FTransform(RoomFacing(Site.House,Plan.Turn+Swing),
		Site.House.TransformPosition(FVector(Plan.Hinge[0],Plan.Hinge[1],Plan.Hinge[2])),Stretch(Site.House,Plan.Turn)));
}

/** Thin walls, floors, stairs and furniture in place of the solid house, or back again. */
void ADBWorld::WakeRoom(FRoomSite& Site,bool Rouse)
{
	const FRoomPlan& Plan=RoomPlans[Site.Plan];
	Site.Awake=Rouse;
	for(UBoxComponent* Solid:Site.Block) Solid->SetCollisionEnabled(Rouse ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	if(!Rouse)
	{
		for(UBoxComponent* Wall:Site.Walls) Wall->DestroyComponent();
		Site.Walls.Reset();
	}
	else
	{
		Site.Walls.Reserve(Plan.Boxes);
		for(int32 I=Plan.Box;I<Plan.Box+Plan.Boxes;++I)
		{
			const FTownBox& Box=RoomBoxes[I];
			const FTransform Frame(RoomFacing(Site.House,Box.Turn),
				Site.House.TransformPosition(FVector(Box.Centre[0],Box.Centre[1],Box.Centre[2])));
			Site.Walls.Add(RoomWall(Frame,FVector(Box.Half[0],Box.Half[1],Box.Half[2])*Stretch(Site.House,Box.Turn)));
		}
		if(Plan.Hearth && Site.Fire==INDEX_NONE)
		{
			FHearth& Flame=Fires.AddDefaulted_GetRef();
			Flame.Base=Site.House.TransformPosition(FVector(Plan.Fire[0],Plan.Fire[1],Plan.Fire[2]));
			Flame.Scale=Plan.Hearth==2 ? .46f : .60f;
			Flame.Indoor=Flame.Room=true;
			Site.Fire=Fires.Num()-1;
		}
	}
	if(Fires.IsValidIndex(Site.Fire)) { Fires[Site.Fire].Asleep=!Rouse; Fires[Site.Fire].NextFrame=0.; }
}

void ADBWorld::UpdateRooms(APawn& Hero,float DeltaSeconds)
{
	if(RoomSites.IsEmpty()) return;
	const FVector At=Hero.GetActorLocation();
	TArray<TPair<double,int32>,TInlineAllocator<32>> Near;
	for(int32 I=0;I<RoomSites.Num();++I)
	{
		const FRoomSite& Site=RoomSites[I];
		const double Away=FVector::DistSquared2D(Site.Door,At);
		if(Away>FMath::Square(LeaveReach) && !Site.Shell && !Site.Load.IsValid()) continue;
		Near.Emplace(Within(RoomPlans[Site.Plan],Site.House,At,0.) ? 0. : FMath::Sqrt(Away),I);
	}
	Near.Sort([](const TPair<double,int32>& A,const TPair<double,int32>& B) { return A.Key<B.Key; });

	RoomNow=INDEX_NONE;
	const float Dark=OpenAir.Dark();
	for(int32 Rank=0;Rank<Near.Num();++Rank)
	{
		FRoomSite& Site=RoomSites[Near[Rank].Value];
		const FRoomPlan& Plan=RoomPlans[Site.Plan];
		const double Away=Near[Rank].Key;
		if(Rank<RoomsAwake && Away<LoadReach && !Site.Shell && !Site.Load.IsValid())
			Site.Load=UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(RoomPath(Plan.Name)+TEXT(".SM_Room_")+Plan.Name));
		if(Site.Load.IsValid() && Site.Load->HasLoadCompleted())
		{
			auto* Model=Cast<UStaticMesh>(Site.Load->GetLoadedAsset());
			bool bPrepared=Model!=nullptr;
#if WITH_EDITOR
			bPrepared=bPrepared && !Model->IsCompiling(); // a packaged game has nothing left to prepare
#endif
			if(bPrepared)
			{
				Site.Shell=NewObject<UStaticMeshComponent>(this);
				Site.Shell->SetupAttachment(RootComponent);
				Site.Shell->SetStaticMesh(Model);
				Site.Shell->SetRelativeTransform(Site.House.GetRelativeTransform(GetActorTransform()));
				Site.Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				// The sun and the room's own hearth, never the street lamps behind its walls.
				Site.Shell->SetLightingChannels(false,true,false);
				Site.Shell->RegisterComponent();
				Site.Load.Reset();
			}
		}
		const bool Leave=Away>LeaveReach || (Rank>RoomsAwake+1 && Away>SleepReach);
		if(Leave)
		{
			if(Site.Load.IsValid()) { Site.Load->CancelHandle(); Site.Load.Reset(); }
			if(Site.Awake) WakeRoom(Site,false);
			if(Site.Shell) { Site.Shell->DestroyComponent(); Site.Shell=nullptr; }
		}
		else if(Site.Shell && !Site.Awake && Away<WakeReach) WakeRoom(Site,true);
		else if(Site.Awake && Away>SleepReach) WakeRoom(Site,false);

		const double Threshold=FVector::Dist2D(Site.Door,At);
		const float Goal=Site.Awake && Threshold<(Site.Open>.5f ? 290. : 235.) && FMath::Abs(At.Z-Site.Door.Z)<160. ? 1.f : 0.f;
		if(Goal!=Site.Open)
		{
			if(Goal>0.f && Site.Open==0.f) DBAssets::Play(this,TEXT("creak"),Site.Door,.34f,FMath::FRandRange(.95f,1.2f));
			Site.Open=FMath::FInterpConstantTo(Site.Open,Goal,DeltaSeconds,Goal>0.f ? 2.6f : 1.5f);
			TurnLeaf(Site);
		}
		if(Site.Awake && Within(Plan,Site.House,At,6.))
		{
			RoomNow=Near[Rank].Value;
			// A journey saved indoors starts at the height of the ground under the floor.
			const double Floor=RoomToWorld(Plan,Site.House,FVector(0,0,8.)).Z;
			if(At.Z<Floor-6.) Hero.SetActorLocation(FVector(At.X,At.Y,Floor));
		}
		if(Site.Shell)
		{
			// Candles and hearths breathe a little. Each house has its own rhythm.
			const double T=GetWorld()->GetTimeSeconds()+Near[Rank].Value*7.3;
			const float Breath=1.f+.055f*FMath::PerlinNoise1D(float(T*3.1))+.035f*FMath::PerlinNoise1D(float(T*8.7));
			const float Clouds=1.f-.40f*FMath::Clamp(Weather.Cloud,0.f,1.f);
			Site.Shell->SetCustomPrimitiveDataFloat(0,RoomFire.GetValueOnGameThread()*Breath*FMath::Lerp(1.15f,1.f,Dark));
			Site.Shell->SetCustomPrimitiveDataFloat(1,RoomDay.GetValueOnGameThread()*(OpenAir.Day+.25f*OpenAir.Twilight)*Clouds+RoomNight.GetValueOnGameThread()+.8f*Flash);
		}
	}

	const float Goal=RoomNow!=INDEX_NONE ? 1.f : 0.f;
	Indoors=FMath::FInterpConstantTo(FMath::Lerp(Indoors,Goal,1.f-FMath::Exp(-DeltaSeconds*2.6f)),Goal,DeltaSeconds,.05f);
	if(RoomNow!=INDEX_NONE) RoomLit=Indoors*(RoomPlans[RoomSites[RoomNow].Plan].Hearth==1 ? 1.f : .25f);
	else RoomLit=FMath::Min(RoomLit,Indoors);
	if(FMath::Abs(Indoors-AppliedIndoors)>.03f || (Indoors==Goal && AppliedIndoors!=Goal))
	{
		AppliedIndoors=Indoors;
		LayDaylight(FMath::GridSnap(CanopyShade,1.f/64.f));
	}

	// The light of the nearest lanterns is already painted into the room. These two only reach people.
	TArray<TPair<double,FVector>,TInlineAllocator<8>> Lamps;
	int32 Green=INDEX_NONE;
	if(RoomNow!=INDEX_NONE)
	{
		const FRoomSite& Site=RoomSites[RoomNow];
		const FRoomPlan& Plan=RoomPlans[Site.Plan];
		for(int32 I=Plan.Lamp;I<Plan.Lamp+Plan.Lamps;++I)
		{
			const FVector P=Site.House.TransformPosition(FVector(RoomLamps[I].At[0],RoomLamps[I].At[1],RoomLamps[I].At[2]));
			if(RoomLamps[I].Brew) Green=I;
			Lamps.Emplace(FVector::DistSquared(P,At+FVector(0,0,120)),P);
		}
		Lamps.Sort([](const TPair<double,FVector>& A,const TPair<double,FVector>& B) { return A.Key<B.Key; });
	}
	for(int32 I=0;I<2;++I)
	{
		if(!RoomGlow.IsValidIndex(I))
		{
			if(!Lamps.IsValidIndex(I)) break;
			auto* Glow=NewObject<UPointLightComponent>(this);
			Glow->SetupAttachment(RootComponent);
			Glow->SetMobility(EComponentMobility::Movable);
			Glow->SetIntensityUnits(ELightUnits::Lumens);
			Glow->SetLightColor(FLinearColor(1.f,.50f,.19f));
			Glow->SetAttenuationRadius(460.f);
			Glow->SetSourceRadius(8.f);
			Glow->SetSpecularScale(.4f);
			Glow->SetCastShadows(false);
			Glow->SetVolumetricScatteringIntensity(0.f);
			Glow->SetLightingChannels(true,false,false);
			Glow->RegisterComponent();
			RoomGlow.Add(Glow);
		}
		auto* Glow=RoomGlow[I].Get();
		if(!Lamps.IsValidIndex(I)) { Glow->SetVisibility(false); continue; }
		Glow->SetVisibility(true);
		Glow->SetWorldLocation(Lamps[I].Value);
		const bool Brew=Green!=INDEX_NONE && FVector::DistSquared(Lamps[I].Value,RoomSites[RoomNow].House.TransformPosition(
			FVector(RoomLamps[Green].At[0],RoomLamps[Green].At[1],RoomLamps[Green].At[2])))<1.;
		Glow->SetLightColor(Brew ? FLinearColor(.25f,1.f,.22f) : FLinearColor(1.f,.50f,.19f));
		Glow->SetIntensity(RoomLampPower.GetValueOnGameThread()*Indoors*FMath::Lerp(1.8f,1.f,Dark));
	}
}

float ADBWorld::RoomFireShare() const { return RoomHearth.GetValueOnGameThread(); }

bool ADBWorld::OnRoomFloor(const FVector& P) const
{
	return RoomFloor.Contains(FIntPoint(FMath::FloorToInt32(P.X/50.),FMath::FloorToInt32(P.Y/50.)));
}

bool ADBWorld::AtRoomDoor(const FVector& P,double Reach) const
{
	for(const FRoomSite& Site:RoomSites)
	{
		const FVector Offset=P-Site.Door;
		if(Offset.SizeSquared2D()>FMath::Square(600.+Reach)) continue;
		const FVector Front=RoomFacing(Site.House,RoomPlans[Site.Plan].Turn).RotateVector(FVector(0,1,0));
		const double Ahead=Offset|Front,Beside=FMath::Abs(Offset.X*Front.Y-Offset.Y*Front.X);
		if(Ahead>-60. && Ahead<330.+RoomPlans[Site.Plan].Porch+Reach && Beside<70.+Reach) return true;
	}
	return false;
}

/** For scripted pictures and walks: the nearest house of this trade, a spot on its doorstep, and the way in. */
bool ADBWorld::FindRoom(const FString& Trade,const FVector& From,FVector& Step,double& Yaw,double& Depth) const
{
	double Best=DBL_MAX;
	for(const FRoomSite& Site:RoomSites)
	{
		const FRoomPlan& Plan=RoomPlans[Site.Plan];
		if(Trade!=TEXT("any") && Trade!=Plan.Trade && Trade!=Plan.Name) continue;
		const double Away=FVector::DistSquared2D(Site.Door,From);
		if(Away>=Best) continue;
		Best=Away;
		Yaw=RoomFacing(Site.House,Plan.Turn).Rotator().Yaw-90.;           // houses face their own +Y, so the way in is the other way
		Step=Site.Door-FRotator(0,Yaw,0).Vector()*(230.+Plan.Porch*.5);
		Step.Z=Elevation(Step.X,Step.Y);
		Depth=Plan.Deep;
	}
	return Best<DBL_MAX;
}
