#include "Encounters/DBTitans.h"

#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Encounters/DBPatrols.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "World/DBTitanArenas.h"
#include "World/DBWorld.h"

using namespace dblade;

static_assert(DBTitans::Count == DBTitanArenas::Count && int32(Species::HornedDemon) - int32(Species::Dragon) + 1 == DBTitans::Count);

void DBTitans::AddTitans(TArray<FDBMonsterRecord>& Records, int32 HeroLevel)
{
	FRandomStream Random(int32(uint32(Records[0].Seed) * 2246822519u ^ 0x51ab3c77u));
	for (int32 Site = 0; Site < Count; ++Site)
	{
		const uint8 Pack = uint8(FirstTitan + Site);
		if (Records.ContainsByPredicate([Pack](const FDBMonsterRecord& R) { return R.Pack == Pack; })) continue;
		auto& Lord = Records.AddDefaulted_GetRef();
		Lord.Id = FGuid::NewGuid();
		Lord.Seed = Random.GetUnsignedInt();
		Lord.Species = uint8(int32(Species::Dragon) + Site);
		Lord.Level = FMath::Clamp(HeroLevel + 1, 1, 30);
		Lord.Pack = Pack;
		// No home and no life: it sleeps until the hero comes near. One that was killed keeps the place where it fell.
		Lord.bDead = true;
		Lord.Health = 0.f;
	}
}

// Three times a second outside a fight.
void ADBGameMode::StepTitans()
{
	if (!World->bFrontier || StepCount % 20 != 13 || InFight() || Hero->Rules.State == HeroState::Dead || !World->HasArenas()) return;
	static const TCHAR* Names[] = { TEXT("The water moves"), TEXT("Embers under the snow"), TEXT("Something breathes in the rain") };
	static const TCHAR* Hints[] = { TEXT("A dragon lies under the flooded nave. Stay out of its line when its mouth glows violet."),
		TEXT("A winged demon holds the temple. Step aside when it gathers lightning."), TEXT("A horned demon waits on the terrace. Roll past its charge.") };
	const FVector Here = Hero->GetActorLocation();
	for (int32 Site = 0; Site < DBTitans::Count; ++Site)
	{
		const auto* Members = RankMembers.Find(FIntPoint(DBPatrols::PackSite, DBPatrols::PackRank + DBTitans::FirstTitan + Site - 1));
		if (!Members || Members->IsEmpty()) continue;
		ADBMonster& Lord = *Monsters[(*Members)[0]];
		const auto& Place = DBTitanArenas::Sites[Site];
		const FVector2D Seat = DBTitanArenas::Spot(Site, Place.LordRight, Place.LordAhead);
		const double Gap = FVector2D::Distance(FVector2D(Here), Seat);
		FDBMonsterRecord Record = Lord.Capture();
		if (Lord.Alive())
		{
			if (Gap > 21000. && !Lord.Rules.InFight())
			{
				Record.bDead = true;
				Record.Health = 0.f;
				Record.Home = FVector::ZeroVector;
				Lord.Apply(Record, Hero->Record.Level, bNight);
				TitansTold &= ~(1u << Site);
			}
			else if (Gap < 6200. && !(TitansTold & (1u << Site)))
			{
				TitansTold |= 1u << Site;
				ADBHud::Notify(this, EDBPanel::Danger, Names[Site], Hints[Site]);
			}
			continue;
		}
		if (!Record.Home.IsNearlyZero() || !Lord.IsHidden() || Gap > 15500. || Gap < 900.) continue;
		Record.Level = FMath::Clamp(Hero->Record.Level + 1, 1, 30);
		Record.Home = Record.Location = FVector(Seat.X, Seat.Y, World->Elevation(Seat.X, Seat.Y));
		Record.Yaw = float(FRotator::NormalizeAxis(Place.Yaw + 180.));
		Record.Health = 1.e9f;
		Record.bDead = Record.bReturning = false;
		Lord.Apply(Record, Hero->Record.Level, bNight);
		UE_LOG(LogTemp, Display, TEXT("Titans: %s waits %.0f m away with %.0f health"), *Lord.Title(), Gap * .01, Lord.Rules.Health);
	}
}
