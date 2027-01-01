// Every town's own houses, walls and landmarks, after the Reference Art town pictures.
// The pieces and their places come from tools/towns.py and tools/plans.py.
#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Settlement/DBHavenSquare.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#if __has_include("Settlement/DBTownsfolk.h")
#include "Settlement/DBTownsfolk.h"
#define TOWN_HAS_FOLK 1
#else
#define TOWN_HAS_FOLK 0
#endif

namespace
{
	struct FTownBox { double Centre[3], Half[3], Turn; };
	struct FTownMark { TCHAR Kind; double At[3]; };
	struct FTownPiece { const TCHAR* Name; int32 Box, Boxes, Mark, Marks; };
	struct FTownLot { const TCHAR* Town; int32 Piece; double X, Y, Turn, Scale[3]; };
	struct FTownPaving { const TCHAR* Town; double X0, X1, Y0, Y1; };
#include "Settlement/DBTownPlans.inl"

	UStaticMesh* TownModel(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("Towns/Buildings/%s/StaticMeshes/%s"), Name, Name));
	}

	bool IsWall(const TCHAR* Name) { return FString(Name).EndsWith(TEXT("_wall")); }
}

/** A town changes over only when all of its own pieces have been imported. */
bool ADBWorld::HasTownPlan(const FString& Town)
{
	if (const bool* Known = TownPlans.Find(Town)) return *Known;
	bool Ready = false;
	for (const FTownLot& Lot : TownLots)
	{
		if (Town != Lot.Town) continue;
		Ready = TownModel(TownPieces[Lot.Piece].Name) != nullptr;
		if (!Ready)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s keeps its old houses: %s is missing"), *Town, TownPieces[Lot.Piece].Name);
			break;
		}
	}
	return TownPlans.Add(Town, Ready);
}

/** Whether a point, in the town's own metres, lies within Margin of a planned building. */
bool ADBWorld::OnTownLot(const FString& Town, double X, double Y, double Margin) const
{
	for (const FTownLot& Lot : TownLots)
	{
		if (FMath::Square(X - Lot.X) + FMath::Square(Y - Lot.Y) > FMath::Square(45. + Margin) || Town != Lot.Town) continue;
		const FVector Local = FRotator(0, -Lot.Turn, 0).RotateVector(FVector((X - Lot.X) * 100., (Y - Lot.Y) * 100., 0.));
		const FTownPiece& Piece = TownPieces[Lot.Piece];
		for (int32 I = Piece.Box; I < Piece.Box + Piece.Boxes; ++I)
		{
			const FTownBox& Box = TownBoxes[I];
			const FVector Inside = FRotator(0, -Box.Turn, 0).RotateVector(
				Local - FVector(Box.Centre[0] * Lot.Scale[0], Box.Centre[1] * Lot.Scale[1], 0.)).GetAbs();
			if (Inside.X < Box.Half[0] * Lot.Scale[0] + Margin * 100. && Inside.Y < Box.Half[1] * Lot.Scale[1] + Margin * 100.) return true;
		}
	}
	return false;
}

/** How far the town reaches to either side between two distances along its street, in metres. Zero without a plan of its own. */
double ADBWorld::TownEdge(const FString& Town, double From, double To) const
{
	const bool* Known = TownPlans.Find(Town);
	if (!Known || !*Known) return 0.;
	double Edge = 0.;
	for (const FTownLot& Lot : TownLots)
	{
		if (Town != Lot.Town) continue;
		const FTownPiece& Piece = TownPieces[Lot.Piece];
		for (int32 I = Piece.Box; I < Piece.Box + Piece.Boxes; ++I)
		{
			const FTownBox& Box = TownBoxes[I];
			const FVector Middle = FRotator(0, Lot.Turn, 0).RotateVector(FVector(Box.Centre[0] * Lot.Scale[0], Box.Centre[1] * Lot.Scale[1], 0.)) * .01;
			const double Reach = FMath::Sqrt(FMath::Square(Box.Half[0] * Lot.Scale[0]) + FMath::Square(Box.Half[1] * Lot.Scale[1])) * .01;
			if (Lot.X + Middle.X + Reach < From || Lot.X + Middle.X - Reach > To) continue;
			Edge = FMath::Max(Edge, FMath::Abs(Lot.Y + Middle.Y) + Reach);
		}
	}
	return Edge;
}

/** True when the town's own plan supplies this shared piece, or stands where it would go. */
bool ADBWorld::TownReplaces(const FString& Town, const FString& Model, double X, double Y)
{
	if (!HasTownPlan(Town)) return false;
	if (Model == TEXT("house_a") || Model == TEXT("house_b") || Model == TEXT("hall")) return true;
	if (Model == TEXT("tower") || Model == TEXT("rampart_10m"))
	{
		// The inner gates at Ironridge and Frostmere carry the arches in DBTownDetail.cpp.
		const bool InnerGate = Town == TEXT("Ironridge") ? X > 35. && X < 38. && FMath::Abs(Y) < 34.5
			: Town == TEXT("Frostmere") && X > 45. && X < 48. && FMath::Abs(Y) < 34.5;
		return !InnerGate;
	}
	if (Model == TEXT("@boulder_01") || Model == TEXT("@fir1") || Model == TEXT("@dead_tree_trunk") || Model == TEXT("@shrub_03")
		|| Model == TEXT("picket_fence") || Model == TEXT("cart"))
		return OnTownLot(Town, X, Y, 1.4);
	return false;
}

int32 ADBWorld::TownPieceIndex(const TCHAR* Name)
{
	for (int32 I = 0; I < UE_ARRAY_COUNT(TownPieces); ++I) if (FCString::Strcmp(TownPieces[I].Name, Name) == 0) return I;
	return INDEX_NONE;
}

const TCHAR* ADBWorld::TownPieceName(int32 Index) { return TownPieces[Index].Name; }

UStaticMeshComponent* ADBWorld::TownBuilding(int32 Index, const FTransform& Given)
{
	const FTownPiece& Piece = TownPieces[Index];
	FTransform Where = Given;
	const TArray<int32> Rooms = HouseRooms(Piece.Name, Where); // may lift the house a little
	TArray<TArray<UBoxComponent*>> Opened;
	Opened.SetNum(Rooms.Num());
	auto& Mesh = Kit.FindOrAdd(FString(TEXT("Town/")) + Piece.Name);
	if (!Mesh) Mesh = TownModel(Piece.Name);
	if (!Mesh) return nullptr;
	auto* Item = NewObject<UStaticMeshComponent>(this);
	Item->SetupAttachment(RootComponent);
	Item->SetStaticMesh(Mesh);
	Item->SetRelativeTransform(Where.GetRelativeTransform(GetActorTransform()));
	// Stone courses would be climbed like ladders. Plain boxes carry the walls.
	Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const double Reach = Mesh->GetBounds().SphereRadius;
	Item->SetCullDistance(Reach > 1500. ? 95000.f : 48000.f);
	Item->SetCastShadow(true);
	Item->RegisterComponent();
	FarLots.Add({Index, Where});
	for (int32 I = Piece.Box; I < Piece.Box + Piece.Boxes; ++I)
	{
		const FTownBox& Box = TownBoxes[I];
		const FVector Scale = Where.GetScale3D();
		const FTransform Frame(Where.GetRotation() * FRotator(0, Box.Turn, 0).Quaternion(),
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
		// Tall solids also rescue a hero whose save lies inside one. Steps and landings stay walkable.
		// A house with a room opens when the hero comes near, so it holds nobody out for good.
		bool Opens = false;
		for (int32 R = 0; R < Rooms.Num(); ++R)
			if (RoomOpens(Rooms[R], I - Piece.Box)) { Opened[R].Add(Wall); Opens = true; }
		if (Extent.Z > 110.) DriftWalls.Add(FHallWing{Frame, Extent});
		if (Extent.Z > 180. && !Opens) GuildWings.Add(FHallWing{Frame, Extent});
	}
	for (int32 R = 0; R < Rooms.Num(); ++R) OpenHouse(Rooms[R], Where, Opened[R]);
	for (int32 I = Piece.Mark; I < Piece.Mark + Piece.Marks; ++I)
	{
		const FTownMark& Mark = TownMarks[I];
		FVector P = Where.TransformPosition(FVector(Mark.At[0], Mark.At[1], Mark.At[2]));
		if (Mark.Kind == TEXT('D'))
		{
			DriftDoors.Add(P);
#if TOWN_HAS_FOLK
			P.Z = Elevation(P.X, P.Y);
			ADBTownsfolk::Doors().Add({P, float(Where.Rotator().Yaw + 90.)}); // every front faces its own +Y
#endif
			continue;
		}
		if (Mark.Kind == TEXT('S'))
		{
			// Two hearths in five are lit. The choice hangs on the place, so it never changes between visits.
			const uint32 Draw = GetTypeHash(FIntPoint(FMath::RoundToInt32(P.X), FMath::RoundToInt32(P.Y)));
			if (Draw % 11 == 0) FarChimneys.Add(P);
			if (Draw % 5 > 1) continue;
			if (!TownSmoke)
			{
				UStaticMesh* Plume = TownModel(TEXT("town_smoke"));
				if (!Plume) continue;
				TownSmoke = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
				TownSmoke->SetupAttachment(RootComponent);
				TownSmoke->SetStaticMesh(Plume);
				TownSmoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				TownSmoke->SetCastShadow(false);
				TownSmoke->SetCullDistances(17000, 24000);
				TownSmoke->RegisterComponent();
			}
			const float Size = .8f + .1f * (Draw / 5 % 6);
			TownSmoke->AddInstance(FTransform(FRotator(0, Draw / 31 % 40, 0), P, FVector(Size)), true); // all lean with one wind
			continue;
		}
		if (Mark.Kind == TEXT('F'))
		{
			P.Z = Elevation(P.X, P.Y);
			Landmark(TEXT("brazier"), P, 0., FVector::OneVector, false);
			P.Z += 150.;
		}
		// Small pools of light with real darkness between them: one lamp per stretch of street.
		else if (Mark.Kind != TEXT('B') && StreetLights.ContainsByPredicate([&](const auto& Other)
			{ return Other && FVector::DistSquared2D(Other->GetComponentLocation(), P) < FMath::Square(Mark.Kind == TEXT('L') ? 1700. : 900.); })) continue;
		StreetLight(P);
		if (Mark.Kind == TEXT('B'))
		{
			StreetLights.Last()->SetAttenuationRadius(2600.f);
			StreetLights.Last()->MaxDrawDistance = 40000.f;
		}
	}
	return Item;
}

void ADBWorld::RaiseTown(const FStop& Site)
{
	if (!HasTownPlan(Site.Label)) return;
	const FRotator Bearing(0, Site.Yaw, 0);
	auto At = [&](double X, double Y, double Lift = 0.)
	{
		FVector P = Site.Position + Bearing.RotateVector(FVector(X * 100., Y * 100., 0.));
		P.Z = Elevation(P.X, P.Y) + Lift;
		return P;
	};
	int32 Count = 0;
	for (const FTownLot& Lot : TownLots)
	{
		if (Site.Label != Lot.Town) continue;
		const double A = FMath::DegreesToRadians(Lot.Turn), C = FMath::Cos(A), S = FMath::Sin(A);
		FVector P = At(Lot.X, Lot.Y);
		if (IsWall(TownPieces[Lot.Piece].Name))
			P.Z = (P.Z + At(Lot.X + C * 12. * Lot.Scale[0], Lot.Y + S * 12. * Lot.Scale[0]).Z) * .5;
		else // a doorstep stands on the higher end of its front
			for (double Side : {-3., 3.}) P.Z = FMath::Max(P.Z, At(Lot.X + C * Side, Lot.Y + S * Side).Z);
		if (TownBuilding(Lot.Piece, FTransform(FRotator(0, Site.Yaw + Lot.Turn, 0), P, FVector(Lot.Scale[0], Lot.Scale[1], Lot.Scale[2])))) ++Count;
	}
	for (const FTownPaving& Yard : TownPavings)
	{
		if (Site.Label != Yard.Town) continue;
		for (double X = Yard.X0 + 2.; X < Yard.X1; X += 4.) for (double Y = Yard.Y0 + 2.; Y < Yard.Y1; Y += 4.)
			Landmark(TEXT("Cube"), At(X, Y, -15.), Site.Yaw, FVector(4, 4, .18), false, TEXT("cobblestone"));
	}
	UE_LOG(LogTemp, Display, TEXT("Town %s: %d buildings of its own"), *Site.Label, Count);
}

/** Hearthhaven's houses are baked into the map. Stand its own ones on the same doorsteps. */
void ADBWorld::RaiseHearthhaven()
{
#if TOWN_HAS_FOLK
	ADBTownsfolk::Doors().Reset(); // runs first, before any town is raised
#endif
	const FStop Square{TEXT("Hearthhaven"), FVector(225474, 23718, 6866), 0.f};
	if (!HasTownPlan(Square.Label)) return;
	TArray<int32> Styles;
	for (int32 I = 0; I < UE_ARRAY_COUNT(TownPieces); ++I)
		if (FString(TownPieces[I].Name).StartsWith(TEXT("haven_")) && FString(TownPieces[I].Name) != TEXT("haven_castle")) Styles.Add(I);
	TArray<AStaticMeshActor*> Old;
	int32 Swapped = 0;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const auto* Part = It->GetStaticMeshComponent();
		if (!Part || !Part->GetStaticMesh()) continue;
		const FString Name = Part->GetStaticMesh()->GetName();
		const FVector Here = It->GetActorLocation();
		if (FVector::DistSquared2D(Here, Square.Position) > FMath::Square(14000.)) continue;
		if (Name.StartsWith(TEXT("fir")) && OnTownLot(Square.Label, (Here.X - Square.Position.X) * .01, (Here.Y - Square.Position.Y) * .01, 2.5)) Old.Add(*It);
		if ((Name != TEXT("house_a") && Name != TEXT("house_b")) || Styles.IsEmpty()) continue;
		const FTransform Was = Part->GetComponentTransform();
		const FRotator Facing(0, Was.Rotator().Yaw, 0);
		FVector Step = Was.TransformPosition(Part->GetStaticMesh()->GetBoundingBox().GetCenter()) + Facing.RotateVector(FVector(0, Name == TEXT("house_a") ? 425. : 350., 0)) * Was.GetScale3D().Y;
		Step.Z = Here.Z;
		// The wide stair beside the guild hall needs the place of the house at its end.
		if (DBHaven::HasUpperTown() && FVector::DistSquared2D(Here, FVector(226224, 26118, 0)) < FMath::Square(300.)) ++Swapped;
		else TownBuilding(Styles[Swapped++ % Styles.Num()], FTransform(Facing, Step, FVector::OneVector));
		Old.Add(*It);
	}
	for (auto* Item : Old) Item->Destroy();
	RaiseTown(Square);
	UE_LOG(LogTemp, Display, TEXT("Hearthhaven: %d baked houses changed, %d map pieces cleared"), Swapped, Old.Num());
}

/** Take out trees, stones and undergrowth that would grow through the new buildings. */
void ADBWorld::ClearTownLots()
{
	if (TownSmoke) UE_LOG(LogTemp, Display, TEXT("Town chimneys: %d smoking"), TownSmoke->GetInstanceCount());
	struct FGround { FString Town; FVector Origin; double Yaw; };
	TArray<FGround> Towns;
	for (const FStop& Site : Stops)
	{
		if (!HasTownPlan(Site.Label)) continue;
		if (Site.Label == TEXT("Hearthhaven")) Towns.Add({Site.Label, FVector(225474, 23718, 6866), 0.});
		else Towns.Add({Site.Label, Site.Position, Site.Yaw});
	}
	auto Taken = [&](const FVector& P, double Margin)
	{
		for (const FGround& Town : Towns)
		{
			if (FVector::DistSquared2D(P, Town.Origin) > FMath::Square(16000.)) continue;
			const FVector Local = FRotator(0, -Town.Yaw, 0).RotateVector(P - Town.Origin) * .01;
			if (OnTownLot(Town.Town, Local.X, Local.Y, Margin)) return true;
		}
		return false;
	};
	int32 Cleared = 0;
	for (auto& Pair : Batches)
	{
		auto* Batch = Pair.Value.Get();
		// The meadow keeps an index into its own batches.
		if (!Batch || MeadowCells.Contains(Pair.Key)) continue;
		const bool Tree = Pair.Key.StartsWith(TEXT("oak")) || Pair.Key.StartsWith(TEXT("fir"));
		TArray<int32> Gone;
		FTransform T;
		for (int32 I = 0; I < Batch->GetInstanceCount(); ++I)
			if (Batch->GetInstanceTransform(I, T, true) && Taken(T.GetLocation(), Tree ? 2.2 : .3)) Gone.Add(I);
		if (Gone.Num()) Batch->RemoveInstances(Gone);
		Cleared += Gone.Num();
	}
	for (auto& Pair : Trunks)
		Pair.Value.RemoveAll([&](const FObstacle& Item) { return Taken(FVector(Item.Centre, 0.), 2.2); });
	UE_LOG(LogTemp, Display, TEXT("Town lots: %d plants and stones cleared"), Cleared);
	// The older street dressing knows nothing of doors that open, nor the old crags of the arenas.
	int32 Doorsteps = 0, Crags = 0;
	TArray<UStaticMeshComponent*> Singles;
	GetComponents(Singles);
	for (auto* Item : Singles)
	{
		if (Item->IsA<UInstancedStaticMeshComponent>() || !Item->GetStaticMesh()) continue;
		const FString Name = Item->GetStaticMesh()->GetName();
		const FBoxSphereBounds Size = Item->Bounds;
		const bool Goods = Name == TEXT("cart") || Name == TEXT("crate") || Name == TEXT("barrel") || Name == TEXT("sack")
			|| Name == TEXT("wooden_crate_02") || Name == TEXT("wooden_barrels_01") || Name == TEXT("wicker_basket_01");
		if (Goods && AtRoomDoor(Size.Origin, FMath::Min(Size.BoxExtent.X, Size.BoxExtent.Y))) { Item->DestroyComponent(); ++Doorsteps; }
		else if (Name == TEXT("boulder_01") && InArena(Size.Origin, FMath::Max(Size.BoxExtent.X, Size.BoxExtent.Y) * .01)) { Item->DestroyComponent(); ++Crags; }
	}
	UE_LOG(LogTemp, Display, TEXT("Town doors: %d carts and goods moved off doorsteps, %d old crags out of the arenas"), Doorsteps, Crags);
	UE_LOG(LogTemp, Display, TEXT("Town rooms: %d houses can be entered"), RoomSites.Num());
}
