#include "UI/DBHud.h"

#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Player/DBHero.h"
#include "Player/DBPlayerController.h"
#include "Settlement/DBMarket.h"
#include "Settlement/DBTrailSurvey.h"
#include "Sound/SoundBase.h"
#include "World/DBWorld.h"

using namespace dblade;
using DBUi::Fade;

namespace
{
	const FDBSkill Skills[] = {
		{ Action::Heavy, TEXT("Heavy cut"), TEXT("Slow, strong cut"), 0.f },
		{ Action::Kick, TEXT("Low kick"), TEXT("Breaks posture"), 0.f },
		{ Action::Crescent, TEXT("Crescent"), TEXT("Arc of golden light"), 25.f },
		{ Action::LightLance, TEXT("Light lance"), TEXT("Piercing beam of light"), 50.f },
		{ Action::Mend, TEXT("Mend"), TEXT("Heal 15% over 2 s"), 25.f },
		{ Action::DawnSurge, TEXT("Dawn surge"), TEXT("Heal up to 60%"), 75.f },
	};

	FLinearColor ColourOf(EDBPanel Kind) { return Kind == EDBPanel::Info ? DBTint::Cyan : Kind == EDBPanel::Reward ? DBTint::Gold : DBTint::Red; }
}

TArrayView<const FDBSkill> DBSkills() { return MakeArrayView(Skills); }

const TCHAR* DBSkillName(Action Skill)
{
	if (Skill == Action::Light) return TEXT("Light slash");
	if (Skill == Action::Palm) return TEXT("Palm strike");
	for (const FDBSkill& S : Skills) if (S.Action == Skill) return S.Name;
	return TEXT("");
}

ADBHud* ADBHud::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	return Player ? Cast<ADBHud>(Player->GetHUD()) : nullptr;
}

double ADBHud::Now() const { return GetWorld()->GetRealTimeSeconds(); }

void ADBHud::Notify(const UObject* Context, EDBPanel Kind, const FString& Title, const FString& Text)
{
	if (ADBHud* Hud = Get(Context))
	{
		// Repeated greetings should leave room for the view and reward receipts.
		if (Kind == EDBPanel::Info)
			Hud->Panels.RemoveAll([&Title](const FPanel& P) { return !P.bButtons && P.Kind == EDBPanel::Info && P.Title == Title; });
		Hud->Panels.Add({ Kind, Title, Text, Hud->Now(), false });
		Hud->Sound(Kind == EDBPanel::Reward ? TEXT("ui_reward") : Kind == EDBPanel::Danger ? TEXT("ui_warn") : TEXT("ui_note"));
	}
}

void ADBHud::Warn(const UObject* Context, const FString& Text)
{
	if (ADBHud* Hud = Get(Context))
	{
		Hud->Panels.Add({ EDBPanel::Danger, TEXT(""), Text, Hud->Now(), true });
		Hud->Sound(TEXT("ui_warn"));
	}
}

void ADBHud::Number(const UObject* Context, const FVector& At, float Amount, bool bStrong)
{
	if (ADBHud* Hud = Get(Context)) Hud->Numbers.Add({ At, Amount, bStrong, Hud->Now() });
}

// ---------------------------------------------------------------- Shared pieces

void ADBHud::LoadArt()
{
	if (bLoaded) return;
	bLoaded = true;
	Sheet = DBUi::Load(TEXT("interface.png"), false);
	Lettering = DBUi::Load(TEXT("lettering.png"), false);
	Portrait = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectDir() / TEXT("Previews/Frontier-Swordswoman.png"));
	if (!Letters.Load(FPaths::ProjectDir() / TEXT("SourceAssets/UI/lettering.bin")))
		UE_LOG(LogTemp, Warning, TEXT("Interface lettering missing"));
}

void ADBHud::Sound(const TCHAR* Name) const
{
	if (USoundBase* Found = DBAssets::Find<USoundBase>(FString(TEXT("Sound/")) + Name)) UGameplayStatics::PlaySound2D(this, Found, .8f);
}

bool ADBHud::Press(float X, float Y, float Wide, float High, TFunction<void()> Do)
{
	Hots.Add({ FBox2D(FVector2D(X, Y) * Unit, FVector2D(X + Wide, Y + High) * Unit), MoveTemp(Do) });
	return Ui.Over(X, Y, Wide, High);
}

void ADBHud::KeyCap(const FString& Key, float X, float Y, float Size, const FLinearColor& Ink)
{
	const float Wide = FMath::Max(Size * 1.32f, Ui.Wide(Key, Size, true) + Size * .66f), High = Size * 1.3f;
	Ui.Slice(DBArt::Key, 10.f, .55f, X - Wide * .5f, Y - High * .5f, Wide, High);
	Ui.Text(Key, X, Y, Size, Ink, EDBAlign::Centre, true, 0.f);
}

void ADBHud::Plate(float X, float Y, float Wide, float High, const FLinearColor& Edge)
{
	Ui.Slice(DBArt::Iron, 40.f, .5f, X - 4, Y - 4, Wide + 8, High + 8);
	Ui.Blend(X + 6, Y + 3, Wide * .5f - 6, 1.5f, Fade(Edge, 0.f), Fade(Edge, .9f), false);
	Ui.Blend(X + Wide * .5f, Y + 3, Wide * .5f - 6, 1.5f, Fade(Edge, .9f), Fade(Edge, 0.f), false);
}

void ADBHud::Prompt(const FString& Words, float Y, float Size, TFunction<void()> Do)
{
	FString Key, Rest = Words;
	int32 Gap = INDEX_NONE;
	if (Words.FindChar(TEXT(' '), Gap) && Gap > 0 && Gap <= 2 && Words.Mid(Gap, 3) == TEXT("   "))
	{
		Key = Words.Left(Gap);
		Rest = Words.Mid(Gap + 3);
	}
	Rest = Rest.Replace(TEXT("   /   "), TEXT("  \u2022  "));
	const float KeyWide = Key.IsEmpty() ? 0.f : FMath::Max(Size * 1.32f, Ui.Wide(Key, Size, true) + Size * .66f) + 14.f;
	const float Inner = Ui.Wide(Rest, Size) + KeyWide, Wide = Inner + 56.f, High = Size * 2.3f, X = (Ui.W - Wide) * .5f;
	const bool bOver = Press(X, Y, Wide, High, MoveTemp(Do));
	Plate(X, Y, Wide, High, DBTint::Gold);
	if (bOver) Ui.Rect(X + 3, Y + 3, Wide - 6, High - 6, Fade(DBTint::Gold, .14f));
	if (KeyWide > 0.f) KeyCap(Key, X + 28.f + (KeyWide - 14.f) * .5f, Y + High * .5f, Size, DBTint::Gold);
	Ui.Text(Rest, X + 28.f + KeyWide, Y + High * .5f, Size, DBTint::Ivory);
}

void ADBHud::SkillArt(Action Skill, float X, float Y, float Radius, const FLinearColor& Tint)
{
	const FDBPiece* P = &DBArt::SkillSlash;
	switch (Skill)
	{
	case Action::Heavy: P = &DBArt::ArtHeavy; break;
	case Action::Kick: P = &DBArt::ArtKick; break;
	case Action::Palm: P = &DBArt::ArtPalm; break;
	case Action::Crescent: P = &DBArt::SkillCrescent; break;
	case Action::LightLance: P = &DBArt::SkillLance; break;
	case Action::Mend: P = &DBArt::SkillMend; break;
	case Action::DawnSurge: P = &DBArt::SkillSurge; break;
	default: break;
	}
	const float R = P->W * (P->W == 192 ? .485f : .405f);
	Ui.Disc(Sheet, X, Y, Radius * .86f, P->X + P->W * .5f, P->Y + P->H * .5f, R, Tint);
	const FLinearColor Rim(FMath::Max(Tint.R, .45f), FMath::Max(Tint.G, .45f), FMath::Max(Tint.B, .45f), Tint.A);
	Ui.Middle(DBArt::Disc, X, Y, Radius * 2.12f, Radius * 2.12f, Rim);
}

// ---------------------------------------------------------------- Frame

bool ADBHud::NeedsPointer() const
{
	return bRing || OpenTab >= 0 || Panels.ContainsByPredicate([](const FPanel& Panel) { return Panel.bButtons; });
}

void ADBHud::DrawHUD()
{
	Super::DrawHUD();
	ADBGameMode* Game = GetWorld()->GetAuthGameMode<ADBGameMode>();
	if (!Canvas || !Game || !Game->Hero) return;
	Unit = FMath::Min(Canvas->ClipY / 1080.f, Canvas->ClipX / 1920.f);
	Hots.Reset();
	bMapShown = Game->World->bFrontier && OpenTab == TabMap;
	if (bScenicView && OpenTab < 0 && !bRing && !Game->InFight() && Game->DeathFade <= 0.f) return;

	LoadArt();
	Ui.Sheet = Sheet;
	Ui.Lettering = Lettering;
	Ui.Letters = &Letters;
	Ui.Begin(Canvas, Unit);
	const ADBPlayerController* Player = Cast<ADBPlayerController>(PlayerOwner);
	const bool bPointer = Player && (Player->bShowMouseCursor || NeedsPointer());
	Ui.Mouse = bPointer ? Player->Cursor() / Unit : FVector2D(-1.f, -1.f);

	if (bMapShown) DrawWorldMap(Game);
	else
	{
		DrawEnemies(Game);
		if (Game->Hero->Record.bSurveyOpen && !NeedsPointer() && !Game->InFight() && Game->DeathFade <= 0.f)
			DrawSurvey(Game);
		if (PlayerOwner && !PlayerOwner->bShowMouseCursor && !NeedsPointer())
		{
			Ui.Dot(Ui.W * .5f, Ui.H * .5f, 3.6f, FLinearColor(0.f, 0.f, 0.f, .55f));
			Ui.Dot(Ui.W * .5f, Ui.H * .5f, 2.f, DBTint::Ivory);
		}
		FieldHud(Game);
		DrawPrompts(Game);
		DrawWindow(Game);
		DrawPanels();
		DrawRing(Game);
	}

	if (Game->DeathFade > 0.f)
	{
		Ui.Rect(0.f, 0.f, Ui.W, Ui.H, FLinearColor(0.f, 0.f, 0.f, Game->DeathFade));
		Ui.Text(TEXT("The light carries you home"), Ui.W * .5f, Ui.H * .48f, 38.f, Fade(DBTint::Ivory, Game->DeathFade), EDBAlign::Centre);
	}
	Ui.Flush();
}

void ADBHud::DrawSurvey(ADBGameMode* Game)
{
	FVector At;
	FString Animal;
	float Progress, Shown;
	if (!Game->SurveyMarker(At, Animal, Progress, Shown)) return;
	const FVector Tip = Project(At) / Unit;
	if (Tip.Z <= 0. || Tip.X < 120 || Tip.X > Ui.W - 120 || Tip.Y < 244 || Tip.Y > Ui.H - 150) return;
	const float X = Tip.X, Y = Tip.Y - 29.f;
	const FLinearColor Tint = Fade(Progress >= 1.f ? DBTint::Gold : DBTint::Cyan, Shown);
	if (Progress >= 1.f)
		Animal += FString::Printf(TEXT("    %d/%d"), DBSurvey::Count(Game->Hero->Record), DBSurvey::Goal);
	const float Wide = FMath::Max(150.f, Ui.Wide(Animal, 20.f) + 44.f);
	Ui.Alpha = Shown;
	Ui.Slice(DBArt::Iron, 40.f, .4f, X - Wide * .5f, Y - 38, Wide, 40);
	Ui.Alpha = 1.f;
	Ui.Rect(X - Wide * .5f + 10, Y - 6, (Wide - 20) * Progress, 2, Tint);
	Ui.Text(Animal, X, Y - 20, 20.f, Fade(DBTint::Ivory, Shown), EDBAlign::Centre);
	for (int32 Sign : { -1, 1 })
	{
		Ui.Line(X, Y + 17, X + Sign * 9, Y + 8, 6.f, FLinearColor(0.f, 0.f, 0.f, .6f * Shown));
		Ui.Line(X, Y + 17, X + Sign * 9, Y + 8, 3.f, Tint);
	}
}

void ADBHud::DrawEnemies(ADBGameMode* Game)
{
	const ADBMonster* Target = Game->Hero->GetTarget();
	for (const ADBMonster* Monster : Game->Monsters)
	{
		if (!Monster->Alive() || (!Monster->Rules.InFight() && Monster != Target)) continue;
		// The antlered rig's eyes sit above the normal chest offset. Keep the
		// health strip clear of its face without changing the combat trace.
		const float Lift = Monster->Rules.Kind == Species::Wendigo ? 196.f : 95.f;
		FVector At = Project(Monster->Chest() + FVector(0.f, 0.f, Lift));
		if (At.Z <= 0.f) continue;
		At.X /= Unit;
		At.Y /= Unit;
		if (At.X < 0. || At.X > Ui.W || At.Y > Ui.H) continue;
		if (At.Y < 0. && Monster != Target) continue;
		const bool bChosen = Monster == Target;
		const float Wide = bChosen ? 236.f : 190.f;
		At.X = FMath::Clamp(At.X, double(Wide * .5f + 10.f), double(Ui.W - Wide * .5f - 10.f));
		At.Y = FMath::Max(At.Y, 184.);
		// Leave the map, the currency and the hunt tracker free, especially
		// for flanking enemies projected at the top of the viewport.
		if (Game->World->bFrontier)
		{
			if (At.X > Ui.W - 400.) At.Y = FMath::Max(At.Y, 384.);
			if (At.X < 470.) At.Y = FMath::Max(At.Y, 270.);
		}
		const float X = At.X - Wide * .5f, Y = At.Y;
		Ui.Text(Monster->Title(), At.X, Y - 17, bChosen ? 20.f : 17.f, bChosen ? DBTint::Gold : DBTint::Ivory, EDBAlign::Centre, false, .95f);
		Ui.Slice(DBArt::Foe, 48.f, .42f, X - 14, Y - 7, Wide + 28, 24);
		Ui.Meter(DBArt::FillRed, X + 6, Y + 1.4f, Wide - 12, 7.f, Monster->Rules.Health / Monster->Rules.MaxHealth);
		Ui.Meter(DBArt::FillGold, X + 24, Y + 17, Wide - 48, 3.f, Monster->Rules.Posture / Monster->Rules.Data().PostureMax);
		if (bChosen)
		{
			// Inward gold points distinguish the selected foe in a tight pack.
			for (int32 Side : { -1, 1 })
				for (int32 Arm : { -1, 1 })
				{
					const float Tip = At.X + Side * (Wide * .5f + 16.f);
					Ui.Line(Tip, Y + 5, Tip + Side * 8, Y + 5 + Arm * 7, 3.f, DBTint::Gold);
				}
		}
		if (Monster->Rules.State == MonsterState::Broken)
		{
			const bool bClose = FVector::DistSquared2D(Game->Hero->GetActorLocation(), Monster->GetActorLocation()) < FMath::Square(320.f);
			const TCHAR* Hint = !bChosen ? TEXT("Select target") : !bClose ? TEXT("Move closer") : TEXT("Click to finish");
			if (!bChosen || Game->Hero->Rules.Current != dblade::Move::Finisher)
				Ui.Text(Hint, At.X, Y + 35, 19.f, DBTint::Gold, EDBAlign::Centre, true, .95f);
		}

		// Shape carries the meaning as well as colour: a cross can be warded, a ring must be dodged.
		if (Monster->GlintLeft > 0.f)
		{
			const FVector Eye = Project(Monster->Chest()) / Unit;
			if (Monster->bGlintWardable)
			{
				Ui.Middle(DBArt::Glow, Eye.X, Eye.Y, 120, 120, FLinearColor(.8f, .92f, 1.f, .7f));
				for (int32 Turn = 0; Turn < 2; ++Turn)
				{
					const FVector2D Arm = Turn ? FVector2D(0., 38.) : FVector2D(38., 0.);
					Ui.Line(Eye.X - Arm.X, Eye.Y - Arm.Y, Eye.X + Arm.X, Eye.Y + Arm.Y, 4.f, FLinearColor::White);
				}
			}
			else
			{
				Ui.Middle(DBArt::Ringglow, Eye.X, Eye.Y, 100, 100, FLinearColor(1.f, .10f, .02f));
				Ui.Middle(DBArt::Ringglow, Eye.X, Eye.Y, 96, 96, FLinearColor(1.f, .32f, .12f, .8f));
			}
		}
	}

	for (int32 I = Numbers.Num() - 1; I >= 0; --I)
	{
		const float Age = static_cast<float>(Now() - Numbers[I].Born);
		if (Age > .8f) { Numbers.RemoveAt(I); continue; }
		const FVector At = Project(Numbers[I].At);
		if (At.Z <= 0.f) continue;
		const float Size = (Numbers[I].bStrong ? 38.f : 26.f) * (1.f + .35f * FMath::Max(0.f, 1.f - Age * 8.f));
		Ui.Text(FString::FromInt(FMath::RoundToInt(Numbers[I].Amount)), At.X / Unit, At.Y / Unit - Age * 70.f, Size,
			Fade(Numbers[I].bStrong ? DBTint::Gold : DBTint::White, 1.f - Age), EDBAlign::Centre, true, .9f);
	}
}

void ADBHud::DrawPrompts(ADBGameMode* Game)
{
	const ADBHero* Hero = Game->Hero;
	const FVector Here = Hero->GetActorLocation();
	const int Vendor = Game->World->NearbyVendor(Here);
	const int Resident = Game->World->NearbyLocal(Here);
	const int Caravan = Game->World->NearbyCaravan(Here);
	const bool bVendor = Vendor != INDEX_NONE && Game->CityCanBeUsed();
	const bool bTalk = (Resident != INDEX_NONE || Caravan != INDEX_NONE) && !Game->InFight();
	float Y = Ui.H * .65f;
	if (bVendor || bTalk)
	{
		Prompt(Vendor == INDEX_NONE ? Game->VillagePrompt(Resident, Caravan) :
			FString(Vendor == 0 ? TEXT("G   Rowan   /   Refill draughts") : TEXT("G   Tide   /   Restore focus")),
			Y, 21.f, [Game]() { Game->VisitVendor(); });
		if (const auto* Stall = OpenTab < 0 ? Game->NearbyStall() : nullptr)
			Prompt(Stall->IsWorkshop() ? TEXT("F3   Craft") : TEXT("F3   Trade"), Y + 56, 18.f, [this]() { ToggleTab(TabSupplies); });
	}
	if (FVector::Dist2D(Here, Game->World->Hearth()) < 500.f && Game->CityCanBeUsed())
		Prompt(Game->bNight ? TEXT("B   Rest until dawn") : TEXT("B   Rest until dusk"), Y - (bVendor || bTalk ? 60 : 0), 21.f, [Game]() { Game->Rest(); });
}

void ADBHud::DrawPanels()
{
	Panels.RemoveAll([this](const FPanel& Panel) { return !Panel.bButtons && Now() - Panel.Born > (Panel.Kind == EDBPanel::Info ? 3.0 : 5.0); });
	float Y = 172.f;
	for (int32 I = 0; I < Panels.Num(); ++I)
	{
		const FPanel& Panel = Panels[I];
		const float Age = static_cast<float>(Now() - Panel.Born), Open = FMath::Clamp(Age / .18f, .05f, 1.f);
		const float Leave = Panel.bButtons ? 1.f : FMath::Clamp(((Panel.Kind == EDBPanel::Info ? 3.f : 5.f) - Age) / .35f, 0.f, 1.f);
		constexpr float Wide = 600.f;
		const FLinearColor Edge = ColourOf(Panel.Kind);
		const float Words = Ui.Lines(Panel.Text, 0, 0, Wide - 124, 20.f, DBTint::White, false);
		const float Full = FMath::Max(78.f, Words + (Panel.Title.IsEmpty() ? 34.f : 64.f)) + (Panel.bButtons ? 58.f : 0.f);
		const float X = OpenTab >= 0 ? FMath::Min((Ui.W - Wide) * .5f, Ui.W - 600.f - Wide) : (Ui.W - Wide) * .5f;
		Ui.Alpha = Open * Leave;
		Plate(X, Y + Full * (1.f - Open) * .5f, Wide, Full * Open, Edge);
		if (Open >= 1.f)
		{
			const float Middle = Y + (Full - (Panel.bButtons ? 58.f : 0.f)) * .5f;
			Ui.Middle(DBArt::Glow, X + 48, Middle, 92, 92, Fade(Edge, .35f));
			const FDBPiece& Mark = Panel.Kind == EDBPanel::Info ? DBArt::GlyphScroll : Panel.Kind == EDBPanel::Reward ? DBArt::RCoin : DBArt::GlyphSkull;
			Ui.Middle(Mark, X + 48, Middle, 40, 40, Panel.Kind == EDBPanel::Reward ? DBTint::White : Edge);
			float Row = Y + 26.f;
			if (!Panel.Title.IsEmpty()) { Ui.Text(Panel.Title, X + 94, Row, 24.f, Edge, EDBAlign::Left, true); Row += 31.f; }
			Ui.Lines(Panel.Text, X + 94, Row, Wide - 124, 20.f, DBTint::Ivory);
			if (Panel.bButtons)
				for (int32 B = 0; B < 2; ++B)
				{
					const float BX = X + (B ? 312.f : 94.f), BY = Y + Full - 58.f;
					const bool bOver = Press(BX, BY, 194, 42, [this, Born = Panel.Born]() { Panels.RemoveAll([Born](const FPanel& P) { return P.Born == Born; }); });
					Ui.Rect(BX, BY, 194, 42, Fade(Edge, bOver ? .34f : .18f));
					Ui.Text(B ? TEXT("[ DISMISS ]") : TEXT("[ ACCEPT ]"), BX + 97, BY + 21, 19.f, DBTint::Ivory, EDBAlign::Centre, true);
				}
		}
		Ui.Alpha = 1.f;
		Y += Full + 16.f;
	}
}

// ---------------------------------------------------------------- Interaction

void ADBHud::DrawRing(ADBGameMode* Game)
{
	if (!bRing) return;
	const ADBPlayerController* Player = Cast<ADBPlayerController>(PlayerOwner);
	const FVector2D Offset = Player ? Player->Cursor() - RingAt : FVector2D::ZeroVector;
	const int32 Over = Offset.Size() > 40.f * Unit ? (FMath::FloorToInt(FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X)) / 60.f + 2.f) + 6) % 6 : -1;
	const FVector2D Centre = RingAt / Unit;
	Ui.Middle(DBArt::Glow, Centre.X, Centre.Y, 560, 560, FLinearColor(0.f, 0.f, 0.f, .75f));
	for (int32 I = 0; I < 6; ++I)
	{
		const float Angle = FMath::DegreesToRadians(-90.f + I * 60.f);
		const float X = Centre.X + FMath::Cos(Angle) * 130.f, Y = Centre.Y + FMath::Sin(Angle) * 130.f;
		const bool bReady = Game->Hero->Rules.Focus >= Skills[I].Focus;
		if (I == Over) Ui.Middle(DBArt::Ringglow, X, Y, 132, 132, Fade(DBTint::Gold, .9f));
		SkillArt(Skills[I].Action, X, Y, I == Over ? 50.f : 44.f, bReady ? DBTint::White : FLinearColor(.2f, .2f, .2f));
		Ui.Text(Skills[I].Name, X, Y + 57, 17.f, I == Over ? DBTint::Gold : bReady ? DBTint::Ivory : DBTint::Dim, EDBAlign::Centre, false, .95f);
	}
}

void ADBHud::OpenRing(const FVector2D& At) { bRing = true; RingAt = At; }

Action ADBHud::CloseRing(const FVector2D& At)
{
	bRing = false;
	const FVector2D Offset = At - RingAt;
	if (Offset.Size() < 40.f * Unit) return Action::None;
	// Slots start at the top and run clockwise, 60 degrees each.
	const float Degrees = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));
	return Skills[(FMath::FloorToInt(Degrees / 60.f + 2.f) + 6) % 6].Action;
}

bool ADBHud::Click(const FVector2D& At)
{
	for (int32 I = Hots.Num() - 1; I >= 0; --I)
	{
		if (Hots[I].Box.IsInside(At))
		{
			const TFunction<void()> Do = Hots[I].Do;
			Do();
			return true;
		}
	}
	return false;
}

void ADBHud::ToggleTab(int32 Tab)
{
	SwapFrom = INDEX_NONE;
	Sound(OpenTab == Tab ? TEXT("ui_close") : OpenTab < 0 ? TEXT("ui_open") : TEXT("ui_page"));
	OpenTab = OpenTab == Tab ? -1 : Tab;
	OpenedAt = Now();
	if (OpenTab == TabMap)
	{
		MapChoice = INDEX_NONE;
		MapZoom = MapGoal = 1.f;
		MapCentre = FVector2D(2240., 1260.);
		bMapDrag = bMapHeld = false;
	}
}

bool ADBHud::CloseTop()
{
	if (OpenTab >= 0) { Sound(TEXT("ui_close")); SwapFrom = INDEX_NONE; OpenTab = -1; return true; }
	if (Panels.Num() > 0) { Panels.Pop(); return true; }
	return false;
}
