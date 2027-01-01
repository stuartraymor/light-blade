#pragma once

#include "CoreMinimal.h"

/** The three places of the great ones: the flooded cathedral, the temple in the snow and the ruined terrace.
 *  Every site was surveyed on the two-metre height raster and is level to a few centimetres. */
namespace DBTitanArenas
{
	enum : int32 { Cathedral, Temple, Terrace, Count };
	// Where the hero arrives, and the way ahead. Right, ahead and the bounds are metres from there.
	struct FSite { double X, Y, Yaw, Wide, Back, Front, LordRight, LordAhead; };
	inline constexpr FSite Sites[] = {
		{ -105505., -71153., 0., 20., -5., 66., 0., 27. },
		{ -322621., -208959., 90., 27., -24., 48., 0., 5. },
		{ 340387., 302629., 0., 24., -35., 42., 0., 9. } };
	inline FVector2D Ahead(int32 Site) { const double A = FMath::DegreesToRadians(Sites[Site].Yaw); return FVector2D(FMath::Cos(A), FMath::Sin(A)); }
	inline FVector2D Spot(int32 Site, double Right, double Front)
	{
		const FVector2D F = Ahead(Site);
		return FVector2D(Sites[Site].X, Sites[Site].Y) + F * (Front * 100.) + FVector2D(-F.Y, F.X) * (Right * 100.);
	}
	/** Metres to the right and ahead. */
	inline FVector2D Local(int32 Site, const FVector& P)
	{
		const FVector2D F = Ahead(Site), D(P.X - Sites[Site].X, P.Y - Sites[Site].Y);
		return FVector2D(D | FVector2D(-F.Y, F.X), D | F) * .01;
	}
	inline double Gap(const FVector& P)
	{
		double Best = 1.e12;
		for (const FSite& S : Sites) Best = FMath::Min(Best, FMath::Square(P.X - S.X) + FMath::Square(P.Y - S.Y));
		return FMath::Sqrt(Best);
	}
	/** Inside the bounds of a place, or within Margin metres of them. Meaningful only once the models exist. */
	inline bool Inside(int32 Site, const FVector& P, double Margin = 0.)
	{
		const FSite& S = Sites[Site];
		const FVector2D L = Local(Site, P);
		return FMath::Abs(L.X) < S.Wide + Margin && L.Y > S.Back - Margin && L.Y < S.Front + Margin;
	}
	inline bool Cleared(const FVector& P, double Margin = 2.)
	{
		for (int32 Site = 0; Site < Count; ++Site) if (Inside(Site, P, Margin)) return true;
		return false;
	}
}
