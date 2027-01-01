#include "Player/DBPlayerController.h"

#include "Components/InputComponent.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Player/DBHero.h"
#include "World/DBWorld.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerInput.h"
#include "UnrealClient.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Core/ArrowState.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

using namespace dblade;

// Single-player, foreground only. Keep normal key messages for menus and
// shortcuts. A separate message-only target prevents Unreal from dispatching
// every raw keyboard packet as a second gameplay button press.
class FDBArrowInput
{
public:
	dblade::ArrowState State;
#if !UE_BUILD_SHIPPING
	bool LastViewport[4]{};
#endif
#if PLATFORM_WINDOWS
private:
	HWND Window = nullptr;
	bool RegisteredClass = false;
	HINSTANCE Instance = ::GetModuleHandleW(nullptr);
	static constexpr const wchar_t* ClassName = L"LightBladeArrowReceiver";

	static bool KeyboardTarget(HWND& Target, bool& Found)
	{
		UINT Count = 0;
		if (::GetRegisteredRawInputDevices(nullptr, &Count, sizeof(RAWINPUTDEVICE)) == UINT(-1)) return false;
		TArray<RAWINPUTDEVICE> Devices;
		Devices.SetNumUninitialized(Count);
		if (Count && ::GetRegisteredRawInputDevices(Devices.GetData(), &Count, sizeof(RAWINPUTDEVICE)) != UINT(Devices.Num())) return false;
		for (const auto& Device : Devices)
			if (Device.usUsagePage == 1 && Device.usUsage == 6)
			{
				Target = Device.hwndTarget;
				Found = true;
				return true;
			}
		Found = false;
		return true;
	}

	static LRESULT CALLBACK Receive(HWND Handle, UINT Message, WPARAM Param, LPARAM Data)
	{
		if (Message == WM_INPUT && GET_RAWINPUT_CODE_WPARAM(Param) == RIM_INPUT)
		{
			auto* Self = reinterpret_cast<FDBArrowInput*>(::GetWindowLongPtrW(Handle, GWLP_USERDATA));
			RAWINPUT Packet{};
			// pcbSize is the buffer capacity. A keyboard packet is smaller
			// than RAWINPUT's largest union member (the mouse packet).
			UINT Capacity = sizeof(Packet);
			const UINT Bytes = ::GetRawInputData(reinterpret_cast<HRAWINPUT>(Data), RID_INPUT,
				&Packet, &Capacity, sizeof(RAWINPUTHEADER));
			if (Self && Bytes != UINT(-1) && Bytes >= sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD) &&
				Packet.header.dwType == RIM_TYPEKEYBOARD)
			{
				const auto& Key = Packet.data.keyboard;
				const int I = Key.VKey == VK_UP ? 0 : Key.VKey == VK_DOWN ? 1 : Key.VKey == VK_LEFT ? 2 : Key.VKey == VK_RIGHT ? 3 : -1;
				if (I >= 0)
				{
					const bool Down = !(Key.Flags & RI_KEY_BREAK);
					if (Self->State.Held(I, !Down) != Down)
						UE_LOG(LogTemp, Display, TEXT("Arrow device %d %s"), I, Down ? TEXT("pressed") : TEXT("released"));
					Self->State.Raw(I, Down);
				}
			}
		}
		return ::DefWindowProcW(Handle, Message, Param, Data);
	}

public:
	FDBArrowInput()
	{
		HWND Existing = nullptr;
		bool Found = false;
		if (!KeyboardTarget(Existing, Found) || Found) return;
		WNDCLASSW Desc{};
		Desc.lpfnWndProc = Receive;
		Desc.hInstance = Instance;
		Desc.lpszClassName = ClassName;
		if (!::RegisterClassW(&Desc)) return;
		RegisteredClass = true;
		Window = ::CreateWindowExW(0, ClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, Instance, nullptr);
		if (!Window) return;
		::SetWindowLongPtrW(Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
		const RAWINPUTDEVICE Device{1, 6, 0, Window};
		if (::RegisterRawInputDevices(&Device, 1, sizeof(Device)))
			UE_LOG(LogTemp, Display, TEXT("Foreground arrow input active"));
	}
	~FDBArrowInput()
	{
		HWND Current = nullptr;
		bool Found = false;
		if (Window && KeyboardTarget(Current, Found) && Found && Current == Window)
		{
			const RAWINPUTDEVICE Remove{1, 6, RIDEV_REMOVE, nullptr};
			::RegisterRawInputDevices(&Remove, 1, sizeof(Remove));
		}
		if (Window)
		{
			::SetWindowLongPtrW(Window, GWLP_USERDATA, 0);
			::DestroyWindow(Window);
		}
		if (RegisteredClass) ::UnregisterClassW(ClassName, Instance);
	}
#endif
};

void ADBPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	ArrowInput.Reset();
	Super::EndPlay(Reason);
}

void ADBPlayerController::FlushPressedKeys()
{
	if (ArrowInput) ArrowInput->State.Clear();
	Super::FlushPressedKeys();
}

ADBPlayerController::ADBPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
}

ADBGameMode* ADBPlayerController::Game() const { return GetWorld()->GetAuthGameMode<ADBGameMode>(); }
ADBHud* ADBPlayerController::Hud() const { return Cast<ADBHud>(GetHUD()); }

void ADBPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	bScriptedInput = FParse::Param(FCommandLine::Get(), TEXT("FrontierTest")) || FApp::IsUnattended();
	if (!bScriptedInput && FApp::IsGame() && !ArrowInput && !FParse::Param(FCommandLine::Get(),TEXT("LegacyArrows")))
		ArrowInput = MakeShared<FDBArrowInput>();
	ApplyMouseMode(false);

	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ADBPlayerController::LeftPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_DoubleClick, this, &ADBPlayerController::LeftPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ADBPlayerController::LeftReleased);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ADBPlayerController::RightPressed);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_DoubleClick, this, &ADBPlayerController::RightPressed);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ADBPlayerController::RightReleased);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ADBPlayerController::Escape);
	InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ADBPlayerController::OpenLoot);
	InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ADBPlayerController::OpenSkills);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ADBPlayerController::OpenJournal);
}

ADBMonster* ADBPlayerController::MonsterUnderCursor() const
{
	const ADBGameMode* Mode = Game();
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	ADBMonster* Best = nullptr;
	float BestDistance = 0.f;
	for (ADBMonster* Monster : Mode->Monsters)
	{
		if (!Monster->Alive() || FVector::Dist2D(Monster->GetActorLocation(), Mode->Hero->GetActorLocation()) > 2500.f) continue;
		FVector2D Middle, Edge;
		if (!ProjectWorldLocationToScreen(Monster->Chest(), Middle)) continue;
		const FVector Side = FRotator(0.f, Mode->Hero->CameraYaw, 0.f).RotateVector(FVector(0.f, 130.f, 0.f));
		if (!ProjectWorldLocationToScreen(Monster->Chest() + Side, Edge)) continue;
		// Anywhere on the body counts, plus 40 pixels at 1080p.
		const float Reach = FVector2D::Distance(Middle, Edge) + 40.f * Height / 1080.f;
		const float Distance = FVector2D::Distance(Middle, Mouse);
		if (Distance < Reach && (!Best || Distance < BestDistance)) { Best = Monster; BestDistance = Distance; }
	}
	return Best;
}

void ADBPlayerController::LeftPressed()
{
	bLeftDown = true;
	bClickUsed = false;
	LeftSince = GetWorld()->GetRealTimeSeconds();
	ADBGameMode* Mode = Game();
	if (!Mode || !Mode->Hero) return;
	if (Hud() && Hud()->Click(Mouse)) { bClickUsed = true; return; }

	if (ADBMonster* Monster = MonsterUnderCursor())
	{
		const bool bFinish = Monster->Rules.State == MonsterState::Broken && Mode->Hero->GetTarget() == Monster;
		Mode->Hero->Engage(Monster);
#if !UE_BUILD_SHIPPING
		// Capture the selection before damage can clear a dying target.
		if (TestMouse.X >= 0.f)
			UE_LOG(LogTemp, Display, TEXT("DBSelection: %s"), *Monster->Title());
#endif
		// Frontier selection alone must never start a chase.
		const auto& Swing=GetMove(Mode->Hero->Rules.Resolve(Action::Light));
		const float Reach=bFinish ? 320.f : Swing.Range*100.f+40.f+(Mode->World->bFrontier ? 0.f : Swing.Startup*330.f/TicksPerSecond);
		if(FVector::DistSquared2D(Mode->Hero->GetActorLocation(),Monster->GetActorLocation())<=Reach*Reach)
			Mode->Hero->Rules.Press(bFinish ? Action::Finisher : Action::Light);
	}
	else
	{
		Mode->Hero->Disengage();
		// Animals are not selected like monsters. A click on one within
		// reach is simply a swing in the direction of the view.
		if (!Mode->World->bFrontier) return;
		int32 Width = 0, Height = 0;
		GetViewportSize(Width, Height);
		const auto& Swing=GetMove(Mode->Hero->Rules.Resolve(Action::Light));
		for (const FVector& Animal : Mode->World->Quarry(Mode->Hero->GetActorLocation(),Swing.Range*100.f+90.f))
		{
			FVector2D At;
			if (!ProjectWorldLocationToScreen(Animal,At) || FVector2D::Distance(At,Mouse) > 190.f*Height/1080.f) continue;
			Mode->Hero->Rules.Press(Action::Light);
			break;
		}
	}
}

void ADBPlayerController::ReleaseRing()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	if (!Hud() || !Hud()->RingOpen()) return;
	const Action Chosen = Hud()->CloseRing(Mouse);
	if (Chosen != Action::None) Game()->Hero->Rules.Press(Chosen);
}

void ADBPlayerController::LeftReleased() { bLeftDown = false; ReleaseRing(); }

void ADBPlayerController::RightPressed()
{
	bRightDown = true;
	ADBGameMode* Mode = Game();
	if (!Mode || !Mode->Hero || !(Mode->InFight() || Mode->Hero->Rules.Engaged)) return;
	// One button defends: it dodges what cannot be warded and wards everything else.
	const bool bDodge = Mode->RedGlintNear();
	Mode->Hero->Rules.WardHeld = !bDodge;
	Mode->Hero->Rules.Press(bDodge ? Action::Dodge : Action::Ward);
}

void ADBPlayerController::RightReleased()
{
	bRightDown = false;
	if (Game() && Game()->Hero) Game()->Hero->Rules.WardHeld = false;
}

void ADBPlayerController::Escape()
{
	if (Hud() && Hud()->CloseTop()) return;
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ADBPlayerController::OpenLoot() { if (Hud()) Hud()->ToggleTab(1); }
void ADBPlayerController::OpenSkills() { if (Hud()) Hud()->ToggleTab(0); }
void ADBPlayerController::OpenJournal() { if (Hud()) Hud()->ToggleTab(4); }

void ADBPlayerController::PlayerTick(float DeltaSeconds)
{
	// Input bindings run inside Super. Resolve both HUD and monster hits
	// against this frame's cursor, including fast movement between clicks.
	float X = 0.f, Y = 0.f;
	bool bMouse = GetMousePosition(X, Y);
	if (!bShowMouseCursor)
	{
		int32 W, H;
		GetViewportSize(W, H);
		X = W * .5f;
		Y = H * .5f;
		bMouse = true;
	}
#if !UE_BUILD_SHIPPING
	if (TestMouse.X >= 0.f) { X = TestMouse.X; Y = TestMouse.Y; bMouse = true; }
#endif
	if (bMouse) { LastMouse = Mouse; Mouse = FVector2D(X, Y); }
	else LastMouse = Mouse;

	Super::PlayerTick(DeltaSeconds);
	ADBGameMode* Mode = Game();
	if (!Mode || !Mode->Hero) return;
	ADBHero* Hero = Mode->Hero;
	if (Mode->World->bFrontier)
	{
		if (Hud())
		{
			const FKey Keys[]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
			const int Pages[]={5,0,1,4,6};
			for (int I=0;I<5;++I) if (WasInputKeyJustPressed(Keys[I])) Hud()->ToggleTab(Pages[I]);
			if (WasInputKeyJustPressed(EKeys::Tab)) Hud()->bMagic = !Hud()->bMagic;
			const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::SpaceBar};
			for (int I=0;I<UE_ARRAY_COUNT(Numbers);++I) if (WasInputKeyJustPressed(Numbers[I])) Hud()->UseSlot(Mode,I);
		}
		const float Wheel = (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
		// The open world map takes the wheel. Everywhere else it moves the camera.
		if (Wheel != 0.f && Hud() && Hud()->MapOpen()) Hud()->ZoomMap(Wheel);
		else if (Wheel != 0.f) Hero->ViewDistance=FMath::Clamp(Hero->ViewDistance-58.f*Wheel,130.f,710.f);
		if (WasInputKeyJustPressed(EKeys::C)) Hero->ViewDistance=420.f;
	}
	if (WasInputKeyJustPressed(EKeys::V) && Hud()) Hud()->bScenicView=!Hud()->bScenicView;
	if (WasInputKeyJustPressed(EKeys::T) && Mode->World->bFrontier) Hero->ChangeAppearance();
	if (WasInputKeyJustPressed(EKeys::G) && Mode->World->bFrontier) Mode->VisitVendor();
	if (WasInputKeyJustPressed(EKeys::F) && Mode->World->bFrontier) Mode->Forge();
	if (WasInputKeyJustPressed(EKeys::J)) Mode->Hunt();
	if (WasInputKeyJustPressed(EKeys::H)) Mode->Travel(0);
	if (WasInputKeyJustPressed(EKeys::BackSpace) && Mode->World->bFrontier && !Mode->InFight())
	{
		// Back out to the local arrival point without resetting the encounter.
		int32 Closest=0;
		double Best=DBL_MAX;
		for (int32 I=0; I<Mode->World->Stops.Num(); ++I)
		{
			const double Distance=FVector::DistSquared2D(Mode->Hero->GetActorLocation(),Mode->World->Stops[I].Position);
			if (Distance<Best) { Closest=I; Best=Distance; }
		}
		Mode->Travel(Closest);
	}
	const bool bUseWasd = !Mode->World->bFrontier || (Hud() && Hud()->bWasd);
	if (WasInputKeyJustPressed(EKeys::B) && Mode->World->bFrontier) Mode->Rest();
	if (WasInputKeyJustPressed(EKeys::Q)) Mode->UseSupply(0);
	if (WasInputKeyJustPressed(bUseWasd ? EKeys::Z : EKeys::W)) Mode->UseSupply(1);
	// Keep X as an alternate without spending two tonics on simultaneous presses.
	if (WasInputKeyJustPressed(EKeys::E) || (bUseWasd && WasInputKeyJustPressed(EKeys::X))) Mode->UseSupply(2);
	if (WasInputKeyJustPressed(EKeys::R)) Mode->UseSupply(3);
	if (WasInputKeyJustPressed(EKeys::Nine)) Hero->SelectElement(static_cast<EDBElement>((int32(Hero->Element)+1)%5));

	auto Down = [this](const FKey& Key) { return IsInputKeyDown(Key) ? 1.f : 0.f; };
	const UGameViewportClient* View = GetWorld()->GetGameViewport();
	const bool Focus = bScriptedInput || (View && View->Viewport && View->Viewport->HasFocus());
	if (!Focus && ArrowInput) ArrowInput->State.Clear();
	auto Arrow = [&](int I, const FKey& Key) {
		const bool ViewportDown = IsInputKeyDown(Key);
#if !UE_BUILD_SHIPPING
		if (ArrowInput && ArrowInput->LastViewport[I] != ViewportDown)
		{
			ArrowInput->LastViewport[I] = ViewportDown;
			UE_LOG(LogTemp, Display, TEXT("Arrow viewport %d %s"), I, ViewportDown ? TEXT("pressed") : TEXT("released"));
		}
#endif
		if (Focus && ArrowInput && WasInputKeyJustReleased(Key) && !ViewportDown && ArrowInput->State.Held(I,false))
			ArrowInput->State.Raw(I,false);
		return Focus && (ArrowInput ? ArrowInput->State.Held(I, ViewportDown) : ViewportDown);
	};
	const bool Up = Arrow(0,EKeys::Up), Back = Arrow(1,EKeys::Down);
	const bool Left = Arrow(2,EKeys::Left), Right = Arrow(3,EKeys::Right);
	const bool Arrows = Up || Back || Left || Right;
	// Arrow steering takes priority over the optional WASD layout.
	FVector Input(int(Up)-int(Back), int(Right)-int(Left), 0.f);
	if (Focus && !Arrows && bUseWasd)
		Input = FVector(Down(EKeys::W)-Down(EKeys::S), Down(EKeys::D)-Down(EKeys::A), 0.f);
	if (Hud() && Hud()->MapOpen())
	{
		// The hero stands still while the arrows move the map.
		Hud()->PanMap(FVector2D(Input.Y, -Input.X), DeltaSeconds);
		Input = FVector::ZeroVector;
	}
	Hero->Steer = FRotator(0.f, Hero->CameraYaw, 0.f).RotateVector(Input.GetClampedToMaxSize(1.f));
	Hero->bTravelSprint = Mode->World->bFrontier && !Input.IsNearlyZero() &&
		(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));

	const bool bFighting = Mode->InFight() || Hero->Rules.Engaged;
	const FVector2D Moved = Mouse - LastMouse;
	bool SimulateFocus = false;
#if !UE_BUILD_SHIPPING
	SimulateFocus = bScriptedInput && bTestOrbit;
#endif
	if (Mode->World->bFrontier && (!bScriptedInput || SimulateFocus))
	{
		UGameViewportClient* Client = GetWorld()->GetGameViewport();
		const bool Focused = SimulateFocus || (Client && Client->Viewport && Client->Viewport->HasFocus());
		const bool Pointer = IsInputKeyDown(EKeys::LeftAlt) || (Hud() && Hud()->NeedsPointer());
		if (Focused && Pointer != bool(bShowMouseCursor))
		{
			bShowMouseCursor = Pointer;
			if (!SimulateFocus) ApplyMouseMode();
		}
		else if (Focused && !Pointer && PlayerInput)
		{
			// Raw relative travel is already accumulated for this frame. UE reports positive Y upward.
			const float DX = PlayerInput->GetRawKeyValue(EKeys::MouseX);
			const float DY = PlayerInput->GetRawKeyValue(EKeys::MouseY);
			if (DX != 0.f || DY != 0.f) Hero->TurnCamera(DX * .18f, DY * .15f);
		}
	}
	else if (bRightDown && !bFighting) Hero->TurnCamera(Moved.X * 0.22f, -Moved.Y * 0.16f);
	else if (!bFighting && Input.Y != 0.f) Hero->TurnCamera(Input.Y * 45.f * DeltaSeconds, 0.f); // the view follows a turn, so the mouse is optional

	// The centre reticle is a direction. Projecting it onto the floor
	// behind the hero at steep pitch used to reverse untargeted attacks.
	const FVector Here = Hero->GetActorLocation();
	const FVector Forward = FRotator(0.f, Hero->CameraYaw, 0.f).Vector();
	Hero->AimPoint = Here + Forward * 1000.f;
	if (bShowMouseCursor)
	{
		int32 Width = 0, Height = 0;
		GetViewportSize(Width, Height);
		FVector Origin, Direction;
		if (Mouse.Y < Height * .88f && DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, Origin, Direction))
		{
			Hero->AimPoint = Direction.Z < -.01
				? Origin + Direction * ((Here.Z - Origin.Z) / Direction.Z)
				: Here + Direction.GetSafeNormal2D() * 1000.;
		}
	}

	// Holding the left button opens the skill ring and slows the world for up to a second.
	const double Held = GetWorld()->GetRealTimeSeconds() - LeftSince;
	if (bLeftDown && !bClickUsed && Hud())
	{
		if (!Hud()->RingOpen() && Held > 0.2)
		{
			Hud()->OpenRing(Mouse);
			UGameplayStatics::SetGlobalTimeDilation(this, 0.4f);
		}
		else if (Hud()->RingOpen() && Held > 1.2) { bClickUsed = true; ReleaseRing(); }
	}
}

void ADBPlayerController::ApplyMouseMode(bool bCenter)
{
	if (bShowMouseCursor)
	{
		FInputModeGameAndUI UI;
		UI.SetHideCursorDuringCapture(false);
		UI.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
		SetInputMode(UI);
		if (bCenter) SetMouseLocation(FMath::RoundToInt(Mouse.X), FMath::RoundToInt(Mouse.Y));
	}
	else
	{
		FInputModeGameOnly Look;
		Look.SetConsumeCaptureMouseDown(true);
		SetInputMode(Look);
	}
}
