#pragma once

#include "CoreMinimal.h"

/** The look of open country at one moment. The forest shades these values, it never replaces them. */
struct FDBDaylight
{
	// Key light. The sun and the moon share one directional light.
	float Key = 0.f;
	FLinearColor KeyColour = FLinearColor::White;
	float Fill = 0.f;
	FLinearColor FillColour = FLinearColor::White;
	// Air.
	FLinearColor Haze = FLinearColor::Black, Glow = FLinearColor::Black;
	FLinearColor Aerial = FLinearColor::White, Ambient = FLinearColor::White;
	// Camera.
	float Exposure = 0.f, Saturation = 1.f;
	// How much of each sky is showing. The three always add up to one.
	float Day = 0.f, Twilight = 0.f, Night = 0.f;

	/** How far the settings that only have a day and a night value have moved towards night. */
	float Dark() const { return FMath::Clamp(Night + Twilight * .42f, 0.f, 1.f); }
};

/** What the sky is doing on top of the hour. All zero is the broken cloud of the reference pictures. */
struct FDBWeather
{
	float Cloud = 0.f; // -1 for open blue sky, 1 for a closed grey one
	float Rain = 0.f, Mist = 0.f;
};

namespace DBDaylight
{
	/** The same day always brings the same weather, so nothing but the day number is saved. */
	FDBWeather WeatherAt(int32 Day, float Hour);
	// Hours on the clock. The key light is dark when it changes hands at Dawn and Dusk.
	inline constexpr float Dawn = 5.4f, Dusk = 19.35f;
	// Lamps are lit a little before the sun has gone and put out after it is up.
	inline constexpr float LampsOut = 6.1f, LampsLit = 18.7f;
	// Where the clock stands after a rest, and where the measured test runs hold it.
	inline constexpr float Morning = 6.7f, Evening = 18.9f;
	inline constexpr float FixedDay = 10.5f, FixedNight = 23.f;
	// One hour on the clock takes two minutes, so a full day takes 48.
	inline constexpr float SecondsPerHour = 120.f;

	inline bool IsNight(float Hour) { return Hour < LampsOut || Hour >= LampsLit; }
	inline bool SunIsKey(float Hour) { return Hour >= Dawn && Hour < Dusk; }

	/** Forward direction of light that comes from the sun or the moon. Not clamped at the horizon. */
	FRotator SunAngle(float Hour);
	FRotator MoonAngle(float Hour);
	FDBDaylight At(float Hour);
}
