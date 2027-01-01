#pragma once

#include "CoreMinimal.h"
#include "Core/CombatCore.h"
#include "Effects/DBFxCanvas.h"
#include "ProceduralMeshComponent.h"
#include "DBBladeTrail.generated.h"

/** Samples the posed weapon after animation. Never participates in hit detection. */
UCLASS()
class UDBBladeTrail : public UProceduralMeshComponent
{
	GENERATED_BODY()
public:
	UDBBladeTrail();
	void BindSword(class UStaticMeshComponent* Sword);
	virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction) override;
private:
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Weapon;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
	struct FBladePose { FVector Grip,Tip; int Frame; double Travel; };
	TArray<FBladePose> History;
	/** A finished arc, kept in the world while it burns away. */
	struct FEcho { TArray<DBFx::FSwingPose> Poses; EDBElement Element; double Frame,Age; bool bHeavy; int Seed; };
	TArray<FEcho> Echoes;
	FEcho Last;
	void Release();
	int Cut=0;
	dblade::Move PreviousMove=dblade::Move::None;
};
