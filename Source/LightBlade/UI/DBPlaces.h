#pragma once

#include "UI/DBUiAtlas.h"

/** How each travel stop appears on the map. The order follows ADBWorld::Stops. */
struct FDBPlace
{
	const TCHAR* Type;
	const FDBPiece* Mark;
	bool bTown;
	bool bLair;
	/** Height of the painted town, so its marker stands above the roofs. */
	double Rise;
};

namespace DBPlaces
{
	/** Pictures of the stops come first in places.jpg, in the same order, then these. */
	enum : int32 { PictureHero = 28, PictureHearth = 29 };
	/** Stops added after the picture sheet was painted borrow one: the gallows fort the moor's, the forest gate the checkpoint's, others the ruins. */
	inline int32 Picture(int32 Stop) { return Stop < PictureHero ? Stop : Stop == 28 ? 27 : Stop == 29 ? 2 : 12; }

	inline const FDBPlace& Get(int32 Stop)
	{
		using namespace DBArt;
		static const FDBPlace All[] = {
			{ TEXT("HEARTH CITY"), &GlyphFire, true, false, 62. },
			{ TEXT("FARMLAND"), &GlyphWheat, false, false, 0. },
			{ TEXT("FOREST CHECKPOINT"), &GlyphLantern, false, false, 0. },
			{ TEXT("RIVER CITY"), &GlyphCity, true, false, 76. },
			{ TEXT("MOUNTAIN CITY"), &GlyphCity, true, false, 62. },
			{ TEXT("MOUNTAIN PASS"), &GlyphTower, false, false, 0. },
			{ TEXT("FARMING TOWN"), &GlyphHouse, true, false, 48. },
			{ TEXT("FEN VILLAGE"), &GlyphHouse, true, false, 44. },
			{ TEXT("HARBOUR TOWN"), &GlyphAnchor, true, false, 44. },
			{ TEXT("TRAIL BEACON"), &GlyphLantern, false, false, 0. },
			{ TEXT("WATCHTOWER"), &GlyphTower, false, false, 0. },
			{ TEXT("ANCIENT CIRCLE"), &GlyphStar, false, false, 0. },
			{ TEXT("RUINS"), &GlyphRuin, false, false, 0. },
			{ TEXT("SORCERER'S KEEP"), &GlyphCrystal, false, false, 0. },
			{ TEXT("CAVE"), &GlyphCave, false, false, 0. },
			{ TEXT("SHRINE"), &GlyphShrine, false, false, 0. },
			{ TEXT("DROWNED RUIN"), &GlyphRuin, false, false, 0. },
			{ TEXT("FARMSTEADS"), &GlyphHouse, false, false, 0. },
			{ TEXT("WINTER VILLAGE"), &GlyphHouse, false, false, 0. },
			{ TEXT("RIVER QUAY"), &GlyphAnchor, false, false, 0. },
			{ TEXT("RUINED COURT"), &GlyphSkull, false, false, 0. },
			{ TEXT("DARK FOREST"), &GlyphTree, false, false, 0. },
			{ TEXT("OVERLOOK"), &GlyphWing, false, false, 0. },
			{ TEXT("BURIAL WOOD"), &GlyphGrave, false, false, 0. },
			{ TEXT("CROSSROADS"), &GlyphGrave, false, false, 0. },
			{ TEXT("RUINS"), &GlyphRuin, false, false, 0. },
			{ TEXT("MONSTER STRONGHOLD"), &GlyphSkull, false, true, 0. },
			{ TEXT("MONSTER STRONGHOLD"), &GlyphSkull, false, true, 0. },
			{ TEXT("GALLOWS HILL"), &GlyphSkull, false, true, 0. },
			{ TEXT("FOREST GATE"), &GlyphLantern, false, false, 0. },
			{ TEXT("FOREST RUINS"), &GlyphRuin, false, false, 0. },
		};
		static const FDBPlace Other = { TEXT("OUTPOST"), &GlyphLantern, false, false, 0. };
		return Stop >= 0 && Stop < UE_ARRAY_COUNT(All) ? All[Stop] : Other;
	}
}
