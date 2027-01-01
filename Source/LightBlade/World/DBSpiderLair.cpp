#include "World/DBSpiderLair.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "World/DBWorld.h"

namespace DBLairParts
{
	struct FPiece { const TCHAR* Name; float Deep, Wide, Yaw, Size, Lift; };
#include "World/DBSpiderLairPlan.inl"

	// Broad, soft lights without a lamp: what the moon leaves on the webs at the mouth and the glow of the caps within.
	struct FPool { float Deep, Wide, Lift, Candela, Reach; FLinearColor Colour; };
	const FPool Pools[] = {
		{ 19.f, 1.5f, 6.2f, 5.6f, 1900.f, FLinearColor(.62f, .85f, .88f) },
		{ 37.5f, 1.5f, 5.6f, 3.6f, 1800.f, FLinearColor(.45f, .80f, .78f) },
		{ 11.f, 4.f, 8.f, 4.6f, 1900.f, FLinearColor(.55f, .78f, .85f) },
		{ 30.5f, 8.5f, 4.f, 1.3f, 1100.f, FLinearColor(.50f, .85f, .80f) },
		{ 49.f, 4.f, 2.6f, .9f, 800.f, FLinearColor(.95f, .95f, .55f) } };
	constexpr int32 EggPool = 4;
	constexpr float CapCandela = .11f;

	// Night values, as multiples of the numbers above. By day the eye is set for the sun, so the same place needs more.
	TAutoConsoleVariable<float> LairLight(TEXT("db.Lair.Light"), 1.f, TEXT("Soft light on the webs of the spider lair"));
	TAutoConsoleVariable<float> LairCaps(TEXT("db.Lair.Caps"), 1.f, TEXT("Light of the glowing caps in the spider lair"));
	TAutoConsoleVariable<float> LairGlow(TEXT("db.Lair.Glow"), 1.f, TEXT("How much the eggs, caps and silk of the spider lair shine by themselves"));
	TAutoConsoleVariable<float> LairDay(TEXT("db.Lair.Day"), 14.f, TEXT("How much brighter the lights of the spider lair burn at noon"));

	UStaticMesh* Model(const FString& Name)
	{
		if (Name.StartsWith(TEXT("lair_"))) return DBAssets::Find<UStaticMesh>(TEXT("World/SpiderLair/SpiderLair/StaticMeshes/") + Name);
		const TCHAR* Kit = Name.StartsWith(TEXT("haunted")) || Name.StartsWith(TEXT("deadtree")) ? TEXT("HauntedTrees") : TEXT("GiantTrees");
		return DBAssets::Find<UStaticMesh>(FString::Printf(TEXT("World/Deepwood/%s/StaticMeshes/%s"), Kit, *Name));
	}
}

bool ADBWorld::HasSpiderLair() const
{
	static const bool Ready = !FParse::Param(FCommandLine::Get(), TEXT("PlainLair")) && DBLairParts::Model(TEXT("lair_rock")) && DBLairParts::Model(TEXT("lair_silk_mouth"));
	return bFrontier && Ready;
}

void ADBWorld::BuildSpiderLair()
{
	using namespace DBLairParts;
	using namespace DBSpiderLair;
	if (!HasSpiderLair()) return;
	auto Soil = [&](double Deep, double Wide, double Lift = 0.)
	{
		const FVector2D At = Spot(Deep, Wide);
		return FVector(At.X, At.Y, Elevation(At.X, At.Y) + 100. * Lift);
	};
	const FVector Hall = Soil(44., 0.);
	TSet<FString> Missing;
	TMap<FString, TArray<FTransform>> Stands;
	// The shell, its webs and its eggs were carved as one. They share the level of the cave floor.
	for (const FPiece& Piece : Pieces)
	{
		const FString Name(Piece.Name);
		const bool Shell = Piece.Deep == 0.f && Piece.Wide == 0.f;
		const FVector Foot = Shell ? FVector(X, Y, Hall.Z) : Soil(Piece.Deep, Piece.Wide, Piece.Lift);
		Stands.FindOrAdd(Name).Emplace(FRotator(0., Yaw + Piece.Yaw, 0.), Foot, FVector(Piece.Size));
	}
	// Old trees close the glade on every side but the road's. None stands on the rock or in the way in.
	TArray<FVector2D> Rooted;
	FRandomStream Seed(1414);
	for (int32 Try = 0; Try < 420 && Rooted.Num() < 64; ++Try)
	{
		const double Deep = Seed.FRandRange(-22.f, 96.f), Wide = Seed.FRandRange(-58.f, 58.f);
		if (FVector2D((Deep - 45.) / 35., (Wide + 1.) / 33.).Size() < 1. || (Deep < 26. && FMath::Abs(Wide) < 8.5)) continue;
		const FVector Foot = Soil(Deep, Wide, -.2);
		if (RoadWear(Foot) > 8 || FMath::Abs(Foot.Z - Elevation(Foot.X + 180., Foot.Y)) > 120.) continue;
		bool Open = true;
		for (int32 K = 0; K < 8 && Open; ++K) Open = RoadWear(Foot + FRotator(0., 45. * K, 0.).Vector() * 420.) < 60;
		for (const FVector2D& Other : Rooted) Open &= FVector2D::DistSquared(Other, FVector2D(Deep, Wide)) > 40.;
		if (!Open) continue;
		Rooted.Add(FVector2D(Deep, Wide));
		const int32 Kind = Seed.RandRange(0, 9);
		const TCHAR* Names[] = { TEXT("canopy0"), TEXT("canopy1"), TEXT("canopy2"), TEXT("canopy0"), TEXT("canopy1"), TEXT("canopy2"), TEXT("ancient2"), TEXT("haunted2"), TEXT("canopy1"), TEXT("deadtree0") };
		const float Girth[] = { 90.f, 110.f, 75.f, 90.f, 110.f, 75.f, 290.f, 250.f, 110.f, 160.f };
		const double Size = Seed.FRandRange(.72f, 1.06f) * (Kind == 6 || Kind == 7 ? .66 : .92);
		Stands.FindOrAdd(Names[Kind]).Emplace(FRotator(0., Seed.FRandRange(0.f, 360.f), 0.), Foot, FVector(Size));
		AddTree(Foot, Girth[Kind] * Size);
	}
	int32 Built = 0;
	LairGlowing.Reset();
	for (const auto& Stand : Stands)
	{
		UStaticMesh* Mesh = Model(Stand.Key);
		if (!Mesh) { Missing.Add(Stand.Key); continue; }
		const double Span = Mesh->GetBoundingBox().GetSize().GetMax();
		const bool Rock = Stand.Key == TEXT("lair_rock"), Silk = Stand.Key.StartsWith(TEXT("lair_silk"));
		auto* Item = NewObject<UInstancedStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		// Rock stops sight, blows and the camera. The circles below stop feet.
		Item->SetCollisionEnabled(Rock ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		Item->SetCollisionResponseToAllChannels(ECR_Ignore);
		if (Rock)
		{
			Item->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
			Item->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}
		Item->SetCanEverAffectNavigation(false);
		Item->SetCastShadow(Span > 130. && !Silk);
		const int32 Range = Span > 1500. ? 24500 : Span > 600. ? 15000 : Span > 160. ? 9000 : 5600;
		Item->SetCullDistances(Range * 9 / 10, Range);
		// Silk, eggs and caps shine a little by themselves. LightSpiderLair sets how much.
		const bool Shines = Silk || Stand.Key == TEXT("lair_eggs") || Stand.Key == TEXT("lair_nest") || Stand.Key.StartsWith(TEXT("lair_caps"));
		if (Shines) Item->SetNumCustomDataFloats(1);
		Item->RegisterComponent();
		Item->AddInstances(Stand.Value, false, true);
		if (Shines) LairGlowing.Add(Item);
		Built += Stand.Value.Num();
	}
	for (const auto& Ring : Walls) AddTree(Soil(Ring[0], Ring[1]), 72.f, 600.f);
	AddTree(Soil(13.2, -10.6), 208.f);
	AddTree(Soil(14.2, 15.), 137.f);
	// The foot and the head of the arching log. Under its middle a man can walk.
	const FVector2D Log(FMath::Cos(FMath::DegreesToRadians(28.)), FMath::Sin(FMath::DegreesToRadians(28.)));
	for (double Along : { -6., -5.2, -4.4, -3.6, 4.4, 5.1, 5.8 }) AddTree(Soil(19.2 + Log.X * Along, -12.2 + Log.Y * Along), Along < 0. ? 85.f : 55.f, 210.f);
	for (double Along : { -2.6, -1.6, -.6, .4, 1.4, 2.4 }) AddTree(Soil(20. + .423 * Along, 10.5 + .906 * Along), 50.f, 95.f);
	// Nobody wades through the eggs.
	for (const FVector& Heap : { FVector(50.5, 5.2, 3.2), FVector(46.5, 9., 1.1), FVector(33.5, -9.4, .9), FVector(42., 9.3, .8), FVector(54.5, -2.5, 1.) }) AddTree(Soil(Heap.X, Heap.Y), float(Heap.Z * 100.), 110.f);

	auto Glow = [&](const FVector& At, float Candela, float Reach, const FLinearColor& Colour, float Soft)
	{
		auto* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(At);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candela);
		Light->SetLightColor(Colour);
		Light->SetAttenuationRadius(Reach);
		Light->SetSourceRadius(Soft);
		Light->SetSpecularScale(.35f);
		Light->SetVolumetricScatteringIntensity(.25f);
		Light->SetCastShadows(false);
		Light->MaxDrawDistance = 8500.f;
		Light->MaxDistanceFadeRange = 2000.f;
		Light->RegisterComponent();
		LairLights.Add(Light);
		LairCandela.Add(Candela);
	};
	LairLights.Reset();
	LairCandela.Reset();
	for (const FPool& Pool : Pools) Glow(Soil(Pool.Deep, Pool.Wide, Pool.Lift), Pool.Candela, Pool.Reach, Pool.Colour, 60.f);
	for (const auto& Cap : Caps) Glow(Soil(Cap[0], Cap[1], .7), CapCandela, 420.f, FLinearColor(.25f, .95f, .85f), 15.f);
	LightSpiderLair();
	// No meadow plants on the forest floor.
	for (const FVector2D& At : { Spot(26., 0.), Spot(48., 0.) })
		FarmClearings.Emplace(FVector(At.X - 2300., At.Y - 2300., -1.e6), FVector(At.X + 2300., At.Y + 2300., 1.e6));

	// Wet leaves, mud and moss, with a pool beside the way in. The forest's own floor and its colours:
	// red shade, green damp, blue water, alpha where it lies, U moss.
	if (auto* Litter = DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantFloor")))
	{
		auto* Floor = NewObject<UProceduralMeshComponent>(this);
		Floor->SetupAttachment(RootComponent);
		Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Floor->SetCanEverAffectNavigation(false);
		Floor->SetCastShadow(false);
		Floor->SetCullDistance(15500.f);
		Floor->SetRelativeLocation(Hall);
		constexpr double Step = .8, Low = -14., Wing = 36.;
		constexpr int32 Rows = 106, Columns = 90;
		TArray<FVector> Points, Normals;
		TArray<FVector2D> Moss;
		TArray<FColor> Paint;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		auto Byte = [](double Value) { return uint8(FMath::RoundToInt(255. * FMath::Clamp(Value, 0., 1.))); };
		for (int32 I = 0; I <= Rows; ++I) for (int32 J = 0; J <= Columns; ++J)
		{
			const double Deep = Low + Step * I, Wide = -Wing + Step * J;
			const FVector P = Soil(Deep, Wide);
			const double Broad = FMath::PerlinNoise2D(FVector2D(Deep * .13 + 5., Wide * .13)), Fine = FMath::PerlinNoise2D(FVector2D(Deep * .51, Wide * .51 + 9.));
			const double Under = 1. - FMath::SmoothStep(.75, 1.2, FVector2D((Deep - 43.) / 16., Wide / 12.).Size());
			const double Path = (1. - FMath::SmoothStep(1.2, 3.4, FMath::Abs(Wide - .6 - 1.2 * FMath::Sin(Deep * .16)))) * (1. - FMath::SmoothStep(30., 40., Deep));
			const double Pond = FVector2D((Deep - 18.5) / 4.2, (Wide - 8.) / 2.2).Size() + .55 * Broad + .25 * Fine;
			const double Stream = FMath::Abs(Wide - 8. - 2.4 * FMath::Sin((Deep - 18.5) * .21)) / .7 + 1.1 * Broad + (Deep < 18.5 || Deep > 34. ? 9. : 0.);
			const double Water = 1. - FMath::SmoothStep(.78, 1.12, FMath::Min(Pond, Stream + .35));
			const double Rim = FVector2D((Deep - 24.) / 37., Wide / 33.).Size();
			const double Lies = (1. - FMath::SmoothStep(.72, 1., Rim + .16 * Broad + .08 * Fine)) * (1. - FMath::SmoothStep(8., 60., double(RoadWear(P))));
			Points.Add(P - Hall + FVector(0., 0., 3. - 1.4 * Path));
			Normals.Add(FVector(Elevation(P.X - 100., P.Y) - Elevation(P.X + 100., P.Y), Elevation(P.X, P.Y - 100.) - Elevation(P.X, P.Y + 100.), 200.).GetSafeNormal());
			Tangents.Emplace(FVector::ForwardVector, false);
			Moss.Emplace((1. - .9 * Path) * (1. - .55 * Under) * FMath::SmoothStep(-.25, .35, Broad + .4 * Fine), 0.);
			Paint.Add(FColor(Byte(.86 - .34 * Under + .16 * Fine), Byte(FMath::Max(.62 * Path + .30 + .35 * Broad, Water)), Byte(Water), Byte(1.15 * Lies)));
		}
		for (int32 I = 0; I < Rows; ++I) for (int32 J = 0; J < Columns; ++J)
		{
			const int32 A = I * (Columns + 1) + J, B = A + 1, C = A + Columns + 1, D = C + 1;
			if (FMath::Max(FMath::Max(Paint[A].A, Paint[B].A), FMath::Max(Paint[C].A, Paint[D].A)) < 50) continue;
			Faces.Append({ A, B, D, A, D, C });
		}
		Floor->CreateMeshSection(0, Points, Faces, Normals, Moss, Paint, Tangents, false);
		Floor->SetMaterial(0, Litter);
		Floor->RegisterComponent();
	}
	UE_LOG(LogTemp, Display, TEXT("Spider lair: %d pieces, %d trees round it, floor at %.0f, missing: %s"), Built, Rooted.Num(), Hall.Z,
		Missing.IsEmpty() ? TEXT("none") : *FString::Join(Missing, TEXT(", ")));
}

// Called with every step of the clock, from LayDaylight.
void ADBWorld::LightSpiderLair()
{
	using namespace DBLairParts;
	const float Need = FMath::Lerp(FMath::Max(1.f, LairDay.GetValueOnGameThread()), 1.f, OpenAir.Dark());
	for (int32 I = 0; I < LairLights.Num(); ++I)
		if (LairLights[I]) LairLights[I]->SetIntensity(LairCandela[I] * Need * (I < EggPool ? LairLight.GetValueOnGameThread() : LairCaps.GetValueOnGameThread()));
	const float Shine = Need * LairGlow.GetValueOnGameThread();
	if (FMath::IsNearlyEqual(Shine, LairShine, .01f * Shine)) return;
	LairShine = Shine;
	for (UInstancedStaticMeshComponent* Item : LairGlowing)
		for (int32 I = 0; Item && I < Item->GetInstanceCount(); ++I) Item->SetCustomDataValue(I, 0, Shine, I + 1 == Item->GetInstanceCount());
}
