#pragma once

#include "CoreMinimal.h"
#include "Core/CombatCore.h"
#include "Encounters/DBSave.h"
#include "Effects/DBElement.h"
#include "Player/HeroWeight.h"
#include "GameFramework/Pawn.h"
#include "DBHero.generated.h"

class ADBMonster;
class ADBWorld;
class UAnimSequence;
class UCameraComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class USpringArmComponent;
class UStaticMeshComponent;

/** The player. The rules live in dblade::Hero; this class moves, turns and animates the body. */
UCLASS()
class ADBHero : public APawn
{
	GENERATED_BODY()

public:
	ADBHero();
	EDBElement Element=EDBElement::Arcane;
	void SelectElement(EDBElement Choice);
	virtual void BeginPlay() override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& View) override;

	dblade::HeroEvents Step(const ADBWorld& World, bool bInFight);
	void Animate(float DeltaSeconds, const ADBWorld& World);
	void Apply(const FDBHeroRecord& Record);
	FDBHeroRecord Capture() const;

	/** Input in world space, zero to one. */
	FVector Steer = FVector::ZeroVector;
	bool bTravelSprint = false;
	/** Where the cursor points on the ground, for skills with no target. */
	FVector AimPoint = FVector::ZeroVector;

	void Engage(ADBMonster* Monster);
	void Disengage();
	ADBMonster* GetTarget() const;
	FVector Chest() const { return GetActorLocation() + FVector(0.f, 0.f, 120.f); }
	void TurnCamera(float Yaw, float Pitch);
	void Kick(const FVector& Direction, float Degrees);
	void AddExperience(int32 Amount);
	void ShowDefence(bool bPerfect);
	/** The body gives way to a blow. Away points from the attacker. */
	void Jolt(const FVector& Away, float Force) { Heft.Struck({ Away.X, Away.Y, 0. }, Force); }

	dblade::Hero Rules;
	FDBHeroRecord Record; // carried counts; live values are filled in by Capture
	int32 Freeze = 0;
	float CameraYaw = 0.f;
	float ViewDistance = 420.f;

	void ChangeAppearance();
	bool IsChampion() const { return bChampion; }
	static void TransferPose(USkeletalMeshComponent* Driver,class UPoseableMeshComponent* Outfit,const TArray<int32>& Map);
	static void Dress(class UPoseableMeshComponent* Outfit,const FString& Style);
	void RefreshStats();
private:
	UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Champion;
	TArray<int32> SourceBones;
	bool bChampion = false;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> TrailOutfit;
	bool bCheckedTrailOutfit = false;
	bool TryTrailOutfit();
	UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> TravellerGear;
	UPROPERTY() TObjectPtr<class UDBCape> TravellerMantle;
	void ShowTraveller(bool bShow);
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stand; // shown only when the body has not been imported
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
	UPROPERTY() TObjectPtr<UPointLightComponent> BladeLight;
	UPROPERTY() TObjectPtr<class UDBBladeTrail> BladeTrail;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> HealingVeil;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> CastingVeil;
	void AnimateCast();
	void AnimateHealing();
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> ShieldVeil;
	void AnimateShield();
	UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;

	TWeakObjectPtr<ADBMonster> Target;
	bool bApproachTarget = false;
	float SprintBlend = 0.f;
	int32 AwayFrames = 0;
	FVector DodgeDirection = FVector::ForwardVector;
	double ManualLookUntil = 0.;
	float SpeedNow = 0.f, CameraPitch = -14.f;
	FRotator KickOffset = FRotator::ZeroRotator;
	dbweight::HeroWeight Heft;
	float ArmLength = 420.f;
	float TallTargetBlend = 0.f;
	bool bInFightNow = false;
	int32 PeaceFrames=0;
	float LastFocus=-1.f;

	UAnimSequence* Clip(FName Name);
	float BestDistance() const;
};
