#include "UI/DBHud.h"

#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Engine/Texture2D.h"
#include "Player/DBHero.h"
#include "World/DBWorld.h"

// The on-screen display. Every position is measured from Reference Art/Interface/Kaelen Controls.png,
// which is 1.4 times the size of a 1080p screen.

using namespace dblade;
using DBUi::Fade;

namespace
{
	constexpr float Ref = 1.f / 1.4f;
	const FLinearColor Shut(.26f, .26f, .28f);
}

void ADBHud::UseSlot(ADBGameMode* Game,int32 Index)
{
	if(!Game || !Game->Hero || Index<0 || Index>8) return;
	auto& Rules=Game->Hero->Rules;
	if(Index==8)
	{
		if(Rules.CastShield())
		{
			DBAssets::Play(Game,TEXT("heal"),Game->Hero->Chest(),.75f,1.25f);
			UE_LOG(LogTemp,Display,TEXT("Radiant Shield cast"));
		}
		else if(Rules.ShieldCooldown>0)
			SupplyFeedback(FString::Printf(TEXT("Shield ready in %ds"),(Rules.ShieldCooldown+59)/60));
		else if(Rules.Focus<Rules.ShieldCost) SupplyFeedback(TEXT("Shield needs 25 Focus"));
		return;
	}
	const int Bank=Index/4;
	const Action Skill=DBBanks[Bank][SlotOrder[Bank][Index%4]];
	const int Cost=int(-GetMove(Rules.Resolve(Skill)).Focus);
	if(Bank && Rules.Focus<Cost)
	{
		SupplyFeedback(FString::Printf(TEXT("Need %d Focus"),Cost));
		return;
	}
	Rules.Press(Skill);
}

void ADBHud::SupplyFeedback(const FString& Text)
{
	// Replace the prior result immediately, even if a key is pressed repeatedly.
	SupplyMessage=Text;
	SupplyMessageUntil=Now()+2.;
}

// A local relief tile from the same two-metre samples as the terrain.
FColor ADBWorld::ChartColour(double X,double Y) const
{
	const int I=FMath::Clamp(FMath::RoundToInt(Y/200.)+2016,1,4031)*4033+FMath::Clamp(FMath::RoundToInt(X/200.)+2016,1,4031);
	const float Shade=FMath::Clamp((Heights[I+1]-Heights[I-1]+Heights[I+4033]-Heights[I-4033])*.68f,-34.f,34.f);
	const float Cover=ForestMask[I]/255.f;
	const float Trail=RoadMask[I]/255.f;
	const float Lying=SnowMask.IsValidIndex(I) ? SnowMask[I]/255.f : 0.f;
	const float DropX=(Heights[I+1]-Heights[I-1])*.0078125f, DropY=(Heights[I+4033]-Heights[I-4033])*.0078125f;
	const float Crag=FMath::SmoothStep(.55f,1.05f,FMath::Sqrt(DropX*DropX+DropY*DropY));
	const float Grain=((I*137u ^ (I*7343u>>7))%15)-7.f;
	const float Light=Shade+Grain+16.f*FMath::PerlinNoise2D(FVector2D(X,Y)/3100.);
	// Grass, woods, snow, bare rock and road, in red, green and blue. ChartDetails adds the rivers.
	auto Channel=[&](float Plain,float Wood,float White,float Rock,float Road)
	{
		float V=FMath::Lerp(FMath::Lerp(Plain,Wood,Cover),White,Lying);
		V=FMath::Lerp(FMath::Lerp(V,Rock,Crag),Road,Trail)+Light*(1.f-.35f*Lying);
		return uint8(FMath::Clamp(V,0.f,255.f));
	};
	return FColor(Channel(119,34,196,92,197),Channel(109,53,206,92,159),Channel(66,39,216,98,103));
}

void ADBHud::FieldHud(ADBGameMode* Game)
{
	DrawVitals(Game);
	DrawNavigation();
	if (OpenTab < 0 && Game->World->bFrontier) DrawMinimap(Game);
	DrawSupplies(Game);
	DrawSkillBar(Game);

	// The four shortcuts and the hint strip at the lower right.
	const int32 Quick[] = { TabSupplies, TabSkills, TabHero, TabSettings };
	const FDBPiece* Icons[] = { &DBArt::IcoBag, &DBArt::IcoBook, &DBArt::IcoHelm, &DBArt::IcoGear };
	const float Right[] = { 243.f, 178.f, 115.f, 50.f };
	for (int32 I = 0; I < 4; ++I)
	{
		const float X = Ui.W - Right[I], Y = Ui.H - 42.f;
		const bool bOver = Press(X - 30, Y - 32, 60, 64, [this, P = Quick[I]]() { ToggleTab(P); });
		const float S = Ref * (bOver ? 1.1f : 1.f);
		if (bOver || OpenTab == Quick[I]) Ui.Middle(DBArt::Glow, X, Y, 96, 96, Fade(DBTint::Gold, .45f));
		Ui.Middle(DBArt::Glow, X, Y + 3, 78, 78, FLinearColor(0.f, 0.f, 0.f, .5f));
		Ui.Middle(*Icons[I], X, Y, Icons[I]->W * S, Icons[I]->H * S);
	}
	if (bTips && OpenTab < 0)
	{
		constexpr float Size = 17.f;
		struct FHint { const TCHAR* Key; const TCHAR* Words; };
		const FHint Calm[] = { { TEXT("M"), TEXT("Map") }, { TEXT("J"), TEXT("Hunt") }, { TEXT("H"), TEXT("Home") }, { TEXT("B"), TEXT("Rest") }, { TEXT("F"), TEXT("Forge") } };
		const FHint Fight[] = { { TEXT("1-8"), TEXT("Skills") }, { TEXT("Space"), TEXT("Shield") }, { TEXT("Right-click"), TEXT("Defend") } };
		const TArrayView<const FHint> Show = Game->InFight() ? MakeArrayView(Fight) : MakeArrayView(Calm);
		float Wide = 22.f;
		for (const FHint& Hint : Show) Wide += FMath::Max(Size * 1.2f, Ui.Wide(Hint.Key, 15.f, true) + 10.f) + Ui.Wide(Hint.Words, Size) + 25.f;
		const float Y = Ui.H - 109.f;
		float X = Ui.W - Wide;
		Ui.Slice(DBArt::Iron, 40.f, .4f, X - 12, Y - 20, Wide + 30, 40);
		X += 12.f;
		for (const FHint& Hint : Show)
		{
			const float Cap = FMath::Max(Size * 1.2f, Ui.Wide(Hint.Key, 15.f, true) + 10.f);
			KeyCap(Hint.Key, X + Cap * .5f, Y, 15.f, DBTint::Ivory);
			X += Cap + 7.f;
			X += Ui.Text(Hint.Words, X, Y, Size, DBTint::Ivory) + 18.f;
		}
	}
}

void ADBHud::DrawVitals(ADBGameMode* Game)
{
	const ADBHero* Hero = Game->Hero;
	const auto& Rules = Hero->Rules;
	Ui.Middle(DBArt::Smoke, 250, 100, 620, 230, FLinearColor(0.f, 0.f, 0.f, .28f));
	Ui.Piece(DBArt::Vitals, 28 * Ref, 26 * Ref, DBArt::Vitals.W * Ref, DBArt::Vitals.H * Ref);
	struct FMeterSpot { float Top, End, Base; const FDBPiece& Fill; float Value, Limit; };
	const FMeterSpot Bars[] = {
		{ 89.2f, 650.f, 117.5f, DBArt::FillRed, Rules.Health, Rules.MaxHealth },
		{ 125.8f, 610.8f, 154.2f, DBArt::FillBlue, Rules.Focus, 100.f },
		{ 162.9f, 513.8f, 188.3f, DBArt::FillGreen, Rules.Stamina, 100.f } };
	for (const FMeterSpot& Bar : Bars)
	{
		const float X = 219.2f * Ref, Y = Bar.Top * Ref, High = (Bar.Base - Bar.Top) * Ref;
		const float Share = Bar.Value / FMath::Max(1.f, Bar.Limit);
		Ui.Meter(Bar.Fill, X, Y, Bar.End * Ref - X, High, Share, 15.f);
		if (&Bar == &Bars[0] && Share < .3f && Share > 0.f)
			Ui.Rect(X, Y, (Bar.End * Ref - X) * Share, High, FLinearColor(1.f, .5f, .4f, .18f + .18f * FMath::Sin(float(FMath::Fmod(Now(), 100.)) * 7.f)));
		Ui.Text(DBUi::Grouped(FMath::CeilToInt(Bar.Value)) + TEXT(" / ") + DBUi::Grouped(FMath::RoundToInt(Bar.Limit)), 176, Y + High * .5f, 18.f, DBTint::White, EDBAlign::Left, false, .9f);
	}
	const float CX = 139.2f * Ref, CY = 140.8f * Ref;
	if (Hero->IsChampion() && Portrait)
	{
		const float TW = Portrait->GetSizeX(), TH = Portrait->GetSizeY();
		Ui.Disc(Portrait, CX, CY, 57.5f, TW * .48f, TH * .526f, TH * .19f);
	}
	else Ui.Middle(DBArt::Portrait, CX, CY, DBArt::Portrait.W * Ref, DBArt::Portrait.H * Ref);
	// The badge sits over the portrait, so its corner of the frame is drawn once more.
	const float BX = 203.8f * Ref, BY = 211.7f * Ref;
	Ui.Disc(Sheet, BX, BY, 21.5f, DBArt::Vitals.X + 203.8f - 28.f, DBArt::Vitals.Y + 211.7f - 26.f, 30.f);
	Ui.Text(FString::FromInt(Hero->Record.Level), BX, BY, 22.f, DBTint::White, EDBAlign::Centre);
	Ui.Text(Hero->IsChampion() ? TEXT("Dawn") : TEXT("Kaelen"), 176, 154, 22.f, DBTint::White, EDBAlign::Left, false, .95f);
	if (Press(34, 34, 130, 130, [this]() { ToggleTab(TabHero); })) Ui.Middle(DBArt::Ringglow, CX, CY, 156, 156, Fade(DBTint::Gold, .6f));

	// Hunt tracker and escort progress share the space under the bars.
	if (OpenTab >= 0) return;
	float Y = 184.f;
	auto Track = [&](const FString& Words, const FLinearColor& Ink)
	{
		const float Wide = FMath::Max(250.f, Ui.Wide(Words, 19.f) + 44.f);
		Plate(26, Y, Wide, 40, Ink);
		Ui.Text(Words, 26 + Wide * .5f, Y + 20, 19.f, Ink, EDBAlign::Centre);
		Y += 50.f;
	};
	if (Hero->Record.ParcelOrigin != INDEX_NONE && !Game->InFight())
	{
		const FString Escort = Game->EscortLabel();
		if (!Escort.IsEmpty()) Track(Escort.Replace(TEXT("   /   "), TEXT("  \u2022  ")), DBTint::Gold);
	}
	const FVector Here = Hero->GetActorLocation();
	for (int32 Site = 26; Site <= 27; ++Site)
	{
		if (!Game->World->Stops.IsValidIndex(Site)) break;
		const auto& Arena = Game->World->Stops[Site];
		if (FVector::DistSquared2D(Here, Arena.Position) > FMath::Square(8500.)) continue;
		int32 Alive = 0, Total = 0;
		for (const ADBMonster* Foe : Game->Monsters) if (Foe->HordeSite == Site)
		{
			++Total;
			if (Foe->Alive()) ++Alive;
		}
		Track(Alive ? FString::Printf(TEXT("%s    %d / %d"), *Arena.Label, Alive, Total) : Arena.Label + TEXT("    Cleared"), Alive ? DBTint::Ivory : DBTint::Green);
	}
}

void ADBHud::DrawNavigation()
{
	const float Left = Ui.W * .5f + (788.f - 1344.f) * Ref, Top = 32.f * Ref;
	Ui.Middle(DBArt::Smoke, Ui.W * .5f, 84, 1040, 190, FLinearColor(0.f, 0.f, 0.f, .25f));
	Ui.Piece(DBArt::Nav, Left, Top, DBArt::Nav.W * Ref, DBArt::Nav.H * Ref);
	const int32 Pages[] = { TabHero, TabSkills, TabSupplies, TabMap, TabSettings };
	const float Cuts[] = { 883.f, 1066.f, 1250.f, 1436.f, 1620.f, 1804.f };
	for (int32 I = 0; I < 5; ++I)
	{
		const float X = Ui.W * .5f + (Cuts[I] - 1344.f) * Ref, Wide = (Cuts[I + 1] - Cuts[I]) * Ref;
		const bool bOver = Press(X, 24, Wide, 114, [this, P = Pages[I]]() { ToggleTab(P); });
		if (!bOver && OpenTab != Pages[I]) continue;
		Ui.Blend(X + 3, 48, Wide - 6, 82, Fade(DBTint::Gold, 0.f), Fade(DBTint::Gold, bOver ? .24f : .16f), true);
		Ui.Blend(X + 8, 129, Wide * .5f - 8, 2.5f, Fade(DBTint::Gold, 0.f), DBTint::Gold, false);
		Ui.Blend(X + Wide * .5f, 129, Wide * .5f - 8, 2.5f, DBTint::Gold, Fade(DBTint::Gold, 0.f), false);
	}
}

void ADBHud::DrawMinimap(ADBGameMode* Game)
{
	const ADBHero* Hero = Game->Hero;
	const FVector Here = Hero->GetActorLocation();
	const float X = Ui.W - 160.f, Y = 162.4f, Radius = 112.f;
	const float Money = bDetailMap ? 323.f : 48.f;
	if (bDetailMap)
	{
		if (!Chart || FVector::DistSquared2D(ChartOrigin, Here) > 9600. * 9600.)
		{
			ChartOrigin = Here;
			TArray64<uint8> Data;
			Data.SetNumUninitialized(256 * 256 * 4);
			auto* Pixels = reinterpret_cast<FColor*>(Data.GetData());
			for (int32 J = 0; J < 256; ++J) for (int32 I = 0; I < 256; ++I)
				Pixels[J * 256 + I] = Game->World->ChartColour(Here.X + (I - 128) * 200, Here.Y + (J - 128) * 200);
			Game->World->ChartDetails(Here, Pixels);
			// The painted map leans to olive green with warm paths.
			for (int32 I = 0; I < 256 * 256; ++I)
			{
				FColor& C = Pixels[I];
				const float Path = FMath::Clamp((C.R - C.G - 14) / 34.f, 0.f, 1.f), Keep = .84f + .16f * Path;
				C.R = uint8(FMath::Clamp(C.R * FMath::Lerp(.80f, .98f, Path) * Keep, 0.f, 255.f));
				C.G = uint8(FMath::Clamp(C.G * FMath::Lerp(1.06f, 1.f, Path) * Keep, 0.f, 255.f));
				C.B = uint8(FMath::Clamp(C.B * .92f * Keep, 0.f, 255.f));
				C.A = 255;
			}
			Chart = UTexture2D::CreateTransient(256, 256, PF_B8G8R8A8, NAME_None, Data);
			Chart->UpdateResource();
		}
		const double Reach = bNearChart ? 7600. : 13000.;
		Ui.Dot(X, Y, 118, FLinearColor(0.f, 0.f, 0.f, .8f));
		Ui.Disc(Chart, X, Y, Radius, 128 + (Here.X - ChartOrigin.X) / 200, 128 + (Here.Y - ChartOrigin.Y) / 200, Reach / 200);
		// The chart uses world X across and Y down. Keep the view cone
		// underneath the markers while the arrow sits above them.
		const FVector2D Dir(FRotator(0, Hero->CameraYaw, 0).Vector());
		constexpr int32 Segments = 14;
		const FVector2D Centre(X, Y), Plain((DBArt::White.X + 4) / DBArt::SheetW, (DBArt::White.Y + 4) / DBArt::SheetH);
		const FVector2D UV[3] = { Plain, Plain, Plain };
		const FLinearColor Glow = DBUi::Shade(255, 222, 130, .62f), Tint[3] = { Glow, Fade(Glow, 0.f), Fade(Glow, 0.f) };
		for (int32 I = 0; I < Segments; ++I)
		{
			const FVector2D At[3] = { Centre * Unit, (Centre + Dir.GetRotated(-34. + 68. * I / Segments) * (.74 * Radius)) * Unit,
				(Centre + Dir.GetRotated(-34. + 68. * (I + 1) / Segments) * (.74 * Radius)) * Unit };
			Ui.Tri(Sheet, At, UV, Tint);
		}
		auto Spot = [&](const FVector& P) { return FVector2D(P.X - Here.X, P.Y - Here.Y) * (Radius / Reach); };
		for (const auto& Stop : Game->World->Stops)
		{
			const FVector2D D = Spot(Stop.Position);
			if (D.Size() < Radius - 14.f && D.Size() > 4.f) Ui.Middle(DBArt::Tent, X + D.X, Y + D.Y, 26, 22);
		}
		// At this scale the player arrow covers the last few metres. The
		// interaction prompt takes over as the player reaches the target.
		const int Recipient = Game->DeliveryContact();
		if (Game->World->LocalPositions.IsValidIndex(Recipient))
		{
			const FVector Goal = Game->World->LocalPositions[Recipient];
			FVector2D D = Spot(Goal);
			if (D.Size() < Radius - 9.f && FVector::Dist2D(Goal, Here) > 300.)
			{
				// Preserve bearing when the recipient is just outside
				// speaking range and would be hidden by the player arrow.
				if (D.Size() < 25.f) D = D.GetSafeNormal() * 25.f;
				Ui.Dot(X + D.X, Y + D.Y, 9, FLinearColor(0.f, 0.f, 0.f, .8f));
				Ui.Dot(X + D.X, Y + D.Y, 7, DBUi::Shade(70, 170, 255));
				Ui.Dot(X + D.X, Y + D.Y, 3.5f, DBTint::White);
			}
		}
		FVector CartAt, CartFacing;
		if (Game->World->CaravanPosition(CartAt, CartFacing))
		{
			const FVector2D D = Spot(CartAt);
			if (D.Size() < Radius - 12.f)
			{
				Ui.Rect(X + D.X - 10, Y + D.Y - 8, 20, 13, FLinearColor(.01f, .01f, .01f));
				Ui.Rect(X + D.X - 8, Y + D.Y - 6, 16, 9, DBTint::Ivory);
				for (int32 Sign : { -1, 1 })
				{
					Ui.Dot(X + D.X + Sign * 6, Y + D.Y + 6, 4, FLinearColor(.01f, .01f, .01f));
					Ui.Dot(X + D.X + Sign * 6, Y + D.Y + 6, 2, DBTint::Ivory);
				}
			}
		}
		for (const ADBMonster* Foe : Game->Monsters)
		{
			if (!Foe->Alive()) continue;
			const FVector2D D = Spot(Foe->GetActorLocation());
			if (D.Size() > Radius - 9.f) continue;
			Ui.Dot(X + D.X, Y + D.Y, 6.4f, FLinearColor(.03f, 0.f, 0.f, .85f));
			Ui.Dot(X + D.X, Y + D.Y, 4.8f, DBUi::Shade(240, 40, 24));
		}
		Ui.Turned(DBArt::Here, X, Y, 46, Dir);
		Ui.Piece(DBArt::Ring, X + (2268.f - 2464.f) * Ref, Y + (24.f - 227.3f) * Ref, DBArt::Ring.W * Ref, DBArt::Ring.H * Ref);
		if (Press(X - 92, Y - 92, 184, 184, [this]() { ToggleTab(TabMap); })) Ui.Middle(DBArt::Ringglow, X, Y, 288, 288, Fade(DBTint::Gold, .32f));
		for (int32 I = 0; I < 2; ++I)
		{
			const float BX = X + (I ? 96.4f : 96.6f), BY = Y + (I ? 95.5f : -96.1f);
			const bool bOver = Press(BX - 24, BY - 24, 48, 48, [this, I]() { if (I) ToggleTab(TabMap); else { bNearChart = !bNearChart; Sound(TEXT("ui_click")); } });
			if (bOver) Ui.Middle(DBArt::Ringglow, BX, BY, 56, 56, DBTint::Gold);
		}
	}
	const auto& Bag = Hero->Record;
	Ui.Middle(DBArt::Smoke, X, Money, 320, 78, FLinearColor(0.f, 0.f, 0.f, .42f));
	const FString Coins = DBUi::Grouped(Bag.Gold) + TEXT("g"), Gems = DBUi::Grouped(Bag.Crystals);
	float Pen = X - (Ui.Wide(Coins, 25.f) + Ui.Wide(Gems, 25.f) + 118.f) * .5f;
	Ui.Piece(DBArt::Coins, Pen, Money - 17, 38, 34);
	Pen += 45.f + Ui.Text(Coins, Pen + 45, Money, 25.f, DBUi::Shade(240, 206, 110), EDBAlign::Left, false, .95f) + 28.f;
	Ui.Piece(DBArt::Gem, Pen, Money - 18, 28, 36);
	Ui.Text(Gems, Pen + 36, Money, 25.f, DBUi::Shade(118, 186, 255), EDBAlign::Left, false, .95f);
}

void ADBHud::DrawSupplies(ADBGameMode* Game)
{
	const auto& Bag = Game->Hero->Record;
	const float Base = Ui.H - 126.f;
	Ui.Piece(DBArt::Shelf, 0, Base, DBArt::Shelf.W * Ref, DBArt::Shelf.H * Ref);
	const int32 Counts[] = { Bag.Draughts, Bag.ManaTonics, Bag.StaminaTonics, Bag.Wards };
	const FDBPiece* Slots[] = { &DBArt::SlotRed, &DBArt::SlotBlue, &DBArt::SlotGreen, &DBArt::SlotWard };
	const TCHAR* Keys[] = { TEXT("Q"), bWasd ? TEXT("Z") : TEXT("W"), TEXT("E"), TEXT("R") };
	int32 Hovered = INDEX_NONE;
	for (int32 I = 0; I < 4; ++I)
	{
		const float X = (36 + 115 * I) * Ref, Y = Ui.H - 98.f;
		const bool bAny = Counts[I] > 0;
		Ui.Piece(*Slots[I], X, Y, 75, 73, bAny ? DBTint::White : Shut);
		if (Press(X - 2, Y - 4, 79, 96, [Game, I]() { Game->UseSupply(I); }))
		{
			Hovered = I;
			Ui.Slice(DBArt::Select, 40.f, .45f, X - 6, Y - 6, 87, 85, DBTint::Gold);
		}
		if (I == 3 && Bag.WardFrames > 0)
			Ui.Disc(Sheet, X + 37.5f, Y + 36, 34, DBArt::White.X + 4, DBArt::White.Y + 4, 1.f, FLinearColor(.02f, .05f, .10f, .72f), Bag.WardFrames / (12.f * TicksPerSecond));
		Ui.Text(FString::Printf(TEXT("\u00d7%d"), Counts[I]), X + 70, Y + 56, 19.f, bAny ? DBTint::White : DBTint::Brass, EDBAlign::Right, true, 1.f);
		KeyCap(Keys[I], X + 37, Ui.H - 25.f, 18.f, DBTint::White);
	}
	float Above = Base - 6.f;
	const bool bMessage = OpenTab != TabSupplies && Now() < SupplyMessageUntil && !SupplyMessage.IsEmpty();
	const bool bHint = Hovered != INDEX_NONE && !bRing;
	if (!bMessage && !bHint && Bag.WardFrames <= 0)
	{
		Ui.Middle(DBArt::Smoke, 160, Above - 27, 400, 96, FLinearColor(0.f, 0.f, 0.f, .42f));
		Ui.Text(TEXT("QUICK POTIONS & SUPPLIES"), 28, Above - 36, 19.f, DBTint::Ivory, EDBAlign::Left, false, .95f);
		Ui.Text(TEXT("(SINGLE-CLICK / HOTKEYS)"), 28, Above - 14, 16.f, DBTint::Ivory, EDBAlign::Left, false, .95f);
		return;
	}
	if (Bag.WardFrames > 0)
	{
		// Keep the countdown near its supply slot and out of the sightline.
		const int32 Seconds = FMath::DivideAndRoundUp(int32(Bag.WardFrames), int32(TicksPerSecond));
		Plate(8, Above - 42, 360, 40, DBTint::Cyan);
		Ui.Text(TEXT("Ward   -50% damage"), 26, Above - 23, 19.f, DBTint::Cyan);
		Ui.Text(FString::Printf(TEXT("%ds"), Seconds), 350, Above - 23, 19.f, DBTint::White, EDBAlign::Right, true);
		Ui.Meter(DBArt::FillBlue, 18, Above - 9, 340, 3, Bag.WardFrames / (12.f * TicksPerSecond));
		Above -= 50.f;
	}
	if (bHint)
	{
		const TCHAR* Names[] = { TEXT("Healing draught"), TEXT("Focus tonic"), TEXT("Stamina tonic"), TEXT("Ward") };
		const TCHAR* Effects[] = { TEXT("Restores 35% of max health"), TEXT("Restores 50 Focus"), TEXT("Restores 60 Stamina"), TEXT("Halves damage for 12 seconds") };
		Plate(8, Above - 74, 360, 72, DBTint::Gold);
		Ui.Text(Names[Hovered], 28, Above - 50, 21.f, DBTint::Gold, EDBAlign::Left, true);
		Ui.Text(Effects[Hovered], 28, Above - 23, 19.f, DBTint::Ivory);
		if (Counts[Hovered] <= 0) Ui.Text(TEXT("Empty"), 350, Above - 50, 19.f, DBTint::Red, EDBAlign::Right, true);
		else if (Hovered == 2 && bWasd) Ui.Text(TEXT("E / X"), 350, Above - 50, 19.f, DBTint::Ivory, EDBAlign::Right);
		Above -= 82.f;
	}
	if (bMessage)
	{
		const float High = Ui.Lines(SupplyMessage, 0, 0, 316, 20.f, DBTint::White, false) + 20.f;
		Plate(8, Above - High - 2, 360, High, DBTint::Gold);
		Ui.Lines(SupplyMessage, 28, Above - High + 21, 316, 20.f, DBTint::Ivory);
	}
}

void ADBHud::DrawSkillBar(ADBGameMode* Game)
{
	ADBHero* Hero = Game->Hero;
	const auto& Rules = Hero->Rules;
	const float C = Ui.W * .5f, Base = Ui.H - 130.f, Step = FMath::Clamp((Ui.W - 1010.f) / 9.f, 70.f, 96.f), Radius = FMath::Min(41.f, Step * .43f);
	// Frame: the carved end of the reference panel on both sides, with its plain middle stretched between them.
	const float Half = 4.5f * Step + 14.f, CapWide = DBArt::Cap.W * Ref, CapHigh = DBArt::Cap.H * Ref, Sill = 40.f;
	Ui.Middle(DBArt::Smoke, C, Ui.H - 60, Half * 2.7f, 300, FLinearColor(0.f, 0.f, 0.f, .30f));
	Ui.Piece(DBArt::Capmid, C - Half - Sill + CapWide - .5f, Base, 2 * (Half + Sill - CapWide) + 1.f, CapHigh);
	Ui.Piece(DBArt::Cap, C - Half - Sill, Base, CapWide, CapHigh);
	Ui.Mirror(DBArt::Cap, C + Half + Sill - CapWide, Base, CapWide, CapHigh, true, false);

	// One attunement spans both attack banks: the gold-framed button of the reference.
	const auto& Element = DBElementProfile(Hero->Element);
	const FDBPiece* Marks[] = { &DBArt::ElementArcane, &DBArt::ElementLightning, &DBArt::ElementFire, &DBArt::ElementWater, &DBArt::ElementIce };
	const FLinearColor Tint = FLinearColor::FromSRGBColor(Element.Edge);
	const float TabY = Base - 39.f;
	const bool bOver = Press(C - 92, TabY, 184, 38, [this, Hero]()
	{
		Sound(TEXT("ui_click"));
		Hero->SelectElement(static_cast<EDBElement>((static_cast<int>(Hero->Element) + 1) % (static_cast<int>(EDBElement::Ice) + 1)));
	});
	Ui.Slice(bOver ? DBArt::Goldon : DBArt::Gold, 40.f, .5f, C - 100, TabY - 8, 200, 54);
	Ui.Rect(C - 90, TabY + 2, 180, 34, FLinearColor(.006f, .006f, .008f, .62f));
	Ui.Middle(DBArt::Glow, C - 28, TabY + 19, 110, 60, Fade(Tint, .35f));
	KeyCap(TEXT("9"), C - 72, TabY + 19, 16.f, DBTint::Ivory);
	const FDBPiece& Mark = *Marks[static_cast<int>(Hero->Element)];
	Ui.Disc(Sheet, C - 36, TabY + 19, 16, Mark.X + 96, Mark.Y + 96, 94);
	Ui.Text(Element.Name, C - 12, TabY + 19, 20.f, Tint, EDBAlign::Left, true);

	// Both banks stay live. The centre shield is independent of their order.
	const float Y = Ui.H - 74.f, Lock = Rules.AttackLockFraction();
	for (int32 Side : { -1, 1 })
	{
		const float X = C + Side * Step * .5f;
		Ui.Blend(X - .75f, Base + 18, 1.5f, 45, Fade(DBTint::Brass, 0.f), Fade(DBTint::Brass, .8f), true);
		Ui.Blend(X - .75f, Base + 63, 1.5f, 45, Fade(DBTint::Brass, .8f), Fade(DBTint::Brass, 0.f), true);
	}
	auto Shroud = [&](float X, float Share) { Ui.Disc(Sheet, X, Y, Radius * .84f, DBArt::White.X + 4, DBArt::White.Y + 4, 1.f, FLinearColor(.01f, .01f, .02f, .72f), Share); };
	{
		const bool bProtected = Rules.ShieldFrames > 0;
		const bool bReady = Rules.ShieldCooldown == 0 && Rules.Focus >= Rules.ShieldCost;
		const bool bHover = Press(C - Step * .46f, Base + 6, Step * .92f, 124, [this, Game]() { UseSlot(Game, 8); });
		if (bProtected || bHover) Ui.Middle(DBArt::Ringglow, C, Y, Radius * 2.75f, Radius * 2.75f, Fade(DBTint::Gold, bProtected ? .95f : .5f));
		const FLinearColor Ink = bReady || bProtected ? DBTint::White : Shut;
		Ui.Disc(Sheet, C, Y, Radius * .86f, DBArt::SkillShield.X + 96, DBArt::SkillShield.Y + 96, 93, Ink);
		Ui.Middle(DBArt::Disc, C, Y, Radius * 2.12f, Radius * 2.12f);
		if (!bProtected && Rules.ShieldCooldown > 0) Shroud(C, float(Rules.ShieldCooldown) / Rules.ShieldRecovery);
		const int32 Remaining = bProtected ? Rules.ShieldFrames : Rules.ShieldCooldown;
		if (Remaining) Ui.Text(FString::Printf(TEXT("%ds"), (Remaining + 59) / 60), C, Y + 20, 20.f, DBTint::White, EDBAlign::Centre, false, 1.f);
		if (bProtected) Ui.Meter(DBArt::FillGold, C - 36, Y + 37, 72, 4, Rules.ShieldPoints / Rules.ShieldCapacity());
		KeyCap(TEXT("Space"), C, Y - 37, 14.f, DBTint::White);
		Ui.Text(TEXT("Shield"), C, Ui.H - 21, 17.f, bReady || bProtected ? DBTint::White : DBTint::Dim, EDBAlign::Centre, false, .9f);
	}
	for (int32 I = 0; I < 8; ++I)
	{
		const int32 Bank = I / 4;
		const Action Skill = DBBanks[Bank][SlotOrder[Bank][I % 4]];
		const float X = C + (Bank ? I - 3 : I - 4) * Step;
		const auto Next = Rules.Resolve(Skill);
		const int32 Cost = FMath::Max(0, -int32(GetMove(Next).Focus));
		const bool bMending = Skill == Action::Mend && Rules.MendRemaining() > 0;
		const bool bAffordable = Rules.CanPay(Skill);
		const bool bActive = Rules.State == HeroState::Attacking &&
			((Skill == Action::Heavy && Rules.Current == dblade::Move::ChargedHeavy) ||
			Rules.Current == Next || (Skill == Action::Light && Rules.Current >= dblade::Move::Light1 && Rules.Current <= dblade::Move::Light3));
		const FLinearColor Accent = bMending ? DBTint::Green : Bank ? DBTint::Cyan : DBTint::Gold;
		const bool bHover = Press(X - Step * .46f, Base + 6, Step * .92f, 124, [this, Game, I]() { UseSlot(Game, I); });
		if (Bank == int32(bMagic)) Ui.Rect(X - Step * .36f, Base + 9, Step * .72f, 2, Fade(Accent, .85f));
		if (bActive || bMending || bHover) Ui.Middle(DBArt::Ringglow, X, Y, Radius * 2.75f, Radius * 2.75f, Fade(Accent, bActive || bMending ? .9f : .45f));
		SkillArt(Skill, X, Y, Radius, bAffordable || bActive || bMending ? DBTint::White : Shut);
		// Stop shading as soon as the next attack can chain, even if the
		// previous animation is still playing its follow-through.
		if (Lock > 0.f) Shroud(X, Lock);
		// This tracks the healing effect, which outlasts the cast and
		// can be cut short by an attack. Follow the remapped slot.
		if (bMending) Ui.Meter(DBArt::FillGreen, X - Radius * .9f, Y + 37, Radius * 1.8f, 4, float(Rules.MendRemaining()) / TicksPerSecond * .5f);
		if (Bank || (Skill == Action::Light && Next != dblade::Move::Light1))
		{
			const TCHAR* Combo = Next == dblade::Move::Light3 ? TEXT("III") : TEXT("II");
			Ui.Text(Bank ? FString::FromInt(Cost) : FString(Combo), X, Y + 23, 17.f, bAffordable ? DBTint::White : DBTint::Dim, EDBAlign::Centre, true, 1.f);
		}
		// Light the queued key until the combat simulation consumes or
		// expires the press. Leave the shared recovery dial unobscured.
		const bool bQueued = Rules.BufferedAction() == Skill;
		if (bQueued) Ui.Slice(DBArt::Select, 40.f, .3f, X - 21, Y - 58, 42, 42, Accent);
		KeyCap(FString::FromInt(I + 1), X, Y - 37, 17.f, bQueued ? Accent : DBTint::White);
		Ui.Text(DBSkillName(Skill), X, Ui.H - 21, 17.f, bAffordable || bActive ? DBTint::White : DBTint::Dim, EDBAlign::Centre, false, .9f);
	}
}
