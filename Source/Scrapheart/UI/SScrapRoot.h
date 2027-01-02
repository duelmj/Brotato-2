#pragma once

#include "ScrapTypes.h"
#include "UI/ScrapStyle.h"
#include "Widgets/SCompoundWidget.h"

class AScrapController;
class AScrapGameMode;
class SBox;
class SScrollBox;

/** A screen opened on top of the main menu or the pause menu. */
enum class EScrapPage : uint8 { None, Characters, Settings, HowToPlay, Cheats, Help, CheatWarning, Give, Achievements, Keys, ContinueWarning, Maps, Items };

/** The whole interface: the HUD, plus whichever full screen the current phase needs. */
class SScrapRoot : public SCompoundWidget
{
public:
	bool IsRowVisible(const FString& Name) const;
	/** All stats are in sight without scrolling. */
	bool AreStatsWhole() const { return StatList && StatList->GetScrollOffsetOfEnd() < 1.f; }
	SLATE_BEGIN_ARGS(SScrapRoot) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AScrapController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	void Rebuild();
	void OpenPage(EScrapPage NewPage);
	/** Shows a line of text at the top of the shop. */
	void ShowNotice(const FString& Text);
	int32 GetHelpTab() const { return HelpTab; }
	int32 GetGuidePage() const { return GuideTab; }
	float GetScroll() const;
	/** How far down the items list in the shop is. */
	float GetItemScroll() const;
	void SetItemScroll(float To);
	/** Test helper: text on this screen that is cut off, sticks out of its box, is shrunk a lot or lies over something else. */
	TArray<FString> FindMisfits() const;
	/** Test helper: where every text, picture and button is right now. Called again a frame later, what differs is shaking. */
	void FindSpots(TMap<const SWidget*, TPair<FString, FSlateRect>>& Out) const;
	float GetStatScroll() const;
	/** For the bot: where the popup is, and how often a screen was made. */
	FVector2D GetTipAt() const { return TipAt; }
	int32 GetBuilds() const { return Builds; }
	/** False until the newest screen has been on the screen once. */
	bool IsDrawn() const;
	/** The stat being explained, such as Stat Luck. */
	const FString& GetTip() const { return TipFor; }
	/** For tests: the whole popup is on the screen and does not cover the item in a mystery box. */
	bool IsTipInSight() const;
	void ClosePage() { bGoingBack = true; OpenPage(Page == EScrapPage::Give ? EScrapPage::Cheats : Page == EScrapPage::Keys ? EScrapPage::Settings : Page == EScrapPage::Characters ? EScrapPage::Maps : EScrapPage::None); bGoingBack = false; }
	EScrapPage GetPage() const { return Page; }
	static FString PictureOfItem(const FScrapItemDef& Item);
	void SetRarity(int32 Tier);
	void ScrollHelp(float By);

	/** Finds a button on the current screen by its label, so tests can click it. */
	TSharedPtr<SWidget> FindButton(const FString& Label) const;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event) override;
	virtual void Tick(const FGeometry& Geometry, const double Time, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	/** The button a controller would press. */
	const FString& GetSelected() const { return Selected; }
	/** For tests: puts the controller on this button. */
	void SelectForTest(const FString& Name) { Selected = Name; }
	FName GetChosen() const { return Chosen; }

private:
	AScrapGameMode* GetGame() const;
	TSharedRef<SWidget> BuildMainMenu();
	TSharedRef<SWidget> BuildCharacters();
	/** One big card for each map. */
	TSharedRef<SWidget> BuildMaps();
	void SetMap(int32 Index);
	/** Buttons to choose which map a list is about. */
	TSharedRef<SWidget> MapTabs(int32& Index, const TCHAR* TestPrefix);
	TSharedRef<SWidget> BuildSettings();
	TSharedRef<SWidget> BuildHowToPlay();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildCheats();
	TSharedRef<SWidget> BuildCheatWarning();
	/** Says that going on after losing no longer counts, before it happens. */
	TSharedRef<SWidget> BuildContinueWarning();
	void AskContinue();
	/** Also the Give items cheat, which is the same list with a button on each card. */
	TSharedRef<SWidget> BuildHelp();
	TSharedRef<SWidget> BuildHelpCards(FString& Note);
	void SearchGive(const FString& Text);
	void Give(const FScrapOffer& Offer, const FString& Name);
	void SetGiveTier(int32 Tier);
	bool OnGivePadKey(const FKey& Key, bool bRepeat);
	/** Goes to the next or previous kind of thing on the Help page. */
	void TurnHelpTab(int32 By);
	void SetStartView(bool bFirstPerson);
	void SetMode(EScrapMode Mode);
	/** Counted from 0. */
	void SetDifficulty(int32 Index);
	/** The Achievements page has four tabs: achievements, win badges, records and lifetime stats. */
	TSharedRef<SWidget> BuildAchievements();
	TSharedRef<SWidget> BuildAwards();
	TSharedRef<SWidget> BuildBadges();
	TSharedRef<SWidget> BuildRecords();
	TSharedRef<SWidget> BuildLifetime();
	TSharedRef<SWidget> BuildToast();
	void OpenAwards(int32 Tab);
	void TurnAwardTab(int32 By);
	TSharedRef<SWidget> BuildKeys();
	/** Takes the next key for the button being changed. */
	void CaptureKey(const FKey& Key);
	TSharedRef<SWidget> BuildLevelUp();
	TSharedRef<SWidget> BuildSpecialPick();
	void PickSpecial(int32 Index);
	TArray<FName> SpecialsShown;
	TSharedRef<SWidget> BuildLoot();
	TSharedRef<SWidget> MakeLock(int32 Index, bool bLocked);
	static constexpr float CardWide = 272.f, CardTall = 400.f;
	void TakeLoot(bool bKeep);
	void PickLevelUp(int32 Index);
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildCard(int32 Index);
	/** Every stat in a list that scrolls. Pointing at one, or going to it with a controller, explains it. */
	/** In one column it scrolls. In more, all stats show at once. */
	TSharedRef<SWidget> BuildStats(float Wide, float Tall, int32 Columns = 1);
	bool bStatGrid = false;
	/** Shows what the stat under the mouse or the selection does, next to the list. */
	void UpdateTip(const FGeometry& Geometry);
	/** The weapons you hold in the shop, by the name their popup goes by. */
	TMap<FString, TWeakPtr<SWidget>> GunCards;
	TSharedRef<SWidget> GunTip(const FString& Name) const;
	static bool IsStatRow(const FString& Name) { return Name.StartsWith(TEXT("Stat ")); }
	/** Lists scroll, so a row can be out of sight. */
	TSharedPtr<SScrollBox> StatList;
	TSharedPtr<SBox> Tip;
	FString TipFor;
	FVector2D TipAt = FVector2D::ZeroVector;
	TWeakPtr<SWidget> LootCard; // the item in a mystery box
	int32 TipWait = 0; // frames until the popup looks at a new screen
	int32 Builds = 0; // how often a screen was made
	TSharedRef<SWidget> BuildGuns();
	TSharedRef<SWidget> BuildItems();
	TSharedRef<SWidget> BuildShopItems();
	/** Every item you own on a card, opened from the shop. */
	TSharedRef<SWidget> BuildOwned();
	TSharedRef<SWidget> BuildEnd(bool bWon);
	TSharedRef<SWidget> BuildHaul(float Wide, float Tall);
	TSharedRef<SWidget> MakeButton(const FString& Label, bool bPrimary, TFunction<void()> Action, bool bEnabled = true, int32 FontSize = 20, float Width = 320.f, const FString& TestName = FString(), TSharedPtr<SWidget> Icon = nullptr) const;
	TSharedRef<SWidget> Dim(TSharedRef<SWidget> Content, float Opacity) const;
	TSharedRef<SWidget> Frame(const FString& Title, TSharedRef<SWidget> Top, TSharedRef<SWidget> Body, const FString& Note, TSharedRef<SWidget> Bottom, float Opacity, const FLinearColor& Color = ScrapStyle::Orange) const;

	void Buy(int32 Index);
	void Reroll();
	void RerollLevelUp();
	/** Y, or A on the button itself, has to be held this long, so nobody rerolls by accident. Recycling a mystery box too, and selling, with the mouse as well. The button fills up meanwhile. */
	static double HoldTime(const FString& Name) { return Name == TEXT("Reroll") ? 0.1 : 0.3; } // selling and recycling cannot be undone, so they take longer
	void HoldReroll(const FString& Name, const FKey& Key);
	static bool IsSell(const FString& Name) { return Name.StartsWith(TEXT("Sell ")); }
	void HoldSell(const FString& Name, const FKey& Key);
	void TickHold();
	FString HoldName; // the button being held, or nothing
	FKey HoldKey;
	double HoldFrom = 0.0;
	/** Locks or unlocks the card the controller is on. */
	void LockSelected();
	void ToggleLock(int32 Index);
	void CombineFirst();
	void PickCharacter(int32 Offset);
	void ChooseCharacter(FName Id);
	/** Does nothing until a clanker is chosen. */
	void StartChosen();
	/** From the last screen: after a win back to choosing a clanker, after a loss the same run again. */
	void RunAgain();
	/** True when the key was a controller button and has been dealt with. */
	bool OnPadKey(const FKey& Key, bool bRepeat);
	void MoveSelection(const FVector2D& Way, bool bWrap);
	void SwitchPad(bool bPad);
	void TickSticks(float Dt);
	FVector2D LeftStick = FVector2D::ZeroVector;
	float RightStickY = 0.f;
	FKey StickWay; // the way the left stick is held
	double StickAgainAt = 0.0, PressedAt = 0.0;
	bool bStickWait = false;
	float ScrollGoal = -1.f; // where a list is gliding to
	void PressSelected();
	FString DefaultButton() const;
	/** What a controller's selection is drawn around: the button, or the card it belongs to. */
	TSharedPtr<SWidget> SpotOf(const FString& Name) const;
	bool CentreOf(const FString& Name, FVector2D& Out) const;
	/** Keyboard name, or the controller button when one is in use. */
	FString Hint(const TCHAR* Keyboard, const TCHAR* Pad) const;

	TWeakObjectPtr<AScrapController> Controller;
	TSharedPtr<SBox> Screen;
	/** Handles the few keys that work while a bot plays. True when the key was taken care of. */
	bool OnWatchKey(const FKey& Key);
	void SetPilot(int32 Which);
	EScrapPage Page = EScrapPage::None;
	FName Picked; // the clanker whose details are on the screen
	FName Chosen; // the one selected for the run, none at first
	int32 HelpTab = 0;
	int32 GuideTab = 0;
	void TurnHelpPage(int32 By);
	int32 AwardTab = 0;
	int32 Rarity = 0; // 0 shows every item
	int32 RecordView = 0; // both, first person, overhead
	int32 RecordDifficulty = 0;
	int32 RecordMap = 0;
	int32 HelpMap = 0;
	EScrapMode RecordMode = EScrapMode::Rounds;
	FName KeyAction; // waiting for a key for this one
	int32 KeySlot = 0;
	FString KeyNote;
	int32 PendingShown = 0;
	FString UpdateShown;
	int32 GiveTier = 1;
	bool bKeepScroll = false;
	FString GiveNotice;
	FString GiveSearch;
	TSharedPtr<class SEditableTextBox> SearchBox;
	TArray<FString> GiveNames; // the buttons in reading order, for a controller
	TSharedPtr<SScrollBox> HelpList;
	TSharedPtr<SScrollBox> ItemList; // the one in the shop
	FString Notice;
	mutable TMap<FString, TWeakPtr<SWidget>> Buttons;
	mutable TMap<FString, TFunction<void()>> Presses;
	TMap<FString, TWeakPtr<SWidget>> Tiles; // what to outline for a button that stands for a whole card
	TMap<FString, TWeakPtr<SWidget>> Fields; // boxes to type in, which a controller skips
	mutable FString Selected;
	FVector2D LastCentre = FVector2D::ZeroVector;
	float MouseTravel = 0.f; // since a controller button was last pressed
	int32 LastScreen = -1;
	EScrapPage LastPage = EScrapPage::None;
	TMap<int32, FString> LeftBy; // the button last selected on each screen
	bool bGoingBack = false;
	double BoughtAt = 0.0; // when a card was last bought
	double OpenedAt = 0.0;
};
