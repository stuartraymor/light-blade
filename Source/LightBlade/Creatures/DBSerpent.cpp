#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "World/DBWorld.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace dblade;

bool ADBMonster::BuildSerpent()
{
	// The second-generation Rootcoil shares the joints and brings its own textures.
	static const bool Old=FParse::Param(FCommandLine::Get(),TEXT("OldMonsters"));
	auto* Mesh=Old ? nullptr : DBAssets::Find<USkeletalMesh>(TEXT("Trial/Monsters2/rootcoil_serpent/rootcoil_serpent/SkeletalMeshes/rootcoil_serpent"));
	const bool Second=Mesh!=nullptr;
	if (!Mesh) Mesh=DBAssets::Find<USkeletalMesh>(TEXT("Trial/Serpent/rootcoil_serpent/SkeletalMeshes/rootcoil_serpent"));
	if (!Mesh) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	const int HeadIndex=Ref.FindBoneIndex(TEXT("head")), TailIndex=Ref.FindBoneIndex(TEXT("spine_25"));
	if (HeadIndex<0 || TailIndex<0 || Ref.FindBoneIndex(TEXT("jaw"))<0) return false;
	for (int I=0;I<Ref.GetNum();++I)
	{
		const int Parent=Ref.GetParentIndex(I);
		const FTransform Local=Ref.GetRefBonePose()[I];
		SerpentBind.Add(Parent<0 ? Local : Local*SerpentBind[Parent]);
	}
	SerpentAxis=(SerpentBind[TailIndex].GetTranslation()-SerpentBind[HeadIndex].GetTranslation()).GetSafeNormal2D();
	if (SerpentAxis.IsNearlyZero()) return false;
	Rig=NewObject<UPoseableMeshComponent>(this);
	Rig->SetupAttachment(Pivot);
	Rig->SetSkinnedAssetAndUpdate(Mesh);
	Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The eyes, pupils and tongue carry distinct glTF finishes. Only the scales and
	// soft tissue use the colour data painted into each individual vertex.
	for (int I=0;I<Mesh->GetMaterials().Num();++I)
	{
		const FString Part=Mesh->GetMaterials()[I].MaterialSlotName.ToString();
		if (Part==TEXT("lb_scale") || Part==TEXT("lb_skin"))
		{
			auto* M=DBAssets::Find<UMaterialInterface>(Part==TEXT("lb_scale")?TEXT("Trial/M_Painted_scale"):TEXT("Trial/M_Painted_hide"));
			if (M) Rig->SetMaterial(I,M);
		}
	}
	// The head is now the actor origin. Extend the rest bounds for the raised neck.
	Rig->SetBoundsScale(2.7f);
	Rig->RegisterComponent();
	if (Second)
	{
		FRandomStream Own(int32(uint32(Seed)*7919u+17u));
		DressHide(Own);
	}
	UE_LOG(LogTemp,Display,TEXT("Frontier Rootcoil: %d joints, bind axis %s"),Ref.GetNum(),*SerpentAxis.ToString());
	return true;
}

void ADBMonster::AnimateSerpent(float DeltaSeconds)
{
	if (Rig->BoneSpaceTransforms.Num()!=SerpentBind.Num()) return;
	const auto& Ref=Rig->GetSkinnedAsset()->GetRefSkeleton();
	const bool Active=Rules.State==MonsterState::Engage || Rules.State==MonsterState::Return;
	const bool Bite=Rules.State==MonsterState::Strike;
	const bool Broken=Rules.State==MonsterState::Broken;
	const float Energy=Alive() && !Broken ? 1.f:0.f;
	Motion=FMath::FInterpTo(Motion,Active?1.f:0.f,DeltaSeconds,5.f);
	Stride+=DeltaSeconds*(.62f+Motion*3.9f)*Energy;
	const float Rise=Rear*(Rules.State==MonsterState::Windup && !Rules.Attack().Wardable ? 99.f:53.f);
	const float Wanted=Broken || !Alive() ? 26.f : Bite ? 73.f : Rules.State==MonsterState::Rest ? 52.f:83.f+Rise;
	HeadLift=FMath::FInterpTo(HeadLift,Wanted,DeltaSeconds,Bite?24.f:8.f);
	JawOpen=FMath::FInterpTo(JawOpen,Energy*(Bite?37.f:24.f*Rear),DeltaSeconds,Bite?36.f:12.f);
	TargetHeight=HeadLift+3.f;
	const FVector Origin=GetActorLocation();
	const FTransform Actor=GetActorTransform();
	// Move the raised neck back during the tell, then release into the attack.
	const float Draw=Energy*(Bite?26.f:-Rear*42.f);
	FVector Chain[27];
	Chain[0]=FVector(Draw,Energy*FMath::Sin(Stride)*12.f,HeadLift+Energy*FMath::Sin(Clock*2.1f)*3.f);
	Glint->SetRelativeLocation(Chain[0]+FVector(38,0,26));
	const bool Reset=Trail.Num()!=27 || DeltaSeconds<=0.f;
	Trail.SetNum(27);
	Trail[0]=Actor.TransformPosition(Chain[0]);
	for (int I=1;I<=26;++I)
	{
		const float T=I/26.f;
		const double Swing=(.64+.22*Motion)*FMath::Sin(I*.54-Stride)*FMath::Min(1.,I*.33);
		FVector Heading(-FMath::Cos(Swing),FMath::Sin(Swing),0);
		// The previous frame's world-space joints resist turning with the skull.
		if (!Reset)
		{
			const FVector Old=(Actor.InverseTransformPosition(Trail[I])-Chain[I-1]).GetSafeNormal2D();
			const double Lag=FMath::Clamp(1.-DeltaSeconds*(14.-9.*T),0.,.92);
			Heading=FMath::Lerp(Heading,Old,Lag).GetSafeNormal2D();
		}
		const FVector Sample=Actor.TransformPosition(Chain[I-1]+Heading*40.);
		const double Radius=(16.+12.*FMath::SmoothStep(0.,.22,double(T)))*(1.-.92*FMath::SmoothStep(.58,1.,double(T)));
		const double Floor=Terrain->Elevation(Sample.X,Sample.Y)-Origin.Z+Radius;
		const double Neck=1.-FMath::SmoothStep(0.,8.,double(I));
		const double Z=FMath::Lerp(Floor,Chain[0].Z,Neck);
		const double DZ=FMath::Clamp(Z-Chain[I-1].Z,-37.,37.);
		Chain[I]=Chain[I-1]+Heading*FMath::Sqrt(1600.-DZ*DZ)+FVector(0,0,DZ);
		Trail[I]=Actor.TransformPosition(Chain[I]);
	}
	// The two bone chains grow in opposite directions from spine_11. Work in
	// component space first, then recover local transforms in parent order.
	TArray<FTransform,TInlineAllocator<32>> Posed;
	const FQuat Align=FQuat::FindBetweenNormals(SerpentAxis,-FVector::ForwardVector);
	for (int I=0;I<SerpentBind.Num();++I)
	{
		const FString Part=Ref.GetBoneName(I).ToString().ToLower();
		const int Parent=Ref.GetParentIndex(I);
		FTransform Pose=SerpentBind[I];
		if (Part.StartsWith(TEXT("spine_")))
		{
			const int N=FMath::Clamp(FCString::Atoi(*Part+6),0,25);
			const FVector Tangent=(Chain[N+1]-Chain[N]).GetSafeNormal();
			const FQuat Bend=FQuat::FindBetweenNormals(-FVector::ForwardVector,Tangent);
			Pose.SetTranslation(Chain[N<11 ? N+1:N]);
			Pose.SetRotation((Bend*Align*Pose.GetRotation()).GetNormalized());
		}
		else if (Part==TEXT("head") || Part==TEXT("jaw"))
		{
			const float Pitch=(Part==TEXT("jaw")?-.78f:.22f)*JawOpen-Rear*7.f;
			const FRotator Turn(Pitch,Energy*FMath::Sin(Stride)*4.f,Fall*69.f);
			Pose.SetTranslation(Chain[0]);
			Pose.SetRotation((Turn.Quaternion()*Align*Pose.GetRotation()).GetNormalized());
		}
		Posed.Add(Pose);
		Rig->BoneSpaceTransforms[I]=Parent<0 ? Pose : Pose.GetRelativeTransform(Posed[Parent]);
	}
	Rig->MarkRefreshTransformDirty();
}
