#pragma once

#include "CoreMinimal.h"
#include "Effects/DBElement.h"
#include "ProceduralMeshComponent.h"
#include "DBBladeImpact.generated.h"

/** Reused by each target. Detached so sparks stay where the blade landed. */
UCLASS()
class UDBBladeImpact : public UProceduralMeshComponent
{
	GENERATED_BODY()
public:
	UDBBladeImpact();
	static void Burst(class ADBMonster* Target, const class ADBHero* Hero, bool bNight);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
	void PlaceBurst(ADBMonster* Target,const ADBHero* Hero);
	void DrawBurst();
	TWeakObjectPtr<const ADBHero> PendingHero;
	uint64 ContactFrame=0;
	FVector ViewAxis=FVector::ForwardVector, Facing=FVector::ForwardVector, Sweep=FVector::RightVector;
	EDBElement Element=EDBElement::Arcane;
	uint32 Seed=0;
	float Age=0.f;
	bool bHeavy=false;
};
