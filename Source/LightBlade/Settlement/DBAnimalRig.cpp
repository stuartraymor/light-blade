#include "Settlement/DBAnimalRig.h"
#include "Components/PoseableMeshComponent.h"
#include "DBAssets.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// The models face +Y. The game's animals face +X.
	const FQuat& ToGame()
	{
		static const FQuat Turn=FRotator(0.,-90.,0.).Quaternion();
		return Turn;
	}
}

TSharedPtr<FDBAnimalRig> FDBAnimalRig::Make(USceneComponent* Root,const TCHAR* Model,DBAnimalPose::EKind Build,double Scale,double Shade,int32 Seed)
{
	const FString Name(Model);
	auto* Mesh=DBAssets::Find<USkeletalMesh>(TEXT("Trial/Animals/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/")+Name);
	if(!Mesh) return nullptr;
	auto Rig=MakeShared<FDBAnimalRig>();
	Rig->Kind=Build;
	// Small animals are sculpted large so their fur is as fine as a deer's.
	Rig->Unit=Build==DBAnimalPose::EKind::Deer ? 1. : Build==DBAnimalPose::EKind::Dog ? 2. : Build==DBAnimalPose::EKind::Hare ? 4. : 8.;
	const auto& Skeleton=Mesh->GetRefSkeleton();
	const TArray<FTransform>& Bind=Skeleton.GetRefBonePose();
	for(int32 I=0;I<Bind.Num();++I)
	{
		const int32 Up=Skeleton.GetParentIndex(I);
		Rig->Stance.Add(Up<0 ? Bind[I] : Bind[I]*Rig->Stance[Up]);
		Rig->Bones.Name.Add(FName(*Skeleton.GetBoneName(I).ToString().ToLower()));
		Rig->Bones.Parent.Add(Up);
		Rig->Bones.Rest.Add(ToGame().RotateVector(Rig->Stance[I].GetLocation())/Rig->Unit);
		Rig->Bones.Turn.Add(FQuat::Identity);
	}
	Rig->Local=Bind;
	for(const TCHAR* Bone:{TEXT("hips"),TEXT("fl_upper"),TEXT("fl_lower"),TEXT("fl_foot"),TEXT("fr_upper"),TEXT("fr_lower"),TEXT("fr_foot"),
		TEXT("bl_upper"),TEXT("bl_lower"),TEXT("bl_foot"),TEXT("br_upper"),TEXT("br_lower"),TEXT("br_foot")})
		if(Rig->Bones.Find(Bone)==INDEX_NONE)
		{
			UE_LOG(LogTemp,Warning,TEXT("Animal %s has no bone %s"),Model,Bone);
			return nullptr;
		}

	auto* Model3D=NewObject<UPoseableMeshComponent>(Root->GetOwner());
	Rig->Body=Model3D;
	Model3D->SetupAttachment(Root);
	Model3D->SetMobility(EComponentMobility::Movable);
	Model3D->SetSkinnedAssetAndUpdate(Mesh);
	Model3D->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model3D->SetCanEverAffectNavigation(false);
	Model3D->SetGenerateOverlapEvents(false);
	Model3D->SetRelativeScale3D(FVector(Scale/Rig->Unit));
	// No two coats alike: some lighter, some darker, some redder.
	FRandomStream Dice(Seed);
	const float Light=FMath::GetMappedRangeValueClamped(FVector2f(.71f,1.12f),FVector2f(.74f,1.08f),float(Shade));
	const FLinearColor Coat(Light*Dice.FRandRange(.97f,1.05f),Light*Dice.FRandRange(.93f,1.02f),Light*Dice.FRandRange(.86f,1.04f));
	for(int32 Slot=0;Slot<Model3D->GetNumMaterials();++Slot)
		if(auto* Fur=Model3D->CreateDynamicMaterialInstance(Slot)) Fur->SetVectorParameterValue(TEXT("BaseColorFactor"),Coat);
	Model3D->RegisterComponent();
	UE_LOG(LogTemp,Display,TEXT("AnimalRig %s bones=%d"),Model,Bind.Num());
	return Rig;
}

void FDBAnimalRig::Settle(const FVector& At,const FRotator& Turn) const
{
	if(auto* Mesh=Body.Get()) Mesh->SetRelativeLocationAndRotation(At,Turn.Quaternion()*ToGame());
}

void FDBAnimalRig::Pose(DBAnimalPose::FState State,TFunctionRef<double(double,double)> Ground)
{
	auto* Mesh=Body.Get();
	if(!Mesh || Mesh->BoneSpaceTransforms.Num()!=Local.Num()) return;
	State.Kind=Kind;
	DBAnimalPose::Solve(Bones,State,Ground);
	const FQuat Back=ToGame().Inverse();
	const int32 Hips=Bones.Find(TEXT("hips"));
	TArray<FQuat,TInlineAllocator<64>> World;
	for(int32 I=0;I<Local.Num();++I)
	{
		const int32 Up=Bones.Parent[I];
		World.Add((Back*Bones.Turn[I]*ToGame()*Stance[I].GetRotation()).GetNormalized());
		FTransform Bone=Local[I];
		if(Up>=0)
		{
			Bone.SetRotation((World[Up].Inverse()*World[I]).GetNormalized());
			if(I==Hips) Bone.AddToTranslation(Stance[Up].InverseTransformVector(Back.RotateVector(Bones.Shift)*Unit));
		}
		else Bone.SetRotation(World[I]);
		Mesh->BoneSpaceTransforms[I]=Bone;
	}
	Mesh->MarkRefreshTransformDirty();
}
