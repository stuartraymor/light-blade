#pragma once

#include "CoreMinimal.h"
#include "Encounters/DBSave.h"
#include "Effects/DBElement.h"
#include "GameFramework/GameModeBase.h"
#include "DBGameMode.generated.h"

class ADBHero;
class ADBMonster;
class ADBWorld;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FStreamableHandle;
namespace DBMarket { struct FStall; }
struct FDBQuarry;

/** The Light Crescent in flight. */
UCLASS()
class ADBWave : public AActor
{
	GENERATED_BODY()
public:
	ADBWave();
	virtual void Tick(float DeltaSeconds) override;
	EDBElement Element=EDBElement::Arcane;
	void Launch(const FVector& From, const FVector& Direction, float InDamage);
	void CastLance(const FVector& From, const FVector& Direction, float Reach);
	int32 FramesLeft = 24;
	float Damage = 0.f;
	FVector Velocity = FVector::ZeroVector;
	TSet<FGuid> Struck;
	int32 Blow = 0;

private:
	void Draw();
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Arc;
	float BeamTime=0.f;
	float BeamReach=0.f;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
};

/** Runs the 60-tick simulation, the encounters and the saves. */
UCLASS()
class ADBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADBGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	bool InFight() const { return Encounter.IsValid(); }
	const ADBMonster* ShieldAttacker() const { return LastAttacker.Get(); }
	bool RedGlintNear() const;
	float AttackReach(const FVector& From,const FVector& Direction,float Range) const;
	bool AttackBlocked(const FVector& From, const FVector& To) const;
	/** Rest at the hearth: heal, change day to night or back, refill the wilds and save. */
	void Rest();
	void RenewWork();
	void Forge();
	void VisitVendor();
	const DBMarket::FStall* NearbyStall() const;
	FString BuyProvision(const DBMarket::FStall* Expected, int OfferIndex);
	int DeliveryStop() const;
	int DeliveryContact() const;
	FString DeliveryLabel() const;
	FString EscortLabel() const;
	FString GuildLabel() const;
	FString BountyLabel() const;
	FString SurveyLabel() const;
	bool SurveyMarker(FVector& At, FString& Name, float& Progress, float& Alpha) const;
	FString VillagePrompt(int Resident, int Caravan) const;
	void Travel(int32 Index);
	void Hunt();
	FString Slot(const TCHAR* Name) const;
	bool Safe() const;
	void Drink();
	void UseSupply(int32 I);
	bool CityCanBeUsed() const;

	/** Starts and loses many fights in a row and checks that nothing changes. Console: DBTestRestore 200 */
	UFUNCTION(Exec) void DBTestRestore(int32 Count);
#if !UE_BUILD_SHIPPING
	bool CheckWatchRecovery();
#endif

	UPROPERTY() TObjectPtr<ADBHero> Hero;
	UPROPERTY() TObjectPtr<ADBWorld> World;
	UPROPERTY() TArray<TObjectPtr<ADBMonster>> Monsters;
	bool bNight = false;
	float DeathFade = 0.f;

private:
	// Keep shared combat assets resident only while this world is active.
	TSharedPtr<FStreamableHandle> GameplayAssets;
	uint64 LastSupplyFrame[4] = { MAX_uint64, MAX_uint64, MAX_uint64, MAX_uint64 };
	double CombatGraceEnd = 0., NextGraceCheck = 0.;
	UPROPERTY() TObjectPtr<UDBSnapshotSave> Snapshot;
	UPROPERTY() TObjectPtr<UDBProfileSave> Profile;
	UPROPERTY() TArray<TObjectPtr<ADBWave>> Waves;

	UPROPERTY() TObjectPtr<ADBMonster> LastAttacker;

	FGuid Encounter, ResumedEncounter;
	double Accumulator = 0.0;
	int32 Outings = 0, SaveCounter = 0, Grace = 0, LamplitFrames = 0, DeadFrames = 0, StepCount = 0;
	bool bWarnedThisOuting = false;
	double NextPurchaseTime = 0.;

	struct FRewards { int32 Experience = 0, Scales = 0, Silk = 0, Kills = 0, Forfeited = 0, Purse = 0; } Rewards;

	void Step();
	void StepPatrols();
	void StepPacks();
	void StepBands();
	void StepMarch();
	TMap<int32,int32> MarchPlaces;	// which marcher each of the reserve stands for
	void StepTitans();
	uint32 TitansTold = 0;   // whose lair has been announced
	FVector BandLooked = FVector(1.e9);
	int32 BandWait = 45 * 60, LastBand = INDEX_NONE, LastBark = -100000;
	// Seconds of simulation before a beaten pack is replaced elsewhere.
	TMap<int32,int32> PackRest;
	FVector PackLooked = FVector(1.e9), PackHeading = FVector::ZeroVector;
	FRandomStream PackDice;
	uint32 Stalking = 0;
	int32 PackCalm = 0;
	int32 BlowCount = 0;
	/** Pays for any wild animal that fell to this blow. */
	void Hunted(const TArray<FDBQuarry>& Quarry);
	void StepWaves();
	TSet<FGuid> SwingHits;
	void ResolveHeroAttack(bool bRelease);
	void Strike(ADBMonster* Monster, float Damage, float Posture, int32 Hitstop, bool bEarnsFocus);
	void OnKilled(ADBMonster* Monster);
	// Indices stay valid until SetMonsters replaces the roster. No extra UObject references.
	TMap<int32, TArray<int32>> PackMembers;
	TMap<FIntPoint, TArray<int32>> RankMembers;
	bool WouldNotice(const ADBMonster* Monster, bool bLamplit) const;
	void BeginEncounter();
	void EndEncounter();
	void HeroDied();
	/** Back to the moment before the fight. After a death the hero wakes some way off instead. */
	void Restore(bool bFell = false);
	void WakeAway();
	FVector QuietPlace(const FVector& From) const;
	void ResumeSnapshot(UDBSnapshotSave* Saved);
	bool ClockRuns() const;
	void ResumeClock();
	float SavedHour = -1.f;
	int32 SavedDay = 0;
	void FillWilds();
	void SetMonsters(const TArray<FDBMonsterRecord>& Records);
	bool SaveCity();
	void VisitCaravan(int Route);
	void UpdateEscort(float DeltaSeconds);
	struct FEscortSample
	{
		int32 Route=INDEX_NONE;
		FVector Walker=FVector::ZeroVector, Cart=FVector::ZeroVector;
		double Elapsed=0., Walked=0., Rolled=0.;
	} Escort;
	void UpdateSurvey(float DeltaSeconds);
	void VisitShepherd(const FString& Name);
	struct FSurveyFocus
	{
		TWeakObjectPtr<UPrimitiveComponent> Body;
		uint8 Kind=0, Samples=0;
		float Delay=0.f, FadeTime=0.f;
	} Survey;
	void VisitResident(int Resident);
	void Load();
	ADBMonster* WorstEnemy() const;
};
