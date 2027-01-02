// The screens where you pick one of a few cards: level ups, mystery boxes and the special after round 10.
#include "SScrapRoot.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapRun.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "ScrapWidgets.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

void SScrapRoot::RerollLevelUp()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || FPlatformTime::Seconds() - OpenedAt < 0.4) return; // it can open in the middle of a fight
	AScrapAudio::Play(Game, Game->RerollLevelUp() ? "Reroll" : "Deny");
	Rebuild();
}

void SScrapRoot::TakeLoot(bool bKeep)
{
	if (AScrapGameMode* Game = GetGame(); Game && FPlatformTime::Seconds() - OpenedAt > 0.4) Game->TakeLoot(bKeep);
}

TSharedRef<SWidget> SScrapRoot::BuildLoot()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run.LootItem);
	if (!I) return SNullWidget::NullWidget;
	const FLinearColor Shade = FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f);
	const int32 Have = Run.Items.FindRef(I->Id);
	const bool bPad = Controller->IsUsingPad();
	// There is nothing to spend bolts on once the shops are gone.
	const FString Bin = GetGame()->IsEndless() ? FString(TEXT("Leave it")) : FString(TEXT("Recycle"));
	TSharedPtr<SBox> Whole;
	const TSharedRef<SWidget> Result = Frame(TEXT("MYSTERY BOX"),
		Line(Run.PendingBoxes > 1 ? FString::Printf(TEXT("Free, and yours to keep or recycle.  %d more to open."), Run.PendingBoxes - 1)
			: FString(TEXT("It is free. Keep what is inside, or recycle it for bolts.")), 20), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SAssignNew(Whole, SBox).WidthOverride(480).HeightOverride(520)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(I->Tier)).Padding(14)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						Label(UScrapRun::RarityName(I->Tier) + FString(TEXT(" item"))
							+ (Have > 0 ? FString::Printf(TEXT("  (have %d)"), Have) : FString()), 16, Shade)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)
					[
						Label(I->DisplayName, 27, ScrapStyle::Cream, true, 430.f)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6)[ Glowing(ItemPicture(*I), 128, I->Tier) ]
					+ SVerticalBox::Slot().FillHeight(1).Padding(0, 4)
					[
						Fit(WithWarning(WithLinks(Label(Run.DescribeForMe(*I), 19, ScrapStyle::Cream, true, 430.f), Run.GetLinked(I->Mods, I), 16,
							LinkSource(Run, I->Mods, Run.GetLinked(I->Mods, I))), Run.CapWarning(*I), 14, 430.f), VAlign_Center)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)[ Label(I->Description, 14, Soft, false, 430.f) ]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeButton(bPad ? TEXT("Take it  (A)") : TEXT("Take it  (1)"), true, [this]() { TakeLoot(true); }, true, 20, 0.f,
							TEXT("Take it"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
					[
						MakeButton(Bin + (bPad ? TEXT("  (hold Y)") : TEXT("  (2)"))
							+ (GetGame()->IsEndless() ? FString() : FString::Printf(TEXT("    +%d"), Run.GetRecycleValue())), false,
								[this]() { TakeLoot(false); }, true, 18, 0.f, TEXT("Recycle"), GetGame()->IsEndless() ? nullptr
									: Picture(TEXT("Stat_Salvage"), 26).ToSharedPtr())
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12, 0, 0)[ BuildStats(1500, 206, 5) ],
		FString(), SNullWidget::NullWidget, 0.75f, FLinearColor(0.8f, 0.5f, 1.f));
	LootCard = Whole;
	return Result;
}

void SScrapRoot::PickLevelUp(int32 Index)
{
	// It can open in the middle of a fight, so ignore a click that was meant for the enemy.
	if (AScrapGameMode* Game = GetGame(); Game && FPlatformTime::Seconds() - OpenedAt > 0.4) Game->PickLevelUp(Index);
}

/** One of the wide cards you choose from: the picture and the name at the top left, what it does under them, one large button at the bottom. */
static TSharedRef<SWidget> ChoiceCard(float Wide, float Tall, int32 Tier, const FString& Image, const FString& Name, const FLinearColor& Color,
	const FString& Kind, TSharedRef<SWidget> What, TSharedRef<SWidget> Button)
{
	return SNew(SBox).WidthOverride(Wide).HeightOverride(Tall)
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Tier)).Padding(18)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.09f)).Padding(8)
					[ SNew(SBox).WidthOverride(80).HeightOverride(80).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Glowing(Image, 78, Tier) ] ]
				]
				+ SHorizontalBox::Slot().FillWidth(1).Padding(14, 2, 0, 0)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).HAlign(HAlign_Left).HeightOverride(34)[ Fit(Label(Name, 21, Color), VAlign_Center) ]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Label(Kind, 16, ScrapStyle::Gold, false) ]
				]
			]
			+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Left).VAlign(VAlign_Center)[ What ]
			+ SVerticalBox::Slot().AutoHeight()[ Button ]
		]
	];
}

void SScrapRoot::PickSpecial(int32 Index)
{
	if (AScrapGameMode* Game = GetGame(); Game && FPlatformTime::Seconds() - OpenedAt > 0.4) Game->PickSpecial(Index);
}

/** After round 10: one of three random specials, for the rest of the run. */
TSharedRef<SWidget> SScrapRoot::BuildSpecialPick()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	if (SpecialsShown != Run.SpecialChoices) OpenedAt = FPlatformTime::Seconds();
	SpecialsShown = Run.SpecialChoices;
	const bool bPad = Controller->IsUsingPad();
	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 i = 0; i < Run.SpecialChoices.Num(); ++i)
	{
		const FScrapSpecialDef* S = UScrapBalance::Get().FindSpecial(Run.SpecialChoices[i]);
		if (!S) continue;
		const FString Speed = ChargeSpeed(*S);
		auto Left = [](TSharedRef<STextBlock> Text) { Text->SetJustification(ETextJustify::Left); return Text; };
		const TSharedRef<SWidget> What = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Left(Label(SpecialEffect(*S), 21, ScrapStyle::Cream, true, 420.f)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 12, 0, 0)[ Label(Speed, 16, ScrapStyle::Green) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 12, 0, 0)[ Left(Label(S->Description, 14, Soft, false, 420.f)) ];
		Cards->AddSlot().AutoWidth().Padding(i ? 18 : 0, 0, 0, 0)
		[
			ChoiceCard(460, 400, 4, S->Picture, S->DisplayName, FMath::Lerp(S->Color, FLinearColor::White, 0.3f), TEXT("Special"), What,
				MakeButton(bPad ? FString(TEXT("Choose")) : FString::Printf(TEXT("Choose  (%d)"), i + 1), false, [this, i]() { PickSpecial(i); },
					true,
					24, 0.f, FString::Printf(TEXT("Pick %d"), i + 1)))
		];
	}
	return Frame(TEXT("CHOOSE YOUR SPECIAL"), Line(TEXT("You get one, and keep it for the whole run."), 20), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 90, 0, 0)[ Cards ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 36, 0, 0)
		[
			Label(FString::Printf(TEXT("Deal damage to charge it, then press %s. It starts empty every round."), *ScrapKeys::Hint("Special", bPad)),
				18, Soft, false)
		],
		FString(), SNullWidget::NullWidget, 0.75f, ScrapStyle::Orange);
}

TSharedRef<SWidget> SScrapRoot::BuildLevelUp()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	if (Run.PendingLevels != PendingShown) OpenedAt = FPlatformTime::Seconds();
	PendingShown = Run.PendingLevels;
	const bool bPad = Controller->IsUsingPad();
	const int32 Cost = Run.GetLevelRerollCost();
	// A small key next to what it does.
	auto Key = [](const FString& Name) { return SNew(SBorder).BorderImage(ScrapStyle::Pill())
		.BorderBackgroundColor(FLinearColor(0.16f, 0.16f, 0.19f, 1.f)).Padding(FMargin(10, 4))
	[
		Label(Name, 15)
	]; };
	// Wide cards: the picture and the name at the top left, what it does under them, one large button at the bottom.
	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 i = 0; i < Run.LevelChoices.Num(); ++i)
	{
		const FScrapLevelChoice& Choice = Run.LevelChoices[i];
		FString Name = UScrapRun::StatName(Choice.Mod.Stat);
		Name.RemoveFromStart(TEXT("% "));
		const FLinearColor Color = Choice.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Choice.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream;
		const TSharedRef<SWidget> What = WithWarning(WithLinks(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[ Picture(StatPicture({ Choice.Mod }), 24) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(UScrapRun::DescribeMods({ Choice.Mod }, 1.f, Run.GetCharacter().RegenScale), 18, ScrapStyle::Green, true, 280.f)
			],
			Run.GetLinked({ Choice.Mod }), 15, LinkSource(Run, { Choice.Mod }, Run.GetLinked({ Choice.Mod }))),
			Run.CapWarning({ Choice.Mod }), 14, 320.f);
		Cards->AddSlot().AutoWidth().Padding(i ? 14 : 0, 0, 0, 0)
		[
			ChoiceCard(364, 310, Choice.Tier, StatPicture({ Choice.Mod }), Name + TierName(Choice.Tier), Color, TEXT("Upgrade"), What,
				MakeButton(bPad ? FString(TEXT("Choose")) : FString::Printf(TEXT("Choose  (%d)"), i + 1), false, [this, i]() { PickLevelUp(i); },
					true,
					24, 0.f, FString::Printf(TEXT("Pick %d"), i + 1)))
		];
	}
	const TSharedRef<SWidget> Top = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Line(FString::Printf(TEXT("Level %d.  Choose one.%s"), Run.Level - Run.PendingLevels + 1, Run.PendingLevels > 1
				? *FString::Printf(TEXT("  %d more to go."), Run.PendingLevels - 1) : TEXT("")), 20)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0, 8, 0)[ Picture(TEXT("Stat_Salvage"), 28) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Label(GetGame()->HasFreeMoney() ? FString(TEXT("Unlimited bolts")) : FString::Printf(TEXT("%d bolts"), Run.Bolts), 20, ScrapStyle::Gold)
		];
	return Frame(TEXT("LEVEL UP"), Top, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 90, 0, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Cards ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 28, 0, 0)
			[
				SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(FMargin(16, 8))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Key(Hint(TEXT("R"), TEXT("Y"))) ]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeButton(FString::Printf(TEXT("REROLL  \u2013  %d"), Cost), false, [this]() { RerollLevelUp(); }, Run.Bolts >= Cost, 22,
							330,
							TEXT("Reroll level"), Picture(TEXT("Stat_Salvage"), 28))
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(24, 0, 0, 0)[ BuildStats(380, 690) ],
		FString(), SNullWidget::NullWidget, 0.75f, ScrapStyle::Green);
}
