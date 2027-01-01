// For a PC with a strong graphics card, started with -GreatCard beside
// -CinematicFrontier. Light is traced (Lumen), so what Beautiful mode paints by
// hand is turned down here and the forest is given its light back. The engine
// settings it needs are in Config/Custom/GreatCard, the detail in
// tools/great-detail.bat. Nothing in this file runs without the switch.
#include "World/DBWorld.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "RHIGlobals.h"

namespace
{
	// Traced sky light cannot get through the crowns, and the wood by day went
	// almost black. This share of it comes through anyway. At night the forest
	// was tuned without any shade from above, so nearly all of it is let through
	// and the darkness stays what it was.
	TAutoConsoleVariable<float> LeakOpen(TEXT("db.Great.LeakOpen"),.06f,TEXT("Share of sky light that passes through things in open country"));
	TAutoConsoleVariable<float> LeakTown(TEXT("db.Great.LeakTown"),.04f,TEXT("The same in towns by day"));
	TAutoConsoleVariable<float> LeakWoodDay(TEXT("db.Great.LeakWoodDay"),.50f,TEXT("The same in the forest by day"));
	TAutoConsoleVariable<float> LeakWoodNight(TEXT("db.Great.LeakWoodNight"),.85f,TEXT("The same in the forest at night"));
	TAutoConsoleVariable<float> LeakNight(TEXT("db.Great.LeakNight"),.35f,TEXT("The same at night outside the forest"));
	TAutoConsoleVariable<float> EyeWoodDay(TEXT("db.Great.WoodDay"),.45f,TEXT("Stops added in the forest by day"));
	TAutoConsoleVariable<float> EyeWoodNight(TEXT("db.Great.WoodNight"),0.f,TEXT("Stops added in the forest at night"));
	TAutoConsoleVariable<float> EyeTown(TEXT("db.Great.Town"),0.f,TEXT("Stops added in towns by day"));
	TAutoConsoleVariable<float> GreatQuality(TEXT("db.Great.Quality"),1.5f,TEXT("Traced light quality, 1 is the engine's own"));

	int32 EngineSetting(const TCHAR* Name)
	{
		const IConsoleVariable* Setting=IConsoleManager::Get().FindConsoleVariable(Name);
		return Setting ? Setting->GetInt() : -1;
	}
}

void ADBWorld::PrepareGreatCard()
{
	if(!bCinematicSky || !FParse::Param(FCommandLine::Get(),TEXT("GreatCard"))) return;
	// Without shader model 6 there is no traced light, and its darker fill
	// would only make the picture worse. Keep ordinary Beautiful mode then.
	const bool Model6=GMaxRHIFeatureLevel>=ERHIFeatureLevel::SM6;
	const int32 Fields=EngineSetting(TEXT("r.GenerateMeshDistanceFields"));
	const bool Tracer=GRHIGlobals.RayTracing.Supported;
	bGreatCard=Model6 && (Fields>0 || Tracer);
	UE_LOG(LogTemp,Display,TEXT("Great card: %s. %s, shader model 6 %d, distance fields %d, ray tracing card %d setting %d"),
		bGreatCard ? TEXT("on") : TEXT("OFF, ordinary Beautiful mode"),*FPlatformMisc::GetPrimaryGPUBrand(),int32(Model6),Fields,int32(Tracer),EngineSetting(TEXT("r.RayTracing")));
	if(!bGreatCard) return;
	// Used only when the launcher falls back to ordinary shadow maps.
	Sun->SetDynamicShadowDistanceMovableLight(16000.f);
	Sun->SetDynamicShadowCascades(4);
	Sun->ContactShadowLength=.010f;
	Sun->MarkRenderStateDirty();
	Fog->SetVolumetricFogDistance(20000.f);
}

void ADBWorld::LayGreatCard(float Step)
{
	if(!bGreatCard) return;
	FPostProcessSettings& Settings=Post->Settings;
	const float Quality=FMath::Clamp(GreatQuality.GetValueOnGameThread(),.5f,2.f);
	Settings.bOverride_DynamicGlobalIlluminationMethod=true;
	Settings.DynamicGlobalIlluminationMethod=EDynamicGlobalIlluminationMethod::Lumen;
	Settings.bOverride_ReflectionMethod=true;
	Settings.ReflectionMethod=EReflectionMethod::Lumen;
	Settings.bOverride_LumenSceneLightingQuality=true;
	Settings.LumenSceneLightingQuality=Quality;
	Settings.bOverride_LumenSceneDetail=true;
	Settings.LumenSceneDetail=Quality;
	Settings.bOverride_LumenFinalGatherQuality=true;
	Settings.LumenFinalGatherQuality=Quality;
	Settings.bOverride_LumenReflectionQuality=true;
	Settings.LumenReflectionQuality=Quality;
	Settings.bOverride_LumenSkylightLeaking=true;
	// Leaves and roots close by still shade each other.
	Settings.bOverride_LumenFullSkylightLeakingDistance=true;
	Settings.LumenFullSkylightLeakingDistance=400.f;
	const float Dark=OpenAir.Dark();
	const float Wood=FMath::Max3(Step,WoodAir(),ForestWeight*Dark);
	const float Open=FMath::Lerp(FMath::Lerp(LeakOpen.GetValueOnGameThread(),LeakTown.GetValueOnGameThread(),TownWeight),LeakNight.GetValueOnGameThread(),Dark);
	const float Trees=FMath::Lerp(LeakWoodDay.GetValueOnGameThread(),LeakWoodNight.GetValueOnGameThread(),Dark);
	Settings.LumenSkylightLeaking=FMath::Clamp(FMath::Lerp(Open,Trees,Wood),0.f,1.f);
}

float ADBWorld::GreatCardEye() const
{
	if(!bGreatCard) return 0.f;
	const float Dark=OpenAir.Dark();
	return FMath::Lerp(EyeWoodDay.GetValueOnGameThread()*FMath::Max(CanopyShade,WoodAir())+EyeTown.GetValueOnGameThread()*TownWeight*(1.f-Indoors),
		EyeWoodNight.GetValueOnGameThread()*CanopyShade,Dark);
}
