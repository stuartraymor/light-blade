#pragma once

#include "CoreMinimal.h"

/** The square of Hearthhaven rebuilt after 'Hearthhaven Training Square'. */
namespace DBHaven
{
	/** True once its pieces have been imported (build-haven.bat). Until then the old square stays. */
	bool Ready();
	/** True once the wide stair and the walled hill behind the hall are there too. */
	bool HasUpperTown();
}
