#include "Effects/DBBladeImpact.h"
#include "Effects/DBFxMesh.h"
#include "Player/DBHero.h"
#include "Creatures/DBMonster.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/SkeletalMesh.h"

namespace
{
// Use the same bind coordinates as DressForestHunter. Only sample the
// struck bone's chain once. Free sparks must not follow the next pose.
bool HunterSurface(ADBMonster* Target, bool Wolf, double Facing, FVector& Contact)
{
	const auto* Rig=Target->FindComponentByClass<UPoseableMeshComponent>();
	if(!Rig || !Rig->GetSkinnedAsset()) return false;
	const auto& Skeleton=Rig->GetSkinnedAsset()->GetRefSkeleton();
	const bool Frontal=Facing>.51;
	const FName Bone(Wolf ? (Frontal?TEXT("head"):TEXT("chest")) : TEXT("body"));
	const int Index=Skeleton.FindBoneIndex(Bone);
	if(Index==INDEX_NONE) return false;
	FTransform Bind=FTransform::Identity,Pose=FTransform::Identity;
	const auto& Bones=Rig->GetBoneSpaceTransforms();
	for(int I=Index;I!=INDEX_NONE;I=Skeleton.GetParentIndex(I))
	{
		if(!Bones.IsValidIndex(I)) return false;
		Bind=Bind*Skeleton.GetRefBonePose()[I];
		Pose=Pose*Bones[I];
	}
	const FVector Crest=Wolf ? (Frontal?FVector(0,94,99):FVector(0,40,92)) :
		(Frontal?FVector(0,47,68):FVector(0,19,67));
	const FVector Local=Pose.TransformPosition(Bind.InverseTransformPosition(Crest));
	Contact=Rig->GetComponentTransform().TransformPosition(Local);
	return true;
}
}

UDBBladeImpact::UDBBladeImpact() : Super(FObjectInitializer::Get())
{
	PrimaryComponentTick.bCanEverTick=true;
	PrimaryComponentTick.bStartWithTickEnabled=false;
	PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
	SetAbsolute(true,true,true);
}

void UDBBladeImpact::Burst(ADBMonster* Target, const ADBHero* Hero, bool)
{
	auto* FX=Target->FindComponentByClass<UDBBladeImpact>();
	if (!FX)
	{
		FX=NewObject<UDBBladeImpact>(Target);
		DBFx::Prepare(FX);
		FX->RegisterComponent();
	}
	// Damage runs before the hero's pose transfer. Capture the swing here,
	// but wait for the next presented pose before sampling skin and camera.
	FX->SetVisibility(false);
	FX->PendingHero=Hero;
	FX->ContactFrame=GFrameCounter;
	const FVector Normal=(Hero->Chest()-Target->Chest()).GetSafeNormal2D();
	FX->Age=0.f;
	const auto Attack=Hero->Rules.Current;
	FX->Element=Hero->Element;
	FX->bHeavy=Attack==dblade::Move::Heavy || Attack==dblade::Move::ChargedHeavy || Attack==dblade::Move::Finisher;
	FX->Facing=Normal;
	FX->Sweep=(Hero->GetActorRightVector()*(Attack==dblade::Move::Light2?1.:-1.)-FVector::UpVector*(FX->bHeavy?.7:.2)).GetSafeNormal();
	// Keep visual randomness separate from the encounter's random stream.
	FX->Seed=GetTypeHash(Target->Id) ^ uint32(Attack);
	FX->SetComponentTickEnabled(true);
}

void UDBBladeImpact::PlaceBurst(ADBMonster* Target,const ADBHero* Hero)
{
	const FVector Normal=(Hero->Chest()-Target->Chest()).GetSafeNormal2D();
	const FVector Forward=Target->GetActorForwardVector();
	const double Toward=FMath::Max(0.,Forward|Normal);
	const bool Wolf=Target->Rules.Kind==dblade::Species::Wolf;
	const bool Spider=Target->Rules.Kind==dblade::Species::Bark;
	FVector Contact=Target->Chest()+Normal*31.;
	// VI rigs provide their own live contact, including the spriggan's chest
	// and the orb spider's jaws. Only the two legacy rigs need bind offsets.
	const bool OnRig=Target->HunterContact(Toward>.51,Contact) ||
		((Wolf || Spider) && HunterSurface(Target,Wolf,Toward,Contact));
	if(!OnRig && (Wolf || Spider))
	{
		Contact+=Forward*((Wolf?74.:45.)*Toward);
		Contact.Z+=Wolf?31.:14.;
	}
	const auto* Camera=Hero->FindComponentByClass<UCameraComponent>();
	ViewAxis=Camera ? (Contact-Camera->GetComponentLocation()).GetSafeNormal() :
		FRotator(-14.,Hero->CameraYaw,0.).Vector();
	SetWorldLocation(Contact-ViewAxis*(OnRig && Toward>.51?13.:22.));
}

void UDBBladeImpact::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime,TickType,TickFunction);
	// A newly enabled component can tick on the registration frame or later.
	// Never consume the opening flash on that frame or age it through a hitch.
	if(!PendingHero.IsExplicitlyNull())
	{
		if(GFrameCounter==ContactFrame) return;
		ADBMonster* Target=Cast<ADBMonster>(GetOwner());
		const ADBHero* Hero=PendingHero.Get();
		PendingHero.Reset();
		if(!::IsValid(Target) || !Hero)
		{
			SetComponentTickEnabled(false);
			return;
		}
		PlaceBurst(Target,Hero);
		SetVisibility(true);
		DrawBurst();
		return;
	}
	Age+=FMath::Min(DeltaTime,.042f);
	if(Age>=float(DBFx::ImpactLife))
	{
		SetVisibility(false);
		SetComponentTickEnabled(false);
		return;
	}
	DrawBurst();
}

void UDBBladeImpact::DrawBurst()
{
	FDBFxCanvas Canvas;
	DBFx::Begin(Canvas,this);
	DBFx::Impact(Canvas,Element,Facing,Sweep,Seed,Age,bHeavy);
	DBFx::Flush(this,Canvas);
}
