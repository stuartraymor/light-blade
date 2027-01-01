#pragma once

#include "CoreMinimal.h"
#include "Core/CombatCore.h"

class ADBWorld;
struct FDBMonsterRecord;

/** Bands of people: robbers beside the roads and in the woods, lone duellists, the bandit camp and the gallows fort.
 *  They use the saved groups of the wandering packs, numbered from FirstBand. */
namespace DBOutlaws
{
	inline constexpr int32 FirstBand = 33;
	/** The queen's brood in the spider lair, and those who step out of the night march on the moor. */
	inline constexpr int32 DenBand = 42, MarchBand = 43;
	// The groups after the bands belong to the great ones, see DBTitans.h.
	inline bool IsBand(int32 Pack) { return Pack >= FirstBand && Pack < 44; }
	/** Adds the sleeping records of every band that a save does not have yet. */
	void AddBands(const ADBWorld& Land, TArray<FDBMonsterRecord>& Records, int32 HeroLevel);
	/** The camp and the fort: many men in one place. They are roused one after the other, not all at once. */
	bool Garrison(int32 Pack);
	/** A fight between two people. Nobody else joins. */
	bool Duel(int32 Pack);
	float HealthShare(int32 Pack);
	/** Keeps its post instead of walking a beat. */
	bool Stands(int32 Pack, int64 Seed);
	/** What the first of them calls out. */
	FString Challenge(dblade::Species Kind, int32 Pack, int32 Dice);
	/** Coins in the purse of a beaten enemy. */
	int32 Purse(dblade::Species Kind, int32 Level, int64 Seed);
}
