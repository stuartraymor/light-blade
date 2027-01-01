#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Actor.h"
#include "DBTownsfolk.generated.h"

class ADBWorld;
class UAnimSequence;
class USkeletalMesh;

/** Plays the hero's clips on bodies of other proportions. Each body keeps its own bone lengths. */
UCLASS(Transient)
class UDBTownsfolkAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	void Play(UAnimSequence* Clip, float BlendSeconds, float StartAt = 0.f);
	void Advance(float Seconds, float Rate);

	UPROPERTY() TObjectPtr<UAnimSequence> Current;
	UPROPERTY() TObjectPtr<UAnimSequence> Previous;
	float CurrentTime = 0.f, PreviousTime = 0.f, Blend = 1.f, BlendLength = .1f;
	/** Degrees. Shared between the neck and the head. */
	float LookYaw = 0.f, LookPitch = 0.f;
	/** Height of this body's hips against the hero's. */
	float HipScale = 1.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};

/**
 * The people of whichever town the hero is near: vendors, shoppers, porters, talkers, children, the watch.
 * Works out where feet can go from the finished town, so it needs no hand-made navigation data.
 */
UCLASS()
class ADBTownsfolk : public AActor
{
	GENERATED_BODY()

public:
	ADBTownsfolk();
	virtual ~ADBTownsfolk() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void Open(const ADBWorld* InLand) { Land = InLand; }

	/** A doorstep in the world, about 80 cm in front of the door, and the way the door faces (0 is +X). */
	struct FDoor { FVector Step; double Yaw; };
	/** Buildings may list their doors here while the world is built. Reset it first: it outlives a level. A town with any listed uses those. */
	static TArray<FDoor>& Doors();

private:
	UPROPERTY() TObjectPtr<const ADBWorld> Land;
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	/** Models met so far. Kept, because reading one in stops the game for a tenth of a second or more. */
	UPROPERTY() TSet<TObjectPtr<USkeletalMesh>> Familiar;
	struct FTown;
	TSharedPtr<FTown> Arena; // the training ground at Rivers Bend, alongside the town itself
	TSharedPtr<FTown> Town; // shared, because generated code sees this header without FTown
	double NextSearch = 0., NextReport = 0.;
};
