#pragma once

#include "Encounters/DBSave.h"

namespace DBSurvey
{
	// Stable journal bits are independent of the animal mesh / breed order.
	enum : uint8 { Deer=1, Hare=2, Squirrel=4, Coyote=8 };
	inline constexpr int Goal=3;
	inline constexpr int Reward=9;
	inline constexpr double Range=3800.;
	inline constexpr const TCHAR* Names[]={TEXT("deer"),TEXT("hare"),TEXT("squirrel"),TEXT("coyote")};

	inline int Count(const FDBHeroRecord& Bag)
	{
		return FPlatformMath::CountBits(uint32(Bag.SurveyKinds & 15u));
	}

	inline bool Complete(const FDBHeroRecord& Bag)
	{
		return Count(Bag)>=Goal;
	}
}
