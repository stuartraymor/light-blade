#include "Effects/DBBladeTrail.h"
#include "Effects/DBFxMesh.h"
#include "Encounters/DBGameMode.h"
#include "Player/DBHero.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

UDBBladeTrail::UDBBladeTrail() : Super(FObjectInitializer::Get())
{
	PrimaryComponentTick.bCanEverTick=true;
	PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
	SetUsingAbsoluteRotation(true);
	SetVisibility(false);
}

void UDBBladeTrail::BindSword(UStaticMeshComponent* Sword)
{
	Weapon=Sword;
	DBFx::Prepare(this);
	Glow=NewObject<UPointLightComponent>(GetOwner());
	Glow->SetupAttachment(this);
	Glow->SetUseInverseSquaredFalloff(false);
	Glow->SetIntensityUnits(ELightUnits::Unitless);
	Glow->SetLightFalloffExponent(2.3f);
	Glow->SetAttenuationRadius(620.f);
	Glow->SetSourceRadius(18.f);
	Glow->SetIntensity(0.f);
	// The hero and the trees throw moving shadows from their own magic.
	Glow->SetCastShadows(true);
	Glow->RegisterComponent();
}

namespace
{
	constexpr double TrailEchoLife=.48;
	constexpr int TrailSegments=56;
}

void UDBBladeTrail::Release()
{
	if(Last.Poses.Num()<2) return;
	if(Echoes.Num()>=3) Echoes.RemoveAt(0,1,EAllowShrinking::No);
	Echoes.Add(MoveTemp(Last));
	Last=FEcho();
	++Cut;
}

void UDBBladeTrail::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime,TickType,TickFunction);
	const ADBHero* Hero=Cast<ADBHero>(GetOwner());
	if(!Hero || !Glow || !Weapon) return;
	const auto& State=Hero->Rules;
	const dblade::Move Id=State.Current;
	const bool LongSwing=Id==dblade::Move::Heavy || Id==dblade::Move::ChargedHeavy ||
		Id==dblade::Move::Finisher || Id==dblade::Move::Crescent;
	const bool ShortSwing=Id==dblade::Move::Light1 || Id==dblade::Move::Light2 || Id==dblade::Move::Light3;
	const bool Swing=State.State==dblade::HeroState::Attacking && (LongSwing || ShortSwing);
	const auto& MoveInfo=dblade::GetMove(Swing ? Id : dblade::Move::None);
	const int Frame=State.Frame;
	const int Begin=MoveInfo.Startup-(LongSwing?12:8);
	const bool Fire=Hero->Element==EDBElement::Fire;
	const bool Water=Hero->Element==EDBElement::Water;
	// The whole arc stays up while the sword draws it. When the cut is over
	// the arc is left hanging in the air and burns away, so a chain of cuts
	// weaves the closed loops of the pictures.
	const int Window=LongSwing?34:26;
	const int End=MoveInfo.Startup+MoveInfo.Active+(LongSwing?6:4);
	const bool Active=Swing && Frame>=Begin && Frame<End && Weapon->GetStaticMesh() && Weapon->IsVisible();
	const FVector Origin=GetComponentLocation();
	for(int I=Echoes.Num()-1;I>=0;--I)
	{
		Echoes[I].Age+=DeltaTime;
		Echoes[I].Frame+=DeltaTime*60.;
		if(Echoes[I].Age>=TrailEchoLife) Echoes.RemoveAt(I,1,EAllowShrinking::No);
	}
	if(!Active || PreviousMove!=Id || (!History.IsEmpty() && Frame<History.Last().Frame))
	{
		Release();
		History.Reset();
	}
	const float Floor=Hero->GetActorLocation().Z-Origin.Z;
	FDBFxCanvas Canvas;
	const auto DrawEchoes=[&]
	{
		for(const FEcho& Echo:Echoes)
		{
			TArray<DBFx::FSwingPose,TInlineAllocator<TrailSegments+1>> Poses;
			for(DBFx::FSwingPose Pose:Echo.Poses)
			{
				Pose.Grip-=Origin;
				Pose.Tip-=Origin;
				Poses.Add(Pose);
			}
			DBFx::FSwing Shape;
			Shape.Element=Echo.Element;
			Shape.Poses=Poses.GetData();
			Shape.Count=Poses.Num();
			Shape.Frame=Echo.Frame;
			Shape.Melt=FMath::Max(.001,Echo.Age/TrailEchoLife);
			Shape.Fade=1.-FMath::SmoothStep(.35,1.,Shape.Melt);
			Shape.Floor=Floor;
			Shape.bHeavy=Echo.bHeavy;
			Shape.Seed=Echo.Seed;
			DBFx::Swing(Canvas,Shape);
		}
	};
	if(!Active)
	{
		Glow->SetIntensity(Glow->Intensity*FMath::Exp(-9.f*DeltaTime));
		if(!Echoes.IsEmpty())
		{
			DBFx::Begin(Canvas,this);
			DrawEchoes();
			DBFx::Flush(this,Canvas);
		}
		else if(IsVisible())
		{
			SetVisibility(false);
			Glow->SetIntensity(0.f);
		}
		return;
	}
	PreviousMove=Id;

	const FBox Box=Weapon->GetStaticMesh()->GetBoundingBox();
	const FVector Grip=Weapon->GetComponentLocation();
	const FVector Tip=Weapon->GetComponentTransform().TransformPosition(FVector(0,0,Box.Max.Z));
	if(!History.IsEmpty() && Frame==History.Last().Frame)
	{
		// An attached weapon can finish updating on the first hitstop frame.
		if(Echoes.IsEmpty() && Grip.Equals(History.Last().Grip,.01) && Tip.Equals(History.Last().Tip,.01)) return;
		History.Pop(EAllowShrinking::No);
	}
	// Keep the sample just before the cutoff. Interpolate the fading tail
	// between samples instead of dropping whole rendered frames from it.
	while(!History.IsEmpty() && ((History.Num()>1 && Frame-History[1].Frame>=Window) ||
		FVector::DistSquared(Grip,History[0].Grip)>360.*360.))
		History.RemoveAt(0,1,EAllowShrinking::No);
	const double Travel=History.IsEmpty()?0.:History.Last().Travel+FVector::Dist(Tip,History.Last().Tip);
	History.Add(FBladePose{Grip,Tip,Frame,Travel});
	const ADBGameMode* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>();
	const bool Night=Mode && Mode->bNight;
	const double Fade=FMath::SmoothStep(double(Begin),double(MoveInfo.Startup),double(Frame));
	const bool Ice=Hero->Element==EDBElement::Ice;
	const bool Bolt=Hero->Element==EDBElement::Lightning;
	Glow->SetWorldLocation(FMath::Lerp(Grip,Tip,.79));
	Glow->SetLightColor(Fire?FLinearColor(1.f,.24f,.038f):Water?FLinearColor(.10f,.60f,1.f):
		Ice?FLinearColor(.23f,.89f,1.f):Bolt?FLinearColor(.2f,.28f,1.f):FLinearColor(.58f,.15f,1.f));
	Glow->SetIntensity(float(Fade*(Fire?11.+2.*FMath::Sin(Frame*1.71):7.5)*(Night?.7:1.)));
	SetVisibility(true);

	// Interpolate the arc of rotation, not the chord. Opposing directions
	// can occur on slow machines when the sword crosses in a single frame.
	const double BladeLength=FVector::Dist(Grip,Tip);
	const int First=FMath::Max(History[0].Frame,Frame-Window);
	const double Wake=FMath::SmoothStep(0.,4.,double(Frame-First));
	const auto Sample=[&](double U)
	{
		if(History.Num()==1) return DBFx::FSwingPose{Grip-Origin,Tip-Origin,Travel};
		const double At=FMath::Lerp(double(First),double(Frame),U);
		int I=1;
		while(I<History.Num()-1 && History[I].Frame<At) ++I;
		const auto& A=History[I-1];
		const auto& B=History[I];
		const double T=(At-A.Frame)/(B.Frame-A.Frame);
		const FVector Hand=FMath::Lerp(A.Grip,B.Grip,T);
		const FVector Start=(A.Tip-A.Grip).GetSafeNormal();
		const FVector Finish=(B.Tip-B.Grip).GetSafeNormal();
		const FQuat Sweep=FQuat::FindBetweenNormals(Start,Finish);
		const FVector Axis=FQuat::Slerp(FQuat::Identity,Sweep,T).RotateVector(Start);
		return DBFx::FSwingPose{Hand-Origin,Hand-Origin+Axis*BladeLength,FMath::Lerp(A.Travel,B.Travel,T)};
	};
	DBFx::FSwingPose Poses[TrailSegments+1];
	for(int J=0;J<=TrailSegments;++J) Poses[J]=Sample(double(J)/TrailSegments);
	DBFx::FSwing Shape;
	Shape.Element=Hero->Element;
	Shape.Poses=Poses;
	Shape.Count=TrailSegments+1;
	Shape.Frame=Frame;
	Shape.Fade=Fade;
	Shape.Wake=Wake;
	Shape.Floor=Floor;
	Shape.bHeavy=LongSwing;
	Shape.Seed=Cut;
	DBFx::Begin(Canvas,this);
	DrawEchoes();
	DBFx::Swing(Canvas,Shape);
	Last.Poses.Reset(TrailSegments+1);
	for(DBFx::FSwingPose Pose:Poses)
	{
		Pose.Grip+=Origin;
		Pose.Tip+=Origin;
		Last.Poses.Add(Pose);
	}
	Last.Element=Hero->Element;
	Last.Frame=Frame;
	Last.Age=0.;
	Last.bHeavy=LongSwing;
	Last.Seed=Cut;
	DBFx::Flush(this,Canvas);
}
