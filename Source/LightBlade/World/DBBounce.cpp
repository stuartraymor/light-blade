// Light that comes back: sun off the ground, windows onto the street, and the
// glare around a low sun. Beautiful mode only.
#include "World/DBWorld.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<float> BouncePower(TEXT("db.Bounce"),1.f,TEXT("Sunlight thrown back up by the ground, 0 is off"));
	TAutoConsoleVariable<float> WindowPower(TEXT("db.Windows"),1.f,TEXT("Light that lit windows throw on the street at night, 0 is off"));
	TAutoConsoleVariable<float> GlarePower(TEXT("db.Glare"),1.f,TEXT("Glare around a low sun, 0 is off"));
	TAutoConsoleVariable<float> TownSun(TEXT("db.TownSun"),.35f,TEXT("Hard sun and deep clear shade in towns by day. 0 is the softer look, 1 is too dark beside the art"));
	constexpr int32 WindowPool=18;
	constexpr double WindowReach=5200.;
}

// Hearthhaven Training Square: a hard warm sun from the side, and shade that is
// really dark. One weight for the sun, the sky, the haze and the contrast. Cloud
// takes it away, and above snow the shade stays pale.
float ADBWorld::HardLight() const
{
	if(!bCinematicSky) return 0.f;
	return TownWeight*(1.f-Indoors)*OpenAir.Day*(1.f-.6f*ColdAir)*(1.f-FMath::Clamp(Weather.Cloud,0.f,1.f))*(1.f-Weather.Rain)*
		FMath::Clamp(TownSun.GetValueOnGameThread(),0.f,1.5f);
}

// Hearthhaven Training Square: the shaded fronts are warm because the sunny
// paving lights them. One weak light without shadows travels back along the
// ground towards the sun and upwards, so it finds the sides the sun cannot
// reach and the undersides of eaves, arms and cloaks, and never the ground.
void ADBWorld::LayBounce(float Step)
{
	if(!bFrontier || !bCinematicSky) return;
	const float Light=1.f-OpenAir.Dark();
	if(!GroundBounce)
	{
		GroundBounce=NewObject<UDirectionalLightComponent>(this);
		GroundBounce->SetupAttachment(RootComponent);
		GroundBounce->SetMobility(EComponentMobility::Movable);
		GroundBounce->SetAtmosphereSunLight(false);
		GroundBounce->SetCastShadows(false);
		GroundBounce->SetSpecularScale(0.f);
		GroundBounce->SetVolumetricScatteringIntensity(0.f);
		GroundBounce->SetAffectTranslucentLighting(false);
		GroundBounce->SetForwardShadingPriority(0);
		Sun->SetForwardShadingPriority(1);
		GroundBounce->RegisterComponent();
	}
	const FRotator Way=Sun->GetComponentRotation();
	// A low sun gives the ground less to throw back.
	const float High=float(FMath::SmoothStep(2.,22.,-Way.Pitch));
	const float Share=.035f+.095f*TownWeight*(1.f-ColdAir)+.10f*ColdAir-.045f*HardLight();
	const float Power=OpenAir.Key*Share*High*Light*(1.f-Step)*BouncePower.GetValueOnGameThread()*
		(bGreatCard ? 0.f : 1.f); // traced light brings its own
	GroundBounce->SetVisibility(Power>.01f);
	if(Power>.01f)
	{
		GroundBounce->SetWorldRotation(FRotator(38.,Way.Yaw+180.,0.));
		const FLinearColor Field(.86f,.80f,.50f),Paving(1.f,.84f,.64f),Snow(.90f,.95f,1.f);
		GroundBounce->SetLightColor(OpenAir.KeyColour*FMath::Lerp(FMath::Lerp(Field,Paving,TownWeight),Snow,ColdAir));
		GroundBounce->SetIntensity(Power);
	}
	// Forest Guard Camp at Dusk and Sunbeams on the Mossy Trail: the air glows round
	// a low sun and streams past whatever stands before it. Cloud takes it away.
	const float Low=Light*(1.f-High*.75f)*(1.f-FMath::Clamp(Weather.Cloud,0.f,1.f));
	const float Glare=.045f*Low*GlarePower.GetValueOnGameThread();
	Sun->SetEnableLightShaftBloom(Glare>.002f);
	if(Glare>.002f)
	{
		Sun->SetBloomScale(Glare);
		Sun->SetBloomThreshold(.6f);
		Sun->SetBloomMaxBrightness(4.f);
		Sun->SetBloomTint(FColor(255,206,150));
	}
}

// Hearthhaven at Night: every lit window lays a little gold on the stones below.
// A pool of eighteen lights serves the nearest fronts. One that is no longer needed
// fades out before it moves, so nothing jumps.
void ADBWorld::UpdateWindowGlow(const FVector& At,float DeltaSeconds)
{
	if(!bCinematicSky) return;
	const float Wanted=bNight ? TownWeight*WindowPower.GetValueOnGameThread() : 0.f;
	if(Wanted<.02f && WindowLights.IsEmpty()) return;
	if(!bWindowsFound && !Fixtures.IsEmpty())
	{
		bWindowsFound=true;
		TSet<const UStaticMeshComponent*> Seen;
		for(const FFixture& Fixture:Fixtures)
		{
			const UStaticMeshComponent* House=Fixture.Component;
			if(!IsValid(House) || !House->GetStaticMesh() || Seen.Contains(House)) continue;
			if(!House->GetStaticMesh()->GetStaticMaterials()[Fixture.Slot].MaterialSlotName.ToString().ToLower().EndsWith(TEXT("_glass"))) continue;
			const FBox Box=House->GetStaticMesh()->GetBoundingBox();
			// Lantern cages have glass too. Houses are at least four metres tall.
			if(Box.GetSize().Z<400. || Box.GetSize().X<300.) continue;
			Seen.Add(House);
			// Every front faces its own +Y.
			// One pool for every five and a half metres of wall, so a long hall has three.
			const FTransform& Pose=House->GetComponentTransform();
			const double Width=Box.GetSize().X*FMath::Abs(Pose.GetScale3D().X);
			const int32 Pools=FMath::Clamp(FMath::RoundToInt32(Width/550.),1,3);
			// A house on a built terrace stands above the land the map knows.
			const double Floor=Pose.TransformPosition(FVector(Box.GetCenter().X,Box.Max.Y,Box.Min.Z)).Z;
			for(int32 K=0;K<Pools;++K)
			{
				FVector Spot=Pose.TransformPosition(FVector(Box.Min.X+Box.GetSize().X*(K+.5)/Pools,Box.Max.Y+70.,0.));
				Spot.Z=FMath::Max(double(Elevation(Spot.X,Spot.Y)),Floor)+235.;
				WindowSpots.Add(Spot);
			}
		}
		UE_LOG(LogTemp,Display,TEXT("Window glow: %d houses %d pools"),Seen.Num(),WindowSpots.Num());
	}
	if(WindowSpots.IsEmpty()) return;
	while(WindowLights.Num()<WindowPool)
	{
		auto* Lamp=NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Lumens);
		Lamp->SetLightColor(FLinearColor(1.f,.52f,.20f));
		Lamp->SetAttenuationRadius(780.f);
		Lamp->SetSourceRadius(40.f);
		Lamp->SetSoftSourceRadius(60.f);
		Lamp->SetSpecularScale(.5f);
		Lamp->SetVolumetricScatteringIntensity(.25f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		Lamp->SetVisibility(false);
		WindowLights.Add(Lamp);
		WindowAt.Add(INDEX_NONE);
		WindowGlow.Add(0.f);
	}
	TArray<TPair<double,int32>,TInlineAllocator<64>> Near;
	if(Wanted>=.02f)
		for(int32 I=0;I<WindowSpots.Num();++I)
		{
			const double D=FVector::Dist2D(At,WindowSpots[I])-(WindowAt.Contains(I) ? 250. : 0.);
			if(D<WindowReach) Near.Emplace(D,I);
		}
	Near.Sort([](const TPair<double,int32>& A,const TPair<double,int32>& B){return A.Key<B.Key;});
	if(Near.Num()>WindowPool) Near.SetNum(WindowPool);
	TArray<int32,TInlineAllocator<16>> Waiting;
	for(const auto& One:Near) if(!WindowAt.Contains(One.Value)) Waiting.Add(One.Value);
	const float Ease=1.f-FMath::Exp(-DeltaSeconds*1.8f);
	for(int32 L=0;L<WindowLights.Num();++L)
	{
		const bool Keep=WindowAt[L]!=INDEX_NONE && Near.ContainsByPredicate([&](const TPair<double,int32>& One){return One.Value==WindowAt[L];});
		if(!Keep && WindowGlow[L]<.02f)
		{
			WindowGlow[L]=0.f;
			WindowAt[L]=Waiting.IsEmpty() ? INDEX_NONE : Waiting.Pop();
			if(WindowAt[L]!=INDEX_NONE) WindowLights[L]->SetWorldLocation(WindowSpots[WindowAt[L]]);
		}
		else WindowGlow[L]=FMath::Lerp(WindowGlow[L],Keep ? 1.f : 0.f,Ease);
		const bool Shown=WindowAt[L]!=INDEX_NONE && WindowGlow[L]>=.02f;
		WindowLights[L]->SetVisibility(Shown);
		if(!Shown) continue;
		// No two rooms burn the same number of candles.
		const float Room=.70f+.60f*FMath::Frac(WindowAt[L]*.618f);
		WindowLights[L]->SetIntensity(92.f*Room*WindowGlow[L]*FMath::Max(Wanted,.02f));
	}
}
