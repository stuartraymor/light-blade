#pragma once

#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Hollowpine's fixtures are built once in the same local centimetre frame
// as lamp_post. Only the existing shared lantern haze draws the moving wick.
namespace DBRoadLantern
{
	inline bool ForgedKnee(int Variant) { return Variant%3==1; }
	inline double BraceHeight(int Variant) { return 226.+Variant%4*3.; }
	inline double BraceReach(int Variant) { return 56.+Variant%3*4.; }
	inline double BeamLength(int Variant) { return 100.+Variant%4*5.; }

	// Four nine-vertex fans on each side, matching the shared town haze
	// index buffer. Only graze the grain where direct light cannot reach.
	inline void TimberBounce(TArray<FVector>& HazePoints,TArray<FColor>& HazeTint,int32& Joint,
		const FVector& ToLamp,const FVector& Aim,const FVector& Arm,const FVector& Side,double Warm,int32 Road)
	{
		const int Variant=Road%6;
		const FVector Post=ToLamp-Arm*85.-FVector(0,0,245);
		const FVector BraceA=Post+Arm*5.+FVector(0,0,BraceHeight(Variant));
		const FVector BraceB=Post+Arm*BraceReach(Variant)+FVector(0,0,289);
		const FVector Width=((BraceB-BraceA)^Side).GetSafeNormal();
		for(int Face:{-1,1})
		{
			const FVector Normal=Side*Face;
			const double Glance=Warm*FMath::Max(0.,-(Aim|Normal));
			auto Bounce=[&](FVector A,FVector Mid,FVector B,FVector HalfWidth,double Energy)
			{
				auto Sample=[&](FVector P,double Level)
				{
					HazePoints[Joint]=P;
					HazeTint[Joint++]=FColor(11,5,2,uint8(FMath::RoundToInt(Energy*Glance*Level)));
				};
				Sample(Mid,1.);
				Sample(Mid+HalfWidth,1.17);
				Sample(B+HalfWidth,.67);
				Sample(B,.56);
				Sample(B-HalfWidth,.12);
				Sample(Mid-HalfWidth,.24);
				Sample(A-HalfWidth,0.);
				Sample(A,0.);
				Sample(A+HalfWidth,0.);
			};
			const FVector Stem=Post+Normal*9.08;
			Bounce(Stem+FVector(0,0,48),Stem+FVector(0,0,214),Stem+FVector(0,0,279),Arm*6.7,19.);
			const FVector Beam=Post+Normal*7.01+FVector(0,0,292);
			Bounce(Beam-Arm*9.,Beam+Arm*72.,Beam+Arm*(BeamLength(Variant)-2.),FVector(0,0,-5.),21.);
			if(!ForgedKnee(Variant))
			{
				const FVector Offset=Normal*4.89;
				Bounce(BraceA+Offset,(BraceA+BraceB)*.5+Offset,BraceB+Offset,-Width*3.7,17.);
			}
			// Collapse unused fans, retaining the same town index buffer.
			const int Spare=ForgedKnee(Variant) ? 18 : 9;
			for(int K=0;K<Spare;++K) HazePoints[Joint++]=ToLamp;
		}
	}

	struct FSection
	{
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<int32> Faces;
		TArray<FColor> Paint;
		TArray<FProcMeshTangent> Tangents;

		void Panel(FVector A,FVector B,FVector C,FVector D,FColor Colour,double Offset=0.)
		{
			const FVector U=(B-A).GetSafeNormal(),N=(U^(D-A)).GetSafeNormal();
			const FVector V=N^U;
			const int I=Points.Num();
			const FVector Corners[]={A,B,C,D};
			const int Count=C==D ? 3 : 4;
			for(int K=0;K<Count;++K)
			{
				const FVector& P=Corners[K];
				Points.Add(P);
				Normals.Add(N);
				Paint.Add(Colour);
				Tangents.Emplace(U,false);
				UV.Emplace(Offset+((P-A)|U)*.0038,((P-A)|V)*.0038);
			}
			Faces.Append({I,I+2,I+1});
			if(Count==4) Faces.Append({I,I+3,I+2});
		}

		// Hand-hewn corners and a slightly twisted end. Each face samples
		// a different longitudinal strip of the scanned oak.
		void Timber(FVector A,FVector B,double Width,double Depth,double Grain)
		{
			const FVector Z=(B-A).GetSafeNormal();
			const FVector U=((FVector::RightVector^Z).GetSafeNormal())*Width;
			const FVector V=FVector::RightVector*Depth;
			const FVector Rim[]={-U-V*.8,-U*.71-V,U*.84-V,U-V*.74,U+V*.69,U*.78+V,-U*.8+V,-U+V*.81};
			const FQuat Twist(Z,.038*FMath::Sin(Grain*47.));
			for(int K=0;K<8;++K)
			{
				const FVector L=Rim[K],R=Rim[(K+1)%8];
				const FVector P=Twist.RotateVector(L),Q=Twist.RotateVector(R);
				Panel(A+L,A+R,B+Q,B+P,FColor::White,Grain+.073*K);
				Panel(A,A+R,A+L,A+L,FColor::White,Grain);
				Panel(B,B+P,B+Q,B+Q,FColor::White,Grain);
			}
		}

		void Forge(FVector A,FVector B,double R,double S,FColor Colour,int Sides=6)
		{
			const FVector Z=(B-A).GetSafeNormal();
			const FVector U=((FMath::Abs(Z.Z)>.96 ? FVector::RightVector : FVector::UpVector)^Z).GetSafeNormal();
			const FVector V=Z^U;
			FVector L=U;
			for(int K=1;K<=Sides;++K)
			{
				const double Angle=UE_TWO_PI*K/Sides;
				const FVector Q=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
				// Uneven oxide on the wider hammered faces. Smaller bars
				// keep a clean silhouette without high-frequency speckle.
				FColor Finish=Colour;
				if(R>4. || S>4.)
				{
					const double Tarnish=.83+.17*FMath::Sin(K*4.23+A.Z*.61);
					Finish.R=uint8(Colour.R*Tarnish);
					Finish.G=uint8(Colour.G*(.55+.45*Tarnish));
				}
				Panel(A+L*R,A+Q*R,B+Q*S,B+L*S,Finish);
				L=Q;
			}
		}

		void Apply(UProceduralMeshComponent* Post,int Index,UMaterialInterface* Material) const
		{
			Post->CreateMeshSection(Index,Points,Faces,Normals,UV,Paint,Tangents,false);
			Post->SetMaterial(Index,Material);
		}
	};

	inline bool Build(AActor& Owner,const FVector& Foot,double Yaw,int Variant,FVector& Bulb)
	{
		auto* Model=DBAssets::Find<UStaticMesh>(TEXT("Trial/Town/lamp_post/lamp_post/StaticMeshes/lamp_post"));
		auto* Oak=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak"));
		auto* Metal=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint"));
		if(!Model || !Oak || !Metal) return false;
		// Match Landmark's bounds-based placement exactly, including the
		// small lateral offset and the buried base of the original mesh.
		const FBox Bounds=Model->GetBoundingBox();
		FVector Centre=Bounds.GetCenter();
		Centre.Z=Bounds.Min.Z;
		const FRotator Turn(0,Yaw,0);
		const FTransform Pose(Turn,Foot-Turn.RotateVector(Centre));
		const FVector Wick(85,0,245);
		Bulb=Pose.TransformPosition(Wick);

		FSection Wood,Smith;
		const FVector Up=FVector::UpVector;
		const FColor Iron(33,30,26),Patina(77,58,34),Brass(143,92,38),Wear(172,108,56);
		const bool Tall=ForgedKnee(Variant);
		const double Tip=Tall ? 323. : 310.+Variant%4*2.;
		const double BeamEnd=BeamLength(Variant);
		Wood.Timber({0,0,-9},{0,0,Tip},9.,8.6,.27*Variant);
		Wood.Timber({-14.-Variant*1.9,0,292},{BeamEnd,0,292},7.,6.5,.13*Variant+.2);
		if(!Tall)
			Wood.Timber({5,0,BraceHeight(Variant)},{BraceReach(Variant),0,289},5.,4.5,.17*Variant+.6);
		// The hanger band and end ferrule wrap the actual crossbeam.
		for(double X:{84.,BeamEnd-5.})
		{
			Smith.Forge({X-2.,0,292},{X+2.,0,292},9.58,9.58,Iron,8);
			Smith.Forge({X+1.,0,292},{X+2.5,0,292},9.85,9.64,Brass,8);
		}
		// Riveted heels, binding hoops and a peaked cap on the split post.
		for(double H:{13.,38.,220.,284.,Tip-7.})
		{
			const double R=H<40. ? 13.5 : 12.7;
			Smith.Forge(Up*H,Up*(H+6.),R,R,Iron,8);
			Smith.Forge(Up*(H+5.),Up*(H+7.),R+.6,R,Brass,8);
		}
		Smith.Forge(Up*Tip,Up*(Tip+(Tall?18.:8.)),13.1,.3,Patina,8);
		// Close the top of the heel socket with a sloping rain lip.
		Smith.Forge(Up*14.,Up*43.,13.4,12.9,Patina,8);
		Smith.Forge(Up*45.,Up*49.,13.7,8.6,Iron,8);
		for(int S:{-1,1})
			for(double H:{41.,223.,292.})
				Smith.Forge({0,6.*S,H},{0,13.*S,H},3.2,1.1,Wear);
		// The taller posts have a forged scroll instead of a timber brace.
		// Start the curl at a real joint on the knee so it cannot float.
		FVector Last(6,0,221);
		for(int K=1;K<=9;++K)
		{
			const double T=K/9.,U=1.-T;
			const FVector P(6.*U*U+(Tall?33.:19.)*U*T+70.*T*T,0,221.*U*U+534.*U*T+287.*T*T);
			const double Gauge=Tall ? 2.54 : 1.6;
			Smith.Forge(Last,P,K==1?4.:Gauge,K==9?3.4:Gauge,Patina,5);
			Last=P;
			if(Tall && K==7)
			{
				const FVector Hub=P-Up*11.;
				FVector Tail=P;
				for(int J=1;J<=12;++J)
				{
					const double A=J*.57;
					const FVector Next=Hub+FVector(FMath::Sin(A),0,FMath::Cos(A))*(11.-J*.62);
					Smith.Forge(Tail,Next,1.24,J==12?1.95:1.26,J>9?Brass:Patina,4);
					Tail=Next;
				}
			}
		}
		// Burnished roof, lower oil cup, rolled lips and hanging finial.
		auto Rim=[&](double A,double B,double R,double S,FColor Colour)
		{
			Smith.Forge(Wick+Up*A,Wick+Up*B,R,S,Colour,8);
		};
		Rim(-33,-24,.3,5.,Brass);
		Rim(-24,-17,5.,20.,Patina);
		Rim(-17,-15.5,20.,20.,Wear);
		Rim(-15.5,-13.,20.,19.,Iron);
		Rim(-13.,-12.5,19.,.3,Brass);
		Rim(14.,15.,.3,21.6,Patina);
		Rim(15.,17.,21.6,22.8,Wear);
		Rim(17.,19.,22.8,22.1,Iron);
		Rim(19.,Tall?27.:25.,22.1,5.,Patina);
		Rim(Tall?27.:25.,28.,5.,3.5,Brass);
		// Open panes show the moving flame. Alternate diamond lattice,
		// six-sided guard and horizontal storm band.
		const int Rails=Variant%3==0 ? 4 : 6;
		auto Pillar=[&](int K)
		{
			const double A=UE_TWO_PI*(K+.5)/Rails+(Variant%3-1)*.14;
			return FVector(FMath::Cos(A),FMath::Sin(A),0);
		};
		for(int K=0;K<Rails;++K)
		{
			const FVector R=Pillar(K),Q=Pillar(K+1);
			const FVector Base=Wick+R*15.-Up*15.,Cap=Wick+R*17.+Up*17.;
			Smith.Forge(Base,Cap,1.86,1.91,Iron,6);
			Smith.Forge(Base,Base+Up*6.,2.68,2.21,Brass);
			Smith.Forge(Cap-Up*5.,Cap,2.12,2.65,Patina);
			if(Rails==4)
			{
				Smith.Forge(Base,Wick+Q*17.+Up*16.,.69,.69,Patina,4);
				Smith.Forge(Cap,Wick+Q*15.-Up*14.,.69,.69,Patina,4);
			}
			else if(!Tall) Smith.Forge(Wick+R*16.+Up*4.,Wick+Q*16.+Up*4.,.93,.93,Brass,4);
		}
		for(int Link=0;Link<3;++Link)
		{
			const FVector Pivot=Wick+Up*(29.+5.2*Link);
			const FVector Axis=Link%2 ? FVector(.53,.848,0) : FVector(.848,-.53,0);
			FVector Start=Pivot+Axis*3.;
			for(int J=1;J<=8;++J)
			{
				const double A=J*UE_PI*.25;
				const FVector P=Pivot+Axis*(3.*FMath::Cos(A))+Up*(4.*FMath::Sin(A));
				const FVector Lap=(P-Start).GetSafeNormal()*.31;
				Smith.Forge(Start-Lap,P+Lap,.88,.88,Link==1?Brass:Iron,4);
				Start=P;
			}
		}
		// Lighting channels belong to a component, not to each section.
		// Split the same two draws so the existing bulb lights the oak grain
		// while the iron next to the wick stays out of its specular hotspot.
		auto Install=[&](const FSection& Surface,UMaterialInterface* Material,bool Timber)
		{
			auto* Post=NewObject<UProceduralMeshComponent>(&Owner);
			Post->SetupAttachment(Owner.GetRootComponent());
			Post->SetRelativeTransform(Pose);
			Post->SetLightingChannels(Timber,!Timber,false);
			Post->SetCastShadow(false);
			Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Post->SetCanEverAffectNavigation(false);
			Post->SetCullDistance(13000.f);
			Surface.Apply(Post,0,Material);
			Post->RegisterComponent();
		};
		Install(Wood,Oak,true);
		Install(Smith,Metal,false);
		UE_LOG(LogTemp,Verbose,TEXT("Hollowpine lantern %d, %d triangles, wick %s"),
			Variant,(Wood.Faces.Num()+Smith.Faces.Num())/3,*Bulb.ToString());
		return true;
	}
}
