#include "UI/DBHud.h"

#include "Encounters/DBGameMode.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Player/DBHero.h"
#include "Settlement/DBBounties.h"
#include "Settlement/DBMarket.h"
#include "Settlement/DBTrailSurvey.h"
#include "UI/DBPlaces.h"
#include "World/DBWorld.h"

// The menu window: the glass panel and icon tabs of Reference Art/Interface/World Map Reference.jpeg.

using namespace dblade;
using DBUi::Fade;

namespace
{
	constexpr float WindowWide = 536.f;
	const FLinearColor Muted(.24f, .24f, .28f);
	struct FTab { int32 Page; const TCHAR* Name; const FDBPiece* Mark; };
	const FTab Strip[] = {
		{ ADBHud::TabMap, TEXT("MAP"), &DBArt::GlyphMap }, { ADBHud::TabSkills, TEXT("SKILLS"), &DBArt::GlyphStar },
		{ ADBHud::TabSupplies, TEXT("INVENTORY"), &DBArt::GlyphPack }, { ADBHud::TabBlade, TEXT("GEAR"), &DBArt::GlyphBlade },
		{ ADBHud::TabFamiliar, TEXT("FAMILIAR"), &DBArt::GlyphFamiliar }, { ADBHud::TabQuests, TEXT("QUESTS"), &DBArt::GlyphScroll },
		{ ADBHud::TabGuild, TEXT("GUILD"), &DBArt::GlyphGuild }, { ADBHud::TabHero, TEXT("STATS"), &DBArt::GlyphBars } };
}

// ---------------------------------------------------------------- Window pieces

void ADBHud::TabStrip(float X, float Y, float Wide)
{
	const float Each = Wide / UE_ARRAY_COUNT(Strip);
	for (int32 I = 0; I < UE_ARRAY_COUNT(Strip); ++I)
	{
		const FTab& T = Strip[I];
		const float TX = X + I * Each;
		const bool bOpen = OpenTab == T.Page;
		const bool bOver = Press(TX, Y, Each, 66, [this, Page = T.Page]() { ToggleTab(Page); });
		Ui.Slice(bOpen ? DBArt::Tabon : DBArt::Tab, 24.f, .5f, TX + (bOpen ? -1.f : .5f), Y - (bOpen ? 2.f : 0.f), Each + (bOpen ? 2.f : -1.f), bOpen ? 70 : 66);
		const FLinearColor Ink = bOpen ? DBUi::Shade(255, 236, 196) : bOver ? DBTint::White : DBTint::Steel;
		if (bOver && !bOpen) Ui.Rect(TX + 4, Y + 4, Each - 8, 58, Fade(DBTint::Cyan, .12f));
		Ui.Middle(*T.Mark, TX + Each * .5f, Y + 26, 29, 29, Ink);
		float Size = 13.f;
		while (Size > 9.f && Ui.Wide(T.Name, Size, true) > Each - 5.f) Size -= .5f;
		Ui.Text(T.Name, TX + Each * .5f, Y + 53, Size, Ink, EDBAlign::Centre, true, .5f);
	}
}

float ADBHud::Section(const FString& Title, float X, float Y, float Wide, const FString& Note)
{
	Ui.Piece(DBArt::Strip, X, Y, Wide, 34);
	Ui.Text(Title, X + 10, Y + 17, 20.f, DBUi::Shade(164, 226, 250), EDBAlign::Left, true, .5f);
	if (!Note.IsEmpty()) Ui.Text(Note, X + Wide - 6, Y + 17, 16.f, DBTint::Steel, EDBAlign::Right);
	return Y + 52.f;
}

void ADBHud::Fact(const FString& Name, const FString& Value, float X, float Y, const FLinearColor& Ink)
{
	const float Pen = X + Ui.Text(Name + TEXT(": "), X, Y, 19.f, DBTint::Steel);
	Ui.Text(Value, Pen, Y, 19.f, Ink);
}

void ADBHud::PlacePicture(int32 Index, float X, float Y, float Wide, float High)
{
	if (!bPlacesTried) { bPlacesTried = true; Places = DBUi::Load(TEXT("places.jpg"), false); }
	constexpr float PW = 640.f, PH = 300.f;
	Ui.Rect(X, Y, Wide, High, FLinearColor(.006f, .014f, .02f));
	if (Places && Index >= 0 && Index < 30)
	{
		// Fill the frame without stretching.
		const float Scale = FMath::Max(Wide / PW, High / PH), SW = Wide / Scale, SH = High / Scale;
		Ui.Picture(Places, X, Y, Wide, High, (Index % 5) * PW + (PW - SW) * .5f, (Index / 5) * PH + (PH - SH) * .4f, SW, SH);
	}
	const FLinearColor Edge = Fade(DBTint::Steel, .75f);
	Ui.Rect(X, Y, Wide, 1.4f, Edge);
	Ui.Rect(X, Y + High - 1.4f, Wide, 1.4f, Edge);
	Ui.Rect(X, Y, 1.4f, High, Edge);
	Ui.Rect(X + Wide - 1.4f, Y, 1.4f, High, Edge);
}

float ADBHud::Missions(ADBGameMode* Game, float X, float Y, float Wide, float Size)
{
	const auto& Bag = Game->Hero->Record;
	float Used = 0.f;
	auto Task = [&](const FString& Words, const FString& State, bool bDone)
	{
		Ui.Middle(DBArt::GlyphCheck, X + 8, Y + Used, 17, 17, bDone ? DBTint::Green : DBTint::Steel);
		if (bDone) Ui.Middle(DBArt::GlyphTick, X + 9, Y + Used - 1, 17, 17, DBTint::Green);
		const float Room = Wide - 30.f - Ui.Wide(State, Size, true);
		FString Short = Words;
		while (Short.Len() > 6 && Ui.Wide(Short, Size) > Room) Short = Short.Left(Short.Len() - 1);
		if (Short.Len() < Words.Len()) Short = Short.TrimEnd() + TEXT("\u2026");
		const float Pen = X + 26 + Ui.Text(Short + (State.IsEmpty() ? TEXT("") : TEXT(": ")), X + 26, Y + Used, Size, DBTint::Pale);
		Ui.Text(State, Pen, Y + Used, Size, bDone ? DBTint::Green : DBTint::Gold, EDBAlign::Left, true);
		Used += Size * 1.55f;
	};
	if (const auto* Hunt = DBBounties::Active(Bag))
	{
		const int32 Done = Hunt->Progress(Bag);
		Task(FString::Printf(TEXT("%s's bounty"), Hunt->Contact), Done >= Hunt->Goal ? FString::Printf(TEXT("Claim %d gold"), Hunt->Gold) : FString::Printf(TEXT("%d/%d"), Done, Hunt->Goal), Done >= Hunt->Goal);
	}
	else Task(TEXT("Find a watch bounty"), TEXT("Open"), false);
	if (Bag.bSurveyOpen)
		Task(TEXT("Wren's field notes"), DBSurvey::Complete(Bag) ? FString(TEXT("Report")) : FString::Printf(TEXT("%d/%d"), DBSurvey::Count(Bag), DBSurvey::Goal), DBSurvey::Complete(Bag));
	if (Bag.ParcelOrigin != INDEX_NONE && Game->World->Stops.IsValidIndex(Game->DeliveryStop()))
		Task(TEXT("Parcel to ") + Game->World->Stops[Game->DeliveryStop()].Label, TEXT("Active"), false);
	const int32 Routes = FPlatformMath::CountBits(uint64(Bag.DeliveredRoutes));
	Task(TEXT("Guild deliveries"), FString::Printf(TEXT("%d/3"), FMath::Min(Routes, 3)), Routes >= 3);
	return Used;
}

// ---------------------------------------------------------------- The window

void ADBHud::DrawWindow(ADBGameMode* Game)
{
	if (OpenTab < 0) return;
	const float Fresh = FMath::Clamp(float(Now() - OpenedAt) / .15f, 0.f, 1.f);
	const float X = Ui.W - WindowWide - 22.f + 16.f * (1.f - Fresh), Y = 30.f, High = FMath::Min(WindowHigh, Ui.H - 170.f);
	Ui.Alpha = Fresh;
	Ui.Middle(DBArt::Smoke, X + WindowWide * .5f, Y + High * .5f, WindowWide * 1.35f, High * 1.25f, FLinearColor(0.f, .01f, .02f, .5f));
	Press(X, Y, WindowWide, High, []() {}); // clicks on the window stay in the window
	Ui.Slice(DBArt::Panel, 80.f, .5f, X, Y, WindowWide, High);
	TabStrip(X + 8, Y + 8, WindowWide - 16);
	const float L = X + 22.f, Inner = WindowWide - 44.f, Top = Y + 90.f;
	float End = Y + 420.f;
	switch (OpenTab)
	{
	case TabSkills: End = SkillsPage(Game, L, Top, Inner); break;
	case TabSupplies: End = SuppliesPage(Game, L, Top, Inner); break;
	case TabBlade: End = BladePage(Game, L, Top, Inner); break;
	case TabFamiliar: End = FamiliarPage(Game, L, Top, Inner); break;
	case TabQuests: End = QuestPage(Game, L, Top, Inner); break;
	case TabGuild: End = GuildPage(Game, L, Top, Inner); break;
	case TabSettings: End = SettingsPage(L, Top, Inner); break;
	case TabMap:
		Ui.Lines(TEXT("Follow the lantern trail through Sunfield Meadows. Watch for Rootcoil Serpents and Gloomweavers, gather their scales and silk, and return to the hearth whenever you need safety. The deepest forest is frightening, but retreat is always a brave choice."),
			L + 10, Section(TEXT("JOURNAL"), L, Top, Inner), Inner - 20, 20.f, DBTint::Pale);
		break;
	default: End = HeroPage(Game, L, Top, Inner);
	}
	Ui.Alpha = 1.f;
	// The first frame of a page is still transparent, so the fitted height is ready before it shows.
	WindowHigh = FMath::Clamp(End - Y + 26.f, 420.f, 890.f);
}

float ADBHud::SkillsPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	ADBHero* Hero = Game->Hero;
	const auto& Rules = Hero->Rules;
	float Row = Y;
	for (int32 Bank = 0; Bank < 2; ++Bank)
	{
		const bool bChoosing = SwapFrom != INDEX_NONE && SwapFrom / 4 == Bank;
		const FLinearColor Edge = Bank ? DBTint::Cyan : DBTint::Gold;
		Section(Bank ? TEXT("MAGIC") : TEXT("SWORD"), X, Row, Wide, bChoosing ? TEXT("Choose the slot to swap with") : Bank ? TEXT("Keys 5 - 8") : TEXT("Keys 1 - 4   \u2022   click two to swap"));
		Row += 39.f;
		for (int32 Slot = 0; Slot < 4; ++Slot)
		{
			const int32 Index = 4 * Bank + Slot;
			const bool bChosen = SwapFrom == Index;
			const bool bOver = Press(X, Row, Wide, 54, [this, Bank, Slot, Index]()
			{
				Sound(TEXT("ui_click"));
				if (SwapFrom == INDEX_NONE || SwapFrom / 4 != Bank) { SwapFrom = Index; return; }
				if (SwapFrom != Index) Swap(SlotOrder[Bank][SwapFrom % 4], SlotOrder[Bank][Slot]);
				SwapFrom = INDEX_NONE;
			});
			Ui.Slice(bChosen || bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, X, Row, Wide, 54, bChosen || bOver ? DBTint::White : Fade(DBTint::White, bChoosing ? 1.f : .75f));
			const Action Skill = DBBanks[Bank][SlotOrder[Bank][Slot]];
			const MoveData& M = GetMove(Rules.Resolve(Skill));
			FString Effect;
			if (Skill == Action::Mend) Effect = FString::Printf(TEXT("Heal %d%% over 2 s"), 10 + 5 * Rules.HealRank());
			else if (Skill == Action::DawnSurge) Effect = FString::Printf(TEXT("Heal up to %d%%"), 50 + 10 * Rules.HealRank());
			else if (M.Damage > 0.f) Effect = FString::Printf(TEXT("%.1f damage"), M.Damage * Rules.BladeAttack * .01f);
			else for (const FDBSkill& S : DBSkills()) if (S.Action == Skill) Effect = S.Note;
			FString Cost = Bank ? FString::Printf(TEXT("%.0f Focus"), -M.Focus) : FString::Printf(TEXT("%.0f stamina, +%.0f Focus on hit"), M.Stamina, M.Focus);
			if (Skill == Action::Mend) Cost += TEXT(". Attacking ends it");
			const bool bPay = Rules.CanPay(Skill);
			SkillArt(Skill, X + 34, Row + 27, 23, bPay ? DBTint::White : Muted);
			KeyCap(FString::FromInt(Index + 1), X + 74, Row + 27, 16.f, DBTint::White);
			Ui.Text(DBSkillName(Skill), X + 98, Row + 18, 21.f, bChosen ? Edge : DBTint::White, EDBAlign::Left, true);
			Ui.Text(Cost, X + 98, Row + 39, 16.f, bPay ? DBTint::Steel : DBTint::Red);
			Ui.Text(Effect, X + Wide - 14, Row + 27, 18.f, Edge, EDBAlign::Right);
			Row += 57.f;
		}
		Row += 5.f;
	}
	Section(TEXT("RADIANT SHIELD"), X, Row, Wide, TEXT("Space   \u2022   25 Focus"));
	Row += 39.f;
	const FDBPiece& Ward = DBArt::SkillShield;
	Ui.Disc(Sheet, X + 34, Row + 23, 21, Ward.X + 96, Ward.Y + 96, 93);
	Ui.Middle(DBArt::Disc, X + 34, Row + 23, 50, 50);
	Ui.Lines(FString::Printf(TEXT("Absorbs %d%% of max health for 8 s. Returns in 15 s."), 30 + 10 * Rules.WardRank()), X + 72, Row + 23, Wide - 84, 18.f, DBTint::Pale);
	Row += 52.f;
	Section(TEXT("ATTUNEMENT"), X, Row, Wide, TEXT("9 changes it"));
	Row += 40.f;
	constexpr int32 Count = static_cast<int32>(EDBElement::Ice) + 1;
	const FDBPiece* Marks[] = { &DBArt::ElementArcane, &DBArt::ElementLightning, &DBArt::ElementFire, &DBArt::ElementWater, &DBArt::ElementIce };
	const float Each = Wide / Count;
	EDBElement Shown = Hero->Element;
	for (int32 I = 0; I < Count; ++I)
	{
		const auto Element = static_cast<EDBElement>(I);
		const auto& Info = DBElementProfile(Element);
		const FLinearColor Tint = FLinearColor::FromSRGBColor(Info.Edge);
		const bool bChosen = Hero->Element == Element;
		const bool bOver = Press(X + I * Each, Row, Each - 4, 64, [this, Hero, Element]()
		{
			SwapFrom = INDEX_NONE;
			Sound(TEXT("ui_click"));
			Hero->SelectElement(Element);
		});
		if (bOver) Shown = Element;
		Ui.Slice(bChosen || bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, X + I * Each, Row, Each - 4, 64);
		Ui.Disc(Sheet, X + (I + .5f) * Each - 2, Row + 24, 18, Marks[I]->X + 96, Marks[I]->Y + 96, 94, bChosen || bOver ? DBTint::White : FLinearColor(.6f, .6f, .6f));
		Ui.Text(Info.Name, X + (I + .5f) * Each - 2, Row + 52, 16.f, Tint, EDBAlign::Centre, bChosen);
	}
	const auto& Info = DBElementProfile(Shown);
	Ui.Text(FString::Printf(TEXT("%s: %.0f%% damage, %.0f%% posture"), Info.Name, Info.Damage * 100.f, Info.Posture * 100.f), X + 10, Row + 79, 17.f, DBTint::Pale);
	Ui.Text(FString::Printf(TEXT("Healing rank %d   \u2022   Shield rank %d"), Rules.HealRank(), Rules.WardRank()), X + Wide - 6, Row + 79, 17.f, DBTint::Gold, EDBAlign::Right);
	return Row + 90.f;
}

float ADBHud::SuppliesPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	const ADBHero* Hero = Game->Hero;
	const auto& Bag = Hero->Record;
	const auto& Rules = Hero->Rules;
	struct FSupply { const TCHAR* Key; const TCHAR* Name; const TCHAR* Effect; int32 Count; float Value, Limit; const FDBPiece* Art; const FDBPiece* Fill; };
	const FSupply Items[] = {
		{ TEXT("Q"), TEXT("Healing draught"), TEXT("+35% of max health"), Bag.Draughts, Rules.Health, Rules.MaxHealth, &DBArt::SlotRed, &DBArt::FillRed },
		{ bWasd ? TEXT("Z") : TEXT("W"), TEXT("Focus tonic"), TEXT("+50 Focus"), Bag.ManaTonics, Rules.Focus, 100.f, &DBArt::SlotBlue, &DBArt::FillBlue },
		{ bWasd ? TEXT("E / X") : TEXT("E"), TEXT("Stamina tonic"), TEXT("+60 stamina"), Bag.StaminaTonics, Rules.Stamina, 100.f, &DBArt::SlotGreen, &DBArt::FillGreen },
		{ TEXT("R"), TEXT("Ward"), TEXT("Half damage for 12 s"), Bag.Wards, float(Bag.WardFrames), 12.f * TicksPerSecond, &DBArt::SlotWard, &DBArt::FillGold } };
	float Row = Y;
	Section(TEXT("POTIONS & SUPPLIES"), X, Row, Wide, TEXT("click to use"));
	Row += 42.f;
	for (int32 I = 0; I < 4; ++I)
	{
		const FSupply& Item = Items[I];
		const bool bActive = I == 3 && Bag.WardFrames > 0, bFull = I != 3 && Item.Value >= Item.Limit;
		const bool bUsable = Item.Count > 0 && !bActive && !bFull;
		// Full and depleted rows give the same feedback as the quick bar.
		const bool bOver = Press(X, Row, Wide, 78, [Game, I]() { Game->UseSupply(I); });
		Ui.Slice(bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, X, Row, Wide, 78);
		Ui.Piece(*Item.Art, X + 9, Row + 8, 63, 61, Item.Count > 0 ? DBTint::White : Muted);
		Ui.Text(Item.Name, X + 86, Row + 19, 22.f, DBTint::White, EDBAlign::Left, true);
		Ui.Text(FString::Printf(TEXT("\u00d7%d"), Item.Count), X + 94 + Ui.Wide(Item.Name, 22.f, true), Row + 19, 20.f, Item.Count ? DBTint::Gold : DBTint::Red, EDBAlign::Left, true);
		Ui.Text(Item.Effect, X + 86, Row + 43, 17.f, DBTint::Steel);
		KeyCap(Item.Key, X + Wide - 34, Row + 20, 17.f, DBTint::White);
		const TCHAR* State = bActive ? TEXT("Active") : Item.Count <= 0 ? TEXT("Empty") : bFull ? TEXT("Full") : TEXT("Use");
		Ui.Text(State, X + Wide - 66, Row + 20, 18.f, bUsable ? DBTint::Gold : bActive ? DBTint::Cyan : DBTint::Steel, EDBAlign::Right, true);
		if (I != 3 || bActive)
			Ui.Text(I == 3 ? FString::Printf(TEXT("%d s left"), FMath::DivideAndRoundUp(int32(Bag.WardFrames), int32(TicksPerSecond)))
				: FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Item.Value), FMath::RoundToInt(Item.Limit)), X + Wide - 14, Row + 43, 17.f, DBTint::Pale, EDBAlign::Right);
		Ui.Rect(X + 86, Row + 60, Wide - 100, 7, FLinearColor(0.f, 0.f, 0.f, .6f));
		Ui.Meter(*Item.Fill, X + 87, Row + 61, Wide - 102, 5, Item.Value / Item.Limit);
		Row += 83.f;
	}
	Row += 6.f;
	Section(TEXT("RESOURCES"), X, Row, Wide);
	Row += 42.f;
	const FDBPiece* Icons[] = { &DBArt::RCoin, &DBArt::Gem, &DBArt::RHide, &DBArt::RSilk };
	const TCHAR* Names[] = { TEXT("Gold"), TEXT("Crystals"), TEXT("Hides"), TEXT("Spider silk") };
	const int32 Counts[] = { Bag.Gold, Bag.Crystals, Bag.Scales, Bag.Silk };
	const float Each = (Wide + 8.f) / 4.f;
	for (int32 I = 0; I < 4; ++I)
	{
		const float RX = X + I * Each, C = RX + (Each - 8) * .5f;
		Ui.Slice(DBArt::Well, 30.f, .5f, RX, Row, Each - 8, 92);
		Ui.Middle(*Icons[I], C, Row + 31, I == 1 ? 32 : 42, 42);
		Ui.Text(DBUi::Grouped(Counts[I]), C, Row + 63, 20.f, DBTint::White, EDBAlign::Centre, true);
		Ui.Text(Names[I], C, Row + 81, 14.f, DBTint::Steel, EDBAlign::Centre);
	}
	Row += 104.f;
	const bool bMessage = Now() < SupplyMessageUntil && !SupplyMessage.IsEmpty();
	if (const auto* Market = Game->NearbyStall())
	{
		Section(FString(Market->Name).ToUpper(), X, Row, Wide, Market->IsWorkshop() ? TEXT("Craft one") : Market->PatrolRate(Bag) ? TEXT("Watch discount: 1g off each") : TEXT("Buy one"));
		Row += 44.f;
		const float Stride = (Wide + 8.f) / Market->Offers.Num();
		for (int32 I = 0; I < Market->Offers.Num(); ++I)
		{
			const auto Offer = Market->Quote(Bag, I);
			const auto& Good = DBMarket::Goods[Offer.Slot];
			const float BX = X + Stride * I, BW = Stride - 8.f;
			const bool bFull = Bag.*(Good.Count) >= Good.Limit, bAfford = Bag.*(Offer.Payment) >= Offer.Price;
			const bool bOver = Press(BX, Row, BW, 84, [this, Game, Market, I, Shown = Offer.Price]()
			{
				if (Shown != Market->Quote(Game->Hero->Record, I).Price)
				{
					SupplyFeedback(TEXT("Prices changed. Check the new price."));
					return;
				}
				const FString Message = Game->BuyProvision(Market, I);
				Sound(TEXT("ui_coins"));
				if (!Message.IsEmpty()) SupplyFeedback(Message);
			});
			const FLinearColor Ink = bFull ? DBTint::Steel : bAfford ? DBTint::Gold : DBTint::Red;
			Ui.Slice(bOver && bAfford && !bFull ? DBArt::Goldon : bAfford && !bFull ? DBArt::Gold : DBArt::Teal, 40.f, .5f, BX - 8, Row - 8, BW + 16, 100);
			Ui.Middle(*Items[Offer.Slot].Art, BX + BW * .5f, Row + 24, 38, 37, bFull ? Muted : DBTint::White);
			Ui.Text(Good.Label, BX + BW * .5f, Row + 53, 16.f, DBTint::White, EDBAlign::Centre, true);
			Ui.Text(bFull ? FString(TEXT("Full")) : Offer.CostLabel(), BX + BW * .5f, Row + 70, 16.f, bFull || !bAfford ? Ink : DBTint::White, EDBAlign::Centre);
		}
		Row += 96.f;
	}
	if (bMessage) Ui.Lines(SupplyMessage, X + 10, Row + 10, Wide - 20, 19.f, DBTint::Gold);
	return Row + (bMessage ? 28.f : 0.f);
}

float ADBHud::BladePage(ADBGameMode* Game, float X, float Y, float Wide)
{
	const ADBHero* Hero = Game->Hero;
	const auto& Rules = Hero->Rules;
	float Row = Y;
	// The blade on a dark field in the colours of its attunement.
	const auto& Element = DBElementProfile(Hero->Element);
	const FLinearColor Glow = FLinearColor::FromSRGBColor(Element.Edge);
	Ui.Slice(DBArt::Well, 30.f, .5f, X, Row, Wide, 236);
	Ui.Middle(DBArt::Glow, X + Wide * .5f, Row + 118, 460, 230, Fade(Glow, .55f));
	Ui.Middle(DBArt::Glow, X + Wide * .5f, Row + 118, 250, 220, Fade(Glow, .6f));
	Ui.Disc(Sheet, X + Wide * .5f, Row + 112, 84, DBArt::SkillSlash.X + 96, DBArt::SkillSlash.Y + 96, 93);
	Ui.Middle(DBArt::Disc, X + Wide * .5f, Row + 112, 208, 208);
	Ui.Text(TEXT("THE LIGHT BLADE"), X + Wide * .5f, Row + 218, 22.f, DBTint::White, EDBAlign::Centre, true, .9f);
	Row = Section(TEXT("BLADE"), X, Row + 248, Wide);
	Fact(TEXT("ATTACK"), FString::FromInt(FMath::RoundToInt(Rules.BladeAttack)), X + 10, Row, DBTint::White);
	Fact(TEXT("ATTUNEMENT"), FString(Element.Name).ToUpper(), X + 10, Row + 27, Glow);
	Fact(TEXT("TEMPERED EDGE"), FString::Printf(TEXT("%d / 8"), Hero->Record.Weapon), X + 10, Row + 54, DBTint::White);
	const float Each = (Wide - 20.f) / 8.f;
	for (int32 I = 0; I < 8; ++I)
	{
		const float PX = X + 10 + I * Each;
		Ui.Rect(PX, Row + 74, Each - 5, 11, FLinearColor(.01f, .02f, .03f));
		if (I < Hero->Record.Weapon) Ui.Piece(DBArt::FillGold, PX + 1, Row + 75, Each - 7, 9);
		Ui.Rect(PX, Row + 74, Each - 5, 1, Fade(DBTint::Steel, .6f));
	}
	Row = Section(TEXT("FORGE"), X, Row + 104, Wide, TEXT("F in Hearthhaven"));
	if (Hero->Record.Weapon < 8)
	{
		const int32 Need = 1 + Hero->Record.Weapon;
		Ui.Lines(FString::Printf(TEXT("Spend %d hunting materials or silk at the Hearthhaven forge for +11 attack."), Need), X + 10, Row, Wide - 20, 19.f, DBTint::Pale);
		const int32 Held[] = { Hero->Record.Scales, Hero->Record.Silk };
		for (int32 I = 0; I < 2; ++I)
		{
			const float BX = X + 10 + I * 150.f;
			Ui.Slice(DBArt::Well, 30.f, .5f, BX, Row + 48, 140, 62);
			Ui.Middle(I ? DBArt::RSilk : DBArt::RHide, BX + 32, Row + 79, 38, 38);
			Ui.Text(FString::Printf(TEXT("%d / %d"), Held[I], Need), BX + 62, Row + 79, 20.f, Held[I] >= Need ? DBTint::Green : DBTint::Red, EDBAlign::Left, true);
		}
	}
	else Ui.Text(TEXT("The edge is as keen as the forge can make it."), X + 10, Row, 19.f, DBTint::Gold);
	return Row + 112.f;
}

float ADBHud::FamiliarPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	PlacePicture(12, X, Y, Wide, 190);
	Ui.Blend(X + 1, Y + 110, Wide - 2, 79, FLinearColor(0.f, .01f, .02f, 0.f), FLinearColor(0.f, .01f, .02f, .9f), true);
	Ui.Text(TEXT("NO COMPANION YET"), X + 16, Y + 164, 24.f, DBTint::White, EDBAlign::Left, true, .9f);
	float Row = Section(TEXT("COMPANIONS"), X, Y + 206, Wide);
	for (int32 I = 0; I < 3; ++I)
	{
		Ui.Slice(DBArt::Well, 30.f, .5f, X + 10 + I * 92.f, Row - 6, 80, 80);
		Ui.Middle(DBArt::GlyphFamiliar, X + 50 + I * 92.f, Row + 34, 42, 42, Fade(DBTint::Steel, .35f));
	}
	Ui.Lines(TEXT("The hearthkeepers are searching for a friendly forest companion. Until one joins you, the lanterns will guide your way home."), X + 10, Row + 102, Wide - 20, 19.f, DBTint::Pale);
	return Row + 170.f;
}

float ADBHud::HeroPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	const ADBHero* Hero = Game->Hero;
	const auto& Bag = Hero->Record;
	const auto& Rules = Hero->Rules;
	float Row = Y;
	PlacePicture(Hero->IsChampion() ? DBPlaces::PictureHero : 10, X, Row, Wide, 176);
	Ui.Blend(X + 1, Row + 90, Wide - 2, 85, FLinearColor(0.f, .01f, .02f, 0.f), FLinearColor(0.f, .01f, .02f, .92f), true);
	Ui.Text(Hero->IsChampion() ? TEXT("DAWN") : TEXT("KAELEN"), X + 16, Row + 134, 30.f, DBTint::White, EDBAlign::Left, true, .9f);
	Ui.Text(FString::Printf(TEXT("LV. %d"), Bag.Level), X + Wide - 16, Row + 134, 26.f, DBTint::Gold, EDBAlign::Right, true, .9f);
	const int32 Goal = ExperienceToNext(Bag.Level);
	Ui.Rect(X + 14, Row + 157, Wide - 28, 9, FLinearColor(0.f, 0.f, 0.f, .7f));
	Ui.Meter(DBArt::FillGold, X + 15, Row + 158, Wide - 30, 7, float(Bag.Experience) / FMath::Max(1, Goal));
	Row = Section(TEXT("STATS"), X, Row + 190, Wide, FString::Printf(TEXT("%s / %s experience"), *DBUi::Grouped(Bag.Experience), *DBUi::Grouped(Goal)));
	struct FStat { const TCHAR* Name; FString Value; };
	const FStat Stats[] = {
		{ TEXT("Health"), DBUi::Grouped(FMath::RoundToInt(Rules.MaxHealth)) }, { TEXT("Attack"), DBUi::Grouped(FMath::RoundToInt(Rules.BladeAttack)) },
		{ TEXT("Healing rank"), FString::Printf(TEXT("%d / 3"), Rules.HealRank()) }, { TEXT("Shield rank"), FString::Printf(TEXT("%d / 3"), Rules.WardRank()) },
		{ TEXT("Tempered edge"), FString::Printf(TEXT("%d / 8"), Bag.Weapon) }, { TEXT("Monsters beaten"), DBUi::Grouped(Bag.Kills) } };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Stats); ++I)
	{
		const float SX = X + (I % 2) * (Wide * .5f + 4), SY = Row - 8 + (I / 2) * 46.f, SW = Wide * .5f - 4;
		Ui.Slice(DBArt::Row, 30.f, .5f, SX, SY, SW, 41);
		Ui.Text(Stats[I].Name, SX + 14, SY + 20.5f, 18.f, DBTint::Steel);
		Ui.Text(Stats[I].Value, SX + SW - 14, SY + 20.5f, 20.f, DBTint::White, EDBAlign::Right, true);
	}
	Row += 142.f;
	const int32 Practice[] = { Rules.HealingPractice, Rules.WardPractice };
	for (int32 I = 0; I < 2; ++I)
	{
		Ui.Text(I ? TEXT("Shield practice") : TEXT("Healing practice"), X + 14, Row, 17.f, DBTint::Pale);
		Ui.Rect(X + 170, Row - 5, Wide - 240, 10, FLinearColor(0.f, 0.f, 0.f, .6f));
		Ui.Meter(I ? DBArt::FillGold : DBArt::FillGreen, X + 171, Row - 4, Wide - 242, 8, Practice[I] / 12.f);
		Ui.Text(FString::Printf(TEXT("%d / 12"), Practice[I]), X + Wide - 12, Row, 17.f, DBTint::Pale, EDBAlign::Right);
		Row += 27.f;
	}
	if (!Game->World->bFrontier) return Row;
	Row = Section(TEXT("MISSION CHECKLIST"), X, Row, Wide, TEXT("more under Quests"));
	const float Used = Missions(Game, X + 10, Row, Wide - 20, 19.f);
	return Row + Used;
}

float ADBHud::QuestPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	const auto& Bag = Game->Hero->Record;
	const auto& Stops = Game->World->Stops;
	const auto* Hunt = DBBounties::Active(Bag);
	float Row = Y;
	PlacePicture(Hunt && Stops.IsValidIndex(Hunt->Stop) ? DBPlaces::Picture(Hunt->Stop) : DBPlaces::PictureHearth, X, Row, Wide, 132);
	Ui.Blend(X + 1, Row + 62, Wide - 2, 69, FLinearColor(0.f, .01f, .02f, 0.f), FLinearColor(0.f, .01f, .02f, .9f), true);
	Ui.Text(TEXT("QUESTS"), X + 16, Row + 108, 27.f, DBTint::White, EDBAlign::Left, true, .9f);
	Row += 144.f;
	Section(TEXT("WATCH BOUNTIES"), X, Row, Wide, TEXT("one at a time"));
	Row += 41.f;
	for (const auto& Job : DBBounties::Notices)
	{
		if (!Stops.IsValidIndex(Job.Stop)) continue;
		const bool bPaid = (Bag.PaidBounties & Job.Flag()) != 0, bActive = Hunt == &Job;
		const int32 Done = bActive ? Job.Progress(Bag) : 0;
		const bool bOver = Press(X, Row, Wide, 62, [this, Stop = Job.Stop]() { ToggleTab(TabMap); MapChoice = Stop; });
		Ui.Slice(bActive || bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, X, Row, Wide, 62);
		Ui.Middle(bActive ? DBArt::MarkGold : bPaid ? DBArt::MarkGreen : DBArt::MarkCyan, X + 34, Row + 31, 56, 56);
		Ui.Middle(bPaid ? DBArt::GlyphTick : DBArt::GlyphSkull, X + 34, Row + 31, 21, 21, bActive ? DBTint::Gold : bPaid ? DBTint::Green : DBTint::Cyan);
		Ui.Text(FString::Printf(TEXT("%s, %s"), Job.Contact, *Stops[Job.Stop].Label), X + 70, Row + 20, 20.f, DBTint::White, EDBAlign::Left, true);
		Ui.Text(Job.Request, X + 70, Row + 43, 16.f, DBTint::Steel);
		Ui.Text(bPaid ? FString(TEXT("Paid")) : bActive ? FString::Printf(TEXT("%d / %d"), Done, Job.Goal) : FString::Printf(TEXT("%d %s"), Job.Goal, Job.Goal == 1 ? TEXT("foe") : TEXT("foes")),
			X + Wide - 14, Row + 20, 18.f, bPaid || Done >= Job.Goal ? DBTint::Green : bActive ? DBTint::Gold : DBTint::Pale, EDBAlign::Right, true);
		Ui.Text(FString::Printf(TEXT("%d"), Job.Gold), X + Wide - 14, Row + 43, 17.f, DBTint::Gold, EDBAlign::Right);
		Ui.Middle(DBArt::RCoin, X + Wide - 44, Row + 43, 18, 18);
		Row += 66.f;
	}
	Row += Ui.Lines(Game->BountyLabel(), X + 10, Row + 12, Wide - 20, 18.f, DBTint::Pale) + 12.f;
	Row = Section(TEXT("WREN'S FIELD NOTES"), X, Row, Wide, FString::Printf(TEXT("%d gold"), DBSurvey::Reward));
	if (Bag.bSurveyOpen)
	{
		for (int32 I = 0; I < UE_ARRAY_COUNT(DBSurvey::Names); ++I)
		{
			const bool bSeen = (Bag.SurveyKinds & (1u << I)) != 0;
			const float SX = X + 10 + I * (Wide - 20) * .25f;
			Ui.Middle(DBArt::GlyphCheck, SX + 8, Row, 17, 17, bSeen ? DBTint::Green : DBTint::Steel);
			if (bSeen) Ui.Middle(DBArt::GlyphTick, SX + 9, Row - 1, 17, 17, DBTint::Green);
			Ui.Text(DBSurvey::Names[I], SX + 24, Row, 18.f, bSeen ? DBTint::Green : DBTint::Pale);
		}
		Ui.Lines(Game->SurveyLabel(), X + 10, Row + 28, Wide - 20, 18.f, DBTint::Pale);
	}
	else Ui.Lines(Bag.bSurveyPaid ? TEXT("Wren has all she needs for this watch.") : TEXT("Wren in Greenvale pays for news of the wild animals in the Golden Vale."), X + 10, Row, Wide - 20, 18.f, DBTint::Pale);
	return Row + 74.f;
}

float ADBHud::GuildPage(ADBGameMode* Game, float X, float Y, float Wide)
{
	const auto& Bag = Game->Hero->Record;
	float Row = Y;
	PlacePicture(0, X, Row, Wide, 176);
	Ui.Blend(X + 1, Row + 96, Wide - 2, 79, FLinearColor(0.f, .01f, .02f, 0.f), FLinearColor(0.f, .01f, .02f, .9f), true);
	Ui.Text(TEXT("CARAVAN GUILD"), X + 16, Row + 150, 27.f, DBTint::White, EDBAlign::Left, true, .9f);
	Row = Section(TEXT("DELIVERIES THIS WATCH"), X, Row + 190, Wide);
	const int32 Routes = FPlatformMath::CountBits(uint64(Bag.DeliveredRoutes));
	const float Each = (Wide - 12.f) / 3.f;
	for (int32 I = 0; I < 3; ++I)
	{
		const float BX = X + I * (Each + 6.f);
		Ui.Slice(I < Routes ? DBArt::Rowon : DBArt::Well, 30.f, .5f, BX, Row - 6, Each, 74);
		Ui.Middle(I < Routes ? DBArt::GlyphTick : DBArt::GlyphPack, BX + Each * .5f, Row + 31, 36, 36, I < Routes ? DBTint::Green : Fade(DBTint::Steel, .5f));
	}
	Row += 94.f;
	Row += Ui.Lines(Game->GuildLabel(), X + 10, Row, Wide - 20, 19.f, DBTint::Pale) + 14.f;
	Row = Section(TEXT("PARCEL IN HAND"), X, Row, Wide);
	const FString Parcel = Game->DeliveryLabel();
	if (Parcel.IsEmpty()) { Ui.Lines(TEXT("None. Speak to a caravan on the road or at a town gate to carry one."), X + 10, Row, Wide - 20, 19.f, DBTint::Pale); return Row + 50.f; }
	Ui.Lines(Parcel.Replace(TEXT("   /   "), TEXT("  \u2022  ")), X + 10, Row, Wide - 20, 19.f, DBTint::Gold);
	const FString Escort = Game->EscortLabel();
	if (!Escort.IsEmpty()) Ui.Text(Escort.Replace(TEXT("   /   "), TEXT("  \u2022  ")), X + 10, Row + 28, 19.f, DBTint::Pale);
	const int32 Stop = Game->DeliveryStop();
	const bool bOver = Press(X + 10, Row + 48, 200, 44, [this, Stop]() { ToggleTab(TabMap); MapChoice = Stop; });
	Ui.Slice(bOver ? DBArt::Tealon : DBArt::Teal, 40.f, .5f, X + 2, Row + 40, 216, 60);
	Ui.Text(TEXT("SHOW ON MAP"), X + 110, Row + 70, 19.f, DBTint::White, EDBAlign::Centre, true);
	return Row + 100.f;
}

float ADBHud::SettingsPage(float X, float Y, float Wide)
{
	float Row = Y;
	Section(TEXT("SETTINGS"), X, Row, Wide, TEXT("kept until you quit"));
	Row += 42.f;
	auto Option = [&](const TCHAR* Name, const TCHAR* Note, bool* Flag)
	{
		const bool bOver = Press(X, Row, Wide, 58, [this, Flag]() { *Flag = !*Flag; Sound(TEXT("ui_click")); });
		Ui.Slice(bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, X, Row, Wide, 58);
		Ui.Text(Name, X + 16, Row + 19, 20.f, DBTint::White, EDBAlign::Left, true);
		Ui.Text(Note, X + 16, Row + 41, 16.f, DBTint::Steel);
		const FLinearColor Ink = *Flag ? DBTint::Cyan : DBTint::Steel;
		Ui.Rect(X + Wide - 74, Row + 19, 54, 20, FLinearColor(.01f, .02f, .03f, .9f));
		Ui.Rect(X + Wide - 74, Row + 19, 54, 20, Fade(Ink, *Flag ? .35f : .12f));
		Ui.Rect(X + Wide - (*Flag ? 44 : 72), Row + 21, 22, 16, Ink);
		Ui.Text(*Flag ? TEXT("ON") : TEXT("OFF"), X + Wide - 84, Row + 29, 17.f, Ink, EDBAlign::Right, true);
		Row += 63.f;
	};
	Option(TEXT("WASD movement"), TEXT("Move with W A S D as well as the arrows"), &bWasd);
	Option(TEXT("Minimap"), TEXT("The round map at the upper right"), &bDetailMap);
	Option(TEXT("Control hints"), TEXT("The key strip above the lower right icons"), &bTips);
	Row += 6.f;
	struct FVolume { const TCHAR* Name; const TCHAR* Variable; };
	const FVolume Volumes[] = { { TEXT("Music"), TEXT("db.Sound.Music") }, { TEXT("World"), TEXT("db.Sound.World") }, { TEXT("Effects"), TEXT("db.Sound.Effects") } };
	bool bHeading = false;
	for (const FVolume& Volume : Volumes)
	{
		IConsoleVariable* Setting = IConsoleManager::Get().FindConsoleVariable(Volume.Variable, false);
		if (!Setting) continue;
		if (!bHeading) { bHeading = true; Section(TEXT("SOUND"), X, Row, Wide); Row += 58.f; }
		const float Value = FMath::Clamp(Setting->GetFloat(), 0.f, 1.f);
		Ui.Text(Volume.Name, X + 16, Row, 20.f, DBTint::White, EDBAlign::Left, true);
		for (int32 I = 0; I < 10; ++I)
		{
			const float BX = X + 130 + I * 30.f;
			const bool bLit = Value * 10.f > I + .5f;
			const bool bOver = Press(BX, Row - 14, 30, 28, [this, Setting, I, bLit, Value]()
			{
				// A click on the only lit step turns the sound off.
				Setting->Set(I == 0 && bLit && Value < .15f ? 0.f : (I + 1) * .1f, ECVF_SetByConsole);
				Sound(TEXT("ui_click"));
			});
			Ui.Rect(BX + 2, Row - 9, 25, 18, FLinearColor(.01f, .02f, .03f, .9f));
			Ui.Rect(BX + 3, Row - 8, 23, 16, Fade(bOver ? DBTint::White : DBTint::Cyan, bLit ? .85f : .12f));
		}
		Ui.Text(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100.f)), X + Wide - 12, Row, 18.f, DBTint::Pale, EDBAlign::Right);
		Row += 36.f;
	}
	Row += 2.f;
	Section(TEXT("KEYS"), X, Row, Wide);
	Row += 56.f;
	struct FKeyNote { const TCHAR* Key; const TCHAR* Note; };
	const FKeyNote Notes[] = { { TEXT("Shift"), TEXT("Sprint") }, { TEXT("V"), TEXT("Hide the display") }, { TEXT("T"), TEXT("Change outfit") }, { TEXT("C"), TEXT("Reset the view") },
		{ TEXT("Tab"), TEXT("Sword or magic") }, { TEXT("Scroll"), TEXT("Zoom") }, { TEXT("G"), TEXT("Talk or trade") }, { TEXT("Hold left"), TEXT("Skill ring") } };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Notes); ++I)
	{
		const float KX = X + (I % 2) * Wide * .5f, KY = Row + (I / 2) * 32.f;
		const float Cap = FMath::Max(21.f, Ui.Wide(Notes[I].Key, 16.f, true) + 11.f);
		KeyCap(Notes[I].Key, KX + 14 + Cap * .5f, KY, 16.f, DBTint::White);
		Ui.Text(Notes[I].Note, KX + 104, KY, 18.f, DBTint::Pale);
	}
	return Row + 118.f;
}
