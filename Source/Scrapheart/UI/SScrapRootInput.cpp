// Keys, mouse and controller in the menus: which button is selected and what a press does.
#include "SScrapRoot.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapText.h"
#include "ScrapWidgets.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace ScrapUI;

TSharedPtr<SWidget> SScrapRoot::FindButton(const FString& Name) const
{
	const TWeakPtr<SWidget>* Found = Buttons.Find(Name);
	if (!Found) Found = Fields.Find(Name);
	return Found ? Found->Pin() : nullptr;
}

FString SScrapRoot::Hint(const TCHAR* Keyboard, const TCHAR* Pad) const { return Controller.IsValid() && Controller->IsUsingPad() ? Pad : Keyboard; }

FString SScrapRoot::DefaultButton() const
{
	if (Page == EScrapPage::Characters)
		if (const FScrapCharacterDef* C = UScrapBalance::Get().FindCharacter(Picked)) return C->DisplayName;
	if (Page == EScrapPage::Maps) return UScrapBalance::Get().FindMap(UScrapSave::Get().PickedMap).DisplayName;
	if (Page == EScrapPage::Give && !GiveNames.IsEmpty()) return GiveNames[0];
	for (const TCHAR* Name : { TEXT("Got it"), TEXT("Close items"), TEXT("Pick 1"), TEXT("Take it"), TEXT("Jump 3"), *AwardButton(AwardTab),
		TEXT("Continue anyway"), TEXT("Cancel"), TEXT("Unlimited money"), TEXT("Sound effects +"), TEXT("Resume"), TEXT("New run"),
			TEXT("Restart run"), TEXT("Buy 1"), TEXT("Next round"), TEXT("Play") })
		if (Buttons.Contains(Name)) return Name;
	return FString();
}

TSharedPtr<SWidget> SScrapRoot::SpotOf(const FString& Name) const
{
	const TWeakPtr<SWidget>* Tile = Tiles.Find(Name);
	return Tile ? Tile->Pin() : FindButton(Name);
}

bool SScrapRoot::CentreOf(const FString& Name, FVector2D& Out) const
{
	const TSharedPtr<SWidget> Button = SpotOf(Name);
	if (!Button || Button->GetCachedGeometry().GetLocalSize().IsNearlyZero()) return false; // not drawn yet
	Out = FVector2D(Button->GetCachedGeometry().LocalToAbsolute(Button->GetCachedGeometry().GetLocalSize() * 0.5f));
	return true;
}

/** Goes to the closest button in that direction, preferring ones straight ahead. Left and right stay in the same row while it has another button. */
void SScrapRoot::MoveSelection(const FVector2D& Way, bool bWrap)
{
	// The stats go one by one, as rows out of sight have no place on the screen yet.
	if (IsStatRow(Selected) && Way.Y != 0.f && StatList && !bStatGrid)
	{
		const UEnum* Stats = StaticEnum<EScrapStat>();
		const int64 To = Stats->GetValueByNameString(Selected.RightChop(5)) + (Way.Y > 0.f ? 1 : -1);
		if (To >= static_cast<int64>(EScrapStat::Count)) return;
		if (To >= 0)
		{
			Selected = TEXT("Stat ") + Stats->GetNameStringByValue(To);
			StatList->ScrollDescendantIntoView(FindButton(Selected), false, EDescendantScrollDestination::IntoView, 30.f);
			AScrapAudio::Play(Controller.Get(), "Hover");
			return;
		}
	}
	FVector2D From;
	if (!CentreOf(Selected, From)) return;
	auto HeightOf = [this](const FString& Name) { return SpotOf(Name)->GetCachedGeometry().GetAbsoluteSize().Y; };
	// Sell and Combine sit at different heights, so the whole card of the weapon decides what is beside it.
	auto RowOf = [this, &HeightOf](const FString& Name, float Middle) -> TPair<float, float>
	{
		FString What, Number;
		if (Name.Split(TEXT(" "), &What, &Number) && (What == TEXT("Sell") || What == TEXT("Combine")))
			for (const TPair<FString, TWeakPtr<SWidget>>& G : GunCards)
				if (const TSharedPtr<SWidget> Card = G.Value.Pin(); Card && G.Key.StartsWith(TEXT("Gun ") + Number + TEXT(" ")))
				{
					const FGeometry& At = Card->GetCachedGeometry();
					return { static_cast<float>(At.LocalToAbsolute(At.GetLocalSize() * 0.5f).Y), static_cast<float>(At.GetAbsoluteSize().Y) };
				}
		return { Middle, static_cast<float>(HeightOf(Name)) };
	};
	const TPair<float, float> FromRow = RowOf(Selected, From.Y);
	FString Best;
	float BestCost = MAX_flt;
	bool bBestInRow = false;
	for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons)
	{
		FVector2D At;
		if (B.Key == Selected || !CentreOf(B.Key, At)) continue;
		// Rows scrolled out of sight only count from inside the list. Beside the pause menu, up and down stay in the menu or in the list.
		if (IsStatRow(B.Key) && !IsStatRow(Selected) && !IsRowVisible(B.Key)) continue;
		if (Way.Y != 0.f && Controller->IsPauseMenuOpen() && IsStatRow(B.Key) != IsStatRow(Selected)) continue;
		const FVector2D Gap = At - From;
		const float Ahead = Gap | Way;
		float Aside = FMath::Abs(Gap.X * Way.Y - Gap.Y * Way.X);
		// Going up or down, a wide button right above or below is straight ahead, even when its middle is far to the side.
		if (Way.Y != 0.f && Aside < SpotOf(B.Key)->GetCachedGeometry().GetAbsoluteSize().X * 0.5f) Aside = 0.f;
		if (Ahead < 4.f) continue;
		const TPair<float, float> Row = RowOf(B.Key, At.Y);
		const bool bInRow = Way.X != 0.f && FMath::Abs(Row.Key - FromRow.Key) < (FromRow.Value + Row.Value) * 0.25f;
		if (bBestInRow && !bInRow) continue;
		const float Cost = Ahead + Aside * 2.2f;
		if (Cost < BestCost || (bInRow && !bBestInRow)) { BestCost = Cost; Best = B.Key; bBestInRow = bInRow; }
	}
	// Past either end of the pause or main menu, carry on at the other end. Holding the button stops there instead.
	if (bWrap && Best.IsEmpty() && !IsStatRow(Selected) && Way.Y != 0.f && Page == EScrapPage::None
		&& (Controller->IsPauseMenuOpen() || (GetGame() && GetGame()->GetPhase() == EScrapPhase::MainMenu)))
	{
		float Furthest = -4.f;
		for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons)
			if (FVector2D At; !IsStatRow(B.Key) && CentreOf(B.Key, At) && ((At - From) | Way) < Furthest) { Furthest = (At - From) | Way;
				Best = B.Key;
				}
	}
	if (Best.IsEmpty()) return;
	Selected = Best;
	CentreOf(Selected, LastCentre);
	if (IsStatRow(Selected) && StatList) StatList->ScrollDescendantIntoView(FindButton(Selected), false, EDescendantScrollDestination::IntoView,
		30.f);
	AScrapAudio::Play(Controller.Get(), "Hover");
	if (Page != EScrapPage::Characters) return;
	// Resting on a robot shows its details. Anywhere else, the chosen one is shown again.
	FName Show = Chosen.IsNone() ? Picked : Chosen;
	for (const FScrapCharacterDef& C : UScrapBalance::Get().Characters)
		if (C.DisplayName == Selected) Show = C.Id;
	if (Show != Picked) { Picked = Show; Rebuild(); }
}

void SScrapRoot::PressSelected()
{
	// Copied, because pressing usually rebuilds the screen.
	if (const TFunction<void()>* Found = Presses.Find(Selected)) { const TFunction<void()> Press = *Found; Press(); }
}

bool SScrapRoot::OnWatchKey(const FKey& Key)
{
	AScrapGameMode* Game = GetGame();
	if (!Game || !Game->IsWatching() || Controller->IsPauseMenuOpen() || Game->GetPhase() == EScrapPhase::GameOver
		|| Game->GetPhase() == EScrapPhase::Victory) return false;
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right || Key == ScrapKeys::Get("Pause", 0)
		|| Key == ScrapKeys::Get("Pause", 1)) Controller->SetPauseMenu(true);
	else if (Key == EKeys::F || Key == EKeys::Gamepad_FaceButton_Top) { Game->CycleWatchSpeed(); Rebuild(); }
	return true;
}

void SScrapRoot::SetPilot(int32 Which)
{
	if (AScrapGameMode* Game = GetGame()) Game->NextPilot = (Which + 3) % 3;
	Rebuild();
}

bool SScrapRoot::OnPadKey(const FKey& Key, bool bRepeat)
{
	if (!bRepeat && Key.IsGamepadKey() && Controller.IsValid() && OnWatchKey(Key)) return true;
	if (!Key.IsGamepadKey() || !Controller.IsValid()) return false;
	const bool bWasPad = Controller->IsUsingPad();
	// Holding a direction only starts to repeat after a moment, so a slow push is still one step.
	if (!bRepeat) { PressedAt = FPlatformTime::Seconds(); HoldName.Reset(); } // any other button stops a reroll that is being held
	else if (FPlatformTime::Seconds() - PressedAt < 0.4) return true;
	SwitchPad(true);
	MouseTravel = 0.f;
	AScrapGameMode* Game = GetGame();
	if (!Game || Buttons.IsEmpty()) return false;
	if (!KeyAction.IsNone()) { if (!bRepeat) CaptureKey(Key); return true; }
	if (Page == EScrapPage::Give) return OnGivePadKey(Key, bRepeat);
	if (Page == EScrapPage::Help)
	{
		if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_RightStick_Up) ScrollHelp(-140.f);
		else if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_RightStick_Down) ScrollHelp(140.f);
		else if (bRepeat) return true;
		else if (Key == EKeys::Gamepad_LeftShoulder) TurnHelpTab(-1);
		else if (Key == EKeys::Gamepad_RightShoulder) TurnHelpTab(1);
		else if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) TurnHelpPage(-1);
		else if (Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right) TurnHelpPage(1);
		else if (FPlatformTime::Seconds() - OpenedAt > 0.4
			&& (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right
				|| Key == EKeys::Gamepad_Special_Right)) ClosePage();
		return true;
	}
	if (Page == EScrapPage::Items)
	{
		if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_RightStick_Up) ScrollHelp(-140.f);
		else if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_RightStick_Down) ScrollHelp(140.f);
		else if (!bRepeat && FPlatformTime::Seconds() - OpenedAt > 0.4
			&& (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right
				|| Key == EKeys::Gamepad_Special_Right)) ClosePage();
		return true;
	}
	if (Page == EScrapPage::Achievements)
	{
		// The shoulder buttons turn the tabs and the right stick scrolls. The d-pad moves between buttons as usual.
		if (Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down) { ScrollHelp(Key == EKeys::Gamepad_RightStick_Up ? -140.f
			: 140.f); return true; }
		if (AwardTab == 0 && (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_DPad_Down
			|| Key == EKeys::Gamepad_LeftStick_Down))
		{
			ScrollHelp(Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up ? -140.f : 140.f);
			return true;
		}
		if (!bRepeat && (Key == EKeys::Gamepad_LeftShoulder
			|| Key == EKeys::Gamepad_RightShoulder)) { TurnAwardTab(Key == EKeys::Gamepad_LeftShoulder ? -1 : 1); return true; }
	}
	if (!Buttons.Contains(Selected)) Selected = DefaultButton();

	FVector2D Way = FVector2D::ZeroVector;
	if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) Way.Y = -1.f;
	else if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) Way.Y = 1.f;
	else if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) Way.X = -1.f;
	else if (Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right) Way.X = 1.f;
	if (!Way.IsZero())
	{
		if (bWasPad) MoveSelection(Way, !bRepeat); // the first push only shows where you are
		return true;
	}
	// Someone still jumping as the round ends should not buy the first card.
	if (bRepeat || FPlatformTime::Seconds() - OpenedAt < 0.4) return true;

	const bool bShop = Page == EScrapPage::None && Game->GetPhase() == EScrapPhase::Shop && !Controller->IsPauseMenuOpen();
	const bool bBetween = bShop || Game->GetPhase() == EScrapPhase::Special || Game->GetPhase() == EScrapPhase::LevelUp
		|| Game->GetPhase() == EScrapPhase::Loot;
	if (Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		// After the last card is bought the selection jumps to Reroll, so one A too many must not reroll.
		if (Selected == TEXT("Reroll") || Selected == TEXT("Recycle")) HoldReroll(Selected, Key);
		else if (IsSell(Selected)) HoldSell(Selected, Key);
		// Reading a stat at a mystery box, A still takes the item, just as Y still recycles it.
		else if (Game->GetPhase() == EScrapPhase::Loot && Page == EScrapPage::None && !Controller->IsPauseMenuOpen()
			&& IsStatRow(Selected)) { AScrapAudio::Play(Controller.Get(), "Click"); TakeLoot(true); }
		else PressSelected();
	}
	else if (Key == EKeys::Gamepad_FaceButton_Right)
	{
		if (Page != EScrapPage::None) ClosePage();
		else if (Controller->IsPauseMenuOpen()) Controller->SetPauseMenu(false);
		else if (Game->GetPhase() == EScrapPhase::GameOver || Game->GetPhase() == EScrapPhase::Victory) Game->GoToMainMenu();
		else if (bShop) { AScrapAudio::Play(Controller.Get(), "Click"); OpenPage(EScrapPage::Items); }
	}
	else if (Key == EKeys::Gamepad_Special_Right)
	{
		if (Page == EScrapPage::Characters) StartChosen();
		else if (Page != EScrapPage::None) ClosePage();
		else if (Controller->IsPauseMenuOpen()) Controller->SetPauseMenu(false);
		else if (bBetween) Controller->SetPauseMenu(true);
	}
	else if (bShop && Key == EKeys::Gamepad_Special_Left) Game->LeaveShop();
	else if (Page == EScrapPage::Characters && Key == EKeys::Gamepad_FaceButton_Top) SetStartView(!UScrapSave::Get().bStartFirstPerson);
	else if (Page == EScrapPage::Characters && Key == EKeys::Gamepad_FaceButton_Left) SetMap(UScrapBalance::Get()
		.FindMapIndex(UScrapSave::Get().PickedMap) + 1);
	else if (Page == EScrapPage::Characters && (Key == EKeys::Gamepad_LeftShoulder
		|| Key == EKeys::Gamepad_RightShoulder)) SetDifficulty(UScrapBalance::Get().FindLevelIndex(UScrapSave::Get().PickedDifficulty)
			+ (Key == EKeys::Gamepad_RightShoulder ? 1 : -1));
	else if (Game->GetPhase() == EScrapPhase::GameOver && Page == EScrapPage::None && Key == EKeys::Gamepad_FaceButton_Left) AskContinue();
	else if (Game->GetPhase() == EScrapPhase::Victory && Key == EKeys::Gamepad_FaceButton_Left) Game->ContinueToEndless();
	else if (bShop && Key == EKeys::Gamepad_FaceButton_Left) LockSelected();
	else if (bShop && Key == EKeys::Gamepad_FaceButton_Top) HoldReroll(TEXT("Reroll"), Key);
	else if (Game->GetPhase() == EScrapPhase::Loot && Page == EScrapPage::None && !Controller->IsPauseMenuOpen()
		&& Key == EKeys::Gamepad_FaceButton_Top) HoldReroll(TEXT("Recycle"), Key);
	else if (Game->GetPhase() == EScrapPhase::LevelUp && Page == EScrapPage::None && !Controller->IsPauseMenuOpen()
		&& Key == EKeys::Gamepad_FaceButton_Top) RerollLevelUp();
	return true;
}

/** A mouse button can be a control too. */
FReply SScrapRoot::OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (KeyAction.IsNone()) return FReply::Unhandled();
	CaptureKey(Event.GetEffectingButton());
	return FReply::Handled();
}

/** Moving the mouse over the game hands the menus back to it, on the next tick. */
FReply SScrapRoot::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	MouseTravel += Event.GetCursorDelta().Size();
	return FReply::Unhandled();
}

/** In the shop the wheel scrolls the stats, wherever the mouse is. Lists under the mouse take it before it gets here. */
FReply SScrapRoot::OnMouseWheel(const FGeometry&, const FPointerEvent& Event)
{
	const AScrapGameMode* Game = GetGame();
	if (!Game || !StatList || Game->GetPhase() != EScrapPhase::Shop || Page != EScrapPage::None || Controller->IsPauseMenuOpen()
		|| Game->IsWatching()) return FReply::Unhandled();
	StatList->SetScrollOffset(FMath::Clamp(StatList->GetScrollOffset() - Event.GetWheelDelta() * 60.f, 0.f, StatList->GetScrollOffsetOfEnd()));
	return FReply::Handled();
}

FReply SScrapRoot::OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Gamepad_LeftX) LeftStick.X = Event.GetAnalogValue();
	else if (Key == EKeys::Gamepad_LeftY) LeftStick.Y = Event.GetAnalogValue();
	else if (Key == EKeys::Gamepad_RightY) RightStickY = Event.GetAnalogValue();
	else return FReply::Unhandled();
	return FReply::Handled();
}

/** Changes the button hints without losing the place in a list. */
void SScrapRoot::SwitchPad(bool bPad)
{
	if (Controller->IsUsingPad() == bPad) return;
	const float Place = HelpList ? HelpList->GetScrollOffset() : 0.f, Goal = ScrollGoal;
	Controller->SetUsingPad(bPad);
	if (HelpList) HelpList->SetScrollOffset(Place);
	ScrollGoal = Goal;
}

void SScrapRoot::TickSticks(float Dt)
{
	if (!KeyAction.IsNone()) return; // choosing a new button for something
	const double Now = FPlatformTime::Seconds();
	const bool bList = HelpList && (Page == EScrapPage::Help || Page == EScrapPage::Give || Page == EScrapPage::Achievements
		|| Page == EScrapPage::Items);
	// Lists glide to where the d-pad or the keys sent them.
	if (bList && ScrollGoal >= 0.f)
	{
		const float At = HelpList->GetScrollOffset(), To = FMath::FInterpTo(At, ScrollGoal, FMath::Min(Dt, 0.05f), 16.f);
		HelpList->SetScrollOffset(FMath::Abs(To - ScrollGoal) < 1.f ? ScrollGoal : To);
		if (FMath::Abs(To - ScrollGoal) < 1.f) ScrollGoal = -1.f;
	}
	const FVector2D Push = LeftStick.GetAbs();
	// A stick still held from the last screen does nothing here until it is let go.
	if (bStickWait)
	{
		if (Now - OpenedAt > 0.15 && Push.GetMax() < 0.35 && FMath::Abs(RightStickY) < 0.35f) bStickWait = false;
		return;
	}
	// The sticks scroll as fast as they are pushed.
	const bool bLeftScrolls = Page == EScrapPage::Help || Page == EScrapPage::Items || (Page == EScrapPage::Achievements && AwardTab == 0);
	const float Scroll = FMath::Abs(RightStickY) > 0.25f ? RightStickY : bLeftScrolls && Push.Y > 0.25 && Push.Y > Push.X ? LeftStick.Y : 0.f;
	// The right stick scrolls from anywhere on the screen: the stats in the shop and while choosing, your items where only those are shown.
	const EScrapPhase Phase = GetGame() ? GetGame()->GetPhase() : EScrapPhase::MainMenu;
	const bool bPicking = Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot || Phase == EScrapPhase::Shop;
	const TSharedPtr<SScrollBox> Beside = StatList && (IsStatRow(Selected) || (bPicking && !Controller->IsPauseMenuOpen())) ? StatList : ItemList;
	const bool bShopList = Beside && Page == EScrapPage::None
		&& (Controller->IsPauseMenuOpen() || (bPicking && !GetGame()->IsWatching()) || Phase == EScrapPhase::GameOver
			|| Phase == EScrapPhase::Victory);
	if ((bList || bShopList) && Scroll != 0.f)
	{
		SwitchPad(true);
		MouseTravel = 0.f;
		ScrollGoal = -1.f;
		SScrollBox& List = bList ? *HelpList : *Beside;
		List.SetScrollOffset(FMath::Clamp(List.GetScrollOffset() - FMath::Sign(Scroll) * FMath::Square(Scroll) * (bList ? 1500.f
			: 700.f) * FMath::Min(Dt, 0.05f), 0.f, List.GetScrollOffsetOfEnd()));
	}
	// Only the way it is pushed the most counts, and it has to be a real push.
	FKey Way;
	const double Needed = StickWay.IsValid() ? 0.35 : 0.55;
	if (Push.X > Push.Y && Push.X > Needed) Way = LeftStick.X > 0.0 ? EKeys::Gamepad_LeftStick_Right : EKeys::Gamepad_LeftStick_Left;
	else if (Push.Y >= Push.X && Push.Y > Needed && !bLeftScrolls) Way = LeftStick.Y > 0.0 ? EKeys::Gamepad_LeftStick_Up
		: EKeys::Gamepad_LeftStick_Down;
	if (!Way.IsValid() || Buttons.IsEmpty()) { StickWay = FKey(); return; }
	const bool bRepeat = Way == StickWay;
	if (bRepeat && Now < StickAgainAt) return;
	StickAgainAt = Now + (bRepeat ? 0.13 : 0.4);
	StickWay = Way;
	OnPadKey(Way, bRepeat);
}

FReply SScrapRoot::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	AScrapGameMode* Game = GetGame();
	const FKey Key = Event.GetKey();
	// The engine turns the slightest slant of a stick into two directions, so Tick reads the sticks itself.
	if (KeyAction.IsNone() && Key.ToString().Contains(TEXT("Stick_")) && Key.IsGamepadKey()) return FReply::Handled();
	if (Key.IsGamepadKey()) return OnPadKey(Key, Event.IsRepeat()) ? FReply::Handled() : FReply::Unhandled();
	// Letters typed into the search box are not shortcuts.
	if (Page == EScrapPage::Give && SearchBox && SearchBox->HasKeyboardFocus() && Key != EKeys::Escape) return FReply::Handled();
	if ((Page == EScrapPage::Help || Page == EScrapPage::Give || Page == EScrapPage::Achievements || Page == EScrapPage::Items)
		&& (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Down || Key == EKeys::S))
	{
		ScrollHelp(Key == EKeys::Up || Key == EKeys::W ? -140.f : 140.f);
		return FReply::Handled();
	}
	// The arrow keys scroll the table on the last screen.
	if (Game && ItemList && Page == EScrapPage::None && !Controller->IsPauseMenuOpen()
		&& (Game->GetPhase() == EScrapPhase::GameOver || Game->GetPhase() == EScrapPhase::Victory) && (Key == EKeys::Up || Key == EKeys::Down))
	{
		SetItemScroll(FMath::Clamp(GetItemScroll() + (Key == EKeys::Up ? -90.f : 90.f), 0.f, ItemList->GetScrollOffsetOfEnd()));
		return FReply::Handled();
	}
	if (!Game || Event.IsRepeat()) return FReply::Unhandled();
	if (!KeyAction.IsNone()) { CaptureKey(Key); return FReply::Handled(); }
	Controller->SetUsingPad(false);
	if (OnWatchKey(Key)) return FReply::Handled();
	const bool bConfirm = Key == EKeys::Enter || Key == EKeys::SpaceBar;
	const bool bBack = Key == EKeys::Escape;

	if (Page == EScrapPage::Maps)
	{
		const int32 Now = UScrapBalance::Get().FindMapIndex(UScrapSave::Get().PickedMap);
		if (bConfirm) { OpenPage(EScrapPage::Characters); return FReply::Handled(); }
		if (Key == EKeys::Left || Key == EKeys::A) { SetMap(Now - 1); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D) { SetMap(Now + 1); return FReply::Handled(); }
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { SetMap(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2);
			return FReply::Handled(); }
	}
	if (Page == EScrapPage::Characters)
	{
		if (bConfirm) { StartChosen(); return FReply::Handled(); }
		if (Key == EKeys::Left || Key == EKeys::A) { PickCharacter(-1); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D) { PickCharacter(1); return FReply::Handled(); }
		if (Key == EKeys::M) { SetMap(UScrapBalance::Get().FindMapIndex(UScrapSave::Get().PickedMap) + 1); return FReply::Handled(); }
		static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Numbers); ++i) if (Key == Numbers[i]) { SetDifficulty(i); return FReply::Handled(); }
		if (Key == EKeys::V) { SetStartView(!UScrapSave::Get().bStartFirstPerson); return FReply::Handled(); }
		if (Key == EKeys::B) { SetPilot(Game->NextPilot + 1); return FReply::Handled(); }
	}
	if (Page == EScrapPage::Help || Page == EScrapPage::Give)
	{
		if (Key == EKeys::Left || Key == EKeys::A) { TurnHelpTab(-1); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D) { TurnHelpTab(1); return FReply::Handled(); }
	}
	if (Page == EScrapPage::Achievements)
	{
		if (Key == EKeys::Left || Key == EKeys::A) { TurnAwardTab(-1); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D) { TurnAwardTab(1); return FReply::Handled(); }
	}
	if (Page == EScrapPage::ContinueWarning && (Key == EKeys::Enter || Key == EKeys::C)) { Game->ContinueRun(); return FReply::Handled(); }
	if (Page != EScrapPage::None)
	{
		if (bBack || (bConfirm && (Page == EScrapPage::HowToPlay || Page == EScrapPage::Items))) { ClosePage(); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	if (Controller->IsPauseMenuOpen())
	{
		if (bConfirm || bBack || Key == ScrapKeys::Get("Pause", 1)) { Controller->SetPauseMenu(false); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	if ((bBack || Key == ScrapKeys::Get("Pause", 1)) && (Game->GetPhase() == EScrapPhase::Shop || Game->GetPhase() == EScrapPhase::Special
		|| Game->GetPhase() == EScrapPhase::LevelUp || Game->GetPhase() == EScrapPhase::Loot))
	{
		Controller->SetPauseMenu(true);
		return FReply::Handled();
	}
	switch (Game->GetPhase())
	{
	case EScrapPhase::MainMenu:
		if (bConfirm) { OpenPage(EScrapPage::Maps); return FReply::Handled(); }
		break;
	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
		if (Key == EKeys::Enter) { RunAgain(); return FReply::Handled(); }
		if (Key == EKeys::C && Game->GetPhase() == EScrapPhase::GameOver) { AskContinue(); return FReply::Handled(); }
		if (Key == EKeys::C && Game->GetPhase() == EScrapPhase::Victory) { Game->ContinueToEndless(); return FReply::Handled(); }
		if (bBack) { Game->GoToMainMenu(); return FReply::Handled(); }
		break;
	case EScrapPhase::Loot:
		if (Key == EKeys::One || Key == EKeys::Two) { TakeLoot(Key == EKeys::One); return FReply::Handled(); }
		break;
	case EScrapPhase::Special:
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { PickSpecial(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2);
			return FReply::Handled(); }
		break;
	case EScrapPhase::LevelUp:
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { PickLevelUp(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2);
			return FReply::Handled(); }
		if (Key == EKeys::R) { RerollLevelUp(); return FReply::Handled(); }
		break;
	case EScrapPhase::Shop:
	{
		static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Numbers); ++i)
			if (Key == Numbers[i]) { Buy(i); return FReply::Handled(); }
		if (Key == EKeys::R) { Reroll(); return FReply::Handled(); }
		if (Key == EKeys::C) { CombineFirst(); return FReply::Handled(); }
		if (Key == EKeys::Enter) { Game->LeaveShop(); return FReply::Handled(); }
		break;
	}
	default:
		break;
	}
	return FReply::Unhandled();
}

void SScrapRoot::HoldReroll(const FString& Name, const FKey& Key)
{
	// Not enough bolts: say so right away, there is nothing to hold.
	if (!Buttons.Contains(Name)) { if (Name == TEXT("Reroll")) Reroll(); return; }
	HoldName = Name;
	HoldKey = Key;
	HoldFrom = FPlatformTime::Seconds();
}

void SScrapRoot::HoldSell(const FString& Name, const FKey& Key)
{
	Selected = Name;
	const AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetRun()->Weapons.Num() <= 1) { PressSelected(); return; } // the only weapon cannot be sold
	HoldName = Name;
	HoldKey = Key;
	HoldFrom = FPlatformTime::Seconds();
}

void SScrapRoot::TickHold()
{
	if (HoldName.IsEmpty()) return;
	if (!Buttons.Contains(HoldName)) { HoldName.Reset(); return; } // another screen opened
	if (FPlatformTime::Seconds() - HoldFrom < HoldTime(HoldName)) return;
	const FString Done = HoldName;
	HoldName.Reset(); // the next one needs a new press
	if (Done == TEXT("Reroll")) Reroll();
	else if (Done == TEXT("Recycle")) { AScrapAudio::Play(Controller.Get(), "Click"); TakeLoot(false); }
	else { Selected = Done; PressSelected(); }
}

FReply SScrapRoot::OnKeyUp(const FGeometry&, const FKeyEvent& Event)
{
	if (Event.GetKey() == HoldKey && !HoldName.IsEmpty())
	{
		const bool bSell = IsSell(HoldName);
		HoldName.Reset();
		if (bSell) ShowNotice(TEXT("Hold the button to sell."));
	}
	return FReply::Unhandled();
}

void SScrapRoot::OnFocusLost(const FFocusEvent&) { HoldName.Reset(); }
