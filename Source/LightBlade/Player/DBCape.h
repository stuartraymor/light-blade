#pragma once

#include "CoreMinimal.h"
#include "Player/CapeCloth.h"
#include "ProceduralMeshComponent.h"
#include "DBCape.generated.h"

class USkeletalMeshComponent;

/** The traveller's hanging cloak. Follows the posed body each frame, after animation. */
UCLASS()
class UDBCape : public UProceduralMeshComponent
{
	GENERATED_BODY()
public:
	UDBCape();
	/** Attach to the outfit's root first: the cloth works in the body's mesh space, not on one bone. */
	void Wear(USkeletalMeshComponent* Body, UMaterialInterface* Wool);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Wearer;
	FTransform SpineBind, PelvisBind, WaistBind;
	FVector LastPlace = FVector::ZeroVector, Travel = FVector::ZeroVector;
	float LastYaw = 0.f;
	dbcape::Cloth Cloth;
	std::vector<dbcape::Cloth::Point> Surface;
	dbcape::Wearer Pose;
	void ReadPose();
	void Draw();
};
