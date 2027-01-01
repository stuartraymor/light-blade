#include "World/DBDaylight.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "ProceduralMeshComponent.h"
#include "World/DBWorld.h"

namespace
{
	TAutoConsoleVariable<float> CampStorm(TEXT("db.Camp.Storm"), 1.f, TEXT("How dark the sky over the bandit camp is by day: 0 as elsewhere, 1 as in Abandoned Palisade Camp"));

	struct FDaylightMoment { float Hour; FDBDaylight Look; };

	// Compare Day with Rolling Meadow and Distant Ruins, Sunset with Forest Guard
	// Camp at Dusk, Dusk with Hooded Traveller at Dusk, and Night with Moonlit City
	// Approach and Night March across the Meadow: near black and almost without
	// colour, so that every lamp is an island.
	FDBDaylight DaylightLook(float Key, FLinearColor KeyColour, float Fill, FLinearColor FillColour,
		FLinearColor Haze, FLinearColor Glow, FLinearColor Aerial, FLinearColor Ambient,
		float Exposure, float Saturation, float Day, float Twilight, float Night)
	{
		FDBDaylight L;
		L.Key=Key; L.KeyColour=KeyColour; L.Fill=Fill; L.FillColour=FillColour;
		L.Haze=Haze; L.Glow=Glow; L.Aerial=Aerial; L.Ambient=Ambient;
		L.Exposure=Exposure; L.Saturation=Saturation; L.Day=Day; L.Twilight=Twilight; L.Night=Night;
		return L;
	}

	const TArray<FDaylightMoment>& DaylightMoments()
	{
		using C=FLinearColor;
		static const FDBDaylight Night=DaylightLook(.36f,C(.64f,.77f,.90f),1.f,C(.47f,.76f,.91f),
			C(.004f,.0085f,.013f),C(.002f,.0035f,.006f),C(.063f,.083f,.096f),C(.21f,.25f,.285f), 1.45f,.78f, 0.f,0.f,1.f);
		static const FDBDaylight Dusk=DaylightLook(0.f,C(.72f,.62f,.80f),5.2f,C(.80f,.82f,.84f),
			C(.035f,.038f,.047f),C(.044f,.030f,.029f),C(.19f,.185f,.235f),C(.39f,.40f,.47f), 1.72f,.90f, 0.f,.80f,.20f);
		static const FDBDaylight Sunset=DaylightLook(3.0f,C(1.f,.76f,.54f),5.0f,C(.88f,.92f,.94f),
			C(.113f,.112f,.110f),C(.33f,.215f,.125f),C(.52f,.51f,.50f),C(.63f,.63f,.65f), .74f,.92f, .06f,.94f,0.f);
		static const FDBDaylight Golden=DaylightLook(5.4f,C(1.f,.76f,.50f),1.70f,C(.82f,.87f,1.f),
			C(.285f,.262f,.255f),C(.52f,.335f,.185f),C(.95f,.90f,.88f),C(.95f,.92f,.92f), -.10f,.97f, .72f,.28f,0.f);
		static const FDBDaylight Day=DaylightLook(6.3f,C(1.f,.89f,.69f),1.36f,C(.79f,.89f,1.f),
			C(.34f,.396f,.43f),C(.25f,.265f,.285f),C::White,C::White, -.38f,.87f, 1.f,0.f,0.f);
		static const TArray<FDaylightMoment> List={
			{0.f,Night},{4.7f,Night},{DBDaylight::Dawn,Dusk},{6.2f,Sunset},{7.4f,Golden},{9.f,Day},
			{16.4f,Day},{17.8f,Golden},{18.75f,Sunset},{DBDaylight::Dusk,Dusk},{20.3f,Night},{24.f,Night}};
		return List;
	}
}

FRotator DBDaylight::SunAngle(float Hour)
{
	// A low, wide arc that never climbs past 35 degrees keeps long shadows
	// and side light on the grass, as in the daytime pictures. At 10:30 it
	// matches the angle the cloud shadows and the Vale were built around.
	const float Climb=34.5f*FMath::Sin(PI*(Hour-5.5f)/13.75f);
	return FRotator(-Climb,97.f+(Hour-10.5f)*15.f,0.f);
}

FRotator DBDaylight::MoonAngle(float Hour)
{
	const float Along=FMath::Fmod(Hour-Dusk+24.f,24.f); // hours since the moon took over
	const float Climb=10.f+24.3f*FMath::Sin(PI*FMath::Clamp(Along/(24.f-Dusk+Dawn),0.f,1.f));
	return FRotator(-Climb,141.f+(Along-(FixedNight-Dusk))*10.f,0.f);
}

FDBDaylight DBDaylight::At(float Hour)
{
	const auto& List=DaylightMoments();
	int32 I=1;
	while(I<List.Num()-1 && Hour>=List[I].Hour) ++I;
	const FDaylightMoment& A=List[I-1];
	const FDaylightMoment& B=List[I];
	const float T=FMath::SmoothStep(A.Hour,B.Hour,Hour);
	FDBDaylight L;
#define DB_MIX(Field) L.Field=FMath::Lerp(A.Look.Field,B.Look.Field,T)
	DB_MIX(Key); DB_MIX(KeyColour); DB_MIX(Fill); DB_MIX(FillColour); DB_MIX(Haze); DB_MIX(Glow);
	DB_MIX(Aerial); DB_MIX(Ambient); DB_MIX(Exposure); DB_MIX(Saturation); DB_MIX(Day); DB_MIX(Twilight); DB_MIX(Night);
#undef DB_MIX
	return L;
}

FDBWeather DBDaylight::WeatherAt(int32 Day,float Hour)
{
	// Six spells of four hours a day, each easing into the next.
	auto Spell=[](int32 Count)
	{
		// Stir the number well. Seeds an even step apart give rolls an even step
		// apart, and then the same weather lasts for days.
		uint32 Seed=uint32(Count)+0x9e3779b9u;
		Seed=(Seed^(Seed>>16))*0x85ebca6bu;
		Seed=(Seed^(Seed>>13))*0xc2b2ae35u;
		const FRandomStream Dice(int32(Seed^(Seed>>16)));
		const float Roll=Dice.FRand();
		// Most days are bright, as in the pictures of the towns and meadows, and
		// the first day of a new journey always is.
		const int32 Watch=((Count%6)+6)%6;
		const bool Daytime=Watch>=2 && Watch<=4;
		const bool Early=((Count%6)+6)%6==1; // four to eight in the morning
		FDBWeather W;
		if(Early && Roll<.45f) { W.Cloud=.1f; W.Mist=Dice.FRandRange(.65f,1.f); }
		else if(Daytime && (Roll<.45f || Count<6)) W.Cloud=Dice.FRandRange(-.85f,-.35f);
		else if(Daytime && Roll<.80f) W.Cloud=Dice.FRandRange(-.30f,.05f);
		else if(Daytime && Roll<.90f) W.Cloud=Dice.FRandRange(.5f,.8f);
		else if(!Daytime && Roll<.52f) W.Cloud=Dice.FRandRange(-.15f,.2f);
		else if(!Daytime && Roll<.73f) W.Cloud=Dice.FRandRange(-1.f,-.55f);
		else if(!Daytime && Roll<.88f) { W.Cloud=Dice.FRandRange(.6f,.9f); W.Mist=Dice.FRandRange(0.f,.35f); }
		else { W.Cloud=1.f; W.Rain=Dice.FRandRange(.45f,1.f); W.Mist=.45f; }
		// Low mist lies on most nights, as in Night March across the Meadow.
		if(Watch==5 || Watch==0) W.Mist=FMath::Max(W.Mist,Dice.FRandRange(.15f,.70f));
		return W;
	};
	const float Along=Hour/4.f;
	const int32 Count=Day*6+FMath::FloorToInt(Along);
	const FDBWeather A=Spell(Count),B=Spell(Count+1);
	// Hold each spell for most of its time. A change takes about three minutes.
	const float T=FMath::SmoothStep(.6f,1.f,FMath::Frac(Along));
	FDBWeather W;
	W.Cloud=FMath::Lerp(A.Cloud,B.Cloud,T);
	W.Mist=FMath::Lerp(A.Mist,B.Mist,T);
	// Clouds gather before the first drops fall and linger after the last.
	W.Rain=FMath::Lerp(A.Rain,B.Rain,FMath::SmoothStep(A.Rain<B.Rain ? .6f : 0.f,A.Rain<B.Rain ? 1.f : .6f,T));
	return W;
}

namespace
{
	// Average light the dome sends down in each part of the day. Between two
	// captures the skylight still holds the older sky, so scale it to match.
	float DaylightDome(const FDBDaylight& L)
	{
		return L.Day*.625f+L.Twilight*(.048f-.007f*FMath::Min(1.f,L.Night*5.f))+L.Night*.0187f;
	}

	FVector4 DaylightMix(const FVector4& A,const FVector4& B,double T)
	{
		return FVector4(FMath::Lerp(A.X,B.X,T),FMath::Lerp(A.Y,B.Y,T),FMath::Lerp(A.Z,B.Z,T),FMath::Lerp(A.W,B.W,T));
	}

	FLinearColor DaylightToward(const FRotator& Light)
	{
		// The dome wants the direction towards the light.
		return FLinearColor(-Light.Vector());
	}
}

void ADBWorld::SetHour(float NewHour)
{
	Hour=FMath::Fmod(NewHour+24.f,24.f);
	const bool WasNight=bNight;
	bNight=DBDaylight::IsNight(Hour);
	if(!bLampsSet) PrepareGrade();
	if(!bLampsSet || WasNight!=bNight) TownLighting(bNight);
	bLampsSet=true;
	if(Collection==nullptr) Collection=DBAssets::Find<UMaterialParameterCollection>(TEXT("World/MPC_Weather"));
	bSkyCaptured=false;
	ApplyDaylight();
	TurnSky();
	UpdateZone(0.f,1000.f);
}

void ADBWorld::AdvanceClock(float DeltaSeconds)
{
	if(!bFrontier) return;
	const float Later=Hour+DeltaSeconds/DBDaylight::SecondsPerHour;
	if(Later>=24.f) ++DayCount;
	Hour=FMath::Fmod(Later,24.f);
	Weather=DBDaylight::WeatherAt(DayCount,Hour);
	StormArenas();
	// Ground wets within a minute and takes several to dry.
	const float Soak=Weather.Rain>.05f ? DeltaSeconds/50.f*Weather.Rain : -DeltaSeconds/260.f;
	Wetness=FMath::Clamp(Wetness+Soak,0.f,1.f);
	const bool Night=DBDaylight::IsNight(Hour);
	if(Night!=bNight)
	{
		bNight=Night;
		TownLighting(bNight);
	}
	TurnSky();
	// Each light and fog setter rebuilds render state. A hundredth of an hour
	// moves the sun by 0.15 degrees, too little to see a shadow jump.
	if(FMath::Abs(Hour-AppliedHour)>=.01f) ApplyDaylight();
}

// Turn the dome every frame, so the clouds, the sun and the moon glide.
void ADBWorld::TurnSky()
{
	if(!SkyDome) return;
	SkyDome->SetVectorParameterValue(TEXT("SunWay"),DaylightToward(DBDaylight::SunAngle(Hour)));
	SkyDome->SetVectorParameterValue(TEXT("MoonWay"),DaylightToward(DBDaylight::MoonAngle(Hour)));
}

// Every region has its own air, and the weather passes over all of them.
// Mountains follow Snowy Mountain City and Mountain Valley: thin, pale and
// cold. The moor follows Ruined Road and the Lantern Patrol: grey and damp.
void ADBWorld::ColourAir()
{
	const float Dark=OpenAir.Dark(),Light=1.f-Dark;
	// Towns stay warm and readable under cloud, though the sky above them is grey.
	const float Grey=FMath::Max(0.f,FMath::Max(Weather.Cloud,FMath::Max(MoorAir*.7f,CampAir*.95f)))*(1.f-.5f*TownWeight*Light),Clear=FMath::Max(0.f,-Weather.Cloud);
	auto Tint=[](FLinearColor& C,const FLinearColor& Goal,float Share){C=FMath::Lerp(C,Goal,FMath::Clamp(Share,0.f,1.f));};
	// Closed cloud hides the sun: soft light, few shadows. Clear air sharpens it.
	OpenAir.Key*=(1.f-.62f*Grey-.18f*Weather.Rain*(1.f-.6f*TownWeight*Light))*(1.f+.14f*Clear*Light);
	OpenAir.Fill*=1.f+(.16f*Grey-.08f*Clear)*Light;
	Tint(OpenAir.KeyColour,FLinearColor(.93f,.95f,1.f),.55f*Grey*Light);
	Tint(OpenAir.FillColour,FLinearColor(.88f,.93f,1.f),.45f*Grey*Light);
	const float HazeLevel=OpenAir.Haze.GetLuminance();
	Tint(OpenAir.Haze,FLinearColor(.92f,1.f,1.05f)*HazeLevel,.7f*Grey);
	OpenAir.Glow*=1.f-.75f*Grey;
	OpenAir.Saturation-=.09f*Grey*Light;
	OpenAir.Exposure-=(.10f*Grey+.12f*Weather.Rain*(1.f-.6f*TownWeight))*Light+.10f*Weather.Rain*Dark;
	// A storm gathers over the bandits' stockade, after Abandoned Palisade Camp: grey-green, low and dark.
	if(CampAir>.001f)
	{
		const float Storm=CampAir*FMath::Clamp(CampStorm.GetValueOnGameThread(),0.f,1.5f)*Light;
		OpenAir.Exposure-=.62f*Storm;
		OpenAir.Key*=FMath::Max(0.f,1.f-.45f*Storm);
		OpenAir.Fill*=FMath::Max(0.f,1.f-.16f*Storm);
		OpenAir.Haze*=FMath::Max(0.f,1.f-.52f*Storm);
		OpenAir.Aerial*=FMath::Max(0.f,1.f-.45f*Storm);
		Tint(OpenAir.FillColour,FLinearColor(.84f,.95f,.96f),.6f*Storm);
		OpenAir.Saturation-=.08f*Storm;
	}
	// Snow country. Its colours change by day only; every night is grey already.
	Tint(OpenAir.KeyColour,FLinearColor(1.f,.95f,.89f),.65f*ColdAir*Light);
	Tint(OpenAir.FillColour,FLinearColor(.88f,.94f,1.f),.60f*ColdAir*Light);
	Tint(OpenAir.Haze,FLinearColor(.80f,.98f,1.16f)*HazeLevel,.65f*ColdAir*Light);
	OpenAir.Saturation-=.07f*ColdAir*Light;
	// Snow throws the daylight back up, so walls and cloaks never go black above it.
	OpenAir.Fill*=1.f+ColdAir*(1.6f*Light+.9f*Dark);
	OpenAir.Exposure-=ColdAir*(.28f*Light+.30f*Dark);
	// Soft mountain sun, so the snow and the walls beside it stay closer together.
	OpenAir.Key*=1.f-.22f*ColdAir*Light;
}

void ADBWorld::ApplyDaylight()
{
	AppliedHour=Hour;
	OpenAir=DBDaylight::At(Hour);
	ColourAir();
	const float Dark=OpenAir.Dark();
	const bool SunKey=DBDaylight::SunIsKey(Hour);
	FRotator Way=SunKey ? DBDaylight::SunAngle(Hour) : DBDaylight::MoonAngle(Hour);
	// Shadows from a light on the horizon stretch without end.
	Way.Pitch=FMath::Min(Way.Pitch,-3.5);
	Sun->SetRelativeRotation(Way);
	if(CloudShadow)
	{
		const FVector F=Way.Vector();
		CloudShadow->SetVectorParameterValue(TEXT("Slant"),FLinearColor(float(-F.X/F.Z),float(-F.Y/F.Z),0.f,0.f));
		CloudShadow->SetScalarParameterValue(TEXT("Strength"),SunKey ? float(FMath::SmoothStep(5.,17.,-Way.Pitch))*(1.f-(bCinematicSky ? .8f : .5f)*TownWeight) : 0.f);
	}
	// Moonlight never needs the mask, so do not pay for it.
	UMaterialInterface* Mask=SunKey ? (CloudShadow ? static_cast<UMaterialInterface*>(CloudShadow.Get()) : CloudShade.Get()) : nullptr;
	if(Sun->LightFunctionMaterial!=Mask) Sun->SetLightFunctionMaterial(Mask);

	if(SkyDome)
	{
		SkyDome->SetVectorParameterValue(TEXT("Weather"),FLinearColor(FMath::Clamp(Weather.Cloud+MoorAir*.55f+CampAir*1.1f,-1.f,1.f),Weather.Rain,0.f,0.f));
		DimDome();
		if(Cloudbank && Cloudbank->GetMaterial(0)!=SkyDome.Get()) Cloudbank->SetMaterial(0,SkyDome.Get());
	}
	else if(Cloudbank) Cloudbank->SetMaterial(0,bNight ? NightDome.Get() : DayDome.Get());

	// A capture draws the far land and sky six times. Renew it only when the
	// sky has clearly changed and correct the brightness in between.
	const float Moved=FMath::Abs(OpenAir.Day-SkyCaptured.Day)+FMath::Abs(OpenAir.Twilight-SkyCaptured.Twilight)+FMath::Abs(OpenAir.Night-SkyCaptured.Night);
	const float Gathered=FMath::Abs(Weather.Cloud-CapturedCloud)*.35f;
	// A capture under the storm of a boss arena would count its darkness twice, so wait until the hero has left.
	if(!bSkyCaptured || (Moved+Gathered>.24f && ArenaAir().Dome>.97f))
	{
		CapturedCloud=Weather.Cloud;
		SkyCaptured=OpenAir;
		bSkyCaptured=true;
		Sky->RecaptureSky();
	}
	SkyScale=SkyDome ? DaylightDome(OpenAir)/FMath::Max(DaylightDome(SkyCaptured),.001f) : 1.f;

	Fog->SetFogMaxOpacity(FMath::Lerp(.89f,.81f,Dark));
	Fog->SetSecondFogHeightFalloff(FMath::Lerp(1.6f,4.6f,Dark));
	Fog->SetSecondFogHeightOffset(FMath::Lerp(160.f,228.f,Dark));
	Atmosphere->SetSkyAndAerialPerspectiveLuminanceFactor(OpenAir.Aerial);

	FPostProcessSettings& Settings=Post->Settings;
	const float Hard=HardLight();
	Settings.ColorContrast=FVector4(1.,1.,1.,FMath::Lerp(1.055f,1.026f,Dark)+.045f*Hard);
	// Snow light and the last sun reach into the shadows of walls and cloaks.
	Settings.ColorGammaShadows=FVector4(1.,1.,1.,FMath::Lerp(1.018f,1.087f,Dark)+.05f*ColdAir*(1.f-Dark)+.03f*OpenAir.Twilight-.018f*Hard);
	// Almost off at night: what is black must stay black.
	Settings.LocalExposureHighlightContrastScale=FMath::Lerp(.84f,.95f,Dark);
	Settings.LocalExposureShadowContrastScale=FMath::Lerp(.78f,.97f,Dark)+.14f*Hard;
	Settings.LocalExposureDetailStrength=FMath::Lerp(1.18f,1.08f,Dark);
	Settings.ColorGainShadows=DaylightMix(FVector4(.94,.99,1.035,1.),FVector4(.91,.995,1.09,1.025),Dark);
	Settings.ColorGainMidtones=DaylightMix(FVector4(1.01,.992,.975,.98),FVector4(.945,.98,1.065,.975),Dark);
	// Bright grass and cloud edges reach the level of the pictures by day.
	// At night the shoulder still protects the lamp glass.
	Settings.ColorGainHighlights=FVector4(1.01,1.,.98,FMath::Lerp(.99f,.89f,Dark));
	Settings.AmbientOcclusionIntensity=bCinematicSky ? FMath::Lerp(.80f,.70f,Dark)+.10f*Hard : FMath::Lerp(.61f,.47f,Dark);
	Settings.BloomIntensity=FMath::Lerp(.285f,.375f,Dark)+.09f*OpenAir.Twilight;

	if(Collection) UKismetMaterialLibrary::SetScalarParameterValue(this,Collection,TEXT("Wetness"),Wetness);
	if(SunShafts) SunShafts->SetVisibility(OpenAir.Day>.5f && Weather.Cloud<.5f && CampAir<.5f);
	LayDaylight(FMath::GridSnap(CanopyShade,1.f/64.f));
}
