#include "Encounters/DBGameMode.h"
#include "World/DBWorld.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Settlement/DBMarket.h"
#include "Settlement/DBBounties.h"
#include "Settlement/DBTrailSurvey.h"

namespace DBVillage
{
	constexpr int EscortGoal=1000; // centimetres along the sender's route
	constexpr int EscortBonus=5;
	int Bonus(const FDBHeroRecord& Bag)
	{
		return Bag.EscortCentimetres>=EscortGoal ? EscortBonus : 0;
	}

	struct FDispatch
	{
		int From, To;
		const TCHAR* Contact;
		const TCHAR* Goods;
		int Gold;
	};

	// IDs match the atlas, independent of the order actors stream in.
	constexpr FDispatch Orders[]={
		{1,0,TEXT("Mina"),TEXT("a sack of spring rye"),9},
		{2,17,TEXT("Remy"),TEXT("a case of lamp oil"),14},
		{3,0,TEXT("Orren"),TEXT("the ferry ledger"),18},
		{6,3,TEXT("Maret"),TEXT("the mill receipts"),16},
		{7,8,TEXT("Petra"),TEXT("a bundle of reeds"),18},
		{8,19,TEXT("Una"),TEXT("a customs seal"),18},
		{9,17,TEXT("Bryn"),TEXT("the watch orders"),15},
		{10,6,TEXT("Nessa"),TEXT("a millstone chisel"),17},
		{17,0,TEXT("Elsbeth"),TEXT("a crate of bark tea"),12},
		{22,6,TEXT("Nessa"),TEXT("a pouch of seed grain"),14}
	};

	const FDispatch* Find(int Origin)
	{
		for (const auto& Order : Orders) if (Order.From==Origin) return &Order;
		return nullptr;
	}

	// NPC display names carry a stable personal name followed by a trade.
	bool IsContact(const FString& Name, const TCHAR* Who)
	{
		const int Len=FCString::Strlen(Who);
		return Name.StartsWith(Who) && (Name.Len()==Len || Name[Len]==' ');
	}

	const DBBounties::FNotice* NoticeFor(const FString& Name,const FDBHeroRecord& Bag)
	{
		const auto* Taking=DBBounties::Active(Bag);
		for (const auto& Job:DBBounties::Notices)
			if ((!Taking || Taking==&Job) && !(Bag.PaidBounties&Job.Flag()) && IsContact(Name,Job.Contact))
				return &Job;
		return nullptr;
	}

	struct FService
	{
		const TCHAR* Resident;
		const TCHAR* Offer;
		int32 FDBHeroRecord::* Count;
		int32 Limit;
		uint32 Flag;
	};

	constexpr FService Offers[]={
		{TEXT("Mina"),TEXT("Trail bread (+1 stamina tonic)"),&FDBHeroRecord::StaminaTonics,5,1},
		{TEXT("Elsbeth"),TEXT("Herbal draught (+1 healing)"),&FDBHeroRecord::Draughts,5,2},
		{TEXT("Yara"),TEXT("Reed tea (+1 focus tonic)"),&FDBHeroRecord::ManaTonics,5,4},
		{TEXT("Bryn"),TEXT("Watch charm (+1 ward)"),&FDBHeroRecord::Wards,3,8},
		{TEXT("Nessa"),TEXT("Mill bread (+1 stamina tonic)"),&FDBHeroRecord::StaminaTonics,5,16},
		{TEXT("Ansel"),TEXT("Winter charm (+1 ward)"),&FDBHeroRecord::Wards,3,32},
		{TEXT("Marin"),TEXT("River tea (+1 focus tonic)"),&FDBHeroRecord::ManaTonics,5,64},
		{TEXT("Aven"),TEXT("Mountain herbs (+1 healing)"),&FDBHeroRecord::Draughts,5,128}
	};

	// Orren checks the delivery ledger. His purse is a once-per-watch
	// gift, so it persists with the existing gift flags and resets at rest.
	constexpr uint32 GuildPurse=1u<<8;
	constexpr int GuildGoal=3;
	constexpr int GuildGold=12;
	static_assert([]{
		for(const auto& Gift:Offers)
			if(Gift.Flag & GuildPurse) return false;
		return true;
	}());
	int Receipts(const FDBHeroRecord& Bag)
	{
		int Count=0;
		for(const auto& Order:Orders)
			if(Bag.DeliveredRoutes & (1u<<Order.From)) ++Count;
		return Count;
	}

	const FService* OfferFor(const FString& Name, const FDBHeroRecord& Bag)
	{
		for (const auto& Offer : Offers)
			if (!(Offer.Flag & Bag.VillageGifts) && Bag.*(Offer.Count)<Offer.Limit && IsContact(Name,Offer.Resident))
				return &Offer;
		return nullptr;
	}
}

const DBMarket::FStall* ADBGameMode::NearbyStall() const
{
	if (!World->bFrontier || InFight() || Hero->Rules.State==dblade::HeroState::Dead) return {};
	const FVector Here=Hero->GetActorLocation();
	const int Local=World->NearbyLocal(Here);
	if (World->LocalNames.IsValidIndex(Local))
	{
		for (const auto& Stall : DBMarket::Villagers)
			if (DBVillage::IsContact(World->LocalNames[Local],Stall.Name)) return &Stall;
	}
	return World->NearbyCaravan(Here)!=INDEX_NONE ? &DBMarket::Caravan : nullptr;
}

FString ADBGameMode::BuyProvision(const DBMarket::FStall* Expected, int OfferIndex)
{
	// The player can leave a seller or enter combat between drawing the
	// inventory and clicking. Never rely on the old button's enabled state.
	const auto* Stall=NearbyStall();
	if (!Stall || Stall!=Expected) return TEXT("Return to the trader.");
	if (!Stall->Offers.IsValidIndex(OfferIndex)) return {};
	auto& Bag=Hero->Record;
	const auto Offer=Stall->Quote(Bag,OfferIndex);
	const auto& Item=DBMarket::Goods[Offer.Slot];
	auto& Stock=Bag.*(Item.Count);
	auto& Funds=Bag.*(Offer.Payment);
	if (Stock>=Item.Limit) return TEXT("No room in your pouch.");
	if (Funds<Offer.Price)
		return Stall->IsWorkshop() ? TEXT("Requires ")+Offer.CostLabel() : FString(TEXT("Not enough gold."));
	const double Now=FPlatformTime::Seconds();
	if (Now<NextPurchaseTime) return {};
	NextPurchaseTime=Now+.4;
	Funds-=Offer.Price;
	++Stock;
	if (!SaveCity())
	{
		Funds+=Offer.Price;
		--Stock;
		return TEXT("Cancelled. Nothing spent.");
	}
	if (Stall->IsWorkshop())
	{
		UE_LOG(LogTemp,Display,TEXT("Workshop artisan=%s item=%s count=%d materials=%d silk=%d gold=%d"),
			Stall->Name,Item.Label,Stock,Bag.Scales,Bag.Silk,Bag.Gold);
		return FString::Printf(TEXT("%s +1    /    Used %s"),Item.Label,*Offer.CostLabel());
	}
	UE_LOG(LogTemp,Display,TEXT("Provision sale seller=%s item=%s cost=%d count=%d gold=%d"),
		Stall->Name,Item.Label,Offer.Price,Stock,Bag.Gold);
	return FString::Printf(TEXT("%s +1    /    Paid %d gold"),Item.Label,Offer.Price);
}

int ADBGameMode::DeliveryStop() const
{
	const auto* Order=DBVillage::Find(Hero->Record.ParcelOrigin);
	return Order ? Order->To : INDEX_NONE;
}

int ADBGameMode::DeliveryContact() const
{
	const auto* Order=DBVillage::Find(Hero->Record.ParcelOrigin);
	if (!Order) return INDEX_NONE;
	return World->LocalNames.IndexOfByPredicate([Order](const FString& Name)
	{
		return DBVillage::IsContact(Name,Order->Contact);
	});
}

FString ADBGameMode::DeliveryLabel() const
{
	const auto* Order=DBVillage::Find(Hero->Record.ParcelOrigin);
	if (!Order || !World->Stops.IsValidIndex(Order->To)) return FString();
	return FString::Printf(TEXT("Parcel   /   %s in %s   /   %dg"), Order->Contact, *World->Stops[Order->To].Label,
		Order->Gold+DBVillage::Bonus(Hero->Record));
}

// Compare actual movement along the road, independent of the input method.
// Short windows let a faster runner take a few steps and wait for the cart.
// Neither standing nearby, running into the drawbar nor teleporting pays.
void ADBGameMode::UpdateEscort(float DeltaSeconds)
{
	auto& Bag=Hero->Record;
	const FVector Here=Hero->GetActorLocation();
	FVector Cart, Forward;
	if(Bag.ParcelOrigin==INDEX_NONE || DBVillage::Bonus(Bag) || InFight() || Hero->Rules.State==dblade::HeroState::Dead ||
		!World->CaravanPosition(Cart,Forward) || FVector::DistSquared(Cart,Here)>FMath::Square(790.) ||
		World->NearbyCaravan(Cart)!=Bag.ParcelOrigin)
	{
		Escort={};
		return;
	}
	const FVector FootDelta=Here-Escort.Walker, Roll=Cart-Escort.Cart;
	if(Escort.Route!=Bag.ParcelOrigin || FootDelta.SizeSquared2D()>FMath::Square(170.) ||
		Roll.SizeSquared2D()>FMath::Square(48.) || DeltaSeconds>.25f)
	{
		Escort={Bag.ParcelOrigin,Here,Cart};
		return;
	}
	Escort.Walker=Here;
	Escort.Cart=Cart;
	Escort.Elapsed+=DeltaSeconds;
	Escort.Walked+=FVector::DotProduct(FootDelta,Forward);
	Escort.Rolled+=FVector::DotProduct(Roll,Forward);
	if(Escort.Elapsed<1.6) return;
	const int Advance=FMath::FloorToInt(FMath::Min(Escort.Walked,Escort.Rolled));
	Escort={Bag.ParcelOrigin,Here,Cart};
	if(Advance<10) return;
	const int Before=Bag.EscortCentimetres;
	Bag.EscortCentimetres=FMath::Min(DBVillage::EscortGoal,Before+Advance);
	if(!DBVillage::Bonus(Bag)) return;
	if(!SaveCity())
	{
		Bag.EscortCentimetres=Before;
		return;
	}
	UE_LOG(LogTemp,Display,TEXT("Escort completed route=%d cm=%d gold=%d"),Bag.ParcelOrigin,Bag.EscortCentimetres,Bag.Gold);
	ADBHud::Notify(this,EDBPanel::Info,TEXT("Caravan master"),
		FString::Printf(TEXT("Safe passage! Collect %d extra gold when you deliver our parcel."),DBVillage::EscortBonus));
}

FString ADBGameMode::EscortLabel() const
{
	const auto& Bag=Hero->Record;
	if(Escort.Route==INDEX_NONE || Escort.Route!=Bag.ParcelOrigin || DBVillage::Bonus(Bag)) return {};
	return FString::Printf(TEXT("Escort   %d/%d m   /   +%dg"),Bag.EscortCentimetres/100,
		DBVillage::EscortGoal/100,DBVillage::EscortBonus);
}

FString ADBGameMode::GuildLabel() const
{
	const auto& Bag=Hero->Record;
	const int Done=DBVillage::Receipts(Bag);
	if(Bag.VillageGifts & DBVillage::GuildPurse)
		return FString::Printf(TEXT("%d routes delivered. Orren paid the %d gold bonus this watch."),Done,DBVillage::GuildGold);
	if(Done>=DBVillage::GuildGoal)
		return FString::Printf(TEXT("Claim %d gold from Orren in Hearthhaven before you rest."),DBVillage::GuildGold);
	return FString::Printf(TEXT("%d/%d routes delivered. Take parcels from carts for Orren's %d gold bonus this watch."),
		Done,DBVillage::GuildGoal,DBVillage::GuildGold);
}

FString ADBGameMode::BountyLabel() const
{
	const auto& Bag=Hero->Record;
	const auto* Job=DBBounties::Active(Bag);
	if (!Job)
	{
		for (const auto& Next:DBBounties::Notices)
			if (!(Bag.PaidBounties&Next.Flag()) && World->Stops.IsValidIndex(Next.Stop))
				return FString::Printf(TEXT("Ask %s in %s for a bounty."),Next.Contact,*World->Stops[Next.Stop].Label);
		return TEXT("All bounties paid. Rest at a hearth for new work.");
	}
	if (!World->Stops.IsValidIndex(Job->Stop)) return {};
	const int32 Done=Job->Progress(Bag);
	if (Done==Job->Goal)
		return FString::Printf(TEXT("Return to %s in %s to claim %d gold."),Job->Contact,*World->Stops[Job->Stop].Label,Job->Gold);
	return FString::Printf(TEXT("Monsters defeated %d/%d. %s in %s offers %d gold."),Done,Job->Goal,
		Job->Contact,*World->Stops[Job->Stop].Label,Job->Gold);
}

FString ADBGameMode::VillagePrompt(int Resident, int Caravan) const
{
	const auto& Bag=Hero->Record;
	const auto* Order=DBVillage::Find(Bag.ParcelOrigin);
	if (World->LocalNames.IsValidIndex(Resident))
	{
		const auto& Name=World->LocalNames[Resident];
		if (Order && DBVillage::IsContact(Name,Order->Contact))
			return FString::Printf(TEXT("G   Deliver to %s   /   +%d gold"), Order->Contact, Order->Gold+DBVillage::Bonus(Bag));
		if (DBVillage::IsContact(Name,TEXT("Orren")) && !(Bag.VillageGifts & DBVillage::GuildPurse))
		{
			const int Done=DBVillage::Receipts(Bag);
			if(Done>=DBVillage::GuildGoal)
				return FString::Printf(TEXT("G   Claim guild bonus   /   +%d gold"),DBVillage::GuildGold);
			return FString::Printf(TEXT("G   Guild ledger   /   %d of %d routes"),Done,DBVillage::GuildGoal);
		}
		if (!Bag.bSurveyPaid && DBVillage::IsContact(Name,TEXT("Wren")))
		{
			if(!Bag.bSurveyOpen) return FString::Printf(TEXT("G   Take wildlife survey   /   %d gold"),DBSurvey::Reward);
			if(DBSurvey::Complete(Bag)) return FString::Printf(TEXT("G   Report to Wren   /   +%d gold"),DBSurvey::Reward);
			return FString::Printf(TEXT("G   Ask Wren   /   %d of %d species seen"),DBSurvey::Count(Bag),DBSurvey::Goal);
		}
		if (const auto* Job=DBVillage::NoticeFor(Name,Bag))
		{
			if (Bag.BountyStop!=Job->Stop)
				return FString::Printf(TEXT("G   Take %s's bounty   /   %d gold"),Job->Contact,Job->Gold);
			if (Job->Progress(Bag)==Job->Goal)
				return FString::Printf(TEXT("G   Claim bounty   /   +%d gold"),Job->Gold);
			return FString::Printf(TEXT("G   Ask %s   /   %d of %d beaten"),Job->Contact,Job->Progress(Bag),Job->Goal);
		}
		if (const auto* Gift=DBVillage::OfferFor(Name,Bag))
			return FString::Printf(TEXT("G   %s   /   %s"),Gift->Resident,Gift->Offer);
		return TEXT("G   Talk to ")+Name;
	}
	if (Order) return FString::Printf(TEXT("G   Ask about delivery to %s"), Order->Contact);
	const auto* Next=DBVillage::Find(Caravan);
	if (!Next || (Bag.DeliveredRoutes & (1u<<Next->From))) return TEXT("G   Talk to the caravan");
	return FString::Printf(TEXT("G   Take parcel to %s   /   %d gold"),*World->Stops[Next->To].Label,Next->Gold);
}

void ADBGameMode::VisitCaravan(int Route)
{
	World->HailCaravan();
	auto& Bag=Hero->Record;
	const auto* Order=DBVillage::Find(Bag.ParcelOrigin);
	if (!Order)
	{
		Order=DBVillage::Find(Route);
		if (!Order || (Bag.DeliveredRoutes & (1u<<Order->From)))
		{
			ADBHud::Notify(this,EDBPanel::Info,TEXT("Caravan master"),TEXT("The mailbag is empty. We load fresh goods when the watch changes."));
			return;
		}
		Bag.ParcelOrigin=Order->From;
		Bag.EscortCentimetres=0;
		Escort={};
		if (!SaveCity())
		{
			Bag.ParcelOrigin=INDEX_NONE;
			return;
		}
		UE_LOG(LogTemp,Display,TEXT("Parcel accepted %d to %d for %s"),Order->From,Order->To,Order->Contact);
	}
	FString Delivery=FString::Printf(TEXT("Take %s to %s in %s for %d gold. See F4."),
		Order->Goods,Order->Contact,*World->Stops[Order->To].Label,Order->Gold+DBVillage::Bonus(Bag));
	if(Route==Order->From && !DBVillage::Bonus(Bag))
		Delivery+=FString::Printf(TEXT(" Walk beside us for %d m to earn %d extra gold."),DBVillage::EscortGoal/100,DBVillage::EscortBonus);
	ADBHud::Notify(this,EDBPanel::Info,TEXT("Caravan master"),Delivery);
}

void ADBGameMode::VisitResident(int Resident)
{
	const FString& Name=World->LocalNames[Resident];
	auto& Bag=Hero->Record;
	const auto* Order=DBVillage::Find(Bag.ParcelOrigin);
	UE_LOG(LogTemp,Display,TEXT("Village conversation %s"),*Name);
	if (Order && DBVillage::IsContact(Name,Order->Contact))
	{
		const FDBHeroRecord Before=Bag;
		const int Extra=DBVillage::Bonus(Bag);
		const int Payment=Order->Gold+Extra;
		Bag.ParcelOrigin=INDEX_NONE;
		Bag.EscortCentimetres=0;
		Bag.DeliveredRoutes|=1u<<Order->From;
		Bag.Gold+=Payment;
		if (!SaveCity())
		{
			Bag=Before;
			return;
		}
		FString Message=Extra
			? FString::Printf(TEXT("The caravan paid %d gold, including %d for the escort."),Payment,Extra)
			: FString::Printf(TEXT("Right on time. The caravan paid %d gold for your delivery."),Payment);
		if(!(Bag.VillageGifts & DBVillage::GuildPurse) && DBVillage::Receipts(Bag)>=DBVillage::GuildGoal)
			Message+=DBVillage::IsContact(Name,TEXT("Orren"))
				? TEXT(" Speak to me again for your guild bonus.")
				: TEXT(" See Orren in Hearthhaven before you rest.");
		ADBHud::Notify(this,EDBPanel::Reward,Name,Message);
		UE_LOG(LogTemp,Display,TEXT("Parcel delivered %d to %s paid %d total %d"),Order->From,Order->Contact,Payment,Bag.Gold);
		return;
	}
	if (DBVillage::IsContact(Name,TEXT("Orren")) && !(Bag.VillageGifts & DBVillage::GuildPurse))
	{
		const int Done=DBVillage::Receipts(Bag);
		if(Done<DBVillage::GuildGoal)
		{
			ADBHud::Notify(this,EDBPanel::Info,Name,FString::Printf(
				TEXT("Deliver parcels on %d routes before you rest. I have %d receipts. Come back for %d gold."),
				DBVillage::GuildGoal,Done,DBVillage::GuildGold));
			return;
		}
		Bag.VillageGifts|=DBVillage::GuildPurse;
		Bag.Gold+=DBVillage::GuildGold;
		if(!SaveCity())
		{
			Bag.Gold-=DBVillage::GuildGold;
			Bag.VillageGifts&=~DBVillage::GuildPurse;
			return;
		}
		UE_LOG(LogTemp,Display,TEXT("Guild bonus receipts=%d paid=%d total=%d"),Done,DBVillage::GuildGold,Bag.Gold);
		ADBHud::Notify(this,EDBPanel::Reward,Name,FString::Printf(
			TEXT("Three routes in one watch! Here's your %d gold bonus. Come back next watch."),DBVillage::GuildGold));
		return;
	}
	if (!Bag.bSurveyPaid && DBVillage::IsContact(Name,TEXT("Wren")))
	{
		VisitShepherd(Name);
		return;
	}
	if (const auto* Job=DBVillage::NoticeFor(Name,Bag))
	{
		if (Bag.BountyStop==Job->Stop && Job->Progress(Bag)<Job->Goal)
		{
			ADBHud::Notify(this,EDBPanel::Info,Name,BountyLabel());
			return;
		}
		const bool Claim=Bag.BountyStop==Job->Stop;
		const FDBHeroRecord Before=Bag;
		if (Claim)
		{
			Bag.PaidBounties|=Job->Flag();
			Bag.BountyStop=INDEX_NONE;
			Bag.BountyStartKills=0;
			Bag.Gold+=Job->Gold;
		}
		else
		{
			Bag.BountyStop=Job->Stop;
			Bag.BountyStartKills=Bag.Kills;
		}
		if (!SaveCity())
		{
			Bag=Before;
			return;
		}
		UE_LOG(LogTemp,Display,TEXT("Bounty %s contact=%s goal=%d kills=%d paid=%d gold=%d"),
			Claim ? TEXT("claimed") : TEXT("accepted"),Job->Contact,Job->Goal,Bag.Kills,Claim ? Job->Gold : 0,Bag.Gold);
		FString Message=Claim
			? FString::Printf(TEXT("You earned %d gold."),Job->Gold)
			: FString::Printf(TEXT("%s Defeat %d monster%s anywhere. Check F1 for progress."),Job->Request,Job->Goal,Job->Goal==1 ? TEXT("") : TEXT("s"));
		if(Claim)
			for(const auto& Seller:DBMarket::Villagers)
				if(Seller.WatchStop==Job->Stop)
					Message+=FString::Printf(TEXT(" %s takes 1 gold off each supply until you rest."),Seller.Name);
		ADBHud::Notify(this,Claim ? EDBPanel::Reward : EDBPanel::Info,Name,Message);
		return;
	}
	FString Reply=World->LocalLines[Resident];
	if (const auto* Gift=DBVillage::OfferFor(Name,Bag))
	{
		++(Bag.*(Gift->Count));
		Bag.VillageGifts|=Gift->Flag;
		Reply+=FString(TEXT("   "))+Gift->Offer;
		if (!SaveCity())
		{
			--(Bag.*(Gift->Count));
			Bag.VillageGifts&=~Gift->Flag;
			return;
		}
		UE_LOG(LogTemp,Display,TEXT("Village gift %s total %d"),Gift->Resident,Bag.*(Gift->Count));
	}
	ADBHud::Notify(this,EDBPanel::Info,Name,Reply);
}
