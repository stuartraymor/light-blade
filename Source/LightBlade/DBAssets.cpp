#include "DBAssets.h"

#include "Engine/StaticMesh.h"
#include "Soundscape/DBSoundscape.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

UStaticMesh* DBAssets::Mesh(const FString& Name)
{
	// The optional distance copies retain the imported LOD0, pivot and materials.
	// Keep the originals accessible for visual comparisons and older checkouts.
	static const bool UseDistance = !FParse::Param(FCommandLine::Get(), TEXT("CinematicFrontier"))
		&& !FParse::Param(FCommandLine::Get(), TEXT("OriginalLandscapeMeshes"));
	static const TSet<FString> DistanceMeshes = {
		TEXT("boulder_01"), TEXT("rock_moss_set_01"), TEXT("rock_moss_set_02"),
		TEXT("oak0"), TEXT("oak1"), TEXT("oak2"), TEXT("fir0"), TEXT("fir1"), TEXT("fir2")
	};
	if (UseDistance && DistanceMeshes.Contains(Name))
	{
		if (auto* Reduced = Find<UStaticMesh>(TEXT("World/Distance/") + Name))
			if (Reduced->GetNumLODs() >= 3) return Reduced;
	}
	return Find<UStaticMesh>(TEXT("Models/") + Name);
}

UStaticMesh* DBAssets::Shape(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
}

UMaterialInterface* DBAssets::Material(const FString& Name)
{
	if (UMaterialInterface* Found = Find<UMaterialInterface>(TEXT("Materials/M_") + Name)) return Found;
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
}

void DBAssets::Play(const UObject* World, const FString& Sound, const FVector& At, float Volume, float Pitch)
{
	if (ADBSoundscape::Cue(World, Sound, At, Volume, Pitch)) return;
	if (USoundBase* Found = Find<USoundBase>(TEXT("Audio/") + Sound))
	{
		UGameplayStatics::PlaySoundAtLocation(World, Found, At, Volume, Pitch);
	}
}

DBPath::EZone DBPath::ZoneAt(float X)
{
	return X < GateX ? EZone::City : X < TrailX ? EZone::Farmland : X < ForestX ? EZone::Trail : EZone::Forest;
}

const TCHAR* DBPath::ZoneName(EZone Zone)
{
	switch (Zone)
	{
	case EZone::City: return TEXT("Hearthhaven");
	case EZone::Farmland: return TEXT("Sunfield Meadows");
	case EZone::Trail: return TEXT("Lanternwood Trail");
	default: return TEXT("Whisperfang Forest");
	}
}

float DBPath::CentreY(float X)
{
	const float Outside = FMath::Clamp(X / 4000.f, 0.f, 1.f); // straight through the gate
	return Outside * (900.f * FMath::Sin(X / 3300.f) + 500.f * FMath::Sin(X / 1500.f + 1.f));
}

float DBPath::HalfWidth(float X)
{
	switch (ZoneAt(X))
	{
	case EZone::City: return 1800.f;
	case EZone::Farmland: return X < 600.f ? 500.f : 3000.f;
	case EZone::Trail: return 1300.f;
	default: return 1800.f;
	}
}

float DBPath::Height(float X, float Y)
{
	if (X < 200.f) return 0.f;
	const float Side = FMath::Abs(Y - CentreY(X));
	const float Off = FMath::SmoothStep(180.f, 900.f, Side);
	const float Bumps = 35.f * FMath::Sin(X / 410.f + Y / 730.f) + 22.f * FMath::Sin(Y / 290.f - X / 520.f);
	const float Banks = FMath::Square(FMath::Max(0.f, Side - HalfWidth(X)) / 1000.f) * 90.f;
	return FMath::Clamp((X - 200.f) / 600.f, 0.f, 1.f) * (Off * Bumps + FMath::Min(Banks, 900.f));
}

FVector DBPath::OnGround(float X, float SideOffset)
{
	const float Y = CentreY(X) + SideOffset;
	return FVector(X, Y, Height(X, Y));
}

FVector DBPath::Clamp(const FVector& L)
{
	const float X = FMath::Clamp(L.X, YardX - 1500.f, EndX - 300.f);
	const float C = CentreY(X), W = HalfWidth(X);
	return FVector(X, FMath::Clamp(L.Y, C - W, C + W), L.Z);
}

TArray<FVector> DBPath::Lamps()
{
	TArray<FVector> Out;
	float Gap = 1400.f;
	int32 Side = 1;
	for (float X = 1500.f; X < ForestX - 200.f; X += Gap)
	{
		Out.Add(OnGround(X, 260.f * Side));
		Side = -Side;
		if (X > TrailX) Gap *= 1.16f;
	}
	return Out;
}
