#include "World/DBNightMarch.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "World/DBWorld.h"

// After Night March across the Meadow: a host of beasts and dead men comes down the slope beside the lantern road.
// Each is a light mesh whose walk is read from a picture in the material (M_march), so nearly two hundred cost about
// as much as three of the real ones. They fight only once the hero is close: see ADBGameMode::StepMarch.
namespace DBMarchParts
{
	constexpr int32 MoorStop = 27;
	// Beyond these a marcher wears the next lighter mesh. Centimetres.
	constexpr double Lighter[] = { 4200., 8500. };
	TAutoConsoleVariable<int32> MarchOn(TEXT("db.March"), 1, TEXT("0 hides the night march on Blackthorn Moor"));

	TAutoConsoleVariable<float> MarchRim(TEXT("db.March.Rim"), 1.f, TEXT("Pale edge of moonlight on the marching host"));
	TAutoConsoleVariable<float> MarchMoon(TEXT("db.March.Moon"), 1.f, TEXT("Soft moonlight in the hollow the host walks through"));
	// Where the clouds let some moon through: metres from the stop, candela.
	constexpr double Moonlit[][3] = { { 128., 42., 15. }, { 86., 33., 13. }, { 50., 27., 9. }, { 18., 25., 8. }, { -20., 33., 8. } };

	bool Wanted()
	{
		static const bool Plain = FParse::Param(FCommandLine::Get(), TEXT("PlainMoor")) || FParse::Param(FCommandLine::Get(), TEXT("FrontierTest"));
		return !Plain;
	}
}

void ADBWorld::UpdateNightMarch(const FVector& At, float DeltaSeconds)
{
	using namespace DBMarchParts;
	if (!bFrontier || !Stops.IsValidIndex(MoorStop) || !Wanted()) return;
	const FVector Moor = Stops[MoorStop].Position;
	const double Gap = FVector::Dist2D(At, Moor);
	if (!March.IsValid())
	{
		if (Gap > 60000.) return;
		March = MakeShared<FDBNightMarch>();
		FDBNightMarch& Fresh = *March;
		Fresh.Host = DBMarch::Muster();
		const int32 Count = int32(Fresh.Host.size());
		Fresh.Places.SetNum(Count);
		Fresh.Taken.Init(false, Count);
		int32 Of[DBMarch::KindCount] = {};
		for (const auto& One : Fresh.Host) Fresh.Slot.Add(Of[One.Who]++);
		int32 Found = 0;
		for (int32 Who = 0; Who < DBMarch::KindCount; ++Who) for (int32 Detail = 0; Detail < FDBNightMarch::Details; ++Detail)
		{
			const FString Name = FString(ANSI_TO_TCHAR(DBMarch::Gaits[Who].Name)) + (Detail ? FString::Printf(TEXT("_lod%d"), Detail) : FString());
			UStaticMesh* Mesh = DBAssets::Find<UStaticMesh>(TEXT("World/NightMarch/NightMarch/StaticMeshes/") + Name);
			if (!Mesh) continue;
			++Found;
			auto* Rank = NewObject<UInstancedStaticMeshComponent>(this);
			Rank->SetupAttachment(RootComponent);
			Rank->SetStaticMesh(Mesh);
			Rank->SetNumCustomDataFloats(FDBNightMarch::Notes);
			Rank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rank->SetCanEverAffectNavigation(false);
			Rank->SetCastShadow(Detail == 0 && bCinematicSky);
			Rank->SetBoundsScale(1.6f);
			Rank->SetVisibility(false);
			Rank->RegisterComponent();
			TArray<FTransform> Waiting;
			Waiting.Init(FTransform(FRotator::ZeroRotator, Moor - FVector(0., 0., 3000.), FVector(.001)), Of[Who]);
			Rank->AddInstances(Waiting, false, true);
			Fresh.Ranks[Who][Detail] = Rank;
		}
		Fresh.bReady = Found == DBMarch::KindCount * FDBNightMarch::Details;
		for (const auto& Gleam : Moonlit)
		{
			auto* Pool = NewObject<UPointLightComponent>(this);
			Pool->SetupAttachment(RootComponent);
			const double X = Moor.X + 100. * Gleam[0], Y = Moor.Y + 100. * Gleam[1];
			Pool->SetRelativeLocation(FVector(X, Y, Elevation(X, Y) + 1300.));
			Pool->SetIntensityUnits(ELightUnits::Candelas);
			Pool->SetIntensity(0.f);
			Pool->SetLightColor(FLinearColor(.50f, .70f, .95f));
			Pool->SetAttenuationRadius(4200.f);
			Pool->SetSourceRadius(150.f);
			Pool->SetSpecularScale(.6f);
			Pool->SetVolumetricScatteringIntensity(.35f);
			Pool->SetCastShadows(false);
			Pool->SetVisibility(false);
			Pool->RegisterComponent();
			Fresh.Pools.Add(Pool);
		}
		// What they walk round. The trunk circles know every tree, post and wall of the moor.
		for (const auto& Bucket : Trunks) for (const FObstacle& Trunk : Bucket.Value)
		{
			const double X = (Trunk.Centre.X - Moor.X) * .01, Y = (Trunk.Centre.Y - Moor.Y) * .01;
			if (X > -100. && X < 240. && Y > 8. && Y < 125. && Fresh.Stones.size() < 160) Fresh.Stones.push_back({ X, Y, double(Trunk.Radius) * .01 });
		}
		UE_LOG(LogTemp, Display, TEXT("Night march: %d walkers, %d of %d meshes, %d things to step round"), Count, Found, DBMarch::KindCount * FDBNightMarch::Details, int32(Fresh.Stones.size()));
	}
	FDBNightMarch& Now = *March;
	if (!Now.bReady) return;
	const bool Night = MarchOn.GetValueOnGameThread() && OpenAir.Night > .55f && Gap < 42000.;
	Now.Shown = FMath::Clamp(Now.Shown + DeltaSeconds * (Night ? .25f : -.25f), 0.f, 1.f);
	if (Now.Shown <= 0.f)
	{
		if (Now.bVisible) for (auto& Kind : Now.Ranks) for (auto& Rank : Kind) if (Rank.IsValid()) Rank->SetVisibility(false);
		if (Now.bVisible) for (auto& Pool : Now.Pools) if (Pool.IsValid()) Pool->SetVisibility(false);
		Now.bVisible = false;
		// A new night, a full host.
		for (bool& One : Now.Taken) One = false;
		return;
	}
	Now.Walked += FMath::Min(DeltaSeconds, .1f) * DBMarch::Pace;
	TArray<FTransform> Poses[DBMarch::KindCount][FDBNightMarch::Details];
	TArray<float> Notes[DBMarch::KindCount][FDBNightMarch::Details];
	const FTransform Away(FRotator::ZeroRotator, Moor - FVector(0., 0., 3000.), FVector(.001));
	for (int32 Who = 0; Who < DBMarch::KindCount; ++Who) for (int32 Detail = 0; Detail < FDBNightMarch::Details; ++Detail)
	{
		if (!Now.Ranks[Who][Detail].IsValid()) return;
		const int32 Count = Now.Ranks[Who][Detail]->GetInstanceCount();
		Poses[Who][Detail].Init(Away, Count);
		Notes[Who][Detail].Init(0.f, Count * FDBNightMarch::Notes);
	}
	for (int32 I = 0; I < Now.Places.Num(); ++I)
	{
		const DBMarch::FMarcher& One = Now.Host[I];
		const DBMarch::FPlace Spot = DBMarch::Where(One, Now.Walked, Now.Stones);
		Now.Places[I] = Spot;
		// Whoever fell is missing until the next night.
		if (Now.Taken[I]) continue;
		const FVector Foot(Moor.X + 100. * Spot.X, Moor.Y + 100. * Spot.Y, 0.);
		const double Level = Elevation(Foot.X, Foot.Y), Away2D = FVector2D::Distance(FVector2D(Foot), FVector2D(At));
		// One the hero could touch is a shape in the mist, and the mist closes over it.
		const double Visible = Spot.Fade * Now.Shown * FMath::SmoothStep(330., 720., Away2D);
		if (Visible <= .01) continue;
		const int32 Detail = Away2D < Lighter[0] ? 0 : Away2D < Lighter[1] ? 1 : 2;
		const double Turn = FMath::DegreesToRadians(Spot.Yaw);
		Poses[One.Who][Detail][Now.Slot[I]] = FTransform(FRotator(0., Spot.Yaw, 0.), FVector(Foot.X, Foot.Y, Level - 2.), FVector(One.Size));
		float* Note = &Notes[One.Who][Detail][Now.Slot[I] * FDBNightMarch::Notes];
		Note[0] = float(Spot.Cycle);
		Note[1] = float(Visible);
		Note[2] = float(FMath::Cos(Turn) * One.Size);
		Note[3] = float(FMath::Sin(Turn) * One.Size);
		Note[4] = MarchRim.GetValueOnGameThread();
	}
	for (int32 Who = 0; Who < DBMarch::KindCount; ++Who) for (int32 Detail = 0; Detail < FDBNightMarch::Details; ++Detail)
	{
		UInstancedStaticMeshComponent* Rank = Now.Ranks[Who][Detail].Get();
		const auto& Note = Notes[Who][Detail];
		for (int32 K = 0; K < Poses[Who][Detail].Num(); ++K) Rank->SetCustomData(K, MakeArrayView(&Note[K * FDBNightMarch::Notes], FDBNightMarch::Notes), false);
		Rank->BatchUpdateInstancesTransforms(0, Poses[Who][Detail], true, true, false);
		if (!Now.bVisible) Rank->SetVisibility(true);
	}
	for (int32 I = 0; I < Now.Pools.Num(); ++I) if (Now.Pools[I].IsValid())
	{
		Now.Pools[I]->SetVisibility(true);
		Now.Pools[I]->SetIntensity(float(Moonlit[I][2]) * Now.Shown * MarchMoon.GetValueOnGameThread());
	}
	Now.bVisible = true;
}

bool ADBWorld::NearestMarcher(int32 Who, const FVector& At, double Within, int32& Index, FVector& Stands, float& Yaw) const
{
	Index = INDEX_NONE;
	if (!March.IsValid() || !March->bVisible || March->Shown < .9f) return false;
	const FVector Moor = Stops[DBMarchParts::MoorStop].Position;
	double Best = Within;
	for (int32 I = 0; I < March->Places.Num(); ++I)
	{
		if (March->Taken[I] || March->Host[I].Who != Who || March->Places[I].Fade < .95) continue;
		const FVector Foot(Moor.X + 100. * March->Places[I].X, Moor.Y + 100. * March->Places[I].Y, 0.);
		const double Gap = FVector::Dist2D(Foot, At);
		if (Gap >= Best) continue;
		Best = Gap;
		Index = I;
		Stands = FVector(Foot.X, Foot.Y, Elevation(Foot.X, Foot.Y));
		Yaw = float(March->Places[I].Yaw);
	}
	return Index != INDEX_NONE;
}

void ADBWorld::TakeMarcher(int32 Index, bool bTaken)
{
	if (March.IsValid() && March->Taken.IsValidIndex(Index)) March->Taken[Index] = bTaken;
}
