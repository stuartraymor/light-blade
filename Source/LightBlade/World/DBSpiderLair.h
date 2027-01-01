#pragma once

#include "CoreMinimal.h"

/** The spiders' cave at the stop "Spider Cave", after Spiders and Centipedes. Local metres run into the cave (Deep)
 *  and to the right of it (Wide), from the stop. The land is level from 25 m in to 60 m. */
namespace DBSpiderLair
{
	inline constexpr double X = 114063., Y = 288565., Yaw = 30.;
	inline constexpr double Cosine = .8660254037844387, Sine = .5;
	inline FVector2D Spot(double Deep, double Wide) { return FVector2D(X + 100. * (Deep * Cosine - Wide * Sine), Y + 100. * (Deep * Sine + Wide * Cosine)); }
	/** Back from a place in the world to metres (Deep, Wide). */
	inline FVector2D Inside(double PX, double PY) { return FVector2D(((PX - X) * Cosine + (PY - Y) * Sine) * .01, ((PY - Y) * Cosine - (PX - X) * Sine) * .01); }
	/** How much of the sky is gone: a gloomy clearing round the mouth, and night under the rock at any hour. */
	inline double Shade(const FVector& P)
	{
		const FVector2D At = Inside(P.X, P.Y);
		if (FMath::Abs(At.X - 40.) > 64. || FMath::Abs(At.Y) > 64.) return 0.;
		const double Glade = .72 * (1. - FMath::SmoothStep(26., 62., FVector2D::Distance(At, FVector2D(36., 0.))));
		const double Cave = .98 * (1. - FMath::SmoothStep(.72, 1.25, FVector2D((At.X - 43.) / 17., At.Y / 13.).Size()));
		return FMath::Max(Glade, Cave);
	}
	/** Ground that older scatter, field plants and plain trees leave free. */
	inline bool Cleared(const FVector& P)
	{
		const FVector2D At = Inside(P.X, P.Y);
		return FVector2D((At.X - 40.) / 46., At.Y / 42.).SizeSquared() < 1.;
	}

	struct FBrood { FName Kind; float Deep, Wide, Faces; };
	/** The queen's household. The order is saved with the game: keep it. */
	inline const TArray<FBrood>& Brood()
	{
		static const TArray<FBrood> All = {
			{ TEXT("spinner"), 28.5f, -3.6f, 190.f }, { TEXT("bark"), 22.3f, -5.4f, 200.f }, { TEXT("moss"), 17.6f, -6.2f, 215.f }, { TEXT("centipede"), 25.5f, 5.6f, 200.f },
			{ TEXT("grub"), 44.5f, -5.6f, 160.f }, { TEXT("moss"), 42.5f, 6.4f, 190.f }, { TEXT("bark"), 50.f, -3.8f, 175.f } };
		return All;
	}
}
