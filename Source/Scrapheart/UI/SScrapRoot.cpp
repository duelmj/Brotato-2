#include "UI/SScrapRoot.h"
#include "Engine/World.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "UI/SScrapHud.h"
#include "Styling/CoreStyle.h"
#include "UI/ScrapStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color = ScrapStyle::Cream, bool bBold = true, float Wrap = 0.f)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).Justification(ETextJustify::Center).WrapTextAt(Wrap);
	}

	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, float Width, float Pad = 16.f)
	{
		return SNew(SBox).WidthOverride(Width)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(Pad)[ Content ] ];
	}

	TSharedRef<SWidget> Picture(const FString& Name, float Height)
	{
		return SNew(SImage).Image(ScrapStyle::Picture(Name, Height));
	}

	/** Items show the first good thing they do. */
	FString StatPicture(const TArray<FScrapStatMod>& Mods)
	{
		const FScrapStatMod* Good = Mods.FindByPredicate([](const FScrapStatMod& M) { return M.Amount > 0.f; });
		return Good ? TEXT("Stat_") + StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Good->Stat)) : FString();
	}

	const FLinearColor Soft = ScrapStyle::Cream.CopyWithNewOpacity(0.75f);
	const TCHAR* Numerals[] = { TEXT(""), TEXT(" II"), TEXT(" III"), TEXT(" IV") };
	FString TierName(int32 Tier) { return Numerals[FMath::Clamp(Tier - 1, 0, 3)]; }
}

void SScrapRoot::Construct(const FArguments& Args)
{
	Controller = Args._Controller;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SScrapHud, Controller) ]
		+ SOverlay::Slot()[ SNew(SDPIScaler).DPIScale(1.2f)[ SAssignNew(Screen, SBox) ] ]
	];
}

AScrapGameMode* SScrapRoot::GetGame() const
{
	return Controller.IsValid() ? Controller->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
}

TSharedPtr<SWidget> SScrapRoot::FindButton(const FString& Name) const
{
	const TWeakPtr<SWidget>* Found = Buttons.Find(Name);
	return Found ? Found->Pin() : nullptr;
}

void SScrapRoot::OpenPage(EScrapPage NewPage)
{
	Page = NewPage;
	Rebuild();
}

void SScrapRoot::Rebuild()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || !Screen) return;
	SetVisibility(EVisibility::SelfHitTestInvisible);
	Buttons.Reset();

	const EScrapPhase Phase = Game->GetPhase();
	const bool bMenuBehind = Phase == EScrapPhase::MainMenu || Controller->IsPauseMenuOpen();
	if (!bMenuBehind) Page = EScrapPage::None;
	switch (Page)
	{
	case EScrapPage::Characters: Screen->SetContent(BuildCharacters()); return;
	case EScrapPage::Settings: Screen->SetContent(BuildSettings()); return;
	case EScrapPage::HowToPlay: Screen->SetContent(BuildHowToPlay()); return;
	default: break;
	}
	if (Controller->IsPauseMenuOpen()) { Screen->SetContent(BuildPause()); return; }
	switch (Phase)
	{
	case EScrapPhase::MainMenu: Screen->SetContent(BuildMainMenu()); break;
	case EScrapPhase::Shop: Screen->SetContent(BuildShop()); break;
	case EScrapPhase::GameOver: Screen->SetContent(BuildEnd(false)); break;
	case EScrapPhase::Victory: Screen->SetContent(BuildEnd(true)); break;
	default: Notice.Reset(); Screen->SetContent(SNullWidget::NullWidget); break;
	}
}

FReply SScrapRoot::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Event.IsRepeat()) return FReply::Unhandled();
	const FKey Key = Event.GetKey();
	const bool bConfirm = Key == EKeys::Enter || Key == EKeys::SpaceBar;
	const bool bBack = Key == EKeys::Escape;

	if (Page == EScrapPage::Characters)
	{
		if (bConfirm) { Game->StartRun(Picked); return FReply::Handled(); }
		if (Key == EKeys::Left || Key == EKeys::A) { PickCharacter(-1); return FReply::Handled(); }
		if (Key == EKeys::Right || Key == EKeys::D) { PickCharacter(1); return FReply::Handled(); }
	}
	if (Page != EScrapPage::None)
	{
		if (bBack || (bConfirm && Page == EScrapPage::HowToPlay)) { ClosePage(); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	if (Controller->IsPauseMenuOpen())
	{
		if (bConfirm || bBack || Key == EKeys::P) { Controller->SetPauseMenu(false); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	switch (Game->GetPhase())
	{
	case EScrapPhase::MainMenu:
		if (bConfirm) { OpenPage(EScrapPage::Characters); return FReply::Handled(); }
		break;
	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
		if (Key == EKeys::Enter) { Game->StartRun(); return FReply::Handled(); }
		if (bBack) { Game->GoToMainMenu(); return FReply::Handled(); }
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

TSharedRef<SWidget> SScrapRoot::MakeButton(const FString& Text, bool bPrimary, TFunction<void()> Action, bool bEnabled, int32 FontSize, float Width, const FString& TestName) const
{
	TSharedPtr<SButton> Button;
	const TSharedRef<SWidget> Result = SNew(SBox).WidthOverride(Width > 0.f ? FOptionalSize(Width) : FOptionalSize())
	[
		SAssignNew(Button, SButton)
		.ButtonStyle(ScrapStyle::Button(bPrimary))
		.IsEnabled(bEnabled)
		.IsFocusable(false)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(FontSize * 0.6f, FontSize * 0.45f))
		.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
		.OnClicked_Lambda([Action, PC = Controller]() { AScrapAudio::Play(PC.Get(), "Click"); Action(); return FReply::Handled(); })
		[ Label(Text, FontSize, bEnabled ? ScrapStyle::Cream : ScrapStyle::Muted) ]
	];
	if (bEnabled) Buttons.Add(TestName.IsEmpty() ? Text : TestName, Button);
	return Result;
}

TSharedRef<SWidget> SScrapRoot::Dim(TSharedRef<SWidget> Content, float Opacity) const
{
	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SImage).Image(ScrapStyle::White()).ColorAndOpacity(ScrapStyle::Ink.CopyWithNewOpacity(Opacity)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Content ];
}

TSharedRef<SWidget> SScrapRoot::BuildMainMenu()
{
	TWeakObjectPtr<AScrapController> PC = Controller;
	const UScrapSave& Save = UScrapSave::Get();
	int32 Wins = 0, Best = 0;
	for (const TPair<FName, int32>& W : Save.Wins) Wins += W.Value;
	for (const TPair<FName, int32>& R : Save.BestRound) Best = FMath::Max(Best, R.Value);
	const FString Record = Best == 0 ? TEXT("No runs yet") : FString::Printf(TEXT("Best round %d        Wins %d"), Best, Wins);

	// The robot stands on the right, so everything else keeps to the left.
	return SNew(SBox).HAlign(HAlign_Left)
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.015f, 0.03f, 0.55f)).VAlign(VAlign_Center).Padding(FMargin(70, 0, 50, 0))
		[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Picture(TEXT("Title"), 128) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 4, 0, 34)[ Label(TEXT("One small robot. One very large junkyard."), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Play"), true, [this]() { OpenPage(EScrapPage::Characters); }, true, 26) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Quit"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 34, 0, 0)[ Label(Record, 16, ScrapStyle::Cream, false) ]
		]
	];
}

void SScrapRoot::PickCharacter(int32 Offset)
{
	const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
	const int32 Now = All.IndexOfByPredicate([this](const FScrapCharacterDef& C) { return C.Id == Picked; });
	Picked = All[(FMath::Max(0, Now) + Offset + All.Num()) % All.Num()].Id;
	AScrapAudio::Play(Controller.Get(), "Click");
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildCharacters()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	if (!B.FindCharacter(Picked)) Picked = B.FindCharacter(Save.LastCharacter) ? Save.LastCharacter : B.Characters[0].Id;
	const FScrapCharacterDef& Chosen = *B.FindCharacter(Picked);
	GetGame()->PreviewCharacter(Picked);

	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(8.f);
	for (int32 i = 0; i < B.Characters.Num(); ++i)
	{
		const FScrapCharacterDef& C = B.Characters[i];
		const FName Id = C.Id;
		const int32 Best = Save.BestRound.FindRef(Id), Wins = Save.Wins.FindRef(Id);
		TSharedPtr<SButton> Button;
		Grid->AddSlot(i % 4, i / 4)
		[
			SNew(SBox).WidthOverride(214).HeightOverride(196)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Wins > 0 ? 4 : 1, Id == Picked)).Padding(4)
				[
					SAssignNew(Button, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
					.OnClicked_Lambda([this, Id]() { AScrapAudio::Play(Controller.Get(), "Click"); Picked = Id; Rebuild(); return FReply::Handled(); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Picture(TEXT("Char_") + Id.ToString(), 128) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)[ Label(C.DisplayName, 19) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Label(Wins > 0 ? FString::Printf(TEXT("Won %d"), Wins) : Best > 0 ? FString::Printf(TEXT("Best round %d"), Best) : TEXT("New"), 13, Wins > 0 ? ScrapStyle::Gold : Soft, false) ]
					]
				]
			]
		];
		Buttons.Add(C.DisplayName, Button);
	}

	const FScrapWeaponDef* W = B.FindWeapon(Chosen.StartingWeapon);
	FString Effects = UScrapRun::DescribeMods(Chosen.Mods);
	if (Chosen.MaxWeapons > 0) Effects += FString::Printf(TEXT("\nOnly %d weapon slots"), Chosen.MaxWeapons);
	if (Chosen.StartingBolts > 0) Effects += FString::Printf(TEXT("\nStarts with %d bolts"), Chosen.StartingBolts);

	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 18)[ Label(TEXT("CHOOSE YOUR ROBOT"), 46, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ Grid ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(20, 8, 0, 8)
			[
				Panel(SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Chosen.DisplayName, 30, ScrapStyle::Gold) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 18)[ Label(Chosen.Description, 15, Soft, false, 330.f) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Effects, 17) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 18, 0, 0)[ Label(FString::Printf(TEXT("Starts with the %s"), W ? *W->DisplayName : TEXT("?")), 16, ScrapStyle::Teal) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ Picture(TEXT("Gun_") + Chosen.StartingWeapon.ToString(), 90) ], 370, 20)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 24, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Back"), false, [this]() { ClosePage(); }, true, 20, 220) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Start run  (Enter)"), true, [this]() { if (AScrapGameMode* G = GetGame()) G->StartRun(Picked); }, true, 22, 340, TEXT("Start run")) ]
		],
		0.82f);
}

TSharedRef<SWidget> SScrapRoot::BuildSettings()
{
	UScrapSave& Save = UScrapSave::Get();
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Changed = [this]() { UScrapSave::Get().Store(); if (Controller.IsValid()) Controller->ApplySettings(); Rebuild(); };

	auto Row = [&](const FString& Name, const FString& Value, TFunction<void()> Less, TFunction<void()> More)
	{
		Rows->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 18, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("\u2013"), false, [Less, Changed]() { Less(); Changed(); }, true, 18, 52, Name + TEXT(" -")) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(Value, 18) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("+"), false, [More, Changed]() { More(); Changed(); }, true, 18, 52, Name + TEXT(" +")) ]
		];
	};
	auto Toggle = [&](const FString& Name, bool bValue, const FString& On, const FString& Off, TFunction<void()> Flip)
	{
		Rows->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 18, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(bValue ? On : Off, false, [Flip, Changed]() { Flip(); Changed(); }, true, 18, 254, Name) ]
		];
	};
	static const int32 Heights[] = { 540, 720, 900, 1080, 1440 };
	auto StepHeight = [&Save](int32 By)
	{
		int32 Now = 0;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Heights); ++i) if (Heights[i] <= Save.RenderHeight) Now = i;
		Save.RenderHeight = Heights[FMath::Clamp(Now + By, 0, static_cast<int32>(UE_ARRAY_COUNT(Heights)) - 1)];
	};

	auto Percent = [&](const FString& Name, float& Value)
	{
		Row(Name, Value <= 0.01f ? TEXT("Off") : FString::Printf(TEXT("%.0f%%"), Value * 100.f), [&Value]() { Value = FMath::Max(0.f, Value - 0.1f); }, [&Value]() { Value = FMath::Min(1.f, Value + 0.1f); });
	};
	Percent(TEXT("Sound effects"), Save.EffectsVolume);
	Percent(TEXT("Music"), Save.MusicVolume);
	Row(TEXT("Mouse sensitivity"), FString::Printf(TEXT("%.1f"), Save.MouseSensitivity), [&Save]() { Save.MouseSensitivity = FMath::Max(0.1f, Save.MouseSensitivity - 0.1f); }, [&Save]() { Save.MouseSensitivity = FMath::Min(5.f, Save.MouseSensitivity + 0.1f); });
	Row(TEXT("Field of view"), FString::Printf(TEXT("%.0f"), Save.FieldOfView), [&Save]() { Save.FieldOfView = FMath::Max(70.f, Save.FieldOfView - 5.f); }, [&Save]() { Save.FieldOfView = FMath::Min(120.f, Save.FieldOfView + 5.f); });
	Row(TEXT("Picture detail"), FString::Printf(TEXT("%dp"), Save.RenderHeight), [StepHeight]() { StepHeight(-1); }, [StepHeight]() { StepHeight(1); });
	Toggle(TEXT("Look up and down"), Save.bInvertY, TEXT("Inverted"), TEXT("Normal"), [&Save]() { Save.bInvertY = !Save.bInvertY; });
	Toggle(TEXT("Start runs in"), Save.bStartFirstPerson, TEXT("First person"), TEXT("Top-down"), [&Save]() { Save.bStartFirstPerson = !Save.bStartFirstPerson; });
	Toggle(TEXT("Damage numbers"), Save.bDamageNumbers, TEXT("On"), TEXT("Off"), [&Save]() { Save.bDamageNumbers = !Save.bDamageNumbers; });
	Toggle(TEXT("Camera shake"), Save.bCameraShake, TEXT("On"), TEXT("Off"), [&Save]() { Save.bCameraShake = !Save.bCameraShake; });
	Toggle(TEXT("Display"), Save.bFullscreen, TEXT("Full screen"), TEXT("Window"), [&Save]() { Save.bFullscreen = !Save.bFullscreen; });

	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 18)[ Label(TEXT("SETTINGS"), 46, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight()[ Panel(Rows, 640, 24) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12)[ Label(TEXT("Lower the picture detail if the game feels slow."), 14, Soft, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Reset to normal"), false, [Changed]() { UScrapSave::Get().ResetSettings(); Changed(); }, true, 18, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Done"), true, [this]() { ClosePage(); }, true, 20, 240) ]
		],
		0.82f);
}

TSharedRef<SWidget> SScrapRoot::BuildHowToPlay()
{
	auto Block = [](const FString& Title, const FString& Body)
	{
		return Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(Title, 20, ScrapStyle::Gold) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Body, 15, ScrapStyle::Cream, false, 350.f) ], 390, 18);
	};
	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 18)[ Label(TEXT("HOW TO PLAY"), 46, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SUniformGridPanel).SlotPadding(8.f)
			+ SUniformGridPanel::Slot(0, 0)[ Block(TEXT("Survive"), TEXT("Each round is timed. Stay alive until the clock runs out. In round 20 there is no clock: destroy the Compactor to win.")) ]
			+ SUniformGridPanel::Slot(1, 0)[ Block(TEXT("Two views"), TEXT("Press V at any time. In first person you aim with the mouse and hold left click, with longer range. From above, your guns aim themselves.")) ]
			+ SUniformGridPanel::Slot(2, 0)[ Block(TEXT("Move"), TEXT("WASD or the arrow keys to move, Space to jump. Red circles on the floor are about to explode. Jump over rolling shockwaves.")) ]
			+ SUniformGridPanel::Slot(0, 1)[ Block(TEXT("Shop"), TEXT("Scrapped machines drop bolts. Spend them between rounds. Lock a card to keep it for the next shop, or pay to reroll the rest.")) ]
			+ SUniformGridPanel::Slot(1, 1)[ Block(TEXT("Combine"), TEXT("Two of the same weapon at the same tier combine into one stronger weapon, up to tier IV. It also frees a slot.")) ]
			+ SUniformGridPanel::Slot(2, 1)[ Block(TEXT("Watch for"), TEXT("Tickers explode, and shooting them near others hurts the others. Scrap Menders first. Pink machines are elites, worth a lot of bolts.")) ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 22, 0, 0)[ MakeButton(TEXT("Got it"), true, [this]() { ClosePage(); }, true, 20, 260) ],
		0.85f);
}

TSharedRef<SWidget> SScrapRoot::BuildPause()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	TWeakObjectPtr<AScrapController> PC = Controller;
	return Dim(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 50, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 26)[ Label(TEXT("PAUSED"), 60) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Resume"), true, [PC]() { if (PC.IsValid()) PC->SetPauseMenu(false); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Restart run"), false, [Game]() { if (Game.IsValid()) Game->StartRun(); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Quit game"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); }) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ BuildStats(false) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ BuildItems() ]
		],
		0.78f);
}

TSharedRef<SWidget> SScrapRoot::BuildEnd(bool bWon)
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	const UScrapRun& Run = *Game->GetRun();
	const FString Summary = FString::Printf(TEXT("%s        Round %d of %d        Scrapped %d        Bolts earned %d        Damage dealt %d"),
		*Run.GetCharacter().DisplayName, Game->GetRound(), Game->GetRoundCount(), Run.Kills, Run.BoltsEarned, FMath::RoundToInt(Run.DamageDealt));
	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(bWon ? TEXT("STILL TICKING") : TEXT("SCRAPPED"), 80, bWon ? ScrapStyle::Gold : ScrapStyle::Red) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)[ Label(bWon ? TEXT("The Compactor is a cube now. The yard is yours.") : TEXT("The yard keeps what it breaks."), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(Game->IsNewBest() ? FString::Printf(TEXT("New best for %s"), *Run.GetCharacter().DisplayName) : TEXT(" "), 18, ScrapStyle::Teal) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 18)[ Label(Summary, 17) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 26)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildStats(true) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildItems() ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }, true, 20, 260) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("New run  (Enter)"), true, [Game]() { if (Game.IsValid()) Game->StartRun(); }, true, 20, 320, TEXT("New run")) ]
		],
		0.7f);
}

void SScrapRoot::Buy(int32 Index)
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	const EScrapBuyResult Result = Game->GetRun()->TryBuy(Index);
	switch (Result)
	{
	case EScrapBuyResult::Bought: Notice.Reset(); break;
	case EScrapBuyResult::Combined: Notice = TEXT("Combined with the one you had."); break;
	case EScrapBuyResult::NotEnoughBolts: Notice = TEXT("Not enough bolts for that."); break;
	case EScrapBuyResult::WeaponsFull: Notice = TEXT("Your weapon slots are full. Combine or sell one first."); break;
	case EScrapBuyResult::Unavailable: break;
	}
	AScrapAudio::Play(Game, Result == EScrapBuyResult::Bought ? "Buy" : Result == EScrapBuyResult::Combined ? "Combine" : "Deny");
	Rebuild();
}

void SScrapRoot::Reroll()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	const bool bRolled = Game->GetRun()->TryReroll();
	Notice = bRolled ? FString() : TEXT("Not enough bolts to reroll.");
	AScrapAudio::Play(Game, bRolled ? "Reroll" : "Deny");
	Rebuild();
}

void SScrapRoot::CombineFirst()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	Notice = TEXT("You have no matching pair to combine.");
	for (int32 i = 0; i < Game->GetRun()->Weapons.Num(); ++i)
		if (Game->GetRun()->TryCombine(i)) { Notice.Reset(); break; }
	AScrapAudio::Play(Game, Notice.IsEmpty() ? "Combine" : "Deny");
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildCard(int32 Index)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun& Run = *GetGame()->GetRun();
	const FScrapOffer& Offer = Run.Offers[Index];
	if (Offer.bSold)
	{
		return SNew(SBox).WidthOverride(236).HeightOverride(372)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Label(TEXT("Sold"), 22, ScrapStyle::Muted) ] ];
	}

	FString Name, Flavor, Effect, Kind, Image;
	FLinearColor Accent = ScrapStyle::Teal;
	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		const FScrapWeaponDef* W = B.FindWeapon(Offer.Id);
		Kind = TEXT("Weapon");
		Image = TEXT("Gun_") + Offer.Id.ToString();
		Accent = ScrapStyle::Orange;
		Name = W->DisplayName + TierName(Offer.Tier);
		Flavor = W->Description;
		const float Damage = UScrapRun::WeaponDamage(*W, Offer.Tier);
		Effect = W->Pellets > 1 ? FString::Printf(TEXT("%.0f damage x %d"), Damage, W->Pellets) : Damage < 10.f ? FString::Printf(TEXT("%.1f damage"), Damage) : FString::Printf(TEXT("%.0f damage"), Damage);
		Effect += FString::Printf(TEXT("\n%.1f shots a second"), 1.f / W->Cooldown);
		if (W->ExplosionRadius > 0) Effect += TEXT("\nExplodes");
		if (W->Chains > 0) Effect += FString::Printf(TEXT("\nJumps to %d more"), W->Chains);
		if (W->BurnPerSecond > 0) Effect += TEXT("\nSets things on fire");
		if (W->Homing > 0) Effect += TEXT("\nSeeks targets");
		if (W->Pierce > 20) Effect += TEXT("\nHits all in reach");
		else if (W->Pierce > 0) Effect += FString::Printf(TEXT("\nPierces %d"), W->Pierce);
	}
	else
	{
		const FScrapItemDef* I = B.FindItem(Offer.Id);
		Kind = I->bUpgrade ? TEXT("Upgrade") : TEXT("Item");
		if (I->bUpgrade) Accent = ScrapStyle::Gold;
		Image = StatPicture(I->Mods);
		Name = I->DisplayName + (I->bUpgrade ? TierName(Offer.Tier) : FString());
		Flavor = I->Description;
		if (const int32 Have = Run.Items.FindRef(Offer.Id)) Kind += FString::Printf(TEXT("  (have %d)"), Have);
		Effect = UScrapRun::DescribeMods(I->Mods, UScrapRun::UpgradeScale(*I, Offer.Tier));
	}
	const bool bAfford = Run.Bolts >= Offer.Price;
	return SNew(SBox).WidthOverride(236).HeightOverride(372)
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Offer.Tier, Offer.bLocked)).Padding(FMargin(14, 12))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Kind, 13, Accent) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 3)[ Label(Name, 19, Offer.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Offer.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream, true, 206.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)[ Picture(Image, Offer.Kind == EScrapOfferKind::Weapon ? 88 : 72) ]
			+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)[ Label(Effect, 15, ScrapStyle::Cream, true, 206.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 8)[ Label(Flavor, 12, ScrapStyle::Cream.CopyWithNewOpacity(0.6f), false, 206.f) ]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)[ MakeButton(FString::Printf(TEXT("Buy  %d"), Offer.Price), bAfford, [this, Index]() { Buy(Index); }, bAfford, 16, 0.f, FString::Printf(TEXT("Buy %d"), Index + 1)) ]
				+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(Offer.bLocked ? TEXT("Unlock") : TEXT("Lock"), false, [this, Index]() { GetGame()->GetRun()->ToggleLock(Index); AScrapAudio::Play(Controller.Get(), "Lock"); Rebuild(); }, true, 12, 74, FString::Printf(TEXT("Lock %d"), Index + 1)) ]
			]
		]
	];
}

TSharedRef<SWidget> SScrapRoot::BuildStats(bool bTwoColumns) const
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	const int32 Total = static_cast<int32>(EScrapStat::Count), PerColumn = bTwoColumns ? (Total + 1) / 2 : Total;
	for (int32 Start = 0; Start < Total; Start += PerColumn)
	{
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (int32 i = Start; i < FMath::Min(Total, Start + PerColumn); ++i)
		{
			const EScrapStat Stat = static_cast<EScrapStat>(i);
			const int32 Value = FMath::RoundToInt(Run.GetStat(Stat));
			const FLinearColor Color = Stat == EScrapStat::MaxHP || Value == 0 ? ScrapStyle::Cream : Value > 0 ? ScrapStyle::Green : ScrapStyle::Red;
			List->AddSlot().AutoHeight().Padding(0, 1.5f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left)[ Label(UScrapRun::StatName(Stat), 13, Soft, false) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Label(FString::FromInt(Value), 13, Color) ]
			];
		}
		Columns->AddSlot().FillWidth(1).Padding(Start > 0 ? FMargin(22, 0, 0, 0) : FMargin(0))[ List ];
	}
	return Panel(Columns, bTwoColumns ? 450 : 320);
}

TSharedRef<SWidget> SScrapRoot::BuildItems() const
{
	const UScrapRun& Run = *GetGame()->GetRun();
	FString Owned;
	for (const TPair<FName, int32>& Pair : Run.Items)
	{
		const FScrapItemDef* I = UScrapBalance::Get().FindItem(Pair.Key);
		if (I && !I->bUpgrade) Owned += (Owned.IsEmpty() ? TEXT("") : TEXT(",  ")) + I->DisplayName + (Pair.Value > 1 ? FString::Printf(TEXT(" x%d"), Pair.Value) : FString());
	}
	return Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 5)[ Label(TEXT("Items"), 15) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).MaxDesiredHeight(118)[ SNew(SScrollBox) + SScrollBox::Slot().HAlign(HAlign_Center)[ Label(Owned.IsEmpty() ? TEXT("Nothing yet") : Owned, 12, Soft, false, 285.f) ] ] ], 320);
}

TSharedRef<SWidget> SScrapRoot::BuildGuns()
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun& Run = *GetGame()->GetRun();
	const TSharedRef<SVerticalBox> Guns = SNew(SVerticalBox);
	Guns->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[ Label(FString::Printf(TEXT("Weapons  %d / %d"), Run.Weapons.Num(), Run.GetMaxWeapons()), 15) ];
	for (int32 i = 0; i < Run.Weapons.Num(); ++i)
	{
		const FScrapOwnedWeapon& Own = Run.Weapons[i];
		const FScrapWeaponDef* W = B.FindWeapon(Own.Id);
		const FLinearColor Color = Own.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Own.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream;
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[ Picture(TEXT("Gun_") + Own.Id.ToString(), 28) ]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label((W ? W->DisplayName : TEXT("?")) + TierName(Own.Tier), 14, Color) ];
		if (Run.CanCombine(i))
			Line->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[ MakeButton(TEXT("Combine"), true, [this, i]() { GetGame()->GetRun()->TryCombine(i); AScrapAudio::Play(Controller.Get(), "Combine"); Notice.Reset(); Rebuild(); }, true, 11, 88, FString::Printf(TEXT("Combine %d"), i + 1)) ];
		Line->AddSlot().AutoWidth()[ MakeButton(FString::Printf(TEXT("Sell +%d"), Run.GetSellValue(i)), false, [this, i]() { GetGame()->GetRun()->SellWeapon(i); AScrapAudio::Play(Controller.Get(), "Sell"); Notice.Reset(); Rebuild(); }, Run.Weapons.Num() > 1, 11, 86, FString::Printf(TEXT("Sell %d"), i + 1)) ];
		Guns->AddSlot().AutoHeight().Padding(0, 2)[ Line ];
	}
	return Panel(Guns, 400);
}

TSharedRef<SWidget> SScrapRoot::BuildShop()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	UScrapRun& Run = *Game->GetRun();
	const int32 Next = Game->GetRound() + 1;
	const bool bBossNext = !UScrapBalance::Get().Rounds[Next - 1].Boss.IsNone();

	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 i = 0; i < Run.Offers.Num(); ++i) Cards->AddSlot().AutoWidth().Padding(7, 0)[ BuildCard(i) ];

	FString Sub = FString::Printf(TEXT("Round %d of %d cleared"), Game->GetRound(), Game->GetRoundCount());
	if (Game->GetSalvagePaid() > 0) Sub += FString::Printf(TEXT("        Salvage paid %d bolts"), Game->GetSalvagePaid());

	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Sub, 18, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(TEXT("SALVAGE SHOP"), 42, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[ Picture(TEXT("Stat_Salvage"), 38) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(FString::Printf(TEXT("%d bolts"), Run.Bolts), 28, ScrapStyle::Gold) ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(Notice.IsEmpty() ? TEXT(" ") : Notice, 16, ScrapStyle::Orange, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Cards ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 16, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)[ BuildGuns() ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)[ BuildStats(true) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ MakeButton(FString::Printf(TEXT("Reroll  %d  (R)"), Run.GetRerollCost()), false, [this]() { Reroll(); }, Run.Bolts >= Run.GetRerollCost(), 18, 320, TEXT("Reroll")) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10)[ MakeButton(bBossNext ? TEXT("Face the Compactor  (Enter)") : FString::Printf(TEXT("Start round %d  (Enter)"), Next), true, [Game]() { if (Game.IsValid()) Game->LeaveShop(); }, true, 18, 320, TEXT("Next round")) ]
				+ SVerticalBox::Slot().AutoHeight()[ BuildItems() ]
			]
		],
		0.82f);
}
