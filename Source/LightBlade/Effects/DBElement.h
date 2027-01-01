#pragma once
#include "CoreMinimal.h"

// A shared attunement for the blade and offensive casts. Restorative and
// protective actions never use these modifiers.
enum class EDBElement : uint8 { Arcane, Lightning, Fire, Water, Ice };

struct FDBElementProfile
{
	const TCHAR* Name;
	FColor Edge, Body, Spark;
	float Damage, Posture;
};

inline const FDBElementProfile& DBElementProfile(EDBElement Element)
{
	static const FDBElementProfile Profiles[] = {
		{TEXT("Arcane"),    {39,183,255},{138,42,255},{255,190,89},1.f,1.f},
		{TEXT("Lightning"), {136,220,255},{66,58,255},{228,255,255},.97f,1.15f},
		{TEXT("Fire"),      {255,161,10},{249,34,4},{255,221,86},1.10f,.75f},
		{TEXT("Water"),     {36,209,255},{4,78,238},{173,249,255},.99f,1.08f},
		{TEXT("Ice"),       {121,239,255},{29,133,248},{221,255,255},.9f,1.35f}
	};
	return Profiles[static_cast<uint8>(Element)];
}
