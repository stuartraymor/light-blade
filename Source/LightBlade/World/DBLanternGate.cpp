// The guarded gate on the Lantern road and the checkpoint at the Lanternwood Trail. After Reference Art
// "Lanternwood Palisade at Night", "Sunlit Lanternwood Checkpoint" and "Lanternwood Night Trail".
// Pieces, places and collision boxes come from tools/lantern_tables.py in handover/lantern-gate; the models
// from build-lantern.bat. Without the models the old checkpoint stays and no gate is built.
#include "World/DBLanternGate.h"
#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "DBAssets.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace DBLanternParts
{
	struct FLanternBox { double Centre[3], Half[3], Turn; };
	struct FLanternMark { TCHAR Kind; double At[3]; };
	struct FLanternPiece { const TCHAR* Name; int32 Box, Boxes, Mark, Marks; };
	struct FLanternLot { int32 Piece; double Along, Across, Turn, Scale, Lift; };
	struct FLanternHouse { const TCHAR* Name; double Along, Across, Turn; };
	struct FLanternPlant { const TCHAR* Name; double Along, Across, Turn, Scale, Trunk; };
	struct FViaductLot { int32 Piece; double X, Y, Turn, Height; };
#include "World/DBLanternPlan.inl"

	UStaticMesh* LanternModel(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/Lantern/%s/StaticMeshes/%s"), Name, Name));
	}
	uint8 Shade(double Value) { return uint8(FMath::RoundToInt(255. * FMath::Clamp(Value, 0., 1.))); }

	/** Centimetres outside the ring of stakes, negative within. */
	double RingGap(const FVector2D& P)
	{
		constexpr int32 Count = UE_ARRAY_COUNT(GateRing);
		double Best = 1.e12;
		bool bIn = false;
		for (int32 I = 0, J = Count - 1; I < Count; J = I++)
		{
			const FVector2D A(GateRing[J][0], GateRing[J][1]), B(GateRing[I][0], GateRing[I][1]), Run = B - A;
			const double T = FMath::Clamp(((P - A) | Run) / FMath::Max(1., Run.SizeSquared()), 0., 1.);
			Best = FMath::Min(Best, (P - A - Run * T).SizeSquared());
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < A.X + Run.X * (P.Y - A.Y) / (B.Y - A.Y)) bIn = !bIn;
		}
		return FMath::Sqrt(Best) * (bIn ? -1. : 1.);
	}
}

FVector2D DBLanternGate::Spot(double Along, double Across)
{
	static const double C = FMath::Cos(FMath::DegreesToRadians(Heading)), S = FMath::Sin(FMath::DegreesToRadians(Heading));
	return FVector2D(X + C * Along - S * Across, Y + S * Along + C * Across);
}

FVector2D DBLanternGate::Local(const FVector& P)
{
	static const double C = FMath::Cos(FMath::DegreesToRadians(Heading)), S = FMath::Sin(FMath::DegreesToRadians(Heading));
	return FVector2D((P.X - X) * C + (P.Y - Y) * S, (P.Y - Y) * C - (P.X - X) * S);
}

bool DBLanternGate::Inside(const FVector& P, double Margin)
{
	if (FMath::Abs(P.X - X) > 12000. || FMath::Abs(P.Y - Y) > 12000.) return false;
	return DBLanternParts::RingGap(Local(P)) < Margin;
}

bool DBLanternGate::Cleared(const FVector& P)
{
	// The feet of the viaducts at Ironridge.
	if (FMath::Abs(P.X + 230000.) < 12000. && FMath::Abs(P.Y + 152000.) < 9000.)
		for (const auto& Foot : DBLanternParts::ViaductFeet)
			if (FVector2D::DistSquared(FVector2D(P), FVector2D(Foot[0], Foot[1])) < FMath::Square(Foot[2])) return true;
	if (FMath::Abs(P.X - X) > 14000. || FMath::Abs(P.Y - Y) > 14000.) return false;
	const FVector2D At = Local(P);
	if (DBLanternParts::RingGap(At) < 560.) return true;
	if (At.X > -7000. && At.X < 9000. && FMath::Abs(At.Y) < 640.) return true;
	for (const auto& Plant : DBLanternParts::GatePlants)
		if (Plant.Trunk > 0. && FVector2D::DistSquared(At, FVector2D(Plant.Along, Plant.Across)) < FMath::Square(430. + Plant.Trunk)) return true;
	return false;
}

bool ADBWorld::HasLanternKit() const
{
	return DBLanternParts::LanternModel(TEXT("lantern_gate")) && DBLanternParts::LanternModel(TEXT("lantern_palisade_a")) && DBLanternParts::LanternModel(TEXT("lantern_cagelamp"));
}

/** Adds the travel stop before the woods are sown. */
void ADBWorld::SurveyLanternGate()
{
	if (!HasLanternKit())
	{
		UE_LOG(LogTemp, Warning, TEXT("Lanternwood Gate: models missing, run build-lantern.bat"));
		return;
	}
	if (!ensure(Stops.Num() == DBLanternGate::GateStop)) return;
	const FVector2D Foot = DBLanternGate::Spot(DBLanternGate::StopAlong, 0.);
	Stops.Add({TEXT("Lanternwood Gate"), FVector(Foot.X, Foot.Y, Elevation(Foot.X, Foot.Y)), float(DBLanternGate::Heading)});
}

/** One piece with its solid boxes, lanterns and fire. */
bool ADBWorld::LanternPiece(const FString& Name, const FTransform& Where)
{
	using namespace DBLanternParts;
	const FLanternPiece* Piece = nullptr;
	for (const FLanternPiece& Entry : LanternPieces) if (Name == Entry.Name) Piece = &Entry;
	UStaticMesh* Mesh = Piece ? LanternModel(Piece->Name) : nullptr;
	if (!Mesh) return false;
	auto& Batch = Batches.FindOrAdd(TEXT("Lantern/") + Name);
	if (!Batch)
	{
		Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batch->SetupAttachment(RootComponent);
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCastShadow(true);
		const double Size = Mesh->GetBounds().SphereRadius;
		const int32 Far = Name.StartsWith(TEXT("viaduct_")) ? 600000 : Size > 550. ? 78000 : Size > 260. ? 52000 : 20000;
		Batch->SetCullDistances(Far * 9 / 10, Far);
		Batch->RegisterComponent();
	}
	Batch->AddInstance(Where, true);
	const FVector Scale = Where.GetScale3D();
	for (int32 I = Piece->Box; I < Piece->Box + Piece->Boxes; ++I)
	{
		const FLanternBox& Box = LanternBoxes[I];
		const FTransform Frame(Where.GetRotation() * FRotator(0., Box.Turn, 0.).Quaternion(),
			Where.TransformPosition(FVector(Box.Centre[0], Box.Centre[1], Box.Centre[2])));
		const FVector Extent = FVector(Box.Half[0], Box.Half[1], Box.Half[2]) * Scale;
		auto* Wall = NewObject<UBoxComponent>(this);
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeTransform(Frame.GetRelativeTransform(GetActorTransform()));
		Wall->InitBoxExtent(Extent);
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Wall->SetGenerateOverlapEvents(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->RegisterComponent();
		// The gate jambs and the feet of the towers also free a hero whose save lies inside them.
		if (Box.Centre[2] - Box.Half[2] < 60. && Extent.Z > 150. && FMath::Min(Extent.X, Extent.Y) > 39.) GuildWings.Add(FHallWing{Frame, Extent});
	}
	for (int32 I = Piece->Mark; I < Piece->Mark + Piece->Marks; ++I)
	{
		const FLanternMark& Mark = LanternMarks[I];
		const FVector P = Where.TransformPosition(FVector(Mark.At[0], Mark.At[1], Mark.At[2]));
		if (Mark.Kind != TEXT('L')) FarSparks.Add(FVector4(P.X, P.Y, P.Z + (Mark.Kind == TEXT('F') ? 45. : 0.), Mark.Kind == TEXT('F') ? 1.5 : .6));
		if (Mark.Kind == TEXT('G')) continue;
		if (Mark.Kind == TEXT('F'))
		{
			const bool bHigh = Mark.At[2] > 300.;
			FHearth& Fire = Fires.Add_GetRef(FHearth{P, float((bHigh ? 1.25 : .78) * FMath::Lerp(1., Scale.Z, .5))});
			StreetLight(P + FVector(0., 0., bHigh ? 85. : 50.));
			auto* Glow = StreetLights.Last().Get();
			Glow->SetSourceRadius(22.f);
			Glow->ComponentTags.Add(TEXT("DBHearthPool"));
			if (bHigh) { Glow->SetAttenuationRadius(1700.f); Glow->MaxDrawDistance = 16000.f; }
			Fire.Light = Glow;
			continue;
		}
		StreetLight(P - FVector(0., 0., 30.));
		auto* Bulb = StreetLights.Last().Get();
		Bulb->SetSourceRadius(9.f);
		Bulb->SetSoftSourceRadius(24.f);
		Bulb->MaxDrawDistance = 12000.f;
		if (Name == TEXT("lantern_cagelamp"))
		{
			// A lamp of the road, with the same reach and the same safety as the plain posts.
			LampSpots.Add(Where.GetLocation());
			RoadLanterns.Add(StreetLights.Num() - 1);
			Bulb->SetLightColor(FLinearColor(1.f, .45f, .16f));
			Bulb->SetAttenuationRadius(885.f);
			Bulb->MaxDrawDistance = 8000.f;
		}
	}
	return true;
}

/** An iron lamp of the checkpoint in place of a plain post. False when it is not imported. */
bool ADBWorld::CageLamp(const FVector& Foot, double Turn)
{
	return LanternPiece(TEXT("lantern_cagelamp"), FTransform(FRotator(0., Turn, 0.), Foot));
}

/** The gate with its hamlet, and the guards' fence by the trail. After the woods and the houses of the towns. */
void ADBWorld::RaiseLanternGate()
{
	using namespace DBLanternParts;
	if (!HasLanternKit()) return;
	int32 Built = 0, Houses = 0, Plants = 0;
	for (const FStop& Site : Stops)
	{
		if (Site.Label != TEXT("Lanternwood Trail")) continue;
		const FRotator Facing(0., Site.Yaw, 0.);
		for (const FLanternLot& Lot : TrailLots)
		{
			FVector P = Site.Position + Facing.RotateVector(FVector(Lot.Along, Lot.Across, 0.));
			P.Z = Elevation(P.X, P.Y) + Lot.Lift;
			if (LanternPiece(LanternPieces[Lot.Piece].Name, FTransform(FRotator(0., Site.Yaw + Lot.Turn, 0.), P, FVector(Lot.Scale)))) ++Built;
		}
	}
	if (!Stops.IsValidIndex(DBLanternGate::GateStop)) return;
	constexpr double Yaw = DBLanternGate::Heading;
	auto Foot = [&](double Along, double Across, double Lift = 0.)
	{
		const FVector2D At = DBLanternGate::Spot(Along, Across);
		return FVector(At.X, At.Y, Elevation(At.X, At.Y) + Lift);
	};
	for (const FLanternLot& Lot : GateLots)
		if (LanternPiece(LanternPieces[Lot.Piece].Name, FTransform(FRotator(0., Yaw + Lot.Turn, 0.), Foot(Lot.Along, Lot.Across, Lot.Lift), FVector(Lot.Scale)))) ++Built;

	// The towns' own houses, doorstep on the higher end of the front.
	for (const FLanternHouse& House : GateHouses)
	{
		const int32 Index = TownPieceIndex(House.Name);
		if (Index == INDEX_NONE) continue;
		const double A = FMath::DegreesToRadians(House.Turn);
		FVector Step = Foot(House.Along, House.Across);
		if (!FString(House.Name).StartsWith(TEXT("yard_")))
			for (double Side : {-300., 300.}) Step.Z = FMath::Max(Step.Z, Foot(House.Along + Side * FMath::Cos(A), House.Across + Side * FMath::Sin(A)).Z);
		if (TownBuilding(Index, FTransform(FRotator(0., Yaw + House.Turn, 0.), Step))) ++Houses;
	}

	// Old mossy trees frame the gate; ferns and roots fill the verges.
	TMap<FString, TArray<FTransform>> Sown;
	TMap<FString, double> Roots;
	for (const FLanternPlant& Plant : GatePlants)
	{
		const FVector P = Foot(Plant.Along, Plant.Across, Plant.Trunk > 0. ? -16. : -3.);
		Sown.FindOrAdd(Plant.Name).Emplace(FRotator(0., Yaw + Plant.Turn, 0.), P, FVector(Plant.Scale));
		Roots.FindOrAdd(Plant.Name) = Plant.Trunk;
		if (Plant.Trunk > 0.) AddTree(P, float(Plant.Trunk));
	}
	for (const auto& Bed : Sown)
	{
		FString Folder, Leaf;
		if (!Bed.Key.Split(TEXT("/"), &Folder, &Leaf)) continue;
		auto* Mesh = DBAssets::Find<UStaticMesh>(TEXT("World/Deepwood/") + Folder + TEXT("/StaticMeshes/") + Leaf);
		if (!Mesh) continue;
		const bool bTree = Roots[Bed.Key] > 0.;
		auto* Stand = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Stand->SetupAttachment(RootComponent);
		Stand->SetStaticMesh(Mesh);
		Stand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Stand->SetCanEverAffectNavigation(false);
		Stand->SetCastShadow(bTree);
		const int32 Far = bTree ? 110000 : 7500;
		Stand->SetCullDistances(Far * 9 / 10, Far);
		Stand->RegisterComponent();
		Stand->AddInstances(Bed.Value, false, true);
		Plants += Bed.Value.Num();
	}
	for (const auto& Lamp : GateLamps) Waylamp(Foot(Lamp[0], Lamp[1], -6.), Yaw + (Lamp[1] > 0. ? -90. : 90.), true);

	// Keep meadow plants out of the yard. The boxes of the farms turn with the world, so lay several small ones.
	for (double Along = 500.; Along < 5600.; Along += 500.) for (double Across = -3000.; Across <= 2900.; Across += 500.)
	{
		const FVector P = Foot(Along, Across);
		if (DBLanternGate::Inside(P, -350.)) FarmClearings.Emplace(P - FVector(270., 270., 1.e6), P + FVector(270., 270., 1.e6));
	}

	// Trodden earth: bare along the road and between the doors, grass left under the stakes.
	if (auto* Earth = DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart")))
	{
		const FVector Origin = Foot(2900., 0.);
		auto* Yard = NewObject<UProceduralMeshComponent>(this);
		Yard->SetupAttachment(RootComponent);
		Yard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Yard->SetCastShadow(false);
		Yard->SetCullDistance(15500.f);
		Yard->RegisterComponent();
		Yard->SetWorldLocation(Origin);
		constexpr double Step = 52., Low = -250., High = 6000., Wide = 3350.;
		const int32 NX = FMath::CeilToInt((High - Low) / Step), NY = FMath::CeilToInt(2. * Wide / Step);
		TArray<FVector> Points, Normals;
		TArray<FVector2D> UV;
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		TArray<uint8> Laid;
		for (int32 I = 0; I <= NX; ++I) for (int32 J = 0; J <= NY; ++J)
		{
			const FVector2D Here(Low + I * Step, -Wide + J * Step), At = DBLanternGate::Spot(Here.X, Here.Y);
			const double Grit = FMath::PerlinNoise2D(At * .037), Patch = FMath::PerlinNoise2D(At * .006), Drift = FMath::PerlinNoise2D(At * .0027);
			const double Edge = 1. - FMath::SmoothStep(-620., -160., RingGap(Here) + 240. * Drift);
			double Path = .30 * (1. - FMath::SmoothStep(1400., 2600., FMath::Abs(Here.Y))) + .25 * FMath::Max(0., Drift);
			Path = FMath::Max(Path, 1. - FMath::SmoothStep(260., 640., FMath::Abs(Here.Y) + 130. * Patch));
			Path = FMath::Max(Path, 1. - FMath::SmoothStep(420., 980., FVector2D::Distance(Here, FVector2D(2700., 100.)) + 220. * Patch));
			for (const FLanternHouse& House : GateHouses)
			{
				const double Reach = FVector2D::Distance(Here, FVector2D(House.Along, House.Across));
				Path = FMath::Max(Path, .92 * (1. - FMath::SmoothStep(170., 430., Reach + 110. * Patch)));
			}
			const double Wear = Path * Edge;
			Points.Add(FVector(At.X, At.Y, Elevation(At.X, At.Y) + 1.2 + .9 * Grit) - Origin);
			Normals.Add(FVector(Elevation(At.X - 60., At.Y) - Elevation(At.X + 60., At.Y), Elevation(At.X, At.Y - 60.) - Elevation(At.X, At.Y + 60.), 120.).GetSafeNormal());
			Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
			UV.Add(Here / 273.);
			// M_Cart: damp soil, grassy shoulder, loose stones, coverage.
			Colours.Add(FColor(Shade(.34 + .42 * Patch + .14 * Grit), Shade(1.1 - 1.4 * Wear), Shade(.10 + .5 * Grit), Shade(1.3 * Wear * (.62 + .16 * Grit))));
			Laid.Add(Wear > .02);
		}
		for (int32 I = 0; I < NX; ++I) for (int32 J = 0; J < NY; ++J)
		{
			const int32 A = I * (NY + 1) + J, B = A + NY + 1;
			if (Laid[A] + Laid[A + 1] + Laid[B] + Laid[B + 1]) Faces.Append({A, A + 1, B, B, A + 1, B + 1});
		}
		Yard->CreateMeshSection(0, Points, Faces, Normals, UV, Colours, Tangents, false);
		Yard->SetMaterial(0, Earth);
	}
	UE_LOG(LogTemp, Display, TEXT("Lanternwood Gate: %d pieces, %d of %d houses, %d plants"), Built, Houses, int32(UE_ARRAY_COUNT(GateHouses)), Plants);
}

/** The tall viaducts of Ironridge, after Reference Art "Moonlit Mountain Citadel": one over the gorge to the town
 *  wall, one from the keep to the northern cliff. They carry no road for the hero. */
void ADBWorld::RaiseViaducts()
{
	using namespace DBLanternParts;
	int32 Built = 0;
	for (const FStop& Site : Stops)
	{
		if (Site.Label != TEXT("Ironridge") || !HasTownPlan(Site.Label)) continue;
		for (const FViaductLot& Lot : ViaductLots)
		{
			const FVector P = Site.Position + FRotator(0., Site.Yaw, 0.).RotateVector(FVector(Lot.X, Lot.Y, Lot.Height) * 100.);
			if (LanternPiece(LanternPieces[Lot.Piece].Name, FTransform(FRotator(0., Site.Yaw + Lot.Turn, 0.), P))) ++Built;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ironridge viaducts: %d of %d pieces"), Built, int32(UE_ARRAY_COUNT(ViaductLots)));
}
