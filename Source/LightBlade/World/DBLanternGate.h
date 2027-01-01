#pragma once

#include "CoreMinimal.h"

/** The palisaded hamlet on the Lantern road, after Reference Art "Lanternwood Palisade at Night".
 *  Everything is measured forward along the road and right of it, from the middle of the front gate. */
namespace DBLanternGate
{
	inline constexpr double X = 255960., Y = 103320., Heading = 86.;
	/** The travel stop on the road, looking at the gate from 38 m. */
	inline constexpr double StopAlong = -3800.;
	inline constexpr int32 GateStop = 29;
	FVector2D Spot(double Along, double Across);
	FVector2D Local(const FVector& P);
	/** Inside the stakes, or within Margin centimetres of them. */
	bool Inside(const FVector& P, double Margin = 0.);
	/** Ground that stays free of wild trees and boulders: the yard, the road and the roots of the great trees. */
	bool Cleared(const FVector& P);
}
