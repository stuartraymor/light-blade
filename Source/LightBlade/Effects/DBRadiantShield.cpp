#include "Player/DBHero.h"
#include "Effects/DBFxMesh.h"
#include "Encounters/DBGameMode.h"
#include "Creatures/DBMonster.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

// After "Radiant Shield": a glass dome with gold seals pressed into it. The
// first two ranks carry one seal on a round shield at the left hand.
void ADBHero::AnimateShield()
{
	const bool Active=Rules.ShieldFrames>0 && Rules.ShieldPoints>0.f;
	if((!Active && Rules.ShieldImpact<=0) || Rules.State==dblade::HeroState::Dead)
	{
		if(ShieldVeil && ShieldVeil->IsVisible()) ShieldVeil->SetVisibility(false);
		return;
	}
	if(!ShieldVeil)
	{
		ShieldVeil=NewObject<UProceduralMeshComponent>(this);
		ShieldVeil->SetupAttachment(RootComponent);
		ShieldVeil->SetUsingAbsoluteRotation(true);
		DBFx::Prepare(ShieldVeil);
		ShieldVeil->RegisterComponent();
	}
	// A breaking hit clears ShieldFrames immediately, but the cooldown
	// continues. Use it for the last ripple so the seals don't jump ahead.
	const double Age=Active ? dblade::Hero::ShieldDuration-Rules.ShieldFrames :
		dblade::Hero::ShieldRecovery-Rules.ShieldCooldown;
	const double Left=FMath::Clamp(double(Rules.ShieldPoints)/Rules.ShieldCapacity(),0.,1.);
	DBFx::FWard Ward;
	Ward.Rank=Rules.WardCastRank;
	Ward.Time=Age/dblade::TicksPerSecond;
	Ward.Impact=FMath::Clamp(double(Rules.ShieldImpact)/18.,0.,1.);
	Ward.Cast=Active ? 1.-FMath::SmoothStep(0.,24.,Age) : 0.;
	const double Pulse=Ward.Impact*Ward.Impact;
	Ward.Radius=(Ward.Rank==1?26.:Ward.Rank==2?67.:119.)*(1.-.176*Ward.Cast)+4.*Pulse;
	Ward.Front=GetActorForwardVector();
	Ward.Side=GetActorRightVector();
	Ward.Centre=Ward.Front*(Ward.Rank==1?51.:Ward.Rank==2?65.:0.)+
		Ward.Side*(Ward.Rank==1?-49.:Ward.Rank==2?-35.:0.)+FVector(0.,0.,Ward.Rank==1?116.:Ward.Rank==2?103.:97.);
	// The spring arm can retract inside the shell at doors and walls.
	// Fade before crossing it instead of drawing a ring around the lens.
	const double Distance=FVector::Dist(Camera->GetComponentLocation(),GetActorLocation()+Ward.Centre);
	const double Clearance=FMath::SmoothStep(Ward.Radius+2.,Ward.Radius+78.,Distance);
	if(Clearance<=0.)
	{
		if(ShieldVeil->IsVisible()) ShieldVeil->SetVisibility(false);
		return;
	}
	const double Sustain=Active ? FMath::SmoothStep(0.,27.,double(Rules.ShieldFrames))*(.62+.38*Left) : 0.;
	Ward.Light=Clearance*(Sustain+.35*Ward.Cast+.9*Pulse);
	// Aim the flash at the actual blow, even when flanked.
	Ward.Blow=Ward.Front;
	const ADBGameMode* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>();
	const ADBMonster* Attacker=Ward.Impact>0. && Mode ? Mode->ShieldAttacker() : nullptr;
	if(::IsValid(Attacker))
	{
		const FVector Towards=(Attacker->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
		if(!Towards.IsNearlyZero()) Ward.Blow=Towards;
	}
	ShieldVeil->SetVisibility(true);
	FDBFxCanvas Canvas;
	DBFx::Begin(Canvas,ShieldVeil);
	DBFx::Ward(Canvas,Ward);
	DBFx::Flush(ShieldVeil,Canvas);
}
