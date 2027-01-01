// Snowy Mountain City and Snowy Fortress Bridges: wind leaves snow against every
// wall and the doors are swept clear. Models come from tools/prepare_drifts.py.
#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

void ADBWorld::LayDrifts()
{
	if(SnowMask.IsEmpty() || DriftWalls.IsEmpty()) return;
	UHierarchicalInstancedStaticMeshComponent* Heaps[3]={};
	for(int32 I=0;I<3;++I)
	{
		const FString Name=FString::Printf(TEXT("drift_%c"),TCHAR(TEXT('a')+I));
		UStaticMesh* Shape=DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/Drifts/%s/StaticMeshes/%s"),*Name,*Name));
		if(!Shape) return;
		auto* Heap=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Heap->SetupAttachment(RootComponent);
		Heap->SetStaticMesh(Shape);
		Heap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Heap->SetCastShadow(false);
		Heap->SetCullDistances(9000,14000);
		Heap->RegisterComponent();
		Heaps[I]=Heap;
	}
	auto Inside=[&](const FVector& P,double Margin,int32 Self)
	{
		for(int32 W=0;W<DriftWalls.Num();++W)
		{
			if(W==Self) continue;
			const FHallWing& Wall=DriftWalls[W];
			if(FVector::DistSquared2D(P,Wall.Frame.GetLocation())>FMath::Square(Wall.Extent.Size2D()+Margin)) continue;
			const FVector Local=Wall.Frame.InverseTransformPositionNoScale(P).GetAbs();
			if(Local.X<Wall.Extent.X+Margin && Local.Y<Wall.Extent.Y+Margin) return true;
		}
		return false;
	};
	int32 Count=0;
	// The town's storms come down from the north-west.
	const FVector Wind=FVector(.72,.69,0.);
	for(int32 W=0;W<DriftWalls.Num();++W)
	{
		const FHallWing& Wall=DriftWalls[W];
		const FVector Middle=Wall.Frame.GetLocation();
		if(SnowMask[DBFrontier::Index(Middle.X,Middle.Y)]<110) continue;
		FRandomStream Draw(int32(GetTypeHash(FIntPoint(FMath::RoundToInt32(Middle.X),FMath::RoundToInt32(Middle.Y)))));
		for(int32 Side=0;Side<4;++Side)
		{
			const bool Ends=Side>1;
			const double Sign=Side%2 ? 1. : -1.;
			const FVector Out=Wall.Frame.TransformVectorNoScale(Ends ? FVector(Sign,0,0) : FVector(0,Sign,0));
			// The model's +Y looks away from the wall.
			const FVector Along=FVector(Out.Y,-Out.X,0.);
			const double Half=Ends ? Wall.Extent.Y : Wall.Extent.X;
			const double Depth=Ends ? Wall.Extent.X : Wall.Extent.Y;
			if(Half<110.) continue;
			// Deepest where the wind meets the wall, still some behind it.
			const double Blown=FMath::Abs(FVector::DotProduct(Out,Wind));
			const int32 Steps=FMath::Max(1,FMath::RoundToInt32(Half*2./235.));
			for(int32 K=0;K<Steps;++K)
			{
				const double Chance=Draw.FRand(),Size=Draw.FRand(),Shift=Draw.FRandRange(-35.f,35.f);
				const int32 Shape=Draw.RandRange(0,2);
				if(Chance>.42+.42*Blown) continue;
				const double Long=FMath::Min(.80+.35*Size,Half/150.);
				const double At=FMath::Clamp(((K+.5)/Steps*2.-1.)*Half+Shift,-Half+120.*Long,Half-120.*Long);
				FVector P=Middle+Out*Depth+Along*At;
				P.Z=Elevation(P.X,P.Y);
				// Walls that stand on piers, arches or upper floors have no snow at their foot.
				if(FMath::Abs(Middle.Z-Wall.Extent.Z-P.Z)>160.) continue;
				const FVector Foot=P+Out*150.;
				const int32 Cell=DBFrontier::Index(Foot.X,Foot.Y);
				if(SnowMask[Cell]<110 || RoadMask[Cell]>60 || WaterDepth(Foot)>-15.) continue;
				if(Inside(Foot,30.,W) || Inside(P+Out*12.,0.,W)) continue;
				if(DriftDoors.ContainsByPredicate([&](const FVector& Door){ return FVector::DistSquared2D(Door,P)<FMath::Square(290.); })) continue;
				const FVector Left=P-Along*130.*Long,Right=P+Along*130.*Long;
				const double Rise=Elevation(Right.X,Right.Y)-Elevation(Left.X,Left.Y),Fall=Elevation(Foot.X,Foot.Y)-P.Z;
				if(FMath::Abs(Rise)>150. || FMath::Abs(Fall)>75.) continue;
				const FVector Forward=(Along*260.*Long+FVector(0,0,Rise)).GetSafeNormal();
				const FVector Away=(Out*150.+FVector(0,0,Fall)).GetSafeNormal();
				Heaps[Shape]->AddInstance(FTransform(FRotationMatrix::MakeFromXY(Forward,Away).ToQuat(),P-FVector(0,0,3.),
					FVector(Long,.75+.4*Size,(.55+.75*Size)*(.7+.5*Blown))),true);
				++Count;
			}
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Snow drifts: %d against %d walls"),Count,DriftWalls.Num());
	DriftWalls.Empty();
	DriftDoors.Empty();
}
