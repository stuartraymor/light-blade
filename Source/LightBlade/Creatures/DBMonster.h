#pragma once

#include "CoreMinimal.h"
#include "Core/CombatCore.h"
#include "Creatures/MonsterMotion.h"
#include "Encounters/DBSave.h"
#include "GameFramework/Actor.h"
#include <initializer_list>
#include "DBMonster.generated.h"

class ADBWorld;
class USkeletalMesh;
class USkeletalMeshComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;
struct FReferenceSkeleton;

/** The rules live in dblade::Monster. This class moves and draws the encounter. */
UCLASS()
class ADBMonster : public AActor
{
	GENERATED_BODY()

public:
	ADBMonster();
	virtual void SetActorHiddenInGame(bool bNewHidden) override;

	void Apply(const FDBMonsterRecord& Record, int32 HeroLevel, bool bNight);
	FDBMonsterRecord Capture() const;
	dblade::MonsterEvents Step(const FVector& HeroLocation, bool bNoticeable, bool bTokenFree, const ADBWorld& World);
	/** Move one unalerted scout inside its home patch. Returns actual travel in cm. */
	double WalkPatrol(const ADBWorld& World, double Radius, const FVector* Prey = nullptr);
	void Animate(float DeltaSeconds, const FVector& HeroLocation);
	bool HunterContact(bool Frontal, FVector& OutContact) const;
	const ADBWorld* Terrain = nullptr;

	bool Alive() const { return Rules.State != dblade::MonsterState::Dead; }
	/** True when the strike, aimed a moment ago, passes through this point. */
	bool StrikeCovers(const FVector& Point) const;
	FVector Chest() const { return GetActorLocation() + FVector(0.f, 0.f, TargetHeight * BodyScale); }
	FString Title() const;
	void Flash() { FlashLeft = 0.1f; bStruck = true; }

	dblade::Monster Rules;
	int32 HordeSite=INDEX_NONE;
	int32 Rank=INDEX_NONE;
	FGuid Id;
	int32 Freeze = 0; // hitstop frames
	float DamageDealt = 0.f;
	bool bGlintWardable = true;
	float GlintLeft = 0.f;

private:
	static constexpr int32 LegCount = 8;
	UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Rig;
	struct FJoint
	{
		FString Name;
		FQuat Rest;
		FVector Flex, Sweep, Roll;
	};
	TArray<FJoint> BindJoints;
	float TargetHeight=90, Stride=0, Motion=0, ModelScale=1, FootLift=0;
	float PatrolSpeed=0.f;
	/** SecondOnly builds nothing unless the second-generation body has been imported. */
	bool BuildRig(bool SecondOnly=false);
	void Individual(struct FRandomStream& Own);
	void DressHide(struct FRandomStream& Own);
	void Menace(float DeltaSeconds, const FVector& HeroLocation);
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Hides;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Lamps;
	FLinearColor EyeColour = FLinearColor::White;
	// Amber points that stay two pixels wide in the dark, see DBNightEyes.cpp.
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GazeBeads;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> GazePaint;
	UPROPERTY() TObjectPtr<class USkinnedMeshComponent> GazeSkin;
	TArray<FVector> GazeSpots;
	FVector GazeAhead = FVector::RightVector;
	FName GazeJoint;
	float GazeBurn = -1.f;
	bool bGazeSeated = false, bLidsShut = false;
	bool SeatNightEyes();
	void NightEyes();
	float HideDry=1.f, HideWet=-1.f, EyeShine=-1.f, NextBlink=0.f;
	float Lull=0.f, Watch=0.f, Stare=0.f, StareGoal=0.f, NextStare=0.f, HeadTilt=0.f, HeadTiltGoal=0.f;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> HunterRig;
	static USkeletalMesh* LoadHunterMesh(const FString& Source, std::initializer_list<FName> Joints);
	bool BuildHunterRig();
	bool BuildRootwalker();
	void AnimateRootwalker(float DeltaSeconds);
	void AnchorRootSurge(const ADBWorld& World);
	void AnimateRootSurge();
	static constexpr float StrikeHalfWidth=120.f;
	static constexpr float StrikeBack=40.f;
	float StrikeRadius() const { return (Rules.Attack().MaxRange + 0.3f) * 100.f; }
	TArray<float> RootReach;
	bool IsOssuaryHound() const
	{
		return HordeSite==27 && Rank==0 && Rules.Kind==dblade::Species::Wolf;
	}
	bool PaintOssuaryFace();
	void DressHunterEyes(USkeletalMeshComponent* Skin);
	bool BuildVanguard();
	UPROPERTY() TObjectPtr<UPointLightComponent> WardenLamp;
	float NextLampPulse = 0.f;
	void AnimateHunterRig(float DeltaSeconds);
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ColonySpider;
	bool BuildColonySpider();
	void AnimateColonySpider(float DeltaSeconds);
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Adversary;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Spell;
	UPROPERTY() TMap<FName,TObjectPtr<class UAnimSequence>> EnemyClips;
	void BuildAdversary();
	void AnimateAdversary(float DeltaSeconds);
	// People: a costumed figure over the hidden body that plays the clips.
	// What the hands do with the weapon is laid over the clip, see DBOutlaw.cpp.
	UPROPERTY() TObjectPtr<class UDBCastFigure> Outlaw;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> MainArm;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> OffArm;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> DrawnBow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Arrow;
	struct FArmWork
	{
		float Hold = 0.f;      // how far the right hand leaves the clip for HoldAt
		FVector HoldAt = FVector::ZeroVector, HoldUp = FVector::UpVector, HoldSide = FVector::ForwardVector;
		float Second = 0.f;    // left hand on the same weapon
		float Shield = 0.f;    // left arm behind the shield
		float Aiming = 0.f, Pull = 0.f;
	} ArmWork;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Dyes;
	TArray<FLinearColor> DyeBase;
	TArray<bool> DyeHair;
	FVector LastSpot = FVector::ZeroVector, ArrowFrom = FVector::ZeroVector, ArrowTo = FVector::ZeroVector;
	float Pace = 0.f, ArrowAge = -1.f;
	bool bArrowMissed = false;
	void BuildOutlaw();
	void DyeOutlaw();
	void RestOutlaw();
	void AnimateOutlaw(float DeltaSeconds, const FVector& HeroLocation);
	void StepArrow(float DeltaSeconds, const FVector& HeroLocation);
	void PoseOutlaw(TArray<FTransform>& Local, const FReferenceSkeleton& Skeleton);
	// The three great ones, see DBTitan.cpp.
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> TitanFx;
	UPROPERTY() TObjectPtr<UPointLightComponent> TitanGlow;
	FVector TitanMark = FVector::ZeroVector, TitanSpot = FVector::ZeroVector;
	float TitanBreath = 99.f, TitanBolt = 99.f, TitanSplash = 99.f;
	bool bTitanStruck = false, bTitanRoared = false;
	void BuildTitan();
	void AnimateTitan(float DeltaSeconds, const FVector& HeroLocation);
	void BuildRevenant();
	void AnimateRevenant(float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Shroud;
	TArray<FVector> HemRest;
	void BuildHorror();
	void AnimateHorror(float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> HorrorBones;
	void DressKnight(USkeletalMeshComponent* Human);
	void DressSorcerer(USkeletalMeshComponent* Human);
	void AnimateRig(float DeltaSeconds);
	// The second-generation bodies move by dbmotion::Body, see DBLivingBody.cpp.
	dbmotion::Body Living;
	TArray<FTransform> LivingRest;
	bool bStruck = false, bAloft = false;
	FVector LeapFrom = FVector::ZeroVector;
	void BuildLiving();
	void AnimateLiving(float DeltaSeconds, const FVector& HeroLocation);
	FVector LeapStep(const FVector& HeroLocation);
	bool BuildSerpent();
	void AnimateSerpent(float DeltaSeconds);
	TArray<FTransform> SerpentBind;
	FVector SerpentAxis = FVector::ForwardVector;
	float HeadLift = 54.f, JawOpen = 0.f;

	UPROPERTY() TObjectPtr<USceneComponent> Pivot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Coils;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glint;

	FVector Home = FVector::ZeroVector;
	FVector Aim = FVector::ForwardVector;
	FVector Feet[LegCount];
	FVector StepFrom[LegCount];
	float StepTime[LegCount];
	TArray<FVector> Trail; // where the head has been, for the coils to follow
	int64 Seed = 0;
	float BodyScale = 1.f, FlashLeft = 0.f, Clock = 0.f, Fall = 0.f, Rear = 0.f;
	bool bBuilt = false;

	UStaticMeshComponent* AddPart(const FString& Model, const TCHAR* Fallback, const FString& Material);
	void Build();
	void AnimateWeaver(float DeltaSeconds);
	void AnimateRootcoil(float DeltaSeconds);
	void PoseBone(UStaticMeshComponent* Part, const FVector& From, const FVector& To, float ModelLength, float Thickness);
};
