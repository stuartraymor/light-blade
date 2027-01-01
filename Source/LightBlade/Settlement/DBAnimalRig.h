#pragma once

#include "CoreMinimal.h"
#include "Settlement/DBAnimalPose.h"

class UPoseableMeshComponent;
class USceneComponent;

/** One sculpted animal: its imported model, and the bones that DBAnimalPose moves. */
struct FDBAnimalRig
{
	/** Null when the model has not been imported; the caller then draws the simple animal. */
	static TSharedPtr<FDBAnimalRig> Make(USceneComponent* Root,const TCHAR* Model,DBAnimalPose::EKind Build,double Scale,double Shade,int32 Seed);
	void Pose(DBAnimalPose::FState State,TFunctionRef<double(double,double)> Ground);
	/** Places the animal with its nose along the yaw of Turn. */
	void Settle(const FVector& At,const FRotator& Turn) const;
	TWeakObjectPtr<UPoseableMeshComponent> Body;

private:
	DBAnimalPose::EKind Kind=DBAnimalPose::EKind::Deer;
	DBAnimalPose::FBones Bones;
	double Unit=1.;		// Model centimetres in one centimetre of the animal.
	TArray<FTransform> Stance,Local;
};
