#include "Creatures/DBMonster.h"
#include "ProceduralMeshComponent.h"
#include "World/DBWorld.h"

namespace DBRootSurge
{
	constexpr int32 Strands=5, Segments=22, Sides=6;
	constexpr double Spacing=50.;
	constexpr double Lifetime=.60;

	// Fixed topology across both moves. The component keeps its index
	// buffers between attacks and never creates a collision body.
	struct FSurface
	{
		TArray<FVector> P,N;
		TArray<FVector2D> UV;
		TArray<int32> Indices;
		TArray<FProcMeshTangent> Tangents;
		bool First;

		FSurface(bool NewSection,int32 Count,int32 Triangles) : First(NewSection)
		{
			P.Reserve(Count);
			N.Reserve(Count);
			UV.Reserve(Count);
			if(First) Indices.Reserve(Triangles*3);
		}

		void Draw(UProceduralMeshComponent& Mesh,int32 Section)
		{
			if(First) Mesh.CreateMeshSection(Section,P,Indices,N,UV,TArray<FColor>(),Tangents,false);
			else Mesh.UpdateMeshSection(Section,P,N,UV,TArray<FColor>(),Tangents);
		}
	};
}

void ADBMonster::AnchorRootSurge(const ADBWorld& World)
{
	using namespace DBRootSurge;
	RootReach.Reset();
	if(Aim.IsNearlyZero()) return;
	const FVector Start=GetActorLocation();
	Coils->SetWorldLocationAndRotation(Start,Aim.Rotation());
	const FVector Side=FVector::CrossProduct(FVector::UpVector,Aim);
	for(int32 I=0;I<Strands;++I)
	{
		const double Y=(I-Strands/2)*Spacing;
		const double X=FMath::Sqrt(FMath::Square(double(StrikeRadius()))-Y*Y);
		const FVector End=Start+Aim*X+Side*Y;
		const FVector Lift(0,0,30);
		const double Limit=World.TrunkFraction(Start+Lift,End+Lift);
		RootReach.Add(float(FMath::Max(0.,X*Limit-6.)));
	}
}

void ADBMonster::AnimateRootSurge()
{
	using namespace DBRootSurge;
	using dblade::MonsterState;
	// Eight fixed ticks of heaving earth after aim lock. Contact happens
	// along the whole lane at once. Only the crest travels down the roots.
	const int32 Frame=Rules.State==MonsterState::Windup ? -Rules.FramesToContact() :
		Rules.State==MonsterState::Strike ? Rules.Frame :
		Rules.State==MonsterState::Recover ? Rules.Attack().Active+Rules.Frame : -100;
	const double Time=double(Frame)/dblade::TicksPerSecond;
	if(Frame < -8 || Time>=Lifetime || !Terrain || IsHidden() || RootReach.Num()!=Strands)
	{
		if(Coils->IsVisible()) Coils->SetVisibility(false);
		return;
	}

	const FTransform Anchor=Coils->GetComponentTransform();
	auto Floor=[&](double X,double Y)
	{
		const FVector At=Anchor.TransformPosition(FVector(X,Y,0));
		return Terrain->Elevation(At.X,At.Y)-At.Z;
	};
	const bool Heavy=!Rules.Attack().Wardable;
	const double Force=Heavy ? 1. : .74;
	const double Rumble=FMath::SmoothStep(-.15,0.,Time);
	const double Settle=1.-FMath::SmoothStep(.16,.52,Time);
	const bool First=Coils->GetNumSections()==0;
	constexpr int32 Count=Strands*(Segments+1)*(Sides+1);
	FSurface Roots(First,Count,Strands*Segments*Sides*2);
	Roots.Tangents.Reserve(Count);
	FRandomStream Random(int32(Seed)^0x4a59);
	for(int32 Strand=0;Strand<Strands;++Strand)
	{
		const double Offset=(Strand-Strands/2)*Spacing;
		const double Span=RootReach[Strand];
		const double Phase=Random.FRand()*UE_TWO_PI;
		FVector Spine[Segments+1];
		for(int32 K=0;K<=Segments;++K)
		{
			const double T=double(K)/Segments;
			const double X=FMath::Lerp(-double(StrikeBack)+10.,Span,T);
			const double Curl=FMath::Sin(Phase+T*16.);
			const double Y=Offset*(.42+.58*FMath::SmoothStep(0.,.34,T))+Curl*9.;
			const double Pulse=1.-FMath::SmoothStep(0.,.145,FMath::Abs(Time-.135*T));
			const double Knuckle=.5+.5*FMath::Sin(Phase+T*22.+Curl);
			const double Rise=Time<0. ? Rumble*(11.+10.*Knuckle) :
				Force*Settle*(22.+Knuckle*22.+Pulse*23.);
			const double Edge=FMath::SmoothStep(0.,.1,T)*(1.-FMath::SmoothStep(.94,1.,T));
			Spine[K]=FVector(X,Y,Floor(X,Y)-15.+Rise*Edge*FMath::SmoothStep(40.,80.,Span));
		}
		for(int32 K=0;K<=Segments;++K)
		{
			const FVector Axis=(Spine[FMath::Min(K+1,Segments)]-Spine[FMath::Max(0,K-1)]).GetSafeNormal();
			const FVector Side=FVector::CrossProduct(FVector::UpVector,Axis).GetSafeNormal();
			const FVector Up=FVector::CrossProduct(Axis,Side);
			const double T=double(K)/Segments;
			const double Radius=(12.-7.*T)*(.9+.1*FMath::Cos(K*2.+Phase));
			for(int32 J=0;J<=Sides;++J)
			{
				const double U=double(J)/Sides, Angle=U*UE_TWO_PI+T*2.5;
				const FVector Normal=Side*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
				const int32 A=Roots.P.Add(Spine[K]+Normal*Radius);
				Roots.N.Add(Normal);
				Roots.UV.Add(FVector2D(U,T*4.));
				Roots.Tangents.Add(FProcMeshTangent(FVector::CrossProduct(Axis,Normal),false));
				if(First && K<Segments && J<Sides)
				{
					const int32 B=A+Sides+1;
					Roots.Indices.Append({A,B,A+1,A+1,B,B+1});
				}
			}
		}
	}
	Roots.Draw(*Coils,0);

	// Loose earth leaves the ridges in short ballistic arcs and sinks
	// into the sampled terrain. Keep debris well below the weapon hand.
	constexpr int32 Clods=45;
	FSurface Soil(First,Clods*6,Clods*8);
	for(int32 I=0;I<Clods;++I)
	{
		const int32 Lane=I%Strands;
		const double T=.1+.8*Random.FRand();
		const double Age=FMath::Max(0.,Time-.11*T);
		const double Span=RootReach[Lane];
		const double X=T*Span;
		const double Y=FMath::Clamp((Lane-Strands/2)*Spacing+Random.FRandRange(-14.f,14.f)+
			Age*Random.FRandRange(-90.f,90.f),-double(StrikeHalfWidth)+6.,double(StrikeHalfWidth)-6.);
		const double Speed=Random.FRandRange(180.f,340.f)*Force;
		const double Flight=FMath::Max(0.,Age*(Speed-700.*Age));
		const double Size=Random.FRandRange(1.1f,5.f);
		const FVector Centre(X,Y,Floor(X,Y)-6.+(Span>70. ? Flight : 0.));
		const int32 A=Soil.P.Num();
		for(int32 J=0;J<6;++J)
		{
			const double Angle=J*UE_HALF_PI+I+Age*8.;
			const FVector Normal=J<4 ? FVector(FMath::Cos(Angle),FMath::Sin(Angle),0) :
				FVector(0,0,J==4 ? 1. : -1.);
			Soil.P.Add(Centre+Normal*FVector(Size,Size*.79,Size*.63));
			Soil.N.Add(Normal);
			Soil.UV.Add(FVector2D(Normal.X,Normal.Y)*.2);
			if(First && J<4)
			{
				const int32 B=A+(J+1)%4;
				Soil.Indices.Append({A+4,B,A+J,A+5,A+J,B});
			}
		}
	}
	Soil.Draw(*Coils,1);
	if(!Coils->IsVisible()) Coils->SetVisibility(true);
}
