#pragma once

#include "GameFramework/PlayerController.h"
#include "ScrapController.generated.h"

class AScrapPlayer;
class SScrapRoot;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** Turns keys into actions and owns the on-screen interface. */
UCLASS()
class SCRAPHEART_API AScrapController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	void OnPhaseChanged();
	void SetPauseMenu(bool bOpen);
	bool IsPauseMenuOpen() const { return bPauseMenu; }
	void QuitGame();
	/** Whether hints should show controller buttons. Follows whatever was touched last. */
	bool IsUsingPad() const { return bUsingPad; }
	void SetUsingPad(bool bPad);
	void ApplySettings();
	/** True during a fight, when no menu is open. */
	bool CanAct() const;
	/** Uses the current key choices. */
	void ApplyKeys();
	TSharedPtr<SScrapRoot> GetInterface() const { return Root; }

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnToggleAutoFire();
	void OnFire(const FInputActionValue& Value);
	void OnJumpPressed();
	void OnUseSpecial();
	void OnGameSpeed();
	void OnPausePressed();
	void UpdateInputMode();
	void UpdateRenderScale();
	/** False while a bot plays. */
	bool CanPlay() const;
	AScrapPlayer* GetScrapPlayer() const;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
	TSharedPtr<SScrapRoot> Root;
	bool bPauseMenu = false;
	bool bUsingPad = false;
	int32 LastViewHeight = 0;
};
