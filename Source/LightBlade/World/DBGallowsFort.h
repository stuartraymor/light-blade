#pragma once

#include "CoreMinimal.h"

/** Where the people of the gallows fort stand. Empty until the fort is built, and without its models. */
namespace DBGallowsFort
{
	constexpr int32 FortStop=28;
	struct FPost
	{
		FVector Place;      // on the ground, world centimetres
		float Yaw;
		FName Kind;         // guard, captain, shield, archer, reaver, axeman, cutthroat or hound
		bool bWalks;        // paces a short stretch instead of standing
	};
	const TArray<FPost>& Posts();
}
