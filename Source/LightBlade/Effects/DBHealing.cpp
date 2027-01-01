#include "Player/DBHero.h"
#include "Effects/DBFxMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "ProceduralMeshComponent.h"

// After "Light Magic Awakening": a braid of gold and green light over a
// turning seal. Follows the pawn but not its turning animation. Runs on
// combat frames, so hitstop also holds the light.
void ADBHero::AnimateHealing()
{
	const bool Surge=Rules.Current==dblade::Move::DawnSurge;
	const int Remaining=Rules.MendRemaining();
	if((!Surge && Remaining<=0) || Rules.State==dblade::HeroState::Dead)
	{
		if(HealingVeil && HealingVeil->IsVisible()) HealingVeil->SetVisibility(false);
		return;
	}
	if(!HealingVeil)
	{
		HealingVeil=NewObject<UProceduralMeshComponent>(this);
		HealingVeil->SetupAttachment(RootComponent);
		HealingVeil->SetUsingAbsoluteRotation(true);
		DBFx::Prepare(HealingVeil);
		HealingVeil->RegisterComponent();
	}
	HealingVeil->SetVisibility(true);
	const double Age=Surge ? Rules.Frame : 120-Remaining;
	DBFx::FHeal Heal;
	Heal.bSurge=Surge;
	Heal.Rank=Surge && Rules.Frame<40 ? Rules.HealRank() : Rules.HealCastRank;
	Heal.Time=Age/dblade::TicksPerSecond;
	Heal.Rise=FMath::SmoothStep(0.,Surge?41.:16.,Age);
	// The surge blooms on its first healing tick, then settles.
	Heal.Bloom=Surge ? FMath::SmoothStep(28.,41.,Age)*(1.-.65*FMath::SmoothStep(44.,84.,Age)) : 0.;
	Heal.Fade=(1.-FMath::SmoothStep(92.,120.,Age))*FMath::SmoothStep(0.,9.,Age);
	Heal.Hand=Body->GetSocketLocation(TEXT("hand_l"))-GetActorLocation();
	FDBFxCanvas Canvas;
	DBFx::Begin(Canvas,HealingVeil);
	DBFx::Heal(Canvas,Heal);
	DBFx::Flush(HealingVeil,Canvas);
}
