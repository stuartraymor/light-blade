#include "Player/DBCast.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/DBAnimInstance.h"
#include "Player/DBHero.h"

namespace
{
	dbsway::Pose ToSway(const FTransform& T)
	{
		const FQuat Q = T.GetRotation();
		const FVector P = T.GetTranslation();
		return { { float(Q.X), float(Q.Y), float(Q.Z), float(Q.W) }, { float(P.X), float(P.Y), float(P.Z) } };
	}
	FQuat FromSway(const dbsway::Quat& Q) { return FQuat(Q.X, Q.Y, Q.Z, Q.W); }

	/** glTF bone axes to Unreal's, as for the weapon grip in DBHero.cpp. */
	FTransform CastHold(const FVector& Side, const FVector& Up, const FVector& Place)
	{
		auto Axis = [](const FVector& V) { return FVector(V.X, V.Z, V.Y); };
		return FTransform(FRotationMatrix::MakeFromZX(Axis(Up), Axis(Side)).ToQuat(), Axis(Place) * 100.);
	}
}

USkeletalMesh* DBCast::Figure(const FString& Name)
{
	return DBAssets::Find<USkeletalMesh>(TEXT("Heroes/") + Name + TEXT("/") + Name);
}

UStaticMesh* DBCast::Prop(const FString& Name)
{
	return DBAssets::Find<UStaticMesh>(TEXT("Heroes/") + Name + TEXT("/") + Name);
}

UMaterialInterface* DBCast::Cloak()
{
	return DBAssets::Find<UMaterialInterface>(TEXT("Heroes/Finish/MI_kaelen_cloak"));
}

void DBCast::Finish(USkinnedMeshComponent* Worn, const FString& Name)
{
	const USkinnedAsset* Mesh = Worn->GetSkinnedAsset();
	for (int32 Slot = 0; Slot < Mesh->GetMaterials().Num(); ++Slot)
	{
		FString Part = Mesh->GetMaterials()[Slot].MaterialSlotName.ToString();
		Part.RemoveFromStart(TEXT("lbh_"));
		if (auto* Look = DBAssets::Find<UMaterialInterface>(TEXT("Heroes/Finish/MI_") + Name + TEXT("_") + Part)) Worn->SetMaterial(Slot, Look);
	}
}

USkeletalMeshComponent* DBCast::DressTraveller(AActor* Owner, USkeletalMeshComponent* Driver)
{
	USkeletalMesh* Mesh = Figure(TEXT("kaelen"));
	if (!Mesh || !Driver->GetSkeletalMeshAsset()) return nullptr;
	const FReferenceSkeleton& Rig = Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FReferenceSkeleton& Own = Mesh->GetRefSkeleton();
	for (int32 I = 0; I < Own.GetNum(); ++I)
	{
		const int32 J = Rig.FindBoneIndex(Own.GetBoneName(I));
		if (J == INDEX_NONE || !Own.GetRefBonePose()[I].Equals(Rig.GetRefBonePose()[J], .01))
		{
			UE_LOG(LogTemp, Warning, TEXT("New Kaelen does not fit the body at %s"), *Own.GetBoneName(I).ToString());
			return nullptr;
		}
	}
	auto* Outfit = NewObject<USkeletalMeshComponent>(Owner);
	Outfit->SetupAttachment(Driver->GetAttachParent());
	Outfit->SetRelativeTransform(Driver->GetRelativeTransform());
	Outfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Outfit->SetCanEverAffectNavigation(false);
	Outfit->SetSkeletalMeshAsset(Mesh);
	Finish(Outfit, TEXT("kaelen"));
	Outfit->SetLeaderPoseComponent(Driver);
	Outfit->RegisterComponent();
	UE_LOG(LogTemp, Display, TEXT("New Kaelen active, %d slots"), Mesh->GetMaterials().Num());
	return Outfit;
}

UDBCastFigure::UDBCastFigure() : Super(FObjectInitializer::Get())
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetBoundsScale(1.5f);	// a flying cape reaches past the resting shape
}

void UDBCastFigure::Wear(USkeletalMeshComponent* Body, const FString& Name)
{
	Driver = Body;
	AddTickPrerequisiteComponent(Body);
	const FReferenceSkeleton& Rig = GetSkinnedAsset()->GetRefSkeleton();
	std::vector<dbsway::Bone> Bones(Rig.GetNum());
	Source.Reset();
	for (int32 I = 0; I < Rig.GetNum(); ++I)
	{
		Bones[I] = { TCHAR_TO_UTF8(*Rig.GetBoneName(I).ToString()), Rig.GetParentIndex(I), ToSway(Rig.GetRefBonePose()[I]) };
		Source.Add(Body->GetBoneIndex(Rig.GetBoneName(I)));
	}
	HeadBone = Rig.FindBoneIndex(TEXT("head"));
	NeckBone = Rig.FindBoneIndex(TEXT("neck_01"));
	Facing.Init(FQuat::Identity, Rig.GetNum());
	Clock = FMath::FRandRange(0.f, 60.f);
	Sway.Build(Bones);
	Locals.resize(Bones.size());
	DBCast::Finish(this, Name);
	const int32 FaceSlot = GetMaterialIndex(TEXT("lbh_face"));
	if (FaceSlot != INDEX_NONE) Face = CreateDynamicMaterialInstance(FaceSlot);
	NextBlink = FMath::FRandRange(1.f, 3.f);
	UE_LOG(LogTemp, Display, TEXT("New figure %s, %d bones, %d moving chains"), *Name, Rig.GetNum(), Sway.Count());
}

void UDBCastFigure::Blink(float DeltaTime)
{
	if (!Face) return;
	NextBlink -= DeltaTime;
	if (NextBlink < -.17f) NextBlink = FMath::FRand() < .18f ? .12f : FMath::FRandRange(2.2f, 5.6f);
	const float Now = NextBlink < 0.f ? 1.f - FMath::SmoothStep(.10f, .17f, -NextBlink) : 0.f;
	if (FMath::IsNearlyEqual(Now, Shut, .01f)) return;
	Shut = Now;
	Face->SetScalarParameterValue(TEXT("Shut"), Shut);
}

void UDBCastFigure::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Driver || !Driver->GetSkeletalMeshAsset() || BoneSpaceTransforms.Num() != Source.Num()) return;
	if (!IsVisible() || !Driver->IsComponentTickEnabled()) { Sway.Reset(); return; }

	const auto& Pose = Driver->GetBoneSpaceTransforms();
	const auto& Bind = Driver->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
	const FReferenceSkeleton& Rig = GetSkinnedAsset()->GetRefSkeleton();
	const auto& Rest = Rig.GetRefBonePose();
	Clock += DeltaTime;
	for (int32 I = 0; I < Source.Num(); ++I)
	{
		FTransform& Bone = BoneSpaceTransforms[I];
		Bone = Rest[I];
		if (const int32 J = Source[I]; Pose.IsValidIndex(J))
		{
			// The same transfer as ADBHero::TransferPose: rotations, and her own limb lengths.
			Bone.SetRotation((Pose[J].GetRotation() * Bind[J].GetRotation().Inverse() * Rest[I].GetRotation()).GetNormalized());
			Bone.SetTranslation(Rest[I].GetTranslation() + (Pose[J].GetTranslation() - Bind[J].GetTranslation()) * Stature);
		}
		// Small slow glances, turned in the figure's own upright
		// axes, so that nobody stands like a statue between two clips.
		const int32 Up = Rig.GetParentIndex(I);
		const FQuat Above = Up == INDEX_NONE ? FQuat::Identity : Facing[Up];
		if (const float Share = I == HeadBone ? 1.f : I == NeckBone ? .45f : 0.f; Share > 0.f)
		{
			const float Look = Share * (3.4f * FMath::Sin(Clock * .31f) + 2.2f * FMath::Sin(Clock * .73f + 1.f));
			const float Nod = Share * 1.3f * FMath::Sin(Clock * .52f + 2.f);
			const FQuat Turned = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Look)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Nod));
			Bone.SetRotation((Above.Inverse() * Turned * Above * Bone.GetRotation()).GetNormalized());
		}
		Facing[I] = Above * Bone.GetRotation();
		Locals[I] = ToSway(Bone);
	}
	if (Shape)
	{
		Shape(BoneSpaceTransforms, Rig);
		for (int32 I = 0; I < Source.Num(); ++I) Locals[I] = ToSway(BoneSpaceTransforms[I]);
	}
	const FTransform Here = GetComponentTransform();
	Sway.Step(DeltaTime, ToSway(Here), Locals);
	for (int32 I = 0; I < Source.Num(); ++I)
		if (Source[I] == INDEX_NONE) BoneSpaceTransforms[I].SetRotation(FromSway(Locals[I].Turn));
	MarkRefreshTransformDirty();
	RefreshBoneTransforms();
	Blink(DeltaTime);
}

UDBTravelGear::UDBTravelGear()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UStaticMeshComponent* UDBTravelGear::Piece(const TCHAR* Name)
{
	UStaticMesh* Mesh = DBCast::Prop(Name);
	if (!Mesh) return nullptr;
	auto* Item = NewObject<UStaticMeshComponent>(GetOwner());
	Item->SetStaticMesh(Mesh);
	Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Item->SetCanEverAffectNavigation(false);
	return Item;
}

void UDBTravelGear::Carry(USkeletalMeshComponent* Body, UStaticMeshComponent* Drawn)
{
	Driver = Body;
	Blade = Drawn;
	AddTickPrerequisiteComponent(Body);
	const FTransform OnBack = CastHold(FVector(0.9023, 0.4311, 0.0000), FVector(0.4242, -0.8734, -0.2391), FVector(-0.1130, 0.3881, -0.1552));
	Sheathed = Piece(TEXT("kaelen_scabbard"));
	Empty = Piece(TEXT("kaelen_sheath"));
	for (UStaticMeshComponent* Item : { Sheathed.Get(), Empty.Get() })
	{
		if (!Item) continue;
		Item->SetupAttachment(Body, TEXT("spine_03"));
		Item->SetRelativeTransform(OnBack);
		Item->RegisterComponent();
	}
	Staff = Piece(TEXT("kaelen_staff"));
	if (Staff)
	{
		Staff->SetupAttachment(this);
		Staff->SetUsingAbsoluteLocation(true);
		Staff->SetUsingAbsoluteRotation(true);
		Staff->RegisterComponent();
	}
}

bool UDBTravelGear::Fighting() const
{
	const auto* Hero = Cast<ADBHero>(GetOwner());
	return Hero && (Hero->GetTarget() || Hero->Rules.State != dblade::HeroState::Ready);
}

void UDBTravelGear::HoldArm(float DeltaTime, bool bHolding)
{
	auto* Anim = Cast<UDBAnimInstance>(Driver->GetAnimInstance());
	if (!Anim) return;
	Raise = FMath::FInterpTo(Raise, bHolding ? 1.f : 0.f, DeltaTime, bHolding ? 4.f : 12.f);
	const FVector Shoulder = Driver->GetSocketTransform(TEXT("upperarm_r"), RTS_Component).GetTranslation();
	const FVector Elbow = Driver->GetSocketTransform(TEXT("lowerarm_r"), RTS_Component).GetTranslation();
	const FVector Wrist = Driver->GetSocketTransform(TEXT("hand_r"), RTS_Component).GetTranslation();
	// What the clip itself bends the elbow by, without the part added here. A
	// running clip already lifts the forearm, a standing one lets it hang.
	const float Now = float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct((Elbow - Shoulder).GetSafeNormal(), (Wrist - Elbow).GetSafeNormal()), -1., 1.))));
	Bend = FMath::FInterpTo(Bend, FMath::Clamp(78.f - (Now - Bend * Raise), 0.f, 75.f), DeltaTime, 8.f);

	auto& Layer = Anim->Resident.Layer;
	Layer.Active = Raise > .01f;
	const FReferenceSkeleton& Rig = Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
	// Mesh axes: he faces +Y with his right side at -X. The upper arm first, since the forearm hangs on it.
	Layer.Joints[0].Index = Rig.FindBoneIndex(TEXT("upperarm_r"));
	Layer.Joints[0].Turn = FQuat(FVector::YAxisVector, FMath::DegreesToRadians(13.f * Raise));
	Layer.Joints[1].Index = Rig.FindBoneIndex(TEXT("lowerarm_r"));
	Layer.Joints[1].Turn = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Bend * Raise));
}

void UDBTravelGear::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Driver || !Blade) return;
	const auto* Hero = Cast<ADBHero>(GetOwner());
	const bool bWorn = Hero && !Hero->IsChampion();
	// Keep the sword out for a few seconds after the last blow.
	Calm = Fighting() ? 0.f : Calm + DeltaTime;
	const bool bDrawn = Calm < 4.f || !Sheathed;
	Blade->SetVisibility(!bWorn || bDrawn);
	if (Sheathed) Sheathed->SetVisibility(bWorn && !bDrawn);
	if (Empty) Empty->SetVisibility(bWorn && bDrawn);
	if (!Staff) return;
	HoldArm(DeltaTime, bWorn && !bDrawn);
	Staff->SetVisibility(bWorn && !bDrawn);
	if (!bWorn || bDrawn) { bPlanted = false; return; }

	// The staff stands on the ground beside him: its foot stays put while he
	// walks past it, then steps forward again. The hand only holds it.
	const FVector Hand = Driver->GetSocketTransform(TEXT("hand_r")).TransformPosition(FVector(-1.8, 6.6, -6.7));
	const FVector Ahead = GetOwner()->GetActorForwardVector();
	const FVector Ground = GetOwner()->GetActorLocation();
	FVector Rest = Hand + Ahead * 7. + GetOwner()->GetActorRightVector() * 7.;
	Rest.Z = Ground.Z;
	const double Behind = FVector::DotProduct(Foot - Hand, Ahead);
	if (!bPlanted || FVector::DistSquared2D(Foot, Rest) > FMath::Square(150.)) { Foot = Rest; bPlanted = true; }
	const FVector Reach = Rest + Ahead * 26.;
	if (Behind < -34. || FVector::DistSquared2D(Foot, Rest) > FMath::Square(62.)) bStepping = true;
	if (bStepping)
	{
		Foot = FMath::VInterpTo(Foot, Reach + FVector(0., 0., 9.), DeltaTime, 13.f);
		if (FVector::DistSquared2D(Foot, Reach) < 36.) { Foot.Z = Ground.Z; bStepping = false; }
	}
	else Foot.Z = Ground.Z;
	// Running, he carries it: the foot trails behind him, clear of the ground.
	Swift = FMath::FInterpTo(Swift, GetOwner()->GetVelocity().Size2D() > 330. || (Ground - LastGround).Size2D() > 330. * DeltaTime ? 1.f : 0.f, DeltaTime, 6.f);
	LastGround = Ground;
	const FVector Trail(Hand.X - Ahead.X * 62., Hand.Y - Ahead.Y * 62., Ground.Z + 22.);
	const FVector Base = FMath::Lerp(Foot, Trail, double(Swift));
	if (Swift > .95f) { Foot = FVector(Base.X, Base.Y, Ground.Z); bStepping = false; }
	const FVector Up = (Hand - Base).GetSafeNormal();
	// It keeps its own height, and his hand slides a little along it.
	constexpr double FootToGrip = 113.5;
	Staff->SetWorldLocationAndRotation(Base + Up * FootToGrip, FRotationMatrix::MakeFromZX(Up, Ahead).ToQuat());
}
