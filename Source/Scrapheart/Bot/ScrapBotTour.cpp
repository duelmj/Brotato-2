// How the bot goes through the menus and the shop. On the tour it also checks every button on the way.
#include "ScrapBot.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapPad.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "SScrapRoot.h"

namespace
{
	/** Rounds the tour visits. */
	const int32 TourStops[] = { 1, 5, 9, 13, 17, 20 };
}

void AScrapBot::TabClick(const FString& Tab) { Check(Click(Tab), Tab + TEXT(" can be given")); }

/** Clicks through every menu on the tour. Other bots just press Enter twice. */
void AScrapBot::TickMenus()
{
	if (PhaseTime < 6.f || StepTime < 1.5f) return;
	StepTime = 0.f;
	if (!bTour)
		StartFromMenu();
	else if (bTourEnd)
		TourRecords();
	else
		TourMenus();
}

/** Starts a run without looking around, the way the command line asks for. */
void AScrapBot::StartFromMenu()
{
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	if (bNever)
	{
		Game->StartRun(Character);
		Check(Game->GetPhase() == EScrapPhase::Special && Run->Bolts >= UScrapBalance::Get().NeverEndingBolts,
			TEXT("never ending starts with a special to choose, and money for the shop"));
		return;
	}
	if (bQueue)
	{
		if (!NextInQueue()) Finish(TEXT("QUEUE EMPTY"));
		return;
	}
	if (!Character.IsNone() || FirstRound > 1)
	{
		Game->StartRunAt(FirstRound, Character);
		return;
	}
	Tap(EKeys::Enter);
	Check(UI->GetPage() == EScrapPage::Maps, TEXT("Enter opens the maps"));
	Tap(EKeys::Enter);
	Check(UI->GetPage() == EScrapPage::Characters, TEXT("Enter opens character select"));
	Tap(EKeys::Enter);
	Check(Game->GetPhase() == EScrapPhase::MainMenu, TEXT("Enter waits for a clanker"));
	Tap(EKeys::Right); // chooses the one on the screen
	Tap(EKeys::Enter);
	Check(Game->GetPhase() == EScrapPhase::Combat, TEXT("Enter starts a run"));
	if (Game->GetPhase() != EScrapPhase::Combat) Game->StartRun();
}

/** After the last run of the tour: what the game remembers about it. */
void AScrapBot::TourRecords()
{
	UScrapSave& Save = UScrapSave::Get();
	switch (Step++)
	{
	case 0:
		Check(Click(TEXT("Achievements")) &&
				Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(Save.PickedDifficulty, Save.PickedMap)).Top.Num() > 0,
			TEXT("the finished run is on the achievements screen"));
		break;
	case 1: Shot(TEXT("16_awards")); break;
	case 2:
		Check(Save.GetTotal("Kills") > 0 && Save.GetTotal("Rounds") > 0 && Save.GetTotal("Deaths") > 0 && Save.IsCompleted("FirstScrap"),
			TEXT("the run was added to the lifetime stats and achievements"));
		break;
	case 3: Check(Click(TEXT("Tab Lifetime stats")), TEXT("the stats tab opens")); break;
	case 4: Shot(TEXT("17_stats")); break;
	case 5: Check(Click(TEXT("Tab Win badges")), TEXT("the badges tab opens")); break;
	case 6: Shot(TEXT("18_badges")); break;
	case 7: Click(TEXT("Tab Records")); break;
	case 8: Click(TEXT("Record 20 rounds")); break;
	case 9:
		Check(Click(TEXT("Record ") + UScrapBalance::Get().DifficultyLevels.Last().DisplayName), TEXT("each difficulty has its own records"));
		break;
	case 10: Shot(TEXT("14_achievements")); break;
	case 11: Finish(TEXT("TOUR DONE")); break;
	default: break;
	}
}

/** Every button of the menus, with mouse, keyboard and controller, up to the start of a run. */
void AScrapBot::TourMenus()
{
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	UScrapSave& Save = UScrapSave::Get();
	switch (Step++)
	{
	case 0: Shot(TEXT("01_menu")); break;
	case 1: Check(Click(TEXT("How to play")) && UI->GetPage() == EScrapPage::HowToPlay, TEXT("How to play opens")); break;
	case 2: Shot(TEXT("02_howto")); break;
	case 3: Check(Click(TEXT("Got it")) && UI->GetPage() == EScrapPage::None, TEXT("How to play closes")); break;
	case 4: Check(Click(TEXT("Settings")) && UI->GetPage() == EScrapPage::Settings, TEXT("Settings opens")); break;
	case 5:
	{
		const float Before = Save.MouseSensitivity;
		Check(Click(TEXT("Mouse sensitivity +")) && Save.MouseSensitivity > Before, TEXT("sensitivity goes up"));
		break;
	}
	case 6:
	{
		const float Loud = Save.MusicVolume;
		Check(Click(TEXT("Music -")) && Save.MusicVolume < Loud, TEXT("music gets quieter"));
		break;
	}
	case 7:
	{
		const float Kept = Save.MusicVolume;
		Check(Click(TEXT("Music switch")) && !Save.bMusic && Save.MusicVolume == Kept && Save.GetMusicLevel() == 0.f && Save.GetEffectsLevel() > 0.f,
			TEXT("music switches off by itself and keeps its volume"));
		break;
	}
	case 8: Check(Click(TEXT("Sound effects switch")) && !Save.bEffects && Save.GetEffectsLevel() == 0.f, TEXT("sound effects switch off")); break;
	case 9: Check(Click(TEXT("Damage numbers")) && !Save.bDamageNumbers, TEXT("damage numbers turn off")); break;
	case 10: Check(Click(TEXT("Picture detail -")) && Save.RenderHeight == 900, TEXT("picture detail goes down")); break;
	case 11:
	{
		const UScrapSave* OnDisk = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(UScrapSave::SlotName(), 0));
		Check(OnDisk && !OnDisk->bDamageNumbers && !OnDisk->bMusic && !OnDisk->bEffects && OnDisk->MouseSensitivity == Save.MouseSensitivity,
			TEXT("settings are saved to disk"));
		Shot(TEXT("03_settings"));
		break;
	}
	case 12:
		Check(Click(TEXT("Reset to normal")) && Save.bDamageNumbers && Save.bMusic && Save.bEffects && Save.MusicVolume == 0.6f &&
				Save.RenderHeight == UScrapBalance::Get().TargetRenderHeight,
			TEXT("settings reset"));
		break;
	case 13: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::None, TEXT("Settings closes")); break;
	// The same menus with a controller.
	case 14: Tap(EKeys::Gamepad_DPad_Down); break; // the first push only shows the selection
	case 15:
		Check(PC->IsUsingPad() && UI->GetSelected() == TEXT("Settings"), TEXT("a controller starts on the button used last"));
		Tap(EKeys::Gamepad_DPad_Down);
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Play"), TEXT("down from the last button goes to the first"));
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Achievements"), TEXT("the d-pad moves down"));
		break;
	case 16: Shot(TEXT("06_controller_menu")); break;
	case 17:
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(UI->GetPage() == EScrapPage::Achievements, TEXT("A presses the button"));
		break;
	case 18: Shot(TEXT("07_controller_achievements")); break;
	case 19:
		Tap(EKeys::Gamepad_FaceButton_Right);
		Check(UI->GetPage() == EScrapPage::None, TEXT("B goes back"));
		break;
	case 20: Check(Click(TEXT("Achievements")) && UI->GetPage() == EScrapPage::Achievements, TEXT("Achievements opens")); break;
	case 21: Check(Click(TEXT("Tab Records")), TEXT("the records tab opens")); break;
	case 22: Check(Click(TEXT("Record Never ending")), TEXT("each mode has its own records")); break;
	case 23: Check(Click(TEXT("Close")) && UI->GetPage() == EScrapPage::None, TEXT("Achievements closes")); break;
	case 24: Check(Click(TEXT("Settings")), TEXT("Settings opens again")); break;
	case 25: Check(Click(TEXT("Change controls")) && UI->GetPage() == EScrapPage::Keys, TEXT("Controls opens")); break;
	case 26: Check(Click(TEXT("Jump 1")), TEXT("a control can be clicked")); break;
	case 27:
		Tap(EKeys::J);
		Check(ScrapKeys::Get("Jump", 0) == EKeys::J, TEXT("a new key is taken"));
		break;
	case 28: Click(TEXT("Fire 1")); break;
	case 29:
		Tap(EKeys::Q);
		Check(ScrapKeys::Get("Fire", 0) == EKeys::Q && ScrapKeys::Get("Special", 0) == EKeys::LeftMouseButton, TEXT("a key in use swaps over"));
		break;
	case 30: Click(TEXT("Fire 1")); break;
	case 31:
		Click(TEXT("Done"));
		Check(UI->GetPage() == EScrapPage::Keys && ScrapKeys::Get("Fire", 0) == EKeys::LeftMouseButton && ScrapKeys::Get("Special", 0) == EKeys::Q,
			TEXT("a mouse button is taken, not clicked"));
		break;
	case 32: Click(TEXT("Jump 3")); break;
	case 33:
	{
		Tap(EKeys::Gamepad_FaceButton_Left);
		const UScrapSave* OnDisk = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(UScrapSave::SlotName(), 0));
		Check(ScrapKeys::Get("Jump", 2) == EKeys::Gamepad_FaceButton_Left && ScrapKeys::Get("AutoFire", 2) == EKeys::Gamepad_FaceButton_Bottom &&
				OnDisk && OnDisk->Keys.Num() == Save.Keys.Num() && Save.Keys.Num() > 0,
			TEXT("controller buttons swap and are saved"));
		break;
	}
	case 34: Shot(TEXT("13_controls")); break;
	case 35:
		Check(Click(TEXT("Reset controls")) && ScrapKeys::Get("Jump", 0) == EKeys::SpaceBar &&
				ScrapKeys::Get("Jump", 2) == EKeys::Gamepad_FaceButton_Bottom,
			TEXT("controls reset"));
		break;
	case 36: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::Settings, TEXT("Controls goes back to Settings")); break;
	case 37: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::None, TEXT("Settings closes again")); break;
	case 38:
		if (MapsSeen == 0)
		{
			++MapsSeen;
			--Step;
			Check(Click(TEXT("Play")) && UI->GetPage() == EScrapPage::Maps, TEXT("Play opens the maps"));
			break;
		}
		if (const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps; MapsSeen < 99 && MapsSeen <= Maps.Num() * 2)
		{
			// Every map has its picture taken, from the menu and the last one back to the first.
			const int32 i = (MapsSeen - 1) / 2;
			if (MapsSeen++ % 2 == 1)
			{
				Tap(i == 0 ? EKeys::One : i == 1 ? EKeys::Two : EKeys::Three);
				Check(Save.PickedMap == Maps[i].Id && Game->GetMapIndex() == i, Maps[i].DisplayName + TEXT(" can be chosen"));
			}
			else
				Shot(FString::Printf(TEXT("03_map%d"), i + 1));
			--Step;
			break;
		}
		if (MapsSeen < 99)
		{
			MapsSeen = 99;
			--Step;
			Tap(StartMap == 1 ? EKeys::Two : StartMap == 2 ? EKeys::Three : EKeys::One);
			break;
		}
		// And once with a controller, for the border around the selected map.
		if (MapsSeen < 101)
		{
			if (MapsSeen++ == 99)
				Tap(EKeys::Gamepad_DPad_Right);
			else
				Shot(TEXT("03_map_pad"));
			--Step;
			break;
		}
		Check(Click(TEXT("Choose map")) && UI->GetPage() == EScrapPage::Characters, TEXT("choosing a map opens character select"));
		break;
	// Nothing starts a run until a clanker is chosen.
	case 39:
		Check(UI->GetChosen().IsNone() && !UI->FindButton(TEXT("Start run")), TEXT("Start run waits for a clanker"));
		Tap(EKeys::Enter);
		Tap(EKeys::Gamepad_Special_Right);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && UI->GetPage() == EScrapPage::Characters,
			TEXT("Enter and Menu do not start without a clanker"));
		Shot(TEXT("04_unselected"));
		break;
	case 40:
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && UI->GetChosen() == "Pip" && UI->FindButton(TEXT("Start run")),
			TEXT("A selects a clanker and does not start"));
		{
			const FName Was = Save.PickedMap;
			const EScrapMode Mode = Save.Mode;
			const FString At = UI->GetSelected();
			Tap(EKeys::Gamepad_FaceButton_Left);
			Check(Save.PickedMap != Was && Save.Mode == Mode && UI->GetSelected() == At && UI->GetPage() == EScrapPage::Characters,
				TEXT("X changes the map and nothing else"));
			Tap(EKeys::Gamepad_FaceButton_Left);
			Tap(EKeys::Gamepad_FaceButton_Left);
			Check(Save.PickedMap == Was, TEXT("and goes round all three"));
		}
		break;
	case 41:
		Tap(EKeys::Gamepad_DPad_Right);
		Check(UI->GetSelected() == TEXT("Bulwark") && UI->GetChosen() == "Pip", TEXT("moving on does not change the selected clanker"));
		Shot(TEXT("04_selected_pad"));
		break;
	case 42:
		Check(
			Click(TEXT("Hoarder")) && UI->GetChosen() == "Hoarder" && Game->GetPhase() == EScrapPhase::MainMenu, TEXT("a character can be clicked"));
		break;
	case 43: Check(Click(TEXT("Overhead")) && !Save.bStartFirstPerson, TEXT("overhead can be chosen")); break;
	case 44: Check(Click(TEXT("First person")) && Save.bStartFirstPerson, TEXT("first person can be chosen")); break;
	case 45: Check(Click(TEXT("Never ending")) && Save.Mode == EScrapMode::NeverEnding, TEXT("never ending can be chosen")); break;
	case 46:
	{
		const TSharedPtr<SWidget> Start = UI->FindButton(TEXT("Start run"));
		const FGeometry& Whole = UI->GetCachedGeometry();
		const float Low =
			Start ? Whole.AbsoluteToLocal(Start->GetCachedGeometry().LocalToAbsolute(Start->GetCachedGeometry().GetLocalSize())).Y : 0.f;
		Check(Start && Low > 0.f && Low <= Whole.GetLocalSize().Y,
			FString::Printf(TEXT("the start button is on the screen (%.0f of %.0f)"), Low, Whole.GetLocalSize().Y));
		Shot(TEXT("04_characters"));
		break;
	}
	case 47: Check(Click(TEXT("20 rounds")) && Save.Mode == EScrapMode::Rounds, TEXT("20 rounds can be chosen")); break;
	case 48:
		Check(Click(TEXT("Difficulty 3")) && UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 2, TEXT("a difficulty can be clicked"));
		break;
	case 49:
		Shot(TEXT("04_difficulty"));
		Check(Click(TEXT("Map ") + UScrapBalance::Get().Maps[(FMath::Max(0, StartMap) + 1) % 3].DisplayName) &&
				Game->GetMapIndex() == (FMath::Max(0, StartMap) + 1) % 3 && UI->GetPage() == EScrapPage::Characters,
			TEXT("a map can be clicked on the clanker screen"));
		break;
	case 50:
		Check(Click(TEXT("Map ") + UScrapBalance::Get().Maps[FMath::Max(0, StartMap)].DisplayName) && Game->GetMapIndex() == FMath::Max(0, StartMap),
			TEXT("and changed back"));
		Tap(EKeys::Gamepad_RightShoulder);
		Check(UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 3, TEXT("RB raises the difficulty"));
		break;
	case 51:
		Tap(EKeys::One);
		Check(UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 0, TEXT("number keys pick a difficulty"));
		break;
	// Left and right with a controller follow the rows on the screen, also across a wide gap.
	case 52: Click(TEXT("First person")); break;
	case 53: Tap(EKeys::Gamepad_DPad_Right); break; // this push only shows where you are
	case 54:
	{
		auto Goes = [&](const FKey& Key, const TCHAR* To)
		{
			Tap(Key);
			Check(UI->GetSelected() == To, FString::Printf(TEXT("%s goes to %s (%s)"), *Key.ToString(), To, *UI->GetSelected()));
		};
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Overhead"));
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Me"));
		Goes(EKeys::Gamepad_DPad_Left, TEXT("Overhead"));
		Tap(EKeys::Gamepad_DPad_Down);
		if (UI->GetSelected() != TEXT("Back")) Goes(EKeys::Gamepad_DPad_Left, TEXT("Back"));
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Start run"));
		Goes(EKeys::Gamepad_DPad_Left, TEXT("Back"));
		break;
	}
	case 55: Tap(EKeys::One); break; // back to the keyboard
	case 56:
		Check(Click(TEXT("Start run")) && Game->GetPhase() == EScrapPhase::Combat && Run->CharacterId == "Hoarder",
			TEXT("Start run plays the chosen character"));
		Check(Player->IsFirstPerson(), TEXT("the view that was chosen is used"));
		if (Game->GetPhase() != EScrapPhase::Combat) Game->StartRun();
		break;
	default: break;
	}
}

/** Takes the first choice, and checks that the fight really waits. */
void AScrapBot::TickLevelUp()
{
	if (Step == 0)
	{
		TimeAtLevelUp = Game->GetEndlessTime();
		++Step;
		Check(PC->IsPaused() || LevelsPicked > 0, TEXT("a level up stops the clock"));
	}
	if (!PC->IsPaused()) Check(false, TEXT("the game stays paused while picking"));
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	if (bTour && Step == 1)
	{
		Shot(Game->IsEndless() ? TEXT("10_levelup_endless") : TEXT("10_levelup"));
		Step = 2;
		StepTime = 0.f;
		return;
	}
	StepTime = 0.f;
	if (LevelsPicked == 0 && !bPausedLevelUp)
	{
		bPausedLevelUp = true;
		Tap(EKeys::Escape);
		Check(PC->IsPauseMenuOpen(), TEXT("Escape pauses the level up screen"));
		Tap(EKeys::Escape);
		Check(!PC->IsPauseMenuOpen() && PC->IsPaused() && Game->GetPhase() == EScrapPhase::LevelUp, TEXT("and goes back to it"));
		return;
	}
	if (!bRerolledLevelUp)
	{
		int32 Cost = Run->GetLevelRerollCost();
		Run->Bolts = FMath::Max(Run->Bolts, Cost);
		int32 Had = Run->Bolts;
		if (bTour)
		{
			// One press of Y, and keeping it down does not reroll again.
			if (HeldSince == 0.0)
			{
				HeldBolts = Had;
				HeldCost = Cost;
				HeldSince = FPlatformTime::Seconds();
				Hold(EKeys::Gamepad_FaceButton_Top, true);
				return;
			}
			if (FPlatformTime::Seconds() - HeldSince < 1.3) return;
			Hold(EKeys::Gamepad_FaceButton_Top, false);
			HeldSince = 0.0;
			Had = HeldBolts;
			Cost = HeldCost;
		}
		else
			Tap(EKeys::R);
		if (Run->Bolts == Had) return; // the screen ignores input for a moment
		bRerolledLevelUp = true;
		Check(
			Run->Bolts == Had - Cost && Run->LevelChoices.Num() == 3 && Run->GetLevelRerollCost() > Cost && Game->GetPhase() == EScrapPhase::LevelUp,
			TEXT("a level up can be rerolled for bolts"));
		return;
	}
	if (Run->LevelChoices.Num() != 3)
	{
		Check(false, TEXT("three choices are offered"));
		return;
	}
	int32 Pick = 0;
	auto Gain = [this](int32 i) { return WorthOfMod(*Run, Run->LevelChoices[i].Mod, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())); };
	if (!bTour)
		for (int32 i = 1; i < 3; ++i)
			if (Gain(i) > Gain(Pick)) Pick = i;
	const FScrapStatMod Mod = Run->LevelChoices[Pick].Mod;
	const float Before = Run->GetStat(Mod.Stat);
	const int32 Pending = Run->PendingLevels;
	if (bTour)
		Click(TEXT("Pick 1"));
	else
		Tap(Pick == 0 ? EKeys::One : Pick == 1 ? EKeys::Two : EKeys::Three);
	if (Run->PendingLevels == Pending) return; // the screen ignores input for a moment
	if (LevelsPicked++ == 0)
		Check(Run->GetStat(Mod.Stat) == Before + Mod.Amount && Run->PendingLevels == Pending - 1, TEXT("picking a level up raises that stat"));
	if (Game->GetEndlessTime() != TimeAtLevelUp) Check(false, TEXT("the clock waits"));
}

void AScrapBot::TickSpecialPick()
{
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	StepTime = 0.f;
	if (Step == 0)
	{
		Step = 1;
		const TArray<FName>& C = Run->SpecialChoices;
		Check(Run->Special.IsNone() && C.Num() == 3 && TSet<FName>(C).Num() == 3 &&
				(Game->GetRound() == UScrapBalance::Get().SpecialRound || Game->GetMode() == EScrapMode::NeverEnding),
			TEXT("three different specials to choose from after round 10"));
	}
	const int32 Pick = WantsWhichSpecial();
	const FName Want = Run->SpecialChoices[Pick];
	if (Pick == 0 && !Has(Patient))
		Tap(EKeys::Gamepad_FaceButton_Bottom);
	else
		Tap(Pick == 0 ? EKeys::One : Pick == 1 ? EKeys::Two : EKeys::Three);
	if (Game->GetPhase() == EScrapPhase::Special) return; // the screen ignores input for a moment
	Check(Run->Special == Want, TEXT("the special you choose is yours"));
	if (!OnlySpecial.IsNone()) Run->Special = OnlySpecial == "no" ? NAME_None : OnlySpecial;
}

/** Keeps the first box, recycles the second, and so on. */
void AScrapBot::TickLoot()
{
	if (!PC->IsPaused()) Check(false, TEXT("the game stays paused while a box is open"));
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	StepTime = 0.f;
	if (bTour && Step == 0)
	{
		Shot(BoxesOpened == 0 ? TEXT("19_mystery_box") : TEXT("19_mystery_box2"));
		Step = 1;
		return;
	}
	if (Run->bNoPauses) Check(false, TEXT("no box stops the fight in endless after a win"));
	if (constexpr int32 Num = static_cast<int32>(EScrapStat::Count); bTour && BoxesOpened == 0 && LootTip <= Num + 1)
	{
		// The popup of every stat has to be in sight, beside the item.
		const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
		auto Row = [](int32 i) { return TEXT("Stat ") + StaticEnum<EScrapStat>()->GetNameStringByValue(i); };
		if (LootTip == 0) Tap(EKeys::Gamepad_DPad_Down); // only shows where you are
		if (LootTip >= 2)
		{
			const FString Name = Row(LootTip - 2);
			if (UI->FindButton(Name)) Check(UI->GetTip() == Name && UI->IsTipInSight(), TEXT("the popup at a mystery box is in sight: ") + Name);
			if (LootTip == 2 || LootTip == Num / 2 || LootTip == Num + 1) Shot(FString::Printf(TEXT("19_mystery_box_tip%d"), LootTip));
		}
		if (LootTip >= 1 && LootTip <= Num) UI->SelectForTest(Row(LootTip - 1));
		++LootTip;
		StepTime = 1.f;
		return;
	}
	if (bTour && HeldSince > 0.0)
	{
		// Recycling takes a moment of holding Y.
		if (FPlatformTime::Seconds() - HeldSince < 0.8)
		{
			if (FPlatformTime::Seconds() - HeldSince > 0.1) Shot(TEXT("19_mystery_box_hold"));
			return;
		}
		Hold(EKeys::Gamepad_FaceButton_Top, false);
		HeldSince = 0.0;
		Check(Run->PendingBoxes == HeldCost - 1 && Run->Bolts > HeldBolts, TEXT("a mystery box is recycled by holding Y"));
		++BoxesOpened;
		return;
	}
	const int32 Pending = Run->PendingBoxes, Bolts = Run->Bolts, Value = Run->GetRecycleValue();
	const FName Item = Run->LootItem;
	const int32 Have = Run->Items.FindRef(Item);
	bool bKeep = BoxesOpened % 2 == 0;
	if (Has(Boxes))
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Item))
			bKeep = WorthOfItem(*Run, *I, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())) *
					(1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run->ShopRound - 1)) >
				0.45f * Value;
	if (bTour && !bKeep && BoxesOpened < 2)
	{
		Tap(EKeys::Gamepad_FaceButton_Top);
		if (!bPadAtBox)
		{
			bPadAtBox = true;
			return;
		} // the first press only takes over from the mouse
		Check(Run->PendingBoxes == Pending, TEXT("a short press of Y does not recycle"));
		HeldCost = Pending;
		HeldBolts = Bolts;
		HeldSince = FPlatformTime::Seconds();
		// The last box ends this screen, so that is checked in the shop.
		PC->GetInterface()->SelectForTest(TEXT("Stat MaxHP")); // it works from a stat as well
		Hold(EKeys::Gamepad_FaceButton_Top, true);
		return;
	}
	if (bTour && bKeep && BoxesOpened == 0)
	{
		PC->GetInterface()->SelectForTest(TEXT("Stat MaxHP"));
		Tap(EKeys::Gamepad_FaceButton_Bottom);
	} // A on a stat takes the item
	else if (bTour && !bKeep)
		Tap(EKeys::Two);
	else if (bTour)
		Click(TEXT("Take it"));
	else
		Tap(bKeep ? EKeys::One : EKeys::Two);
	if (Run->PendingBoxes == Pending) return; // the screen ignores input for a moment
	if (BoxesOpened++ < 2)
		Check(bKeep ? Run->Items.FindRef(Item) >= Have + 1 : Run->Bolts == Bolts + Value && Value > 0,
			bKeep ? TEXT("the item in a mystery box can be kept") : TEXT("or recycled for bolts"));
}

/** Uses every shop button once, then jumps to the next stop. */
/** Goes through the shop like a player would, one step at a time. --Step does a step again. */
void AScrapBot::TickTourShop()
{
	if (Step == 0 && HeldSince > 0.0)
	{
		HeldSince = 0.0;
		++BoxesOpened;
		Check(Run->PendingBoxes == HeldCost - 1, TEXT("the last mystery box is recycled by holding Y"));
	}
	if (StepTime < 1.2f) return;
	StepTime = 0.f;
	if (Game->GetRound() > 1 && Step > 0 && Step < 40) Step = 40;
	const int32 Part = Step++;
	if (Part < 7)
		TourShopCards(Part);
	else if (Part < 18)
		TourShopPad(Part);
	else if (Part < 35)
		TourShopLists(Part);
	else
		TourShopLeave(Part);
}

/** Steps 0 to 6: cards, rerolls, weapons and selling. */
void AScrapBot::TourShopCards(int32 Part)
{
	const int32 Round = Game->GetRound();
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	switch (Part)
	{
	case 0:
		Check(Run->Bolts > 0, FString::Printf(TEXT("earned bolts by shop %d (%d)"), Round, Run->Bolts));
		Shot(FString::Printf(TEXT("shop%02d"), Round));
		break;
	case 1:
		Run->Bolts = 5000;
		Check(Run->GetRoundDamage() > 0.f && Run->Weapons[0].bFought, TEXT("the shop knows what each weapon did"));
		Run->Weapons = { { "RivetGun", 1, 812.f, 14, true }, { "RivetGun", 1, 655.f, 9, true }, { "SawSlinger", 2 } };
		Check(Click(TEXT("Lock 1")) && Run->Offers[0].bLocked, TEXT("a card can be locked"));
		break;
	case 2:
	{
		const FName Kept = Run->Offers[0].Id;
		const int32 Before = Run->Bolts, Cost = Run->GetRerollCost();
		Check(Click(TEXT("Reroll")) && Run->Bolts == Before - Cost && Run->Offers[0].Id == Kept, TEXT("Reroll charges and keeps the locked card"));
		break;
	}
	case 3:
		if (HeldSince == 0.0)
		{
			Shot(TEXT("shop01_locked"));
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (FPlatformTime::Seconds() - HeldSince < 1.0)
		{
			// Pointing at a weapon you hold shows its numbers.
			if (const TSharedPtr<SWidget> Sell = PC->GetInterface()->FindButton(TEXT("Sell 1")))
			{
				const FVector2D At = FVector2D(Sell->GetCachedGeometry().LocalToAbsolute(Sell->GetCachedGeometry().GetLocalSize() * 0.5f));
				for (int32 i = 0; i < 6; ++i)
					FSlateApplication::Get().ProcessMouseMoveEvent(FPointerEvent(
						0, At + FVector2D(i % 2 * 4, 0), At + FVector2D((i + 1) % 2 * 4, 0), {}, EKeys::Invalid, 0, FModifierKeysState()));
			}
			--Step;
			break;
		}
		HeldSince = 0.0;
		Check(
			PC->GetInterface()->GetTip().StartsWith(TEXT("Gun 1 ")), TEXT("pointing at a weapon shows its numbers: ") + PC->GetInterface()->GetTip());
		Shot(TEXT("shop01_weapon"));
		break;
	case 4:
		// Left and right stay in the row of weapons, whichever of the two can be combined.
		if (GunPart < 3)
		{
			const FScrapOwnedWeapon Gun = Run->Weapons[GunPart == 2 ? 1 : 0], Saw = Run->Weapons[GunPart == 0 ? 2 : GunPart == 1 ? 1 : 0];
			auto Goes = [this, &UI](const TCHAR* From, const FKey& Key, const TCHAR* Number)
			{
				UI->SelectForTest(From);
				Tap(Key);
				Check(UI->GetSelected() == FString(TEXT("Sell ")) + Number || UI->GetSelected() == FString(TEXT("Combine ")) + Number,
					FString::Printf(TEXT("from %s to the weapon beside it (%s)"), From, *UI->GetSelected()));
			};
			if (GunPart == 0)
			{
				Run->Weapons = { Gun, Saw, Gun };
				Tap(EKeys::Gamepad_DPad_Right);
			}
			else if (GunPart == 1)
			{
				Goes(TEXT("Combine 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Goes(TEXT("Sell 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Goes(TEXT("Sell 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Run->Weapons = { Saw, Gun, Gun };
			}
			else
			{
				Goes(TEXT("Combine 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Goes(TEXT("Sell 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Goes(TEXT("Sell 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Run->Weapons = { Gun, Gun, Saw };
			}
			UI->Rebuild();
			++GunPart;
			--Step;
			break;
		}
		Check(Click(TEXT("Combine 1")) && Run->Weapons.Num() == 2 && Run->Weapons[0].Tier == 2, TEXT("two weapons combine"));
		break;
	case 5: // selling takes 0.3 seconds of holding the button
		if (SellPart < 12)
		{
			// With a controller first: letting go too soon sells nothing, and the popup of the weapon stays where it is.
			if (SellPart == 0)
				Tap(EKeys::Gamepad_DPad_Down); // only shows where you are
			else if (SellPart < 8)
			{
				if (!UI->GetSelected().StartsWith(TEXT("Sell ")))
					Tap(UI->GetSelected().StartsWith(TEXT("Buy")) ? EKeys::Gamepad_DPad_Down : EKeys::Gamepad_DPad_Left);
			}
			else if (SellPart == 8)
			{
				Check(UI->GetSelected().StartsWith(TEXT("Sell ")) && UI->GetTip().StartsWith(TEXT("Gun ")),
					TEXT("a controller gets to a weapon: ") + UI->GetSelected() + TEXT(", ") + UI->GetTip());
				Hold(EKeys::Gamepad_FaceButton_Bottom, true);
				HeldSince = FPlatformTime::Seconds();
			}
			else if (SellPart == 9)
			{
				// Long enough to reroll, but not to sell, also on a slow frame.
				if (FPlatformTime::Seconds() - HeldSince < 0.17)
				{
					StepTime = 1.15f;
					--Step;
					break;
				}
				HeldSince = 0.0;
				Hold(EKeys::Gamepad_FaceButton_Bottom, false);
				Check(Run->Weapons.Num() == 2, TEXT("letting go of A too soon does not sell"));
			}
			else if (SellPart == 11)
			{
				Check(UI->GetTip().StartsWith(TEXT("Gun ")) && Run->Weapons.Num() == 2, TEXT("and the popup is still there"));
				Shot(TEXT("shop01_sell_pad"));
			}
			++SellPart;
			StepTime = SellPart < 12 ? 0.6f : 0.f; // quickly
			--Step;
			break;
		}
		if (HeldSince == 0.0) // the controller is still on the Sell button
		{
			Hold(EKeys::Gamepad_FaceButton_Bottom, true);
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (HeldSince > 1.0)
		{
			if (FPlatformTime::Seconds() - HeldSince < 0.8)
			{
				// Saving a picture takes longer than the hold itself, so it is taken here, where the weapon may be sold.
				if (FPlatformTime::Seconds() - HeldSince > 0.08) Shot(TEXT("shop01_hold"));
				StepTime = 1.15f;
				--Step;
				break;
			}
			Hold(EKeys::Gamepad_FaceButton_Bottom, false);
			Check(Run->Weapons.Num() == 1, TEXT("a weapon can be sold by holding A"));
			Run->Weapons.Add(FScrapOwnedWeapon(Run->Weapons[0])); // another one for the mouse
			PC->SetUsingPad(false);
			HeldSince = 1.0;
			--Step;
			break;
		}
		HeldSince = 0.0;
		Check(Click(TEXT("Sell 2")) && Run->Weapons.Num() == 1, TEXT("one click with the mouse sells a weapon"));
		break;
	case 6:
	{
		const int32 Before = Run->Bolts, Price = Run->Offers[0].Price;
		Check(Click(TEXT("Buy 1")) && Run->Offers[0].bSold && Run->Bolts == Before - Price, TEXT("a card can be bought"));
		break;
	}
	}
}

/** Steps 7 to 17: the same with a controller. */
void AScrapBot::TourShopPad(int32 Part)
{
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	switch (Part)
	{
	case 7: Shot(TEXT("shop01_bought")); break;
	case 8: Tap(EKeys::Gamepad_DPad_Right); break;
	case 9:
	{
		const FString Before = PC->GetInterface()->GetSelected();
		Tap(EKeys::Gamepad_DPad_Right);
		Check(!Before.IsEmpty() && PC->GetInterface()->GetSelected() != Before, TEXT("the d-pad moves through the shop"));
		Shot(TEXT("shop01_controller"));
		break;
	}
	case 10:
	{
		FString What, Number;
		UI->GetSelected().Split(TEXT(" "), &What, &Number);
		const int32 Card = FCString::Atoi(*Number) - 1;
		if (!Run->Offers.IsValidIndex(Card))
		{
			Check(false, TEXT("a card is selected: ") + UI->GetSelected());
			break;
		}
		const int32 Had = Run->Bolts;
		const bool bWas = Run->Offers[Card].bLocked;
		Tap(EKeys::Gamepad_FaceButton_Left);
		Check(Run->Offers[Card].bLocked != bWas && Run->Bolts == Had, TEXT("X locks the card you are on"));
		Tap(EKeys::Gamepad_FaceButton_Left);
		Check(Run->Offers[Card].bLocked == bWas, TEXT("and unlocks it"));
		Tap(EKeys::Gamepad_FaceButton_Left);
		break;
	}
	case 11: Shot(TEXT("shop01_locked_pad")); break;
	case 12:
	{
		if (HeldSince == 0.0)
		{
			HeldBolts = Run->Bolts;
			HeldCost = Run->GetRerollCost();
			Tap(EKeys::Gamepad_FaceButton_Top);
			Hold(EKeys::Gamepad_FaceButton_Top, true);
			HeldSince = FPlatformTime::Seconds();
			Check(Run->Bolts == HeldBolts, TEXT("a short press of Y does not reroll"));
			StepTime = 0.95f; // look again halfway
			--Step;
			break;
		}
		if (const double For = FPlatformTime::Seconds() - HeldSince; For < 1.3)
		{
			if (For < 0.07) Check(Run->Bolts == HeldBolts, TEXT("a moment of Y does not reroll either"));
			--Step;
			break;
		}
		Hold(EKeys::Gamepad_FaceButton_Top, false);
		HeldSince = 0.0;
		Check(HeldCost > 0 && Run->Bolts == HeldBolts - HeldCost, TEXT("holding Y rerolls once"));
		const TArray<FScrapOffer> Shelf = Run->Offers;
		Tap(EKeys::Escape);
		Check(PC->IsPauseMenuOpen() && PC->IsPaused(), TEXT("Escape pauses the shop"));
		Tap(EKeys::Escape);
		Check(!PC->IsPauseMenuOpen() && !PC->IsPaused() && Game->GetPhase() == EScrapPhase::Shop && Run->Offers.Num() == Shelf.Num() &&
				Run->Offers[0].Id == Shelf[0].Id,
			TEXT("and the shop is the same after"));
		break;
	}
	case 13: Tap(EKeys::Gamepad_DPad_Up); break; // Escape was the keyboard, so this push only shows where you are
	case 14: Check(!UI->GetSelected().StartsWith(TEXT("Lock")), TEXT("the controller never stops on a lock")); break;
	case 15:
	case 16:
	{
		// The first time there is more to buy, the second time everything else is too dear.
		const bool bLast = Part == 16;
		if (!bLast) UI->SelectForTest(TEXT("Buy 5")); // the last card, so the closest one is to its left
		const int32 Card = FCString::Atoi(*UI->GetSelected().RightChop(4)) - 1, Num = Run->Offers.Num();
		// The shop ignores a second purchase for a quarter of a second.
		if (bLast && FPlatformTime::Seconds() - HeldSince < 0.3)
		{
			--Step;
			break;
		}
		if (!UI->GetSelected().StartsWith(TEXT("Buy")) || !Run->Offers.IsValidIndex(Card))
		{
			HeldSince = 0.0;
			Check(false, TEXT("Buy is selected: ") + UI->GetSelected());
			break;
		}
		if (bLast)
		{
			for (int32 i = 0; i < Num; ++i)
				if (i != Card) Run->Offers[i].Price = 9999;
			Run->Bolts = Run->Offers[Card].Price + Run->GetRerollCost();
		}
		FString Want = TEXT("Reroll");
		if (!bLast)
			for (int32 i = Card - 1; i >= 0; --i)
				if (!Run->Offers[i].bSold)
				{
					Want = FString::Printf(TEXT("Buy %d"), i + 1);
					break;
				}
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(Run->Offers[Card].bSold && UI->GetSelected() == Want,
			FString::Printf(TEXT("after buying, the selection goes to %s (%s)"), *Want, *UI->GetSelected()));
		if (UI->GetSelected().StartsWith(TEXT("Buy")))
		{
			const int32 Left = Run->Bolts;
			Tap(EKeys::Gamepad_FaceButton_Bottom);
			Check(Run->Bolts == Left, TEXT("a second press right after buying does nothing"));
		}
		HeldSince = bLast ? 0.0 : FPlatformTime::Seconds();
		break;
	}
	case 17:
	{
		// The selection is on Reroll now, where A has to be held as well.
		if (HeldSince == 0.0)
		{
			Run->Bolts += 1000;
			HeldBolts = Run->Bolts;
			HeldCost = Run->GetRerollCost();
			Tap(EKeys::Gamepad_FaceButton_Bottom);
			Check(UI->GetSelected() == TEXT("Reroll") && Run->Bolts == HeldBolts, TEXT("one press of A on Reroll does nothing"));
			Hold(EKeys::Gamepad_FaceButton_Bottom, true);
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (FPlatformTime::Seconds() - HeldSince < 1.3)
		{
			--Step;
			break;
		}
		Hold(EKeys::Gamepad_FaceButton_Bottom, false);
		HeldSince = 0.0;
		Check(HeldCost > 0 && Run->Bolts == HeldBolts - HeldCost, TEXT("holding A on Reroll rerolls once"));
		int32 Given = 0;
		for (const FScrapItemDef& I : UScrapBalance::Get().Items)
		{
			if (!I.Map.IsNone() || I.bNeedsChicken || I.Perk == EScrapPerk::StartHurt || Given >= 14) continue;
			FScrapOffer O;
			O.Id = I.Id;
			O.Tier = I.Tier;
			for (int32 n = Given++ < 2 ? 0 : 1; n < 2; ++n) Run->Grant(O);
		}
		UI->ShowNotice(FString());
		break;
	}
	}
}

/** Steps 18 to 34: the lists of stats and items, and their popups. */
void AScrapBot::TourShopLists(int32 Part)
{
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	auto Stick = [](float Up)
	{ FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_RightY, FModifierKeysState(), 0, false, 0, 0, Up)); };
	switch (Part)
	{
	case 18: Stick(-1.f); break;
	case 19:
	{
		Stick(0.f);
		const float Was = UI->GetStatScroll();
		Check(Was > 20.f && !UI->GetSelected().StartsWith(TEXT("Stat ")),
			FString::Printf(TEXT("the right stick scrolls the stats from anywhere in the shop (%.0f, on %s)"), Was, *UI->GetSelected()));
		// The mouse wheel does too, here over the button that starts the round.
		const TSharedPtr<SWidget> Over = UI->FindButton(TEXT("Next round"));
		const FVector2D At = FVector2D(Over->GetCachedGeometry().LocalToAbsolute(Over->GetCachedGeometry().GetLocalSize() * 0.5f));
		FSlateApplication::Get().ProcessMouseWheelOrGestureEvent(FPointerEvent(0, At, At, {}, EKeys::Invalid, 1.f, FModifierKeysState()), nullptr);
		Check(UI->GetStatScroll() < Was, FString::Printf(TEXT("and so does the mouse wheel (%.0f to %.0f)"), Was, UI->GetStatScroll()));
		Shot(TEXT("shop01_items"));
		break;
	}
	case 20:
	{
		// An empty spot in the corner. The game behind the menu gets the keys, until the menu takes them back.
		FSlateApplication& App = FSlateApplication::Get();
		const FVector2D At = FVector2D(UI->GetCachedGeometry().LocalToAbsolute(FVector2D(12, UI->GetCachedGeometry().GetLocalSize().Y - 12)));
		App.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 3), {}, EKeys::Invalid, 0, FModifierKeysState()));
		App.ProcessMouseButtonDownEvent(
			nullptr, FPointerEvent(0, At, At, { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		App.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, {}, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		Check(App.GetUserFocusedWidget(0) != UI, TEXT("a click on an empty spot takes the keys from the menu"));
		break;
	}
	case 21:
		Check(FSlateApplication::Get().GetUserFocusedWidget(0) == UI, TEXT("and the menu takes them back"));
		Tap(EKeys::Gamepad_DPad_Up);
		break; // this push only shows where you are
	case 22:
	{
		const FString Before = UI->GetSelected();
		Tap(EKeys::Gamepad_DPad_Left);
		Check(PC->IsUsingPad() && !Before.IsEmpty() && UI->GetSelected() != Before, TEXT("so the controller still works after that click"));
		break;
	}
	case 23: Check(Click(TEXT("Items")) && UI->GetPage() == EScrapPage::Items, TEXT("a click on the items opens the big list")); break;
	case 24: Shot(TEXT("shop01_all_items")); break;
	case 25:
		Tap(EKeys::Gamepad_FaceButton_Right);
		Check(UI->GetPage() == EScrapPage::None && Game->GetPhase() == EScrapPhase::Shop && UI->GetSelected() == TEXT("Items"),
			TEXT("B goes back to the shop"));
		break;
	case 26: break; // a screen ignores presses for its first moment
	case 27:
		Tap(EKeys::Gamepad_FaceButton_Right);
		Check(UI->GetPage() == EScrapPage::Items, TEXT("B opens the items too"));
		break;
	case 28:
		Tap(EKeys::Escape);
		Check(UI->GetPage() == EScrapPage::None && !PC->IsPauseMenuOpen(), TEXT("Escape closes them"));
		break;
	// A stat at its max, a card with more of it, and the stats list.
	case 29:
	{
		Run->AddStat(EScrapStat::Harvest, 100.f);
		FScrapOffer& O = Run->Offers[1];
		O = FScrapOffer();
		O.Id = "UpHarvest";
		O.Price = 25;
		UI->ShowNotice(FString());
		Tap(EKeys::Gamepad_DPad_Up); // only shows where you are
		break;
	}
	case 30:
		for (int32 i = 0; i < 4 && !UI->GetSelected().StartsWith(TEXT("Stat ")); ++i)
			Tap(UI->GetSelected().StartsWith(TEXT("Buy")) ? EKeys::Gamepad_DPad_Down : EKeys::Gamepad_DPad_Left);
		Check(UI->GetSelected().StartsWith(TEXT("Stat ")), TEXT("a controller gets to the stats: ") + UI->GetSelected());
		for (int32 i = 0; i < 25 && UI->GetSelected() != TEXT("Stat Harvest"); ++i) Tap(EKeys::Gamepad_DPad_Down);
		break;
	case 31:
		Check(UI->GetTip() == TEXT("Stat Harvest") && UI->GetStatScroll() > 20.f,
			FString::Printf(TEXT("the list follows and explains the stat (%s, %.0f)"), *UI->GetTip(), UI->GetStatScroll()));
		Shot(TEXT("shop01_stats"));
		break;
	case 32: // the first move only takes over from the controller, which draws the screen again
	case 33:
	{
		const TSharedPtr<SWidget> Row = UI->FindButton(TEXT("Stat Salvage"));
		const FVector2D At = FVector2D(Row->GetCachedGeometry().LocalToAbsolute(Row->GetCachedGeometry().GetLocalSize() * 0.5f));
		for (int32 i = 0; i < 6; ++i)
			FSlateApplication::Get().ProcessMouseMoveEvent(
				FPointerEvent(0, At + FVector2D(i % 2 * 4, 0), At + FVector2D((i + 1) % 2 * 4, 0), {}, EKeys::Invalid, 0, FModifierKeysState()));
		break;
	}
	case 34: Check(!PC->IsUsingPad() && UI->GetTip() == TEXT("Stat Salvage"), TEXT("pointing at a stat explains it: ") + UI->GetTip()); break;
	}
}

/** Steps 35 and up: the last card, then on to the next stop of the tour. */
void AScrapBot::TourShopLeave(int32 Part)
{
	const int32 Round = Game->GetRound();
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	switch (Part)
	{
	case 35:
		// Buying the last card fills the shop up again for free.
		if (HeldSince == 0.0)
		{
			for (FScrapOffer& O : Run->Offers)
			{
				O.bSold = true;
				O.bLocked = false;
			}
			Run->Offers[0] = FScrapOffer();
			Run->Offers[0].Id = "UpDamage";
			Run->Offers[0].Price = 5;
			Run->TellShelf();
			Run->Bolts = 5;
			UI->ShowNotice(FString());
			HeldSince = 1.0;
			--Step;
			break;
		}
		if (HeldSince == 1.0)
		{
			Check(Click(TEXT("Buy 1")) && Run->Bolts == 0 && !Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.bSold; }),
				TEXT("buying the last card brings new ones for free"));
			HeldSince = 2.0;
			--Step;
			break;
		}
		HeldSince = 0.0;
		if (FParse::Param(FCommandLine::Get(), TEXT("ScrapBotQuick")))
		{
			Finish(TEXT("QUICK TOUR DONE"));
			return;
		}
		Check(Click(TEXT("Next round")) && Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == Round + 1,
			TEXT("the next round starts")); // then jump ahead
	// fall through
	default:
	{
		int32 Next = 20;
		for (const int32 Stop : TourStops)
			if (Stop > Round)
			{
				Next = Stop;
				break;
			}
		const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
		UScrapSave::Get().bStartFirstPerson = Next != 5 && Next != 13;
		UScrapSave::Get().PickedDifficulty = UScrapBalance::Get().DifficultyLevels.Last().Id; // to see everything
		Game->StartRunAt(Next, All[Next % All.Num()].Id);
		Check(Game->GetLevelIndex() == UScrapBalance::Get().DifficultyLevels.Num() - 1, TEXT("the run uses the chosen difficulty"));
		Run->Special = UScrapBalance::Get().Specials[Next / 4 % UScrapBalance::Get().Specials.Num()].Id; // 5, 9, 13, 17 and 20 each show another
		break;
	}
	}
}

void AScrapBot::TickPlainShop()
{
	if (StepTime < 0.3f) return;
	StepTime = 0.f;
	if (Step++ == 0)
	{
		// Hurt badly last round: buy safety. Hardly touched: buy damage.
		if (Has(Adapts)) Care = LowestHP < 0.3f ? 1.4f : LowestHP > 0.7f ? 0.8f : 1.f;
		Saver = Has(Saves) ? 1.4f : 1.f;
		if (!bTrial) SpendWisely(*Run);
		return;
	}
	if (bPictures && Step < 6)
	{
		Shot(FString::Printf(TEXT("shop%02d"), Game->GetRound()));
		return;
	}
	const int32 Round = Game->GetRound();
	Tap(EKeys::Enter);
	if (bNever)
		Check(Game->GetPhase() == EScrapPhase::Combat && Game->IsEndless(), TEXT("leaving the only shop starts the fight"));
	else if (Game->GetPhase() != EScrapPhase::Combat || Game->GetRound() != Round + 1)
		Check(false, TEXT("Enter starts the next round"));
}

/** Opens and uses the pause menu once. True while it is busy doing so. */
bool AScrapBot::PlayPauseMenu()
{
	if (PauseStep >= (bTour ? 160 : 100) || bDie || (PauseStep == 0 && PhaseTime < 4.f)) return false;
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	switch (PauseStep++)
	{
	case 0:
		ReleaseAll();
		Tap(EKeys::Escape);
		break;
	// A level up can come in the very same frame and win. Then try again, but not forever.
	case 10:
		if (!PC->IsPauseMenuOpen() && ++PauseRetries <= 3) PauseStep = 0;
		break;
	// With a controller, up from the first button is the last one. A few frames apart, as the menu has to be drawn in between.
	case 12:
		if (bTour && !PC->IsUsingPad()) Tap(EKeys::Gamepad_DPad_Up);
		break; // this push only shows where you are
	case 14:
		if (bTour)
		{
			Check(UI->GetSelected().IsEmpty() || UI->GetSelected() == TEXT("Resume"), TEXT("the pause menu starts on Resume"));
			Tap(EKeys::Gamepad_DPad_Up);
		}
		break;
	case 16:
		if (bTour)
		{
			Check(UI->GetSelected() == TEXT("Main menu") && !UI->FindButton(TEXT("Quit game")),
				FString::Printf(TEXT("up from the top goes to the bottom (%s, controller %d)"), *UI->GetSelected(), PC->IsUsingPad()));
			Tap(EKeys::Gamepad_DPad_Down);
		}
		break;
	case 18:
		if (bTour) Check(UI->GetSelected() == TEXT("Resume"), TEXT("down from the bottom goes back to the top"));
		break;
	case 20:
		Check(PC->IsPauseMenuOpen() && PC->IsPaused(), TEXT("Escape pauses"));
		Check(!UI->FindButton(TEXT("Items")), TEXT("the items are only a button in the shop"));
		Shot(TEXT("05_pause"));
		break;
	case 22:
		if (bTour) Check(Click(TEXT("Help")) && UI->GetPage() == EScrapPage::Help, TEXT("Help opens from the pause menu"));
		break;
	case 24:
		if (bTour) Shot(TEXT("09_help_weapons"));
		break;
	case 26:
		if (bTour) Check(Click(TEXT("Items")), TEXT("Help shows items"));
		break;
	case 28:
		if (bTour) Shot(TEXT("09_help_items"));
		break;
	case 30:
		if (bTour) Check(Click(TEXT("Specials")), TEXT("Help shows specials"));
		break;
	case 32:
		if (bTour) Shot(TEXT("09_help_specials"));
		break;
	case 33:
		if (bTour) Check(Click(TEXT("Weapon sets")), TEXT("Help shows weapon sets"));
		break;
	case 35:
		if (bTour) Shot(TEXT("09_help_sets"));
		break;
	case 37:
		if (bTour) Check(Click(TEXT("Evil clankers")), TEXT("Help shows evil clankers"));
		break;
	case 39:
		if (bTour) Shot(TEXT("09_help_enemies"));
		break;
	case 40:
		if (bTour) Check(Click(TEXT("Clankers")), TEXT("Help shows the playable clankers"));
		break;
	case 42:
		if (bTour) Shot(TEXT("09_help_clankers"));
		break;
	case 44:
		if (bTour) Check(Click(TEXT("Strategy guide")), TEXT("Help shows the strategy guide"));
		break;
	case 45:
		if (bTour)
		{
			// Every page of the guide with a controller, and back around to the first.
			bool bAll = true;
			for (int32 i = 1; i <= 7; ++i)
			{
				Tap(EKeys::Gamepad_DPad_Right);
				bAll &= UI->GetHelpTab() == 6 && UI->GetGuidePage() == i % 7;
			}
			Check(bAll, TEXT("right turns the pages of the strategy guide"));
			Tap(EKeys::Gamepad_DPad_Left);
			Check(UI->GetHelpTab() == 6 && UI->GetGuidePage() == 6, TEXT("left turns them back"));
			Tap(EKeys::Gamepad_LeftShoulder);
			const int32 Before = UI->GetHelpTab();
			Tap(EKeys::Gamepad_RightShoulder);
			Check(Before == 5 && UI->GetHelpTab() == 6, TEXT("LB and RB switch the Help tabs"));
		}
		break;
	// The stick pushed down and a little sideways: it scrolls, and stays on the page.
	case 46:
		if (bTour)
		{
			if (HelpFrames == 0) Shot(TEXT("09_help_guide"));
			ScrapPad::FState S;
			const bool bPush = HelpFrames > 20 && HelpFrames < 60;
			if (bPush)
			{
				S.LY = -0.8f;
				S.LX = 0.4f;
			}
			ScrapPad::Feed(S);
			if (++HelpFrames < 64)
			{
				--PauseStep;
				break;
			}
			Check(UI->GetScroll() > 60.f && UI->GetHelpTab() == 6 && UI->GetGuidePage() == 6,
				FString::Printf(TEXT("a slanted stick only scrolls the guide (%.0f)"), UI->GetScroll()));
		}
		break;
	// The last Rare items are the ones whose text depends on the build.
	case 47:
		if (bTour) Check(Click(TEXT("Items")), TEXT("Help goes back to items"));
		break;
	case 48:
		if (bTour) UI->SetRarity(3);
		break;
	case 50:
		if (bTour) UI->ScrollHelp(100000.f);
		break;
	case 51:
		if (bTour) Shot(TEXT("09_help_rare"));
		break;
	case 53:
		if (bTour)
		{
			UI->SetRarity(0);
			Tap(EKeys::Escape);
			Check(UI->GetPage() == EScrapPage::None && PC->IsPauseMenuOpen(), TEXT("Help closes"));
		}
		break;
	case 54:
		if (bTour) Check(Click(TEXT("Settings")) && UI->GetPage() == EScrapPage::Settings, TEXT("Settings opens while paused"));
		break;
	case 56:
		if (bTour)
		{
			Tap(EKeys::Escape);
			Check(UI->GetPage() == EScrapPage::None && PC->IsPauseMenuOpen(), TEXT("Escape goes back one screen"));
			Check(UI->GetSelected() == TEXT("Settings"), TEXT("and lands on the button it left by"));
		}
		break;
	case 57:
		if (bTour) Check(Click(TEXT("Cheats")) && UI->GetPage() == EScrapPage::CheatWarning, TEXT("Cheats asks first"));
		break;
	case 58:
		if (bTour) Shot(TEXT("08_cheat_warning"));
		break;
	case 59:
		if (bTour)
			Check(Click(TEXT("Cancel")) && UI->GetPage() == EScrapPage::None && Game->CountsForStats(), TEXT("saying no keeps the run normal"));
		break;
	case 60:
		if (bTour) Check(Click(TEXT("Cheats")), TEXT("Cheats asks again"));
		break;
	case 61:
		if (bTour)
			Check(Click(TEXT("Enable cheats")) && UI->GetPage() == EScrapPage::Cheats && !Game->CountsForStats(),
				TEXT("enabling cheats opens them and stops the run counting"));
		break;
	case 62:
		if (bTour)
		{
			CheatBolts = Run->Bolts;
			Check(Click(TEXT("Unlimited money")) && Run->Bolts > 100000, TEXT("unlimited money fills your pocket"));
		}
		break;
	case 64:
		if (!bTour) break;
		Check(Click(TEXT("Unlimited health")) && Game->HasNoDamage(), TEXT("unlimited health turns on"));
		Game->HitPlayer(99999.f, FVector::ZeroVector);
		Check(Game->GetPhase() == EScrapPhase::Combat && Run->HP == Run->GetMaxHP(), TEXT("a huge hit does nothing"));
		break;
	case 66: Shot(TEXT("08_cheats")); break;
	case 68:
		if (!bTour) break;
		Click(TEXT("Unlimited health"));
		Check(!Game->HasNoDamage(), TEXT("unlimited health turns off"));
		break;
	case 69:
		if (bTour) Tap(EKeys::Gamepad_DPad_Down);
		break; // only shows where you are
	case 70:
		if (!bTour) break;
		UI->SelectForTest(TEXT("Unlimited health"));
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Give items"), TEXT("down from Unlimited health goes to Give items: ") + UI->GetSelected());
		Check(Click(TEXT("Unlimited money")) && Run->Bolts == CheatBolts, TEXT("your own bolts come back"));
		break;
	case 71:
	{
		if (!bTour) break;
		const float Before = Run->GetStat(EScrapStat::Damage);
		Check(Click(UScrapRun::StatName(EScrapStat::Damage) + TEXT(" +")) && Run->GetStat(EScrapStat::Damage) == Before + 10.f,
			TEXT("a stat can be raised"));
		Game->UndoStatCheats();
		Check(Run->GetStat(EScrapStat::Damage) == Before, TEXT("stat changes can be undone"));
		PC->SetUsingPad(false); // the next click would do this, and the screen it draws again would take the typing away
		break;
	}
	case 72:
		if (bTour) Check(Click(UScrapRun::StatName(EScrapStat::Armor) + TEXT(" value")), TEXT("a stat box can be clicked"));
		break;
	case 73:
		if (!bTour) break;
		for (const TCHAR C : FString(TEXT("77"))) FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
		Tap(EKeys::Enter);
		Check(Run->GetStat(EScrapStat::Armor) == 77.f,
			FString::Printf(TEXT("a stat can be typed in (armor is %.0f)"), Run->GetStat(EScrapStat::Armor)));
		Game->UndoStatCheats();
		break;
	case 63:
	{
		if (!bTour) break;
		const int32 Level = Run->Level, Waiting = Run->PendingLevels;
		const float Damage = Run->GetStat(EScrapStat::Damage);
		Check(
			Click(TEXT("Clanker level +")) && Run->Level == Level + 1 && Run->PendingLevels == Waiting && Run->GetStat(EScrapStat::Damage) == Damage,
			TEXT("the clanker level can be raised without upgrades"));
		break;
	}
	case 65:
		if (bTour) Check(Click(TEXT("Clanker level value")), TEXT("the level box can be clicked"));
		break;
	case 67:
		if (!bTour) break;
		for (const TCHAR C : FString(TEXT("25"))) FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
		Tap(EKeys::Enter);
		Check(Run->Level == 25 && Run->PendingLevels == 0, FString::Printf(TEXT("a level can be typed in (level is %d)"), Run->Level));
		Game->SetLevel(0);
		break;
	case 74:
		if (bTour) Check(Click(TEXT("Infinite ammo")) && Game->HasRapidFire(), TEXT("rapid fire turns on"));
		break;
	case 75:
		if (bTour)
			Check(Click(TEXT("Give items")) && UI->GetPage() == EScrapPage::Give, TEXT("Give items opens"));
		else
			Tap(EKeys::Escape);
		break;
	case 76:
		if (bTour)
		{
			TabClick(TEXT("Weapons"));
			GunsBefore = Run->Weapons;
		}
		break;
	case 77:
		if (bTour) Check(Click(TEXT("Tier IV")), TEXT("a tier can be picked"));
		break;
	case 78:
	{
		if (!bTour) break;
		const int32 Had = Run->Bolts;
		Check(Click(TEXT("Get Rivet Gun")) && Run->Weapons.Contains(FScrapOwnedWeapon{ "RivetGun", 4 }) && Run->Bolts == Had,
			TEXT("a weapon is given for free"));
		break;
	}
	case 79:
		if (bTour) Shot(TEXT("08_give"));
		break;
	case 80:
		if (bTour) TabClick(TEXT("Items"));
		break;
	case 81:
		if (bTour) Check(Click(TEXT("Get Thicker Plating")) && Run->Items.FindRef("UpPlating") > 0, TEXT("an item is given"));
		break;
	case 82:
		if (bTour)
		{
			Tap(EKeys::Gamepad_DPad_Down);
			Tap(EKeys::Gamepad_DPad_Down);
			Tap(EKeys::Gamepad_DPad_Down);
			Tap(EKeys::Gamepad_DPad_Down);
			Tap(EKeys::Gamepad_DPad_Down);
		}
		break;
	case 88:
		if (!bTour) break;
		Shot(TEXT("08_give_controller"));
		Check(!UI->GetSelected().IsEmpty() && UI->GetSelected() != TEXT("Get Ferrous Heart"), TEXT("a controller moves through the list"));
		break;
	case 89:
		if (bTour) TabClick(TEXT("Specials"));
		break;
	case 90:
		if (bTour)
		{
			Check(Click(TEXT("Get Scrap Nuke")) && Run->Special == "ScrapNuke", TEXT("a special is given"));
			PC->SetUsingPad(false);
		}
		break;
	case 91:
		// The search finds weapons, items and specials from any tab, and letters in it are not shortcuts.
		if (bTour && SearchPart < 6)
		{
			auto Type = [this](const TCHAR* Word)
			{
				for (const TCHAR* C = Word; *C; ++C)
				{
					const FKey Key(*FString::Chr(FChar::ToUpper(*C)));
					Hold(Key, true);
					FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(*C, FModifierKeysState(), 0, false));
					Hold(Key, false);
				}
			};
			if (SearchPart == 0)
				Check(Click(TEXT("Search")), TEXT("the search box can be clicked"));
			else if (SearchPart == 1)
				Type(TEXT("catchers"));
			else if (SearchPart == 2)
			{
				Check(UI->GetPage() == EScrapPage::Give && UI->FindButton(TEXT("Get Catcher's Mitt")) && !UI->FindButton(TEXT("Get Scrap Nuke")) &&
						!UI->FindButton(TEXT("Get Thicker Plating")),
					TEXT("the search finds an item from the specials, and only that"));
				Shot(TEXT("08_give_search"));
			}
			else if (SearchPart == 3)
				Check(Click(TEXT("Search")), TEXT("the search box can be clicked again"));
			else if (SearchPart == 4)
			{
				FSlateApplication::Get().ProcessKeyDownEvent(
					FKeyEvent(EKeys::A, FModifierKeysState(false, false, true, false, false, false, false, false, false), 0, false, 0, 0));
				Type(TEXT("rivet"));
			}
			else
				Check(UI->FindButton(TEXT("Get Rivet Gun")) && !UI->FindButton(TEXT("Get Catcher's Mitt")) &&
						!UI->FindButton(TEXT("Get Staple Sprayer")),
					TEXT("the search finds a weapon"));
			++SearchPart;
			--PauseStep;
			break;
		}
		if (bTour)
		{
			Tap(EKeys::Escape);
			Check(UI->GetPage() == EScrapPage::Cheats, TEXT("Escape goes back to Cheats"));
		}
		break;
	case 92:
		if (!bTour) break;
		Check(Click(TEXT("Level 5")) && Game->GetRound() == 5 && Game->GetPhase() == EScrapPhase::Combat && !PC->IsPauseMenuOpen() &&
				!Game->CountsForStats(),
			TEXT("jumping to a level starts it"));
		Run->Weapons = GunsBefore;
		Run->Special = NAME_None;
		Game->JumpToRound(1); // the tour goes on from here
		KillsBefore = Run->Kills;
		EarnedBefore = Run->BoltsEarned;
		DealtBefore = Run->DamageDealt; // the round starts over, so its totals do too
		break;
	case 96:
		if (bTour)
		{
			ShotsBefore = Game->GetSwarm()->TimesFired;
			FireFrom = GetWorld()->GetTimeSeconds();
			Hold(EKeys::LeftMouseButton, true);
		}
		break;
	case 156:
	{
		if (!bTour) break;
		Hold(EKeys::LeftMouseButton, false);
		const float Rate = (Game->GetSwarm()->TimesFired - ShotsBefore) / FMath::Max(0.1f, GetWorld()->GetTimeSeconds() - FireFrom);
		// It cannot fire more than once a frame, and a sped up tour on a busy computer has few of them.
		Check(Rate > 2.5f,
			FString::Printf(
				TEXT("infinite ammo fires fast (%.1f shots a second over %.1f s, normally about 1)"), Rate, GetWorld()->GetTimeSeconds() - FireFrom));
		Game->SetRapidFire(false);
		break;
	}
	case 95: Check(!PC->IsPauseMenuOpen() && !PC->IsPaused(), TEXT("the game resumes")); break;
	default: break;
	}
	return true;
}

/** Plays the part of someone who watches the in-game bot. */
void AScrapBot::TickWatch(EScrapPhase Phase)
{
	auto Next = [this]()
	{
		++WatchStep;
		StepTime = 0.f;
	};
	switch (WatchStep)
	{
	case 0:
		if (PhaseTime < 6.f) return;
		Tap(EKeys::Enter);
		Tap(EKeys::Enter);
		Tap(EKeys::Right); // chooses the clanker on the screen
		Tap(EKeys::B);
		Check(Game->NextPilot == 1, TEXT("B picks the good bot"));
		Tap(EKeys::B);
		Check(Game->NextPilot == 2, TEXT("B again picks the expert bot"));
		return Next();
	case 1:
		if (StepTime < 1.f) return;
		Shot(TEXT("40_watch_menu"));
		return Next();
	case 2:
		if (StepTime < 1.f) return;
		Tap(EKeys::Enter);
		Check(Phase != Game->GetPhase() && Game->IsWatching() && Game->IsExpertPilot() && !Game->CountsForStats(),
			TEXT("the bot's run starts and does not count"));
		WatchFrom = Player->GetActorLocation();
		return Next();
	case 3:
		if (StepTime < 8.f) return;
		Shot(TEXT("41_watch_fight"));
		Check(Run->Kills > 0 && FVector::Dist2D(WatchFrom, Player->GetActorLocation()) > 50.f,
			FString::Printf(TEXT("the bot moves and fights (%d kills)"), Run->Kills));
		return Next();
	case 4:
		if (StepTime < 1.f) return;
		Tap(EKeys::F);
		Check(Game->GetWatchSpeed() == 2.f && UGameplayStatics::GetGlobalTimeDilation(this) == 2.f, TEXT("F doubles the speed"));
		Tap(EKeys::Escape);
		return Next();
	case 5:
		if (StepTime < 0.5f) return;
		Check(PC->IsPauseMenuOpen(), TEXT("you can pause the bot"));
		WatchFrom = Player->GetActorLocation();
		return Next();
	case 6:
		if (StepTime < 2.f) return;
		Shot(TEXT("42_watch_pause"));
		Check(FVector::Dist2D(WatchFrom, Player->GetActorLocation()) < 1.f, TEXT("the bot waits while paused"));
		return Next();
	case 7:
		if (StepTime < 1.f) return;
		Tap(EKeys::Enter);
		Check(!PC->IsPauseMenuOpen(), TEXT("the bot carries on after a pause"));
		return Next();
	case 8:
		if (Phase != EScrapPhase::Shop || PhaseTime < 1.2f) return;
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::Shop, TEXT("your keys do not shop for the bot"));
		Shot(TEXT("43_watch_shop"));
		return Next();
	case 9:
		if (StepTime < 0.5f) return;
		if (Phase == EScrapPhase::Shop)
		{
			Tap(EKeys::Escape);
			Check(PC->IsPauseMenuOpen(), TEXT("you can pause the bot in the shop"));
			Tap(EKeys::Enter);
			Check(!PC->IsPauseMenuOpen() && Game->GetPhase() == EScrapPhase::Shop, TEXT("the shop is still there after a pause"));
		}
		return Next();
	case 10:
		if (Phase == EScrapPhase::GameOver)
		{
			Check(false, TEXT("the bot survives three rounds"));
			return Finish(TEXT("WATCH ENDED"));
		}
		if (Phase != EScrapPhase::Combat || Game->GetRound() < 4) return;
		Check(Run->Weapons.Num() + Run->Items.Num() > 2,
			FString::Printf(TEXT("the bot shops (%d weapons, %d items)"), Run->Weapons.Num(), Run->Items.Num()));
		Game->GoToMainMenu();
		Check(!Game->IsWatching() && UGameplayStatics::GetGlobalTimeDilation(this) == 1.f, TEXT("leaving hands the controls back"));
		Check(UScrapSave::Get().GetTotal("Kills") == 0.f && UScrapSave::Get().BestRound.IsEmpty(), TEXT("the bot's run left no records"));
		Game->NextPilot = 0;
		Game->StartRun();
		Check(!Game->IsWatching() && Game->CountsForStats(), TEXT("your own runs still count"));
		Check(Game->GetWatchSpeed() == 1.f && Game->GetSteps() == 1, TEXT("your own run starts at normal speed"));
		return Next();
	case 11:
	case 12:
	case 13:
	{
		if (StepTime < 1.f) return;
		if (SpeedBefore == 0)
		{
			SpeedBefore = FMath::RoundToInt(Game->GetWatchSpeed());
			Tap(EKeys::F);
			return;
		}
		if (StepTime < 2.f) return;
		const float Want = SpeedBefore >= 4 ? 1.f : SpeedBefore * 2.f;
		SpeedBefore = 0;
		Check(Game->GetWatchSpeed() == Want && UGameplayStatics::GetGlobalTimeDilation(this) == Want,
			FString::Printf(TEXT("F plays your own run at %.0fx"), Want));
		if (WatchStep < 13) return Next();
		Check(Game->CountsForStats(), TEXT("a faster run still counts"));
		return Finish(TEXT("WATCH DONE"));
	}
	default: return;
	}
}
