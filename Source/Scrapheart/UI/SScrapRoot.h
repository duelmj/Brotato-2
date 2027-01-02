#pragma once

#include "ScrapTypes.h"
#include "ScrapStyle.h"
#include "Widgets/SCompoundWidget.h"

class AScrapController;
class AScrapGameMode;
class SBox;
class SEditableTextBox;
class SScrollBox;

/** A screen opened on top of the main menu or the pause menu. */
enum class EScrapPage : uint8 { None, Characters, Settings, HowToPlay, Cheats, Help, CheatWarning, Give, Achievements, Keys, ContinueWarning, Maps, Items };

/**
 * The whole interface: the HUD, plus whichever full screen the current phase or page needs.
 *
 * Rebuild() throws the open screen away and makes it again from the state of the game, so a Build function never has to
 * update anything. Every button is made by MakeButton, which remembers it by name: that name is how a controller, the
 * popups and the test bot find it. The functions are spread over files by topic:
 *   SScrapRoot.cpp         opening and drawing screens, and the frame they share
 *   SScrapRootInput.cpp    keys, mouse and controller
 *   SScrapRootMenus.cpp    main menu, maps, clankers, settings, pause, the last screen
 *   SScrapRootShop.cpp     shop, cards, weapons, items, stats and popups
 *   SScrapRootChoices.cpp  level ups, mystery boxes, specials
 *   SScrapRootHelp.cpp     Help, strategy guide, cheats
 *   SScrapRootRecords.cpp  achievements, badges, records, lifetime stats
 * The parts they are made of are in ScrapWidgets.h, and the texts in ScrapText.h.
 */
class SScrapRoot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScrapRoot) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AScrapController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	/** Makes the open screen again. Call it after anything on it has changed. */
	void Rebuild();
	void OpenPage(EScrapPage NewPage);
	void ClosePage();
	EScrapPage GetPage() const { return Page; }
	/** Shows a line of text at the top of the shop. */
	void ShowNotice(const FString& Text);
	static FString PictureOfItem(const FScrapItemDef& Item);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void OnFocusLost(const FFocusEvent& Event) override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event) override;
	virtual void Tick(const FGeometry& Geometry, const double Time, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	// ---- For the test bot
	/** Finds a button on the current screen by its name, so tests can click it. */
	TSharedPtr<SWidget> FindButton(const FString& Name) const;
	/** The button a controller would press. */
	const FString& GetSelected() const { return Selected; }
	/** Puts the controller on this button. */
	void SelectForTest(const FString& Name) { Selected = Name; }
	FName GetChosen() const { return Chosen; }
	int32 GetHelpTab() const { return HelpTab; }
	int32 GetGuidePage() const { return GuideTab; }
	void SetRarity(int32 Tier);
	void ScrollHelp(float By);
	float GetScroll() const;
	float GetStatScroll() const;
	/** How far down the items list in the shop is. */
	float GetItemScroll() const;
	void SetItemScroll(float To);
	/** Lists scroll, so a row can be out of sight. */
	bool IsRowVisible(const FString& Name) const;
	/** All stats are in sight without scrolling. */
	bool AreStatsWhole() const;
	/** How often a screen was made. */
	int32 GetBuilds() const { return Builds; }
	/** False until the newest screen has been on the screen once. */
	bool IsDrawn() const;
	/** The stat or weapon being explained, such as Stat Luck, and where that popup is. */
	const FString& GetTip() const { return TipFor; }
	FVector2D GetTipAt() const { return TipAt; }
	/** The whole popup is on the screen and does not cover the item in a mystery box. */
	bool IsTipInSight() const;
	/** Text on this screen that is cut off, sticks out of its box, is shrunk a lot or lies over something else. */
	TArray<FString> FindMisfits() const;
	/** Where every text, picture and button is right now. Called again a frame later, what differs is shaking. */
	void FindSpots(TMap<const SWidget*, TPair<FString, FSlateRect>>& Out) const;

private:
	// ---- The open screen (SScrapRoot.cpp)
	AScrapGameMode* GetGame() const;
	/** A button. TestName is the name it is found by, when that is not its label. */
	TSharedRef<SWidget> MakeButton(const FString& Label, bool bPrimary, TFunction<void()> Action, bool bEnabled = true, int32 FontSize = 20,
		float Width = 320.f, const FString& TestName = FString(), TSharedPtr<SWidget> Icon = nullptr) const;
	TSharedRef<SWidget> Dim(TSharedRef<SWidget> Content, float Opacity) const;
	/** Every full screen goes through this, so that titles, tabs and bottom buttons are always in the same place. */
	TSharedRef<SWidget> Frame(const FString& Title, TSharedRef<SWidget> Top, TSharedRef<SWidget> Body, const FString& Note, TSharedRef<SWidget> Bottom,
		float Opacity, const FLinearColor& Color = ScrapStyle::Orange) const;
	TWeakObjectPtr<AScrapController> Controller;
	TSharedPtr<SBox> Screen;
	EScrapPage Page = EScrapPage::None;
	EScrapPage LastPage = EScrapPage::None;
	int32 LastScreen = -1;
	TMap<int32, FString> LeftBy; // the button last selected on each screen
	bool bGoingBack = false;
	bool bKeepScroll = false;
	double OpenedAt = 0.0;
	int32 Builds = 0;
	FString Notice;
	// The buttons of this screen, by name.
	mutable TMap<FString, TWeakPtr<SWidget>> Buttons;
	mutable TMap<FString, TFunction<void()>> Presses;
	TMap<FString, TWeakPtr<SWidget>> Tiles; // what to outline for a button that stands for a whole card
	TMap<FString, TWeakPtr<SWidget>> Fields; // boxes to type in, which a controller skips

	// ---- Keys, mouse and controller (SScrapRootInput.cpp)
	/** True when the key was a controller button and has been dealt with. */
	bool OnPadKey(const FKey& Key, bool bRepeat);
	/** Handles the few keys that work while a bot plays. True when the key was taken care of. */
	bool OnWatchKey(const FKey& Key);
	void SetPilot(int32 Which);
	void MoveSelection(const FVector2D& Way, bool bWrap);
	void PressSelected();
	FString DefaultButton() const;
	/** What a controller's selection is drawn around: the button, or the card it belongs to. */
	TSharedPtr<SWidget> SpotOf(const FString& Name) const;
	bool CentreOf(const FString& Name, FVector2D& Out) const;
	void SwitchPad(bool bPad);
	void TickSticks(float Dt);
	/** Keyboard name, or the controller button when one is in use. */
	FString Hint(const TCHAR* Keyboard, const TCHAR* Pad) const;
	mutable FString Selected;
	FVector2D LastCentre = FVector2D::ZeroVector;
	FVector2D LeftStick = FVector2D::ZeroVector;
	float RightStickY = 0.f;
	FKey StickWay; // the way the left stick is held
	double StickAgainAt = 0.0, PressedAt = 0.0;
	bool bStickWait = false;
	float ScrollGoal = -1.f; // where a list is gliding to
	float MouseTravel = 0.f; // since a controller button was last pressed

	// ---- Buttons a controller has to hold, so that nobody rerolls or sells by accident (SScrapRootInput.cpp)
	/** Selling and recycling cannot be undone, so they take longer. The button fills up meanwhile. */
	static double HoldTime(const FString& Name) { return Name == TEXT("Reroll") ? 0.1 : 0.3; }
	static bool IsSell(const FString& Name) { return Name.StartsWith(TEXT("Sell ")); }
	void HoldReroll(const FString& Name, const FKey& Key);
	void HoldSell(const FString& Name, const FKey& Key);
	void TickHold();
	FString HoldName; // the button being held, or nothing
	FKey HoldKey;
	double HoldFrom = 0.0;

	// ---- Menus around a run (SScrapRootMenus.cpp)
	TSharedRef<SWidget> BuildMainMenu();
	/** One big card for each map. */
	TSharedRef<SWidget> BuildMaps();
	TSharedRef<SWidget> BuildCharacters();
	TSharedRef<SWidget> BuildSettings();
	TSharedRef<SWidget> BuildKeys();
	TSharedRef<SWidget> BuildHowToPlay();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildEnd(bool bWon);
	/** What you had at the end: weapons, items and stats. */
	TSharedRef<SWidget> BuildHaul(float Wide, float Tall);
	/** Says that going on after losing no longer counts, before it happens. */
	TSharedRef<SWidget> BuildContinueWarning();
	void AskContinue();
	/** Buttons to choose which map a list is about. */
	TSharedRef<SWidget> MapTabs(int32& Index, const TCHAR* TestPrefix);
	void SetMap(int32 Index);
	void SetMode(EScrapMode Mode);
	/** Counted from 0. */
	void SetDifficulty(int32 Index);
	void SetStartView(bool bFirstPerson);
	void PickCharacter(int32 Offset);
	void ChooseCharacter(FName Id);
	/** Does nothing until a clanker is chosen. */
	void StartChosen();
	/** From the last screen: after a win back to choosing a clanker, after a loss the same run again. */
	void RunAgain();
	/** Takes the next key for the button being changed. */
	void CaptureKey(const FKey& Key);
	FName Picked; // the clanker whose details are on the screen
	FName Chosen; // the one selected for the run, none at first
	FName KeyAction; // waiting for a key for this one
	int32 KeySlot = 0;
	FString KeyNote;
	FString UpdateShown; // the newer version the main menu tells about

	// ---- Shop (SScrapRootShop.cpp)
	static constexpr float CardWide = 272.f, CardTall = 400.f;
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildCard(int32 Index);
	TSharedRef<SWidget> MakeLock(int32 Index, bool bLocked);
	TSharedRef<SWidget> BuildGuns();
	/** The items of a run, for the pause menu and the last screen. */
	TSharedRef<SWidget> BuildItems();
	TSharedRef<SWidget> BuildShopItems();
	/** Every item you own on a card, opened from the shop. */
	TSharedRef<SWidget> BuildOwned();
	/** Every stat in a list. In one column it scrolls, in more, all stats show at once. Pointing at one explains it. */
	TSharedRef<SWidget> BuildStats(float Wide, float Tall, int32 Columns = 1);
	void Buy(int32 Index);
	void Reroll();
	void ToggleLock(int32 Index);
	/** Locks or unlocks the card the controller is on. */
	void LockSelected();
	void CombineFirst();
	TMap<FString, TWeakPtr<SWidget>> GunCards; // the weapons you hold, by the name their popup goes by
	TSharedPtr<SScrollBox> ItemList;
	TSharedPtr<SScrollBox> StatList;
	bool bStatGrid = false;
	double BoughtAt = 0.0; // when a card was last bought

	// ---- The popup that explains a stat or a weapon (SScrapRootShop.cpp)
	/** Shows what the thing under the mouse or the selection does, next to it. */
	FString FindTip() const;
	void UpdateTip(const FGeometry& Geometry);
	void PlaceTip(const FGeometry& Geometry);
	TSharedRef<SWidget> StatTip(EScrapStat Stat) const;
	TSharedRef<SWidget> GunTip(const FString& Name) const;
	static bool IsStatRow(const FString& Name) { return Name.StartsWith(TEXT("Stat ")); }
	TSharedPtr<SBox> Tip;
	FString TipFor;
	FVector2D TipAt = FVector2D::ZeroVector;
	int32 TipWait = 0; // frames until the popup looks at a new screen

	// ---- Picking one of a few cards (SScrapRootChoices.cpp)
	TSharedRef<SWidget> BuildLevelUp();
	TSharedRef<SWidget> BuildSpecialPick();
	TSharedRef<SWidget> BuildLoot();
	void PickLevelUp(int32 Index);
	void RerollLevelUp();
	void PickSpecial(int32 Index);
	void TakeLoot(bool bKeep);
	TArray<FName> SpecialsShown;
	TWeakPtr<SWidget> LootCard; // the item in a mystery box
	int32 PendingShown = 0;

	// ---- Help, and the cheats that use the same lists (SScrapRootHelp.cpp)
	/** Also the Give items cheat, which is the same list with a button on each card. */
	TSharedRef<SWidget> BuildHelp();
	TSharedRef<SWidget> BuildHelpCards(FString& Note);
	TSharedRef<SWidget> BuildCheats();
	TSharedRef<SWidget> BuildCheatWarning();
	/** Goes to the next or previous kind of thing on the Help page, or to another page of it. */
	void TurnHelpTab(int32 By);
	void TurnHelpPage(int32 By);
	bool OnGivePadKey(const FKey& Key, bool bRepeat);
	void SearchGive(const FString& Text);
	void Give(const FScrapOffer& Offer, const FString& Name);
	void SetGiveTier(int32 Tier);
	int32 HelpTab = 0, GuideTab = 0, HelpMap = 0;
	int32 Rarity = 0; // 0 shows every item
	int32 GiveTier = 1;
	FString GiveNotice, GiveSearch;
	TArray<FString> GiveNames; // the buttons in reading order, for a controller
	TSharedPtr<SEditableTextBox> SearchBox;
	TSharedPtr<SScrollBox> HelpList;

	// ---- Achievements and records (SScrapRootRecords.cpp)
	/** The Achievements page has four tabs: achievements, win badges, records and lifetime stats. */
	TSharedRef<SWidget> BuildAchievements();
	TSharedRef<SWidget> BuildAwards();
	TSharedRef<SWidget> BuildBadges();
	TSharedRef<SWidget> BuildRecords();
	TSharedRef<SWidget> BuildLifetime();
	/** The message when an achievement is earned. */
	TSharedRef<SWidget> BuildToast();
	void OpenAwards(int32 Tab);
	void TurnAwardTab(int32 By);
	int32 AwardTab = 0;
	EScrapMode RecordMode = EScrapMode::Rounds;
	int32 RecordView = 0; // both, first person, overhead
	int32 RecordDifficulty = 0, RecordMap = 0;
};
