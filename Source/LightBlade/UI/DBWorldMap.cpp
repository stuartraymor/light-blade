#include "UI/DBHud.h"

#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Player/DBHero.h"
#include "Player/DBPlayerController.h"
#include "Settlement/DBBounties.h"
#include "Settlement/DBTrailSurvey.h"
#include "UI/DBPlaces.h"
#include "World/DBWorld.h"

// The illustrated world map, after Reference Art/Interface/World Map Reference.jpeg.
// tools/ui/map paints it from the game's own heights, forests, roads and rivers.

using namespace dblade;
using DBUi::Fade;

namespace
{
	// The camera tools/ui/map/gbuf.py paints with: looking north, tilted, two metres of ground to the texel.
	constexpr double SheetWide = 4480., SheetHigh = 2520., PerCm = 3240. / 806400.;
	FVector2D OnSheet(const FVector& P)
	{
		return FVector2D(1740. + P.X * PerCm, 1405. + (P.Y * .56 - FMath::Max(P.Z, 0.) * 1.15) * PerCm);
	}
	constexpr float Nearest = 1.f, Closest = 3.2f;

	struct FStatus { FString Words; FLinearColor Ink; };
	FStatus Threat(const ADBGameMode* Game, int32 Stop)
	{
		const FVector At = Game->World->Stops[Stop].Position;
		int32 Count = 0, Low = 999, High = 0;
		for (const ADBMonster* Foe : Game->Monsters)
		{
			if (!Foe->Alive() || (Foe->HordeSite != Stop && FVector::DistSquared2D(Foe->GetActorLocation(), At) > FMath::Square(12000.))) continue;
			++Count;
			Low = FMath::Min(Low, Foe->Rules.Level);
			High = FMath::Max(High, Foe->Rules.Level);
		}
		if (!Count) return { TEXT("QUIET"), DBTint::Green };
		const FString Levels = Low == High ? FString::Printf(TEXT("LV. %d"), Low) : FString::Printf(TEXT("LV. %d - %d"), Low, High);
		return { Levels + FString::Printf(TEXT("  (%d %s)"), Count, Count == 1 ? TEXT("FOE") : TEXT("FOES")), Count > 4 ? DBTint::Red : DBTint::Pale };
	}
}

void ADBHud::ZoomMap(float Steps) { MapGoal = FMath::Clamp(MapGoal * FMath::Pow(1.22f, Steps), Nearest, Closest); }

void ADBHud::PanMap(const FVector2D& Keys, float DeltaSeconds)
{
	// The arrows move the view the same distance on the screen at every zoom.
	if (Keys.IsNearlyZero()) return;
	if (MapGoal < 1.35f) MapGoal = 1.35f;
	MapCentre += Keys * (1500. * DeltaSeconds / MapZoom);
}

void ADBHud::DrawWorldMap(ADBGameMode* Game)
{
	if (!bPaintingTried) { bPaintingTried = true; Painting = DBUi::Load(TEXT("worldmap.jpg"), true); }
	const float W = Ui.W, H = Ui.H, Seconds = GetWorld()->GetDeltaSeconds();
	const auto& Stops = Game->World->Stops;
	const FVector Here = Game->Hero->GetActorLocation();
	const bool bLocked = Game->InFight();
	const float Panel = 416.f, PanelX = W - Panel - 50.f;

	// ---- view
	const double Cover = FMath::Max(W / SheetWide, H / SheetHigh);
	const float Before = MapZoom;
	MapZoom = FMath::Abs(MapGoal - MapZoom) < .002f ? MapGoal : FMath::Lerp(MapZoom, MapGoal, FMath::Clamp(Seconds * 12.f, 0.f, 1.f));
	const bool bOnMap = Ui.Mouse.X >= 0. && Ui.Mouse.X < PanelX;
	if (Before != MapZoom && bOnMap)
	{
		// Keep the ground under the pointer still while the wheel turns.
		const FVector2D Arm = Ui.Mouse - FVector2D(W * .5, H * .5);
		MapCentre += Arm * (1. / (Cover * Before) - 1. / (Cover * MapZoom));
	}
	const ADBPlayerController* Player = Cast<ADBPlayerController>(PlayerOwner);
	const bool bDown = Player && Player->IsInputKeyDown(EKeys::LeftMouseButton);
	if (bDown && !bMapHeld) { bMapDrag = bOnMap; MapDragFrom = Ui.Mouse; }
	bMapHeld = bDown;
	if (!bDown) bMapDrag = false;
	if (bMapDrag)
	{
		MapCentre -= (Ui.Mouse - MapDragFrom) / (Cover * MapZoom);
		MapDragFrom = Ui.Mouse;
	}
	const double S = Cover * MapZoom;
	MapCentre.X = FMath::Clamp(MapCentre.X, W * .5 / S, SheetWide - W * .5 / S);
	MapCentre.Y = FMath::Clamp(MapCentre.Y, H * .5 / S, SheetHigh - H * .5 / S);
	auto Place = [&](const FVector2D& P) { return (P - MapCentre) * S + FVector2D(W * .5, H * .5); };

	// ---- painting
	const float Fresh = FMath::Clamp(float(Now() - OpenedAt) / .2f, 0.f, 1.f);
	Ui.Rect(0, 0, W, H, FLinearColor(.004f, .010f, .016f));
	const FLinearColor Light = Game->bNight ? FLinearColor(.52f, .62f, .82f) : FLinearColor::White;
	if (Painting) Ui.Picture(Painting, 0, 0, W, H, MapCentre.X - W * .5 / S, MapCentre.Y - H * .5 / S, W / S, H / S, Fade(Light, Fresh));
	const FLinearColor Deep = DBUi::Shade(8, 20, 32), Clear = Fade(Deep, 0.f);
	Ui.Blend(0, 0, W, 170, Fade(Deep, .82f), Clear, true);
	Ui.Blend(0, H - 190, W, 190, Clear, Fade(Deep, .80f), true);
	Ui.Blend(0, 0, 150, H, Fade(Deep, .62f), Clear, false);
	Ui.Blend(W - 760, 0, 330, H, Clear, Fade(Deep, .80f), false);
	Ui.Rect(W - 430, 0, 430, H, Fade(Deep, .80f));
	for (float X = PanelX - 32; X < W; X += 96) Ui.Rect(X, 0, 1, H, Fade(DBTint::Steel, .10f));
	for (float Y = 36; Y < H; Y += 96) Ui.Blend(PanelX - 130, Y, Panel + 180, 1, Fade(DBTint::Steel, 0.f), Fade(DBTint::Steel, .12f), false);
	Press(0, 0, W, H, [this]() { if (FVector2D::Distance(Ui.Mouse, MapDragFrom) < 6.) MapChoice = INDEX_NONE; });

	// ---- places: work for the player first, then towns, then the rest by order
	const auto& Journal = Game->Hero->Record;
	const int32 Delivery = Game->DeliveryStop();
	const auto* Hunt = DBBounties::Active(Journal);
	const int32 SurveyStop = Journal.bSurveyOpen ? (DBSurvey::Complete(Journal) ? 6 : 22) : INDEX_NONE;
	const FVector2D Me = Place(OnSheet(Here));
	struct FPin { FVector2D Ground, At; int32 Index; int32 Weight; bool bTown, bWork; };
	TArray<FPin> Pins;
	for (int32 I = 0; I < Stops.Num(); ++I)
	{
		const FDBPlace& Info = DBPlaces::Get(I);
		FPin Pin;
		Pin.Index = I;
		Pin.Ground = Place(OnSheet(Stops[I].Position));
		Pin.bTown = Info.bTown;
		Pin.bWork = I == Delivery || (Hunt && Hunt->Stop == I) || I == SurveyStop;
		// A town keeps its painting clear, with its marker standing over it.
		Pin.At = Pin.Ground - FVector2D(0., (Info.bTown ? Info.Rise : 30.) * MapZoom);
		Pin.Weight = I == MapChoice ? 4 : Pin.bWork ? 3 : Info.bTown ? 2 : 1;
		Pins.Add(Pin);
	}
	// Push crowded markers apart. A thin line still ties each one to its true place.
	const float Gap = 47.f;
	for (int32 Pass = 0; Pass < 60; ++Pass)
	{
		bool bMoved = false;
		for (FPin& Pin : Pins)
		{
			// Leave the hero's arrow in view.
			const FVector2D D = Pin.At - Me;
			if (D.Size() >= 40.) continue;
			Pin.At = Me + (D.Size() < .5 ? FVector2D(0., -1.) : D.GetSafeNormal()) * 40.5;
			bMoved = true;
		}
		for (int32 A = 0; A < Pins.Num(); ++A) for (int32 B = A + 1; B < Pins.Num(); ++B)
		{
			FVector2D D = Pins[B].At - Pins[A].At;
			const double Long = D.Size();
			if (Long >= Gap) continue;
			D = Long < .5 ? FVector2D(1., 0.).GetRotated(A * 137.5) : D / Long;
			const double Push = (Gap - Long) * .5;
			Pins[A].At -= D * Push;
			Pins[B].At += D * Push;
			bMoved = true;
		}
		if (!bMoved) break;
	}
	auto Drawable = [&](const FPin& Pin) { return Pin.At.X > 48 && Pin.At.X < PanelX - 40 && Pin.At.Y > 84 && Pin.At.Y < H - 92; };

	int32 Hovered = INDEX_NONE;
	TArray<FBox2D> Taken;
	for (const FPin& Pin : Pins)
		if (Drawable(Pin)) Taken.Add(FBox2D(Pin.At - FVector2D(24, 24), Pin.At + FVector2D(24, 24)));
	Pins.Sort([](const FPin& A, const FPin& B) { return A.Weight != B.Weight ? A.Weight < B.Weight : A.Index < B.Index; });
	for (const FPin& Pin : Pins)
	{
		if (!Drawable(Pin)) continue;
		const FDBPlace& Info = DBPlaces::Get(Pin.Index);
		const bool bChosen = Pin.Index == MapChoice;
		const FDBPiece& Frame = Pin.bWork || bChosen ? DBArt::MarkGold : Info.bLair ? DBArt::MarkRed : DBArt::MarkCyan;
		const FLinearColor Ink = Pin.bWork || bChosen ? DBTint::Gold : Info.bLair ? DBTint::Red : DBTint::Cyan;
		if (FVector2D::Distance(Pin.At, Pin.Ground) > 26.)
		{
			Ui.Line(Pin.At.X, Pin.At.Y + 20, Pin.Ground.X, Pin.Ground.Y, 3.4f, FLinearColor(0.f, .02f, .03f, .55f));
			Ui.Line(Pin.At.X, Pin.At.Y + 20, Pin.Ground.X, Pin.Ground.Y, 1.5f, Fade(Ink, .8f));
			Ui.Dot(Pin.Ground.X, Pin.Ground.Y, 3.4f, Ink);
		}
		const bool bOver = Press(Pin.At.X - 24, Pin.At.Y - 24, 48, 48, [this, Game, I = Pin.Index]()
		{
			// The first click chooses a place, a second on the same marker travels there.
			if (MapChoice != I) { MapChoice = I; Sound(TEXT("ui_click")); }
			else if (!Game->InFight()) { Game->Travel(I); OpenTab = -1; }
		});
		if (bOver) Hovered = Pin.Index;
		const float Size = (bChosen ? 82.f : bOver ? 78.f : 70.f);
		Ui.Middle(DBArt::Glow, Pin.At.X, Pin.At.Y, 96, 96, FLinearColor(0.f, .02f, .03f, .55f));
		Ui.Middle(Frame, Pin.At.X, Pin.At.Y, Size, Size);
		Ui.Middle(*Info.Mark, Pin.At.X, Pin.At.Y, Size * .38f, Size * .38f, Ink);
		if (bChosen || bOver) Ui.Middle(DBArt::Select, Pin.At.X, Pin.At.Y, 86, 86);
	}
	// Names go on in order of importance and give way when there is no room.
	for (int32 K = Pins.Num() - 1; K >= 0; --K)
	{
		const FPin& Pin = Pins[K];
		if (!Drawable(Pin)) continue;
		const bool bStrong = Pin.Index == MapChoice || Pin.Index == Hovered;
		const FString Name = Stops[Pin.Index].Label.ToUpper();
		const float Size = Pin.bTown ? 18.f : 15.f, Half = Ui.Wide(Name, Size, true) * .5f + 5.f;
		// A town's name goes under its walls, the others under their marker.
		const FVector2D Tries[] = { { 0., Pin.bTown ? FMath::Max(36., Pin.Ground.Y - Pin.At.Y + 30. * MapZoom) : 36. }, { 0., -36. }, { Half + 26., 0. }, { -Half - 26., 0. } };
		for (int32 T = 0; T < UE_ARRAY_COUNT(Tries); ++T)
		{
			const FVector2D At = Pin.At + Tries[T];
			const FBox2D Room(At - FVector2D(Half, 10), At + FVector2D(Half, 10));
			const bool bFree = At.X + Half < PanelX - 10 && At.X - Half > 30 && At.Y < H - 74 && At.Y > 84 && !Taken.ContainsByPredicate([&](const FBox2D& Q) { return Q.Intersect(Room); });
			if (!bFree && !(bStrong && T == 0)) continue;
			Taken.Add(Room);
			Ui.Middle(DBArt::Smoke, At.X, At.Y, Half * 2.5f, 42, FLinearColor(0.f, .01f, .015f, .86f));
			Ui.Text(Name, At.X, At.Y, Size, Pin.bWork ? DBTint::Gold : bStrong ? DBTint::White : DBTint::Pale, EDBAlign::Centre, true, .95f);
			break;
		}
	}

	// ---- the hero
	const double Yaw = FMath::DegreesToRadians(double(Game->Hero->CameraYaw));
	const float Pulse = .5f + .5f * FMath::Sin(float(FMath::Fmod(Now(), 100.)) * 3.2f);
	if (Me.X > 0 && Me.X < PanelX)
	{
		Ui.Middle(DBArt::Ringglow, Me.X, Me.Y, 54 + 26 * Pulse, (54 + 26 * Pulse) * .62f, Fade(DBTint::Cyan, .85f - .6f * Pulse));
		Ui.Turned(DBArt::Here, Me.X, Me.Y, 46, FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)));
	}

	// ---- frame
	for (int32 I = 0; I < 4; ++I)
		Ui.Mirror(DBArt::Corner, I % 2 ? W - 138 : 18, I / 2 ? H - 138 : 18, 120, 120, I % 2 == 1, I / 2 == 1);
	const FLinearColor Edge = Fade(DBTint::Steel, .42f);
	Ui.Rect(138, 24.5f, W * .5f - 138 - 450, 1.2f, Edge);
	Ui.Rect(W * .5f + 450, 24.5f, W * .5f - 138 - 450, 1.2f, Edge);
	Ui.Rect(138, H - 25.5f, W - 276, 1.2f, Edge);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float X = Side ? W - 25.5f : 24.5f;
		Ui.Rect(X, 138, 1.2f, H * .5f - 178, Edge);
		Ui.Rect(X, H * .5f + 40, 1.2f, H * .5f - 178, Edge);
		Ui.Mirror(DBArt::Notch, Side ? W - 28 : 4, H * .5f - 40, 24, 80, Side == 1, false);
	}
	Ui.Piece(DBArt::Title, W * .5f - 450, 0, 900, 95);
	Ui.Text(TEXT("WORLD MAP: CINDERVEIL"), W * .5f, 33, 32.f, DBUi::Shade(150, 222, 255), EDBAlign::Centre, true, .6f);
	{
		struct FBit { const TCHAR* Name; FString Value; };
		const FBit Bits[] = { { TEXT("LV. "), FString::FromInt(Journal.Level) }, { TEXT("HERO: "), Game->Hero->IsChampion() ? TEXT("DAWN") : TEXT("KAELEN") },
			{ TEXT("HOUR: "), Game->bNight ? TEXT("NIGHT") : TEXT("DAY") } };
		float X = W - 56.f;
		for (int32 I = 2; I >= 0; --I)
		{
			X -= Ui.Text(Bits[I].Value, X, 50, 20.f, DBTint::Pale, EDBAlign::Right);
			X -= Ui.Text(Bits[I].Name, X, 50, 20.f, DBTint::Steel, EDBAlign::Right) + 28.f;
		}
	}
	Ui.Text(Game->World->Region(Here).ToUpper(), 60, 50, 20.f, DBTint::Pale);
	Ui.Text(TEXT("ARROW KEYS: PAN   \u2022   WHEEL: ZOOM   \u2022   LEFT-CLICK: SELECT / TRAVEL   \u2022   [M]: CLOSE MAP"), 60, H - 52, 19.f, DBTint::Steel, EDBAlign::Left, false, .9f);
	const bool bLeave = Press(W - 186, 84, 136, 40, [this]() { ToggleTab(TabMap); });
	Ui.Text(TEXT("CLOSE  \u00d7"), W - 56, 104, 20.f, bLeave ? DBTint::White : DBTint::Cyan, EDBAlign::Right, true);
	if (bLocked) Ui.Text(TEXT("TRAVEL IS LOCKED DURING COMBAT"), W * .5f, 112, 20.f, DBTint::Red, EDBAlign::Centre, true, .95f);

	Ui.Alpha = Fresh;
	MapPanel(Game, PanelX + 14.f * (1.f - Fresh), 154, Panel, H - 154 - 118);
	Ui.Alpha = 1.f;
	for (const FPin& Pin : Pins) if (Pin.Index == MapChoice && Drawable(Pin)) MapCallout(Game, Pin.At, PanelX);
}

void ADBHud::MapCallout(ADBGameMode* Game, const FVector2D& Pin, float Right)
{
	const auto& Stop = Game->World->Stops[MapChoice];
	const FDBPlace& Info = DBPlaces::Get(MapChoice);
	const FString Name = Stop.Label.ToUpper();
	const float Wide = FMath::Max(362.f, Ui.Wide(Name, 28.f, true) + 90.f), High = 312.f;
	const bool bLeft = Pin.X + 62.f + Wide > Right - 8.f;
	const float X = bLeft ? Pin.X - 62.f - Wide : Pin.X + 62.f, Y = FMath::Clamp(float(Pin.Y) - High * .44f, 104.f, Ui.H - High - 74.f);
	Press(X, Y, Wide, High, []() {});
	Ui.Middle(DBArt::Smoke, X + Wide * .5f, Y + High * .5f, Wide * 1.3f, High * 1.35f, FLinearColor(0.f, .01f, .02f, .5f));
	Ui.Slice(DBArt::Callout, 100.f, .5f, X, Y, Wide, High);
	const float Tip = FMath::Clamp(float(Pin.Y), Y + 70.f, Y + High - 70.f);
	Ui.Mirror(DBArt::Pointer, bLeft ? X + Wide - 12.5f : X - 7.5f, Tip - 16, 20, 32, bLeft, false);

	const float C = X + Wide * .5f, L = X + 38.f;
	Ui.Text(Name, C, Y + 44, 28.f, DBUi::Shade(150, 222, 255), EDBAlign::Centre, true, .5f);
	Ui.Blend(X + 30, Y + 68, Wide * .5f - 30, 1.4f, Fade(DBTint::Steel, .1f), DBTint::Steel, false);
	Ui.Blend(C, Y + 68, Wide * .5f - 30, 1.4f, DBTint::Steel, Fade(DBTint::Steel, .1f), false);
	Ui.Line(C - 9, Y + 69, C, Y + 77, 1.6f, DBTint::Steel);
	Ui.Line(C, Y + 77, C + 9, Y + 69, 1.6f, DBTint::Steel);
	const bool bLocked = Game->InFight();
	const FStatus Danger = Threat(Game, MapChoice);
	const double Metres = FVector::Dist2D(Game->Hero->GetActorLocation(), Stop.Position) * .01;
	Fact(TEXT("TYPE"), Info.Type, L, Y + 96, DBTint::Pale);
	Fact(TEXT("STATUS"), bLocked ? TEXT("LOCKED IN COMBAT") : TEXT("UNLOCKED"), L, Y + 122, bLocked ? DBTint::Red : DBTint::Green);
	Fact(TEXT("THREAT LEVEL"), Danger.Words, L, Y + 148, Danger.Ink);
	Fact(TEXT("DISTANCE"), Metres < 1000. ? FString::Printf(TEXT("%.0f M"), Metres) : FString::Printf(TEXT("%.1f KM"), Metres * .001), L, Y + 174, DBTint::Pale);

	const float BW = 206.f, BH = 50.f, BX = C - BW * .5f, BY = Y + 200.f;
	const bool bOver = Press(BX, BY, BW, BH, [this, Game, I = MapChoice]() { if (!Game->InFight()) { Game->Travel(I); OpenTab = -1; } });
	const FLinearColor Ink = bLocked ? DBTint::Dim : DBTint::White;
	Ui.Slice(bOver && !bLocked ? DBArt::Goldon : DBArt::Gold, 40.f, .5f, BX - 8, BY - 8, BW + 16, BH + 16, bLocked ? FLinearColor(.35f, .35f, .4f) : DBTint::White);
	Ui.Text(TEXT("[ TRAVEL ]"), C, BY + BH * .5f, 24.f, bLocked ? DBTint::Dim : DBUi::Shade(255, 236, 190), EDBAlign::Centre, true, .6f);
	const float Beat = bLocked ? 0.f : 3.f * FMath::Sin(float(FMath::Fmod(Now(), 100.)) * 4.f);
	Ui.Middle(DBArt::GlyphChev, BX - 32 + Beat, BY + BH * .5f, 34, 26, Fade(DBTint::Gold, bLocked ? .3f : 1.f));
	Ui.Mirror(DBArt::GlyphChev, BX + BW + 15 - Beat, BY + BH * .5f - 13, 34, 26, true, false, Fade(DBTint::Gold, bLocked ? .3f : 1.f));
	const float Cost = Ui.Wide(TEXT("COST:"), 18.f);
	Ui.Text(TEXT("COST:"), C - 24 - Cost * .5f, Y + 274, 18.f, DBTint::Steel);
	Ui.Middle(DBArt::RCoin, C + 8, Y + 274, 20, 20);
	Ui.Text(TEXT("0"), C + 24, Y + 274, 18.f, Ink);
}

void ADBHud::MapPanel(ADBGameMode* Game, float X, float Y, float Wide, float High)
{
	const auto& Stops = Game->World->Stops;
	const FVector Here = Game->Hero->GetActorLocation();
	const auto& Bag = Game->Hero->Record;
	Press(X, Y, Wide, High, []() {});
	Ui.Slice(DBArt::Panel, 80.f, .5f, X, Y, Wide, High);
	TabStrip(X + 8, Y + 8, Wide - 16);
	TArray<int32> Order;
	for (int32 I = 0; I < Stops.Num(); ++I) Order.Add(I);
	Order.Sort([&](int32 A, int32 B) { return FVector::DistSquared2D(Stops[A].Position, Here) < FVector::DistSquared2D(Stops[B].Position, Here); });
	const float L = X + 18.f, Inner = Wide - 36.f;
	float Row = Y + 90.f;
	if (Order.Num())
	{
		// The place the player has chosen, or the one they are standing in.
		const int32 Shown = Stops.IsValidIndex(MapChoice) ? MapChoice : Order[0];
		const FDBPlace& Info = DBPlaces::Get(Shown);
		const float Tall = FMath::Clamp(High - 640.f, 96.f, 168.f);
		PlacePicture(DBPlaces::Picture(Shown), L, Row, Inner, Tall);
		Ui.Blend(L + 1, Row + Tall - 62, Inner - 2, 61, FLinearColor(0.f, .01f, .02f, 0.f), FLinearColor(0.f, .01f, .02f, .88f), true);
		Ui.Text(Stops[Shown].Label.ToUpper(), L + 14, Row + Tall - 22, 23.f, DBTint::White, EDBAlign::Left, true, .9f);
		Row += Tall + 12.f;
		Row = Section(Shown == Order[0] ? TEXT("CURRENT REGION STATS") : TEXT("DESTINATION STATS"), L, Row, Inner);
		const FStatus Danger = Threat(Game, Shown);
		Fact(TEXT("TYPE"), Info.Type, L + 10, Row, DBTint::Pale);
		Fact(TEXT("STATUS"), Game->InFight() ? TEXT("LOCKED IN COMBAT") : TEXT("UNLOCKED"), L + 10, Row + 26, Game->InFight() ? DBTint::Red : DBTint::Green);
		Fact(TEXT("THREAT LEVEL"), Danger.Words, L + 10, Row + 52, Danger.Ink);
		Row += 74.f;
	}
	Row = Section(TEXT("MISSION CHECKLIST"), L, Row, Inner);
	Row += Missions(Game, L + 10, Row, Inner - 16, 18.f) + 2.f;
	Row = Section(TEXT("NEARBY ROADS"), L, Row, Inner) - 6.f;
	for (int32 I = 1; I < FMath::Min(4, Order.Num()); ++I)
	{
		const float BW = (Inner - 16.f) / 3.f, BX = L + (I - 1) * (BW + 8.f);
		const bool bOver = Press(BX, Row, BW, 66, [this, Stop = Order[I]]() { MapChoice = Stop; Sound(TEXT("ui_click")); });
		Ui.Slice(bOver ? DBArt::Rowon : DBArt::Row, 30.f, .5f, BX, Row, BW, 66);
		const FDBPlace& Info = DBPlaces::Get(Order[I]);
		Ui.Middle(*Info.Mark, BX + 24, Row + 20, 24, 24, bOver ? DBTint::White : DBTint::Cyan);
		Ui.Text(FString::Printf(TEXT("%.0f m"), FVector::Dist2D(Here, Stops[Order[I]].Position) * .01), BX + 42, Row + 20, 17.f, DBTint::Steel);
		FString Name = Stops[Order[I]].Label;
		while (Name.Len() > 4 && Ui.Wide(Name, 15.f) > BW - 14.f) Name = Name.Left(Name.Len() - 1);
		Ui.Text(Name, BX + 9, Row + 48, 15.f, DBTint::Pale);
	}
	Row += 76.f;
	Row = Section(TEXT("RESOURCES"), L, Row, Inner);
	const FDBPiece* Icons[] = { &DBArt::RCoin, &DBArt::Gem, &DBArt::RHide, &DBArt::RSilk };
	const TCHAR* Names[] = { TEXT("Gold"), TEXT("Crystals"), TEXT("Hides"), TEXT("Silk") };
	const int32 Counts[] = { Bag.Gold, Bag.Crystals, Bag.Scales, Bag.Silk };
	for (int32 I = 0; I < 4; ++I)
	{
		const float RX = L + 10 + (I % 2) * Inner * .5f, RY = Row + (I / 2) * 30.f + 2.f;
		Ui.Middle(*Icons[I], RX + 12, RY, I == 1 ? 19 : 25, 25);
		Ui.Text(Names[I], RX + 34, RY, 18.f, DBTint::Pale);
		Ui.Text(DBUi::Grouped(Counts[I]), RX + Inner * .5f - 26, RY, 18.f, DBTint::White, EDBAlign::Right, true);
	}
}
