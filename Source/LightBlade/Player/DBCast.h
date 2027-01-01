#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Player/CastSway.h"
#include "ReferenceSkeleton.h"
#include "Templates/Function.h"
#include "DBCast.generated.h"

class ADBHero;
class UMaterialInstanceDynamic;
class USkeletalMesh;
class USkeletalMeshComponent;
class USkinnedMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** The new cast models under Content/LightBlade/Heroes. Each call finds nothing until they have been imported. */
namespace DBCast
{
	USkeletalMesh* Figure(const FString& Name);
	UStaticMesh* Prop(const FString& Name);
	/** The finish of his simulated cloak, or nothing before the import. */
	UMaterialInterface* Cloak();
	/** Gives every slot its own finish, Heroes/Finish/MI_<name>_<slot>. */
	void Finish(USkinnedMeshComponent* Worn, const FString& Name);
	/** Kaelen's outfit on the combat body, or null if its bones do not match. */
	USkeletalMeshComponent* DressTraveller(AActor* Owner, USkeletalMeshComponent* Driver);
}

/** A costumed figure that copies another body's pose, then moves its hair, cape and skirts, and blinks. */
UCLASS()
class UDBCastFigure : public UPoseableMeshComponent
{
	GENERATED_BODY()
public:
	UDBCastFigure();
	void Wear(USkeletalMeshComponent* Body, const FString& Name);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	/** Share of the driver's hip travel. The women stand lower than the body their clips were made for. */
	float Stature = .89f;
	/** Last word on the copied pose, in parent space, before the hair and cloth move. */
	TFunction<void(TArray<FTransform>&, const FReferenceSkeleton&)> Shape;

private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Driver;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Face;
	TArray<int32> Source;
	std::vector<dbsway::Pose> Locals;
	dbsway::Sway Sway;
	TArray<FQuat> Facing;
	int32 HeadBone = INDEX_NONE, NeckBone = INDEX_NONE;
	float NextBlink = 2.f, Shut = 0.f, Clock = 0.f;
	void Blink(float DeltaTime);
};

/** Kaelen's walking staff and the sword on his back. In a fight the sword is in his hand and the sheath is empty. */
UCLASS()
class UDBTravelGear : public USceneComponent
{
	GENERATED_BODY()
public:
	UDBTravelGear();
	/** Drawn is the sword in his hand. */
	void Carry(USkeletalMeshComponent* Body, UStaticMeshComponent* Drawn);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Driver;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sheathed;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Empty;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Staff;
	FVector Foot = FVector::ZeroVector, LastGround = FVector::ZeroVector;
	float Calm = 0.f, Raise = 0.f, Bend = 0.f, Swift = 0.f;
	bool bPlanted = false, bStepping = false;
	bool Fighting() const;
	void HoldArm(float DeltaTime, bool bHolding);
	UStaticMeshComponent* Piece(const TCHAR* Name);
};
