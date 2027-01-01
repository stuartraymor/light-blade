// The arenas of the three great ones, after Dragon in the Flooded Cathedral, Winged Demon at the Snowy Temple and
// Horned Demon on the Ruined Terrace. DBTitanPlan.inl is written by tools/arena_tables.py and says where each piece
// stands. Start with -PlainArenas to see the land without them.

#include "World/DBTitanArenas.h"

#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/DBFrontierLayout.h"
#include "World/DBWorld.h"

namespace DBArenaParts
{
	TAutoConsoleVariable<float> ArenaLamps(TEXT("db.Arena.Lamps"), 1.f, TEXT("Strength of the lights in the boss arenas."));
	TAutoConsoleVariable<float> ArenaShaft(TEXT("db.Arena.Shaft"), 1.f, TEXT("Strength of the cold shaft in the flooded cathedral."));
	TAutoConsoleVariable<float> ArenaEye(TEXT("db.Arena.Eye"), .9f, TEXT("How far the eye opens by day under the cathedral's vault, in stops."));
	TAutoConsoleVariable<float> ArenaMoods(TEXT("db.Arena.Mood"), 1.f, TEXT("How far the three places go over to their own foul light by day."));
	TAutoConsoleVariable<float> ArenaRoofShade(TEXT("db.Arena.Roof"), .82f, TEXT("Share of the sky's light that the cathedral's vault holds off by day."));

	struct FArenaLot { int32 Piece; double Right, Front, Turn, Lift, Scale; };
	struct FArenaWall { double Right, Front, Up, HalfX, HalfY, HalfZ, Turn; };
	struct FArenaRound { double Right, Front, Radius, Height; };
#include "World/DBTitanPlan.inl"

	UStaticMesh* ArenaModel(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/Arenas/%s/StaticMeshes/%s"), Name, Name));
	}
	// Warm, cold, violet: what the candles, the sky and the coloured glass send into the room.
	const FLinearColor Flame(1.f, .47f, .15f), Cold(.60f, .82f, 1.f), Glass(.50f, .46f, 1.f), Ember(1.f, .22f, .05f), Storm(.50f, .80f, 1.f);
}

bool ADBWorld::HasArenas() const
{
	using namespace DBArenaParts;
	if (ArenasKnown < 0)
		ArenasKnown = bFrontier && !FParse::Param(FCommandLine::Get(), TEXT("PlainArenas")) && ArenaModel(TEXT("cath_pier")) && ArenaModel(TEXT("temple_pillar")) && ArenaModel(TEXT("terrace_rail")) ? 1 : 0;
	return ArenasKnown == 1;
}

bool ADBWorld::InArena(const FVector& P, double Margin) const { return DBTitanArenas::Cleared(P, Margin) && HasArenas(); }

// Before the woods are planted: no trees, boulders or meadow plants in the three places.
void ADBWorld::SurveyArenas()
{
	using namespace DBTitanArenas;
	if (!HasArenas()) return;
	for (int32 Site = 0; Site < Count; ++Site)
	{
		const FSite& S = Sites[Site];
		FBox Yard(ForceInit);
		for (double Right = -S.Wide - 2.; Right <= S.Wide + 2.; Right += 1.5) for (double Front = S.Back - 2.; Front <= S.Front + 2.; Front += 1.5)
		{
			const FVector2D P = Spot(Site, Right, Front);
			uint8& Mark = RoadMask[DBFrontier::Index(P.X, P.Y)];
			Mark = FMath::Max<uint8>(Mark, 16);
			Yard += FVector(P.X, P.Y, 0.);
		}
		FarmClearings.Emplace(Yard.Min - FVector(0., 0., 1.e6), Yard.Max + FVector(0., 0., 1.e6));
	}
}

// Still water over the floor of the nave, and in the basins beside the terrace.
void ADBWorld::ArenaPools(const TFunctionRef<void(const FVector&, const FVector&, const FVector&, const FVector&, double)>& Lay) const
{
	using namespace DBTitanArenas;
	if (!HasArenas()) return;
	auto Sheet = [&](int32 Site, double R0, double R1, double F0, double F1, double Up, double Depth)
	{
		constexpr double Step = 4.;
		for (double R = R0; R < R1 - .01; R += Step) for (double F = F0; F < F1 - .01; F += Step)
		{
			auto Corner = [&](double Right, double Front)
			{
				const FVector2D P = Spot(Site, FMath::Min(Right, R1), FMath::Min(Front, F1));
				return FVector(P.X, P.Y, Elevation(Sites[Site].X, Sites[Site].Y) + Up);
			};
			Lay(Corner(R, F), Corner(R + Step, F), Corner(R, F + Step), Corner(R + Step, F + Step), Depth);
		}
	};
	Sheet(Cathedral, -13.9, 13.9, .7, 43., 22., 190.);
	Sheet(Cathedral, -17.5, 17.5, 43., 62., 22., 190.);
	Sheet(Terrace, -24., -8.9, -30., 38., 3.5, 120.);
	Sheet(Terrace, 8.9, 24., -24., 38., 3.5, 120.);
}

void ADBWorld::RaiseArenas()
{
	using namespace DBArenaParts;
	using namespace DBTitanArenas;
	if (!HasArenas()) return;
	TArray<UHierarchicalInstancedStaticMeshComponent*> Kinds;
	Kinds.Init(nullptr, UE_ARRAY_COUNT(ArenaNames));
	int32 Built = 0, Missing = 0;
	for (int32 K = 0; K < Kinds.Num(); ++K)
	{
		auto* Mesh = ArenaModel(ArenaNames[K]);
		if (!Mesh) { ++Missing; UE_LOG(LogTemp, Warning, TEXT("Arenas: no model %s"), ArenaNames[K]); continue; }
		auto* Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batches.Add(FString(TEXT("Arena/")) + ArenaNames[K], Batch);
		Batch->SetupAttachment(RootComponent);
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		const bool Water = FCString::Strncmp(ArenaNames[K], TEXT("boss_fall"), 9) == 0;
		Batch->SetCastShadow(!Water);
		const double Size = Mesh->GetBounds().SphereRadius;
		const int32 Far = Size > 500. ? 60000 : Size > 250. ? 30000 : 15000;
		Batch->SetCullDistances(Far * 9 / 10, Far);
		Batch->RegisterComponent();
		Kinds[K] = Batch;
	}
	// The floors lie a finger above the soil, so the two never flicker through each other.
	constexpr double Bed = 3.;
	for (int32 Site = 0; Site < Count; ++Site)
	{
		const double Level = Elevation(Sites[Site].X, Sites[Site].Y) + Bed, Yaw = Sites[Site].Yaw;
		auto At = [&](double Right, double Front, double Up) { const FVector2D P = Spot(Site, Right, Front); return FVector(P.X, P.Y, Level + Up * 100.); };
		for (int32 I = FirstLot[Site]; I < FirstLot[Site + 1]; ++I)
		{
			const FArenaLot& Lot = ArenaLots[I];
			if (!Kinds[Lot.Piece]) continue;
			Kinds[Lot.Piece]->AddInstance(FTransform(FRotator(0., Yaw + Lot.Turn, 0.), At(Lot.Right, Lot.Front, Lot.Lift), FVector(Lot.Scale)), true);
			++Built;
		}
		for (int32 I = FirstWall[Site]; I < FirstWall[Site + 1]; ++I)
		{
			const FArenaWall& W = ArenaWalls[I];
			auto* Wall = NewObject<UBoxComponent>(this);
			Wall->SetupAttachment(RootComponent);
			Wall->SetRelativeTransform(FTransform(FRotator(0., Yaw + W.Turn, 0.), At(W.Right, W.Front, W.Up)).GetRelativeTransform(GetActorTransform()));
			Wall->InitBoxExtent(FVector(W.HalfX, W.HalfY, W.HalfZ) * 100.);
			Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
			Wall->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
			Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Wall->SetGenerateOverlapEvents(false);
			Wall->SetCanEverAffectNavigation(false);
			Wall->RegisterComponent();
		}
		for (int32 I = FirstRound[Site]; I < FirstRound[Site + 1]; ++I)
		{
			const FArenaRound& R = ArenaRounds[I];
			AddTree(At(R.Right, R.Front, 0.), float(R.Radius * 100.), float(R.Height * 100.));
		}
	}

	auto Dress = [&](ULocalLightComponent* Light, int32 Site, double Right, double Front, double Up, const FLinearColor& Colour, float Power, float Reach, bool Flickers)
	{
		const FVector2D P = Spot(Site, Right, Front);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(FVector(P.X, P.Y, Elevation(Sites[Site].X, Sites[Site].Y) + Up * 100.));
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetLightColor(Colour);
		Light->SetAttenuationRadius(Reach);
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		ArenaLights.Add(Light);
		ArenaPower.Add({ Site, Power, Flickers });
		ArenaLevel.Add(-1.f);
	};
	auto Glow = [&](int32 Site, double Right, double Front, double Up, const FLinearColor& Colour, float Lumens, float Reach, bool Flickers)
	{
		auto* Light = NewObject<UPointLightComponent>(this);
		Dress(Light, Site, Right, Front, Up, Colour, Lumens, Reach, Flickers);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetSourceRadius(Flickers ? 9.f : 90.f);
		Light->SetVolumetricScatteringIntensity(.5f);
		Light->RegisterComponent();
	};
	auto Beam = [&](int32 Site, double Right, double Front, double Up, double ToRight, double ToFront, double ToUp, const FLinearColor& Colour, float Candelas, float Cone, float Reach, float Air)
	{
		auto* Light = NewObject<USpotLightComponent>(this);
		Dress(Light, Site, Right, Front, Up, Colour, Candelas, Reach, false);
		const FVector2D From = Spot(Site, Right, Front), To = Spot(Site, ToRight, ToFront);
		Light->SetRelativeRotation(FVector(To.X - From.X, To.Y - From.Y, (ToUp - Up) * 100.).Rotation());
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetOuterConeAngle(Cone);
		Light->SetInnerConeAngle(Cone * .45f);
		Light->SetSourceRadius(120.f);
		Light->SetCastShadows(true);
		Light->SetVolumetricScatteringIntensity(Air);
		Light->ComponentTags.Add(TEXT("ArenaShaft"));
		Light->RegisterComponent();
	};
	// The cold light falls through the broken vault behind the dragon, so it stands black against it.
	Beam(Cathedral, 0., 55., 42., 0., 46., 0., Cold, 3400.f, 27.f, 6500.f, 3.2f);
	Glow(Cathedral, 0., 50., 15., Cold, 700.f, 3800.f, false);
	for (int32 I = FirstLot[Cathedral]; I < FirstLot[Cathedral + 1]; ++I)
	{
		const FArenaLot& Lot = ArenaLots[I];
		if (FCString::Stricmp(ArenaNames[Lot.Piece], TEXT("cath_candles")) == 0) Glow(Cathedral, Lot.Right * .90, Lot.Front, Lot.Lift + .75, Flame, 190.f, 1150.f, true);
	}
	// Coloured light from the aisle windows, and a little from the clerestory.
	const double Panes[][2] = { { -12., 4.3 }, { -12., 18.3 }, { -12., 32.3 }, { 12., 11.3 }, { 12., 25.3 } };
	for (const auto& Pane : Panes) Glow(Cathedral, Pane[0], Pane[1], 5., Glass, 150.f, 1000.f, false);
	for (double Front : { 11., 25. }) Glow(Cathedral, 0., Front, 15.5, Cold, 130.f, 1900.f, false);
	for (int32 I = FirstLot[Temple]; I < FirstLot[Temple + 1]; ++I)
	{
		const FArenaLot& Lot = ArenaLots[I];
		if (FCString::Stricmp(ArenaNames[Lot.Piece], TEXT("temple_lantern")) == 0) Glow(Temple, Lot.Right, Lot.Front, 1.75, Flame, 120.f, 900.f, true);
	}
	// The paper windows of the hall, and the fire under the cracked flags.
	Glow(Temple, -8.6, 15.8, 3.2, Flame, 320.f, 1700.f, true);
	for (const auto& Crack : { FVector2D(-4., 1.), FVector2D(5., 7.), FVector2D(1., -8.) }) Glow(Temple, Crack.X, Crack.Y, .35, Ember, 120.f, 760.f, true);
	// Distant sky over the pools of the terrace, and one cold light high behind each demon. It draws his edge and
	// lies on the wet stone towards the hero.
	Glow(Terrace, 0., 30., 9., Cold, 260.f, 3200.f, false);
	Beam(Terrace, 7., 40., 17., 0., 2., 0., Storm, 5200.f, 30.f, 6800.f, .8f);
	Beam(Temple, 9., 34., 19., 0., -4., 0., Storm, 4600.f, 30.f, 6800.f, .6f);

	// Old trees around the terrace, and bare ones in the snow.
	struct FStem { const TCHAR* Mesh; int32 Site; double Right, Front, Turn, Size; };
	const FStem Stems[] = {
		{ TEXT("GiantTrees/StaticMeshes/canopy0"), Terrace, -27., -22., 30., .8 }, { TEXT("GiantTrees/StaticMeshes/ancient0"), Terrace, -30., -4., 140., .9 },
		{ TEXT("GiantTrees/StaticMeshes/canopy2"), Terrace, -27.5, 14., 250., .85 }, { TEXT("GiantTrees/StaticMeshes/ancient2"), Terrace, -26.5, 32., 70., .9 },
		{ TEXT("GiantTrees/StaticMeshes/canopy2"), Terrace, 28., -14., 200., .8 }, { TEXT("GiantTrees/StaticMeshes/ancient2"), Terrace, 30., 5., 20., .95 },
		{ TEXT("GiantTrees/StaticMeshes/canopy0"), Terrace, 27.5, 23., 110., .85 }, { TEXT("GiantTrees/StaticMeshes/ancient0"), Terrace, 20., 45., 300., 1. },
		{ TEXT("GiantTrees/StaticMeshes/canopy0"), Terrace, 3., 48., 10., .95 }, { TEXT("GiantTrees/StaticMeshes/canopy2"), Terrace, -14., 46., 170., .9 },
		{ TEXT("HauntedTrees/StaticMeshes/deadtree0"), Temple, -23., -14., 40., .7 }, { TEXT("HauntedTrees/StaticMeshes/haunted0"), Temple, 24.5, -7., 160., .7 },
		{ TEXT("HauntedTrees/StaticMeshes/haunted2"), Temple, -25., 10., 280., .7 } };
	for (const FStem& Stem : Stems)
	{
		auto* Mesh = DBAssets::Find<UStaticMesh>(FString(TEXT("World/Deepwood/")) + Stem.Mesh);
		if (!Mesh) continue;
		auto& Batch = Batches.FindOrAdd(FString(TEXT("ArenaTree/")) + Stem.Mesh);
		if (!Batch)
		{
			Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Batch->SetupAttachment(RootComponent);
			Batch->SetStaticMesh(Mesh);
			Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Batch->SetCanEverAffectNavigation(false);
			Batch->SetCullDistances(36000, 42000);
			Batch->NumCustomDataFloats = 1;
			Batch->RegisterComponent();
		}
		const FVector2D P = Spot(Stem.Site, Stem.Right, Stem.Front);
		const FVector Foot(P.X, P.Y, Elevation(P.X, P.Y) - 8.);
		const int32 Index = Batch->AddInstance(FTransform(FRotator(0., Stem.Turn, 0.), Foot, FVector(Stem.Size)), true);
		Batch->SetCustomDataValue(Index, 0, .5f, true);
		AddTree(Foot, 85.f, 900.f);
	}

	// Wading in the nave, and two new places to travel to. The cathedral has its stop already.
	const double Pool = Elevation(Sites[Cathedral].X, Sites[Cathedral].Y) + 22.;
	const FVector2D Near = Spot(Cathedral, 0., .7), Far = Spot(Cathedral, 0., 62.);
	RiverReaches.Add({ FVector(Near.X, Near.Y, Pool), FVector(Far.X, Far.Y, Pool), FVector(0., 1390., 0.), FVector(0., 1390., 0.) });
	auto Visit = [&](const TCHAR* Label, int32 Site, double Right, double Front)
	{
		const FVector2D P = Spot(Site, Right, Front);
		Stops.Add({ Label, FVector(P.X, P.Y, Elevation(P.X, P.Y)), float(Sites[Site].Yaw) });
	};
	Visit(TEXT("Stormwing Temple"), Temple, 0., -23.);
	Visit(TEXT("Ruined Terrace"), Terrace, 0., -31.);
	UE_LOG(LogTemp, Display, TEXT("Arenas: %d of %d pieces, %d models missing, %d lights"), Built, int32(UE_ARRAY_COUNT(ArenaLots)), Missing, ArenaLights.Num());
}

// Every frame: how far the hero is under the vault, and how much of the storm over the other two places he feels.
void ADBWorld::UpdateArenas(const FVector& At, float DeltaSeconds)
{
	using namespace DBArenaParts;
	using namespace DBTitanArenas;
	if (!HasArenas()) return;
	const FVector2D Nave = Local(Cathedral, At);
	const float Roof = float((1. - FMath::SmoothStep(13., 16.5, FMath::Abs(Nave.X))) * FMath::SmoothStep(-2.5, 5., Nave.Y) * (1. - FMath::SmoothStep(60., 66., Nave.Y)));
	auto Near = [&](int32 Site, double Inner, double Outer) { return float(1. - FMath::SmoothStep(Inner, Outer, FVector2D::Distance(FVector2D(At), Spot(Site, 0., 10.)))); };
	const float Snowing = Near(Temple, 6500., 15000.), Raining = Near(Terrace, 6500., 15000.);
	const float Share = 1.f - FMath::Exp(-DeltaSeconds * 1.6f);
	ArenaRoof = FMath::Abs(Roof - ArenaRoof) < .003f ? Roof : FMath::Lerp(ArenaRoof, Roof, Share);
	ArenaGloom = FMath::Max(.30f * Near(Temple, 3200., 6500.), .52f * Near(Terrace, 3600., 7000.));
	ArenaStorm = FMath::Max(.62f * Snowing, .85f * Raining);
	const float Moods[] = { Near(Temple, 4200., 8500.), Near(Terrace, 4200., 8500.),
		float((1. - FMath::SmoothStep(17., 24., FMath::Abs(Nave.X))) * FMath::SmoothStep(-16., -6., Nave.Y) * (1. - FMath::SmoothStep(62., 72., Nave.Y))) };
	for (int32 K = 0; K < 3; ++K) ArenaMood[K] = FMath::Abs(Moods[K] - ArenaMood[K]) < .003f ? Moods[K] : FMath::Lerp(ArenaMood[K], Moods[K], Share);
	const float Mood = ArenaMood[0] + 2.f * ArenaMood[1] + 4.f * ArenaMood[2];
	if (FMath::Abs(Mood - ArenaMoodSet) > .02f || (Mood == 0.f && ArenaMoodSet != 0.f))
	{
		ArenaMoodSet = Mood;
		DimDome();
		LayDaylight(FMath::GridSnap(CanopyShade, 1.f / 64.f));
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float Dark = OpenAir.Dark(), Tuning = ArenaLamps.GetValueOnGameThread();
	for (int32 I = 0; I < ArenaLights.Num(); ++I)
	{
		const FArenaLamp& Lamp = ArenaPower[I];
		auto* Light = ArenaLights[I].Get();
		const bool Lit = FVector2D::DistSquared(FVector2D(At), Spot(Lamp.Site, 0., 15.)) < FMath::Square(13000.);
		if (Light->IsVisible() != Lit) { Light->SetVisibility(Lit); ArenaLevel[I] = -1.f; }
		if (!Lit) continue;
		const bool Shaft = Light->CastShadows;
		float Level = Lamp.Power * (Shaft ? ArenaShaft.GetValueOnGameThread() : Tuning);
		if (Lamp.Flickers) Level *= 1.f + .16f * FMath::PerlinNoise1D(float(Now * 7. + I * 13.7)) + .05f * FMath::Sin(float(Now * 23. + I * 2.1));
		// By day the sky behind the glass and the broken vault is brighter, and the eye is less open.
		else Level *= FMath::Lerp(2.6f, 1.f, Dark);
		if (FMath::Abs(Level - ArenaLevel[I]) > .012f * Lamp.Power) { ArenaLevel[I] = Level; Light->SetIntensity(Level); }
	}
}

// The clock sets the weather of the whole land. Over the temple and the terrace it is always foul.
void ADBWorld::StormArenas()
{
	if (ArenaStorm <= 0.f) return;
	Weather.Cloud = FMath::Max(Weather.Cloud, FMath::Lerp(Weather.Cloud, 1.f, FMath::Min(1.f, ArenaStorm * 1.2f)));
	Weather.Rain = FMath::Max(Weather.Rain, ArenaStorm);
	Weather.Mist = FMath::Max(Weather.Mist, .55f * ArenaStorm);
}

float ADBWorld::ArenaEyes() const { using namespace DBArenaParts; return ArenaRoof * ArenaEye.GetValueOnGameThread(); }
// The pictures show all three places in foul, cold light at any hour: dark cloud, little haze, and lamps and fires
// that stand out. Night is dark enough already, so most of this belongs to the day.
ADBWorld::FArenaAir ADBWorld::ArenaAir() const
{
	using namespace DBArenaParts;
	FArenaAir Air;
	const float Strong = ArenaMoods.GetValueOnGameThread(), Light = 1.f - OpenAir.Dark();
	const float Snowy = FMath::Clamp(ArenaMood[0] * Strong, 0.f, 1.f), Green = FMath::Clamp(ArenaMood[1] * Strong, 0.f, 1.f), Roofed = FMath::Clamp(ArenaMood[2] * Strong, 0.f, 1.f);
	Air.Share = FMath::Max3(Snowy, Green, .9f * Roofed) * Light;
	if (Air.Share <= 0.f) return Air;
	// Snow throws the daylight back up, see ColourAir. Under a storm it has none to throw.
	Air.Key = FMath::Lerp(1.f, .40f, Snowy * Light) * FMath::Lerp(1.f, .62f, Green * Light);
	Air.Fill = FMath::Lerp(1.f, .36f, Snowy * Light) * FMath::Lerp(1.f, .92f, Green * Light);
	Air.Thin = FMath::Lerp(1.f, .42f, Snowy * Light) * FMath::Lerp(1.f, .50f, Green * Light) * FMath::Lerp(1.f, .60f, Roofed * Light);
	Air.Dome = FMath::Lerp(1.f, .34f, Snowy * Light) * FMath::Lerp(1.f, .46f, Green * Light);
	Air.Eye = .16f * Green * Light;
	const float Sum = Snowy + Green + Roofed;
	Air.Haze = (FLinearColor(.050f, .066f, .088f) * Snowy + FLinearColor(.026f, .056f, .063f) * Green + FLinearColor(.030f, .042f, .054f) * Roofed) * (1.f / Sum);
	Air.Tone = (FLinearColor(.66f, .84f, 1.f) * Snowy + FLinearColor(.50f, .88f, .96f) * Green + FLinearColor(.62f, .82f, 1.f) * Roofed) * (1.f / Sum);
	return Air;
}

// The dome shines by itself, so the storm has to be painted on it.
void ADBWorld::DimDome()
{
	const float Dome = ArenaAir().Dome;
	if (SkyDome) SkyDome->SetVectorParameterValue(TEXT("Share"), FLinearColor(OpenAir.Day * Dome, OpenAir.Twilight * Dome, OpenAir.Night, 0.f));
}

float ADBWorld::ArenaVault() const { using namespace DBArenaParts; return FMath::Max(ArenaRoof, ArenaMood[2]) * FMath::Lerp(ArenaRoofShade.GetValueOnGameThread(), .5f, OpenAir.Dark()); }
