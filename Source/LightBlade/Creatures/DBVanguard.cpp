#include "Creatures/DBMonster.h"

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DBAssets.h"
#include "Engine/SkeletalMesh.h"
#include "Player/DBAnimInstance.h"

namespace
{
	// Interchange truncates the package names at different points for each
	// action. These stems come from CurrentMonsters.csv. Bite is unused.
	struct FVanguardClip
	{
		const TCHAR* Action;
		const TCHAR* Warden;
		const TCHAR* Axeman;
	};
	constexpr FVanguardClip Clips[] = {
		{TEXT("Survey"),  TEXT("SK_LanternWardenHauntVIA_nternWardenHauntVI_Survey"), TEXT("SK_MarchingAxemanHauntV_hingAxemanHauntVI_Survey")},
		{TEXT("Walk"),    TEXT("SK_LanternWardenHauntVIA_LanternWardenHauntVI_Walk"), TEXT("SK_MarchingAxemanHauntV_rchingAxemanHauntVI_Walk")},
		{TEXT("Run"),     TEXT("SK_LanternWardenHauntVIA_LanternWardenHauntVI_Run"),  TEXT("SK_MarchingAxemanHauntV_archingAxemanHauntVI_Run")},
		{TEXT("Rake"),    TEXT("SK_LanternWardenHauntVIA_LanternWardenHauntVI_Rake"), TEXT("SK_MarchingAxemanHauntV_rchingAxemanHauntVI_Rake")},
		{TEXT("Lunge"),   TEXT("SK_LanternWardenHauntVIA_anternWardenHauntVI_Lunge"), TEXT("SK_MarchingAxemanHauntV_chingAxemanHauntVI_Lunge")},
		{TEXT("Stagger"), TEXT("SK_LanternWardenHauntVIA_ternWardenHauntVI_Stagger"), TEXT("SK_MarchingAxemanHauntV_ingAxemanHauntVI_Stagger")},
		{TEXT("Fall"),    TEXT("SK_LanternWardenHauntVIA_LanternWardenHauntVI_Fall"), TEXT("SK_MarchingAxemanHauntV_rchingAxemanHauntVI_Fall")}
	};
}

bool ADBMonster::BuildVanguard()
{
	const bool Warden=HordeSite==26;
	const FString Name=Warden ? TEXT("SK_LanternWardenHauntVI") : TEXT("SK_MarchingAxemanHauntVI");
	const FString Folder=TEXT("ArtExpansion/Creatures/Haunted/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/");
	auto* Mesh=LoadHunterMesh(Folder+Name,{TEXT("hipsIV"),TEXT("chestIV"),TEXT("headIV"),
		TEXT("fl_footIV"),TEXT("fr_footIV")});
	if(!Mesh || !Mesh->GetSkeleton()) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	for(const FName Bone : {FName(TEXT("hipsIV")),FName(TEXT("chestIV")),FName(TEXT("headIV")),
		FName(TEXT("fl_footIV")),FName(TEXT("fr_footIV"))})
		if(Ref.FindBoneIndex(Bone)==INDEX_NONE) return false;
	auto Bind=[&Ref](FName Bone)
	{
		FTransform Pose=FTransform::Identity;
		for(int32 I=Ref.FindBoneIndex(Bone);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
			Pose=Pose*Ref.GetRefBonePose()[I];
		return Pose;
	};
	const FVector Facing=(Bind(TEXT("headIV")).GetLocation()-Bind(TEXT("hipsIV")).GetLocation()).GetSafeNormal2D();
	if(Facing.IsNearlyZero()) return false;

	// Validate first so a missing or foreign clip cannot leave a half-built
	// actor, or replace any of the fallback knight's animation bindings.
	decltype(EnemyClips) Validated;
	for(const auto& Row : Clips)
	{
		auto* Sequence=DBAssets::Find<UAnimSequence>(Folder+(Warden?Row.Warden:Row.Axeman));
		if(!Sequence || Sequence->GetSkeleton()!=Mesh->GetSkeleton() || Sequence->GetPlayLength()<=0.f)
			return false;
		Validated.Add(FName(Row.Action),Sequence);
	}
	EnemyClips=MoveTemp(Validated);
	TargetHeight=133.f; // Retain the existing knight's chest trace and gameplay clearance.
	HunterRig=NewObject<USkeletalMeshComponent>(this);
	HunterRig->SetupAttachment(Pivot);
	HunterRig->SetSkeletalMeshAsset(Mesh);
	HunterRig->SetRelativeRotation(FRotator(0.,-Facing.Rotation().Yaw,0.));
	HunterRig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HunterRig->SetCanEverAffectNavigation(false);
	HunterRig->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	HunterRig->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	HunterRig->RegisterComponent();
	Glint->SetRelativeLocation(FVector(110,0,161));
	DressHunterEyes(HunterRig);

	if(Warden)
	{
		// The lantern is skinned to the right grip (fr_footIV), opposite the
		// spear. The centre of its glass is 43 cm beneath that joint at bind.
		const FName Grip(TEXT("fr_footIV"));
		const FTransform Hand=Bind(Grip);
		WardenLamp=NewObject<UPointLightComponent>(this);
		WardenLamp->SetupAttachment(HunterRig,Grip);
		WardenLamp->SetRelativeLocation(Hand.InverseTransformVector(FVector(0,0,-43)));
		WardenLamp->SetIntensityUnits(ELightUnits::Lumens);
		WardenLamp->SetIntensity(0.f);
		WardenLamp->SetLightColor(FLinearColor(1.f,.38f,.094f));
		WardenLamp->SetSourceRadius(13.f);
		WardenLamp->SetAttenuationRadius(294.f);
		WardenLamp->SetCastShadows(false);
		WardenLamp->MaxDrawDistance=2870.f;
		WardenLamp->MaxDistanceFadeRange=1090.f;
		WardenLamp->RegisterComponent();
	}
	UE_LOG(LogTemp,Display,TEXT("VanguardVI: %s site %d, %d clips, %d LODs, forward %s"),
		*Name,HordeSite,EnemyClips.Num(),Mesh->GetLODNum(),*Facing.ToString());
	return true;
}
