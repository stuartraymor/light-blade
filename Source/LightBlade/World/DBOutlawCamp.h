#pragma once

#include "CoreMinimal.h"

class ADBWorld;

/** The bandits' stockade in the wood beside the Lanternwood road, after Fortified Hunters Camp.
 *  Surveyed on the height, tree and road rasters: 88 cm of fall across the ring, road 50 m from the gate. */
namespace DBOutlawCamp
{
	inline constexpr double X = 252400., Y = 55200.;
	/** Where the cart track from the gate meets the road. */
	inline constexpr double RoadX = 248200., RoadY = 58000.;
	/** From the middle to the stakes. */
	inline constexpr double Ring = 1700.;
	/** The gate looks down the track. Along is measured towards it, Across to the right of that. */
	inline FVector2D Way() { return FVector2D(RoadX - X, RoadY - Y).GetSafeNormal(); }
	inline FVector2D Spot(double Along, double Across)
	{
		const FVector2D Front = Way();
		return FVector2D(X, Y) + Front * Along + FVector2D(-Front.Y, Front.X) * Across;
	}
	/** Centimetres to the track between the gate and the road. */
	inline double TrackGap(double PX, double PY)
	{
		const FVector2D Front = Way(), From = FVector2D(PX - X, PY - Y);
		const double Length = FVector2D(RoadX - X, RoadY - Y).Size();
		return (From - Front * FMath::Clamp(FVector2D::DotProduct(From, Front), 0., Length)).Size();
	}
	/** Inside the stakes, or within Margin of them. */
	inline bool Inside(const FVector& P, double Margin = 0.) { return FMath::Square(P.X - X) + FMath::Square(P.Y - Y) < FMath::Square(Ring + Margin); }
	/** Ground that has to stay free of trees and stones. */
	inline bool Cleared(const FVector& P) { return Inside(P, 750.) || (FMath::Abs(P.X - X) < 6000. && FMath::Abs(P.Y - Y) < 6000. && TrackGap(P.X, P.Y) < 330.); }

	/** 1 under the camp's own low sky, 0 a hundred metres away. */
	float Gloom(const FVector& P);

	struct FPost { FVector Place; float Yaw; FName Kind; bool bWalks; };
	/** Where the men of the camp stand. */
	TArray<FPost> Posts(const ADBWorld& Land);
}
