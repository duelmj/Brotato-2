// The main menu and everything around a run: maps, clankers, settings, controls, pause and the last screen.
#include "SScrapRoot.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "ScrapUpdate.h"
#include "ScrapWidgets.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

TSharedRef<SWidget> SScrapRoot::BuildMainMenu()
{
	TWeakObjectPtr<AScrapController> PC = Controller;
	const UScrapSave& Save = UScrapSave::Get();
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 Wins = FMath::RoundToInt(Save.Progress("Wins")), Badges = FMath::RoundToInt(Save.Progress("Badges"));
	int32 Best = 0;
	for (const FScrapLevelDef& L : B.DifficultyLevels) for (const FScrapMapDef& M : B.Maps) Best = FMath::Max(Best,
		Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(L.Id, M.Id)).BestRound);
	const FString Record = Best == 0 ? TEXT("No runs yet")
		: FString::Printf(TEXT("Best round %d        Wins %d        Badges %d of %d"), Best, Wins, Badges,
			B.DifficultyLevels.Num() * B.Characters.Num() * B.Maps.Num());
	const int32 Done = Save.NumCompleted(), All = B.Achievements.Num();

	// Under everything else, so that it never moves the other buttons.
	UpdateShown = ScrapUpdate::Newer();
	const TSharedRef<SWidget> Update = UpdateShown.IsEmpty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
		[
			Label(FString::Printf(TEXT("Version %s is out!"), *UpdateShown), 17, ScrapStyle::Gold)
		]
		+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("Download"), false, []() { ScrapUpdate::OpenDownloads(); }, true, 16, 150) ]);

	// The robot stands on the right, so everything else keeps to the left.
	return SNew(SBox).HAlign(HAlign_Left)
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.015f, 0.03f, 0.55f))
			.VAlign(VAlign_Center).Padding(FMargin(70, 0, 50, 0))
		[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Picture(TEXT("Title"), 220) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 4, 0, 34)
		[
			Label(TEXT("One small clanker. One very large junkyard."), 20, ScrapStyle::Cream, false)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(TEXT("Play"), true, [this]() { OpenPage(EScrapPage::Maps); }, true, 26)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(FString::Printf(TEXT("Achievements  %d / %d"), Done, All), false, [this]() { OpenAwards(0); }, true, 20, 320,
				TEXT("Achievements"))
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Stats"), false, [this]() { OpenAwards(3); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(TEXT("Help"), false, [this]() { OpenPage(EScrapPage::Help); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)
		[
			MakeButton(TEXT("Quit"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 34, 0, 0)[ Label(Record, 16, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 8, 0, 0)
		[
			Label(TEXT("Version ") + UScrapBalance::GetVersion(), 14, ScrapStyle::Cream, false)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 8, 0, 0)[ SNew(SBox).HeightOverride(44).VAlign(VAlign_Center)[ Update ] ]
		]
	];
}

void SScrapRoot::SetStartView(bool bFirstPerson)
{
	UScrapSave::Get().bStartFirstPerson = bFirstPerson;
	UScrapSave::Get().Store();
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildMaps()
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapSave& Save = UScrapSave::Get();
	const int32 Now = B.FindMapIndex(Save.PickedMap);
	if (AScrapGameMode* G = GetGame()) G->PreviewMap();
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 i = 0; i < B.Maps.Num(); ++i)
	{
		const FScrapMapDef& M = B.Maps[i];
		const bool bOn = i == Now;
		int32 Best = 0, Wins = 0, Badges = 0, Guns = 0, Things = 0, Foes = 0;
		for (const FScrapLevelDef& L : B.DifficultyLevels)
		{
			const FScrapRecord R = Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(L.Id, M.Id));
			Best = FMath::Max(Best, R.BestRound);
			Wins += R.Wins;
			for (const TPair<FName, int32>& P : R.WinsBy) Badges += P.Value > 0;
		}
		for (const FScrapWeaponDef& W : B.Weapons) Guns += W.Map == M.Id;
		for (const FScrapItemDef& I : B.Items) Things += I.Map == M.Id;
		for (const FScrapEnemyDef& E : B.Enemies) Foes += !E.IsProp() && (i == 0 ? E.Map.IsNone() : E.Map == M.Id);
		Foes -= B.DifficultyLevels.Num(); // the final bosses have their own line
		const FString Facts = i == 0 ? FString::Printf(TEXT("%d evil clankers\n5 final bosses"), Foes)
			: FString::Printf(TEXT("%d new evil clankers, 5 new final bosses\n%d weapons and %d items found only here"), Foes, Guns, Things);
		const FString Record = Best == 0 ? FString(TEXT("Not played yet"))
			: FString::Printf(TEXT("Best round %d     Wins %d     Badges %d / %d"), Best, Wins, Badges,
				B.DifficultyLevels.Num() * B.Characters.Num());
		const FLinearColor Tint = FMath::Lerp(M.Color, FLinearColor::White, 0.25f);
		TSharedPtr<SButton> Button;
		Row->AddSlot().AutoWidth().Padding(12, 0)
		[
			SNew(SBox).WidthOverride(480).HeightOverride(600)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(i == 0 ? 1 : i == 1 ? 4 : 2, bOn)).Padding(6)
				[
					SAssignNew(Button, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Top)
					.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
					.OnClicked_Lambda([this, i, bOn]() { AScrapAudio::Play(Controller.Get(), "Click"); if (bOn) OpenPage(EScrapPage::Characters);
						else SetMap(i); return FReply::Handled(); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[ Picture(TEXT("Map_") + M.Id.ToString(), 262) ]
							+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8)
							[
								SNew(SBorder).BorderImage(ScrapStyle::White())
									.BorderBackgroundColor(i == 0 ? FLinearColor(0.1f, 0.09f, 0.1f, 0.85f) : M.Color.CopyWithNewOpacity(0.92f))
										.Padding(FMargin(12, 4))
								[
									Label(i == 0 ? TEXT("THE ORIGINAL") : TEXT("EXPANSION"), 14, i == 0 ? ScrapStyle::Cream : ScrapStyle::Ink)
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12, 0, 0)[ Label(M.DisplayName.ToUpper(), 32, Tint) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)
						[
							Label(M.Tagline, 15, ScrapStyle::Gold, false, 440.f)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
						[
							Label(M.Description, 15, ScrapStyle::Cream, false, 430.f)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Label(Facts, 14, Tint, true, 440.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
						[
							Label(Record, 13, Best == 0 ? Soft : ScrapStyle::Gold, false)
						]
					]
				]
			]
		];
		Buttons.Add(M.DisplayName, Button);
		Presses.Add(M.DisplayName, [this, i]() { SetMap(i); OpenPage(EScrapPage::Characters); });
	}
	return Frame(TEXT("CHOOSE YOUR MAP"), Line(TEXT("Each map has its own evil clankers, dangers and final bosses.")), Row, FString(),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Back"), false, [this]() { ClosePage(); }, true, 20, 220) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(FString::Printf(TEXT("Choose  (%s)"), *Hint(TEXT("Enter"), TEXT("A"))), true,
					[this]() { OpenPage(EScrapPage::Characters); }, true, 22, 320, TEXT("Choose map"))
			],
		0.5f);
}

void SScrapRoot::SetMap(int32 Index)
{
	const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps;
	Index = (Index + Maps.Num()) % Maps.Num();
	RecordMap = HelpMap = Index; // the other screens open on the same one
	UScrapSave::Get().PickedMap = Maps[Index].Id;
	UScrapSave::Get().Store();
	if (AScrapGameMode* G = GetGame()) G->PreviewMap();
	if (Page == EScrapPage::Maps) Selected = Maps[Index].DisplayName; // on the clanker screen, stay where you are
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::MapTabs(int32& Index, const TCHAR* TestPrefix)
{
	const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps;
	Index = FMath::Clamp(Index, 0, Maps.Num() - 1);
	const TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
	int32* Which = &Index;
	for (int32 i = 0; i < Maps.Num(); ++i)
		Bar->AddSlot().AutoWidth().Padding(5, 0)
		[
			MakeButton(Maps[i].DisplayName, i == Index, [this, Which, i]() { *Which = i; Rebuild(); }, true, 15, 190, TestPrefix
				+ Maps[i].DisplayName)
		];
	return Bar;
}

/** Asked once. A run that already stopped counting just carries on. */
void SScrapRoot::AskContinue()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::GameOver || Game->IsEndless()) return;
	if (Game->CountsForStats()) OpenPage(EScrapPage::ContinueWarning);
	else Game->ContinueRun();
}

TSharedRef<SWidget> SScrapRoot::BuildContinueWarning()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	return Dim(Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)[ Label(TEXT("CONTINUE THIS RUN?"), 38, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			Label(FString::Printf(TEXT("You go to the shop first, then start round %d again. You keep what you owned before it, but not the bolts and experience from the lost try."), Game->GetRound()), 18, ScrapStyle::Cream, false, 560.f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 24)
		[
			Label(TEXT("From here on, this run no longer counts towards your stats and achievements. It cannot give you a win or a new best round. What you reached before losing is already saved."), 18, ScrapStyle::Gold, false, 560.f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Cancel"), false, [this]() { ClosePage(); }, true, 20, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Continue anyway"), true, [Game]() { if (Game.IsValid()) Game->ContinueRun(); }, true, 20, 260)
			]
		], 660, 30), 0.85f);
}

void SScrapRoot::PickCharacter(int32 Offset)
{
	const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
	const int32 Now = All.IndexOfByPredicate([this](const FScrapCharacterDef& C) { return C.Id == Picked; });
	// The first press chooses the one already on the screen.
	if (Chosen.IsNone()) Offset = 0;
	AScrapAudio::Play(Controller.Get(), "Click");
	ChooseCharacter(All[(FMath::Max(0, Now) + Offset + All.Num()) % All.Num()].Id);
}

void SScrapRoot::ChooseCharacter(FName Id)
{
	Picked = Chosen = Id;
	Rebuild();
}

void SScrapRoot::StartChosen()
{
	if (Chosen.IsNone()) { AScrapAudio::Play(Controller.Get(), "Deny"); return; }
	if (AScrapGameMode* Game = GetGame()) Game->StartRun(Chosen);
}

void SScrapRoot::RunAgain()
{
	AScrapGameMode* Game = GetGame();
	if (!Game) return;
	if (Game->GetPhase() != EScrapPhase::Victory) { Game->StartRun(); return; }
	Game->GoToMainMenu();
	OpenPage(EScrapPage::Characters);
}

TSharedRef<SWidget> SScrapRoot::BuildCharacters()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	if (!B.FindCharacter(Picked)) Picked = B.FindCharacter(Save.LastCharacter) ? Save.LastCharacter : B.Characters[0].Id;
	const FScrapCharacterDef& Shown = *B.FindCharacter(Picked);
	const FScrapCharacterDef* Mine = B.FindCharacter(Chosen);
	GetGame()->PreviewCharacter(Picked);

	const bool bRounds = Save.Mode == EScrapMode::Rounds;
	const int32 Level = B.FindLevelIndex(Save.PickedDifficulty);
	const FScrapRecord Records = Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(B.DifficultyLevels[Level].Id, Save.PickedMap));
	const FScrapRecord Endless = Save.GetRecord(EScrapMode::NeverEnding, UScrapSave::LevelKey(B.DifficultyLevels[0].Id, Save.PickedMap));
	const FScrapMapDef& Map = B.FindMap(Save.PickedMap);
	const TSharedRef<SHorizontalBox> LevelRow = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
		[
			Label(FString::Printf(TEXT("Difficulty  (%s)"), *Hint(TEXT("1-5"), TEXT("LB / RB"))), 17, bRounds ? ScrapStyle::Cream : ScrapStyle::Muted,
				false)
		];
	for (int32 i = 0; i < B.DifficultyLevels.Num(); ++i)
		LevelRow->AddSlot().AutoWidth().Padding(4, 0)
		[
			MakeButton(FString::Printf(TEXT("%d  %s"), i + 1, *B.DifficultyLevels[i].DisplayName), bRounds && i == Level,
				[this, i]() { SetDifficulty(i); }, bRounds, 16, 184, FString::Printf(TEXT("Difficulty %d"), i + 1))
		];

	// Never more than three rows, or the start button falls off the screen.
	const int32 Columns = FMath::Max(6, FMath::DivideAndRoundUp(B.Characters.Num(), 3));
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(5.f);
	for (int32 i = 0; i < B.Characters.Num(); ++i)
	{
		const FScrapCharacterDef& C = B.Characters[i];
		const FName Id = C.Id;
		const int32 Best = Records.RoundBy.FindRef(Id), Wins = Records.WinsBy.FindRef(Id);
		const float Longest = Endless.LongestBy.FindRef(Id);
		const FString Record = Save.Mode == EScrapMode::NeverEnding
			? (Longest > 0.f ? TEXT("Longest ") + UScrapRun::FormatTime(Longest) : FString(TEXT("New"))) : Wins > 0
				? FString::Printf(TEXT("Won %d"), Wins) : Best > 0 ? FString::Printf(TEXT("Best round %d"), Best) : FString(TEXT("New"));
		TSharedPtr<SButton> Button;
		Grid->AddSlot(i % Columns, i / Columns)
		[
			SNew(SBox).WidthOverride(1140.f / Columns - 10.f).HeightOverride(156)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Wins > 0 ? 4 : 1, Id == Chosen)).Padding(4)
				[
					SAssignNew(Button, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
					.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
					.OnClicked_Lambda([this, Id, Name = C.DisplayName]() { AScrapAudio::Play(Controller.Get(), "Click"); Selected = Name;
						ChooseCharacter(Id); return FReply::Handled(); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Picture(TEXT("Char_") + Id.ToString(), 66) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)
						[
							Label(C.DisplayName, C.DisplayName.Len() > 10 ? 15 : 17)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							Id == Chosen ? Label(TEXT("SELECTED"), 13, ScrapStyle::Orange)
								: Label(Record, 13, Wins > 0 ? ScrapStyle::Gold : Soft, false)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ BadgeRow(Id, 20) ]
					]
				]
			]
		];
		Buttons.Add(C.DisplayName, Button);
		Presses.Add(C.DisplayName, [this, Id]() { AScrapAudio::Play(Controller.Get(), "Click"); ChooseCharacter(Id); });
	}

	const FScrapWeaponDef* W = B.FindWeapon(Shown.StartingWeapon);
	const FString Effects = ClankerEffects(Shown);

	const int32 Pilot = GetGame()->NextPilot;
	const TSharedRef<SHorizontalBox> MapRow = SNew(SHorizontalBox);
	for (int32 i = 0; i < B.Maps.Num(); ++i)
		MapRow->AddSlot().AutoWidth().Padding(4, 0)
		[
			MakeButton(B.Maps[i].DisplayName, B.Maps[i].Id == Map.Id, [this, i]() { SetMap(i); }, true, 16, 175, TEXT("Map ") + B.Maps[i].DisplayName)
		];
	const TSharedRef<SWidget> Top = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
		[
			Label(FString::Printf(TEXT("Map  (%s)"), *Hint(TEXT("M"), TEXT("X"))), 17, ScrapStyle::Cream, false)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 36, 0)[ MapRow ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(TEXT("Game mode"), 17, ScrapStyle::Cream, false) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)
		[
			MakeButton(TEXT("20 rounds"), Save.Mode == EScrapMode::Rounds, [this]() { SetMode(EScrapMode::Rounds); }, true, 16, 190)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)
		[
			MakeButton(TEXT("Never ending"), Save.Mode == EScrapMode::NeverEnding, [this]() { SetMode(EScrapMode::NeverEnding); }, true, 16, 190)
		];
	const TSharedRef<SWidget> Middle = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ Grid ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(20, 5, 0, 5)
			[
				SNew(SBox).HeightOverride(488)
				[
					Panel(SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Shown.DisplayName, 30, ScrapStyle::Gold) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)
						[
							SNew(SBox).HeightOverride(74)[ Fit(Label(Shown.Description, 15, Soft, false, 330.f), VAlign_Top) ]
						]
						+ SVerticalBox::Slot().FillHeight(1).Padding(0, 4)[ Fit(Label(Effects, 17), VAlign_Center) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)
						[
							Label(W ? TEXT("Starts with the ") + W->DisplayName : FString(TEXT("Fights without weapons")), 16, ScrapStyle::Teal)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)
						[
							W ? Picture(TEXT("Gun_") + Shown.StartingWeapon.ToString(), 80) : SNullWidget::NullWidget
						], 370, 20)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)[ LevelRow ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)
		[
			Label(bRounds ? B.DifficultyLevels[Level].Description
				: FString(TEXT("One big shop, then one fight that never stops. Difficulty levels are for the 20 round mode.")), 15, Soft, false)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
			[
				Label(FString::Printf(TEXT("View  (%s)"), *Hint(TEXT("V"), TEXT("Y"))), 17, ScrapStyle::Cream, false)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)
			[
				MakeButton(TEXT("First person"), Save.bStartFirstPerson, [this]() { SetStartView(true); }, true, 18, 170)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)
			[
				MakeButton(TEXT("Overhead"), !Save.bStartFirstPerson, [this]() { SetStartView(false); }, true, 18, 170)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0, 14, 0)
			[
				Label(Controller->IsUsingPad() ? FString(TEXT("Who plays")) : FString(TEXT("Who plays  (B)")), 17, ScrapStyle::Cream, false)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Me"), Pilot == 0, [this]() { SetPilot(0); }, true, 18, 110) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Good bot"), Pilot == 1, [this]() { SetPilot(1); }, true, 18, 150) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Expert bot"), Pilot == 2, [this]() { SetPilot(2); }, true, 18, 160) ]
		]
		;
	return Frame(TEXT("CHOOSE YOUR CLANKER"), Top, Middle,
			Mine ? TEXT("Selected:  ") + Mine->DisplayName : Hint(TEXT("Click a clanker to select it"), TEXT("Press A on a clanker to select it")),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Back"), false, [this]() { ClosePage(); }, true, 20, 220) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(FString::Printf(TEXT("%s  (%s)"), Pilot > 0 ? TEXT("Watch the bot") : TEXT("Start run"),
					*Hint(TEXT("Enter"), TEXT("Menu"))), Mine != nullptr, [this]() { StartChosen(); }, Mine != nullptr, 22, 340, TEXT("Start run"))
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
		Rows->AddSlot().AutoHeight().Padding(0, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 16, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(TEXT("\u2013"), false, [Less, Changed]() { Less(); Changed(); }, true, 16, 52, Name + TEXT(" -"))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(Value, 16) ] ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(TEXT("+"), false, [More, Changed]() { More(); Changed(); }, true, 16, 52, Name + TEXT(" +"))
			]
		];
	};
	auto Toggle = [&](const FString& Name, bool bValue, const FString& On, const FString& Off, TFunction<void()> Flip)
	{
		Rows->AddSlot().AutoHeight().Padding(0, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 16, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(bValue ? On : Off, false, [Flip, Changed]() { Flip(); Changed(); }, true, 16, 254, Name)
			]
		];
	};
	static const int32 Heights[] = { 540, 720, 900, 1080, 1440 };
	auto StepHeight = [&Save](int32 By)
	{
		int32 Now = 0;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Heights); ++i) if (Heights[i] <= Save.RenderHeight) Now = i;
		Save.RenderHeight = Heights[FMath::Clamp(Now + By, 0, static_cast<int32>(UE_ARRAY_COUNT(Heights)) - 1)];
	};

	// A switch and a volume. Turning the volume up or down also switches it on, as that is what was meant.
	auto Sound = [&](const FString& Name, bool& bOn, float& Value)
	{
		auto Step = [&bOn, &Value](float By) { bOn = true; Value = FMath::Clamp(FMath::RoundToFloat((Value + By) * 10.f) / 10.f, 0.f, 1.f); };
		Rows->AddSlot().AutoHeight().Padding(0, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 16, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
			[
				MakeButton(bOn ? TEXT("On") : TEXT("Off"), bOn, [&bOn, Changed]() { bOn = !bOn; Changed(); }, true, 16, 80, Name + TEXT(" switch"))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(TEXT("\u2013"), false, [Step, Changed]() { Step(-0.1f); Changed(); }, true, 16, 52, Name + TEXT(" -"))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)
				[
					Label(FString::Printf(TEXT("%.0f%%"), Value * 100.f), 16, bOn ? ScrapStyle::Cream : ScrapStyle::Muted)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(TEXT("+"), false, [Step, Changed]() { Step(0.1f); Changed(); }, true, 16, 52, Name + TEXT(" +"))
			]
		];
	};
	Sound(TEXT("Sound effects"), Save.bEffects, Save.EffectsVolume);
	Sound(TEXT("Music"), Save.bMusic, Save.MusicVolume);
	Row(TEXT("Mouse sensitivity"), FString::Printf(TEXT("%.1f"), Save.MouseSensitivity),
		[&Save]() { Save.MouseSensitivity = FMath::Max(0.1f, Save.MouseSensitivity - 0.1f); },
			[&Save]() { Save.MouseSensitivity = FMath::Min(5.f, Save.MouseSensitivity + 0.1f); });
	Row(TEXT("Controller look speed"), FString::Printf(TEXT("%.1f"), Save.StickSpeed),
		[&Save]() { Save.StickSpeed = FMath::Max(0.3f, Save.StickSpeed - 0.1f); },
			[&Save]() { Save.StickSpeed = FMath::Min(3.f, Save.StickSpeed + 0.1f); });
	Row(TEXT("Field of view"), FString::Printf(TEXT("%.0f"), Save.FieldOfView),
		[&Save]() { Save.FieldOfView = FMath::Max(70.f, Save.FieldOfView - 5.f); },
			[&Save]() { Save.FieldOfView = FMath::Min(120.f, Save.FieldOfView + 5.f); });
	Row(TEXT("Picture detail"), FString::Printf(TEXT("%dp"), Save.RenderHeight), [StepHeight]() { StepHeight(-1); },
		[StepHeight]() { StepHeight(1); });
	Toggle(TEXT("Look up and down"), Save.bInvertY, TEXT("Inverted"), TEXT("Normal"), [&Save]() { Save.bInvertY = !Save.bInvertY; });
	Toggle(TEXT("First person auto-fire"), Save.bAutoFire, TEXT("On"), TEXT("Off"), [&Save]() { Save.bAutoFire = !Save.bAutoFire; });
	Toggle(TEXT("Damage numbers"), Save.bDamageNumbers, TEXT("On"), TEXT("Off"), [&Save]() { Save.bDamageNumbers = !Save.bDamageNumbers; });
	Toggle(TEXT("Camera shake"), Save.bCameraShake, TEXT("On"), TEXT("Off"), [&Save]() { Save.bCameraShake = !Save.bCameraShake; });
	Toggle(TEXT("Display"), Save.bFullscreen, TEXT("Full screen"), TEXT("Window"), [&Save]() { Save.bFullscreen = !Save.bFullscreen; });

	return Frame(TEXT("SETTINGS"), Line(TEXT("Lower the picture detail if the game feels slow.")), Panel(Rows, 640, 24), FString(),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Change controls"), false, [this]() { OpenPage(EScrapPage::Keys); }, true, 18, 240)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Reset to normal"), false, [Changed]() { UScrapSave::Get().ResetSettings(); Changed(); }, true, 18, 240)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Done"), true, [this]() { ClosePage(); }, true, 20, 240) ],
		0.82f);
}

TSharedRef<SWidget> SScrapRoot::BuildHowToPlay()
{
	auto Block = [](const FString& Title, const FString& Body)
	{
		return Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(Title, 20, ScrapStyle::Gold) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Body, 15, ScrapStyle::Cream, false, 316.f) ], 350, 16);
	};
	// Follows the player's own controls.
	auto K = [](FName Id) { return FString::Printf(TEXT("%s (%s)"), *ScrapKeys::Hint(Id, false), *ScrapKeys::Hint(Id, true)); };
	const FString Walk = FString::Printf(TEXT("%s, %s, %s and %s"), *ScrapKeys::Hint("MoveUp", false), *ScrapKeys::Hint("MoveLeft", false),
		*ScrapKeys::Hint("MoveDown", false), *ScrapKeys::Hint("MoveRight", false));
	return Frame(TEXT("HOW TO PLAY"), Line(TEXT("Xbox controller buttons are in brackets. You can change every control in Settings.")),
			SNew(SUniformGridPanel).SlotPadding(7.f)
			+ SUniformGridPanel::Slot(0, 0)
			[
				Block(TEXT("Survive"), TEXT("Each round is timed. Stay alive until the clock runs out. Evil clankers rear back with red eyes before they bite: step aside and they miss. In round 20, destroy the boss or outlast the clock to win."))
			]
			+ SUniformGridPanel::Slot(1, 0)
			[
				Block(TEXT("Two views"), FString::Printf(TEXT("Pick your view before a run. Overhead, your weapons aim themselves. In first person you aim: %s turns auto-fire on or off, and %s fires by hand."), *K("AutoFire"), *K("Fire")))
			]
			+ SUniformGridPanel::Slot(2, 0)
			[
				Block(TEXT("Move"), FString::Printf(TEXT("%s or the left stick to move, %s to jump. Leave the red circles on the floor, as something is about to land there. Jump over rolling shockwaves. %s makes the game 2x or 4x as fast."), *Walk, *K("Jump"), *K("GameSpeed")))
			]
			+ SUniformGridPanel::Slot(3, 0)
			[
				Block(TEXT("Shop"), TEXT("Evil clankers drop bolts to spend between rounds. Bolts you miss are lost, except for the share your Harvest brings in. Lock a card to keep it, or pay to reroll. Two of the same weapon at the same tier combine, and weapons from one set give a bonus together."))
			]
			+ SUniformGridPanel::Slot(0, 1)
			[
				Block(TEXT("Level ups"), TEXT("Every kill fills the green bar, and it carries on through the whole run. For each level, pick one of three small upgrades after the round, or pay bolts for three others."))
			]
			+ SUniformGridPanel::Slot(1, 1)
			[
				Block(TEXT("Specials"), FString::Printf(TEXT("After round 10, choose one of three random specials. You keep it for the run. Deal damage to charge it, then press %s. It starts empty every round."), *K("Special")))
			]
			+ SUniformGridPanel::Slot(2, 1)
			[
				Block(TEXT("Endless"), TEXT("After you win, you can carry on into endless, with no more shops or level ups. Or pick Never Ending mode: one big shop, then one fight, where level ups pause the fight."))
			]
			+ SUniformGridPanel::Slot(3, 1)
			[
				Block(TEXT("Watch for"), TEXT("Mystery boxes hold a free item, and any you miss are brought to you after the round. A golden Bolt Bandit sometimes runs past with a sack of bolts. Catch it! Menders heal their friends, so scrap them first. The Help page lists every evil clanker."))
			],
		FString(), MakeButton(TEXT("Got it"), true, [this]() { ClosePage(); }, true, 20, 260),
		0.85f);
}

TSharedRef<SWidget> SScrapRoot::BuildPause()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	TWeakObjectPtr<AScrapController> PC = Controller;
	return Frame(TEXT("PAUSED"), Line(Game->CountsForStats() ? TEXT(" ") : Game->IsWatching()
		? TEXT("A bot is playing, so this run does not count towards your stats") : TEXT("This run does not count towards your stats")),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 50, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
			[
				MakeButton(TEXT("Resume"), true, [PC]() { if (PC.IsValid()) PC->SetPauseMenu(false); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Help"), false, [this]() { OpenPage(EScrapPage::Help); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
			[
				MakeButton(TEXT("Cheats"), false, [this, Game]() { OpenPage(Game.IsValid() && Game->HasCheats() ? EScrapPage::Cheats
					: EScrapPage::CheatWarning); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
			[
				MakeButton(TEXT("Restart run"), false, [Game]() { if (Game.IsValid()) Game->StartRun(); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
			[
				MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ BuildStats(320, 470) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ BuildItems() ]
		],
		FString(), SNullWidget::NullWidget, 0.78f);
}

TSharedRef<SWidget> SScrapRoot::BuildEnd(bool bWon)
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	const UScrapRun& Run = *Game->GetRun();
	const bool bEndless = Game->IsEndless();
	const FString Lasted = UScrapRun::FormatTime(Game->GetEndlessTime());
	const FString Summary = FString::Printf(TEXT("%s        %s        Level %d        Scrapped %d        Damage dealt %d        Score %d"),
		*Run.GetCharacter().DisplayName,
		bEndless ? *(TEXT("Survived ") + Lasted) : *FString::Printf(TEXT("Round %d of %d%s"), Game->GetRound(), Game->GetRoundCount(),
			Game->GetMode() == EScrapMode::Rounds ? *(TEXT("        ") + Game->GetLevel().DisplayName) : TEXT("")), Run.Level, Run.Kills,
				FMath::RoundToInt(Run.DamageDealt), Game->GetScore());
	const TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
	if (bWon) Choices->AddSlot().AutoWidth().Padding(8, 0)
	[
		MakeButton(FString::Printf(TEXT("Continue to endless  (%s)"), *Hint(TEXT("C"), TEXT("X"))), true,
			[Game]() { if (Game.IsValid()) Game->ContinueToEndless(); }, true, 20, 420, TEXT("Endless"))
	];
	else if (!bEndless) Choices->AddSlot().AutoWidth().Padding(8, 0)
	[
		MakeButton(FString::Printf(TEXT("Restart level and continue  (%s)"), *Hint(TEXT("C"), TEXT("X"))), false, [this]() { AskContinue(); }, true,
			20, 420, TEXT("Continue"))
	];
	return Frame(bWon ? TEXT("STILL TICKING") : TEXT("SCRAPPED"),
		Line(bWon ? (!Game->GetBoss() ? FString() : Game->WasBossKilled() ? Game->GetBoss()->Outro
			: FString::Printf(TEXT("You outlasted %s."), *Game->GetBoss()->DisplayName)) + TEXT(" ") + Game->GetMap().DisplayName
				+ TEXT(" is yours.") : !bEndless ? Game->GetMap().DisplayName + TEXT(" keeps what it breaks.")
					: FString(Game->GetMode() == EScrapMode::NeverEnding ? TEXT("You lasted ") : TEXT("You won, then lasted another ")) + Lasted
						+ (Game->GetMode() == EScrapMode::NeverEnding ? TEXT(" in Never Ending mode.") : TEXT(" in endless.")), 20),
							SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
		[
			Label(!Game->GetKilledBy().IsEmpty() && !bWon ? TEXT("Scrapped by: ") + Game->GetKilledBy() : bWon && Game->IsNewBadge()
				? FString::Printf(TEXT("New win badge: %s on %s"), *Run.GetCharacter().DisplayName, *Game->GetLevel().DisplayName)
					: FString(TEXT(" ")), 18, ScrapStyle::Gold)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
		[
			Label(Game->IsNewBest() && bEndless ? FString(TEXT("New longest time!")) : Game->IsNewBest()
				? FString::Printf(TEXT("New best for %s"), *Run.GetCharacter().DisplayName) : Game->CountsForStats() ? FString(TEXT(" "))
					: FString(Game->IsWatching() ? TEXT("A bot played, so this run does not count towards your stats") : Game->HasCheats()
						? TEXT("Cheats were on, so this run does not count towards your stats")
							: TEXT("You continued after losing, so this no longer counts towards your stats")), 18, ScrapStyle::Teal)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)[ Label(Summary, 17) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildStats(340, 500) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildHaul(1160, 500) ]
		],
		bWon ? FString(Game->CountsForStats() ? TEXT("Your win is already saved. ") : TEXT(""))
			+ TEXT("Endless is one last fight with no shops or level ups, and it lasts until you do.")
				+ (UScrapBalance::Get().DifficultyLevels.IsValidIndex(Game->GetLevelIndex() + 1)
					? FString::Printf(TEXT("\nReady for more? Try difficulty %d, %s."), Game->GetLevelIndex() + 2, *UScrapBalance::Get()
						.DifficultyLevels[Game->GetLevelIndex() + 1].DisplayName) : FString(TEXT("\nThat was the hardest difficulty there is.")))
							: bEndless || !Game->CountsForStats() ? FString(TEXT(" "))
								: FString(TEXT("If you continue, the rest of this run does not count towards your stats.")),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }, true, 20, 260)
			]
			+ SHorizontalBox::Slot().AutoWidth()[ Choices ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(FString::Printf(TEXT("%s  (%s)"), bWon ? TEXT("New run") : TEXT("Restart run"), *Hint(TEXT("Enter"), TEXT("A"))), true,
					[this]() { RunAgain(); }, true, 20, 320, bWon ? TEXT("New run") : TEXT("Restart run"))
			],
		0.7f, bWon ? ScrapStyle::Gold : ScrapStyle::Red);
}

/** Everything you ended the run with, one row each. */
TSharedRef<SWidget> SScrapRoot::BuildHaul(float Wide, float Tall)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun& Run = *GetGame()->GetRun();
	const float Regen = Run.GetCharacter().RegenScale, Place = GetItemScroll();
	constexpr float ImageWide = 74.f, NameWide = 250.f, CountWide = 74.f, TotalWide = 270.f;
	const float EffectWide = Wide - ImageWide - NameWide - CountWide - TotalWide - 70.f;
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	auto Text = [](const FString& What, int32 Size, const FLinearColor& Color, bool bBold, float Wrap) { return SNew(STextBlock)
		.Text(FText::FromString(What)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(Wrap); };
	auto Row = [&](TSharedRef<SWidget> Image, TSharedRef<SWidget> Name, TSharedRef<SWidget> Count, TSharedRef<SWidget> Effect,
		TSharedRef<SWidget> Total) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(ImageWide).HAlign(HAlign_Center)[ Image ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[ SNew(SBox).WidthOverride(NameWide)[ Name ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(CountWide).HAlign(HAlign_Center)[ Count ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(EffectWide)[ Effect ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[ SNew(SBox).WidthOverride(TotalWide)[ Total ] ];
	};
	int32 Rows = 0, Things = 0;
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, int32 Count, const FString& Effect, const FString& Total,
		const FLinearColor& Color)
	{
		List->AddSlot().AutoHeight().Padding(0, 0, 8, 3)
		[
			SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, Rows++ % 2 == 0 ? 0.05f : 0.015f))
				.Padding(FMargin(4, 5))
			[
				Row(Fit(Picture(Image, 40), VAlign_Center),
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Text(Name, 14, Color, true, NameWide - 6.f) ]
					+ SVerticalBox::Slot().AutoHeight()[ Text(Kind, 11, Soft, false, NameWide - 6.f) ],
					Text(Count > 0 ? FString::Printf(TEXT("x%d"), Count) : FString(TEXT(" ")), 14, ScrapStyle::Cream, true, 0.f),
					Text(Effect.Replace(TEXT("\n"), TEXT(" ")), 12, ScrapStyle::Cream, false, EffectWide - 6.f),
					Text(Total, 12, ScrapStyle::Green, true, TotalWide - 6.f))
			]
		];
	};
	auto Bright = [](int32 Tier) { return Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Tier), FLinearColor::White, 0.45f) : ScrapStyle::Cream; };
	for (const FScrapOwnedWeapon& Own : Run.Weapons)
		if (const FScrapWeaponDef* W = B.FindWeapon(Own.Id))
			Add(TEXT("Gun_") + Own.Id.ToString(), W->DisplayName + TierName(Own.Tier), TEXT("Weapon,  ") + UScrapRun::SetNames(*W), 0,
				WeaponEffect(*W, Own.Tier).Replace(TEXT("\n"), TEXT(",  ")),
				Own.bFought ? FString::Printf(TEXT("%s damage and %d %s\nin the last fight"), *Amount(Own.RoundDamage), Own.RoundKills,
					Own.RoundKills == 1 ? TEXT("kill") : TEXT("kills")) : FString(), Bright(Own.Tier));
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName, TEXT("Special"), 0, SpecialEffect(*S), FString(),
		FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
	// The rarest first.
	TArray<const FScrapItemDef*> Mine;
	for (const TPair<FName, int32>& Pair : Run.Items) if (const FScrapItemDef* I = B.FindItem(Pair.Key); I) { Mine.Add(I); Things += Pair.Value; }
	Mine.StableSort([](const FScrapItemDef& X, const FScrapItemDef& Y) { return X.Tier != Y.Tier ? X.Tier > Y.Tier : X.DisplayName < Y.DisplayName;
		});
	for (const FScrapItemDef* I : Mine)
	{
		const int32 Count = Run.Items.FindRef(I->Id);
		// Lines that belong together keep their comma.
		FString Total = UScrapRun::DescribeMods(I->Mods, Count, Regen).Replace(TEXT("\n"), TEXT(",  "));
		Add(ItemPicture(*I), I->DisplayName, UScrapRun::RarityName(I->Tier) + FString(TEXT(" item")), Count, UScrapRun::DescribeItem(*I, Regen),
			Count > 1 ? Total : FString(), Bright(I->Tier));
	}
	const TSharedRef<SWidget> Body = Rows > 0 ? StaticCastSharedRef<SWidget>(List) : Label(TEXT("Nothing yet"), 14, Soft, false);
	const TSharedRef<SWidget> Inside = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(6, 0, 6, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left)
			[
				Label(FString::Printf(TEXT("What you ended with:  %d weapons,  %d items"), Run.Weapons.Num(), Things), 15)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(Hint(TEXT("Scroll with the mouse wheel or the arrow keys"), TEXT("Scroll with the right stick")), 11, Soft, false)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 4)
		[
			Row(SNullWidget::NullWidget, Text(TEXT("Name"), 12, ScrapStyle::Gold, true, 0.f), Text(TEXT("Owned"), 12, ScrapStyle::Gold, true, 0.f),
				Text(TEXT("What it does"), 12, ScrapStyle::Gold, true, 0.f), Text(TEXT("All together"), 12, ScrapStyle::Gold, true, 0.f))
		]
		+ SVerticalBox::Slot().FillHeight(1)[ SAssignNew(ItemList, SScrollBox).ScrollBarAlwaysVisible(true) + SScrollBox::Slot()[ Body ] ];
	ItemList->SetScrollOffset(Place);
	return SNew(SBox).HeightOverride(Tall)[ Panel(Inside, Wide, 10) ];
}

void SScrapRoot::SetMode(EScrapMode Mode)
{
	UScrapSave::Get().Mode = Mode;
	UScrapSave::Get().Store();
	Rebuild();
}

void SScrapRoot::CaptureKey(const FKey& Key)
{
	const bool bPad = KeySlot >= 2, bSpare = KeySlot % 2 == 1;
	const FName Id = KeyAction;
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right) { KeyAction = NAME_None; KeyNote = TEXT("Nothing changed."); }
	else if (Key == EKeys::Delete && bSpare)
	{
		ScrapKeys::Set(Id, KeySlot, FKey());
		KeyAction = NAME_None;
		KeyNote = TEXT("Cleared.");
	}
	else if (!ScrapKeys::IsAllowed(Key, bPad)) KeyNote = bPad ? TEXT("Press a button on the controller, or Esc to cancel.")
		: TEXT("Press a key or mouse button, or Esc to cancel.");
	else
	{
		const FString Other = ScrapKeys::Set(Id, KeySlot, Key);
		KeyAction = NAME_None;
		KeyNote = TEXT("Saved.");
		if (!Other.IsEmpty()) KeyNote = FString::Printf(TEXT("Saved. \"%s\" was using %s, so the two swapped."), *Other, *ScrapKeys::Name(Key));
	}
	// Never leave something without any button at all unnoticed.
	for (const ScrapKeys::FAction& A : ScrapKeys::All())
		for (const int32 First : { 0, 2 })
			if (!(First == 2 && A.bStick) && !ScrapKeys::Get(A.Id, First).IsValid() && !ScrapKeys::Get(A.Id, First + 1).IsValid())
				KeyNote = FString::Printf(TEXT("\"%s\" has no %s now. Give it a new one."), A.Label, First == 0 ? TEXT("key")
					: TEXT("controller button"));
	if (Controller.IsValid()) Controller->ApplyKeys();
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildKeys()
{
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Row = [&](const TSharedRef<SWidget>& Name, TFunctionRef<TSharedRef<SWidget>(int32)> Cell)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(230).HAlign(HAlign_Left)[ Name ]
		];
		for (int32 i = 0; i < ScrapKeys::NumSlots; ++i)
			Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(i == 2 ? 26 : 5, 0, 0, 0)
			[
				SNew(SBox).WidthOverride(200).HAlign(HAlign_Fill)[ Cell(i) ]
			];
		Rows->AddSlot().AutoHeight().Padding(0, 2)[ Line ];
	};
	static const TCHAR* const Heads[] = { TEXT("Keyboard and mouse"), TEXT("Spare"), TEXT("Xbox controller"), TEXT("Spare") };
	Row(SNullWidget::NullWidget, [](int32 i) -> TSharedRef<SWidget> { return Label(Heads[i], 14, ScrapStyle::Gold); });
	for (const ScrapKeys::FAction& A : ScrapKeys::All())
		Row(Label(A.Label, 17, ScrapStyle::Cream, false), [&](int32 i) -> TSharedRef<SWidget>
		{
			if (i == 2 && A.bStick) return Label(TEXT("Left stick  (always)"), 15, Soft, false);
			if (ScrapKeys::IsFixed(A.Id, i)) return Label(ScrapKeys::Name(ScrapKeys::Get(A.Id, i)) + TEXT("  (always)"), 15, Soft, false);
			const bool bWaiting = KeyAction == A.Id && KeySlot == i;
			return MakeButton(bWaiting ? FString(i >= 2 ? TEXT("Press a button") : TEXT("Press a key")) : ScrapKeys::Name(ScrapKeys::Get(A.Id, i)),
				bWaiting,
				[this, Id = A.Id, i]() { KeyAction = Id; KeySlot = i; KeyNote.Reset(); Rebuild(); }, true, 15, 200,
					FString::Printf(TEXT("%s %d"), *A.Id.ToString(), i + 1));
		});
	return Frame(TEXT("CONTROLS"), Label(KeyNote.IsEmpty() ? FString(TEXT(" ")) : KeyNote, 17, ScrapStyle::Gold), Panel(Rows, 1130, 24),
		TEXT("Click a control, then press what you want to use. Esc cancels, and Delete empties a spare. Aiming always uses the mouse and right stick."),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Reset controls"), false, [this]() { ScrapKeys::Reset(); KeyAction = NAME_None;
					KeyNote = TEXT("Controls are back to normal."); if (Controller.IsValid()) Controller->ApplyKeys(); Rebuild(); }, true, 18, 240)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Done"), true, [this]() { ClosePage(); }, true, 20, 240) ],
		0.85f);
}

void SScrapRoot::SetDifficulty(int32 Index)
{
	const TArray<FScrapLevelDef>& All = UScrapBalance::Get().DifficultyLevels;
	if (!All.IsValidIndex(Index) || UScrapSave::Get().Mode != EScrapMode::Rounds) return;
	RecordDifficulty = Index; // achievements open on the same one
	UScrapSave::Get().PickedDifficulty = All[Index].Id;
	UScrapSave::Get().Store();
	Rebuild();
}
