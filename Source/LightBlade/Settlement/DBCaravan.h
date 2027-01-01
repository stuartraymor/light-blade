#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DBCaravan.generated.h"

class ADBWorld;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInterface;

// Both the road watch and Edric use the GuardMaster bind pose.
namespace CaravanArt
{
	void FitWatchHelm(USkeletalMeshComponent* Walker, bool Captain = false);
	void FitArmour(USkeletalMeshComponent* Walker, bool Watch);
}

/** Visuals only. The world supplies the road tangent, distance and encounter state. */
UCLASS()
class ADBCaravan : public AActor
{
	GENERATED_BODY()

public:
	ADBCaravan();
	void UpdateConvoy(const ADBWorld& Land, const FVector& Centre, const FRotator& Facing,
		float Clock, float Speed, bool bNight);
	virtual void SetActorHiddenInGame(bool bNewHidden) override;
	// Shared with the full circuit diagnostic. Slots 1–3 are the watch,
	// swordsman and mage. Return a cart-local position in centimetres.
	static bool EscortStation(const ADBWorld& Land, const FVector& Centre, const FVector& Forward,
		int32 Slot, double Curvature, FVector& Offset, bool& bDiverted);

private:
	void BuildWain();
	void AddCompany();
	void FitDrawbars();

	// All four drivers use the hero's bind frame, so the sole profile is shared.
	struct FSoleProbe
	{
		int32 Joint;
		FVector Offset;
	};
	TArray<FSoleProbe,TInlineAllocator<8>> SoleProbes;
	double SoleClearance(const ADBWorld& Land,const USkeletalMeshComponent& Driver,
		const FTransform& Placement) const;
	int32 BootSamples = 0;
	double PeakGapBefore = 0.;
	double PeakGapAfter = 0.;

	struct FWalker
	{
		TWeakObjectPtr<USkeletalMeshComponent> Driver;
		FVector Offset;
		float Tempo;
		int32 Slot;
		FVector LastFeet = FVector::ZeroVector;
		double LookYaw = 0.;
		double GroundOffset = 0.;
	};
	TArray<FWalker> Company;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Wheels;
	UPROPERTY()
	TObjectPtr<UBoxComponent> CameraOccluder;
	TWeakObjectPtr<USkeletalMeshComponent> Porter;
	TWeakObjectPtr<UProceduralMeshComponent> Drawbars[2];
	int32 GripSamples = 0;
	double WorstContact = 0.;
	double WorstReach = 0.;
	TWeakObjectPtr<UPointLightComponent> Lamp;
	TWeakObjectPtr<UStaticMeshComponent> Lantern;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> NightGlass;
	int32 GlassSlot = INDEX_NONE;
	bool bWasLit = false;
	FVector PreviousCentre = FVector::ZeroVector;
	double Travel = 0.;
	double PreviousYaw = 0.;
	float PreviousClock = 0.f;
	bool bReady = false;
	bool bOnRoad = false;
};
