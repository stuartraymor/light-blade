#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Player/HeroWeight.h"
#include "DBAnimInstance.generated.h"

class UAnimSequence;
class UProceduralMeshComponent;

// Copied on the game thread before evaluating the pose. Joint offsets use the
// mesh's axes and are converted to parent space only after the clip blend.
struct FResidentPoseLayer
{
	struct FJoint
	{
		int32 Index=INDEX_NONE;
		FQuat Turn=FQuat::Identity;
	};
	static constexpr int32 JointCount=10;
	FJoint Joints[JointCount];
	bool Active=false;
};

struct FResidentPanel
{
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TArray<FVector> Rest,Normals,Motion,Surface,Deformed;
	FQuat InverseBind=FQuat::Identity;
};

struct FResidentMotion
{
	FResidentPoseLayer Layer;
	TArray<FResidentPanel> Panels;
	float Time=0,Tempo=1,Look=0,Nod=0,Attention=0,NextGesture=0,GestureStart=0,GestureEnd=0;
	float ClothTime=0,ClothLook=0,ShoulderLook=0,Weight=0,Work=0;
	int32 Trade=0,Gesture=0;
	bool Nearby=false;
};

/** Plays one clip at a time and cross-fades between clips, with the time set by the 60-tick simulation. */
UCLASS(Transient)
class UDBAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	void Play(UAnimSequence* Clip, float BlendSeconds);
	/** Moves both clips on. Pass a time of zero or more to pin the current clip to an exact moment. */
	void Advance(float Seconds, float Rate, bool bLoop, float PinnedTime = -1.f);
	UAnimSequence* Playing() const { return Current; }

	UPROPERTY() TObjectPtr<UAnimSequence> Current;
	UPROPERTY() TObjectPtr<UAnimSequence> Previous;
	float CurrentTime = 0.f, PreviousTime = 0.f;
	float Blend = 1.f, BlendLength = 0.1f;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> ResidentClips;
	FResidentMotion Resident;
	/** Weight laid over the clip. Off unless the hero sets it. */
	dbweight::HeroLean Lean;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
