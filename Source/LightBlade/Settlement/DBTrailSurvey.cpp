#include "Settlement/DBTrailSurvey.h"
#include "Components/PrimitiveComponent.h"
#include "Encounters/DBGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "World/DBWorld.h"

FString ADBGameMode::SurveyLabel() const
{
	const auto& Bag=Hero->Record;
	if(!Bag.bSurveyOpen) return {};
	if(DBSurvey::Complete(Bag))
		return FString::Printf(TEXT("Report to Wren in Greenvale for %d gold."),DBSurvey::Reward);
	FString Missing;
	for(int I=0;I<UE_ARRAY_COUNT(DBSurvey::Names);++I)
	{
		if(Bag.SurveyKinds & (1u<<I)) continue;
		if(!Missing.IsEmpty()) Missing+=TEXT(", ");
		Missing+=DBSurvey::Names[I];
	}
	return FString::Printf(TEXT("%d/%d seen. Look for %s in the Golden Vale. Keep each animal in view for a moment."),
		DBSurvey::Count(Bag),DBSurvey::Goal,*Missing);
}

void ADBGameMode::VisitShepherd(const FString& Name)
{
	auto& Bag=Hero->Record;
	if(Bag.bSurveyPaid) return;
	if(Bag.bSurveyOpen && !DBSurvey::Complete(Bag))
	{
		ADBHud::Notify(this,EDBPanel::Info,Name,SurveyLabel());
		return;
	}
	const FDBHeroRecord Before=Bag;
	const bool Claim=Bag.bSurveyOpen;
	Bag.SurveyKinds=0;
	Bag.bSurveyPaid=Claim;
	Bag.bSurveyOpen=!Claim;
	if(Claim) Bag.Gold+=DBSurvey::Reward;
	if(!SaveCity())
	{
		Bag=Before;
		return;
	}
	Survey={};
	UE_LOG(LogTemp,Display,TEXT("Wren survey %s gold=%d"),Claim?TEXT("paid"):TEXT("accepted"),Bag.Gold);
	const FString Message=Claim ?
		FString::Printf(TEXT("Now I know where to graze the flock. You earned %d gold."),DBSurvey::Reward) :
		FString::Printf(TEXT("Scout the Golden Vale for me. Watch %d different wild animals, then return for %d gold. See F1."),
			DBSurvey::Goal,DBSurvey::Reward);
	ADBHud::Notify(this,Claim ? EDBPanel::Reward : EDBPanel::Info,Name,Message);
}

bool ADBGameMode::SurveyMarker(FVector& At, FString& Name, float& Progress, float& Alpha) const
{
	const UPrimitiveComponent* Body=Survey.Body.Get();
	if(!Survey.Samples || Survey.FadeTime<=0.f || !Body || !Body->IsVisible() || !Body->IsRegistered()) return false;
	if(FVector::DistSquared(Body->Bounds.Origin,Hero->GetActorLocation())>FMath::Square(DBSurvey::Range)) return false;
	At=Body->Bounds.Origin+FVector::UpVector*Body->Bounds.BoxExtent.Z;
	Name=DBSurvey::Names[FMath::CountTrailingZeros(uint32(Survey.Kind))];
	Name[0]=FChar::ToUpper(Name[0]);
	Progress=Survey.Samples/3.f;
	Alpha=FMath::Min(1.f,Survey.FadeTime*3.f);
	return true;
}

void ADBGameMode::UpdateSurvey(float DeltaSeconds)
{
	auto& Bag=Hero->Record;
	Survey.FadeTime=FMath::Max(0.f,Survey.FadeTime-DeltaSeconds);
	if(DBSurvey::Complete(Bag)) return;
	auto* PC=GetWorld()->GetFirstPlayerController();
	const auto* Hud=PC ? Cast<ADBHud>(PC->GetHUD()) : nullptr;
	if(!PC || (Hud && Hud->NeedsPointer()) || InFight() || Hero->Rules.Health<=0.f || DeltaSeconds>.25f)
	{
		Survey={};
		return;
	}
	Survey.Delay-=DeltaSeconds;
	if(Survey.Delay>0.f) return;
	Survey.Delay=.2f;

	// Require three consecutive samples from the actual view. A fast pan
	// across the herd or leaving the map open should not fill the journal.
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye,View);
	uint8 Kind;
	auto* Body=World->SurveySubject(*Hero,Eye,View.Vector(),Bag.SurveyKinds,Kind);
	if(!Body)
	{
		if(Survey.Samples<3) Survey.Samples=0;
		return;
	}
	if(Survey.Body.Get()!=Body || Survey.Kind!=Kind || Survey.Samples==3)
		Survey.Samples=0;
	Survey.Body=Body;
	Survey.Kind=Kind;
	Survey.FadeTime=.5f;
	if(++Survey.Samples<3) return;

	const uint8 Before=Bag.SurveyKinds;
	Bag.SurveyKinds|=Kind;
	if(!SaveCity())
	{
		Bag.SurveyKinds=Before;
		Survey={};
		Survey.Delay=5.f;
		return;
	}
	// Give the player time to read one identification before another
	// species in the same patch starts filling the marker.
	Survey.FadeTime=1.55f;
	Survey.Delay=1.55f;
	const auto* SpeciesName=DBSurvey::Names[FMath::CountTrailingZeros(uint32(Kind))];
	UE_LOG(LogTemp,Display,TEXT("Wren sighting %s kinds=%d"),SpeciesName,int(Bag.SurveyKinds));
	if(DBSurvey::Complete(Bag))
		ADBHud::Notify(this,EDBPanel::Info,TEXT("Field notes complete"),TEXT("Return to Wren in Greenvale for your reward."));
}
