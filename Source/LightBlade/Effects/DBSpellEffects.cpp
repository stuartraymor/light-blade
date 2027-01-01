#include "Encounters/DBGameMode.h"
#include "Player/DBHero.h"
#include "Effects/DBFxMesh.h"
#include "Core/CombatCore.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

using namespace dblade;

namespace { constexpr int WaveFrames=24; }

ADBWave::ADBWave()
{
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.bStartWithTickEnabled=false;
	// Draw after the simulation has moved the crescent and the camera has settled.
	PrimaryActorTick.TickGroup=TG_PostUpdateWork;
	RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Arc=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Arc"));
	Arc->SetupAttachment(RootComponent);
	Light=CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetIntensityUnits(ELightUnits::Unitless);
	Light->SetUseInverseSquaredFalloff(false);
	Light->SetLightFalloffExponent(2.5f);
	Light->SetIntensity(2.6f);
	Light->SetAttenuationRadius(330.f);
	Light->SetSourceRadius(18.f);
	Light->SetCastShadows(false);
}

void ADBHero::AnimateCast()
{
	const bool Lance=Rules.Current==Move::LightLance;
	const bool Casting=Rules.State==HeroState::Attacking && (Lance || Rules.Current==Move::Crescent);
	const int Release=Casting ? GetMove(Rules.Current).Startup : 0;
	if(!Casting || Rules.Frame>Release+9)
	{
		if(CastingVeil && CastingVeil->IsVisible()) CastingVeil->SetVisibility(false);
		return;
	}
	if(!CastingVeil)
	{
		CastingVeil=NewObject<UProceduralMeshComponent>(this);
		CastingVeil->SetupAttachment(RootComponent);
		DBFx::Prepare(CastingVeil);
		CastingVeil->RegisterComponent();
	}
	CastingVeil->SetVisibility(true);
	const double U=double(Rules.Frame)/Release;
	const FVector Hand=Body && Body->DoesSocketExist(TEXT("hand_r"))
		? GetActorTransform().InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_r")))
		: FVector(42.,35.,115.);
	// Keep the seal outside the hood until the wrist snaps into line.
	const FVector Focus=FMath::Lerp(Hand+FVector(12.,22.,11.),FVector(96.,14.,122.),FMath::SmoothStep(.5,1.,U));
	FDBFxCanvas Canvas;
	DBFx::Begin(Canvas,CastingVeil);
	DBFx::Cast(Canvas,Element,Focus,double(Rules.Frame)/TicksPerSecond,FMath::SmoothStep(0.,1.,U),
		FMath::SmoothStep(0.,9.,double(Rules.Frame-Release)),Lance);
	DBFx::Flush(CastingVeil,Canvas);
}

void ADBWave::Launch(const FVector& From,const FVector& Direction,float InDamage)
{
	Damage=InDamage;
	// The simulation traces the leading edge 80 cm ahead of the actor.
	Velocity=Direction*((GetMove(dblade::Move::Crescent).Range*100.f-170.f)/FramesLeft);
	SetActorLocationAndRotation(From,FRotator(0.f,Direction.Rotation().Yaw,24.f));
	Light->SetLightColor(FLinearColor::FromSRGBColor(DBElementProfile(Element).Edge));
	DBFx::Prepare(Arc);
	SetActorTickEnabled(true);
	Draw();
}

void ADBWave::CastLance(const FVector& From,const FVector& Direction,float Reach)
{
	SetActorLocationAndRotation(From,Direction.Rotation());
	BeamReach=Reach;
	Light->SetLightColor(FLinearColor::FromSRGBColor(DBElementProfile(Element).Edge));
	DBFx::Prepare(Arc);
	SetActorTickEnabled(true);
	SetLifeSpan(.52f);
	Draw();
}

void ADBWave::Draw()
{
	FDBFxCanvas Canvas;
	DBFx::Begin(Canvas,Arc);
	if(BeamReach>0.f)
	{
		DBFx::Lance(Canvas,Element,BeamReach,BeamTime);
		Light->SetRelativeLocation(FVector(BeamReach*(.12+.83*FMath::SmoothStep(0.,.12,double(BeamTime))),0.,0.));
		Light->SetIntensity(float(6.2*(1.-FMath::SmoothStep(.26,.5,double(BeamTime)))));
	}
	else
	{
		// Tied to the flight itself, so a paused game holds the light too.
		const double Age=double(WaveFrames-FramesLeft)/TicksPerSecond;
		DBFx::Crescent(Canvas,Element,Age);
		Light->SetIntensity(float(5.*(1.-FMath::SmoothStep(.3,.4,Age))));
	}
	DBFx::Flush(Arc,Canvas);
}

void ADBWave::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BeamTime+=DeltaSeconds;
	Draw();
}
