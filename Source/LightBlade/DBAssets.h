#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectGlobals.h"

class USoundBase;
class UStaticMesh;
class UMaterialInterface;

/** Imported assets live at fixed paths that Tools/import_assets.py creates. Missing ones fall back to simple shapes. */
namespace DBAssets
{
	template <typename T>
	T* Find(const FString& Path)
	{
		const FString Name = FPaths::GetCleanFilename(Path);
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/LightBlade/%s.%s"), *Path, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMesh* Mesh(const FString& Name);
	UStaticMesh* Shape(const TCHAR* Name); // Cube, Sphere, Cylinder or Cone
	UMaterialInterface* Material(const FString& Name);
	void Play(const UObject* World, const FString& Sound, const FVector& At, float Volume = 1.f, float Pitch = 1.f);
}

/** The layout of the first path. X runs from the gate to the end of the forest. Centimetres. */
namespace DBPath
{
	constexpr float GateX = 0.f, TrailX = 8000.f, ForestX = 25000.f, EndX = 40000.f;
	constexpr float YardX = -3000.f;

	enum class EZone : uint8 { City, Farmland, Trail, Forest };

	EZone ZoneAt(float X);
	const TCHAR* ZoneName(EZone Zone);
	float CentreY(float X);
	float HalfWidth(float X);
	float Height(float X, float Y);
	FVector OnGround(float X, float SideOffset);
	FVector Clamp(const FVector& Location);
	/** Lamp positions. The spacing widens toward the trees. */
	TArray<FVector> Lamps();
}
