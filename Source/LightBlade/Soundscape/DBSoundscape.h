#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DBSoundscape.generated.h"

class ADBGameMode;
class ADBMonster;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
struct FStreamableHandle;

/** Everything heard: the air of a place, the score, footsteps, and what moves in the dark.
 *  It only watches the game and never changes it. The rule for the dark is restraint. Long quiet,
 *  then one wrong thing, and a sudden hush when something real is close. */
UCLASS()
class ADBSoundscape : public AActor
{
	GENERATED_BODY()

public:
	ADBSoundscape();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Replaces one of the older cues that combat asks DBAssets for. False means: play the old file. */
	static bool Cue(const UObject* Context, const FString& Old, const FVector& At, float Volume, float Pitch);

private:
	struct FBed { float Now = 0.f, Want = 0.f; TWeakObjectPtr<UAudioComponent> Voice; };
	/** What the place is like, worked out five times a second. */
	struct FPlace
	{
		bool Town = false, Night = false, Wood = false, Snow = false, Moor = false, Dark = false, Fight = false;
		float Deep = 0.f, Rain = 0.f, Water = 0.f;
		FString Name;
	};

	USoundBase* Find(const FString& Name) const;
	FString Pick(const TCHAR* Name);
	void Shot(const TCHAR* Name, const FVector& At, float Volume = 1.f, float Pitch = 1.f, bool Far = false);
	void Flat(const TCHAR* Name, float Volume = 1.f);
	FVector Around(double Near, double Far, bool Behind = false) const;
	void Look();
	void MixBeds(float DeltaSeconds);
	void PlayScore(float DeltaSeconds);
	void Feet(float DeltaSeconds);
	void Creatures(float DeltaSeconds);
	void Frights(float DeltaSeconds);
	void Daily(float DeltaSeconds);
	void Moments();
	void Say(const FString& Text) const;
	bool Translate(const FString& Old, const FVector& At, float Volume, float Pitch);
	const ADBMonster* Nearest(const FVector& At, double Reach) const;

	UPROPERTY() TObjectPtr<ADBGameMode> Game;
	UPROPERTY() TObjectPtr<USoundAttenuation> Close;
	UPROPERTY() TObjectPtr<USoundAttenuation> Distant;
	TSharedPtr<FStreamableHandle> Loaded;
	TMap<FString, FBed> Beds;
	TMap<FString, int32> Last;
	FPlace Place;

	struct FVoice { uint8 State = 0; float Quiet = 0.f; };
	TMap<TWeakObjectPtr<const ADBMonster>, FVoice> Voices;
	float Lurk = 1.e6f;   // cm to the nearest creature that has not begun to fight
	float Hush = 0.f;     // 1 when the insects and wind have stopped
	double Clock = 0.;

	FString Track;
	float TrackLeft = 0.f, Rest = 3.f;
	TWeakObjectPtr<UAudioComponent> Score;
	float NextLook = 0.f, NextFright = 25.f, NextNear = 70.f, NextDaily = 4.f, NextThunder = 20.f, FlashWas = 0.f, NextTell = 6.f, NextAlarm = 0.f;
	int32 LastFright = -1, Hammer = 0;
	float HammerIn = 0.f;
	FVector Anvil = FVector::ZeroVector;
	TWeakObjectPtr<UAudioComponent> Follower;

	FVector Before = FVector::ZeroVector;
	float Stride = 0.f, Speed = 0.f;
	uint8 HeroWas = 0;
	int32 LevelWas = 0, KillsWas = 0, ShieldWas = 0, ImpactWas = 0;
	bool bNightWas = false, bFightWas = false, bStarted = false, bLog = false;
	TSet<FString> Visited;
};
