#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DBSave.generated.h"

/** Everything about the hero that a fight can change. */
USTRUCT()
struct FDBHeroRecord
{
	GENERATED_BODY()
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Stamina = 100.f;
	UPROPERTY() float Focus = 25.f;
	UPROPERTY() int32 Level = 5;
	UPROPERTY() int32 Experience = 0;
	UPROPERTY() int32 Weapon = 0;
	UPROPERTY() int32 Draughts = 3;
	UPROPERTY() int32 Gold = 0;
	UPROPERTY() int32 Crystals = 0;
	UPROPERTY() int32 ManaTonics = 2;
	UPROPERTY() int32 StaminaTonics = 2;
	UPROPERTY() int32 Wards = 1;
	UPROPERTY() int32 WardFrames = 0;
	UPROPERTY() int32 Scales = 0;
	UPROPERTY() int32 Silk = 0;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 HealingPractice = 0;
	UPROPERTY() int32 WardPractice = 0;
	UPROPERTY() int32 ElementIndex = 0;
	// Stable stop IDs survive changes to the order residents are spawned.
	UPROPERTY() int32 ParcelOrigin = INDEX_NONE;
	UPROPERTY() int32 EscortCentimetres = 0;
	UPROPERTY() uint32 DeliveredRoutes = 0;
	UPROPERTY() uint32 VillageGifts = 0;
	// An accepted bounty lasts past a change of watch. Its progress comes
	// from confirmed kills only, so losing a fight rolls back the whole job.
	UPROPERTY() int32 BountyStop = INDEX_NONE;
	UPROPERTY() int32 BountyStartKills = 0;
	UPROPERTY() uint32 PaidBounties = 0;
	// Wren pays once per watch. Keep sightings through rest until reported.
	UPROPERTY() bool bSurveyOpen = false;
	UPROPERTY() bool bSurveyPaid = false;
	UPROPERTY() uint8 SurveyKinds = 0;
};

USTRUCT()
struct FDBMonsterRecord
{
	GENERATED_BODY()
	UPROPERTY() FGuid Id;
	UPROPERTY() uint8 Species = 0;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int64 Seed = 0;
	UPROPERTY() FVector Home = FVector::ZeroVector;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Health = 1.f;
	UPROPERTY() bool bDead = false;
	// Returning creatures can be saved outside combat. Old saves default to rest.
	UPROPERTY() bool bReturning = false;
	// Wandering packs, numbered from 1. Zero is a creature with a fixed home,
	// which is what every older save contains.
	UPROPERTY() uint8 Pack = 0;
};

/** The permanent save, written in the city. */
UCLASS()
class UDBWorldSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Schema = 1;
	UPROPERTY() int32 Counter = 0;
	UPROPERTY() FDBHeroRecord Hero;
	UPROPERTY() TArray<FDBMonsterRecord> Monsters;
	UPROPERTY() bool bNight = false;
	UPROPERTY() float Hour = -1.f; // on a 24 hour clock, or -1 in older saves
	UPROPERTY() int32 Day = 0;  // decides the weather
	UPROPERTY() int32 Outings = 0;
};

/** The state one tick before a fight. It lasts only as long as the fight. */
UCLASS()
class UDBSnapshotSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Schema = 1;
	UPROPERTY() FGuid Encounter;
	UPROPERTY() FDBHeroRecord Hero;
	UPROPERTY() TArray<FDBMonsterRecord> Monsters;
	UPROPERTY() bool bNight = false;
	UPROPERTY() float Hour = -1.f; // on a 24 hour clock, or -1 in older saves
	UPROPERTY() int32 Day = 0;  // decides the weather
	UPROPERTY() int32 Outings = 0;
	UPROPERTY() FGuid WorstEnemy;
};

/** Never rolled back. */
UCLASS()
class UDBProfileSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Schema = 1;
	UPROPERTY() TArray<FGuid> Forfeited;
	UPROPERTY() int32 Deaths = 0;
	UPROPERTY() FGuid LastExitEncounter;
};

/** Files with a checksum, written to a temporary file first and rotated over three copies. */
namespace DBFiles
{
	bool Write(USaveGame* Object, const FString& Name, int32 Copies);
	/** Tries the newest copy first and skips any that fail the checksum. */
	USaveGame* Read(const FString& Name, int32 Copies);
	void Remove(const FString& Name);

	template <typename T>
	T* Read(const FString& Name, int32 Copies) { return Cast<T>(Read(Name, Copies)); }
}
