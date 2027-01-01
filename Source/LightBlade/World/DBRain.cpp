#include "World/DBWorld.h"

#include "Camera/PlayerCameraManager.h"
#include "DBAssets.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "World/DBTitanArenas.h"

namespace DBRain
{
	constexpr int Drops=520,Splashes=190,Sparks=70;
	constexpr double Reach=1150.,Column=900.;

	double Wrap(double Value,double Span) { return Value-Span*FMath::FloorToDouble(Value/Span); }
}

// Thin falling streaks in a box that travels with the lens. Each drop has a
// fixed place in the world, so the rain stays put when the camera turns. High
// ground gets slow snowflakes from the same mesh.
void ADBWorld::UpdateRain()
{
	using namespace DBRain;
	// Leaves catch most of it, but the deep forest still drips.
	const double Force=Weather.Rain*(1.-.7*FMath::Max(0.f,CanopyShade-ArenaGloom))*(Indoors>.4f || ArenaRoof>.25f ? 0. : 1.);
	const APlayerCameraManager* Lens=UGameplayStatics::GetPlayerCameraManager(this,0);
	if(Force<.03 || !Lens)
	{
		if(RainMesh && RainMesh->IsVisible()) RainMesh->SetVisibility(false);
		return;
	}
	if(!RainMesh)
	{
		auto* Material=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight"));
		if(!Material) return;
		RainMesh=NewObject<UProceduralMeshComponent>(this);
		RainMesh->SetupAttachment(RootComponent);
		RainMesh->SetCastShadow(false);
		RainMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RainMesh->SetCanEverAffectNavigation(false);
		RainMesh->SetMaterial(0,Material);
		RainMesh->RegisterComponent();
	}
	const FVector Eye=Lens->GetCameraLocation();
	const double Now=GetWorld()->GetTimeSeconds();
	// Over the two open boss arenas it pours, also in the snow country, and every drop that lands on the stone jumps.
	const int32 Court=ArenaMood[0]>.5f ? DBTitanArenas::Temple : ArenaMood[1]>.5f ? DBTitanArenas::Terrace : INDEX_NONE;
	const bool Flakes=ColdAir>.5f && Court==INDEX_NONE;
	const FVector Fall=Flakes ? FVector(38.,16.,-125.) : FVector(120.,45.,-1150.);
	const FVector Along=Flakes ? FVector(0.,0.,1.5) : Fall*.052;
	const double Bright=(Court==INDEX_NONE ? 1. : 1.9)*Force*FMath::Lerp(Flakes ? 120. : 34.,Flakes ? 26. : 8.,double(OpenAir.Dark()));
	TArray<FVector> Points;
	TArray<FColor> Colours;
	Points.Reserve((Drops+Splashes+Sparks)*4);
	Colours.Reserve((Drops+Splashes+Sparks)*4);
	const FRandomStream Seed(7331);
	for(int I=0;I<Drops;++I)
	{
		const FVector Home(Seed.FRandRange(0.f,2300.f),Seed.FRandRange(0.f,2300.f),Seed.FRandRange(0.f,900.f));
		const double Haste=.85+.3*Seed.FRand();
		const FVector Travelled=Home+Fall*(Now*Haste)-Eye;
		FVector P(Wrap(Travelled.X+Reach,2.*Reach)-Reach,Wrap(Travelled.Y+Reach,2.*Reach)-Reach,Wrap(Travelled.Z+Column*.5,Column)-Column*.5);
		if(Flakes) P+=FVector(FMath::Sin(Now*1.7+I),FMath::Cos(Now*1.3+I*2.),0.)*9.;
		const double Range=P.Size();
		const FVector Across=(Along^P).GetSafeNormal()*(Flakes ? .75 : .22+Range*.00028);
		// Fade at the edges of the box and right in front of the lens.
		const double Fade=FMath::SmoothStep(70.,210.,Range)*(1.-FMath::SmoothStep(760.,Reach,Range));
		const FColor Head(150,168,180,uint8(FMath::Clamp(Bright*Fade,0.,255.))),Tail(150,168,180,Flakes ? Head.A : 0);
		Points.Append({P-Across,P+Across,P+Across-Along,P-Across-Along});
		Colours.Append({Head,Head,Tail,Tail});
	}
	// The list keeps its length, so the mesh is only updated. What is not in use has no size.
	auto Fleck=[&](const FVector& At,double Wide,double Tall,const FColor& C)
	{
		const FVector Side=(FVector::UpVector^At).GetSafeNormal()*Wide,Up(0.,0.,Tall);
		Points.Append({At-Side,At+Side,At+Side+Up,At-Side+Up});
		Colours.Append({C,C,C,C});
	};
	const double Stone=Court==INDEX_NONE ? 0. : Elevation(DBTitanArenas::Sites[Court].X,DBTitanArenas::Sites[Court].Y)+7.;
	for(int I=0;I<Splashes;++I)
	{
		const double Turn=Now*2.6+I*.377,Age=FMath::Frac(Turn);
		const FRandomStream Throw(I*733+int32(FMath::FloorToDouble(Turn)*7919.)%100003);
		const FVector2D Spot(Eye.X+Throw.FRandRange(-1000.f,1000.f),Eye.Y+Throw.FRandRange(-1000.f,1000.f));
		const FVector P(Spot.X-Eye.X,Spot.Y-Eye.Y,Stone-Eye.Z);
		const bool Falls=Court!=INDEX_NONE && DBTitanArenas::Inside(Court,FVector(Spot.X,Spot.Y,0.),-1.);
		const double Fade=Falls ? (1.-Age)*FMath::SmoothStep(90.,220.,P.Size())*(1.-FMath::SmoothStep(700.,1000.,P.Size())) : 0.;
		const double Size=Falls ? 1. : 0.;
		Fleck(P,Size*(1.2+5.*Age),Size*(1.+15.*Age*(1.-Age)),FColor(160,182,196,uint8(FMath::Clamp(2.3*Bright*Fade,0.,200.))));
	}
	// Embers rise from the cracked flags of the temple.
	static const FVector2D Hearths[]={{-4.,1.},{5.,7.},{1.,-8.},{-8.,-6.},{9.,-2.}};
	for(int I=0;I<Sparks;++I)
	{
		const double Age=FMath::Frac(Now*(.16+.10*FMath::Frac(I*.618))+I*.377);
		const FVector2D& Hearth=Hearths[I%UE_ARRAY_COUNT(Hearths)];
		const FVector2D Spot=DBTitanArenas::Spot(DBTitanArenas::Temple,Hearth.X+1.6*FMath::Sin(I*2.4)+.5*FMath::Sin(Now*1.3+I),Hearth.Y+1.6*FMath::Cos(I*3.1)+.5*FMath::Cos(Now*1.1+I*2.));
		const double Size=Court==DBTitanArenas::Temple ? 1.1+1.3*FMath::Frac(I*.371) : 0.;
		const double Fade=FMath::SmoothStep(0.,.08,Age)*(1.-FMath::SmoothStep(.5,1.,Age));
		Fleck(FVector(Spot.X-Eye.X,Spot.Y-Eye.Y,Stone+460.*Age-Eye.Z),Size,2.*Size,FColor(255,106,26,uint8(235.*Fade)));
	}
	RainMesh->SetVisibility(true);
	RainMesh->SetWorldLocation(Eye);
	if(RainMesh->GetNumSections())
	{
		RainMesh->UpdateMeshSection(0,Points,{}, {},Colours,{});
		return;
	}
	TArray<int32> Faces;
	for(int I=0;I<Drops+Splashes+Sparks;++I)
	{
		const int A=I*4;
		Faces.Append({A,A+1,A+2,A,A+2,A+3});
	}
	RainMesh->CreateMeshSection(0,Points,Faces,{}, {},Colours,{},false);
}
