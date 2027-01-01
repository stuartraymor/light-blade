#pragma once

#include "CoreMinimal.h"
#include "DBAssets.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace DBFrontier
{
	// Blackthorn's short runs of dry oak share a single, static vertex-painted
	// section. The hedge planner supplies the snapped ends and keeps its own
	// random stream so changing the wood never shifts a post or brush patch.
	class FSplitRails
	{
		TArray<FVector> Points, Normals;
		TArray<FColor> Paint;
		TArray<int32> Faces;
		FRandomStream Grain{19233};
		const FVector Origin;

		void Corner(const FVector& P, const FVector& N, const FLinearColor& C)
		{
			Points.Add(P);
			Normals.Add(N);
			Paint.Add(C.ToFColor(false));
		}

	public:
		explicit FSplitRails(const FVector& InOrigin) : Origin(InOrigin) {}

		// All measurements in centimetres. Narrow facets down the two broad
		// sides give a recessed grain line between the hand-split faces.
		void Timber(FVector A, FVector B, double Width, double Height, bool Upright=false)
		{
			A-=Origin;
			B-=Origin;
			const FVector Axis=(B-A).GetSafeNormal();
			const FVector Side=((Upright ? FVector::ForwardVector : FVector::UpVector)^Axis).GetSafeNormal();
			const FVector Top=Axis^Side;
			const bool Peg=Width<6.;
			const FVector2D Section[]={{-.68,-1.},{.72,-1.},{1.,-.63},{1.,-.23},
				{.91,-.15},{1.,.62},{.55,1.},{-.67,.96},{-1.,.74},{-1.,.26},{-.91,.16},{-1.,-.7}};
			constexpr int Count=UE_ARRAY_COUNT(Section);
			const double Shrink=Peg?1.:Grain.FRandRange(.76f,.97f);
			const FVector Bend=Peg ? FVector::ZeroVector :
				Side*Grain.FRandRange(-1.8f,1.8f)+Top*Grain.FRandRange(-1.4f,.9f);
			const FLinearColor Dry=Peg ? FLinearColor(.40f,.282f,.158f) :
				FLinearColor(.236f,.166f,.105f)*Grain.FRandRange(.72f,1.20f);
			const FLinearColor Cut=Dry*1.45f;
			const FLinearColor Foot=Upright ? FLinearColor(.045f,.046f,.022f) : Dry*.89f;
			FVector Rings[3][Count];
			for(int I=0;I<Count;++I)
			{
				const FVector Offset=(Side*(Section[I].X*Width)+Top*(Section[I].Y*Height))*.5;
				const double Split=Peg?0.:Grain.FRandRange(-1.1f,1.1f);
				Rings[0][I]=A+Offset;
				Rings[1][I]=FMath::Lerp(A,B,.42)+Bend+Offset*(.52+.48*Shrink);
				Rings[2][I]=B+Offset*Shrink+Axis*(Split+(Upright ? Section[I].Y*2.3 : 0.));
			}
			for(int I=0;I<Count;++I)
			{
				const int J=(I+1)%Count;
				const float Stain=(I==3 || I==9) && !Peg ? .26f : Grain.FRandRange(.71f,1.19f);
				const int Base=Points.Num();
				for(int Row=0;Row<3;++Row)
				{
					const FVector& P=Rings[Row][I];
					const FVector& Q=Rings[Row][J];
					const FVector N=((Q-P)^Axis).GetSafeNormal();
					const FLinearColor Colour=(Row==0 ? Foot : Dry)*Stain;
					Corner(P,N,Colour);
					Corner(Q,N,Colour*.92f);
					if(Row>0)
					{
						const int K=Base+2*(Row-1);
						Faces.Append({K,K+2,K+3,K,K+3,K+1});
					}
				}
				for(int End:{0,2})
				{
					const FVector N=End ? Axis : -Axis;
					const FVector C=End ? B : A;
					const int K=Points.Num();
					Corner(C,N,Cut*.73f);
					Corner(Rings[End][I],N,Cut*Stain);
					Corner(Rings[End][J],N,Cut);
					Faces.Append({K,K+(End?2:1),K+(End?1:2)});
				}
			}
		}

		void Finish(AActor& World)
		{
			if(Faces.IsEmpty()) return;
			auto* Fence=NewObject<UProceduralMeshComponent>(&World);
			Fence->SetupAttachment(World.GetRootComponent());
			Fence->SetRelativeLocation(Origin);
			Fence->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Fence->SetCanEverAffectNavigation(false);
			Fence->SetCullDistance(11100);
			Fence->CreateMeshSection(0,Points,Faces,Normals,TArray<FVector2D>(),Paint,TArray<FProcMeshTangent>(),false);
			Fence->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Fence->RegisterComponent();
			UE_LOG(LogTemp,Display,TEXT("Blackthorn split rail triangles=%d"),Faces.Num()/3);
		}
	};
}
