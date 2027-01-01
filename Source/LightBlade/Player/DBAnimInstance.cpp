#include "Player/DBAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"

struct FDBAnimProxy : public FAnimInstanceProxy
{
	explicit FDBAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	const UAnimSequence* Current = nullptr;
	const UAnimSequence* Previous = nullptr;
	float CurrentTime = 0.f, PreviousTime = 0.f, Blend = 1.f;
	FResidentPoseLayer ResidentPose;
	dbweight::HeroLean Lean;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UDBAnimInstance* Source = CastChecked<UDBAnimInstance>(Instance);
		Current = Source->Current;
		Previous = Source->Previous;
		CurrentTime = Source->CurrentTime;
		PreviousTime = Source->PreviousTime;
		Blend = Source->Blend;
		ResidentPose = Source->Resident.Layer;
		Lean = Source->Lean;
	}

	void AddResidentMotion(FCompactPose& Pose) const
	{
		if(!ResidentPose.Active) return;
		const FBoneContainer& Bones=Pose.GetBoneContainer();
		for(const auto& Joint:ResidentPose.Joints)
		{
			if(Joint.Index==INDEX_NONE) continue;
			const FCompactPoseBoneIndex Index=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Joint.Index));
			if(Index.GetInt()==INDEX_NONE) continue;
			FQuat ParentSpace=FQuat::Identity;
			for(auto Parent=Bones.GetParentBoneIndex(Index);Parent.GetInt()!=INDEX_NONE;Parent=Bones.GetParentBoneIndex(Parent))
				ParentSpace=Pose[Parent].GetRotation()*ParentSpace;
			const FQuat Offset=ParentSpace.Inverse()*Joint.Turn*ParentSpace;
			Pose[Index].SetRotation((Offset*Pose[Index].GetRotation()).GetNormalized());
		}
	}

	/** Leans the trunk and bends the legs under it, with the feet where the clip put them. */
	void AddWeight(FCompactPose& Pose) const
	{
		if (!Lean.Active) return;
		static const FName Names[dbweight::HeroJointCount]={ TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),
			TEXT("neck_01"),TEXT("head"),TEXT("clavicle_l"),TEXT("clavicle_r"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),
			TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r") };
		const FBoneContainer& Bones=Pose.GetBoneContainer();
		TArray<FTransform,TInlineAllocator<96>> Placed;
		Placed.SetNum(Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone:Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent=Bones.GetParentBoneIndex(Bone);
			Placed[Bone.GetInt()]=Parent.GetInt()==INDEX_NONE ? Pose[Bone] : Pose[Bone]*Placed[Parent.GetInt()];
		}
		// The body component is turned a quarter to the left of the actor.
		const FQuat Ahead(FVector::UpVector,-UE_DOUBLE_HALF_PI), Back=Ahead.Inverse();
		std::array<dbweight::HeroBone,dbweight::HeroJointCount> Joints;
		int32 Slots[dbweight::HeroJointCount];
		for (int32 I=0;I<dbweight::HeroJointCount;++I)
		{
			const int32 Mesh=Bones.GetReferenceSkeleton().FindBoneIndex(Names[I]);
			if (Mesh==INDEX_NONE) return;
			Slots[I]=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh)).GetInt();
			if (Slots[I]==INDEX_NONE) return;
			const FVector P=Ahead.RotateVector(Placed[Slots[I]].GetTranslation());
			const FQuat Q=Ahead*Placed[Slots[I]].GetRotation();
			Joints[I]={ { P.X,P.Y,P.Z },{ Q.X,Q.Y,Q.Z,Q.W } };
		}
		dbweight::Carry(Lean,Joints);
		// Parents come before their children in the list, so each can be written against the new pose.
		for (int32 I=0;I<dbweight::HeroJointCount;++I)
		{
			const FCompactPoseBoneIndex Bone(Slots[I]), Parent=Bones.GetParentBoneIndex(Bone);
			if (Parent.GetInt()==INDEX_NONE) return;
			const auto& J=Joints[I];
			const FQuat Turn=Back*FQuat(J.Turn.X,J.Turn.Y,J.Turn.Z,J.Turn.W);
			const FTransform& Carrier=Placed[Parent.GetInt()];
			Pose[Bone].SetRotation((Carrier.GetRotation().Inverse()*Turn).GetNormalized());
			if (I==dbweight::Pelvis) Pose[Bone].SetTranslation(Carrier.InverseTransformPosition(Back.RotateVector(FVector(J.At.X,J.At.Y,J.At.Z))));
			Placed[Slots[I]]=Pose[Bone]*Carrier;
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Current)
		{
			Output.ResetToRefPose();
			return true;
		}
		if (!Previous || Blend >= 1.f)
		{
			FAnimationPoseData Pose(Output);
			Current->GetAnimationPose(Pose, FAnimExtractContext(static_cast<double>(CurrentTime)));
			AddResidentMotion(Output.Pose);
			AddWeight(Output.Pose);
			return true;
		}
		FPoseContext To(Output), From(Output);
		FAnimationPoseData ToData(To), FromData(From), Result(Output);
		Current->GetAnimationPose(ToData, FAnimExtractContext(static_cast<double>(CurrentTime)));
		Previous->GetAnimationPose(FromData, FAnimExtractContext(static_cast<double>(PreviousTime)));
		FAnimationRuntime::BlendTwoPosesTogether(ToData, FromData, FMath::SmoothStep(0.f, 1.f, Blend), Result);
		AddResidentMotion(Output.Pose);
		AddWeight(Output.Pose);
		return true;
	}
};

FAnimInstanceProxy* UDBAnimInstance::CreateAnimInstanceProxy() { return new FDBAnimProxy(this); }

void UDBAnimInstance::Play(UAnimSequence* Clip, float BlendSeconds)
{
	if (!Clip || Clip == Current) return;
	Previous = Current;
	PreviousTime = CurrentTime;
	Current = Clip;
	CurrentTime = 0.f;
	BlendLength = FMath::Max(BlendSeconds, 0.001f);
	Blend = Previous ? 0.f : 1.f;
}

void UDBAnimInstance::Advance(float Seconds, float Rate, bool bLoop, float PinnedTime)
{
	Blend = FMath::Min(1.f, Blend + Seconds / BlendLength);
	if (!Current) return;
	if (Resident.Layer.Active && Previous && Blend<1.f)
	{
		const float End=FMath::Max(.01f,Previous->GetPlayLength());
		PreviousTime=FMath::Min(PreviousTime+Seconds*Rate,End);
	}
	const float Length = FMath::Max(Current->GetPlayLength(), 0.01f);
	CurrentTime = PinnedTime >= 0.f ? PinnedTime : CurrentTime + Seconds * Rate;
	CurrentTime = bLoop ? FMath::Fmod(CurrentTime, Length) : FMath::Min(CurrentTime, Length);
}
