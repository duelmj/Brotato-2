#include "UI/SScrapRoot.h"
#include "Engine/World.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "UI/SScrapHud.h"
#include "UI/ScrapStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color = ScrapStyle::Cream, bool bBold = true)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).Justification(ETextJustify::Center);
	}
}

void SScrapRoot::Construct(const FArguments& Args)
{
	Controller = Args._Controller;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SScrapHud, Controller) ]
		+ SOverlay::Slot()[ SAssignNew(Screen, SBox) ]
	];
}

AScrapGameMode* SScrapRoot::GetGame() const
{
	return Controller.IsValid() ? Controller->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
}

void SScrapRoot::Rebuild()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || !Screen) return;
	SetVisibility(EVisibility::SelfHitTestInvisible);
	if (Controller->IsPauseMenuOpen()) { Screen->SetContent(BuildPause()); return; }
	switch (Game->GetPhase())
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

	if (Controller->IsPauseMenuOpen())
	{
		if (bConfirm || Key == EKeys::Escape || Key == EKeys::P) { Controller->SetPauseMenu(false); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	switch (Game->GetPhase())
	{
	case EScrapPhase::MainMenu:
		if (bConfirm) { Game->StartRun(); return FReply::Handled(); }
		break;
	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
		if (Key == EKeys::Enter) { Game->StartRun(); return FReply::Handled(); }
		if (Key == EKeys::Escape) { Game->GoToMainMenu(); return FReply::Handled(); }
		break;
	case EScrapPhase::Shop:
	{
		static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Numbers); ++i)
			if (Key == Numbers[i]) { Buy(i); return FReply::Handled(); }
		if (Key == EKeys::R) { Reroll(); return FReply::Handled(); }
		if (Key == EKeys::Enter) { Game->LeaveShop(); return FReply::Handled(); }
		break;
	}
	default:
		break;
	}
	return FReply::Unhandled();
}

TSharedRef<SWidget> SScrapRoot::MakeButton(const FString& Text, bool bPrimary, TFunction<void()> Action, bool bEnabled, int32 FontSize, float Width) const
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
		.ContentPadding(FMargin(14, FontSize * 0.5f))
		.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
		[ Label(Text, FontSize, bEnabled ? ScrapStyle::Cream : ScrapStyle::Muted) ]
	];
	if (bPrimary && bEnabled) LastPrimaryButton = Button;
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
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	TWeakObjectPtr<AScrapController> PC = Controller;
	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(TEXT("SCRAPHEART"), 92, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 46)[ Label(TEXT("One small robot. One very large junkyard."), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 7)[ MakeButton(TEXT("Play"), true, [Game]() { if (Game.IsValid()) Game->StartRun(); }, true, 26) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 7)[ MakeButton(TEXT("Quit"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 46, 0, 0)
		[ Label(TEXT("WASD  move        V  switch between first person and top-down\nIn first person: aim with the mouse, hold left click to fire, Space to jump\nIn top-down: your guns aim and fire on their own"), 16, ScrapStyle::Cream.CopyWithNewOpacity(0.8f), false) ],
		0.55f);
}

TSharedRef<SWidget> SScrapRoot::BuildPause()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	TWeakObjectPtr<AScrapController> PC = Controller;
	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 30)[ Label(TEXT("PAUSED"), 60) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 7)[ MakeButton(TEXT("Resume"), true, [PC]() { if (PC.IsValid()) PC->SetPauseMenu(false); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 7)[ MakeButton(TEXT("Restart run"), false, [Game]() { if (Game.IsValid()) Game->StartRun(); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 7)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 7)[ MakeButton(TEXT("Quit game"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); }) ],
		0.7f);
}

TSharedRef<SWidget> SScrapRoot::BuildEnd(bool bWon)
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	const UScrapRun& Run = *Game->GetRun();
	const FString Summary = FString::Printf(TEXT("Round %d of %d        %d machines scrapped        %d bolts earned        %d damage dealt"),
		Game->GetRound(), Game->GetRoundCount(), Run.Kills, Run.BoltsEarned, FMath::RoundToInt(Run.DamageDealt));
	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(bWon ? TEXT("STILL TICKING") : TEXT("SCRAPPED"), 80, bWon ? ScrapStyle::Gold : ScrapStyle::Red) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 20)[ Label(bWon ? TEXT("You survived every round.") : TEXT("The yard keeps what it breaks."), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 40)[ Label(Summary, 18) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 7)[ MakeButton(TEXT("New run  (Enter)"), true, [Game]() { if (Game.IsValid()) Game->StartRun(); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 7)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }) ],
		0.62f);
}

void SScrapRoot::Buy(int32 Index)
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	switch (Game->GetRun()->TryBuy(Index))
	{
	case EScrapBuyResult::Bought: Notice.Reset(); break;
	case EScrapBuyResult::NotEnoughBolts: Notice = TEXT("Not enough bolts for that."); break;
	case EScrapBuyResult::WeaponsFull: Notice = TEXT("Your weapon slots are full. Sell one first."); break;
	case EScrapBuyResult::Unavailable: break;
	}
	Rebuild();
}

void SScrapRoot::Reroll()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	Notice = Game->GetRun()->TryReroll() ? FString() : TEXT("Not enough bolts to reroll.");
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildCard(int32 Index)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun& Run = *GetGame()->GetRun();
	const FScrapOffer& Offer = Run.Offers[Index];
	if (Offer.bSold)
	{
		return SNew(SBox).WidthOverride(236).HeightOverride(330)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Label(TEXT("Sold"), 22, ScrapStyle::Muted) ] ];
	}

	FString Name, Flavor, Effect, KindName;
	FLinearColor Accent = ScrapStyle::Teal;
	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		const FScrapWeaponDef* W = B.FindWeapon(Offer.Id);
		KindName = TEXT("Weapon");
		Accent = ScrapStyle::Orange;
		Name = W->DisplayName;
		Flavor = W->Description;
		Effect = FString::Printf(TEXT("%.0f damage\n%.1f shots a second\n%.0f%% crit chance"), W->Damage * W->Pellets, 1.f / W->Cooldown, W->CritChance);
	}
	else
	{
		const FScrapItemDef* I = B.FindItem(Offer.Id);
		KindName = I->bUpgrade ? TEXT("Upgrade") : TEXT("Item");
		if (I->bUpgrade) Accent = ScrapStyle::Gold;
		Name = I->DisplayName;
		Flavor = I->Description;
		Effect = UScrapRun::DescribeMods(I->Mods);
	}
	const bool bAfford = Run.Bolts >= Offer.Price;
	return SNew(SBox).WidthOverride(236).HeightOverride(330)
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(static_cast<int32>(Offer.Kind))).Padding(FMargin(16, 14))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(KindName, 13, Accent) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4)[ SNew(STextBlock).Text(FText::FromString(Name)).Font(ScrapStyle::Font(20)).ColorAndOpacity(ScrapStyle::Cream).WrapTextAt(204).Justification(ETextJustify::Center) ]
			+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)[ SNew(STextBlock).Text(FText::FromString(Effect)).Font(ScrapStyle::Font(16)).ColorAndOpacity(ScrapStyle::Cream).WrapTextAt(204).Justification(ETextJustify::Center).LineHeightPercentage(1.15f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 12)[ SNew(STextBlock).Text(FText::FromString(Flavor)).Font(ScrapStyle::Font(12, false)).ColorAndOpacity(ScrapStyle::Cream.CopyWithNewOpacity(0.6f)).WrapTextAt(204).Justification(ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight()[ MakeButton(FString::Printf(TEXT("Buy  %d"), Offer.Price), bAfford, [this, Index]() { Buy(Index); }, bAfford, 17, 0.f) ]
		]
	];
}

TSharedRef<SWidget> SScrapRoot::BuildStats() const
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i)
	{
		const EScrapStat Stat = static_cast<EScrapStat>(i);
		const int32 Value = FMath::RoundToInt(Run.GetStat(Stat));
		const bool bBase = Stat == EScrapStat::MaxHP;
		const FLinearColor Color = bBase || Value == 0 ? ScrapStyle::Cream : Value > 0 ? ScrapStyle::Green : ScrapStyle::Red;
		List->AddSlot().AutoHeight().Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left)[ Label(UScrapRun::StatName(Stat), 14, ScrapStyle::Cream.CopyWithNewOpacity(0.85f), false) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Label(FString::FromInt(Value), 14, Color) ]
		];
	}
	return SNew(SBox).WidthOverride(300)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(18)[ List ] ];
}

TSharedRef<SWidget> SScrapRoot::BuildShop()
{
	const UScrapBalance& B = UScrapBalance::Get();
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	UScrapRun& Run = *Game->GetRun();

	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 i = 0; i < Run.Offers.Num(); ++i) Cards->AddSlot().AutoWidth().Padding(8, 0)[ BuildCard(i) ];

	const TSharedRef<SVerticalBox> Guns = SNew(SVerticalBox);
	Guns->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[ Label(FString::Printf(TEXT("Weapons  %d / %d"), Run.Weapons.Num(), B.MaxWeapons), 16) ];
	for (int32 i = 0; i < Run.Weapons.Num(); ++i)
	{
		const FScrapWeaponDef* W = B.FindWeapon(Run.Weapons[i]);
		Guns->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(W ? W->DisplayName : TEXT("?"), 15) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(FString::Printf(TEXT("Sell  +%d"), Run.GetSellValue(i)), false,
				[this, Game, i]() { if (Game.IsValid()) { Game->GetRun()->SellWeapon(i); Notice.Reset(); Rebuild(); } }, Run.Weapons.Num() > 1, 12, 110) ]
		];
	}

	FString Owned;
	for (const TPair<FName, int32>& Pair : Run.Items)
	{
		const FScrapItemDef* I = B.FindItem(Pair.Key);
		if (I) Owned += FString::Printf(TEXT("%s%s%s"), Owned.IsEmpty() ? TEXT("") : TEXT(",  "), *I->DisplayName, Pair.Value > 1 ? *FString::Printf(TEXT(" x%d"), Pair.Value) : TEXT(""));
	}

	return Dim(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(FString::Printf(TEXT("Round %d cleared"), Game->GetRound()), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(TEXT("SALVAGE SHOP"), 48, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)[ Label(FString::Printf(TEXT("%d bolts"), Run.Bolts), 28, ScrapStyle::Gold) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)[ Label(Notice.IsEmpty() ? TEXT(" ") : Notice, 16, ScrapStyle::Orange, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Cards ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 22)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ SNew(SBox).WidthOverride(380)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(18)[ Guns ] ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildStats() ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(FString::Printf(TEXT("Reroll  %d  (R)"), Run.GetRerollCost()), false, [this]() { Reroll(); }, Run.Bolts >= Run.GetRerollCost()) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(FString::Printf(TEXT("Start round %d  (Enter)"), Game->GetRound() + 1), true, [Game]() { if (Game.IsValid()) Game->LeaveShop(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
				[ SNew(STextBlock).Text(FText::FromString(Owned)).Font(ScrapStyle::Font(13, false)).ColorAndOpacity(ScrapStyle::Cream.CopyWithNewOpacity(0.75f)).WrapTextAt(320).Justification(ETextJustify::Center) ]
			]
		],
		0.8f);
}
