#include "World/DBWorld.h"
#include "World/DBRoadLantern.h"
#include "DBAssets.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Small pools with real darkness between them. In the pictures the lit ground
	// is 14 to 17 times brighter than the dark around it.
	constexpr float RoadReach=830.f;
	constexpr float RoadLumens=222.f;
	// Waylamp centres a 115 cm crossbeam over LampSpots. Even its
	// uncentred hook is only 85 cm from the post. Reject far footprints
	// in XY before fetching component transforms, then test the actual
	// bulb in 3D for all lighting and fade decisions.
	constexpr double PostMargin=200.;
	constexpr double FlickerRange=2500.,GroundVeilRange=6000.,HazeRange=8000.;
	const FName HearthPoolTag(TEXT("DBHearthPool"));
	const FName MarketLanternTag(TEXT("DBMarketLantern"));
	const FVector MarketSquare(225474.,23718.,6866.);
	constexpr double MarketRadius=1800.;
	constexpr float MarketLumens=104.f;
	constexpr float FlameLightHeight=56.f;
	// All fuel beds use the same angular layout and ribbon profile.
	// Cache only invariant terms, leaving phase, intensity and curl live.
	struct FHearthLayout
	{
		static constexpr int Tongues=22, Rows=8, Coals=12, Sparks=9;
		static constexpr int Bands=Tongues*Rows+Coals*3+Sparks*2;
		static constexpr int Connections=Bands-Tongues-Coals-Sparks;
		FVector TongueAxis[Tongues],CoalAxis[Coals],SparkWing[Sparks];
		double Width[Rows],CoalRadius[Coals];

		FHearthLayout()
		{
			auto Axis=[](double A){return FVector(cos(A),sin(A),0);};
			for(int I=0;I<Tongues;++I) TongueAxis[I]=Axis(I*2.39996);
			for(int I=0;I<Coals;++I)
			{
				CoalAxis[I]=Axis(I*UE_PI/6.);
				CoalRadius[I]=24.+6.*cos(I*7.);
			}
			for(int I=0;I<Sparks;++I) SparkWing[I]=Axis(I*2.);
			for(int J=0;J<Rows;++J)
			{
				const double U=double(J)/(Rows-1);
				Width[J]=(5.+8.*sin(U*UE_PI))*(1.-U*.93);
			}
		}
	};
	// A lantern near a doorway lights a smaller area than a roadside post.
	float LanternPower(const UPointLightComponent& Light,int32 Index)
	{
		if(Light.ComponentHasTag(TEXT("DBDead"))) return 0.f;
		const float Lumens=Light.ComponentHasTag(MarketLanternTag) ? MarketLumens :
			Light.AttenuationRadius==RoadReach ? RoadLumens :
			Light.AttenuationRadius<500 ? 53.f : Light.AttenuationRadius<900 ? 213.f : 125.f;
		return Lumens*(1.f+.12f*FMath::Sin(Index*23.f));
	}
}

void ADBWorld::UpdateStreetLights(const FVector& At)
{
	const double Time=GetWorld()->GetTimeSeconds();
	if(Time<NextHazeUpdate) return;
	// Advance from the scheduled tick to avoid a 30 Hz display rounding
	// a 50 ms update period down to 15 Hz. Skip missed ticks on stalls.
	NextHazeUpdate=Time-NextHazeUpdate>.05 ? Time+.05 : NextHazeUpdate+.05;
	if(bCinematicSky) PickShadowLamps(At);
	// RoadLanterns contains ascending StreetLights indices. Lamps on
	// buildings and hearths have no footprint and take the normal path.
	int32 Road=0;
	const int32 Paired=LampSpots.Num()==RoadLanterns.Num()?RoadLanterns.Num():0;
	// A gust can be seen coming, so it reaches the lamps far down the road too.
	const double Range=GustAge>=0. ? 6000. : FlickerRange;
	for(int32 I=0;I<StreetLights.Num();++I)
	{
		if(Road<Paired && RoadLanterns[Road]==I)
		{
			const FVector& LampPosition=LampSpots[Road++];
			if(FVector::DistSquared2D(At,LampPosition)>FMath::Square(Range+PostMargin)) continue;
		}
		auto& Light=*StreetLights[I];
		const double D2=FVector::DistSquared(At,Light.GetComponentLocation());
		if(D2>FMath::Square(Range) || Light.ComponentHasTag(HearthPoolTag)) continue;
		const float Weight=1.f-float(FMath::SmoothStep(1600.*1600.,FMath::Square(FlickerRange),D2));
		const float Flicker=.048f*FMath::Sin(Time*7+I)+.033f*FMath::Sin(13.7f*Time+I*5);
		// A flame shrinks when something hungry comes near it. On the wild roads
		// every third lamp is short of oil and burns low.
		double Threat=1.e12;
		for(const FVector& Beast:Prowlers) Threat=FMath::Min(Threat,FVector::DistSquared2D(Beast,Light.GetComponentLocation()));
		const bool Wild=Light.AttenuationRadius==RoadReach && !Light.ComponentHasTag(MarketLanternTag) && TownWeight<.3f;
		const float Dread=1.f-float(FMath::SmoothStep(450.,1500.,FMath::Sqrt(Threat)));
		if(LampLife.Num()!=StreetLights.Num()) LampLife.Init(1.f,StreetLights.Num());
		const float Oil=Wild && I%3==1 ? .58f : 1.f;
		LampLife[I]=FMath::Lerp(LampLife[I],Oil*(1.f-.74f*Dread),.09f);
		const float Shiver=(Dread*.30f+(Oil<1.f ? .13f : 0.f))*float(FMath::PerlinNoise1D(Time*9.3+I*17.1));
		const float Life=FMath::Lerp(1.f,LampLife[I]*(1.f+Shiver),Weight);
		float Left=1.f;
		if(Wild && GustAge>=0.)
		{
			Left=FMath::Lerp(GustLeft(Light.GetComponentLocation(),I),1.f,float(FMath::SmoothStep(4800.,5900.,FMath::Sqrt(D2))));
			GustGlass(I,Left>.12f);
		}
		// A failing wick gutters, goes out for a few seconds and catches again.
		float Wick=1.f;
		if(Light.ComponentHasTag(TEXT("DBFailing")))
		{
			const float Burn=FMath::PerlinNoise1D(Time*.31f)+.45f*FMath::PerlinNoise1D(Time*2.9f);
			Wick=float(FMath::SmoothStep(-.24,.10,double(Burn)))*(.72f+.28f*FMath::PerlinNoise1D(Time*9.f));
		}
		Light.SetIntensity(LanternPower(Light,I)*(1.f+Flicker*Weight)*Life*Left*Wick);
	}
	UpdateLanternHaze(Time);
	UpdateNightMist(At,Time);
}

// The nearest road lamps throw real shadows of the hero, the creatures and the
// fences, as in Hostile Lantern Road. Only touch the lights that change.
void ADBWorld::PickShadowLamps(const FVector& At)
{
	const int32 Most=bGreatCard ? 8 : 3;
	const double Reach=bGreatCard ? 3400. : 2200.;
	TArray<TPair<double,int32>,TInlineAllocator<16>> Near;
	for(const int32 I:RoadLanterns)
	{
		// A lamp that already has a shadow keeps it until another is clearly closer.
		const double D=FVector::Dist2D(At,StreetLights[I]->GetComponentLocation())-(ShadowLamps.Contains(I) ? 150. : 0.);
		if(D<Reach) Near.Emplace(D,I);
	}
	Near.Sort([](const TPair<double,int32>& A,const TPair<double,int32>& B){return A.Key<B.Key;});
	TArray<int32> Chosen;
	for(int32 K=0;K<FMath::Min(Most,Near.Num());++K) Chosen.Add(Near[K].Value);
	for(const int32 I:ShadowLamps) if(!Chosen.Contains(I)) StreetLights[I]->SetCastShadows(false);
	for(const int32 I:Chosen) if(!ShadowLamps.Contains(I)) StreetLights[I]->SetCastShadows(true);
	ShadowLamps=MoveTemp(Chosen);
}

// A thin amber veil around lantern glass for the non-volumetric preset.
// Reuse the fire shader and draw all nearby veils in a single depth-tested section.
void ADBWorld::UpdateLanternHaze(double Time)
{
	const APlayerController* Player=GetWorld()->GetFirstPlayerController();
	if(!Player) return;
	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye,View);
	const FVector Forward=View.Vector();
	// Pad the diagonal field of view for camera turns between 20 Hz updates.
	// Widen it on ultrawide or portrait displays, where the longer screen
	// dimension can show more than the camera's nominal horizontal FOV.
	int32 ViewWidth=0,ViewHeight=0;
	Player->GetViewportSize(ViewWidth,ViewHeight);
	double MinCos=-.2;
	if(Player->PlayerCameraManager && ViewWidth>0 && ViewHeight>0)
	{
		const double HalfAngle=FMath::DegreesToRadians(double(Player->PlayerCameraManager->GetFOVAngle())*.5);
		const double Aspect=double(ViewWidth)/ViewHeight;
		const double Span=FMath::Max(1.,Aspect*9./16.);
		const double Diagonal=FMath::Atan(FMath::Tan(HalfAngle)*Span*FMath::Sqrt(1.+1./(Aspect*Aspect)));
		MinCos=FMath::Max(-.2,FMath::Cos(Diagonal+FMath::DegreesToRadians(24.)));
	}
	constexpr int Sides=16;
	// In the additive pass, taper both RGB and alpha towards the edge.
	// This keeps a smooth shoulder instead of stepping from alpha 1 to 0
	// over a broad ring as the camera passes a lamp.
	constexpr double Radius[]={2.3,6.2,11.,18.,34.,60.,101.};
	constexpr uint8 Heat[]={243,196,120,70,39,17,0};
	constexpr uint8 Alpha[]={158,77,39,28,16,8,0};
	constexpr int GlassCount=1+Sides*UE_ARRAY_COUNT(Radius);
	constexpr int FootSides=Sides/2;
	constexpr int Stride=GlassCount+1+2*FootSides;
	// Keep close reflections in the existing additive draw. Two octagonal
	// edges, a brace, three faces of the upright and four timber returns. Fixed slots
	// keep the index buffer valid as the player walks between posts.
	constexpr int RimSides=8,PatchCount=8,ReflectionStride=4*RimSides+PatchCount*9;
	constexpr int ReflectionCount=4*ReflectionStride;
	// All lamps and all rings use the same angular samples.
	static const TArray<FVector2D> Circle=[]()
	{
		TArray<FVector2D> Unit;
		Unit.Reserve(Sides);
		for(int K=0;K<Sides;++K)
		{
			const double A=K*UE_TWO_PI/Sides;
			Unit.Emplace(FMath::Cos(A),FMath::Sin(A));
		}
		return Unit;
	}();
	HazePoints.Reset();
	HazeTint.Reset();
	int32 Joint=0;
	// The two lamps baked into TrainingSquare have light pools, but no
	// gameplay safe zones. Keep them separate from LampSpots and preserve
	// the original order of road lights (also used for lantern variants).
	TArray<int32,TInlineAllocator<2>> MarketPools;
	if(FVector::DistSquared2D(Eye,MarketSquare)<FMath::Square(HazeRange+MarketRadius+PostMargin))
	{
		for(int32 I=0;I<StreetLights.Num();++I)
			if(StreetLights[I]->ComponentHasTag(MarketLanternTag)) MarketPools.Add(I);
	}
	const bool Paired=LampSpots.Num()==RoadLanterns.Num();
	for(int32 Road=0;Road<RoadLanterns.Num()+MarketPools.Num();++Road)
	{
		const bool Market=Road>=RoadLanterns.Num();
		if(!Market && Paired && FVector::DistSquared2D(Eye,LampSpots[Road])>FMath::Square(HazeRange+PostMargin)) continue;
		const int32 Index=Market ? MarketPools[Road-RoadLanterns.Num()] : RoadLanterns[Road];
		const FVector Bulb=StreetLights[Index]->GetComponentLocation();
		const FVector ToLamp=Bulb-Eye;
		const double DistSq=ToLamp.SizeSquared();
		if(DistSq>=FMath::Square(HazeRange) || DistSq<10.*10.) continue;
		const double D=FMath::Sqrt(DistSq);
		// Include the full radius of the glass halo, and both the height
		// offset and width of the low veil. Never cull the light itself.
		const double Margin=(D>370. && D<GroundVeilRange) ? 585. : 170.;
		if((ToLamp|Forward)<FMath::Max(-.2*D,D*MinCos-Margin)) continue;
		const FVector Aim=ToLamp/D;
		// Fade the halo near the lens without extinguishing the flame in its cage.
		const double Wick=FMath::Clamp(double(StreetLights[Index]->Intensity)/(Market?MarketLumens:RoadLumens),0.,1.25)*
			FMath::SmoothStep(10.,35.,D)*(1.-FMath::SmoothStep(6400.,HazeRange,D));
		if(213.*Wick<.5) continue;
		const double Pulse=Wick*FMath::SmoothStep(60.,160.,D);
		const bool Trail=Stops.IsValidIndex(26) && FVector::DistSquared2D(
			Bulb,Stops[26].Position)<FMath::Square(6200.);
		const bool Forged=Trail || Market;
		// Skip clearing the reflection buffers entirely outside lantern range.
		// The corners and unused slots are filled before upload below.
		if(HazePoints.IsEmpty())
		{
			HazePoints.AddUninitialized(ReflectionCount);
			HazeTint.AddZeroed(ReflectionCount);
		}
		FVector Arm=D<GroundVeilRange && LampSpots.IsValidIndex(Road) ?
			(Bulb-LampSpots[Road]).GetSafeNormal2D() : FVector::ZeroVector;
		if(Market) Arm=StreetLights[Index]->GetForwardVector();
		// The imported bounds centre is a few millimetres off axis. Recover
		// the road's actual ±90° frame so reflected light stays on the beam.
		if(Trail && FMath::Abs(Arm.Y)>.999) Arm=FVector(0,Arm.Y>0.?1.:-1.,0);
		if(D<1450. && Joint<ReflectionCount)
		{
			// Waylamp records the footprint centre and the bulb in matching
			// order. Their horizontal separation follows the timber arm.
			if(!Arm.IsNearlyZero())
			{
				const FVector Side=FVector::UpVector^Arm;
				// Catch more amber in the bronze and split oak. Both the
				// forged and town cages share these two octagonal rims.
				const double Warm=Pulse*(1.-FMath::SmoothStep(875.,1450.,D));
				for(int Lip=0;Lip<2;++Lip)
				{
					for(int K=0;K<RimSides;++K)
					{
						const FVector2D& Ray=Circle[K*2];
						const FVector Out=Arm*Ray.X+Side*Ray.Y;
						const double Facing=FMath::Clamp(-(Out|Aim),0.,1.);
						const double Shine=Warm*Facing*(Lip ? 18. : 14.);
						HazePoints[Joint]=ToLamp+Out*(Lip?21.8:19.8)+FVector(0,0,Lip?14.9:-13.);
						HazeTint[Joint++]=Forged ? FColor(53,23,7,uint8(FMath::RoundToInt(Shine)))
							: FColor(137,55,11,uint8(FMath::RoundToInt(Shine)));
						HazePoints[Joint++]=ToLamp+Out*(Lip?23.13:20.26)+FVector(0,0,Lip?17.8:-16.7);
					}
				}
				if(Forged)
				{
					DBRoadLantern::TimberBounce(HazePoints,HazeTint,Joint,ToLamp,Aim,Arm,Side,Warm,Market?Index:Road);
				}
				else
				{
					// The underside of the imported diagonal runs from (8,233)
					// to (62,286) cm. Fade off at grazing angles and the back.
					const FVector Patch=ToLamp-Arm*47.+FVector(0,0,15.8);
					const double Facing=FMath::Clamp((Aim.Z-(Arm|Aim))*.707,0.,1.);
					HazePoints[Joint]=Patch;
					HazeTint[Joint++]=FColor(124,51,12,uint8(FMath::RoundToInt(14.*Warm*Facing)));
					for(int K=0;K<8;++K)
					{
						const FVector2D& Ray=Circle[K*2];
						HazePoints[Joint++]=Patch+(Arm+FVector(0,0,.98))*(Ray.X*21.)+Side*(Ray.Y*3.5);
					}
					// The post does not receive its own point light. On the road
					// the lit face is nearly edge-on, so carry a narrow, softer
					// reflection around its two corners. Keep the far edge dark.
					const FVector Upright=ToLamp-Arm*85.-FVector(0,0,22.);
					// Along the road both undersides are nearly edge-on. Carry
					// reflected colour onto the chamfered sides immediately above
					// the hanger and along the sloping brace, leaving the top dark.
					for(int Face:{-1,1})
					{
						const FVector Normal=Side*Face;
						const double Glance=FMath::Max(0.,-(Aim|Normal));
						for(int Rail=0;Rail<2;++Rail)
						{
							const FVector Centre=Rail ? ToLamp+Normal*6.85-Arm*12.+FVector(0,0,46.6)
								: ToLamp+Normal*4.85-Arm*49.+FVector(0,0,18.6);
							const FVector Along=Rail?Arm:(Arm+FVector::UpVector);
							const FVector Across=Rail?FVector::UpVector:(FVector::UpVector-Arm);
							HazePoints[Joint]=Centre;
							HazeTint[Joint++]=FColor(131,57,14,uint8(FMath::RoundToInt((Rail?18.:14.)*Warm*Glance)));
							for(int K=0;K<8;++K)
							{
								const FVector2D& Ray=Circle[K*2];
								const double Length=Rail?(Ray.X<0.?48.:26.):21.;
								HazePoints[Joint++]=Centre+Along*(Length*Ray.X)+Across*(Ray.Y*(Rail?3.:1.9));
							}
						}
					}
					for(int Face:{0,-1,1})
					{
						const FVector Normal=Face?Side*Face:Arm;
						const FVector Grain=Upright+Normal*8.85+Arm*(Face?5.:0.);
						const double Glance=FMath::Clamp(-(Grain.GetSafeNormal()|Normal),0.,1.);
						HazePoints[Joint]=Grain;
						HazeTint[Joint++]=FColor(112,54,15,uint8(FMath::RoundToInt((Face?12.:28.)*Warm*Glance)));
						for(int K=0;K<8;++K)
						{
							const FVector2D& Ray=Circle[K*2];
							const FVector Across=Face?Arm*(Ray.X>0.?3.2:8.5):Side*7.5;
							HazePoints[Joint++]=Grain+Across*Ray.X+FVector(0,0,Ray.Y*(Ray.Y>0?59.:118.));
						}
					}
				}
			}
		}
		const FVector Right=((FMath::Abs(Aim.Z)>.99 ? FVector::RightVector:FVector::UpVector)^Aim).GetSafeNormal();
		const FVector Up=Aim^Right;
		const double T=Time*6.8+Index*2.4;
		const double Curl=1.5*FMath::Sin(T)+.62*FMath::Sin(T*2.13);
		// The flame grows when its own pool brightens. Damp the high
		// frequencies so the tip never rises past the top of the cage.
		const double Rise=1.+.09*FMath::Sin(T*.83)+.06*FMath::Sin(T*1.72)+.45*(Wick-1.);
		// Put the luminous plane behind every upright. At a grazing angle
		// the old plane cut through the rear guard halfway down the cage.
		// A 17 cm radius rail at 17 cm height, plus its 2.65 cm collar,
		// fits inside 27 cm even when the camera looks sharply upwards.
		const FVector Halo=Forged ? ToLamp+Aim*27. : ToLamp;
		const FVector Centre=Halo-Up*3.+Right*(Curl*.18);
		// Keep the hot core fixed on the cage. A little moving air elongates
		// the softer outer shoulder, with a different phase on each post.
		const double Drift=FMath::Sin(Time*.76+Index*2.4);
		FVector Rays[Sides];
		for(int K=0;K<Sides;++K)
			Rays[K]=Right*Circle[K].X+Up*(Circle[K].Y*1.065);
		HazePoints.Add(Centre);
		// The market is viewed at arm's length against pale cobbles. Keep
		// the hot centre small and let the cage interrupt the softer halo.
		const double HeatScale=Market ? .68 : 1.;
		HazeTint.Emplace(255,Forged?124:196,Forged?23:78,uint8(FMath::Min(255,FMath::RoundToInt(213.*Wick*HeatScale))));
		for(int R=0;R<UE_ARRAY_COUNT(Radius);++R)
		{
			// A narrow honey-coloured tongue over a deeper orange reservoir.
			// Desaturate the outer mist without washing out the guard bars.
			const double Amber=Forged ? (R==0?.44:R<3?.225:.37) : (R==0?.53:.31);
			const FColor Tint(Heat[R],uint8(Heat[R]*Amber),uint8(Heat[R]*(R==0?.105:.038)),
				uint8(FMath::RoundToInt(Alpha[R]*(R<2 ? Wick : Pulse)*HeatScale)));
			const FVector Shoulder=Halo+(Right*(.092*Drift)+Up*.087)*(Radius[R]*Radius[R]/Radius[UE_ARRAY_COUNT(Radius)-1]);
			for(int K=0;K<Sides;++K)
			{
				if(R<2)
				{
					// Broader fuel bed and a crooked tip lifting above it.
					const double X=Circle[K].X,Y=Circle[K].Y;
					const double Tip=FMath::Max(0.,Y);
					const double Width=Radius[R]*(1.-(Forged?.69:.45)*Tip);
					const double Height=Forged ? (R==0?6.4:10.8) : (R==0?5.2:10.4);
					HazePoints.Add(Centre+Right*(Width*X+Curl*Tip*Tip)+Up*(Y*Height*(Y>0?Rise:.78)));
				}
				else HazePoints.Add(Shoulder+Rays[K]*Radius[R]);
				HazeTint.Add(Tint);
			}
		}
		// Scattered light in the road mist extends from the bright verge
		// toward the wheel tracks. Retain a soft shoulder as the real pool fades.
		const double GroundGlow=Pulse*(.33+.38*FMath::SmoothStep(1650.,2870.,D))*
			FMath::SmoothStep(370.,860.,D)*(1.-FMath::SmoothStep(3950.,GroundVeilRange,D));
		// The square already has a correctly lit raised terrace. A veil
		// following the terrain raster would sit below its actual paving.
		if(Market || GroundGlow<.025)
		{
			for(int K=0;K<1+2*FootSides;++K) HazePoints.Add(Centre);
			HazeTint.AddZeroed(1+2*FootSides);
			continue;
		}
		// Keep the pool fixed to the verge while the camera orbits. The
		// lamp arm points inward across the road, its normal along the rut.
		const FVector Inward=Arm.IsNearlyZero()?FVector::RightVector:Arm;
		// Hollowpine posts stand 5–6 m off centre. Let their soft spill
		// reach the wheel tracks without brightening the grass at the base.
		const FVector Along=(FVector::UpVector^Inward)*280.;
		const double HalfWidth=Trail?220.:150.;
		FVector Foot=ToLamp+Inward*(Trail?228.:128.);
		const FVector PatchCentre=Eye+Foot;
		const double Height=Elevation(PatchCentre.X,PatchCentre.Y)-Eye.Z;
		const double GradeA=Elevation(PatchCentre.X+Along.X,PatchCentre.Y+Along.Y)-Eye.Z-Height;
		const double GradeB=Elevation(PatchCentre.X-Along.X,PatchCentre.Y-Along.Y)-Eye.Z-Height;
		Foot.Z=Height+42.+3.*Drift;
		HazePoints.Add(Foot);
		HazeTint.Emplace(62,29,9,uint8(FMath::RoundToInt(17.*GroundGlow)));
		for(int R=0;R<2;++R)
		{
			const FColor RingTint=R==0 ? FColor(30,12,3,uint8(FMath::RoundToInt(9.*GroundGlow))):FColor(0,0,0,0);
			for(int K=0;K<FootSides;++K)
			{
				const FVector2D& Ray=Circle[2*K];
				const double Scale=R==0?.46:1.;
				const double SlopeOffset=(Ray.X>0.?GradeA:GradeB)*FMath::Abs(Ray.X);
				HazePoints.Add(Foot+Scale*(Along*Ray.X+Inward*(Ray.Y*HalfWidth)+FVector::UpVector*(SlopeOffset-31.)));
				HazeTint.Add(RingTint);
			}
		}
	}
	if(HazePoints.IsEmpty())
	{
		if(LanternHaze) LanternHaze->SetVisibility(false);
		return;
	}
	// Collapse unused strips onto a real lamp rather than including the
	// camera origin in the illuminated section's bounds.
	const FVector Anchor=HazePoints[ReflectionCount];
	for(;Joint<ReflectionCount;++Joint) HazePoints[Joint]=Anchor;
	if(!LanternHaze)
	{
		LanternHaze=NewObject<UProceduralMeshComponent>(this);
		LanternHaze->SetupAttachment(RootComponent);
		LanternHaze->SetCastShadow(false);
		LanternHaze->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		LanternHaze->SetCanEverAffectNavigation(false);
		LanternHaze->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight")));
		LanternHaze->RegisterComponent();
	}
	LanternHaze->SetVisibility(true);
	LanternHaze->SetWorldLocation(Eye);
	// Avoid rebuilding the section as one or two posts cross the padded
	// boundary. Spare triangles collapse to a point and shade no pixels.
	const auto* Section=LanternHaze->GetProcMeshSection(0);
	const int32 Previous=Section ? Section->ProcVertexBuffer.Num() : 0;
	const int32 Spare=Previous-HazePoints.Num();
	if(Spare>=0 && Spare<=2*Stride)
	{
		if(Spare)
		{
			HazePoints.Reserve(Previous);
			for(int32 K=0;K<Spare;++K) HazePoints.Add(Anchor);
			HazeTint.AddZeroed(Spare);
		}
		LanternHaze->UpdateMeshSection(0,HazePoints,{}, {},HazeTint,{});
		return;
	}
	TArray<int32> Faces;
	Faces.Reserve(((HazePoints.Num()-ReflectionCount)/Stride)*3*((2*UE_ARRAY_COUNT(Radius)-1)*Sides+3*FootSides)
		+3*(ReflectionCount/ReflectionStride)*(4*RimSides+PatchCount*8));
	auto Fan=[&](int Base,int Count,int Rings)
	{
		for(int K=0;K<Count;++K)
		{
			const int A=Base+1+K,B=Base+1+(K+1)%Count;
			Faces.Append({Base,A,B});
			for(int J=Count;J<Count*Rings;J+=Count)
				Faces.Append({A+J-Count,A+J,B+J,B+J,B+J-Count,A+J-Count});
		}
	};
	for(int Base=0;Base<ReflectionCount;Base+=ReflectionStride)
	{
		for(int Lip=0;Lip<2;++Lip)
		{
			const int First=Base+2*RimSides*Lip;
			for(int K=0;K<RimSides;++K)
			{
				const int A=First+2*K,B=First+2*((K+1)%RimSides);
				Faces.Append({A,A+1,B,B,A+1,B+1});
			}
		}
		for(int Patch=0;Patch<PatchCount;++Patch)
			Fan(Base+4*RimSides+Patch*9,8,1);
	}
	for(int Base=ReflectionCount;Base<HazePoints.Num();Base+=Stride)
	{
		Fan(Base,Sides,UE_ARRAY_COUNT(Radius));
		Fan(Base+GlassCount,FootSides,2);
	}
	LanternHaze->CreateMeshSection(0,HazePoints,Faces,{}, {},HazeTint,{},false);
}

void ADBWorld::TownLighting(bool Night)
{
	FarTownLights(Night);
	if(!Night && LanternHaze) LanternHaze->SetVisibility(false);
	if(!Night && NightMist) NightMist->SetVisibility(false);
	if (Fixtures.IsEmpty())
	{
		auto* Glass=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Window"));
		auto* Lamp=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Lantern"));
		auto* Coal=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Ember"));
		auto* Wick=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CooledFlame"));
		FixtureMaterials.Add(Wick);
		FixtureMaterials.Add(Glass);FixtureMaterials.Add(Lamp);FixtureMaterials.Add(Coal);
		// build_square places the market lamps by their imported post
		// pivot, while BuildRegions placed their bulbs near the uprights.
		// Reuse only those pools and move the source out to the hanging wick.
		// Keep the original component for its collision and interaction traces.
		auto FitMarketLantern=[&](UStaticMeshComponent* Piece)
		{
			const FTransform& WorldPose=Piece->GetComponentTransform();
			if(FVector::DistSquared2D(WorldPose.GetLocation(),MarketSquare)>FMath::Square(MarketRadius) ||
				!WorldPose.GetScale3D().Equals(FVector::OneVector,.001)) return false;
			int32 Match=INDEX_NONE;
			double Best=FMath::Square(110.);
			const FVector Socket=WorldPose.TransformPosition(FVector(0,0,230));
			for(int32 I=0;I<StreetLights.Num();++I)
			{
				auto* Candidate=StreetLights[I].Get();
				const double Gap=FVector::DistSquared(Candidate->GetComponentLocation(),Socket);
				if(Gap>=Best || Candidate->AttenuationRadius!=1080.f ||
					Candidate->ComponentHasTag(MarketLanternTag) || Candidate->ComponentHasTag(HearthPoolTag) ||
					RoadLanterns.Contains(I)) continue;
				Match=I;
				Best=Gap;
			}
			if(Match==INDEX_NONE) return false;
			const FTransform Local=WorldPose.GetRelativeTransform(GetActorTransform());
			const FBox Bounds=Piece->GetStaticMesh()->GetBoundingBox();
			FVector Foot=Bounds.GetCenter();
			Foot.Z=Bounds.Min.Z;
			FVector Bulb;
			if(!DBRoadLantern::Build(*this,Local.TransformPosition(Foot),Local.Rotator().Yaw,Match%6,Bulb))
				return false;
			auto* Light=StreetLights[Match].Get();
			Light->ComponentTags.Add(MarketLanternTag);
			Light->SetRelativeLocationAndRotation(Bulb,Local.GetRotation());
			Light->SetLightColor(FLinearColor(1.f,.337f,.078f));
			Light->SetSourceRadius(14.f);
			Light->SetSoftSourceRadius(32.f);
			Light->SetSpecularScale(.18f);
			Piece->SetHiddenInGame(true);
			UE_LOG(LogTemp,Display,TEXT("Hearthhaven market lantern: pool %d, wick %s"),
				Match,*Light->GetComponentLocation().ToString());
			return true;
		};
		auto Scan=[&](UStaticMeshComponent* Piece)
		{
			if (!Piece || !Piece->GetStaticMesh()) return;
			const FString Model=Piece->GetStaticMesh()->GetName();
			const bool Brazier=Model==TEXT("brazier");
			const bool Post=Model==TEXT("lamp_post");
			const bool MarketPost=Post && Piece->GetOwner()!=this &&
				FVector::DistSquared2D(Piece->GetComponentLocation(),MarketSquare)<=FMath::Square(MarketRadius);
			if(MarketPost && FitMarketLantern(Piece)) return;
			const bool OpenFire=Brazier || Model==TEXT("cook_fire");
			if(OpenFire)
			{
				const float Scale=FMath::Abs(Piece->GetComponentScale().Z);
				const FVector Base=Piece->GetComponentTransform().TransformPosition(FVector(0,0,Brazier?102:12));
				FHearth& Fire=Fires.Add_GetRef(FHearth{Base,Scale});
				Fire.Indoor=Piece->ComponentHasTag(TEXT("DBIndoorSpit"));
				// Landmark centres the imported footprint, not the flame pivot.
				// Match only the companion bulbs placed at that exact centre
				// by Regions, Sanctuaries and Frontier. Leave posts and nearby
				// window, doorway and guard lights on their own circuits.
				const FBox Bounds=Piece->GetStaticMesh()->GetBoundingBox();
				FVector Ground=Bounds.GetCenter();
				Ground.Z=Bounds.Min.Z;
				Ground=Piece->GetComponentTransform().TransformPosition(Ground);
				for(int32 I=0;I<StreetLights.Num();++I)
				{
					auto* Bulb=StreetLights[I].Get();
					if(Bulb->AttenuationRadius!=1080.f || Bulb->ComponentHasTag(HearthPoolTag)) continue;
					const FVector Delta=Bulb->GetComponentLocation()-Ground;
					if(Delta.SizeSquared2D()>4. || RoadLanterns.Contains(I)) continue;
					auto AtHeight=[&](double Z){return FMath::Abs(Delta.Z-Z)<2.;};
					if(Brazier ? !(AtHeight(102.) || AtHeight(123.) || AtHeight(125.) || AtHeight(150.))
						: !(AtHeight(90.) || AtHeight(130.))) continue;
					Bulb->ComponentTags.Add(HearthPoolTag);
					Bulb->SetSourceRadius(25.f);
					// Keep the authored position for matching, then light the
					// spit from below. The original 1.3 m bulb sits in the roast.
					if(!Brazier)
						Bulb->SetWorldLocation(Base+FVector(0,0,FlameLightHeight*Scale));
					Fire.Light=Bulb;
					break;
				}
				UE_LOG(LogTemp,Verbose,TEXT("Hearth %s %s"),*Model,*Base.ToString());
			}
			const auto& Slots=Piece->GetStaticMesh()->GetStaticMaterials();
			for (int I=0;I<Slots.Num();++I)
			{
				const FString Part=Slots[I].MaterialSlotName.ToString().ToLower();
				// The sculpted flame slots are replaced by moving ribbons.
				if(OpenFire && (Part.EndsWith(TEXT("_flame")) || Part.EndsWith(TEXT("_ember"))))
				{
					if(auto* Empty=DBAssets::Find<UMaterialInterface>(TEXT("World/M_CooledFlame")))
						Piece->SetMaterial(I,Empty);
					continue;
				}
				auto* Lit=Part.EndsWith(TEXT("_glass"))?Glass:Part.EndsWith(TEXT("_flame"))?(Post ? Coal : Lamp):Part.EndsWith(TEXT("_ember"))?Coal:nullptr;
				// Only the animated roadside cages have a replacement flame.
				if (Post && Wick && Piece->ComponentHasTag(TEXT("RoadBurner")) && Part.EndsWith(TEXT("_flame")))
					Lit=Wick;
				if (!Lit) continue;
				// If an older map lacks the companion pool, the imported
				// flame is emissive even in daylight. Hide just this slot.
				auto* Original=MarketPost && Wick && Part.EndsWith(TEXT("_flame")) ? Wick : Piece->GetMaterial(I);
				FixtureMaterials.AddUnique(Original);
				Fixtures.Add({Piece,I,Original,Lit});
			}
		};
		TInlineComponentArray<UStaticMeshComponent*> Parts(this);
		for (auto* Part:Parts) Scan(Part);
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) Scan(It->GetStaticMeshComponent());
		// Older square maps contain fixed bulbs at the cook fire and forge.
		// Let the animated hearth own the pool, leaving other lamps alone.
		for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
		{
			const FVector Bulb=It->GetActorLocation();
			for(const FHearth& Fire:Fires)
			{
				const FVector Delta=Bulb-Fire.Base;
				if(Delta.SizeSquared2D()<FMath::Square(25.) && FMath::Abs(Delta.Z)<120.)
				{
					It->GetLightComponent()->SetVisibility(false);
					UE_LOG(LogTemp,Display,TEXT("Replaced fixed hearth light at %s"),*Bulb.ToString());
					break;
				}
			}
		}
		int32 Shared=0;
		for(const auto& Fire:Fires) if(Fire.Light && Fire.Light->ComponentHasTag(HearthPoolTag)) ++Shared;
		UE_LOG(LogTemp,Display,TEXT("Night fixtures %d pools %d shared hearths %d"),Fixtures.Num(),StreetLights.Num(),Shared);
		// Broaden the pool at the edge of the cartway while keeping the
		// inverse-square falloff and a finite source inside the lantern cage.
		for(int32 Index:RoadLanterns)
		{
			auto* PostLight=StreetLights[Index].Get();
			// At 7.75 m spacing the full road can put eight overlapping
			// light volumes in view. Fade the ground illumination across
			// two post intervals beyond the 25 m flicker zone. This is a
			// renderer fade, leaving the glass and 80 m haze independent.
			// Shadow quality 1 halves the effective cap. Extend only the
			// Hollowpine run so its second pair still lights the tree trunks.
			const bool Pine = Stops.IsValidIndex(26) && FVector::DistSquared2D(
				PostLight->GetComponentLocation(),Stops[26].Position)<FMath::Square(6200.);
			// Keep the fourth pool on the knight at the approach camera.
			const bool GuardPost=Pine && FMath::Abs(PostLight->GetComponentLocation().X-Stops[26].Position.X-2555.)<100.;
			PostLight->MaxDrawDistance=GuardPost ? 7100.f : Pine ? 5800.f : 4200.f;
			PostLight->MaxDistanceFadeRange=Pine ? 1450.f : 1700.f;
			if(bCinematicSky) PostLight->MaxDrawDistance*=2.4f;
			PostLight->SetAttenuationRadius(RoadReach);
			PostLight->SetLightColor(FLinearColor(1.f,.45f,.16f));
			PostLight->SetSourceRadius(13.f);
			PostLight->SetSoftSourceRadius(31.f);
			PostLight->MarkRenderStateDirty();
		}
	}
	for (const auto& Fixture:Fixtures)
		if (IsValid(Fixture.Component)) Fixture.Component->SetMaterial(Fixture.Slot,Night ? Fixture.Lit : Fixture.Original);
	for(auto& Fire:Fires)
	{
		Fire.NextFrame=0.;
		if(!Fire.Light || !Fire.Light->ComponentHasTag(HearthPoolTag)) continue;
		Fire.Light->SetAttenuationRadius(Night?1080.f:680.f*Fire.Scale);
		Fire.Light->SetLightColor(Night?FLinearColor(1.f,.44f,.15f):FLinearColor(1.f,.215f,.038f));
	}
	for (int I=0;I<StreetLights.Num();++I)
	{
		auto* Light=StreetLights[I].Get();
		Light->SetIntensity(Night ? LanternPower(*Light,I) : 0.f);
		Light->SetVolumetricScatteringIntensity(bCinematicSky ? .42f : .38f);
	}
}


// Fires share a material and a fixed topology. Animate only the vertices
// near the player, with a separate phase for each fuel bed.
void ADBWorld::UpdateFires(const FVector& At)
{
	const double Time=GetWorld()->GetTimeSeconds();
	for (auto& Fire:Fires)
	{
		const double Range=FVector::DistSquared(At,Fire.Base);
		if(Fire.Asleep || Range>FMath::Square(5200.))
		{
			if(Fire.Flame && Fire.Flame->IsVisible())
			{
				Fire.Flame->SetVisibility(false);
				if(Fire.Light->ComponentHasTag(HearthPoolTag))
				{
					const int32 I=StreetLights.IndexOfByKey(Fire.Light);
					Fire.Light->SetIntensity(bNight ? LanternPower(*Fire.Light,I) : 0.f);
				}
				else Fire.Light->SetVisibility(false);
			}
			continue;
		}
		if(!Fire.Flame)
		{
			Fire.Flame=NewObject<UProceduralMeshComponent>(this);
			Fire.Flame->SetupAttachment(RootComponent);
			Fire.Flame->SetRelativeLocation(Fire.Base);
			Fire.Flame->SetRelativeScale3D(FVector(Fire.Scale));
			Fire.Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Fire.Flame->SetCastShadow(false);
			Fire.Flame->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight")));
			Fire.Flame->RegisterComponent();
		}
		if(!Fire.Light)
		{
			Fire.Light=NewObject<UPointLightComponent>(this);
			Fire.Light->SetupAttachment(RootComponent);
			Fire.Light->SetRelativeLocation(Fire.Base+FVector(0,0,FlameLightHeight*Fire.Scale));
			Fire.Light->SetCastShadows(false);
			Fire.Light->SetIntensityUnits(ELightUnits::Lumens);
			Fire.Light->SetLightColor(FLinearColor(1.f,.215f,.038f));
			Fire.Light->SetAttenuationRadius(Fire.Indoor?665.f:680.f*Fire.Scale);
			if(Fire.Indoor)
			{
				Fire.Light->SetLightColor(FLinearColor(1.f,.36f,.105f));
				UE_LOG(LogTemp,Display,TEXT("Animated indoor hearth at %s"),*Fire.Base.ToString());
			}
			Fire.Light->SetSourceRadius(25.f);
			if(Fire.Room)
			{
				// The room's bounced light is painted in. The hearth adds what moves: people, chairs and their shadows.
				Fire.Light->SetAttenuationRadius(980.f);
				Fire.Light->SetSourceRadius(9.f);
				Fire.Light->SetCastShadows(true);
				Fire.Light->SetLightingChannels(true,true,false);
			}
			Fire.Light->RegisterComponent();
		}
		if(!Fire.Flame->IsVisible())
		{
			Fire.Flame->SetVisibility(true);
			Fire.Light->SetVisibility(true);
			Fire.NextFrame=0.;
		}
		// Nearby fires follow the display. Distant lights need fewer uploads.
		if(Time<Fire.NextFrame && Range>FMath::Square(1200.)) continue;
		Fire.NextFrame=Time+(Range>FMath::Square(2600.) ? .11 : .055);
		const double T=Time+FMath::Sin(Fire.Base.X*.003+Fire.Base.Y*.005)*12.;
		const double Pulse=1.+.13*sin(T*8.1)+.07*sin(T*17.2)+.055*sin(T*3.6);
		// Return to the steady distant pool before the flame mesh retires.
		const double Weight=1.-FMath::SmoothStep(3800.*3800.,5200.*5200.,Range);
		const double Pool=bNight && Fire.Light->ComponentHasTag(HearthPoolTag)
			? LanternPower(*Fire.Light,StreetLights.IndexOfByKey(Fire.Light)) : 0.;
		// Fold the old room fill into the moving light so both fade together.
		const double Nearby=(Pool+(Fire.Indoor?86.:0.)+(bNight?9.:110.)*Fire.Scale)*Pulse;
		Fire.Light->SetIntensity(float(FMath::Lerp(Pool,Nearby,Weight))*(Fire.Room ? RoomFireShare() : 1.f));
		const bool First=Fire.Flame->GetNumSections()==0;
		auto& Points=FlameVertices;
		auto& Heat=FlameHeat;
		static const FHearthLayout Layout;
		Points.Reset(FHearthLayout::Bands*3);
		Heat.Reset(FHearthLayout::Bands*3);
		TArray<int32> Tris;
		if(First) Tris.Reserve(FHearthLayout::Connections*12);
		auto Band=[&](FVector P,FVector Wing,FColor Core,bool Start)
		{
			const int J=Points.Num();
			Points.Append({P-Wing,P,P+Wing});
			const FColor Edge(Core.R,Core.G,Core.B,0);
			Heat.Append({Edge,Core,Edge});
			if(First && !Start) Tris.Append({J-3,J,J-2,J-2,J,J+1,J-2,J+1,J-1,J-1,J+1,J+2});
		};
		const double Gust=13.+13.*sin(T*3.);
		for(int I=0;I<FHearthLayout::Tongues;++I)
		{
			const double A=I*2.39996, Phase=T*(5.2+.19*I)+A;
			const FVector Axis=Layout.TongueAxis[I],Wing(-Axis.Y,Axis.X,0);
			// Each tongue curls in a different phase. Push hotter filaments
			// from the coals toward the cooler tips as the fuel burns.
			const double Age=.5+.5*sin(Phase);
			const double H=(94.-I*1.85)*Pulse*(.54+.55*Age+.13*cos(1.71*Phase));
			const double Radius=5.+I*1.13;
			for(int J=0;J<FHearthLayout::Rows;++J)
			{
				const double U=double(J)/(FHearthLayout::Rows-1);
				const double Eddy=Phase-U*8.5;
				const double Curl=sin(Eddy);
				const double Lift=Curl*.5+.5;
				const FVector P=Axis*(Radius*(1.-U*.22)+U*13.*Curl)
					+FVector(U*U*Gust,U*12.*cos(Eddy),U*H);
				// A thin neck can pinch off a hot pocket. Limit additive
				// overlap in the centre under the higher night exposure.
				const double W=Layout.Width[J]*(.37+.92*Lift);
				const double Opacity=(bNight?36.:156.)*(.22+.78*Lift)*(1.-U*U);
				const double Hot=(1.-U)*(.4+.6*Lift);
				Band(P,Wing*W,FColor(252,uint8(5.+73.*Hot*Hot),uint8(4.*Hot),uint8(Opacity)),J==0);
			}
		}
		// Small, low flames in the gaps between the logs. Their slower
		// breathing leaves patches of red visible between bright surges.
		for(int I=0;I<FHearthLayout::Coals;++I)
		{
			const FVector Axis=Layout.CoalAxis[I],Wing(-Axis.Y,Axis.X,0);
			const double Glow=.5+.5*sin(T*3.7+I*4.1);
			const FVector P=Axis*Layout.CoalRadius[I]+FVector(0,0,2.);
			Band(P,Wing*5.,FColor(210,8,0,0),true);
			Band(P+FVector(0,0,5.),Wing*6.,FColor(242,14,0,uint8((bNight?23.:94.)*(.4+.6*Glow))),false);
			Band(P-Axis*5.+FVector(0,0,11.+9.*Glow),Wing,FColor(201,3,0,0),false);
		}
		for(int I=0;I<FHearthLayout::Sparks;++I)
		{
			const double Life=FMath::Frac((T+100.)*(.55+.049*I)+I*.618);
			const FVector P(14.*cos(I*7.+Life*5.)+26.*Life,21.*sin(I*3.+Life*6.),20.+145.*Life);
			const FVector W=Layout.SparkWing[I];
			Band(P,W,FColor(255,59,4,0),true);
			Band(P+FVector(.4,0,3.8),W*.66,FColor(255,120,13,uint8(244.*(1.-Life))),false);
		}
		if(First) Fire.Flame->CreateMeshSection(0,Points,Tris,{}, {},Heat,{},false);
		else Fire.Flame->UpdateMeshSection(0,Points,{}, {},Heat,{});
	}
}
