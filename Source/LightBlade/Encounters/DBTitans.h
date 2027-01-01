#pragma once

#include "CoreMinimal.h"

class ADBWorld;
struct FDBMonsterRecord;

/** The three great ones, each in its own arena (World/DBTitanArenas.h). They use the saved groups after the bands. */
namespace DBTitans
{
	inline constexpr int32 FirstTitan = 44, Count = 3;
	inline bool IsLord(int32 Pack) { return Pack >= FirstTitan && Pack < FirstTitan + Count; }
	/** Adds the sleeping record of every great one that a save does not have yet. */
	void AddTitans(TArray<FDBMonsterRecord>& Records, int32 HeroLevel);
	inline constexpr int32 Hoard = 180;
}
