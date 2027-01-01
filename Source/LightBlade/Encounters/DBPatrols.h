#pragma once

#include "CoreMinimal.h"

class ADBWorld;
struct FDBMonsterRecord;

namespace DBPatrols
{
	// Save order: 21 original hunts, then two eleven-member road encounters.
	inline constexpr int32 First = 43;
	bool Enabled();
	void PlaceRoadHunt(const ADBWorld& Land, int32 Site, FDBMonsterRecord& Record,
		const FVector& HeroPosition, bool Night, int32 Outing);
	void Populate(const ADBWorld& Land, TArray<FDBMonsterRecord>& Records, const FVector& HeroPosition,
		int32 HeroLevel, bool Night, int32 Outing);
	// Reconstruct patrol membership from the saved home, even after a chase.
	FIntPoint Group(const ADBWorld& Land, const FVector& Home);

	// Wandering packs keep the country around the hero inhabited. Each has a
	// fixed place in the save, and sleeps as a dead record until it is needed.
	// The site only lends them a heading for their walks.
	inline constexpr int32 PackSite = 20, PackRank = 100;
	inline int32 PackOf(int32 Rank) { return Rank>=PackRank ? Rank-PackRank+1 : 0; }
	bool PacksEnabled();
	void AddPacks(TArray<FDBMonsterRecord>& Records, int32 HeroLevel);
	/** Share of a lone creature's health. The horrors of the late night keep nearly all of it. */
	float PackHealth(int32 Pack, bool Night);
	/** Room for one more here: away from towns, arrivals, lamps and the hero, and nothing in the way. */
	bool Fits(const ADBWorld& Land, const FVector& HeroPosition, const FVector& P, const FVector& Axis, const TArray<FDBMonsterRecord>& Records);
}
