// The shop: cards, weapons, items, stats and the popups that explain them.
#include "SScrapRoot.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "ScrapWidgets.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

namespace
{
	/** The dark box with a thin gold line that every popup has. */
	TSharedRef<SWidget> TipFrame(const TSharedRef<SWidget>& Inside)
	{
		return SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(ScrapStyle::Gold).Padding(1.5f)
			[ SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(FLinearColor(0.02f, 0.021f, 0.03f, 1.f)).Padding(14)[ Inside ] ];
	}
}

FString SScrapRoot::PictureOfItem(const FScrapItemDef& Item) { return ItemPicture(Item); }

float SScrapRoot::GetStatScroll() const { return StatList ? StatList->GetScrollOffset() : 0.f; }

float SScrapRoot::GetItemScroll() const { return ItemList ? ItemList->GetScrollOffset() : 0.f; }

void SScrapRoot::SetItemScroll(float To) { if (ItemList) ItemList->SetScrollOffset(To); }

void SScrapRoot::Buy(int32 Index)
{
	AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Shop) return;
	if (FPlatformTime::Seconds() - BoughtAt < 0.25) return; // a press too many must not buy the next card as well
	const EScrapBuyResult Result = Game->GetRun()->TryBuy(Index);
	switch (Result)
	{
	case EScrapBuyResult::Bought:
		Notice.Reset();
		break;
	case EScrapBuyResult::Combined: Notice = TEXT("Combined with the one you had."); break;
	case EScrapBuyResult::NotEnoughBolts: Notice = TEXT("Not enough bolts for that."); break;
	case EScrapBuyResult::WeaponsFull: Notice = TEXT("Your weapon slots are full. Combine or sell one first."); break;
	case EScrapBuyResult::Unavailable: break;
	}
	if (Result == EScrapBuyResult::Bought || Result == EScrapBuyResult::Combined) BoughtAt = FPlatformTime::Seconds();
	AScrapAudio::Play(Game, Result == EScrapBuyResult::Bought ? "Buy" : Result == EScrapBuyResult::Combined ? "Combine" : "Deny");
	// With everything bought the reroll is free, so there is nothing to decide.
	const bool bRestocked = Game->GetRun()->IsShelfEmpty() && Game->GetRun()->TryReroll();
	if (bRestocked)
	{
		Notice = TEXT("You bought everything, so here are new cards for free.");
		AScrapAudio::Play(Game, "Reroll");
	}
	Rebuild();
	if (!Controller->IsUsingPad() || (Result != EScrapBuyResult::Bought && Result != EScrapBuyResult::Combined)) return;
	// On to the closest card that can be bought, the right one when there is one on each side. With none left, to Reroll, or to the next round when even that costs too much.
	const UScrapRun& Run = *Game->GetRun();
	Selected = bRestocked ? TEXT("Buy 1") : Buttons.Contains(TEXT("Reroll")) ? TEXT("Reroll") : TEXT("Next round");
	if (const int32 Next = Run.FindNextCard(bRestocked ? -1 : Index); Next != INDEX_NONE) Selected = FString::Printf(TEXT("Buy %d"), Next + 1); // new cards: from the first
}

void SScrapRoot::ToggleLock(int32 Index)
{
	GetGame()->GetRun()->ToggleLock(Index);
	AScrapAudio::Play(Controller.Get(), "Lock");
	Rebuild();
}

void SScrapRoot::LockSelected()
{
	FString What, Number;
	if (!Selected.Split(TEXT(" "), &What, &Number) || What != TEXT("Buy")) return;
	ToggleLock(FCString::Atoi(*Number) - 1);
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

/** Keeps a card for the next shop. A locked one is chained up, with the word on the padlock. */
TSharedRef<SWidget> SScrapRoot::MakeLock(int32 Index, bool bLocked)
{
	const TSharedRef<SOverlay> Lock = SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			MakeButton(bLocked ? TEXT(" ") : Hint(TEXT("Lock"), TEXT("Lock  (X)")), false, [this, Index]() { ToggleLock(Index); }, true, 14, 0.f,
				FString::Printf(TEXT("Lock %d"), Index + 1))
		];
	if (bLocked)
	{
		Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)
		[
			SNew(SImage).Image(ScrapStyle::Picture(TEXT("Lock_Chain"), 52)).Visibility(EVisibility::HitTestInvisible)
		];
		Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 7)
		[
			SNew(SBox).Visibility(EVisibility::HitTestInvisible)[ Label(TEXT("LOCKED"), 13, ScrapStyle::Gold) ]
		];
	}
	else Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, Controller->IsUsingPad() ? 100 : 66, 5)
	[
		SNew(SImage).Image(ScrapStyle::Picture(TEXT("Lock_Open"), 24)).Visibility(EVisibility::HitTestInvisible)
	];
	// X does this for a controller, so it never stops here. The mouse still clicks it.
	const FString Name = FString::Printf(TEXT("Lock %d"), Index + 1);
	Fields.Add(Name, Buttons.FindAndRemoveChecked(Name));
	Presses.Remove(Name);
	return SNew(SBox).HeightOverride(52)[ Lock ];
}

TSharedRef<SWidget> SScrapRoot::BuildCard(int32 Index)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun& Run = *GetGame()->GetRun();
	const FScrapOffer& Offer = Run.Offers[Index];
	if (Offer.bSold)
	{
		return SNew(SBox).WidthOverride(CardWide).HeightOverride(CardTall)
		[
			SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				Label(TEXT("Sold"), 22, ScrapStyle::Muted)
			]
		];
	}

	FString Name, Flavor, Effect, Kind, Image, Waste;
	TArray<const FScrapItemDef*> Source;
	TArray<FScrapStatMod> Links;
	FLinearColor Accent = ScrapStyle::Teal;
	TSharedPtr<SWidget> Top, Middle;
	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		const FScrapWeaponDef* W = B.FindWeapon(Offer.Id);
		Image = TEXT("Gun_") + Offer.Id.ToString();
		Name = W->DisplayName + TierName(Offer.Tier);
		Flavor = W->Description;
		Top = Fit(SetBadges(*W, &Run, 11), VAlign_Center);
		Middle = Fit(WeaponTable(*W, Offer.Tier, CardWide - 32.f, 13, HAlign_Center, &Run), VAlign_Center);
	}
	else
	{
		const FScrapItemDef* I = B.FindItem(Offer.Id);
		Kind = UScrapRun::RarityName(I->Tier) + FString(TEXT(" item"));
		Accent = FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f);
		Image = ItemPicture(*I);
		Name = I->DisplayName;
		Flavor = I->Description;
		if (const int32 Have = Run.Items.FindRef(Offer.Id)) Kind += FString::Printf(TEXT("  (have %d)"), Have);
		Effect = Run.DescribeForMe(*I);
		Waste = Run.CapWarning(*I);
		Links = Run.GetLinked(I->Mods, I);
		Source = LinkSource(Run, I->Mods, Links);
	}
	const bool bAfford = Run.Bolts >= Offer.Price;
	// A card with a lot to say gets a smaller picture, so that the text can stay large.
	int32 Lines = (Waste.IsEmpty() ? 0 : 1) + (Source.IsEmpty() ? 0 : 1) + Links.Num();
	TArray<FString> Rows;
	(Effect + TEXT("\n") + Waste).ParseIntoArray(Rows, TEXT("\n"));
	if (Offer.Kind != EScrapOfferKind::Weapon) Lines = 0;
	for (const FString& Row : Rows) Lines += FMath::DivideAndRoundUp(Row.Len(), 24); // long ones wrap
	if (Offer.Kind == EScrapOfferKind::Weapon && WeaponExtras(*B.FindWeapon(Offer.Id), Offer.Tier, &Run).Len() > 28) Lines = 4;
	const float Tall = Offer.Kind == EScrapOfferKind::Weapon ? (Lines > 3 ? 46.f : 74.f) : Lines > 6 ? 36.f : Lines > 4 ? 58.f : Lines > 3 ? 68.f
		: Lines > 2 ? 78.f : Lines > 1 ? 100.f : 116.f;
	const float Wrap = CardWide - 32.f;
	if (!Top) Top = Label(Kind, 13, Accent, true, Wrap);
	if (!Middle) Middle = Fit(WithWarning(WithLinks(Label(Effect, 16, ScrapStyle::Cream, true, Wrap), Links, 13, Source), Waste, 13, Wrap),
		VAlign_Center);
	const TSharedRef<SWidget> Card = SNew(SBox).WidthOverride(CardWide).HeightOverride(CardTall)
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Offer.Kind == EScrapOfferKind::Special ? 4 : Offer.Tier, Offer.bLocked))
			.Padding(FMargin(14, 10))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(24).VAlign(VAlign_Center)[ Top.ToSharedRef() ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)
			[
				Label(Name, 19, Offer.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Offer.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream, true,
					Wrap)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)[ Glowing(Image, Tall, Offer.Tier) ]
			+ SVerticalBox::Slot().FillHeight(1).Padding(0, 2)[ Middle.ToSharedRef() ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 6)
			[
				Label(Flavor, 11, ScrapStyle::Cream.CopyWithNewOpacity(0.55f), false, Wrap)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeButton(FString::Printf(TEXT("Buy  %d"), Offer.Price), bAfford, [this, Index]() { Buy(Index); }, bAfford, 16, 0.f,
					FString::Printf(TEXT("Buy %d"), Index + 1))
			]
			+ SVerticalBox::Slot().AutoHeight()[ MakeLock(Index, Offer.bLocked) ]
		]
	];
	// A controller picks the whole card: A buys it and X locks it, also when it costs too much right now.
	const FString TileName = FString::Printf(TEXT("Buy %d"), Index + 1);
	Tiles.Add(TileName, Card);
	if (!bAfford)
	{
		Buttons.Add(TileName, Card);
		Presses.Add(TileName, [this, Index]() { Buy(Index); });
	}
	return Card;
}

TSharedRef<SWidget> SScrapRoot::BuildStats(float Wide, float Tall, int32 Columns)
{
	bStatGrid = Columns > 1;
	const UScrapRun& Run = *GetGame()->GetRun();
	const float Place = bStatGrid ? 0.f : GetStatScroll();
	const TSharedRef<SHorizontalBox> Lists = SNew(SHorizontalBox);
	const int32 GoalRound = GetGame()->GetGoalRound();
	const int32 PerColumn = FMath::DivideAndRoundUp(static_cast<int32>(EScrapStat::Count), FMath::Max(1, Columns));
	TSharedPtr<SVerticalBox> List;
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i)
	{
		const EScrapStat Stat = static_cast<EScrapStat>(i);
		const bool bCapped = Run.IsCapped(Stat);
		// Whatever is above the cap does nothing, so the list stops there. The explanation has the full number.
		const float Has = bCapped ? *Run.GetStatCap(Stat) : Run.GetStat(Stat);
		const int32 Value = UScrapRun::Shown(Has);
		const FLinearColor Color = bCapped ? ScrapStyle::Gold : Stat == EScrapStat::MaxHP || Value == 0 ? ScrapStyle::Cream
			: UScrapRun::IsGood(Stat, Value) ? ScrapStyle::Green : ScrapStyle::Red;
		const FString Name = TEXT("Stat ") + StatId(Stat);
		TSharedRef<SWidget> Mark = SNullWidget::NullWidget;
		if (float Low = 0.f, High = 0.f; !bCapped && Run.GetGoal(Stat, GoalRound, Low, High)) Mark = SNew(SGoalMark)
			.Way(UScrapRun::CompareGoal(Has, Low, High));
		if (i % PerColumn == 0) Lists->AddSlot().FillWidth(1).Padding(i ? 16 : 0, 0, 0, 0)[ SAssignNew(List, SVerticalBox) ];
		TSharedPtr<SButton> Row;
		List->AddSlot().AutoHeight()
		[
			SAssignNew(Row, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).HAlign(HAlign_Fill).ContentPadding(FMargin(0))
			[
				SNew(SBorder).BorderImage(ScrapStyle::Pill()).Padding(FMargin(6, 2.5f))
				.BorderBackgroundColor_Lambda([this, Name]() { return FSlateColor(FLinearColor(1.f, 1.f, 1.f, TipFor == Name ? 0.12f : 0.f)); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(26).HAlign(HAlign_Left)[ Picture(TEXT("Stat_") + StatId(Stat), 19) ]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(UScrapRun::StatName(Stat), 14, Soft, false) ]
					+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(7, 0, 0, 0)[ Mark ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[ bCapped ? MaxBadge() : SNullWidget::NullWidget ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(FString::FromInt(Value), 14, Color) ]
				]
			]
		];
		Buttons.Add(Name, Row);
	}
	const TSharedRef<SWidget> Inside = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(6, 0, 6, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left)[ Label(TEXT("Stats"), 15) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(Hint(TEXT("Point at one to see what it does"), TEXT("Go to one to see what it does")), 11, Soft, false)
			]
		]
		+ SVerticalBox::Slot().FillHeight(1)
		[
			SAssignNew(StatList, SScrollBox).ScrollBarAlwaysVisible(!bStatGrid) + SScrollBox::Slot().Padding(0, 0, 6, 0)[ Lists ]
		];
	StatList->SetScrollOffset(Place);
	return SNew(SBox).HeightOverride(Tall)[ Panel(Inside, Wide, 10) ];
}

bool SScrapRoot::IsRowVisible(const FString& Name) const
{
	FVector2D At;
	return StatList && CentreOf(Name, At) && StatList->GetCachedGeometry().IsUnderLocation(At);
}

bool SScrapRoot::IsTipInSight() const
{
	if (TipFor.IsEmpty() || !Tip->GetVisibility().IsVisible()) return false;
	const FSlateRect All = GetCachedGeometry().GetLayoutBoundingRect(), Popup = Tip->GetCachedGeometry().GetLayoutBoundingRect();
	const TSharedPtr<SWidget> Card = bStatGrid ? LootCard.Pin() : nullptr;
	return Popup.GetArea() > 1.f && Popup.Left >= All.Left && Popup.Top >= All.Top && Popup.Right <= All.Right && Popup.Bottom <= All.Bottom
		&& !(Card && FSlateRect::DoRectanglesIntersect(Popup, Card->GetCachedGeometry().GetLayoutBoundingRect()));
}

/** What the popup should be about: the stat or weapon that is selected or pointed at. Empty when there is none. */
FString SScrapRoot::FindTip() const
{
	FString Now;
	if (Controller->IsUsingPad())
	{
		if (IsStatRow(Selected)) Now = Selected;
		// On the buttons of a weapon you hold, that weapon.
		else if (Selected.StartsWith(TEXT("Sell ")) || Selected.StartsWith(TEXT("Combine ")))
			for (const TPair<FString, TWeakPtr<SWidget>>& G : GunCards) if (G.Key.StartsWith(TEXT("Gun ")
				+ Selected.RightChop(Selected.Find(TEXT(" ")) + 1) + TEXT(" "))) Now = G.Key;
	}
	else for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons) if (IsStatRow(B.Key) && B.Value.IsValid()
		&& B.Value.Pin()->IsHovered()) { Now = B.Key; break; }
	if (!Controller->IsUsingPad() && Now.IsEmpty()) for (const TPair<FString, TWeakPtr<SWidget>>& G : GunCards) if (G.Value.IsValid()
		&& G.Value.Pin()->IsHovered()) { Now = G.Key; break; }
	const bool bGun = GunCards.Contains(Now) && GunCards[Now].IsValid();
	return GetGame() && (bGun || (!Now.IsEmpty() && IsRowVisible(Now))) ? Now : FString();
}

void SScrapRoot::UpdateTip(const FGeometry& Geometry)
{
	// A screen that was just made has no places for its cards yet. Until it does, the popup stays as it is, unless what it is about is gone.
	if (TipWait > 0)
	{
		--TipWait;
		if (TipFor.IsEmpty() || Buttons.Contains(TipFor) || GunCards.Contains(TipFor)) return;
		TipFor.Reset();
		Tip->SetVisibility(EVisibility::Collapsed);
		return;
	}
	if (const FString Now = FindTip(); Now != TipFor)
	{
		TipFor = Now;
		Tip->SetVisibility(Now.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
		if (!Now.IsEmpty())
		{
			Tip->SetContent(GunCards.Contains(Now) ? GunTip(Now)
				: StatTip(static_cast<EScrapStat>(StaticEnum<EScrapStat>()->GetValueByNameString(Now.RightChop(5)))));
			Tip->GetParentWidget()->SlatePrepass(Geometry.Scale); // what is around it too, or its first frame has the size of the last one
		}
	}
	PlaceTip(Geometry);
}

/** Puts the popup beside what it is about, without covering that. */
void SScrapRoot::PlaceTip(const FGeometry& Geometry)
{
	if (const TSharedPtr<SWidget> Gun = GunCards.Contains(TipFor) ? GunCards[TipFor].Pin() : nullptr)
	{
		// Right above the weapon, so that it and its buttons stay in sight.
		const FGeometry& Card = Gun->GetCachedGeometry();
		const FVector2D Size = Tip->GetDesiredSize() * 1.2f, From = Geometry.AbsoluteToLocal(Card.LocalToAbsolute(FVector2D::ZeroVector)),
			To = Geometry.AbsoluteToLocal(Card.LocalToAbsolute(Card.GetLocalSize()));
		TipAt.X = FMath::Clamp((From.X + To.X - Size.X) * 0.5, 10.0, FMath::Max(10.0, Geometry.GetLocalSize().X - Size.X - 10.0));
		TipAt.Y = FMath::Max(10.0, From.Y - Size.Y - 10.0);
		return;
	}
	FVector2D Middle;
	if (TipFor.IsEmpty() || !CentreOf(TipFor, Middle)) return;
	// Left of the list where there is room, or else to the right.
	const FGeometry& List = StatList->GetCachedGeometry();
	const FVector2D Size = Tip->GetDesiredSize() * 1.2f;
	const float Left = Geometry.AbsoluteToLocal(List.LocalToAbsolute(FVector2D::ZeroVector)).X - 24.f,
		Right = Geometry.AbsoluteToLocal(List.LocalToAbsolute(List.GetLocalSize())).X + 24.f;
	const float Wide = Geometry.GetLocalSize().X;
	if (const TSharedPtr<SWidget> Card = LootCard.Pin(); Card && bStatGrid)
	{
		// The stats under a mystery box fill the width of the screen. Right above them, on the near side of the item, nothing is covered.
		const FGeometry& G = Card->GetCachedGeometry();
		const float X = Geometry.AbsoluteToLocal(Middle).X, From = Geometry.AbsoluteToLocal(G.LocalToAbsolute(FVector2D::ZeroVector)).X,
			To = Geometry.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize())).X;
		TipAt.X = X <= (From + To) * 0.5f + 1.f ? FMath::Clamp(X - Size.X * 0.5, 10.0, FMath::Max(10.0, From - Size.X - 16.0))
			: FMath::Clamp(X - Size.X * 0.5, To + 16.0, FMath::Max(To + 16.0, Wide - Size.X - 10.0));
		TipAt.Y = FMath::Max(10.0, Geometry.AbsoluteToLocal(List.LocalToAbsolute(FVector2D::ZeroVector)).Y - Size.Y - 50.0);
		return;
	}
	TipAt.X = Left - Size.X > 10.f ? Left - Size.X : FMath::Clamp(static_cast<double>(Right), 10.0, FMath::Max(10.0, Wide - Size.X - 10.0));
	TipAt.Y = FMath::Clamp(Geometry.AbsoluteToLocal(Middle).Y - Size.Y * 0.5, 10.0, FMath::Max(10.0, Geometry.GetLocalSize().Y - Size.Y - 10.0));
}

/** What a stat does, what your number means, and how it compares with winning builds. */
TSharedRef<SWidget> SScrapRoot::StatTip(EScrapStat Stat) const
{
	const UScrapRun& Run = *GetGame()->GetRun();
	auto Text = [](const FString& What, int32 Size, const FLinearColor& Color, bool bBold = false) { return SNew(STextBlock)
		.Text(FText::FromString(What)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(300.f); };
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[ Picture(TEXT("Stat_") + StatId(Stat), 28) ]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ Text(UScrapRun::StatName(Stat), 18, ScrapStyle::Gold, true) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Text(FString::Printf(TEXT("%g"), FMath::RoundToFloat(Run.GetStat(Stat) * 10.f) / 10.f), 18, ScrapStyle::Cream, true)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[ Text(StatHelp(Stat), 14, ScrapStyle::Cream) ];
	if (const FString Means = StatNow(Run, Stat); !Means.IsEmpty()) Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
	[
		Text(Means, 14, ScrapStyle::Green, true)
	];
	// What the mark beside it means.
	if (float Low = 0.f, High = 0.f; !Run.IsCapped(Stat) && Run.GetGoal(Stat, GetGame()->GetGoalRound(), Low, High))
	{
		const int32 Way = UScrapRun::CompareGoal(Run.GetStat(Stat), Low, High);
		Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
		[
			Text(FString::Printf(TEXT("%s for round %d. Winning builds often have %.0f to %.0f."), Way < 0 ? TEXT("Low") : Way > 0
				? TEXT("More than enough") : TEXT("About right"), GetGame()->GetGoalRound(), Low, High), 14, Way < 0 ? ScrapStyle::Orange
					: ScrapStyle::Green)
		];
	}
	if (const TOptional<float> Cap = Run.GetStatCap(Stat))
		Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
		[
			Run.IsCapped(Stat) ? Text(FString::Printf(TEXT("At its max of %.0f. More does nothing."), *Cap), 14, ScrapStyle::Orange, true)
				: Text(FString::Printf(TEXT("It stops at %.0f."), *Cap), 14, Soft)
		];
	return TipFrame(Lines);
}

/** Everything about a weapon you hold: its numbers with your stats, its classes and what it did in the last round. */
TSharedRef<SWidget> SScrapRoot::GunTip(const FString& Name) const
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const int32 Index = FCString::Atoi(*Name.RightChop(4)) - 1;
	const FScrapWeaponDef* W = Run.Weapons.IsValidIndex(Index) ? UScrapBalance::Get().FindWeapon(Run.Weapons[Index].Id) : nullptr;
	if (!W) return SNullWidget::NullWidget;
	const FScrapOwnedWeapon& Own = Run.Weapons[Index];
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			Label(W->DisplayName + TierName(Own.Tier), 18, Own.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Own.Tier), FLinearColor::White, 0.35f)
				: ScrapStyle::Cream)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 8)[ SetBadges(*W, &Run, 11) ]
		+ SVerticalBox::Slot().AutoHeight()[ WeaponTable(*W, Own.Tier, 294.f, 14, HAlign_Center, &Run) ];
	if (const float Base = UScrapRun::WeaponDamage(*W, Own.Tier), Now = Run.GetWeaponDamage(*W, Own.Tier); FMath::Abs(Now - Base) > Base * 0.005f)
		Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)
		[
			Label(FString::Printf(TEXT("%.1f damage without your stats"), Base), 12, Soft, false)
		];
	if (Own.bFought)
	{
		const double Total = Run.GetRoundDamage();
		Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)
		[
			Label(FString::Printf(TEXT("Last round: %s (%.0f%%), %d %s"), *Amount(Own.RoundDamage), Total > 0.0 ? 100.0 * Own.RoundDamage / Total
				: 0.0, Own.RoundKills, Own.RoundKills == 1 ? TEXT("kill") : TEXT("kills")), 13, ScrapStyle::Gold)
		];
	}
	return TipFrame(Lines);
}

/** In the shop: the pictures of your newest items on one button, which opens the big list. Nothing here scrolls. */
TSharedRef<SWidget> SScrapRoot::BuildShopItems()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	constexpr int32 Columns = 6, Room = Columns * 2;
	TArray<FString> Images;
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Images.Add(S->Picture);
	for (int32 i = Run.ItemOrder.Num() - 1; i >= 0; --i)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run.ItemOrder[i])) Images.Add(ItemPicture(*I));
	const int32 Shown = Images.Num() > Room ? Room - 1 : Images.Num();
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).MinDesiredSlotWidth(48.f).MinDesiredSlotHeight(62.f);
	for (int32 i = 0; i < Shown; ++i)
		Grid->AddSlot(i % Columns, i / Columns)
		[
			SNew(SBox).WidthOverride(48).HeightOverride(62).Padding(FMargin(2, 6))[ Fit(Picture(Images[i], 44), VAlign_Center) ]
		];
	if (Shown < Images.Num())
		Grid->AddSlot(Shown % Columns, Shown / Columns)
		[
			SNew(SBox).WidthOverride(48).HeightOverride(62).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				Label(FString::Printf(TEXT("+%d"), Images.Num() - Shown), 16, Soft)
			]
		];
	const TSharedRef<SWidget> Body = Images.IsEmpty() ? StaticCastSharedRef<SWidget>(SNew(SBox).HAlign(HAlign_Center)
	[
		Label(TEXT("Nothing yet"), 12, Soft, false)
	]) : StaticCastSharedRef<SWidget>(Grid);

	const TFunction<void()> Open = [this]() { AScrapAudio::Play(Controller.Get(), "Click"); OpenPage(EScrapPage::Items); };
	TSharedPtr<SButton> Button;
	const TSharedRef<SWidget> Result = SNew(SBox).WidthOverride(320)
	[
		SAssignNew(Button, SButton).ButtonStyle(ScrapStyle::Button(false)).IsFocusable(false).ContentPadding(FMargin(12, 8)).HAlign(HAlign_Fill)
		.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
		.OnClicked_Lambda([this, Open]() { Selected = TEXT("Items"); Open(); return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 5)
			[
				Label(Hint(TEXT("Items  (see all)"), TEXT("Items  (B)")), 15)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(124)[ Body ] ]
		]
	];
	Buttons.Add(TEXT("Items"), Button);
	Presses.Add(TEXT("Items"), Open);
	return Result;
}

TSharedRef<SWidget> SScrapRoot::BuildItems()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const float Place = GetItemScroll();
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	int32 Count = 0;
	auto Add = [&](const FString& Image, const FString& Name, const FString& Effect, const FLinearColor& Color)
	{
		++Count;
		List->AddSlot().AutoHeight().Padding(0, 0, 8, 7)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 0, 8, 0)[ Picture(Image, 38) ]
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Name)).Font(ScrapStyle::Font(13, true)).ColorAndOpacity(Color).WrapTextAt(220.f)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Effect)).Font(ScrapStyle::Font(12, false)).ColorAndOpacity(Soft).WrapTextAt(220.f)
				]
			]
		];
	};
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName + TEXT("  (special)"), SpecialEffect(*S),
		FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
	// The newest first.
	for (int32 i = Run.ItemOrder.Num() - 1; i >= 0; --i)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run.ItemOrder[i]))
			Add(ItemPicture(*I), I->DisplayName + (Run.Items.FindRef(I->Id) > 1 ? FString::Printf(TEXT("  x%d, each:"), Run.Items.FindRef(I->Id))
				: FString()), Run.DescribeForMe(*I), FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f));
	if (Count == 0) List->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Label(TEXT("Nothing yet"), 12, Soft, false) ];

	const TSharedRef<SWidget> Inside = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 5)[ Label(TEXT("Items"), 15) ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(124)[ SAssignNew(ItemList, SScrollBox) + SScrollBox::Slot()[ List ] ] ];
	ItemList->SetScrollOffset(Place);
	return Panel(Inside, 320);
}

TSharedRef<SWidget> SScrapRoot::BuildOwned()
{
	const UScrapRun& Run = *GetGame()->GetRun();
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	auto Left = [](const FString& Text, int32 Size, const FLinearColor& Color, bool bBold) { return SNew(STextBlock).Text(FText::FromString(Text))
		.Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(270.f); };
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, const FString& Effect, const FString& Flavor, int32 Tier,
		const FLinearColor& Color)
	{
		Grid->AddSlot(Count % 3, Count / 3)
		[
			SNew(SBox).WidthOverride(430)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Tier)).Padding(FMargin(12, 10))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
					[
						SNew(SBox).WidthOverride(110).HAlign(HAlign_Center)[ Picture(Image, 84) ]
					]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Left(Name, 18, ScrapStyle::Cream, true) ]
						+ SVerticalBox::Slot().AutoHeight()[ Left(Kind, 13, Color, true) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)[ Left(Effect, 14, ScrapStyle::Cream, true) ]
						+ SVerticalBox::Slot().AutoHeight()[ Left(Flavor, 12, ScrapStyle::Cream.CopyWithNewOpacity(0.65f), false) ]
					]
				]
			]
		];
		++Count;
	};
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName, TEXT("Special"), SpecialEffect(*S), S->Description, 4,
		FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
	// The newest first.
	for (int32 i = Run.ItemOrder.Num() - 1; i >= 0; --i)
	{
		const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run.ItemOrder[i]);
		if (!I) continue;
		const int32 Have = Run.Items.FindRef(I->Id);
		const float Regen = Run.GetCharacter().RegenScale;
		FString Effect = Run.DescribeForMe(*I);
		// More than one: also what the plain stats add up to.
		if (Have > 1)
		{
			Effect = TEXT("Each one:\n") + Effect;
			if (!I->Mods.IsEmpty()) Effect += FString::Printf(TEXT("\n\nAll %d together:\n"), Have) + UScrapRun::DescribeMods(I->Mods, Have, Regen);
		}
		Add(ItemPicture(*I), I->DisplayName + (Have > 1 ? FString::Printf(TEXT("  x%d"), Have) : FString()), UScrapRun::RarityName(I->Tier)
			+ FString(TEXT(" item")), Effect, I->Description, I->Tier, FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f));
	}
	const TSharedRef<SWidget> Body = Count > 0 ? StaticCastSharedRef<SWidget>(Grid)
		: StaticCastSharedRef<SWidget>(Label(TEXT("Nothing yet. Items you buy or find in mystery boxes show up here."), 18, Soft, false));
	return Frame(TEXT("YOUR ITEMS"), Line(TEXT("Everything you own and what it gives you, the newest first.")),
		SNew(SBox).HeightOverride(BodyHeight)
		[
			SAssignNew(HelpList, SScrollBox).ScrollBarAlwaysVisible(Count > 0) + SScrollBox::Slot().HAlign(HAlign_Center)[ Body ]
		],
		FString(), MakeButton(FString::Printf(TEXT("Close  (%s)"), *Hint(TEXT("Esc"), TEXT("B"))), true, [this]() { ClosePage(); }, true, 20, 260,
			TEXT("Close items")), 0.9f);
}

/** One card for each weapon slot: what it is, what it did last round, and the buttons. The classes in use go underneath. */
TSharedRef<SWidget> SScrapRoot::BuildGuns()
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun& Run = *GetGame()->GetRun();
	const int32 Slots = Run.GetMaxWeapons(), Columns = Slots > 6 ? 3 : 2;
	const float Wide = 302.f, All = Columns * (Wide + 6.f);
	const double Total = Run.GetRoundDamage();
	const bool bUnarmed = Run.GetCharacter().bNoWeapons;
	const bool bFought = bUnarmed || Run.Weapons.ContainsByPredicate([](const FScrapOwnedWeapon& W) { return W.bFought; });

	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(3.f);
	for (int32 i = 0; i < FMath::Max(Slots, Run.Weapons.Num()); ++i)
	{
		if (!Run.Weapons.IsValidIndex(i))
		{
			Grid->AddSlot(i % Columns, i / Columns)
			[
				SNew(SBox).WidthOverride(Wide).HeightOverride(68)
				[
					SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						Label(TEXT("Empty slot"), 12, ScrapStyle::Muted, false)
					]
				]
			];
			continue;
		}
		const FScrapOwnedWeapon& Own = Run.Weapons[i];
		const FScrapWeaponDef* W = B.FindWeapon(Own.Id);
		const FLinearColor Color = Own.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Own.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream;
		const float Share = Total > 0.0 ? static_cast<float>(Own.RoundDamage / Total) : 0.f;

		const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
			[
				Fit(Label((W ? W->DisplayName : TEXT("?")) + TierName(Own.Tier), 14, Color), VAlign_Center)
			];
		if (W)
		{
			// What it does now, with your stats. Pointing at it shows the rest.
			const float Hit = Run.GetWeaponDamage(*W, Own.Tier);
			const FString One = Hit < 10.f ? FString::Printf(TEXT("%.1f"), Hit) : FString::Printf(TEXT("%.0f"), Hit);
			Middle->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 1, 0, 0)
			[
				Fit(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					Label(W->Pellets > 1 ? FString::Printf(TEXT("%s x %d"), *One, W->Pellets) : One, 12, ScrapStyle::Cream)
				]
				// With many slots the cards are narrow, so a picture says it.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 7, 0)
				[
					Slots > 6 ? Picture(TEXT("Stat_Damage"), 15) : StaticCastSharedRef<SWidget>(Label(TEXT("damage"), 11, Soft, false))
				]
				+ SHorizontalBox::Slot().AutoWidth()[ Label(FString::Printf(TEXT("%.1f"), Run.GetWeaponRate(*W)), 12, ScrapStyle::Cream) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
				[
					Label(TEXT("/ sec"), 11, Soft, false)
				], VAlign_Center)
			];
		}
		if (Own.bFought)
		{
			// Its share of everything you dealt in the last round.
			Middle->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 4, 0, 0)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(108).HeightOverride(6)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[ SNew(SImage).Image(ScrapStyle::White()).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.55f)) ]
						+ SOverlay::Slot().HAlign(HAlign_Left)
						[
							SNew(SBox).WidthOverride(FMath::Clamp(Share, 0.f, 1.f) * 108.f)
							[
								SNew(SImage).Image(ScrapStyle::White()).ColorAndOpacity(ScrapStyle::Gold)
							]
						]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					Label(FString::Printf(TEXT("%.0f%%"), Share * 100.f), 10, Soft)
				]
			];
		}
		else Middle->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 3, 0, 0)[ Label(TEXT("New"), 12, ScrapStyle::Teal) ];

		const TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
		if (Run.CanCombine(i))
			Side->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				MakeButton(TEXT("Combine"), true, [this, i]() { GetGame()->GetRun()->TryCombine(i); AScrapAudio::Play(Controller.Get(), "Combine");
					Notice.Reset(); Rebuild(); }, true, Slots > 6 ? 11 : 10, Slots > 6 ? 70 : 66, FString::Printf(TEXT("Combine %d"), i + 1))
			];
		Side->AddSlot().AutoHeight()
		[
			MakeButton(FString::Printf(TEXT("Sell +%d"), Run.GetSellValue(i)), false,
				[this, i]() { GetGame()->GetRun()->SellWeapon(i); AScrapAudio::Play(Controller.Get(), "Sell"); Notice.Reset(); Rebuild(); },
					Run.Weapons.Num() > 1, Slots > 6 ? 11 : 10, Slots > 6 ? 70 : 66, FString::Printf(TEXT("Sell %d"), i + 1))
		];

		TSharedPtr<SBorder> Card;
		Grid->AddSlot(i % Columns, i / Columns)
		[
			SNew(SBox).WidthOverride(Wide).HeightOverride(68)
			[
				SAssignNew(Card, SBorder).BorderImage(ScrapStyle::CardBrush(Own.Tier)).Padding(FMargin(6, 1)).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(SBox).WidthOverride(54).HAlign(HAlign_Center)[ Picture(TEXT("Gun_") + Own.Id.ToString(), 34) ]
					]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ Middle ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Side ]
				]
			]
		];
		GunCards.Add(FString::Printf(TEXT("Gun %d %s %d"), i + 1, *Own.Id.ToString(), Own.Tier), Card);
		// A single weapon cannot be sold, but a controller still has to get to it to see its numbers.
		if (const FString Sell = FString::Printf(TEXT("Sell %d"), i + 1); !Buttons.Contains(Sell))
		{
			Buttons.Add(Sell, Card);
			Presses.Add(Sell, [this]() { AScrapAudio::Play(Controller.Get(), "Deny"); });
		}
	}

	// The classes that give something first, then the ones that need one more.
	const TSharedRef<SWrapBox> Classes = SNew(SWrapBox).PreferredSize(All - 6.f).InnerSlotPadding(FVector2D(6, 4));
	// With a lot of classes at work there is only room for those.
	int32 Working = 0;
	for (const FScrapSetDef& Set : B.Sets) Working += Run.GetSetCount(Set.Id) >= 2;
	for (int32 Pass = 0; Pass < (Working > 4 ? 1 : 2); ++Pass)
		for (const FScrapSetDef& Set : B.Sets)
		{
			const int32 Have = Run.GetSetCount(Set.Id);
			if (Pass == 0 ? Have < 2 : Have != 1) continue;
			Classes->AddSlot()[ SetChip(Set, Run, 15) ];
		}
	if (!Run.GetCharacter().WeaponMods.IsEmpty()) Classes->AddSlot()
	[
		Label(FString::Printf(TEXT("Holding %d:  %s"), Run.Weapons.Num(), *UScrapRun::DescribeMods(Run.GetCharacter().WeaponMods, Run.Weapons.Num())
			.Replace(TEXT("\n"), TEXT(", "))), 12, Soft)
	];

	FString Last;
	if (bFought) Last = FString::Printf(TEXT("Last round:  %s damage,  %d kills"), *Amount(Total), Run.GetRoundKills());
	if (bFought && !bUnarmed && Run.OtherDamage >= 1.f) Last += FString::Printf(TEXT("   (%s from items)"), *Amount(Run.OtherDamage));
	// Always the same size, however many weapons and classes there are, so the box and the cards in it never grow or shrink during a run.
	const int32 RowsOfGuns = FMath::DivideAndRoundUp(FMath::Max(Slots, Run.Weapons.Num()), Columns);
	const TSharedRef<SWidget> Inside = SNew(SBox).WidthOverride(All)
		.HeightOverride(bUnarmed ? 100.f : 24.f + RowsOfGuns * 74.f + (Slots > 6 ? 102.f : 53.f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(3, 0, 3, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left).VAlign(VAlign_Center)
			[
				Label(bUnarmed ? FString::Printf(TEXT("Explodes when hurt:  %.0f damage"), Run.GetHurtBlast() * Run.GetExplosiveMultiplier())
					: FString::Printf(TEXT("Weapons  %d / %d"), Run.Weapons.Num(), Slots), 15)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Last, 12, Soft, false) ]
		]
		+ SVerticalBox::Slot().AutoHeight()[ Grid ]
		+ SVerticalBox::Slot().FillHeight(1).Padding(3, 5, 3, 0)[ Fit(Classes, VAlign_Top) ]
	];
	return SNew(SBox).WidthOverride(646).HeightOverride(308)
	[
		SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(12.f)[ Fit(Inside, VAlign_Top) ]
	];
}

TSharedRef<SWidget> SScrapRoot::BuildShop()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	UScrapRun& Run = *Game->GetRun();
	const int32 Next = Game->GetRound() + 1;
	const bool bNever = Game->GetMode() == EScrapMode::NeverEnding;
	const bool bBossNext = !bNever && !UScrapBalance::Get().Rounds[Next - 1].Boss.IsNone();

	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 i = 0; i < Run.Offers.Num(); ++i) Cards->AddSlot().AutoWidth().Padding(7, 0)[ BuildCard(i) ];

	FString Sub = FString::Printf(TEXT("Round %d of %d cleared"), Game->GetRound(), Game->GetRoundCount());
	if (Game->IsRetry()) Sub = FString::Printf(TEXT("Get ready to try round %d again"), Next);
	if (bNever) Sub = TEXT("Never Ending mode. This is your only shop, so spend it all.");
	if (Game->GetHarvestLeft() > 0) Sub += FString::Printf(TEXT("        Harvest %d%%: +%d of the %d bolts you missed"),
		FMath::RoundToInt(Game->GetHarvestedPart() * 100.f), Game->GetHarvested(), Game->GetHarvestLeft());
	if (Game->GetSalvagePaid() > 0) Sub += FString::Printf(TEXT("        Round pay: +%d"), Game->GetSalvagePaid());

	// Starting at 1 HP is easy to forget, so it stays on the screen until the round starts.
	const TSharedRef<SHorizontalBox> Told = SNew(SHorizontalBox);
	if (Run.bHurtNext)
	{
		Told->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(ScrapStyle::Pill()).Padding(FMargin(16, 2))
			.BorderBackgroundColor_Lambda([]() { return FSlateColor(FMath::Lerp(FLinearColor(0.62f, 0.f, 0.f), FLinearColor(1.f, 0.015f, 0.01f), 0.5f
				+ 0.5f * FMath::Sin(FPlatformTime::Seconds() * 3.5))); })
			[ Label(TEXT("Careful! You start the next round with 1 HP"), 17, FLinearColor::White) ]
		];
	}
	if (!Notice.IsEmpty()) Told->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Run.bHurtNext ? 20 : 0, 0, 0, 0)
	[
		Label(Notice, 16, ScrapStyle::Orange, false)
	];

	// Who is waiting in the next round. The row keeps its height, so nothing moves when it is empty.
	const TSharedRef<SHorizontalBox> Coming = SNew(SHorizontalBox);
	for (const FScrapEnemyDef* Boss : Game->GetBossesOf(Next))
	{
		const bool bFirst = Coming->NumSlots() == 0;
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			Label(!bFirst ? TEXT("and") : Boss->bMiniBoss ? TEXT("Next: mini boss") : TEXT("Next: boss"), 13, ScrapStyle::Orange, false)
		];
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Picture(TEXT("Enemy_") + Boss->Id.ToString(), 24) ];
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 6, 0)[ Label(Boss->DisplayName, 13, ScrapStyle::Cream, false) ];
	}

	return Frame(TEXT("SALVAGE SHOP"),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[ Picture(TEXT("Stat_Salvage"), 34) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(Game->HasFreeMoney() ? FString(TEXT("Unlimited bolts")) : FString::Printf(TEXT("%d bolts"), Run.Bolts), 24, ScrapStyle::Gold)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(40, 0, 0, 0)[ Label(Sub, 17, ScrapStyle::Cream, false) ],
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)[ SNew(SBox).HeightOverride(30).VAlign(VAlign_Center)[ Told ] ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Cards ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)[ BuildGuns() ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)[ BuildStats(450, 308) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(7, 0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeButton(FString::Printf(TEXT("Reroll  %s  (%s)"), Run.GetRerollCost() > 0 ? *FString::FromInt(Run.GetRerollCost())
						: Run.GetFreeRerolls() > 1 ? *FString::Printf(TEXT("free x%d"), Run.GetFreeRerolls()) : TEXT("free"),
							*Hint(TEXT("R"), TEXT("hold Y"))), Run.IsShelfEmpty(), [this]() { Reroll(); }, Run.Bolts >= Run.GetRerollCost(), 18, 320,
								TEXT("Reroll"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					MakeButton((bNever ? FString(TEXT("Start the fight")) : bBossNext
						? (Game->GetBoss() ? TEXT("Face ") + Game->GetBoss()->DisplayName : FString(TEXT("Face the boss")))
							: FString::Printf(TEXT("Start round %d"), Next)) + Hint(TEXT("  (Enter)"), TEXT("")), true,
								[Game]() { if (Game.IsValid()) Game->LeaveShop(); }, true, 18, 320, TEXT("Next round"), Controller->IsUsingPad()
									? TSharedPtr<SWidget>(SNew(SViewIcon)) : nullptr)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).MaxDesiredWidth(320).HeightOverride(26)[ Fit(Coming, VAlign_Center) ]
				]
				+ SVerticalBox::Slot().AutoHeight()[ BuildShopItems() ]
			]
		],
		FString(), SNullWidget::NullWidget, 0.82f);
}
