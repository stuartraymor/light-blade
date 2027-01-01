#pragma once
#include "Encounters/DBSave.h"

namespace DBMarket
{
	struct FItem
	{
		const TCHAR* Label;
		int32 FDBHeroRecord::* Count;
		int32 Limit;
	};

	// Keep the same Q/W/E/R order as the supply rows. The button and
	// final transaction read the same prices and carrying limits.
	inline constexpr FItem Goods[]={
		{TEXT("Healing"),&FDBHeroRecord::Draughts,5},
		{TEXT("Focus"),&FDBHeroRecord::ManaTonics,5},
		{TEXT("Stamina"),&FDBHeroRecord::StaminaTonics,5},
		{TEXT("Ward"),&FDBHeroRecord::Wards,3}
	};

	struct FOffer
	{
		int32 Slot;
		int32 Price;
		int32 FDBHeroRecord::* Payment = &FDBHeroRecord::Gold;

		FString CostLabel() const
		{
			if (Payment==&FDBHeroRecord::Gold) return FString::Printf(TEXT("%dg"),Price);
			if (Payment==&FDBHeroRecord::Silk) return FString::Printf(TEXT("%d spider silk"),Price);
			return Price==1 ? FString(TEXT("1 hunting material")) : FString::Printf(TEXT("%d hunting materials"),Price);
		}
	};
	inline constexpr FOffer Shop[]={{0,5},{1,4},{2,3},{3,8}};
	inline constexpr FOffer Remedies[]={{0,2,&FDBHeroRecord::Scales},{1,1,&FDBHeroRecord::Silk}};
	inline constexpr FOffer TrailGear[]={{2,1,&FDBHeroRecord::Scales},{3,2,&FDBHeroRecord::Silk}};

	// Each table has static lifetime. A click must still refer to the same
	// stall when it executes, even if a walking artisan has just moved away.
	struct FStall
	{
		const TCHAR* Name;
		TConstArrayView<FOffer> Offers;
		int32 WatchStop=INDEX_NONE;
		bool IsWorkshop() const { return Offers[0].Payment!=&FDBHeroRecord::Gold; }

		// The paid notice bit already persists through travel and resets at rest.
		bool PatrolRate(const FDBHeroRecord& Bag) const
		{
			return WatchStop>=0 && WatchStop<32 && (Bag.PaidBounties & (1u<<WatchStop))!=0;
		}
		FOffer Quote(const FDBHeroRecord& Bag,int32 Index) const
		{
			FOffer Offer=Offers[Index];
			if(Offer.Payment==&FDBHeroRecord::Gold && PatrolRate(Bag) && Offer.Price>1) --Offer.Price;
			return Offer;
		}
	};
	inline const FStall Caravan{TEXT("Road caravan"),Shop};
	inline const FStall Villagers[]={
		{TEXT("Mina"),Shop,0},{TEXT("Maret"),Shop},{TEXT("Hagen"),Shop},{TEXT("Nessa"),Shop,6},
		{TEXT("Yara"),Shop,7},{TEXT("Dain"),Shop},{TEXT("Alba"),Shop},{TEXT("Isa"),Shop,18},{TEXT("Una"),Shop},
		{TEXT("Elsbeth"),Remedies},{TEXT("Aven"),Remedies},{TEXT("Marin"),Remedies},
		{TEXT("Bram"),TrailGear},{TEXT("Lyra"),TrailGear},{TEXT("Sella"),TrailGear},
		{TEXT("Wren"),TrailGear},{TEXT("Fenn"),TrailGear},{TEXT("Petra"),TrailGear},{TEXT("Remy"),TrailGear}
	};
}
