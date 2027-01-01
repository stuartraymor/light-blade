#include "World/DBOutlawCamp.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "World/DBFrontierLayout.h"
#include "World/DBWorld.h"

namespace DBCampParts
{
	// Bearings are degrees clockwise from the gate, seen from the middle of the ring.
	constexpr double GateHalf = 9.2, BackGate = 196., TowerAt = 62., BackTower = 268.;

	double Heading() { return FMath::RadiansToDegrees(FMath::Atan2(DBOutlawCamp::Way().Y, DBOutlawCamp::Way().X)); }
	FVector2D Polar(double Bearing, double Reach)
	{
		const double Turn = FMath::DegreesToRadians(Bearing);
		return DBOutlawCamp::Spot(Reach * FMath::Cos(Turn), Reach * FMath::Sin(Turn));
	}
	uint8 Shade(double Value) { return uint8(FMath::RoundToInt(255. * FMath::Clamp(Value, 0., 1.))); }

	// How trodden the ground is: the yard, the track, and a wide apron of churned mud before the gate.
	double Trodden(const FVector2D& P)
	{
		const FVector2D From = P - FVector2D(DBOutlawCamp::X, DBOutlawCamp::Y), Front = DBOutlawCamp::Way();
		const double Ragged = 170. * FMath::PerlinNoise2D(P * .0043) + 60. * FMath::PerlinNoise2D(P * .013);
		const double Yard = 1. - FMath::SmoothStep(1180., 1660., From.Size() + Ragged);
		const double Ahead = FVector2D::DotProduct(From, Front);
		const double Wide = FMath::Lerp(560., 270., FMath::SmoothStep(1900., 3900., Ahead));
		const double Track = 1. - FMath::SmoothStep(.45 * Wide, 1.15 * Wide, DBOutlawCamp::TrackGap(P.X, P.Y) + .7 * Ragged);
		return FMath::Max(Yard, Track);
	}

	struct FMud { double Damp, Water, Rise; };
	// Cart ruts from the road to the fire, and hollows that hold the rain.
	FMud Churned(const FVector2D& P, double Wear)
	{
		const FVector2D From = P - FVector2D(DBOutlawCamp::X, DBOutlawCamp::Y), Front = DBOutlawCamp::Way();
		const double Ahead = FVector2D::DotProduct(From, Front), Aside = -From.X * Front.Y + From.Y * Front.X;
		const double Sway = 26. * FMath::PerlinNoise1D(Ahead * .0031), Off = FMath::Abs(Aside + Sway) - 79.;
		const double Used = FMath::SmoothStep(260., 620., Ahead);
		const double Rut = Used * (1. - FMath::SmoothStep(9., 33., FMath::Abs(Off)));
		const double Lip = Used * (1. - FMath::SmoothStep(8., 26., FMath::Abs(FMath::Abs(Off) - 41.)));
		const double Slow = FMath::PerlinNoise2D(P * .0049), Quick = FMath::PerlinNoise2D(P * .0137), Grit = FMath::PerlinNoise2D(P * .041);
		const double Pool = FMath::SmoothStep(.33, .56, Slow + .42 * Quick + .10 * Grit);
		const double Held = Rut * FMath::SmoothStep(.02, .34, FMath::PerlinNoise1D(Ahead * .0063 + (Aside > 0. ? 7.3 : 0.)) + .2 * Quick);
		FMud Mud;
		Mud.Water = FMath::Max(Pool, .92 * Held) * FMath::SmoothStep(.45, .85, Wear);
		Mud.Damp = FMath::Clamp(.52 + .45 * Slow + .22 * Quick + .35 * Rut + .6 * Mud.Water, 0., 1.);
		Mud.Rise = (1. - Mud.Water) * (1.5 * FMath::Max(0., .3 + Grit + .6 * Quick) + 3.1 * Lip) * Wear;
		return Mud;
	}
}

float DBOutlawCamp::Gloom(const FVector& P)
{
	return 1.f - float(FMath::SmoothStep(4200., 10500., FVector::Dist2D(P, FVector(X, Y, 0.))));
}

TArray<DBOutlawCamp::FPost> DBOutlawCamp::Posts(const ADBWorld& Land)
{
	using namespace DBCampParts;
	TArray<FPost> Out;
	auto Stand = [&](double Bearing, double Reach, double Faces, const TCHAR* Kind, bool Walks = false)
	{
		const FVector2D At = Polar(Bearing, Reach);
		Out.Add({ FVector(At.X, At.Y, Land.Elevation(At.X, At.Y)), float(FRotator::NormalizeAxis(Heading() + Faces)), FName(Kind), Walks });
	};
	Stand(238., 700., 40., TEXT("captain"));		// before his pavilion, looking at the gate
	Stand(8., 2080., 4., TEXT("shield"));		// the two on the gate
	Stand(-8.5, 2020., -10., TEXT("reaver"));
	Stand(47., 1290., 50., TEXT("archer"));		// under the watchtower
	Stand(20., 330., 200., TEXT("axeman"));		// by the fire
	Stand(168., 640., -20., TEXT("reaver"));
	Stand(322., 760., 90., TEXT("cutthroat"), true);	// walks the yard
	Stand(204., 1360., 190., TEXT("archer"));		// watches the way out at the back
	Stand(92., 700., 270., TEXT("axeman"));
	return Out;
}

// A ring of stakes with a gate to the road and a way out at the back. The
// large pieces are shared with the gallows fort. Anything not imported yet is
// left out, with one line in the log.
void ADBWorld::RaiseOutlawCamp()
{
	using namespace DBOutlawCamp;
	using namespace DBCampParts;
	const double Front = Heading();
	TSet<FString> Missing;
	int32 Built = 0;
	auto Model = [&](const FString& Name) -> UStaticMesh*
	{
		auto& Mesh = Kit.FindOrAdd(TEXT("camp/") + Name);
		if (!Mesh) Mesh = DBAssets::Find<UStaticMesh>(Name.StartsWith(TEXT("camp_")) ? TEXT("Outlaws/Camp/") + Name : TEXT("World/Gallows/") + Name + TEXT("/StaticMeshes/") + Name);
		if (!Mesh) Missing.Add(Name);
		return Mesh;
	};
	auto Soil = [&](const FVector2D& At, double Lift = 0.) { return FVector(At.X, At.Y, Elevation(At.X, At.Y) + Lift); };
	// These models keep their own origin: some are meant to stand half a metre deep.
	auto Set = [&](const FString& Name, const FVector& Foot, const FRotator& Turn, const FVector& Size, bool Solid) -> UStaticMeshComponent*
	{
		UStaticMesh* Mesh = Model(Name);
		if (!Mesh) return nullptr;
		auto* Item = NewObject<UStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		Item->SetRelativeTransform(FTransform(Turn, Foot, Size));
		Item->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		Item->SetCollisionResponseToAllChannels(ECR_Ignore);
		Item->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Item->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		const double Span = (Mesh->GetBoundingBox().GetSize() * Size).GetMax();
		Item->SetCullDistance(Span > 700. ? 24500.f : Span > 240. ? 17500.f : 7800.f);
		Item->SetCastShadow(Span > 60.);
		Item->RegisterComponent();
		++Built;
		return Item;
	};
	// The fronts of the shared pieces and of ours look along their own +Y.
	auto Put = [&](const FString& Name, double Bearing, double Reach, double Faces, double Size = 1., bool Solid = true)
	{
		return Set(Name, Soil(Polar(Bearing, Reach)), FRotator(0., Front + Faces - 90., 0.), FVector(Size), Solid);
	};
	auto Flame = [&](const FVector& Base, float Size)
	{
		FHearth& Fire = Fires.Add_GetRef(FHearth{ Base, Size });
		StreetLight(Base + FVector(0., 0., 56. * Size));
		auto* Bulb = StreetLights.Last().Get();
		Bulb->SetSourceRadius(25.f);
		Bulb->ComponentTags.Add(TEXT("DBHearthPool"));
		Fire.Light = Bulb;
	};

	// Stakes. The same circles stop a body, a blow and an arrow.
	// Burst is the length that was stormed: stumps and fallen logs, as in Abandoned Palisade Camp.
	auto Fence = [&](double From, double To, int32 Salt, int32 Burst)
	{
		const int32 Count = FMath::Max(1, FMath::RoundToInt(FMath::DegreesToRadians(To - From) * Ring / 392.));
		for (int32 I = 0; I < Count; ++I)
		{
			// Laid against the clock, so the lashings face the yard.
			const FVector A = Soil(Polar(FMath::Lerp(From, To, double(I + 1) / Count), Ring)), B = Soil(Polar(FMath::Lerp(From, To, double(I) / Count), Ring));
			const FVector Run = B - A;
			const int32 Dice = (I * 7 + Salt) % 9;
			const bool Down = I == Burst && Model(TEXT("gallows_palisade_ruin"));
			// Chains hang on the lengths beside the front gate.
			const double Bearing = FMath::Lerp(From, To, (I + .5) / Count);
			const bool Chained = FMath::Min(Bearing, 360. - Bearing) < 38. && Model(TEXT("gallows_palisade_chain"));
			Set(Down ? TEXT("gallows_palisade_ruin") : Chained ? TEXT("gallows_palisade_chain") : Dice == 4 ? TEXT("gallows_palisade_broken") : Dice % 2 ? TEXT("gallows_palisade_b") : TEXT("gallows_palisade_a"),
				A, Run.Rotation(), FVector(Run.Size() / 400., 1., Down ? 1. : Dice == 4 ? 1.1 : .94 + .02 * Dice), false);
			const int32 Stakes = FMath::CeilToInt(Run.Size() / 46.);
			for (int32 S = 0; S <= Stakes; ++S) AddTree(A + Run * (double(S) / Stakes), 30.f, Down ? 125.f : 235.f);
		}
	};
	// The wooden lookouts stand inside an unbroken ring. Without them the fort's stone towers fill two gaps in it.
	const bool Lookouts = Model(TEXT("gallows_lookout")) != nullptr;
	if (Lookouts)
	{
		Fence(GateHalf, BackGate - GateHalf, 0, 9);
		Fence(BackGate + GateHalf, 360. - GateHalf, 5, 6);
	}
	else
	{
		Fence(GateHalf, TowerAt - 7.6, 0, -1);
		Fence(TowerAt + 7.6, BackGate - GateHalf, 3, 5);
		Fence(BackGate + GateHalf, BackTower - 6.6, 5, -1);
		Fence(BackTower + 6.6, 360. - GateHalf, 1, 1);
	}
	for (double Bearing : { 0., BackGate })
	{
		Put(TEXT("gallows_gate"), Bearing, Ring, Bearing);
		for (double Side : { -1., 1. }) AddTree(Soil(Polar(Bearing + Side * FMath::RadiansToDegrees(245. / Ring), Ring)), 27.f, 430.f);
	}
	// Solid ground plans in the same circles, whatever collision the models bring.
	auto Bar = [&](const FVector2D& From, const FVector2D& To, float Height)
	{
		const int32 Count = FMath::CeilToInt(FVector2D::Distance(From, To) / 62.);
		for (int32 I = 0; I <= Count; ++I) AddTree(Soil(FMath::Lerp(From, To, double(I) / Count)), 34.f, Height);
	};
	auto Tower = [&](double Bearing, double Size)
	{
		Put(TEXT("gallows_tower"), Bearing, Ring + 40., Bearing, Size);
		const FVector2D Middle = Polar(Bearing, Ring + 40.), Ahead = (Middle - FVector2D(X, Y)).GetSafeNormal() * (205. * Size), Aside(-Ahead.Y, Ahead.X);
		Bar(Middle + Ahead + Aside, Middle + Ahead - Aside, 1200.f);
		Bar(Middle - Ahead + Aside, Middle - Ahead - Aside, 1200.f);
		Bar(Middle + Ahead + Aside, Middle - Ahead + Aside, 1200.f);
		Bar(Middle + Ahead - Aside, Middle - Ahead - Aside, 1200.f);
	};
	// The door is at the origin and the body lies behind it.
	auto Tent = [&](const TCHAR* Name, double Bearing, double Reach, double Faces, double Size, double Half, double Deep)
	{
		Put(Name, Bearing, Reach, Faces, Size, false);
		const FVector2D Door = Polar(Bearing, Reach), Out = Polar(Faces, 1.) - FVector2D(X, Y), Aside(-Out.Y, Out.X);
		const FVector2D Left = Aside * (Half * Size), Back = Out * (-Deep * Size);
		Bar(Door + Left + Back * .06, Door + Left + Back, 210.f);
		Bar(Door - Left + Back * .06, Door - Left + Back, 210.f);
		Bar(Door + Left + Back, Door - Left + Back, 230.f);
	};
	auto Lookout = [&](double Bearing, double Size)
	{
		const double Reach = Ring - 235.;
		Put(TEXT("gallows_lookout"), Bearing, Reach, Bearing, Size, false);
		const FVector2D Middle = Polar(Bearing, Reach), Ahead = (Middle - FVector2D(X, Y)).GetSafeNormal() * (133. * Size), Aside(-Ahead.Y, Ahead.X);
		for (double S : { -1., 1. }) for (double T : { -1., 1. }) AddTree(Soil(Middle + Ahead * S + Aside * T), 24.f, 410.f);
	};
	if (Lookouts) { Lookout(TowerAt, 1.); Lookout(BackTower, .92); }
	else { Tower(TowerAt, .92); Tower(BackTower, .80); }
	for (double Side : { -1., 1. })
	{
		// Spare stakes heaped on both sides of the way in, their points to the road.
		if (Put(TEXT("gallows_stakepile"), Side * 15.8, 2390., Side * 64. + (Side > 0. ? 0. : 189.), 1., false))
		{
			const FVector2D Heap = Polar(Side * 15.8, 2390.), Lie = Polar(Side * 64. + (Side > 0. ? 0. : 189.) + 90., 1.) - FVector2D(X, Y);
			Bar(Heap - Lie * 150., Heap + Lie * 150., 85.f);
		}
		else Put(TEXT("gallows_spikes_a"), Side * 17., 2180., Side * 22.);
		Put(TEXT("gallows_spikes_a"), Side * 29., 2140., Side * 34.);
		Put(TEXT("gallows_spikes_b"), Side * 39., 2120., Side * 47.);
		const FVector Foot = Soil(Polar(Side * 11.6, 1930.));
		Set(TEXT("gallows_torch"), Foot, FRotator(0., Side * 40., 0.), FVector(1.), false);
		// The model has its own flame in the basket.
		StreetLight(Foot + FVector(0., 0., 215.));
		StreetLights.Last()->SetSourceRadius(12.f);
	}

	// Tents with their backs to the stakes. The way to the back gate stays open.
	Tent(TEXT("gallows_tent_a"), 162., 905., 343., .92, 205., 630.);
	const TCHAR* Torn = Model(TEXT("gallows_tent_torn")) ? TEXT("gallows_tent_torn") : TEXT("gallows_tent_a");
	Tent(Torn, 122., 900., 300., .97, 205., 630.);
	Tent(TEXT("gallows_tent_b"), 238., 960., 56., 1., 240., 480.);
	Tent(Torn, 306., 930., 124., .90, 205., 630.);

	// The yard.
	const FVector Hearth = Soil(Polar(0., 60.));
	Set(TEXT("gallows_firepit"), Hearth, FRotator(0., Front + 24., 0.), FVector(1.), true);
	Flame(Hearth + FVector(0., 0., 15.), 1.05f);
	const FVector Kettle = Soil(Polar(74., 760.));
	Set(TEXT("camp_pot"), Kettle, FRotator(0., Front + 70., 0.), FVector(1.), true);
	Flame(Kettle + FVector(0., 0., 11.), .52f);
	for (const double Bearing : { 62., 150., 290. })
	{
		const FVector2D At = FVector2D(Hearth) + (Polar(Bearing, 265.) - FVector2D(X, Y));
		Set(TEXT("camp_log"), Soil(At, -3.), FRotator(0., Front + Bearing - 90., 0.), FVector(1.), true);
	}
	Put(TEXT("camp_rack"), 338., 1180., 160.);
	Put(TEXT("camp_rack"), 34., 1330., 214., .95);
	Put(TEXT("camp_stores"), 82., 1330., 250.);
	Put(TEXT("camp_stores"), 22., 1290., 205., .93);
	Put(TEXT("gallows_stores"), 98., 1270., 262.);
	Put(TEXT("gallows_stores"), 284., 1360., 106.);
	Put(TEXT("camp_strongbox"), 231., 1160., 52.);
	Put(TEXT("camp_banner"), 222., 860., 52., 1., false);
	Put(TEXT("camp_banner"), 15.8, 1560., 8., 1.06, false);
	// A covered wagon by the back gate, a tipped cart, and what nobody has picked up.
	if (Put(TEXT("gallows_wagon"), 180., 1330., 0., 1., false))
		for (double Side : { -3.4, 3.4 }) Bar(Polar(180. + Side * 1.13, 1165.), Polar(180. + Side * .88, 1495.), 230.f);
	if (Put(TEXT("gallows_cart"), 50., 1000., 130., 1., false))
	{
		const FVector2D Cart = Polar(50., 1000.), Long = Polar(130., 1.) - FVector2D(X, Y), Axle(-Long.Y, Long.X);
		for (double Side : { -1., 1. }) Bar(Cart + Axle * (Side * 48.) - Long * 70., Cart + Axle * (Side * 48.) + Long * 70., 110.f);
	}
	for (const FVector& Mess : { FVector(1., 2210., 20.), FVector(351., 1330., 140.), FVector(15., 830., 75.), FVector(197., 1480., 200.), FVector(332., 560., 300.), FVector(258., 1060., 45.), FVector(139., 1530., 110.) })
		Put(TEXT("gallows_litter"), Mess.X, Mess.Y, Mess.Z, 1., false);
	if (TownSmoke) TownSmoke->AddInstance(FTransform(FRotator(0., 70., 0.), Hearth + FVector(0., 0., 105.), FVector(1.)), true);
	for (const FVector2D& Bed : { FVector2D(140., 690.), FVector2D(177., 560.), FVector2D(112., 560.), FVector2D(286., 800.) })
		Set(TEXT("camp_bedroll"), Soil(Polar(Bed.X, Bed.Y), .5), FRotator(0., Front + Bed.X + 80. + .1 * Bed.Y, 0.), FVector(1.), false);

	// No meadow plants in the yard.
	const FVector Middle(X, Y, 0.), Half(1050., 1050., 1.e6);
	FarmClearings.Emplace(Middle - Half, Middle + Half);

	// The sward reads the road mask: nothing above 180 or so, short and thin from 40 up. The woods are sown already.
	const double Far = FVector2D(RoadX - X, RoadY - Y).Size();
	for (double Along = -2200.; Along <= Far; Along += 140.) for (double Across = -2200.; Across <= 2200.; Across += 140.)
	{
		const FVector2D At = Spot(Along, Across);
		const double Wear = Trodden(At);
		if (Wear < .08) continue;
		uint8& Mark = RoadMask[DBFrontier::Index(At.X, At.Y)];
		Mark = FMath::Max(Mark, uint8(FMath::RoundToInt(FMath::Lerp(40., 215., FMath::SmoothStep(.1, .62, Wear)))));
	}

	auto* Mire = DBAssets::Find<UMaterialInterface>(TEXT("World/Gallows/Materials/M_fort_mud"));
	if (auto* Earth = Mire ? Mire : DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart")))
	{
		auto* Yard = NewObject<UProceduralMeshComponent>(this);
		Yard->SetupAttachment(RootComponent);
		Yard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Yard->SetCastShadow(false);
		Yard->SetCullDistance(15500);
		Yard->RegisterComponent();
		const FVector Origin = Soil(FVector2D(X, Y));
		Yard->SetWorldLocation(Origin);
		constexpr double Step = 36., Low = -1700., Wide = 1700.;
		const double High = FVector2D(RoadX - X, RoadY - Y).Size() + 60.;
		const int32 NX = FMath::CeilToInt((High - Low) / Step), NY = FMath::CeilToInt(2. * Wide / Step);
		TArray<FVector> Points, Normals;
		TArray<FVector2D> UV;
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		TArray<uint8> Laid;
		for (int32 I = 0; I <= NX; ++I) for (int32 J = 0; J <= NY; ++J)
		{
			const FVector2D Local(Low + I * Step, -Wide + J * Step), At = Spot(Local.X, Local.Y);
			const double Grit = FMath::PerlinNoise2D(At * .037), Patch = FMath::PerlinNoise2D(At * .006), Wear = Trodden(At);
			const FMud Mud = Churned(At, Wear);
			Points.Add(Soil(At, Mire ? 1.7 + Mud.Rise : 1.8 + .9 * Grit) - Origin);
			Normals.Add(FVector(Elevation(At.X - 60., At.Y) - Elevation(At.X + 60., At.Y), Elevation(At.X, At.Y - 60.) - Elevation(At.X, At.Y + 60.), 120.).GetSafeNormal());
			Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
			UV.Add(Local / 273.);
			if (Mire)	// M_fort_mud: shade, damp, standing water, coverage.
				Colours.Add(FColor(Shade(.80 + .22 * Patch + .10 * Grit), Shade(Mud.Damp), Shade(Mud.Water), Shade(Wear * (1.02 + .55 * Patch + .25 * Grit))));
			// M_Cart: damp soil, grassy shoulder, loose stones, coverage.
			else Colours.Add(FColor(Shade(.24 + .34 * Patch + .14 * Grit), Shade(1.15 - 1.5 * Wear), Shade(.16 + .7 * Grit), Shade(1.35 * Wear * (.62 + .16 * Grit))));
			Laid.Add(Wear > .02);
		}
		for (int32 I = 0; I < NX; ++I) for (int32 J = 0; J < NY; ++J)
		{
			const int32 A = I * (NY + 1) + J, B = A + NY + 1;
			if (Laid[A] + Laid[A + 1] + Laid[B] + Laid[B + 1]) Faces.Append({ A, A + 1, B, B, A + 1, B + 1 });
		}
		Yard->CreateMeshSection(0, Points, Faces, Normals, UV, Colours, Tangents, false);
		Yard->SetMaterial(0, Earth);
	}
	UE_LOG(LogTemp, Display, TEXT("Outlaw camp: %d pieces at %s, missing: %s"), Built, *Hearth.ToString(), Missing.IsEmpty() ? TEXT("none") : *FString::Join(Missing, TEXT(", ")));
}
