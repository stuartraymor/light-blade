#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DBPlayerController.generated.h"

class ADBGameMode;
class ADBHud;
class ADBMonster;
class FDBArrowInput;

/** Arrow keys or WASD to move, mouse for everything else. */
UCLASS()
class ADBPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADBPlayerController();
	virtual void PlayerTick(float DeltaSeconds) override;
	FVector2D Cursor() const { return Mouse; }
#if !UE_BUILD_SHIPPING
	bool bTestOrbit = false; // Use real input processing without capturing the desktop.
	FVector2D TestMouse = FVector2D(-1.f, -1.f); // set by DBTestScript.cpp, for computers with no mouse connected
#endif

protected:
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void FlushPressedKeys() override;

private:
	TSharedPtr<FDBArrowInput> ArrowInput;
	bool bScriptedInput = false;
	bool bLeftDown = false, bRightDown = false, bClickUsed = false;
	double LeftSince = 0.0;
	FVector2D Mouse = FVector2D::ZeroVector, LastMouse = FVector2D::ZeroVector;

	ADBGameMode* Game() const;
	ADBHud* Hud() const;
	ADBMonster* MonsterUnderCursor() const;
	void ApplyMouseMode(bool bCenter = true);
	void LeftPressed();
	void LeftReleased();
	void RightPressed();
	void RightReleased();
	void Escape();
	void OpenLoot();
	void OpenSkills();
	void OpenJournal();
	void ReleaseRing();
};
