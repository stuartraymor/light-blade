#include "Encounters/DBGameMode.h"

#include "DBAssets.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "World/DBWorld.h"
#include "Engine/World.h"

using namespace dblade;

bool ADBGameMode::CityCanBeUsed() const { return !InFight() && (World->bFrontier ? World->InTown(Hero->GetActorLocation()) : Hero->GetActorLocation().X < DBPath::GateX); }

void ADBGameMode::VisitVendor()
{
	if (InFight() || Hero->Rules.State==HeroState::Dead) return;
	const int I=World->NearbyVendor(Hero->GetActorLocation());
	if (I==INDEX_NONE)
	{
		const int Resident=World->NearbyLocal(Hero->GetActorLocation());
		if (Resident!=INDEX_NONE) VisitResident(Resident);
		else if (const int Route=World->NearbyCaravan(Hero->GetActorLocation()); Route!=INDEX_NONE)
			VisitCaravan(Route);
		return;
	}
	if (!CityCanBeUsed()) return;
	if (I==0)
	{
		if (Hero->Record.Draughts>=5)
		{
			ADBHud::Notify(this,EDBPanel::Info,TEXT("Rowan"),TEXT("Your pouch is full."));
			return;
		}
		Hero->Record.Draughts=5;
		ADBHud::Notify(this,EDBPanel::Info,TEXT("Rowan"),TEXT("Five healing draughts packed. Press Q when wounded."));
	}
	else
	{
		Hero->Rules.Focus=100.f;
		ADBHud::Notify(this,EDBPanel::Info,TEXT("Tide"),TEXT("Focus restored. Hold left-click to choose a technique."));
	}
	SaveCity();
	UE_LOG(LogTemp,Display,TEXT("Village service %d draughts %d focus %.0f"),I,Hero->Record.Draughts,Hero->Rules.Focus);
}

void ADBGameMode::Forge()
{
	if (!CityCanBeUsed() || Hero->Rules.State==HeroState::Dead)
	{
		ADBHud::Notify(this, EDBPanel::Info, TEXT("Hearthhaven forge"), TEXT("Return home with H after combat to visit the smith."));
		return;
	}
	auto& Bag=Hero->Record;
	const int Cost=1+Bag.Weapon;
	if (Bag.Weapon>=8 || Bag.Scales+Bag.Silk<Cost)
	{
		ADBHud::Notify(this, EDBPanel::Info, TEXT("Hearthhaven forge"), Bag.Weapon>=8 ? FString(TEXT("Your blade is fully tempered.")) :
			FString::Printf(TEXT("Bring %d hunting materials or silk. You have %d."),Cost,Bag.Scales+Bag.Silk));
		return;
	}
	const int Used=FMath::Min(Bag.Scales,Cost);
	Bag.Scales-=Used;
	Bag.Silk-=Cost-Used;
	++Bag.Weapon;
	UE_LOG(LogTemp,Display,TEXT("Forge edge %d spent %d"),Bag.Weapon,Cost);
	Hero->RefreshStats();
	SaveCity();
	ADBHud::Notify(this, EDBPanel::Info, TEXT("Blade tempered"), FString::Printf(TEXT("Edge +%d   |   Attack %.0f"),Bag.Weapon,Hero->Rules.BladeAttack));
}

// Parcels, gifts, bounties and surveys are offered again.
void ADBGameMode::RenewWork()
{
	Hero->Record.DeliveredRoutes=0;
	Hero->Record.VillageGifts=0;
	Hero->Record.PaidBounties=0;
	Hero->Record.bSurveyPaid=false;
}

void ADBGameMode::Rest()
{
	if (!CityCanBeUsed()) return;
	bNight = !bNight;
	++Outings;
	RenewWork();
	Hero->Rules.Health = Hero->Rules.MaxHealth;
	Hero->Rules.Stamina = 100.f;
	Hero->Rules.Focus = FMath::Max(Hero->Rules.Focus, 25.f);
	Hero->Record.Draughts = FMath::Max(Hero->Record.Draughts, 3);
	Hero->Record.ManaTonics = FMath::Max(Hero->Record.ManaTonics, 2);
	Hero->Record.StaminaTonics = FMath::Max(Hero->Record.StaminaTonics, 2);
	Hero->Record.Wards = FMath::Max(Hero->Record.Wards, 1);
	Hero->Record.WardFrames = 0;
	Profile->Forfeited.Reset(); // new creatures take the old ones' places
	// An interrupted encounter applies only to its original watch. A fresh
	// hunt must not inherit a repeated-exit penalty when its first fight loads.
	ResumedEncounter.Invalidate();
	Profile->LastExitEncounter.Invalidate();
	DBFiles::Write(Profile, Slot(TEXT("profile")), 2);
	SavedDay = World->GetDay() + (bNight ? 0 : 1);
	SavedHour = -1.f; // wake at the start of the new watch
	ResumeClock();
	FillWilds();
	bWarnedThisOuting = false;
	SaveCity();
	DBAssets::Play(this, TEXT("fire"), Hero->GetActorLocation());
	ADBHud::Notify(this, EDBPanel::Info, bNight ? TEXT("Lanterns glow") : TEXT("Morning returns"), TEXT("You feel restored. The hearth replenished your draughts, tonics and wards."));
}

void ADBGameMode::UseSupply(int32 I)
{
	if (!Hero || Hero->Rules.State == HeroState::Dead || Hero->Rules.Health <= 0.f) return;
	// A click in Super::PlayerTick and a polled hotkey can request the same slot.
	if (I < 0 || I >= 4 || LastSupplyFrame[I] == GFrameCounter) return;
	LastSupplyFrame[I] = GFrameCounter;
	FDBHeroRecord& Bag = Hero->Record;
	auto Feedback = [this](const FString& Message)
	{
		if (!World->bFrontier) return;
		if (auto* Player = GetWorld()->GetFirstPlayerController())
			if (auto* Hud = Cast<ADBHud>(Player->GetHUD())) Hud->SupplyFeedback(Message);
	};
	auto Restore = [&Feedback](int32& Count, float& Value, float Limit, float Amount, const TCHAR* Stat, const TCHAR* Empty)
	{
		if (Count <= 0) { Feedback(Empty); return false; }
		if (Value >= Limit)
		{
			Feedback(FString::Printf(TEXT("%s already full"), Stat));
			return false;
		}
		--Count;
		const float Before = Value;
		Value = FMath::Min(Limit, Value + Amount);
		Feedback(FString::Printf(TEXT("%s +%d"), Stat, FMath::CeilToInt(Value - Before)));
		return true;
	};
	auto& Rules = Hero->Rules;
	switch (I)
	{
	case 0:
		if (!Restore(Bag.Draughts, Rules.Health, Rules.MaxHealth, Rules.MaxHealth * 0.35f, TEXT("Health"), TEXT("No healing draughts"))) return;
		break;
	case 1:
		if (!Restore(Bag.ManaTonics, Rules.Focus, 100.f, 50.f, TEXT("Focus"), TEXT("No focus tonics"))) return;
		break;
	case 2:
		if (!Restore(Bag.StaminaTonics, Rules.Stamina, 100.f, 60.f, TEXT("Stamina"), TEXT("No stamina tonics"))) return;
		Rules.ClearExhaustion();
		break;
	case 3:
		if (Bag.WardFrames > 0) { Feedback(TEXT("Ward already active")); return; }
		if (Bag.Wards <= 0) { Feedback(TEXT("No wards left")); return; }
		--Bag.Wards;
		Bag.WardFrames = 12 * TicksPerSecond;
		Feedback(TEXT("Half damage for 12 seconds"));
		if (!World->bFrontier) ADBHud::Notify(this, EDBPanel::Info, TEXT("Ward active"), TEXT("Incoming damage is halved for 12 seconds."));
		break;
	default:
		return;
	}
	DBAssets::Play(this, TEXT("heal"), Hero->GetActorLocation());
}

void ADBGameMode::Drink()
{
	UseSupply(0);
}
