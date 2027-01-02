#include "ScrapController.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapPad.h"
#include "ScrapPlayer.h"
#include "ScrapSave.h"
#include "SScrapRoot.h"

AScrapPlayer* AScrapController::GetScrapPlayer() const { return Cast<AScrapPlayer>(GetPawn()); }

void AScrapController::SetupInputComponent()
{
	Super::SetupInputComponent();
	Mapping = NewObject<UInputMappingContext>(this);

	auto NewAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		Actions.Add(A);
		return A;
	};
	UInputAction* MoveAction = NewAction(TEXT("Move"), EInputActionValueType::Axis2D);
	UInputAction* LookAction = NewAction(TEXT("Look"), EInputActionValueType::Axis2D);
	UInputAction* StickAction = NewAction(TEXT("LookStick"), EInputActionValueType::Axis2D);
	UInputAction* AutoAction = NewAction(TEXT("ToggleAutoFire"), EInputActionValueType::Boolean);
	UInputAction* FireAction = NewAction(TEXT("Fire"), EInputActionValueType::Boolean);
	UInputAction* JumpAction = NewAction(TEXT("Jump"), EInputActionValueType::Boolean);
	UInputAction* SpecialAction = NewAction(TEXT("UseSpecial"), EInputActionValueType::Boolean);
	UInputAction* SpeedAction = NewAction(TEXT("GameSpeed"), EInputActionValueType::Boolean);
	UInputAction* PauseAction = NewAction(TEXT("Pause"), EInputActionValueType::Boolean);

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AScrapController::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AScrapController::OnLook);
	Input->BindAction(StickAction, ETriggerEvent::Triggered, this, &AScrapController::OnLookStick);
	Input->BindAction(AutoAction, ETriggerEvent::Started, this, &AScrapController::OnToggleAutoFire);
	Input->BindAction(FireAction, ETriggerEvent::Triggered, this, &AScrapController::OnFire);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &AScrapController::OnFire);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AScrapController::OnJumpPressed);
	Input->BindAction(SpecialAction, ETriggerEvent::Started, this, &AScrapController::OnUseSpecial);
	Input->BindAction(SpeedAction, ETriggerEvent::Started, this, &AScrapController::OnGameSpeed);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AScrapController::OnPausePressed);

	if (UEnhancedInputLocalPlayerSubsystem* S = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		S->AddMappingContext(Mapping, 0);
	}
	ApplyKeys();
}

void AScrapController::ApplyKeys()
{
	if (!Mapping) return;
	Mapping->UnmapAll();
	auto Find = [this](const TCHAR* Name)
	{
		for (UInputAction* A : Actions)
			if (A->GetName() == Name) return A;
		return static_cast<UInputAction*>(nullptr);
	};
	UInputAction* const MoveAction = Find(TEXT("Move"));
	Mapping->MapKey(Find(TEXT("Look")), EKeys::Mouse2D);
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping));
	Mapping->MapKey(Find(TEXT("LookStick")), EKeys::Gamepad_Right2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping));

	for (int32 Slot = 0; Slot < ScrapKeys::NumSlots; ++Slot)
	{
		auto Direction = [&](FName Id, bool bVertical, bool bNegative)
		{
			const FKey Key = ScrapKeys::Get(Id, Slot);
			if (!Key.IsValid()) return;
			FEnhancedActionKeyMapping& M = Mapping->MapKey(MoveAction, Key);
			if (bVertical) M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping));
			if (bNegative) M.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		};
		Direction("MoveUp", true, false);
		Direction("MoveDown", true, true);
		Direction("MoveRight", false, false);
		Direction("MoveLeft", false, true);
		auto Button = [&](FName Id, const TCHAR* Action)
		{
			if (const FKey Key = ScrapKeys::Get(Id, Slot); Key.IsValid()) Mapping->MapKey(Find(Action), Key);
		};
		Button("Fire", TEXT("Fire"));
		Button("Jump", TEXT("Jump"));
		Button("Special", TEXT("UseSpecial"));
		Button("AutoFire", TEXT("ToggleAutoFire"));
		Button("GameSpeed", TEXT("GameSpeed"));
		Button("Pause", TEXT("Pause"));
	}
	if (UEnhancedInputLocalPlayerSubsystem* S = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		S->RequestRebuildControlMappings();
}

void AScrapController::BeginPlay()
{
	Super::BeginPlay();
	ScrapPad::Start();
	ApplySettings();
	if (AScrapPlayer* P = GetScrapPlayer()) P->SetFirstPerson(UScrapSave::Get().bStartFirstPerson);
	if (GetWorld()->GetGameViewport())
	{
		SAssignNew(Root, SScrapRoot).Controller(this);
		GetWorld()->GetGameViewport()->AddViewportWidgetContent(Root.ToSharedRef(), 10);
	}
	OnPhaseChanged();
}

void AScrapController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Root && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Root.ToSharedRef());
	Root.Reset();
	Super::EndPlay(Reason);
}

void AScrapController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateRenderScale();
}

void AScrapController::ApplySettings()
{
	LastViewHeight = 0; // forces the render scale to be worked out again
	if (const AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>(); Game && Game->GetAudio()) Game->GetAudio()->ApplyVolume();
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	int32 AskedWidth = 0;
	// Tests ask for a size on the command line; leave that alone.
	if (!Settings || GIsEditor || FParse::Value(FCommandLine::Get(), TEXT("ResX="), AskedWidth)) return;
	const FIntPoint Desktop = Settings->GetDesktopResolution();
	const bool bFull = UScrapSave::Get().bFullscreen;
	Settings->SetFullscreenMode(bFull ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	Settings->SetScreenResolution(bFull ? Desktop : FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4));
	Settings->ApplyResolutionSettings(false);
}

/** Draw at a fixed height and scale up, so a large screen does not swamp a small graphics chip. */
void AScrapController::UpdateRenderScale()
{
	int32 X = 0, Y = 0;
	GetViewportSize(X, Y);
	if (Y <= 0 || Y == LastViewHeight) return;
	LastViewHeight = Y;
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
	{
		Var->Set(FMath::Clamp(100.f * UScrapSave::Get().RenderHeight / Y, 25.f, 100.f), ECVF_SetByGameOverride);
	}
}

bool AScrapController::CanAct() const
{
	const AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	return Game && !bPauseMenu && GetScrapPlayer() && (Game->GetPhase() == EScrapPhase::Combat || Game->GetPhase() == EScrapPhase::RoundClear);
}

bool AScrapController::CanPlay() const { return CanAct() && !GetWorld()->GetAuthGameMode<AScrapGameMode>()->IsWatching(); }

void AScrapController::OnMove(const FInputActionValue& Value)
{
	if (CanPlay()) GetScrapPlayer()->Move(Value.Get<FVector2D>());
}
void AScrapController::OnLook(const FInputActionValue& Value)
{
	if (CanPlay()) GetScrapPlayer()->Look(Value.Get<FVector2D>());
}
void AScrapController::OnLookStick(const FInputActionValue& Value)
{
	if (CanPlay()) GetScrapPlayer()->LookStick(Value.Get<FVector2D>());
}

void AScrapController::OnToggleAutoFire()
{
	if (!CanPlay() || !GetScrapPlayer()->IsFirstPerson()) return; // from above, guns always fire themselves
	UScrapSave& Save = UScrapSave::Get();
	Save.bAutoFire = !Save.bAutoFire;
	Save.Store();
	AScrapAudio::Play(this, "Lock", nullptr, 1.f, Save.bAutoFire ? 1.2f : 0.8f);
}

bool AScrapController::InputKey(const FInputKeyEventArgs& Params)
{
	// A resting stick still sends tiny movements.
	if (!Params.Key.IsAnalog() || FMath::Abs(Params.AmountDepressed) > 0.35f) SetUsingPad(Params.Key.IsGamepadKey());
	if (AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>(); Game && Game->IsWatching() && CanAct() && Params.Event == IE_Pressed &&
		(Params.Key == EKeys::F || Params.Key == EKeys::Gamepad_FaceButton_Top))
		Game->CycleWatchSpeed();
	return Super::InputKey(Params);
}

void AScrapController::SetUsingPad(bool bPad)
{
	if (bUsingPad == bPad) return;
	bUsingPad = bPad;
	if (Root && !CanAct()) Root->Rebuild(); // button hints change
}

void AScrapController::OnFire(const FInputActionValue& Value)
{
	if (AScrapPlayer* P = GetScrapPlayer()) P->SetFireHeld(CanPlay() && Value.Get<bool>());
}
void AScrapController::OnJumpPressed()
{
	if (CanPlay()) GetScrapPlayer()->Jump();
}
void AScrapController::OnUseSpecial()
{
	if (CanPlay()) GetWorld()->GetAuthGameMode<AScrapGameMode>()->UseSpecial();
}
void AScrapController::OnGameSpeed()
{
	if (CanPlay()) GetWorld()->GetAuthGameMode<AScrapGameMode>()->CycleWatchSpeed();
}
void AScrapController::OnPausePressed()
{
	if (CanAct()) SetPauseMenu(true);
}

void AScrapController::SetPauseMenu(bool bOpen)
{
	if (bPauseMenu == bOpen) return;
	bPauseMenu = bOpen;
	if (AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>()) Game->Journal.Note(bOpen ? TEXT("pause") : TEXT("resume"));
	// Level ups and mystery boxes stop the world by themselves.
	const EScrapPhase Phase = GetWorld()->GetAuthGameMode<AScrapGameMode>()->GetPhase();
	SetPause(bOpen || Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot || Phase == EScrapPhase::Special);
	AScrapAudio::Play(this, "Click", nullptr, 1.f, bOpen ? 0.8f : 1.1f);
	UpdateInputMode();
	if (Root) Root->Rebuild();
}

void AScrapController::OnPhaseChanged()
{
	bPauseMenu = false;
	// Picking a level up stops the world, which matters when it happens in the middle of a fight.
	const AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	const bool bStop =
		Game && (Game->GetPhase() == EScrapPhase::LevelUp || Game->GetPhase() == EScrapPhase::Loot || Game->GetPhase() == EScrapPhase::Special);
	if (IsPaused() != bStop) SetPause(bStop);
	UpdateInputMode();
	if (Root) Root->Rebuild();
}

void AScrapController::UpdateInputMode()
{
	FlushPressedKeys();
	if (AScrapPlayer* P = GetScrapPlayer()) P->SetFireHeld(false);
	if (CanAct())
	{
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		if (Root) Mode.SetWidgetToFocus(Root);
		SetInputMode(Mode);
	}
}

void AScrapController::QuitGame() { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }
