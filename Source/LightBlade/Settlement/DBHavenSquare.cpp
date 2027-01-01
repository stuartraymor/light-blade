// Hearthhaven's square after the Reference Art pictures 'Hearthhaven Training Square' and 'Hearthhaven at Night'.
// The pieces are drawn by square.py and laid out by DBHavenSquare.inl. The old square is part of the saved map: its actors are only
// hidden, so the hero, the townsfolk and the camera still meet the same walls, steps and counters.
#include "Settlement/DBHavenSquare.h"
#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	struct FHavenBox { double Centre[3], Half[3], Turn; };
	struct FHavenPiece { const TCHAR* Name; int32 Box, Boxes; };
	struct FHavenSpot { int32 Piece; double At[3]; };
	struct FHavenFar { const TCHAR* Model; double At[3], Turn, Size; };
	struct FHavenTree { int32 Kind; double At[3], Turn, Size; };
	struct FHavenFire { double At[3]; bool bPier; };
	struct FHavenLamp { double At[3], Turn; };
#include "Settlement/DBHavenSquare.inl"

	/** Where the square's own axes meet. */
	const FVector HavenZero(224574., 23718., 6866.);

	UStaticMesh* HavenModel(const TCHAR* Name)
	{
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("Towns/Haven/%s/StaticMeshes/%s"), Name, Name));
	}
}

// Asked for by the grass every few metres, so a yes is remembered.
bool DBHaven::Ready()
{
	// The import leaves the ground for last, in this order.
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OldHaven")); // start with -OldHaven to compare
	if (bOld) return false;
	static bool bFound = false;
	if (!bFound) bFound = HavenModel(TEXT("haven_ground_43")) != nullptr;
	return bFound;
}

bool DBHaven::HasUpperTown()
{
	static bool bFound = false;
	if (!bFound) bFound = Ready() && HavenModel(TEXT("haven_upper_stair")) && HavenModel(TEXT("haven_hill"));
	return bFound;
}

void ADBWorld::RaiseHavenSquare()
{
	if (!DBHaven::Ready())
	{
		UE_LOG(LogTemp, Warning, TEXT("Hearthhaven square keeps its old look: run build-haven.bat"));
		return;
	}
	auto Solid = [&](const FTransform& Frame, const FVector& Extent, bool Holds)
	{
		auto* Wall = NewObject<UBoxComponent>(this);
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeTransform(Frame.GetRelativeTransform(GetActorTransform()));
		Wall->InitBoxExtent(Extent);
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		if (Holds) Wall->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Wall->SetGenerateOverlapEvents(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->RegisterComponent();
	};
	auto Show = [&](int32 Index, const FTransform& Where)
	{
		const FHavenPiece& Piece = HavenPieces[Index];
		auto& Mesh = Kit.FindOrAdd(FString(TEXT("Haven/")) + Piece.Name);
		if (!Mesh) Mesh = HavenModel(Piece.Name);
		if (!Mesh) return false;
		const FString Name = Piece.Name;
		const bool Underfoot = Name.Contains(TEXT("_ground_")) || Name == TEXT("haven_terrace");
		const double Reach = Mesh->GetBounds().SphereRadius;
		auto* Item = NewObject<UStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		Item->SetRelativeTransform(Where.GetRelativeTransform(GetActorTransform()));
		Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Item->SetCastShadow(!Underfoot);
		Item->SetCullDistance(Underfoot ? 30000.f : Reach > 800. ? 95000.f : Reach > 150. ? 26000.f : 9000.f);
		Item->RegisterComponent();
		for (int32 I = Piece.Box; I < Piece.Box + Piece.Boxes; ++I)
		{
			const FHavenBox& Box = HavenBoxes[I];
			Solid(FTransform(Where.GetRotation() * FRotator(0, Box.Turn, 0).Quaternion(),
				Where.TransformPosition(FVector(Box.Centre[0], Box.Centre[1], Box.Centre[2]))), FVector(Box.Half[0], Box.Half[1], Box.Half[2]), true);
		}
		return true;
	};

	// Every old piece gives its place to the new one of the same name.
	TMap<FString, int32> Known;
	for (int32 I = 0; I < UE_ARRAY_COUNT(HavenPieces); ++I) Known.Add(HavenPieces[I].Name, I);
	UStaticMesh* Cube = DBAssets::Shape(TEXT("Cube"));
	int32 Changed = 0, Paving = 0, Placed = 0;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const auto* Part = It->GetStaticMeshComponent();
		if (!Part || !Part->GetStaticMesh() || It->IsHidden()) continue;
		if (FVector::DistSquared2D(It->GetActorLocation(), HavenZero) > FMath::Square(14000.)) continue;
		const FTransform Was = Part->GetComponentTransform();
		if (Part->GetStaticMesh() == Cube)
		{
			It->SetActorHiddenInGame(true);
			++Paving;
			if (Was.GetScale3D().X < 20.) continue;
			// The terrace keeps its body, a little lower, to close the view behind its wall.
			auto* Body = NewObject<UStaticMeshComponent>(this);
			Body->SetupAttachment(RootComponent);
			Body->SetStaticMesh(Cube);
			FTransform Low = Was;
			Low.AddToTranslation(FVector(0, 0, -9));
			Body->SetRelativeTransform(Low.GetRelativeTransform(GetActorTransform()));
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetMaterial(0, DBAssets::Material(TEXT("cobblestone")));
			Body->RegisterComponent();
			continue;
		}
		const int32* Index = Known.Find(TEXT("haven_") + Part->GetStaticMesh()->GetName());
		if (!Index || !Show(*Index, Was)) continue;
		It->SetActorHiddenInGame(true);
		++Changed;
		if (Part->GetStaticMesh()->GetName() != TEXT("smithy") || !TownSmoke) continue;
		// Both of the smith's chimneys smoke.
		for (const FVector& Flue : {FVector(300, -220, 745), FVector(760, -55, 755)})
			TownSmoke->AddInstance(FTransform(FRotator(0, 20, 0), Was.TransformPosition(Flue), FVector(Flue.X > 500. ? 1.25 : .9)), true);
	}
	for (const FHavenSpot& Spot : HavenSpots)
		if (Show(Spot.Piece, FTransform(FRotator(0, 90, 0), HavenZero + FVector(Spot.At[0], Spot.At[1], Spot.At[2])))) ++Placed;
	// Feet stand on the trodden earth, which lies five centimetres above the meadow.
	Solid(FTransform(HavenZero + FVector(-1700, 110, -15)), FVector(2700, 1940, 20), false);
	// Broad old trees between the roofs and the castle, as in the picture.
	if (DBHaven::HasUpperTown()) RaiseUpperHaven();
	struct FShade { double X, Y; int32 Kind; double Size; };
	const FShade Shades[] = {{3350, -700, 0, .95}, {3500, -1950, 1, 1.05}, {4150, 350, 2, 1.1}, {4300, 2900, 0, 1.}, {3900, 3700, 1, .9}, {-1500, -2500, 2, .8}, {-2250, 2300, 0, .9}};
	for (const FShade& Tree : Shades)
	{
		FVector P = HavenZero + FVector(Tree.X, Tree.Y, 0);
		P.Z = Elevation(P.X, P.Y) - 22;
		Place(FString::Printf(TEXT("oak%d"), Tree.Kind), TEXT("Cone"), FVector(500, 500, 1800), FTransform(FRotator(0, Tree.X * .37, 0), P, FVector(Tree.Size)), 24500);
		AddTree(P, Tree.Size * 55.);
	}
	UE_LOG(LogTemp, Display, TEXT("Hearthhaven square: %d old pieces changed, %d paving slabs hidden, %d new pieces"), Changed, Paving, Placed);
}

/** What stands behind the hall in the picture: a castle wall, houses and a wooded hill, and the fires and lanterns of the night picture. */
void ADBWorld::RaiseUpperHaven()
{
	auto Model = [&](const FString& Name)
	{
		auto& Mesh = Kit.FindOrAdd(TEXT("HavenFar/") + Name);
		if (!Mesh) Mesh = HavenModel(*Name);
		if (!Mesh) Mesh = DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("Towns/Buildings/%s/StaticMeshes/%s"), *Name, *Name));
		return Mesh.Get();
	};
	auto Spot = [&](const double (&At)[3]) { return HavenZero + FVector(At[0], At[1], At[2]); };
	auto Stand = [&](UStaticMesh* Mesh, const FTransform& Where, float Seen, bool Solid)
	{
		auto* Item = NewObject<UStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		Item->SetRelativeTransform(Where.GetRelativeTransform(GetActorTransform()));
		Item->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		Item->SetCollisionResponseToAllChannels(ECR_Ignore);
		Item->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Item->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Item->SetCanEverAffectNavigation(false);
		Item->SetCullDistance(Seen);
		Item->RegisterComponent();
	};
	// The hill can be climbed: feet and camera meet its own surface.
	Stand(Model(TEXT("haven_hill")), FTransform(FRotator(0, 90, 0), HavenZero), 0.f, true);
	int32 Houses = 0;
	for (const FHavenFar& Far : HavenFars)
	{
		UStaticMesh* Mesh = Model(Far.Model);
		if (!Mesh) continue;
		Stand(Mesh, FTransform(FRotator(0, Far.Turn, 0), Spot(Far.At), FVector(Far.Size)), 0.f, true);
		++Houses;
	}
	// The slim firs of the map end in bare poles. Spruces take their places.
	TArray<FTransform> Woods[5];
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const auto* Part = It->GetStaticMeshComponent();
		if (!Part || !Part->GetStaticMesh() || It->IsHidden() || !Part->GetStaticMesh()->GetName().StartsWith(TEXT("fir"))) continue;
		const FVector Foot = It->GetActorLocation();
		if (FVector::DistSquared2D(Foot, HavenZero) > FMath::Square(14000.)) continue;
		It->SetActorHiddenInGame(true);
		Woods[Woods[0].Num() > Woods[1].Num() ? 1 : 0].Add(FTransform(It->GetActorRotation(), Foot, FVector(.75 + .25 * It->GetActorScale3D().Z)));
	}
	const int32 Replaced = Woods[0].Num() + Woods[1].Num();
	for (const FHavenTree& Tree : HavenTrees)
		Woods[Tree.Kind].Add(FTransform(FRotator(0, Tree.Turn, 0), Spot(Tree.At), FVector(Tree.Size)));
	for (int32 Kind = 0; Kind < 5; ++Kind)
	{
		UStaticMesh* Mesh = Kind < 2 ? Model(FString::Printf(TEXT("haven_pine%d"), Kind)) : DBAssets::Mesh(FString::Printf(TEXT("oak%d"), Kind - 2));
		if (!Mesh || Woods[Kind].IsEmpty()) continue;
		auto* Grove = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Grove->SetupAttachment(RootComponent);
		Grove->SetStaticMesh(Mesh);
		Grove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Grove->RegisterComponent();
		for (const FTransform& Where : Woods[Kind]) Grove->AddInstance(Where, true);
	}
	// Fire baskets and lanterns. TownLighting lights them at dusk with the other street lamps.
	auto Pillar = [&](const FTransform& Where, double Half, double Tall)
	{
		auto* Wall = NewObject<UBoxComponent>(this);
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeTransform(FTransform(Where.GetRotation(), Where.GetLocation() + FVector(0, 0, Tall * .5)).GetRelativeTransform(GetActorTransform()));
		Wall->InitBoxExtent(FVector(Half, Half, Tall * .5));
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Wall->SetGenerateOverlapEvents(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->RegisterComponent();
	};
	for (const FHavenFire& Fire : HavenFires)
	{
		FVector P = Spot(Fire.At);
		if (Fire.bPier)
		{
			const FTransform Where(FRotator(0, 90, 0), P);
			if (auto* Pier = Model(TEXT("haven_pier"))) Stand(Pier, Where, 20000.f, false);
			Pillar(Where, 42., 190.);
			P.Z += 105.;
		}
		else Pillar(FTransform(P), 34., 120.);
		Landmark(TEXT("brazier"), P, 0., FVector(.8), false);
		StreetLight(P + FVector(0, 0, 150));
	}
	for (const FHavenLamp& Lamp : HavenLamps)
	{
		const FTransform Where(FRotator(0, Lamp.Turn, 0), Spot(Lamp.At));
		if (auto* Pole = Model(TEXT("haven_lamp"))) Stand(Pole, Where, 20000.f, false);
		Pillar(Where, 12., 300.);
		StreetLight(Where.TransformPosition(FVector(0, 62, 215)));
	}
	UE_LOG(LogTemp, Display, TEXT("Hearthhaven upper town: %d walls and houses of %d, %d trees of the map replaced, %d fires, %d lanterns"),
		Houses, int32(UE_ARRAY_COUNT(HavenFars)), Replaced, int32(UE_ARRAY_COUNT(HavenFires)), int32(UE_ARRAY_COUNT(HavenLamps)));
}
