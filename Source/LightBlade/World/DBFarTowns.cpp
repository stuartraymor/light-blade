// The towns seen from the roads and hills around them, after Reference Art "Moonlit City Approach" and
// "Moonlit Mountain Citadel". The real buildings fade out at 480 m; these simple ones, made from the same
// plans by far.py in handover/lantern-gate, take over before that and stay in view for six kilometres.
#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace DBFarTowns
{
	constexpr double RealEnd = 48000.; // where small town buildings stop being drawn
	constexpr int32 FarEnd = 600000;

	UStaticMesh* Model(const FString& Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/FarTowns/far_%s/StaticMeshes/far_%s"), *Name, *Name));
	}

	/** Lamps that lead down the north road towards Rivers Bend: place and the way the arm points to the road. */
	const double RoadLamps[][3] =
	{
		{-18598.,-56922.,160.},
		{-20781.,-61115.,-5.},
		{-20101.,-65746.,-180.},
		{-21042.,-70372.,3.},
		{-19774.,-74894.,-175.},
		{-20364.,-79573.,6.},
		{-18871.,-84030.,-173.},
		{-19295.,-88724.,8.},
		{-17686.,-93148.,-172.},
	};

	/** Height of the roof behind the battlements, for the towers that carry fire bowls. */
	double Platform(const FString& Name)
	{
		return Name == TEXT("river_tower") ? 1312. : Name == TEXT("ridge_tower") ? 1372. : 0.;
	}
}

void ADBWorld::RaiseFarTowns()
{
	using namespace DBFarTowns;
	struct FFarPlace { FVector Middle = FVector::ZeroVector; TArray<int32> Lots; };
	TArray<FFarPlace> Towns;

	// Buildings within 300 m of each other are one town.
	for (int32 I = 0; I < FarLots.Num(); ++I)
	{
		const FVector P = FarLots[I].Where.GetLocation();
		FFarPlace* Home = nullptr;
		for (FFarPlace& Town : Towns) if (FVector::DistSquared2D(Town.Middle, P) < FMath::Square(30000.)) { Home = &Town; break; }
		if (!Home) { Home = &Towns.AddDefaulted_GetRef(); Home->Middle = P; }
		Home->Lots.Add(I);
	}
	if (Towns.IsEmpty() || !Model(TEXT("spark")))
	{
		UE_LOG(LogTemp, Warning, TEXT("Far towns: models missing, run build-lantern.bat"));
		return;
	}

	// Fire bowls on every third tower, and two lamps beside each gate as seen from afar.
	int32 Bowls = 0;
	for (int32 I = 0; I < FarLots.Num(); ++I)
	{
		const FString Name = TownPieceName(FarLots[I].Piece);
		const FTransform Where = FarLots[I].Where;
		const double Roof = Platform(Name);
		if (Roof > 0. && I % 3 == 0 && LanternPiece(TEXT("lantern_brazier"), FTransform(Where.GetRotation(), Where.TransformPosition(FVector(0., 0., Roof))))) ++Bowls;
		if (Name.EndsWith(TEXT("_gate")))
			for (double Side : {-420., 420.})
			{
				const FVector P = Where.TransformPosition(FVector(Side, 430., 320.));
				FarSparks.Add(FVector4(P.X, P.Y, P.Z, .7));
			}
	}

	for (const auto& Stake : RoadLamps)
	{
		const FVector P(Stake[0], Stake[1], Elevation(Stake[0], Stake[1]) - 7.);
		Waylamp(P, Stake[2], true);
		FarSparks.Add(FVector4(P.X, P.Y, P.Z + 245., .5));
	}

	int32 Shapes = 0, Count = 0;
	auto Cluster = [&](UStaticMesh* Mesh, const TArray<FTransform>& Places, double From)
	{
		// Distances count from the middle of a batch, so measure the real one.
		FVector Centre = FVector::ZeroVector;
		double Spread = 0.;
		for (const FTransform& Spot : Places) Centre += Spot.GetLocation() / Places.Num();
		for (const FTransform& Spot : Places) Spread = FMath::Max(Spread, FVector::Dist(Spot.GetLocation(), Centre));
		auto* Far = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Far->SetupAttachment(RootComponent);
		Far->SetStaticMesh(Mesh);
		Far->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Far->SetCanEverAffectNavigation(false);
		Far->SetCastShadow(false);
		Far->SetBoundsScale(1.15f); // the windows grow with distance
		Far->MinDrawDistance = float(FMath::Max(From, RealEnd - Spread - 2500.));
		Far->SetCullDistances(FarEnd * 9 / 10, FarEnd);
		Far->RegisterComponent();
		Far->AddInstances(Places, false, true);
		const auto& Slots = Mesh->GetStaticMaterials();
		for (int32 I = 0; I < Slots.Num(); ++I) if (Slots[I].MaterialSlotName.ToString().Contains(TEXT("far_window"))) FarWindows.Add({Far, I});
		++Shapes;
		Count += Places.Num();
	};
	// Houses of one kind can stand hundreds of metres apart. In one batch its middle would be far off while the
	// hero is at a door, and the plain copy would show in front of the real house. Keep each batch small.
	auto Batch = [&](UStaticMesh* Mesh, const TArray<FTransform>& Places, double From)
	{
		TArray<TArray<FTransform>> Groups;
		for (const FTransform& Spot : Places)
		{
			TArray<FTransform>* Home = Groups.FindByPredicate([&](const TArray<FTransform>& G) { return FVector::DistSquared(G[0].GetLocation(), Spot.GetLocation()) < FMath::Square(7000.); });
			(Home ? *Home : Groups.AddDefaulted_GetRef()).Add(Spot);
		}
		for (const TArray<FTransform>& Group : Groups) Cluster(Mesh, Group, From);
	};

	TArray<bool> Shown;
	Shown.Init(false, FarSparks.Num());
	for (const FFarPlace& Town : Towns)
	{
		TMap<int32, TArray<FTransform>> Kinds;
		for (int32 I : Town.Lots) Kinds.FindOrAdd(FarLots[I].Piece).Add(FarLots[I].Where);
		for (const auto& Kind : Kinds)
			if (UStaticMesh* Mesh = Model(TownPieceName(Kind.Key))) Batch(Mesh, Kind.Value, 15000.);
		TArray<FTransform> Sparks;
		for (int32 I = 0; I < FarSparks.Num(); ++I)
		{
			const FVector4& Spark = FarSparks[I];
			if (Shown[I] || FVector::DistSquared2D(FVector(Spark), Town.Middle) > FMath::Square(32000.)) continue;
			Shown[I] = true;
			Sparks.Emplace(FRotator::ZeroRotator, FVector(Spark), FVector(Spark.W));
		}
		if (!Sparks.IsEmpty()) Batch(Model(TEXT("spark")), Sparks, 15000.);

		// A few broad columns of smoke, drawn where the chimneys' own thin ones have faded.
		UStaticMesh* Plume = DBAssets::Find<UStaticMesh>(TEXT("Towns/Buildings/town_smoke/StaticMeshes/town_smoke"));
		TArray<FTransform> Columns;
		for (const FVector& Chimney : FarChimneys)
			if (Columns.Num() < 7 && FVector::DistSquared2D(Chimney, Town.Middle) < FMath::Square(30000.)) Columns.Emplace(FRotator(0., 20. + 9. * Columns.Num(), 0.), Chimney - FVector(0., 0., 60.), FVector(3.1 + .35 * (Columns.Num() % 3)));
		if (Plume && !Columns.IsEmpty()) Batch(Plume, Columns, 15000.);
	}
	FarTownLights(bNight);
	UE_LOG(LogTemp, Display, TEXT("Far towns: %d towns, %d shapes, %d batches, %d lights, %d fire bowls"), Towns.Num(), Count, Shapes, FarSparks.Num(), Bowls);
}

/** Windows and torches shine at night; by day the same panes are dark glass. */
void ADBWorld::FarTownLights(bool Night)
{
	if (FarWindows.IsEmpty()) return;
	auto* Finish = DBAssets::Find<UMaterialInterface>(Night ? TEXT("World/FarTowns/Materials/M_far_window") : TEXT("World/FarTowns/Materials/M_far_wall"));
	for (const FFarWindow& Window : FarWindows) if (Window.Batch && Finish) Window.Batch->SetMaterial(Window.Slot, Finish);
}
