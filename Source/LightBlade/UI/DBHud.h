#pragma once

#include "CoreMinimal.h"
#include "Core/CombatCore.h"
#include "GameFramework/HUD.h"
#include "UI/DBUiKit.h"
#include "DBHud.generated.h"

class ADBGameMode;

enum class EDBPanel : uint8 { Info, Reward, Danger };

/** Bars, skill bar, notices, the illustrated world map and the menus, drawn straight to the canvas. */
UCLASS()
class ADBHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	/** What ToggleTab opens. The first seven match the keys in ADBPlayerController. */
	static constexpr int32 TabSkills = 0;
	static constexpr int32 TabSupplies = 1;
	static constexpr int32 TabBlade = 2;
	static constexpr int32 TabFamiliar = 3;
	static constexpr int32 TabMap = 4;
	static constexpr int32 TabHero = 5;
	static constexpr int32 TabSettings = 6;
	static constexpr int32 TabQuests = 7;
	static constexpr int32 TabGuild = 8;
	bool bScenicView = false, bMagic=false, bWasd=false;
	void UseSlot(ADBGameMode* Game,int32 Index);
	int32 SlotOrder[2][4]={{0,1,2,3},{0,1,2,3}};
	int32 SwapFrom=INDEX_NONE;

	static void Notify(const UObject* Context, EDBPanel Kind, const FString& Title, const FString& Text);
	static void Warn(const UObject* Context, const FString& Text);
	static void Number(const UObject* Context, const FVector& At, float Amount, bool bStrong);
	void SupplyFeedback(const FString& Text);

	/** Returns true when the click landed on the interface. */
	bool Click(const FVector2D& At);
	void OpenRing(const FVector2D& At);
	/** Closes the ring and returns the skill under the cursor, if any. */
	dblade::Action CloseRing(const FVector2D& At);
	bool RingOpen() const { return bRing; }
	bool NeedsPointer() const;
	void ToggleTab(int32 Tab);
	bool CloseTop();
	int32 ActiveTab() const {return OpenTab;}
	/** True while the world map covers the screen and takes the arrow keys and the wheel. */
	bool MapOpen() const {return bMapShown && OpenTab==TabMap;}
	void ZoomMap(float Steps);
	void PanMap(const FVector2D& Keys,float DeltaSeconds);

private:
	struct FPanel { EDBPanel Kind; FString Title, Text; double Born; bool bButtons; };
	struct FNumber { FVector At; float Amount; bool bStrong; double Born; };
	struct FHot { FBox2D Box; TFunction<void()> Do; };

	TArray<FPanel> Panels;
	TArray<FNumber> Numbers;
	TArray<FHot> Hots;
	FString SupplyMessage;
	double SupplyMessageUntil = 0.;
	FVector2D RingAt = FVector2D::ZeroVector;
	bool bRing = false;
	int32 OpenTab = -1;
	double OpenedAt = 0.;
	float WindowHigh = 890.f;
	float Unit = 1.f; // one design pixel at 1080p

	FDBUi Ui;
	FDBLetters Letters;
	UPROPERTY() TObjectPtr<class UTexture2D> Sheet;
	UPROPERTY() TObjectPtr<UTexture2D> Lettering;
	UPROPERTY() TObjectPtr<UTexture2D> Places;
	UPROPERTY() TObjectPtr<UTexture2D> Painting;
	UPROPERTY() TObjectPtr<UTexture2D> Portrait;
	UPROPERTY() TObjectPtr<UTexture2D> Chart;
	bool bLoaded = false, bPaintingTried = false, bPlacesTried = false;
	bool bDetailMap = true, bTips = true, bNearChart = false;
	FVector ChartOrigin = FVector::ZeroVector;

	// The world map view, in pixels of the painting.
	bool bMapShown = false, bMapDrag = false, bMapHeld = false;
	float MapZoom = 1.f, MapGoal = 1.f;
	FVector2D MapCentre = FVector2D(2240., 1260.), MapDragFrom = FVector2D::ZeroVector;
	int32 MapChoice = INDEX_NONE;

	static ADBHud* Get(const UObject* Context);
	double Now() const;
	void LoadArt();
	/** Plays an interface sound when the sound set has been imported. */
	void Sound(const TCHAR* Name) const;
	/** Makes part of the screen clickable, in design pixels. Returns true while the pointer is over it. */
	bool Press(float X, float Y, float Wide, float High, TFunction<void()> Do);
	void KeyCap(const FString& Key, float X, float Y, float Size, const FLinearColor& Ink);
	void Plate(float X, float Y, float Wide, float High, const FLinearColor& Edge);
	/** A plate with a leading key cap when the words start with one, as in "G   Talk". */
	void Prompt(const FString& Words, float Y, float Size, TFunction<void()> Do);
	void SkillArt(dblade::Action Skill, float X, float Y, float Radius, const FLinearColor& Tint);

	void FieldHud(ADBGameMode* Game);
	void DrawVitals(ADBGameMode* Game);
	void DrawNavigation();
	void DrawMinimap(ADBGameMode* Game);
	void DrawSupplies(ADBGameMode* Game);
	void DrawSkillBar(ADBGameMode* Game);
	void DrawPrompts(ADBGameMode* Game);
	void DrawPanels();
	void DrawEnemies(ADBGameMode* Game);
	void DrawSurvey(ADBGameMode* Game);
	void DrawRing(ADBGameMode* Game);

	void DrawWorldMap(ADBGameMode* Game);
	void MapCallout(ADBGameMode* Game, const FVector2D& Pin, float Right);
	void MapPanel(ADBGameMode* Game, float X, float Y, float Wide, float High);

	void DrawWindow(ADBGameMode* Game);
	void TabStrip(float X, float Y, float Wide);
	/** Section heading. Returns the middle of the first line under it. */
	float Section(const FString& Title, float X, float Y, float Wide, const FString& Note = FString());
	void Fact(const FString& Name, const FString& Value, float X, float Y, const FLinearColor& Ink);
	void PlacePicture(int32 Index, float X, float Y, float Wide, float High);
	// Each page returns where it ends, so the window fits what it shows.
	float SkillsPage(ADBGameMode* Game, float X, float Y, float Wide);
	float SuppliesPage(ADBGameMode* Game, float X, float Y, float Wide);
	float BladePage(ADBGameMode* Game, float X, float Y, float Wide);
	float FamiliarPage(ADBGameMode* Game, float X, float Y, float Wide);
	float HeroPage(ADBGameMode* Game, float X, float Y, float Wide);
	float QuestPage(ADBGameMode* Game, float X, float Y, float Wide);
	float GuildPage(ADBGameMode* Game, float X, float Y, float Wide);
	float SettingsPage(float X, float Y, float Wide);
	/** Ticked and open tasks. Returns the height used. */
	float Missions(ADBGameMode* Game, float X, float Y, float Wide, float Size);
};

struct FDBSkill { dblade::Action Action; const TCHAR* Name; const TCHAR* Note; float Focus; };
/** The six skills on the bar, in order. */
TArrayView<const FDBSkill> DBSkills();

/** Colours measured from the two interface pictures in Reference Art. */
namespace DBTint
{
	inline const FLinearColor White = FLinearColor::White;
	inline const FLinearColor Ivory = DBUi::Shade(236, 216, 170);
	inline const FLinearColor Brass = DBUi::Shade(158, 134, 98);
	inline const FLinearColor Gold = DBUi::Shade(255, 206, 112);
	inline const FLinearColor Cyan = DBUi::Shade(120, 222, 255);
	inline const FLinearColor Pale = DBUi::Shade(214, 236, 244);
	inline const FLinearColor Steel = DBUi::Shade(128, 170, 190);
	inline const FLinearColor Green = DBUi::Shade(112, 214, 126);
	inline const FLinearColor Red = DBUi::Shade(255, 116, 88);
	inline const FLinearColor Dim = DBUi::Shade(150, 150, 150);
}

/** The two halves of the skill bar in their painted order, before the player's own swaps. */
inline constexpr dblade::Action DBBanks[2][4] = {
	{ dblade::Action::Light, dblade::Action::Heavy, dblade::Action::Kick, dblade::Action::Palm },
	{ dblade::Action::Crescent, dblade::Action::LightLance, dblade::Action::Mend, dblade::Action::DawnSurge } };
const TCHAR* DBSkillName(dblade::Action Skill);
