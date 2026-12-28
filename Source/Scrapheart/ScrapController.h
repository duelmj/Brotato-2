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

	void OnPhaseChanged();
	void SetPauseMenu(bool bOpen);
	bool IsPauseMenuOpen() const { return bPauseMenu; }
	void QuitGame();
	void ApplySettings();
	TSharedPtr<SScrapRoot> GetInterface() const { return Root; }

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnFire(const FInputActionValue& Value);
	void OnJumpPressed();
	void OnToggleView();
	void OnPausePressed();
	void UpdateInputMode();
	void UpdateRenderScale();
	bool CanAct() const;
	AScrapPlayer* GetScrapPlayer() const;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
	TSharedPtr<SScrapRoot> Root;
	bool bPauseMenu = false;
	int32 LastViewHeight = 0;
};
