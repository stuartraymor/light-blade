#include "World/DBWorld.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace DBDread
{
	constexpr double GustSpeed=1500.,GustReach=5200.,GustSpan=15.;
	constexpr double GustFar=6000.;

	double Ease(double From,double To,double Value) { return FMath::SmoothStep(From,To,Value); }
}

// Light is safety at night, so now and then it is taken away. Nothing here
// touches the rules of a fight: the lamps still count as lamplight while a gust
// has them down.
//   A gust puts out the road lamps one after another towards the traveller.
//   Cloud slides over the moon and the open country sinks into black.
//   Far lightning, on wet nights, shows for a moment what stands in the field.
//   Mist rises around the traveller while something is stalking them.
void ADBWorld::UpdateDread(const FVector& At,float DeltaSeconds,bool Chance)
{
	using namespace DBDread;
	const double Now=GetWorld()->GetTimeSeconds();
	const float Dark=OpenAir.Dark(),Out=1.f-TownWeight;

	double Threat=1.e12;
	for(const FVector& Beast:Prowlers) Threat=FMath::Min(Threat,FVector::DistSquared2D(Beast,At));
	const float Stalked=float(1.-Ease(1500.,4200.,FMath::Sqrt(Threat)))*Dark*Out;
	StalkMist=FMath::Lerp(StalkMist,Stalked,1.f-FMath::Exp(-DeltaSeconds*.22f));

	// A dark spell of about half a minute every minute or two.
	const float Veil=Chance ? 1.f-.80f*float(Ease(.06,.34,FMath::PerlinNoise1D(Now*.019))) : 1.f;
	MoonVeil=FMath::Lerp(MoonVeil,Veil,1.f-FMath::Exp(-DeltaSeconds*.5f));

	if(Chance && Dark>.7f && Out>.7f && GustAge<0.)
	{
		GustWait-=DeltaSeconds;
		if(GustWait<=0.) RaiseGust(At);
	}
	if(GustAge>=0.)
	{
		GustAge+=DeltaSeconds;
		if(GustAge>GustSpan || Dark<.3f)
		{
			// Leave no lamp dark behind a traveller who has moved on.
			GustAge=-1.;
			GustWait=FMath::FRandRange(80.,190.);
			if(bNight) TownLighting(true);
			GustedGlass.Reset();
		}
	}

	if(Chance && Weather.Rain>.35f && Dark>.6f && FlashAge<0.)
	{
		FlashWait-=DeltaSeconds;
		if(FlashWait<=0.) FlashAge=0.;
	}
	// Two soft swells and never more, half a second apart, to spare
	// photosensitive eyes. The second one shows what has moved since the first.
	double Glare=FlashHeld;
	if(FlashAge>=0.)
	{
		FlashAge+=DeltaSeconds;
		Glare=FMath::Max(Glare,.75*Ease(0.,.07,FlashAge)*(1.-Ease(.10,.36,FlashAge))
			+Ease(.55,.64,FlashAge)*(1.-Ease(.70,1.35,FlashAge)));
		if(FlashAge>1.4)
		{
			FlashAge=-1.;
			FlashWait=FMath::FRandRange(24.,70.);
		}
	}
	Flash=float(Glare)*Dark;
	if(SkyDome && Flash!=AppliedFlash)
		SkyDome->SetScalarParameterValue(TEXT("Flash"),Flash);
	if(FMath::Abs(Flash-AppliedFlash)>.004f || FMath::Abs(MoonVeil-AppliedVeil)>.02f)
		LayDaylight(FMath::GridSnap(CanopyShade,1.f/64.f));
}

void ADBWorld::RaiseGust(const FVector& At)
{
	// It comes down the road from the far lamps, or out of the dark if there are none.
	const double Turn=FMath::FRandRange(0.,2.*UE_DOUBLE_PI);
	FVector From=At+FVector(FMath::Cos(Turn),FMath::Sin(Turn),0.)*DBDread::GustReach;
	double Best=0.;
	for(const int32 I:RoadLanterns)
	{
		const FVector Lamp=StreetLights[I]->GetComponentLocation();
		const double D=FVector::Dist2D(Lamp,At);
		if(D<DBDread::GustReach && D>Best) { Best=D; From=Lamp; }
	}
	GustWay=(At-From).GetSafeNormal2D();
	GustFrom=At-GustWay*DBDread::GustReach;
	GustAge=0.;
	DBAssets::Play(this,TEXT("wind"),At-GustWay*1800.,.42f,.62f);
}

// What is left of a flame standing here, from 0 to 1.
float ADBWorld::GustLeft(const FVector& P,int32 Salt) const
{
	using namespace DBDread;
	if(GustAge<0.) return 1.f;
	const double Since=GustAge-FMath::Max(0.,(P-GustFrom)|GustWay)/GustSpeed;
	if(Since<=0.) return 1.f;
	// Each wick smoulders for its own time, then catches again unevenly.
	const double Rest=2.4+1.1*(((Salt*37)%11+11)%11)/10.;
	const double Lit=FMath::Max(1.-Ease(0.,.32,Since),Ease(Rest,Rest+1.5,Since)*(.86+.14*FMath::Sin(Since*21.+Salt)));
	return float(FMath::Lerp(Lit,1.,Ease(Rest+1.5,Rest+2.6,Since)));
}

// The cage must not glow once its flame is out.
void ADBWorld::GustGlass(int32 Lamp,bool Lit)
{
	if(Lit ? GustedGlass.Remove(Lamp)==0 : GustedGlass.Contains(Lamp)) return;
	if(!Lit) GustedGlass.Add(Lamp);
	const FVector P=StreetLights[Lamp]->GetComponentLocation();
	for(const auto& Fixture:Fixtures)
		if(IsValid(Fixture.Component) && Fixture.Component->Bounds.GetBox().ExpandBy(40.).IsInsideOrOn(P))
			Fixture.Component->SetMaterial(Fixture.Slot,Lit ? Fixture.Lit : Fixture.Original);
}
