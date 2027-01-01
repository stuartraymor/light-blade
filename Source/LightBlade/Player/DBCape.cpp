#include "Player/DBCape.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
	dbcape::Vec ToCloth(const FVector& V) { return { float(V.X), float(V.Y), float(V.Z) }; }
	FVector FromCloth(const dbcape::Vec& V) { return FVector(V.X, V.Y, V.Z); }

	FTransform BindPose(const USkeletalMeshComponent* Body, FName Bone)
	{
		const FReferenceSkeleton& Rig = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform Bind = FTransform::Identity;
		for (int32 I = Rig.FindBoneIndex(Bone); I != INDEX_NONE; I = Rig.GetParentIndex(I)) Bind *= Rig.GetRefBonePose()[I];
		return Bind;
	}
}

UDBCape::UDBCape() : Super(FObjectInitializer::Get())
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UDBCape::Wear(USkeletalMeshComponent* Body, UMaterialInterface* Wool)
{
	Wearer = Body;
	SpineBind = BindPose(Body, TEXT("spine_03"));
	WaistBind = BindPose(Body, TEXT("spine_02"));
	PelvisBind = BindPose(Body, TEXT("pelvis"));
	LastPlace = GetComponentLocation();
	LastYaw = GetComponentRotation().Yaw;
	ReadPose();
	Cloth.Reset(Pose);
	Draw();
	SetMaterial(0, Wool);
}

void UDBCape::ReadPose()
{
	auto Bone = [this](const TCHAR* Name) { return Wearer->GetSocketTransform(Name, RTS_Component); };
	const FTransform Spine = SpineBind.Inverse() * Bone(TEXT("spine_03"));
	Pose.Spine.X = ToCloth(Spine.TransformVectorNoScale(FVector::XAxisVector));
	Pose.Spine.Y = ToCloth(Spine.TransformVectorNoScale(FVector::YAxisVector));
	Pose.Spine.Z = ToCloth(Spine.TransformVectorNoScale(FVector::ZAxisVector));
	Pose.Spine.Origin = ToCloth(Spine.GetTranslation());

	Pose.Body.clear();
	auto Limb = [&](const TCHAR* From, const TCHAR* To, float Radius)
	{
		Pose.Body.push_back({ ToCloth(Bone(From).GetTranslation()), ToCloth(Bone(To).GetTranslation()), Radius });
	};
	Limb(TEXT("thigh_l"), TEXT("calf_l"), 11.5f);
	Limb(TEXT("calf_l"), TEXT("foot_l"), 8.5f);
	Limb(TEXT("foot_l"), TEXT("ball_l"), 6.5f);
	Limb(TEXT("upperarm_l"), TEXT("lowerarm_l"), 7.5f);
	Limb(TEXT("thigh_r"), TEXT("calf_r"), 11.5f);
	Limb(TEXT("calf_r"), TEXT("foot_r"), 8.5f);
	Limb(TEXT("foot_r"), TEXT("ball_r"), 6.5f);
	Limb(TEXT("upperarm_r"), TEXT("lowerarm_r"), 7.5f);
	auto Trunk = [&](const FTransform& Moved, FVector Side, FVector Middle, float Radius)
	{
		Pose.Body.push_back({ ToCloth(Moved.TransformPosition(Middle - Side)), ToCloth(Moved.TransformPosition(Middle + Side)), Radius });
	};
	Trunk(PelvisBind.Inverse() * Bone(TEXT("pelvis")), FVector(7., 0., 0.), FVector(0., 0., 97.), 16.f);
	Trunk(WaistBind.Inverse() * Bone(TEXT("spine_02")), FVector(6., 0., 0.), FVector(0., 2., 118.), 15.f);
}

void UDBCape::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Wearer || DeltaTime <= 0.f) return;
	const FVector Place = GetComponentLocation();
	const float Yaw = GetComponentRotation().Yaw;
	const FVector Moved = (Place - LastPlace) * FVector(1., 1., 0.);
	const float Turned = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
	LastPlace = Place;
	LastYaw = Yaw;
	if (!IsVisible()) { Travel = FVector::ZeroVector; Pose.Velocity = {}; Pose.Turn = 0.f; ReadPose(); Cloth.Reset(Pose); return; }

	ReadPose();
	// Journeys, doors and loading move the hero at once. Hang the cloak afresh there.
	if (Moved.Size() > FMath::Max(300., 2600. * DeltaTime))
	{
		Travel = FVector::ZeroVector;
		Pose.Velocity = {};
		Pose.Turn = 0.f;
		Cloth.Reset(Pose);
	}
	else
	{
		// The rules move the hero sixty times a second, which can beat against
		// the frame rate. The wind only needs the steady pace.
		Travel = FMath::Lerp(Travel, Moved / DeltaTime, 1. - FMath::Exp(-12. * DeltaTime));
		Pose.Velocity = ToCloth(GetComponentTransform().InverseTransformVectorNoScale(Travel));
		Pose.Turn = FMath::DegreesToRadians(Turned);
		Cloth.Step(DeltaTime, Pose);
	}
	Draw();
}

void UDBCape::Draw()
{
	using C = dbcape::Cloth;
	constexpr int32 Wide = C::Across + 1;
	// The outer face, then the lining, then a strip that closes the edge between
	// them. The layout never changes, so it is worked out once for every cloak.
	struct FLayout { TArray<int32> Triangles, Rim; TArray<FVector2D> UV; };
	static const FLayout Layout = []
	{
		FLayout L;
		L.UV.Reserve(2 * C::Vertices);
		for (int32 Side = 0; Side < 2; ++Side) for (int32 J = 0; J <= C::Down; ++J) for (int32 I = 0; I < Wide; ++I)
		{
			L.UV.Emplace(2. * I / C::Across, 3.6 * J / C::Down);
			if (J == C::Down || I == C::Across) continue;
			const int32 A = Side * C::Vertices + J * Wide + I, B = A + Wide;
			if (Side == 0) L.Triangles.Append({ A, A + 1, B, B, A + 1, B + 1 });
			else L.Triangles.Append({ A, B, A + 1, B, B + 1, A + 1 });
		}
		for (int32 J = 0; J < C::Down; ++J) L.Rim.Add(J * Wide);
		for (int32 I = 0; I < C::Across; ++I) L.Rim.Add(C::Down * Wide + I);
		for (int32 J = C::Down; J >= 0; --J) L.Rim.Add(J * Wide + C::Across);
		const int32 First = 2 * C::Vertices;
		for (int32 K = 0; K < L.Rim.Num(); ++K)
		{
			const FVector2D At = L.UV[L.Rim[K]];
			L.UV.Add(At);
			L.UV.Add(At + FVector2D(.01, .01));
			if (K + 1 == L.Rim.Num()) continue;
			const int32 A = First + 2 * K;
			L.Triangles.Append({ A, A + 2, A + 1, A + 1, A + 2, A + 3 });
		}
		return L;
	}();

	Cloth.Surface(Surface);
	check(IsInGameThread());
	static TArray<FVector> Points, Normals;
	static TArray<FColor> Paint;
	static TArray<FProcMeshTangent> Tangents;
	const int32 Total = Layout.UV.Num();
	Points.Reset(Total);
	Normals.Reset(Total);
	Paint.Reset(Total);
	Tangents.Reset(Total);
	auto Dyed = [](const dbcape::Vec& Dye, float Tone)
	{
		return FColor(uint8(FMath::Clamp(Dye.X * Tone, 0.f, 255.f)), uint8(FMath::Clamp(Dye.Y * Tone, 0.f, 255.f)), uint8(FMath::Clamp(Dye.Z * Tone, 0.f, 255.f)));
	};
	for (const C::Point& P : Surface)
	{
		Points.Add(FromCloth(P.P));
		Normals.Add(FromCloth(P.N));
		Tangents.Emplace(FromCloth(P.T), true);
		Paint.Add(Dyed(P.Dye, 1.f));
	}
	for (const C::Point& P : Surface)
	{
		Points.Add(FromCloth(P.P - P.N * C::Thickness));
		Normals.Add(-FromCloth(P.N));
		Tangents.Emplace(FromCloth(P.T), false);
		Paint.Add(Dyed(P.Dye, 1.12f));
	}
	for (int32 K = 0; K < Layout.Rim.Num(); ++K)
	{
		const int32 Q = Layout.Rim[K];
		const FVector Along = Points[Layout.Rim[FMath::Min(K + 1, Layout.Rim.Num() - 1)]] - Points[Layout.Rim[FMath::Max(K - 1, 0)]];
		const FVector Outward = FVector::CrossProduct(Along, Normals[Q]).GetSafeNormal();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FVector Corner = Points[Q + Side * C::Vertices];
			Points.Add(Corner);
			Normals.Add(Outward);
			Tangents.Emplace(Along.GetSafeNormal(), false);
			Paint.Add(Dyed(Surface[Q].Dye, 1.05f));
		}
	}
	if (!GetNumSections()) CreateMeshSection(0, Points, Layout.Triangles, Normals, Layout.UV, Paint, Tangents, false);
	else UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), Paint, Tangents);
}
