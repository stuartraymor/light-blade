#include "World/DBWorld.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"

namespace
{
	TAutoConsoleVariable<float> LanternPower(TEXT("db.Lantern.Power"),.42f,TEXT("Brightness of the hip lantern on open roads"));
	TAutoConsoleVariable<float> LanternWood(TEXT("db.Lantern.Wood"),.65f,TEXT("Share of that brightness left in the heart of the forest"));
	// Where the light sits, in centimetres from the glass.
	TAutoConsoleVariable<float> LanternAhead(TEXT("db.Lantern.Ahead"),90.f,TEXT("Light offset ahead of the hip lantern"));
	TAutoConsoleVariable<float> LanternAside(TEXT("db.Lantern.Aside"),45.f,TEXT("Light offset out to the hero's side"));
	TAutoConsoleVariable<float> LanternAbove(TEXT("db.Lantern.Above"),45.f,TEXT("Light offset above the hip lantern"));
	// Where the lantern itself hangs, from the hero's feet. Far enough out to be seen past the cloak.
	TAutoConsoleVariable<float> LanternFore(TEXT("db.Lantern.Fore"),4.f,TEXT("Lantern ahead of the hero"));
	TAutoConsoleVariable<float> LanternOut(TEXT("db.Lantern.Out"),52.f,TEXT("Lantern out to the hero's left"));
	TAutoConsoleVariable<float> LanternHigh(TEXT("db.Lantern.High"),84.f,TEXT("Lantern above the ground"));
	TAutoConsoleVariable<float> LanternRim(TEXT("db.Lantern.Rim"),5.f,TEXT("Lumens of the warm edge on the bearer's cloak and arm. Lights nothing else"));
	TAutoConsoleVariable<float> LanternRimBack(TEXT("db.Lantern.RimBack"),42.f,TEXT("That light behind the lantern, so that it grazes the back of the cloak"));
	TAutoConsoleVariable<float> LanternReach(TEXT("db.Lantern.Reach"),780.f,TEXT("Reach on open roads in centimetres"));
	TAutoConsoleVariable<float> LanternWoodReach(TEXT("db.Lantern.WoodReach"),360.f,TEXT("Reach in the heart of the forest in centimetres"));
	TAutoConsoleVariable<float> LanternMist(TEXT("db.Lantern.Mist"),.30f,TEXT("How far it lights the mist on open roads; never in the forest"));
}

// The small light in Hand Lantern in Whisperfang and Lanternwood Palisade at
// Night. It hangs at the traveller's left hip wherever it is truly dark. It
// shows the next few steps and leaves everything beyond them to the imagination.
void ADBWorld::UpdateHandLantern(const APawn& Bearer,float DeltaSeconds)
{
	const FVector Feet=Bearer.GetActorLocation();
	// Lit once the dusk is deep, never by day. In a town it is put out wherever
	// a street lamp is near, and burns low in the unlit corners.
	float Need=1.f;
	if(TownWeight>.01f)
	{
		double Lamp=1.e12;
		for(const auto& Light:StreetLights) if(Light && Light->Intensity>1.f) Lamp=FMath::Min(Lamp,FVector::DistSquared2D(Light->GetComponentLocation(),Feet));
		Need=FMath::Lerp(1.f,.75f*float(FMath::SmoothStep(350.,700.,FMath::Sqrt(Lamp))),TownWeight);
	}
	const float Goal=float(FMath::SmoothStep(.15f,.85f,OpenAir.Night))*Need*(1.f-RoomLit); // a warehouse with one lamp still wants the lantern
	HandGlow=FMath::Lerp(HandGlow,Goal,1.f-FMath::Exp(-DeltaSeconds*1.6f));
	if(HandGlow<.02f)
	{
		if(HandLight && HandLight->IsVisible())
		{
			HandLight->SetVisibility(false);
			if(HandRim) HandRim->SetVisibility(false);
			if(HandCage) HandCage->SetVisibility(false);
			if(HandWick) HandWick->SetVisibility(false);
		}
		return;
	}
	if(!HandLight)
	{
		HandLight=NewObject<UPointLightComponent>(this);
		HandLight->SetupAttachment(RootComponent);
		HandLight->SetMobility(EComponentMobility::Movable);
		HandLight->SetIntensityUnits(ELightUnits::Lumens);
		HandLight->SetLightColor(FLinearColor(1.f,.50f,.20f));
		HandLight->SetAttenuationRadius(880.f);
		HandLight->SetSourceRadius(4.f);
		HandLight->SetSoftSourceRadius(9.f);
		HandLight->SetSpecularScale(.35f);
		HandLight->SetVolumetricScatteringIntensity(0.f);
		// The hero stands against the flame. Their shadow would turn the cloak
		// into a black shape and hide half the pool.
		HandLight->SetCastShadows(false);
		HandLight->SetLightingChannels(true,true,false); // rooms are lit on the second channel
		HandLight->RegisterComponent();
		// A second, tiny light at the flame itself, on a channel of its own. It gives
		// the near side of the bearer a warm edge and leaves the ground alone.
		HandRim=NewObject<UPointLightComponent>(this);
		HandRim->SetupAttachment(RootComponent);
		HandRim->SetMobility(EComponentMobility::Movable);
		HandRim->SetIntensityUnits(ELightUnits::Lumens);
		HandRim->SetLightColor(FLinearColor(1.f,.50f,.20f));
		HandRim->SetAttenuationRadius(95.f);	// not as far as the other side of the cloak
		HandRim->SetSourceRadius(3.f);
		HandRim->SetSpecularScale(.35f);
		HandRim->SetVolumetricScatteringIntensity(0.f);
		HandRim->SetCastShadows(false);
		HandRim->SetLightingChannels(false,false,true);
		HandRim->RegisterComponent();
		auto Hang=[&](UStaticMesh* Mesh,double Height)->UStaticMeshComponent*
		{
			if(!Mesh) return nullptr;
			auto* Part=NewObject<UStaticMeshComponent>(this);
			Part->SetupAttachment(RootComponent);
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetStaticMesh(Mesh);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// The flame is inside, so the cage must not shut its light in.
			Part->SetCastShadow(false);
			Part->SetRelativeScale3D(FVector(Height/FMath::Max(1.,Mesh->GetBoundingBox().GetSize().Z)));
			Part->RegisterComponent();
			return Part;
		};
		HandCage=Hang(DBAssets::Find<UStaticMesh>(TEXT("ArtExpansion/Characters/Tools/TradeTools/TradeTools/StaticMeshes/TT_WatchLantern")),25.);
		HandWick=Hang(DBAssets::Shape(TEXT("Sphere")),5.);
		if(HandWick) HandWick->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Lantern")));
	}
	HandLight->SetVisibility(true);
	HandRim->SetVisibility(true);
	// The outfit can change, so look again each time.
	Bearer.ForEachComponent<UPrimitiveComponent>(false,[](UPrimitiveComponent* Part)
	{
		const FLightingChannels Now=Part->LightingChannels;
		if(!Now.bChannel2) Part->SetLightingChannels(Now.bChannel0,Now.bChannel1,true);
	});
	if(HandCage) HandCage->SetVisibility(true);
	if(HandWick) HandWick->SetVisibility(true);

	const double Time=GetWorld()->GetTimeSeconds();
	const double Pace=DeltaSeconds>0.f ? FMath::Min(1.,FVector::Dist2D(Feet,HandFrom)/DeltaSeconds/420.) : 0.;
	HandFrom=Feet;
	HandSway=FMath::Lerp(HandSway,Pace,1.-FMath::Exp(-DeltaSeconds*5.));
	const FRotator Turn(0.,Bearer.GetActorRotation().Yaw,0.);
	const double Swing=FMath::Sin(Time*8.2)*HandSway*5.+FMath::Sin(Time*1.3)*.8;
	const FVector Hook=Feet+Turn.RotateVector(FVector(LanternFore.GetValueOnGameThread()+Swing,-LanternOut.GetValueOnGameThread(),LanternHigh.GetValueOnGameThread()+FMath::Abs(FMath::Sin(Time*8.2))*HandSway*2.));
	if(HandCage)
	{
		// Hang the middle of the model on the hook, wherever its pivot is.
		const FRotator Lean(Swing*1.6,Turn.Yaw,0.);
		const FVector Middle=HandCage->GetStaticMesh()->GetBoundingBox().GetCenter()*HandCage->GetRelativeScale3D();
		HandCage->SetWorldLocationAndRotation(Hook-Lean.RotateVector(Middle),Lean);
	}
	if(HandWick) HandWick->SetWorldLocation(Hook);
	// The light itself sits higher, out to the side and well ahead. That spreads the
	// pool on the ground instead of burning a white spot. With no shadow it shines
	// through the hero: from straight beside them it drew a pale stripe down every
	// pleat on the far side of the cloak.
	HandRim->SetWorldLocation(Hook+Turn.RotateVector(FVector(-LanternRimBack.GetValueOnGameThread(),-4.,8.)));
	HandLight->SetWorldLocation(Hook+Turn.RotateVector(FVector(LanternAhead.GetValueOnGameThread(),
		-LanternAside.GetValueOnGameThread(),LanternAbove.GetValueOnGameThread())));
	// It warns before anything can be seen: the flame cowers as creatures close in.
	double Threat=1.e12;
	for(const FVector& Beast:Prowlers) Threat=FMath::Min(Threat,FVector::DistSquared2D(Beast,Feet));
	const double Dread=1.-FMath::SmoothStep(900.,2600.,FMath::Sqrt(Threat));
	HandDread=FMath::Lerp(HandDread,Dread,1.-FMath::Exp(-DeltaSeconds*1.4));
	// A few metres of sight on the road. In the heart of the forest only the
	// next step or two, and no glow in the mist, so the black stays black.
	const float Deep=float(FMath::SmoothStep(.25f,.85f,CanopyShade));
	HandLight->SetAttenuationRadius(FMath::Max(60.f,FMath::GridSnap(FMath::Lerp(LanternReach.GetValueOnGameThread(),LanternWoodReach.GetValueOnGameThread(),Deep),20.f)));
	HandLight->SetVolumetricScatteringIntensity(FMath::GridSnap(LanternMist.GetValueOnGameThread()*(1.f-Deep),.05f));
	const double Strength=150.*LanternPower.GetValueOnGameThread()*FMath::Lerp(1.f,LanternWood.GetValueOnGameThread(),Deep);
	// A guttering flame, now and then a longer dip.
	const double Gutter=FMath::PerlinNoise1D(Time*5.1)*.10+FMath::PerlinNoise1D(Time*13.7)*.05
		-.22*FMath::Max(0.,FMath::PerlinNoise1D(Time*.43)-.35);
	// Under the crowns the camera opens by two stops or more. Give that back here,
	// or the little flame would burn white and spoil the dark around it.
	const double Eased=FMath::Pow(2.,-FMath::Clamp(double(Exposure-OpenAir.Exposure),0.,3.));
	const double Flame=Eased*HandGlow*(1.+Gutter*(1.+2.2*HandDread))*(1.-.42*HandDread)*(.24+.76*GustLeft(Feet,5));
	HandLight->SetIntensity(float(Strength*Flame));
	HandRim->SetIntensity(float(LanternRim.GetValueOnGameThread()*Flame));
}
