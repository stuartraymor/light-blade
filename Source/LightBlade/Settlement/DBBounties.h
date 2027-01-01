#pragma once

#include "Encounters/DBSave.h"

namespace DBBounties
{
	// One notice per stop. The stop ID also selects the paid bit for this
	// watch, independent of where a walking resident happens to be standing.
	struct FNotice
	{
		int32 Stop;
		const TCHAR* Contact;
		const TCHAR* Request;
		int32 Goal;
		int32 Gold;

		uint32 Flag() const { return 1u<<Stop; }
		int32 Progress(const FDBHeroRecord& Bag) const
		{
			return FMath::Clamp(Bag.Kills-Bag.BountyStartKills,0,Goal);
		}
	};

	inline constexpr FNotice Notices[]={
		{0,TEXT("Edric"),TEXT("I lost a sentry last night."),1,8},
		{6,TEXT("Cobb"),TEXT("The night herd needs a quiet field."),2,15},
		{7,TEXT("Bran"),TEXT("Our fen patrol is down to two scouts."),3,23},
		{18,TEXT("Nils"),TEXT("Keep the winter road open."),4,32}
	};
	static_assert([]{
		uint32 Seen=0;
		for (const auto& Job:Notices)
		{
			if (Job.Stop<0 || Job.Stop>=32 || (Seen&(1u<<Job.Stop)) || Job.Gold<1 || Job.Goal<1) return false;
			Seen|=1u<<Job.Stop;
		}
		return true;
	}());

	inline const FNotice* Active(const FDBHeroRecord& Bag)
	{
		for (const auto& Job:Notices)
			if (Job.Stop==Bag.BountyStop && !(Bag.PaidBounties&Job.Flag())) return &Job;
		return nullptr;
	}
}
