#pragma once

#include "ScrapTypes.h"
#include "Widgets/SCompoundWidget.h"

class AScrapController;
class AScrapGameMode;
class SBox;

/** The whole interface: the HUD, plus whichever full screen the current phase needs. */
class SScrapRoot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScrapRoot) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AScrapController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	void Rebuild();

	/** The most recently built highlighted button, so tests can click it. */
	TSharedPtr<SWidget> GetPrimaryButton() const { return LastPrimaryButton.Pin(); }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	AScrapGameMode* GetGame() const;
	TSharedRef<SWidget> BuildMainMenu();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildCard(int32 Index);
	TSharedRef<SWidget> BuildStats() const;
	TSharedRef<SWidget> BuildEnd(bool bWon);
	TSharedRef<SWidget> MakeButton(const FString& Label, bool bPrimary, TFunction<void()> Action, bool bEnabled = true, int32 FontSize = 20, float Width = 320.f) const;
	TSharedRef<SWidget> Dim(TSharedRef<SWidget> Content, float Opacity) const;

	void Buy(int32 Index);
	void Reroll();

	TWeakObjectPtr<AScrapController> Controller;
	TSharedPtr<SBox> Screen;
	FString Notice;
	mutable TWeakPtr<SWidget> LastPrimaryButton;
};
