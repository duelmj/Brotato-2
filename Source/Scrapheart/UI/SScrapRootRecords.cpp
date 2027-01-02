// The Achievements screen: achievements, win badges, records and lifetime stats, and the message when one is earned.
#include "SScrapRoot.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapStyle.h"
#include "ScrapSwarm.h"
#include "ScrapText.h"
#include "ScrapWidgets.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

void SScrapRoot::OpenAwards(int32 Tab)
{
	AwardTab = Tab;
	OpenPage(EScrapPage::Achievements);
}

void SScrapRoot::TurnAwardTab(int32 By)
{
	AwardTab = (AwardTab + By + UE_ARRAY_COUNT(AwardTabs)) % UE_ARRAY_COUNT(AwardTabs);
	AScrapAudio::Play(Controller.Get(), "Hover");
	Rebuild();
	Selected = AwardButton(AwardTab);
}

TSharedRef<SWidget> SScrapRoot::BuildToast()
{
	auto Def = [this]() -> const FScrapAchievementDef*
	{
		const AScrapGameMode* Game = GetGame();
		const FName Id = Game ? Game->GetToast() : NAME_None;
		return Id.IsNone() ? nullptr : UScrapBalance::Get().Achievements.FindByPredicate([Id](const FScrapAchievementDef& A) { return A.Id == Id; });
	};
	return SNew(SBox).WidthOverride(430).Visibility_Lambda([Def]() { return Def() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(4)).Padding(FMargin(18, 10))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
			[
				SNew(SImage).Image_Lambda([Def]() { const FScrapAchievementDef* A = Def();
					return ScrapStyle::Picture(A ? A->Picture : FString(TEXT("Badge_Normal")), 64); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("Achievement completed"))).Font(ScrapStyle::Font(14, false))
						.ColorAndOpacity(ScrapStyle::Teal)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text_Lambda([Def]() { const FScrapAchievementDef* A = Def();
						return FText::FromString(A ? A->DisplayName : FString()); }).Font(ScrapStyle::Font(22, true))
							.ColorAndOpacity(ScrapStyle::Gold)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text_Lambda([Def]() { const FScrapAchievementDef* A = Def();
						return FText::FromString(A ? A->Description : FString()); }).Font(ScrapStyle::Font(14, false))
							.ColorAndOpacity(ScrapStyle::Cream)
				]
			]
		]
	];
}

TSharedRef<SWidget> SScrapRoot::BuildAchievements()
{
	HelpList.Reset();
	const UScrapSave& Save = UScrapSave::Get();
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < UE_ARRAY_COUNT(AwardTabs); ++i)
		Tabs->AddSlot().AutoWidth().Padding(5, 0)
		[
			MakeButton(AwardTabs[i], i == AwardTab, [this, i]() { TurnAwardTab(i - AwardTab); }, true, 18, 230, AwardButton(i))
		];
	const TSharedRef<SWidget> Body = AwardTab == 0 ? BuildAwards() : AwardTab == 1 ? BuildBadges() : AwardTab == 2 ? BuildRecords() : BuildLifetime();
	const FString Note = AwardTab == 0 ? FString::Printf(TEXT("%d of %d completed.  "), Save.NumCompleted(), UScrapBalance::Get().Achievements.Num())
		: FString();
	return Frame(AwardTab == 3 ? TEXT("STATS") : TEXT("ACHIEVEMENTS"), Tabs, SNew(SBox).HeightOverride(BodyHeight)
	[
		Body
	], Note + TEXT("Runs with cheats, or continued after losing, are not counted."),
		MakeButton(TEXT("Close"), true, [this]() { ClosePage(); }, true, 20, 260),
		0.88f);
}

TSharedRef<SWidget> SScrapRoot::BuildAwards()
{
	const UScrapSave& Save = UScrapSave::Get();
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	for (const FScrapAchievementDef& A : UScrapBalance::Get().Achievements)
	{
		const bool bDone = Save.IsCompleted(A.Id);
		const double Now = FMath::Min<double>(Save.Progress(A.Key), A.Target);
		const bool bTime = A.Key == "BestNever" || A.Key == "BestEndless";
		const FString State = bDone ? FString(TEXT("Completed")) : bTime ? UScrapRun::FormatTime(Now) + TEXT(" / ") + UScrapRun::FormatTime(A.Target)
			: FText::AsNumber(FMath::FloorToInt64(Now)).ToString() + TEXT(" / ") + FText::AsNumber(FMath::RoundToInt64(A.Target)).ToString();
		Grid->AddSlot(Count % 3, Count / 3)
		[
			SNew(SBox).WidthOverride(400).HeightOverride(112)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(bDone ? 4 : 1)).Padding(FMargin(14, 8))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
					[
						SNew(SBox).WidthOverride(76).HAlign(HAlign_Center)
						[
							SNew(SImage).Image(ScrapStyle::Picture(A.Picture, A.Picture.StartsWith(TEXT("Map_")) ? 43
								: A.Picture.StartsWith(TEXT("Gun_")) ? 46 : 72))
									.ColorAndOpacity(bDone ? FLinearColor::White : FLinearColor(0.22f, 0.22f, 0.25f))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Label(A.DisplayName, 17, bDone ? ScrapStyle::Gold : ScrapStyle::Cream) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 5)[ Label(A.Description, 13, Soft, false, 275.f) ]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
									.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
							]
							+ SOverlay::Slot().HAlign(HAlign_Left)
							[
								SNew(SBox).WidthOverride(275.f * (bDone ? 1.f : FMath::Clamp<float>(Now / A.Target, 0.f, 1.f)))
								[
									SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
										.BorderBackgroundColor(bDone ? FLinearColor(0.45f, 0.26f, 0.02f) : FLinearColor(0.03f, 0.25f, 0.25f))
								]
							]
							+ SOverlay::Slot().HAlign(HAlign_Center).Padding(0, 1)[ Label(State, 12, ScrapStyle::Cream) ]
						]
					]
				]
			]
		];
		++Count;
	}
	return SAssignNew(HelpList, SScrollBox).ScrollBarAlwaysVisible(true) + SScrollBox::Slot()[ Grid ];
}

/** A row for each clanker and a column for each difficulty. */
TSharedRef<SWidget> SScrapRoot::BuildBadges()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	const TSharedRef<SWidget> Places = MapTabs(RecordMap, TEXT("Badges "));
	const TSharedRef<SVerticalBox> Table = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(230) ];
	for (const FScrapLevelDef& L : B.DifficultyLevels) Head->AddSlot().AutoWidth()
	[
		SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(L.DisplayName, 16, ScrapStyle::Orange) ]
	];
	Table->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[ Head ];
	for (const FScrapCharacterDef& C : B.Characters)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(230)[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ Picture(TEXT("Char_") + C.Id.ToString(), 28) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(C.DisplayName, 17) ] ] ];
		for (const FScrapLevelDef& L : B.DifficultyLevels)
		{
			const int32 Wins = Save.GetWins(UScrapSave::LevelKey(L.Id, B.Maps[RecordMap].Id), C.Id);
			Row->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ Badge(L.Id, 28, Wins > 0) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					Label(Wins > 1 ? FString::Printf(TEXT("x%d"), Wins) : FString(), 14, ScrapStyle::Gold)
				] ] ];
		}
		Table->AddSlot().AutoHeight().Padding(0, 1)[ Row ];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
		[
			Label(FString::Printf(TEXT("Win a 20 round run to earn that clanker's badge.  %.0f of %d earned."), Save.Progress("Badges"),
				B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num()), 16, ScrapStyle::Cream, false)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Places ]
		+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center)[ SAssignNew(HelpList, SScrollBox) + SScrollBox::Slot()[ Panel(Table, 1040, 14) ] ];
}

TSharedRef<SWidget> SScrapRoot::BuildLifetime()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	auto Number = [](double N) { return FText::AsNumber(FMath::RoundToInt64(N)).ToString(); };
	auto Total = [&](const TCHAR* Key) { return Number(Save.GetTotal(Key)); };
	auto Share = [](double Part, double Whole) { return Whole > 0.0 ? FString::Printf(TEXT("%.0f%%"), 100.0 * Part / Whole) : FString(TEXT("-")); };
	auto Enemy = [&B](const FString& Id) { const int32 i = B.FindEnemyIndex(FName(Id)); return i != INDEX_NONE ? B.Enemies[i].DisplayName
		: ScrapHazard::Name(FName(Id)); };
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	auto Block = [&](const TCHAR* Title, const TArray<TPair<FString, FString>>& Lines)
	{
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 6)
		[
			Label(Title, 18, ScrapStyle::Orange)
		];
		for (const TPair<FString, FString>& L : Lines)
			List->AddSlot().AutoHeight().Padding(0, 2)[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[ Label(L.Key, 15, Soft, false) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Label(L.Value, 15) ] ];
		Grid->AddSlot(Count % 3, Count / 3)[ SNew(SBox).HeightOverride(304)[ Panel(List, 400, 16) ] ];
		++Count;
	};
	const double Runs = Save.Progress("Runs"), Wins = Save.Progress("Wins"), Seconds = Save.GetTotal("Seconds");
	const int32 Minutes = FMath::FloorToInt(Seconds / 60.0);
	double Played = 0.0, Killed = 0.0, Lost = 0.0, Gun = 0.0, Card = 0.0;
	const FScrapCharacterDef* Who = B.FindCharacter(FName(Save.Favourite(TEXT("As:"), &Played)));
	const FString Victim = Enemy(Save.Favourite(TEXT("Kill:"), &Killed)), Nemesis = Enemy(Save.Favourite(TEXT("Death:"), &Lost));
	const FScrapWeaponDef* Weapon = B.FindWeapon(FName(Save.Favourite(TEXT("Gun:"), &Gun)));
	const FScrapItemDef* Item = B.FindItem(FName(Save.Favourite(TEXT("Item:"), &Card)));
	const int32 NumItems = B.Items.Num();

	Block(TEXT("Career"), { { TEXT("Time played"), Minutes >= 60 ? FString::Printf(TEXT("%d h %d min"), Minutes / 60, Minutes % 60)
		: FString::Printf(TEXT("%d min"), Minutes) }, { TEXT("Runs finished"), Number(Runs) }, { TEXT("Wins"), Number(Wins) },
			{ TEXT("Win rate"), Share(Wins, Runs) },
		{ TEXT("Rounds survived"), Total(TEXT("Rounds")) }, { TEXT("Rounds without a scratch"), Total(TEXT("CleanRounds")) },
			{ TEXT("Highest level"), Total(TEXT("BestLevel")) }, { TEXT("Times scrapped"), Total(TEXT("Deaths")) } });
	Block(TEXT("Scrapping"), { { TEXT("Evil clankers scrapped"), Total(TEXT("Kills")) }, { TEXT("Pink elites"), Total(TEXT("Elites")) },
		{ TEXT("Mini bosses"), Total(TEXT("MiniBosses")) }, { TEXT("Final bosses destroyed"), Total(TEXT("Bosses")) },
		{ TEXT("Bolt Bandits caught"), Total(TEXT("Bandits")) }, { TEXT("Scrapped by chickens"), Total(TEXT("ChickenKills")) },
			{ TEXT("Specials used"), Total(TEXT("Specials")) }, { TEXT("Data centers unplugged"), Total(TEXT("DataCenters")) } });
	Block(TEXT("Damage"), { { TEXT("Damage dealt"), Total(TEXT("Damage")) }, { TEXT("Biggest hit"), Total(TEXT("BestHit")) },
		{ TEXT("Hits landed"), Total(TEXT("HitsLanded")) }, { TEXT("Critical hits"), Share(Save.GetTotal("Crits"), Save.GetTotal("HitsLanded")) },
		{ TEXT("Damage taken"), Total(TEXT("DamageTaken")) }, { TEXT("Hits taken"), Total(TEXT("HitsTaken")) },
			{ TEXT("Dodged or blocked"), Number(Save.GetTotal("Dodges") + Save.GetTotal("Blocks")) },
				{ TEXT("Health repaired"), Total(TEXT("Healed")) } });
	Block(TEXT("Money"), { { TEXT("Bolts earned"), Total(TEXT("BoltsEarned")) }, { TEXT("Bolts spent"), Total(TEXT("BoltsSpent")) },
		{ TEXT("Most bolts held"), Total(TEXT("BestBoltsHeld")) }, { TEXT("Weapons bought"), Total(TEXT("WeaponsBought")) },
		{ TEXT("Items bought"), Total(TEXT("ItemsBought")) }, { TEXT("Weapons combined"), Total(TEXT("Combines")) },
			{ TEXT("Shop rerolls"), Total(TEXT("Rerolls")) } });
	Block(TEXT("Favourites"), { { TEXT("Clanker"), Who ? Who->DisplayName : FString(TEXT("-")) },
		{ TEXT("Weapon bought most"), Weapon ? Weapon->DisplayName : FString(TEXT("-")) },
			{ TEXT("Item bought most"), Item ? Item->DisplayName : FString(TEXT("-")) },
		{ TEXT("Scrapped most"), Victim }, { TEXT("That many times"), Number(Killed) }, { TEXT("Scrapped you most"), Nemesis },
			{ TEXT("That many times"), Number(Lost) } });
	Block(TEXT("Discovered"), { { TEXT("Items bought"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Item:")), NumItems) },
		{ TEXT("Weapons bought"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Gun:")), B.Weapons.Num()) },
			{ TEXT("Evil clankers scrapped"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Kill:")), B.CountEnemyKinds()) },
		{ TEXT("Clankers that have won"), FString::Printf(TEXT("%.0f of %d"), Save.Progress("Clankers"), B.Characters.Num()) },
			{ TEXT("Win badges"), FString::Printf(TEXT("%.0f of %d"), Save.Progress("Badges"),
				B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num()) }, { TEXT("Mystery boxes found"), Total(TEXT("Boxes")) },
		{ TEXT("Distance"), FString::Printf(TEXT("%.1f km"), Save.GetTotal("Metres") / 1000.0) }, { TEXT("Jumps"), Total(TEXT("Jumps")) } });
	return Grid;
}

TSharedRef<SWidget> SScrapRoot::BuildRecords()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	RecordDifficulty = FMath::Clamp(RecordDifficulty, 0, B.DifficultyLevels.Num() - 1);
	const TSharedRef<SWidget> Places = MapTabs(RecordMap, TEXT("Record "));
	const FName Difficulty = UScrapSave::LevelKey(B.DifficultyLevels[RecordMode == EScrapMode::NeverEnding ? 0 : RecordDifficulty].Id,
		B.Maps[RecordMap].Id);
	const FScrapRecord R = RecordView == 0 ? Save.GetRecord(RecordMode, Difficulty) : Save.GetRecord(RecordMode, Difficulty, RecordView == 1);
	const bool bNever = RecordMode == EScrapMode::NeverEnding;
	auto Time = [](float T) { return T > 0.f ? UScrapRun::FormatTime(T) : FString(TEXT("-")); };
	auto Number = [](int64 N) { return N > 0 ? FText::AsNumber(N).ToString() : FString(TEXT("-")); };

	auto Tab = [this](const TSharedRef<SHorizontalBox>& Bar, const FString& Text, bool bOn, TFunction<void()> Pick)
	{
		Bar->AddSlot().AutoWidth().Padding(5, 0)
		[
			MakeButton(Text, bOn, [this, Pick]() { Pick(); Rebuild(); }, true, 15, 160, TEXT("Record ") + Text)
		];
	};
	const TSharedRef<SHorizontalBox> Modes = SNew(SHorizontalBox), Views = SNew(SHorizontalBox), Levels = SNew(SHorizontalBox);
	Tab(Modes, TEXT("20 rounds"), !bNever, [this]() { RecordMode = EScrapMode::Rounds; });
	Tab(Modes, TEXT("Never ending"), bNever, [this]() { RecordMode = EScrapMode::NeverEnding; });
	static const TCHAR* const ViewNames[] = { TEXT("Both views"), TEXT("First person"), TEXT("Overhead") };
	for (int32 i = 0; i < 3; ++i) Tab(Views, ViewNames[i], RecordView == i, [this, i]() { RecordView = i; });
	if (B.DifficultyLevels.Num() > 1 && !bNever)
		for (int32 i = 0; i < B.DifficultyLevels.Num(); ++i) Tab(Levels, B.DifficultyLevels[i].DisplayName, RecordDifficulty == i,
			[this, i]() { RecordDifficulty = i; });

	const TSharedRef<SUniformGridPanel> Tiles = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	auto Tile = [&](const TCHAR* Name, const FString& Value)
	{
		Tiles->AddSlot(Count % 4, Count / 4)
		[
			Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					Label(Value, 28, Value == TEXT("-") ? ScrapStyle::Muted : ScrapStyle::Gold)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Name, 13, Soft, false) ], 280, 4)
		];
		++Count;
	};
	Tile(TEXT("High score"), Number(R.HighScore));
	if (bNever) Tile(TEXT("Longest survived"), Time(R.Longest));
	else
	{
		Tile(TEXT("Best round"), Number(R.BestRound));
		Tile(TEXT("Wins"), Number(R.Wins));
		Tile(TEXT("Longest endless after a win"), Time(R.Longest));
	}
	Tile(TEXT("Most scrapped in a run"), Number(R.MostKills));
	Tile(TEXT("Highest level"), Number(R.HighestLevel));
	Tile(TEXT("Most damage in a run"), Number(FMath::RoundToInt64(R.MostDamage)));
	Tile(TEXT("Runs finished"), Number(R.Runs));

	// A table is a title and columns of text.
	auto Table = [](const TCHAR* Title, const TArray<TArray<FString>>& Lines, const TArray<float>& Widths, const TCHAR* Empty)
	{
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 6)
		[
			Label(Title, 18, ScrapStyle::Orange)
		];
		for (int32 L = 0; L < Lines.Num(); ++L)
		{
			const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
			for (int32 i = 0; i < Lines[L].Num(); ++i) Line->AddSlot().AutoWidth()
			[
				SNew(SBox).WidthOverride(Widths[i]).HAlign(HAlign_Left)[ Label(Lines[L][i], 13, L == 0 ? Soft : ScrapStyle::Cream, L > 0) ]
			];
			List->AddSlot().AutoHeight()[ Line ];
		}
		if (Lines.Num() < 2) List->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14)[ Label(Empty, 15, Soft, false, 400.f) ];
		return List;
	};
	TArray<TArray<FString>> Top = { { TEXT("Clanker"), bNever ? TEXT("Survived") : TEXT("Round"), TEXT("Level"), TEXT("Scrapped"), TEXT("Score") } };
	for (const FScrapBestRun& T : R.Top)
	{
		const FScrapCharacterDef* Who = B.FindCharacter(T.Character);
		Top.Add({ Who ? Who->DisplayName : T.Character.ToString(), bNever ? Time(T.Time) : !T.bWon ? FString::FromInt(T.Round) : T.Time > 0.f
			? TEXT("Won, +") + Time(T.Time) : FString(TEXT("Won")), FString::FromInt(T.Level), Number(T.Kills), Number(T.Score) });
	}
	TArray<TArray<FString>> Each = { bNever ? TArray<FString>{ TEXT("Clanker"), TEXT("Longest survived") }
		: TArray<FString>{ TEXT("Clanker"), TEXT("Best round"), TEXT("Wins"), TEXT("Endless") } };
	for (const FScrapCharacterDef& Who : B.Characters)
	{
		if (bNever) Each.Add({ Who.DisplayName, Time(R.LongestBy.FindRef(Who.Id)) });
		else Each.Add({ Who.DisplayName, Number(R.RoundBy.FindRef(Who.Id)), Number(R.WinsBy.FindRef(Who.Id)), Time(R.LongestBy.FindRef(Who.Id)) });
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 26, 0)[ Modes ]
			+ SHorizontalBox::Slot().AutoWidth()[ Views ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 20, 0)[ Places ]
			+ SHorizontalBox::Slot().AutoWidth()[ Levels ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)[ Tiles ]
		+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center)
		[
			SAssignNew(HelpList, SScrollBox) + SScrollBox::Slot()
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)
			[
				Panel(Table(TEXT("Best runs"), Top, { 130, 150, 80, 110, 90 }, TEXT("Finish a run to see it here.")), 600, 10)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)
			[
				Panel(Table(TEXT("Each clanker"), Each, { 150, bNever ? 200.f : 130.f, 90, 120 }, TEXT("")), 550, 10)
			]
			]
		];
}
