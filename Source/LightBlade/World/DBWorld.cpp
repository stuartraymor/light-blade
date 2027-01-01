#include "World/DBWorld.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "EngineUtils.h"
#include "World/DBDaylight.h"
#include "World/DBDeepwood.h"
#include "World/DBFrontierLayout.h"
#include "World/DBOutlawCamp.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<float> RoomEye(TEXT("db.Rooms.Eye"),.95f,TEXT("How many stops the eye opens inside a house by day"));
}

int ADBWorld::NearbyLocal(const FVector& Here) const
{
	int Closest=INDEX_NONE;
	double Best=FMath::Square(310.);
	for(int I=0;I<LocalPositions.Num();++I)
	{
		const double Range=FVector::DistSquared(Here,LocalPositions[I]);
		if(Range<Best && LocalNames.IsValidIndex(I) && LocalLines.IsValidIndex(I))
		{
			Best=Range;
			Closest=I;
		}
	}
	return Closest;
}

ADBWorld::ADBWorld()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ground = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ground"));
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	for (USceneComponent* Part : TArray<USceneComponent*>{ Ground, Sun, Sky, Atmosphere, Fog, Post })
	{
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
	}
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sun->SetAtmosphereSunLight(true);
	Sky->bLowerHemisphereIsBlack = false; // light bounced from the ground, so shaded sides stay readable
	Sun->DynamicShadowDistanceMovableLight = 6000.f;
	Post->bUnbound = true;
}

void ADBWorld::Build()
{
	bFrontier = GetWorld()->GetMapName().EndsWith(TEXT("Frontier"));
	if (bFrontier)
	{
		// Road lantern ironwork receives the sky key, but not its own
		// unshadowed point light a few centimetres from the metal.
		Sun->SetLightingChannels(true,true,false);
		bCinematicSky=FParse::Param(FCommandLine::Get(),TEXT("CinematicFrontier"));
		const bool Fast=FParse::Param(FCommandLine::Get(),TEXT("FastFrontier"));
		CloudShade=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CloudShade"));
		// The moving mask needs its Slant input. An older import has none and stays as it is.
		if(auto* Mask=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CloudDrift"))) CloudShadow=UMaterialInstanceDynamic::Create(Mask,this);
		if(auto* Dome=DBAssets::Find<UMaterialInterface>(TEXT("World/M_SkyCycle"))) SkyDome=UMaterialInstanceDynamic::Create(Dome,this);
		Sun->SetLightFunctionFadeDistance(115000.f);
		Sun->SetLightFunctionDisabledBrightness(.79f);
		DayDome=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CloudbankDay"));
		NightDome=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CloudbankNight"));
		if (DayDome && NightDome)
		{
			// Camera-vector sampling keeps the distant cloud layer fixed as the player moves.
			Cloudbank=NewObject<UStaticMeshComponent>(this);
			Cloudbank->SetupAttachment(RootComponent);
			Cloudbank->SetStaticMesh(DBAssets::Shape(TEXT("Sphere")));
			Cloudbank->SetMaterial(0,DayDome);
			Cloudbank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Cloudbank->SetCastShadow(false);
			// The painted sky is a closed ball. Traced light must not take it for a
			// ceiling, or no sky light reaches the ground.
			Cloudbank->bAffectDynamicIndirectLighting=false;
			Cloudbank->bAffectDistanceFieldLighting=false;
			Cloudbank->bVisibleInRayTracing=false;
			// The backdrop reaches 26.52 km from the origin. From any playable
			// corner (5.71 km out), even the opposite ridge must stay in fog.
			// Beyond that, leave the panorama's own atmosphere untouched.
			constexpr float SkyRadiusCm=4300000.f;
			Cloudbank->SetRelativeScale3D(FVector(SkyRadiusCm/50.f));
			Fog->SetFogCutoffDistance(3400000.f);
			Cloudbank->RegisterComponent();
		}
		else if (!Fast)
		{
			auto* Clouds=NewObject<UVolumetricCloudComponent>(this);
			Clouds->SetupAttachment(RootComponent);
			Clouds->SetMaterial(LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")));
			Clouds->SetLayerBottomAltitude(1.4f);
			Clouds->SetLayerHeight(4.2f);
			Clouds->SetViewSampleCountScale(bCinematicSky?.78f:.38f);
			Clouds->SetShadowViewSampleCountScale(.32f);
			Clouds->SetReflectionViewSampleCountScale(.24f);
			Clouds->RegisterComponent();
		}
		Sun->SetDynamicShadowDistanceMovableLight(bCinematicSky?8100:5400);
		Sun->SetDynamicShadowCascades(bCinematicSky?3:2);
		Sun->SetLightSourceAngle(bCinematicSky ? 1.1f : 2.4f);
		Sun->SetEnableLightShaftOcclusion(bCinematicSky);
		// Fine contact shadows seat grass, roots and boots on the ground.
		// Hearthhaven Training Square has shadows with a clear edge, not a soft one.
		if(bCinematicSky) { Sun->ContactShadowLength=.022f; Sun->ShadowSharpen=.35f; Sun->MarkRenderStateDirty(); }
		Fog->SetVolumetricFog(bCinematicSky);
		Fog->SetVolumetricFogDistance(13800.f);
		Fog->SetVolumetricFogScatteringDistribution(.58f);
		Fog->SetVolumetricFogExtinctionScale(1.35f);
		Fog->SetFogHeightFalloff(.045f);
		Fog->SetSecondFogHeightFalloff(1.6f);
		Fog->SetSecondFogHeightOffset(160.f);
		Fog->SetFogMaxOpacity(.89f);
		Fog->SetStartDistance(850);
		Fog->SetDirectionalInscatteringExponent(7);
		Fog->SetDirectionalInscatteringStartDistance(1500);
		PrepareGreatCard();
		BuildFrontier();
		return;
	}
	BuildGround();
	BuildCity();
	BuildLamps();
	BuildPlants();
}

void ADBWorld::BuildGround()
{
	// One strip for each surface, so each can have its own material.
	struct FStrip { float From, To; const TCHAR* Material; };
	const FStrip Strips[] = {
		{ DBPath::YardX - 2500.f, 200.f, TEXT("cobblestone") },
		{ 200.f, DBPath::TrailX, TEXT("grass_ground") },
		{ DBPath::TrailX, DBPath::EndX + 4000.f, TEXT("forest_ground") },
	};
	constexpr float Step = 200.f, Half = 6000.f;
	int32 Section = 0;

	auto AddGrid = [&](float From, float To, float Side, float SideStep, float Lift, const TCHAR* Material, bool bFollow)
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<FColor> Colours;
		const int32 NX = FMath::CeilToInt((To - From) / Step), NY = FMath::CeilToInt(2 * Side / SideStep);
		for (int32 I = 0; I <= NX; ++I)
		{
			for (int32 J = 0; J <= NY; ++J)
			{
				const float X = FMath::Min(From + I * Step, To);
				const float Y = -Side + J * SideStep + (bFollow ? DBPath::CentreY(X) : 0.f);
				Points.Add(FVector(X, Y, DBPath::Height(X, Y) + Lift));
				const float DX = DBPath::Height(X + 50.f, Y) - DBPath::Height(X - 50.f, Y);
				const float DY = DBPath::Height(X, Y + 50.f) - DBPath::Height(X, Y - 50.f);
				Normals.Add(FVector(-DX, -DY, 100.f).GetSafeNormal());
				UV.Add(FVector2D(X, Y) / 300.f);
				// The path fades out at its sides instead of ending in a line.
				Colours.Add(FColor(255, 255, 255, bFollow && (J == 0 || J == NY) ? 0 : 255));
				Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
				if (I < NX && J < NY)
				{
					const int32 A = I * (NY + 1) + J, B = A + NY + 1;
					Triangles.Append({ A, A + 1, B, B, A + 1, B + 1 });
				}
			}
		}
		Ground->CreateMeshSection(Section, Points, Triangles, Normals, UV, Colours, Tangents, false);
		Ground->SetMaterial(Section++, DBAssets::Material(Material));
	};

	for (const FStrip& Strip : Strips) AddGrid(Strip.From, Strip.To, Half, 200.f, 0.f, Strip.Material, false);
	AddGrid(200.f, DBPath::EndX, 240.f, 80.f, 2.f, TEXT("path"), true); // the worn path itself
}

void ADBWorld::Block(const FVector& Centre, const FVector& Size, const FString& Material)
{
	// Built by hand so that the stones keep their size on every wall, whatever its shape.
	TArray<FVector> Points, Normals;
	TArray<FVector2D> UV;
	TArray<int32> Triangles;
	TArray<FProcMeshTangent> Tangents;
	const FVector Half = Size * 0.5f;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		for (float Sign : { -1.f, 1.f })
		{
			FVector Normal = FVector::ZeroVector;
			Normal[Axis] = Sign;
			const FVector Up = Axis == 2 ? FVector::ForwardVector : FVector::UpVector;
			const FVector Across = FVector::CrossProduct(Up, Normal);
			const int32 First = Points.Num();
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const float A = Corner == 0 || Corner == 3 ? -1.f : 1.f, B = Corner < 2 ? -1.f : 1.f;
				const FVector At = (Normal + Across * A + Up * B) * Half;
				Points.Add(At);
				Normals.Add(Normal);
				Tangents.Add(FProcMeshTangent(Across, false));
				UV.Add(FVector2D((At + Centre) | Across, -((At + Centre) | Up)) / 900.f);
			}
			Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
		}
	}
	UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(this);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetupAttachment(RootComponent);
	Part->SetRelativeLocation(Centre);
	Part->RegisterComponent();
	Part->CreateMeshSection(0, Points, Triangles, Normals, UV, TArray<FColor>(), Tangents, false);
	Part->SetMaterial(0, DBAssets::Material(Material));
}

void ADBWorld::BuildCity()
{
	const float West = DBPath::YardX - 1700.f;
	// The gate is 9 m wide in a wall that closes the yard.
	for (int32 Side : { -1, 1 })
	{
		Block(FVector(0.f, Side * 1300.f, 400.f), FVector(180.f, 1700.f, 800.f), TEXT("castle_wall"));
		Block(FVector(0.f, Side * 560.f, 550.f), FVector(420.f, 260.f, 1100.f), TEXT("castle_wall"));
		Block(FVector(West * 0.5f, Side * 2050.f, 350.f), FVector(-West, 200.f, 700.f), TEXT("castle_wall"));
	}
	Block(FVector(0.f, 0.f, 780.f), FVector(200.f, 900.f, 240.f), TEXT("castle_wall"));
	Block(FVector(West, 0.f, 350.f), FVector(200.f, 4200.f, 700.f), TEXT("castle_wall"));

	const FVector Hearth = HearthLocation();
	Place(TEXT("stone_fire_pit"), TEXT("Cylinder"), FVector(140.f, 140.f, 50.f), FTransform(Hearth), 0.f);
	Obstacles.Add({ FVector2D(Hearth), 90.f });
	UPointLightComponent* Fire = NewObject<UPointLightComponent>(this);
	Fire->SetMobility(EComponentMobility::Movable);
	Fire->SetupAttachment(RootComponent);
	Fire->SetRelativeLocation(Hearth + FVector(0.f, 0.f, 110.f));
	Fire->SetLightColor(FLinearColor(1.f, 0.48f, 0.18f));
	Fire->SetIntensityUnits(ELightUnits::Lumens);
	Fire->SetIntensity(900.f);
	Fire->SetAttenuationRadius(1600.f);
	Fire->SetCastShadows(false);
	Fire->RegisterComponent();
}

void ADBWorld::BuildLamps()
{
	LampSpots = DBPath::Lamps();
	LampSpots.Add(FVector(-700.f, 700.f, 0.f));
	LampSpots.Add(FVector(-1600.f, -1300.f, 0.f));
	for (const FVector& Spot : LampSpots)
	{
		Place(TEXT("pole"), TEXT("Cylinder"), FVector(10.f, 10.f, 260.f), FTransform(FRotator::ZeroRotator, Spot, FVector(1.f, 1.f, 1.75f)), 12000.f);
		Place(TEXT("wooden_lantern_01"), TEXT("Sphere"), FVector(30.f), FTransform(Spot + FVector(0.f, 0.f, 262.f)), 12000.f);
		Obstacles.Add({ FVector2D(Spot), 12.f });

		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(Spot + FVector(0.f, 0.f, 290.f));
		Light->SetLightColor(FLinearColor::FromSRGBColor(FColor(0xe6, 0xa6, 0x64)));
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetAttenuationRadius(1100.f);
		Light->SetCastShadows(false);
		Light->MaxDrawDistance = 9000.f;
		Light->MaxDistanceFadeRange = 1500.f;
		Light->RegisterComponent();
		LampLights.Add(Light);
	}
}

void ADBWorld::Place(const FString& Model, const TCHAR* Fallback, const FVector& FallbackSize, const FTransform& At, float CullDistance)
{
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Batch = Batches.FindOrAdd(Model);
	if (!Batch)
	{
		UStaticMesh* Mesh = DBAssets::Mesh(Model);
		Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batch->SetMobility(EComponentMobility::Movable);
		Batch->SetupAttachment(RootComponent);
		Batch->SetStaticMesh(Mesh ? Mesh : DBAssets::Shape(Fallback));
		if (!Mesh) Batch->ComponentTags.Add(TEXT("LightBladeFallback"));
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (CullDistance > 0.f) Batch->SetCullDistances(static_cast<int32>(CullDistance * 0.8f), static_cast<int32>(CullDistance));
		if (CullDistance > 0.f && CullDistance < 5000.f) Batch->SetCastShadow(false);
		Batch->RegisterComponent();
	}
	FTransform Final = At;
	if (Batch->ComponentHasTag(TEXT("LightBladeFallback")))
	{
		Final.SetScale3D(At.GetScale3D() * FallbackSize / 100.f);
		Final.AddToTranslation(FVector(0.f, 0.f, At.GetScale3D().Z * FallbackSize.Z * 0.5f));
	}
	Batch->AddInstance(Final);
}

void ADBWorld::BuildPlants()
{
	FRandomStream Random(4177);
	auto Turned = [&Random](const FVector& At, float Low, float High)
	{
		return FTransform(FRotator(0.f, Random.FRandRange(0.f, 360.f), 0.f), At, FVector(Random.FRandRange(Low, High)));
	};

	for (float X = 1200.f; X < DBPath::EndX + 3500.f;)
	{
		const DBPath::EZone Zone = DBPath::ZoneAt(X);
		const float Thickness = FMath::GetMappedRangeValueClamped(FVector2D(DBPath::TrailX, DBPath::ForestX), FVector2D(0.15f, 1.f), X);
		X += Zone == DBPath::EZone::Farmland ? 900.f : FMath::Lerp(420.f, 150.f, Thickness);
		const float Inner = Zone == DBPath::EZone::Farmland ? 2400.f : FMath::Lerp(700.f, 380.f, Thickness);
		const float Side = (Random.FRand() < 0.5f ? -1.f : 1.f) * FMath::Lerp(Inner, 4800.f, FMath::Square(Random.FRand()));
		const FVector Spot = DBPath::OnGround(X, Side);
		const bool bFir = Random.FRand() < 0.45f;
		const float Scale = Random.FRandRange(0.8f, 1.2f);
		Place(FString::Printf(TEXT("%s%d"), bFir ? TEXT("fir") : TEXT("oak"), Random.RandRange(0, 2)), bFir ? TEXT("Cone") : TEXT("Cylinder"),
			bFir ? FVector(500.f, 500.f, 2500.f) : FVector(110.f, 110.f, 1500.f),
			FTransform(FRotator(0.f, Random.FRandRange(0.f, 360.f), 0.f), Spot - FVector(0.f, 0.f, 15.f), FVector(Scale)), 16000.f);
		Obstacles.Add({ FVector2D(Spot), (bFir ? 55.f : 95.f) * Scale });

		if (Thickness > 0.3f && Random.FRand() < 0.35f)
		{
			const FVector Rock = DBPath::OnGround(X, (Random.FRand() < 0.5f ? -1.f : 1.f) * Random.FRandRange(420.f, 1500.f));
			const float RockScale = Random.FRandRange(0.5f, 1.f);
			Place(TEXT("boulder_01"), TEXT("Sphere"), FVector(160.f, 160.f, 110.f), Turned(Rock, RockScale, RockScale), 9000.f);
			Obstacles.Add({ FVector2D(Rock), 85.f * RockScale });
		}
	}

	const float Sides[] = { -1.f, 1.f };
	for (float X = 900.f; X < DBPath::EndX; X += 60.f)
	{
		const DBPath::EZone Zone = DBPath::ZoneAt(X);
		for (float Side : Sides)
		{
			const float Off = Side * FMath::Lerp(200.f, 2600.f, FMath::Square(Random.FRand()));
			const FVector Spot = DBPath::OnGround(X + Random.FRandRange(-30.f, 30.f), Off);
			if (Zone == DBPath::EZone::Farmland && FMath::Abs(Off) > 700.f) Place(TEXT("wheat"), TEXT("Cone"), FVector(40.f, 40.f, 95.f), Turned(Spot, 0.9f, 1.3f), 4500.f);
			else if (Zone == DBPath::EZone::Forest && Random.FRand() < 0.4f) Place(TEXT("fern_02"), TEXT("Cone"), FVector(60.f, 60.f, 40.f), Turned(Spot, 0.8f, 1.4f), 4000.f);
			else Place(Random.FRand() < 0.5f ? TEXT("grass0") : TEXT("grass1"), TEXT("Cone"), FVector(35.f, 35.f, 30.f), Turned(Spot, 0.8f, 1.5f), 3500.f);
		}
	}
}

void ADBWorld::SetNight(bool bInNight)
{
	if (!bFrontier) bNight = bInNight;
	for (UPointLightComponent* Light : LampLights) Light->SetIntensity(bInNight ? 1200.f : 800.f);
	if (!bFrontier)
	{
		Sun->SetRelativeRotation(bNight ? FRotator(-38.f, 140.f, 0.f) : FRotator(-36.f, 60.f, 0.f));
		Sun->SetIntensity(bNight ? 0.20f : 4.8f);
		Sun->SetLightColor(bNight ? FLinearColor(0.45f, 0.72f, 0.78f) : FLinearColor(1.f, 0.94f, 0.78f));
		Sky->SetIntensity(bNight ? 4.5f : 3.6f);
		Sky->SetLightColor(bNight ? FLinearColor(0.58f, 0.76f, 0.82f) : FLinearColor(1.f, 0.98f, 0.90f));
		Fog->SetFogInscatteringColor(bNight ? FLinearColor(0.003f, 0.009f, 0.008f) : FLinearColor(0.52f, 0.58f, 0.50f));
	}
	PrepareGrade();
	if (bFrontier)
	{
		SetHour(bInNight ? DBDaylight::FixedNight : DBDaylight::FixedDay);
		return;
	}
	Sky->RecaptureSky();
	UpdateZone(0.f, 1000.f);
}

void ADBWorld::PrepareGrade()
{
	FPostProcessSettings& Settings = Post->Settings;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = AEM_Manual;
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureBias = true;
	Settings.bOverride_BloomIntensity = true;
	Settings.BloomIntensity = 0.65f;
	Settings.bOverride_MotionBlurAmount = true;
	Settings.MotionBlurAmount = 0.f;
	Settings.bOverride_ColorSaturation = true;
	Settings.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.95f);
	if (bFrontier)
	{
		// ApplyDaylight sets the values as the hours pass. Broad, strong
		// occlusion blackens thin grass and the gaps between pack straps.
		// Keep a short contact shadow at native resolution.
		Settings.bOverride_ColorContrast=true;
		Settings.bOverride_ColorGammaShadows=true;
		Settings.bOverride_ColorGainShadows=true;
		Settings.bOverride_ColorGainMidtones=true;
		Settings.bOverride_ColorGainHighlights=true;
		Settings.bOverride_AmbientOcclusionIntensity=true;
		Settings.bOverride_AmbientOcclusionRadius=true;
		Settings.AmbientOcclusionRadius=bCinematicSky ? 112.f : 76.f;
		Settings.bOverride_VignetteIntensity=true;
		// Lifts shaded cloaks and walls and holds the bright cloud, while each
		// stone and fold keeps its own contrast, as a painter would.
		Settings.bOverride_LocalExposureHighlightContrastScale=bCinematicSky;
		Settings.bOverride_LocalExposureShadowContrastScale=bCinematicSky;
		Settings.bOverride_LocalExposureDetailStrength=bCinematicSky;
	}
}

void ADBWorld::UpdateZone(float HeroX, float DeltaSeconds)
{
	const float Blend = 1.f - FMath::Exp(-DeltaSeconds * 0.8f);
	float Moor=0.f, Hollowpine=0.f;
	if (bFrontier) UpdateResidents();
	if (bFrontier && GetWorld()->GetFirstPlayerController())
	{
		const APawn* Pawn=GetWorld()->GetFirstPlayerController()->GetPawn();
		if(Pawn)
		{
			UpdateWildlife(DeltaSeconds);
			const FVector At=Pawn->GetActorLocation();
			// A wet lowland mist softens the distant ranks on Blackthorn Moor.
			// Fade at the watershed instead of switching at the travel marker.
			if(Stops.IsValidIndex(27))
				Moor=1.f-float(FMath::SmoothStep(9200.,16500.,FVector::Dist2D(At,Stops[27].Position)));
			// The same low sky and wet air hang over the gallows fort.
			if(Stops.IsValidIndex(28))
				Moor=FMath::Max(Moor,1.f-float(FMath::SmoothStep(13500.,24000.,FVector::Dist2D(At,Stops[28].Position))));
			// The open canopy around the horde receives direct sunlight.
			if(Stops.IsValidIndex(26))
				Hollowpine=1.f-float(FMath::SmoothStep(7200.,14100.,FVector::Dist2D(At,Stops[26].Position)));
			// Sunlit, colourful towns against the gloom outside them.
			double Outside=FVector::Dist2D(At,FVector(225474,23718,0))-5500.;
			for(int32 I=17;I<FMath::Min(Stops.Num(),20);++I) Outside=FMath::Min(Outside,FVector::Dist2D(At,Stops[I].Position)-7000.);
			TownWeight=FMath::Lerp(TownWeight,1.f-float(FMath::SmoothStep(-1500.,2500.,Outside)),Blend);
			UpdateArenas(At,DeltaSeconds);
			ShadeDeepwood(At,Blend);
			HauntDeepwood(At,DeltaSeconds);
			UpdateNightMarch(At,DeltaSeconds);
			// In the crowded lairs a beast can still stand right at the lens.
			// Leave it out of this one view, as the hero is at a wall.
			if(APlayerController* Viewer=GetWorld()->GetFirstPlayerController(); Viewer->PlayerCameraManager)
			{
				Viewer->HiddenActors.RemoveAll([](const AActor* Item){ return Item && Item->IsA<ADBMonster>(); });
				if(DBDeepwood::Depth(At)>.015 && HasDeepwood())
				{
					const FVector Lens=Viewer->PlayerCameraManager->GetCameraLocation();
					for(TActorIterator<ADBMonster> It(GetWorld());It;++It)
						if(FVector::DistSquared2D(It->GetActorLocation(),Lens)<FMath::Square(125.) &&
							FMath::Abs(It->GetActorLocation().Z-Lens.Z)<230.) Viewer->HiddenActors.Add(*It);
				}
			}
			// A town has its own contrast and cloud shadow, so set those again too.
			if(FMath::Abs(TownWeight-AppliedTown)>.015f) ApplyDaylight();
			else if(OpenAir.Night>.01f && FMath::Abs(ForestWeight-AppliedForest)>.03f) LayDaylight(FMath::GridSnap(CanopyShade,1.f/64.f));
			UpdateRooms(*const_cast<APawn*>(Pawn),DeltaSeconds);
			UpdateHandLantern(*Pawn,DeltaSeconds);
			const float Snow=SnowMask.IsEmpty() ? 0.f : SnowMask[DBFrontier::Index(At.X,At.Y)]/255.f;
			ColdAir=FMath::Lerp(ColdAir,FMath::Max(HighWeight,Snow),Blend*.5f);
			UpdateWindowGlow(At,DeltaSeconds);
			MoorAir=FMath::Lerp(MoorAir,Moor,Blend*.5f);
			CampAir=FMath::Lerp(CampAir,DBOutlawCamp::Gloom(At),Blend*.5f);
			UpdateRain();
			UpdateFires(At);
			if (bNight) UpdateStreetLights(At);
			// Follow the terrain smoothly, snapping only across fast travel.
			const double Here=Fog->GetComponentLocation().Z, Goal=At.Z-190.;
			const double Height=FMath::Abs(Goal-Here)>600. ? Goal : FMath::Lerp(Here,Goal,1.-FMath::Exp(-3.*DeltaSeconds));
			if(FMath::Abs(Goal-Here)>1.5) Fog->SetWorldLocation(FVector(0,0,Height));
		}

	}
	// Component setters dirty the fog render state. Keep the simulation
	// continuous but skip changes below the visible density resolution.
	auto DensityStep=[](float Value){return FMath::GridSnap(Value,.0001f);};
	if (bFrontier)
	{
		// Each zone has a day and a night value. Slide between them with the sky.
		const float Dark=OpenAir.Dark();
		const float DayZone=-HighWeight*.48f+ForestWeight*.59f-Hollowpine*.69f-CanopyShade*.34f
			+(bCinematicSky ? .16f*CanopyShade-.62f*WoodTone*(1.f-CanopyShade)+WoodRise*WoodOuter() : 0.f);
		// Under the crowns the eye opens to the forest's own faint light, which
		// ShadeDeepwood sets. Open country keeps the exposure of the clock.
		const float NightZone=FMath::Lerp(ForestWeight*.10f,2.05f-ForestWeight*.14f-OpenAir.Exposure,CanopyShade)+WoodLift
			+(bCinematicSky ? .35f*TownWeight*OpenAir.Night*(1.f-CanopyShade)*(1.f-.6f*ColdAir) : 0.f); // Hearthhaven at Night reads to its far walls
		// Indoors the eye opens by day. At night a lit room is brighter than the street already.
		// No eye opens under the camp's low sky: the wood's own daytime lift is taken back there.
		const float Target=OpenAir.Exposure-CampAir*FMath::Max(0.f,DayZone)*(1.f-Dark)+FMath::Lerp(DayZone,NightZone,Dark)+(Indoors*RoomEye.GetValueOnGameThread()+ArenaEyes()+.08f*HardLight())*(1.f-Dark)+ArenaAir().Eye+GreatCardEye();
		// Separate successive ridges in open country without increasing the
		// mist at eye level in the woods. Pool the extra night haze low on
		// Hollowpine Road, behind the first rank of creatures.
		const float Air=FMath::Lerp((.024f+ForestWeight*.051f+Moor*.016f)*(1.f-.45f*HardLight()),.053f+ForestWeight*.076f+Moor*.018f,Dark);
		// Dew rises into a thin ground mist while the sun is on the horizon.
		const float Low=FMath::Lerp(.002f+ForestWeight*.024f+Moor*.028f,FMath::Lerp(.092f*(1.f-.6f*TownWeight),.063f,CanopyShade)+ForestWeight*.19f+Moor*.084f+Hollowpine*.045f,Dark)
			+OpenAir.Twilight*(1.f-ForestWeight)*.034f+Weather.Mist*.085f+Weather.Rain*.02f+StalkMist*(1.f-CanopyShade)*.10f;
		// Stepping out of the trees into daylight should be felt within a second.
		const float Quick=1.f-FMath::Exp(-DeltaSeconds*FMath::Lerp(2.2f,.8f,Dark));
		Exposure=FMath::Lerp(Exposure,Target,Quick);
		FogDensity=FMath::Lerp(FogDensity,ArenaAir().Thin*Air*(1.f-.22f*CampAir*(1.f-Dark))*(1.f+.75f*Weather.Mist+.55f*Weather.Rain-.25f*FMath::Max(0.f,-Weather.Cloud)+.45f*StalkMist)+HighWeight*.003f,Blend);
		GroundMist=FMath::Lerp(GroundMist,ArenaAir().Thin*Low,Blend);
		Fog->SetSecondFogDensity(DensityStep(GroundMist));
	}
	else
	{
		const float Deep=FMath::GetMappedRangeValueClamped(FVector2D(DBPath::TrailX,DBPath::ForestX+2000.f),FVector2D(0.f,1.f),HeroX);
		Exposure=FMath::Lerp(Exposure,bNight?FMath::Lerp(2.3f,3.8f,Deep):FMath::Lerp(.35f,-.35f,Deep),Blend);
		FogDensity=FMath::Lerp(FogDensity,FMath::Lerp(.010f,.07f,Deep),Blend);
	}
	Fog->SetFogDensity(DensityStep(FogDensity));

	Post->Settings.AutoExposureBias = Exposure;
	if (bFrontier) Post->Settings.VignetteIntensity=FMath::Lerp(.17f+ForestWeight*.08f+CanopyShade*.12f-TownWeight*.07f,
		FMath::Lerp(.36f-TownWeight*.10f,.25f,CanopyShade)+WoodEdges,OpenAir.Dark());
}

FVector ADBWorld::Resolve(const FVector& Location, float Radius) const
{
	FVector Out = DBPath::Clamp(Location);
	// The wall stops the hero everywhere but the gate.
	if (FMath::Abs(Out.X) < 220.f && FMath::Abs(Out.Y) > 430.f - Radius)
	{
		if (FMath::Abs(Out.Y) < 480.f) Out.Y = FMath::Sign(Out.Y) * (430.f - Radius);
		else Out.X = Out.X < 0.f ? -220.f : 220.f;
	}
	for (const FObstacle& Item : Obstacles)
	{
		const FVector2D Offset = FVector2D(Out) - Item.Centre;
		const float Reach = Item.Radius + Radius;
		if (FMath::Abs(Offset.X) > Reach || Offset.SizeSquared() >= Reach * Reach) continue;
		const FVector2D Away = Offset.IsNearlyZero() ? FVector2D(0.f, 1.f) : Offset.GetSafeNormal();
		Out.X = Item.Centre.X + Away.X * Reach;
		Out.Y = Item.Centre.Y + Away.Y * Reach;
	}
	Out.Z = DBPath::Height(Out.X, Out.Y);
	return Out;
}

float ADBWorld::ClearDistance(const FVector& From, const FVector& Direction, float Wanted) const
{
	if (bFrontier)
	{
		FHitResult Hit;
		// Residents have no blocking physics. Keep the camera on the player's
		// side of their shoulders when backing through a crowd.
		for(const FVector& Feet:LocalPositions)
		{
			const FVector Offset=Feet-From;
			if(FMath::Abs(Offset.Z)>110.) continue;
			const double Along=Offset|Direction;
			if(Along<42. || Along>Wanted+50.) continue;
			const double Across=FMath::Abs(Offset.Y*Direction.X-Offset.X*Direction.Y);
			if(Across>=58.) continue;
			const float Stop=FMath::Max(90.f,float(Along-52.));
			const float Weight=float(1.-FMath::SmoothStep(26.,58.,Across));
			Wanted=FMath::Lerp(Wanted,FMath::Min(Wanted,Stop),Weight);
		}
		const FVector Eye = From + FVector(0,0,150);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Direction * Wanted + FVector(0,0,90), ECC_Visibility, FCollisionQueryParams(NAME_None,true)))
			// The normal follow distance can put the lens behind a wall.
			// Keep a near-plane margin on the horizontal component of the hit.
			return FMath::Clamp(float(Hit.Time*Wanted)-16.f, 18.f, Wanted);
		if(DBDeepwood::Depth(From)>.015 && HasDeepwood())
		{
			// The old trunks are wide enough to swallow the lens.
			const double Free=TrunkFraction(Eye,Eye+Direction*Wanted);
			if(Free<1.) return FMath::Clamp(float(Free*Wanted)-24.f,90.f,Wanted);
			// A pack closes in from behind in the lairs. Bring the lens in
			// front of a beast that stands between it and the hero.
			for(TActorIterator<ADBMonster> It(GetWorld());It;++It)
			{
				if(!It->Alive() || It->IsHidden()) continue;
				const FVector Offset=It->GetActorLocation()-From;
				const double Along=Offset|Direction,Across=FMath::Abs(Offset.Y*Direction.X-Offset.X*Direction.Y);
				if(Along<150. || Along>Wanted+110. || Across>=135. || FMath::Abs(Offset.Z)>260.) continue;
				const float Stop=FMath::Max(250.f,float(Along-120.));
				const float Weight=float(1.-FMath::SmoothStep(80.,135.,Across));
				Wanted=FMath::Lerp(Wanted,FMath::Min(Wanted,Stop),Weight);
			}
		}
		return Wanted;
	}
	const FVector2D Start(From), Way = FVector2D(Direction).GetSafeNormal();
	float Clear = Wanted;
	for (const FObstacle& Item : Obstacles)
	{
		if (Item.Radius < 40.f) continue; // lamp posts are too thin to matter
		const FVector2D Offset = Item.Centre - Start;
		const float Along = Offset | Way;
		if (Along <= 0.f || Along > Wanted + Item.Radius) continue;
		const float Reach = Item.Radius + 25.f;
		const float Miss = Offset.SizeSquared() - Along * Along;
		if (Miss < Reach * Reach) Clear = FMath::Min(Clear, Along - FMath::Sqrt(Reach * Reach - Miss));
	}
	// The city wall, away from the gate opening.
	if (FMath::Abs(Way.X) > 0.01f)
	{
		const float Wall = Start.X > 0.f ? 240.f : -240.f;
		const float Hit = (Wall - Start.X) / Way.X;
		if (Hit > 0.f && FMath::Abs(Start.Y + Way.Y * Hit) > 400.f) Clear = FMath::Min(Clear, Hit);
	}
	return FMath::Max(Clear, 120.f);
}

bool ADBWorld::InLamplight(const FVector& Location) const
{
	for (const FVector& Lamp : LampSpots)
	{
		if (FVector::DistSquared2D(Lamp, Location) < FMath::Square(650.f)) return true;
	}
	return false;
}
