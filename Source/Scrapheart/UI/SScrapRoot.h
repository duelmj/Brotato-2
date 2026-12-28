#pragma once

#include "ScrapTypes.h"
#include "Widgets/SCompoundWidget.h"

class AScrapController;
class AScrapGameMode;
class SBox;

/** A screen opened on top of the main menu or the pause menu. */
enum class EScrapPage : uint8 { None, Characters, Settings, HowToPlay };

/** The whole interface: the HUD, plus whichever full screen the current phase needs. */
class SScrapRoot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScrapRoot) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AScrapController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	void Rebuild();
	void OpenPage(EScrapPage NewPage);
	void ClosePage() { OpenPage(EScrapPage::None); }
	EScrapPage GetPage() const { return Page; }

	/** Finds a button on the current screen by its label, so tests can click it. */
	TSharedPtr<SWidget> FindButton(const FString& Label) const;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	AScrapGameMode* GetGame() const;
	TSharedRef<SWidget> BuildMainMenu();
	TSharedRef<SWidget> BuildCharacters();
	TSharedRef<SWidget> BuildSettings();
	TSharedRef<SWidget> BuildHowToPlay();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildCard(int32 Index);
	TSharedRef<SWidget> BuildStats(bool bTwoColumns) const;
	TSharedRef<SWidget> BuildGuns();
	TSharedRef<SWidget> BuildItems() const;
	TSharedRef<SWidget> BuildEnd(bool bWon);
	TSharedRef<SWidget> MakeButton(const FString& Label, bool bPrimary, TFunction<void()> Action, bool bEnabled = true, int32 FontSize = 20, float Width = 320.f, const FString& TestName = FString()) const;
	TSharedRef<SWidget> Dim(TSharedRef<SWidget> Content, float Opacity) const;

	void Buy(int32 Index);
	void Reroll();
	void CombineFirst();
	void PickCharacter(int32 Offset);

	TWeakObjectPtr<AScrapController> Controller;
	TSharedPtr<SBox> Screen;
	EScrapPage Page = EScrapPage::None;
	FName Picked;
	FString Notice;
	mutable TMap<FString, TWeakPtr<SWidget>> Buttons;
};
