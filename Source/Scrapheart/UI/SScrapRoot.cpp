// The frame around every screen: which screen is open, making it again, and the checks that tests use.
#include "SScrapRoot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "ScrapAudio.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "ScrapUpdate.h"
#include "ScrapWidgets.h"
#include "SScrapHud.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

void SScrapRoot::Construct(const FArguments& Args)
{
	Controller = Args._Controller;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			// The HUD makes way for full screens, or it shows through behind their titles.
			SNew(SBox).Visibility_Lambda([this]() { const AScrapGameMode* G = GetGame(); return G && G->GetPhase() == EScrapPhase::Combat
				&& (Page != EScrapPage::None || Controller->IsPauseMenuOpen()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[ SNew(SScrapHud, Controller) ]
		]
		+ SOverlay::Slot()[ SNew(SDPIScaler).DPIScale(1.2f)[ SAssignNew(Screen, SBox) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([this]()
		{
			// Wherever the open screen leaves room: below wide tabs, or beside the title.
			const AScrapGameMode* G = GetGame();
			const bool bTabs = Page == EScrapPage::Help || Page == EScrapPage::Give || Page == EScrapPage::Achievements;
			const bool bFight = G && G->GetPhase() == EScrapPhase::Combat && Page == EScrapPage::None && !Controller->IsPauseMenuOpen();
			return FMargin(28, bTabs ? 946 : bFight ? 220 : 24, 0, 0);
		}))[ SNew(SDPIScaler).DPIScale(1.2f)[ BuildToast() ] ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
			.Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(TipAt.X, TipAt.Y, 0, 0); }))
		[ SNew(SDPIScaler).DPIScale(1.2f)[ SAssignNew(Tip, SBox).WidthOverride(330).Visibility(EVisibility::Collapsed) ] ]
	];
}

AScrapGameMode* SScrapRoot::GetGame() const
{
	return Controller.IsValid() ? Controller->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
}

void SScrapRoot::OpenPage(EScrapPage NewPage)
{
	Page = NewPage;
	KeyAction = NAME_None;
	KeyNote.Reset();
	Rebuild();
}

void SScrapRoot::ClosePage()
{
	bGoingBack = true;
	switch (Page)
	{
	case EScrapPage::Give: OpenPage(EScrapPage::Cheats); break;
	case EScrapPage::Keys: OpenPage(EScrapPage::Settings); break;
	case EScrapPage::Characters: OpenPage(EScrapPage::Maps); break;
	default: OpenPage(EScrapPage::None); break;
	}
	bGoingBack = false;
}

bool SScrapRoot::AreStatsWhole() const { return StatList && StatList->GetScrollOffsetOfEnd() < 1.f; }

void SScrapRoot::Rebuild()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || !Screen) return;
	SetVisibility(EVisibility::SelfHitTestInvisible);
	Buttons.Reset();
	Presses.Reset();
	Fields.Reset();
	Tiles.Reset();
	GunCards.Reset();
	ScrollGoal = -1.f;
	++Builds;
	TipWait = Controller->IsUsingPad() ? 1 : 3; // the mouse only finds the new cards a moment later

	const EScrapPhase Phase = Game->GetPhase();
	// Look, but do not touch, while a bot is shopping.
	const bool bHandsOff = Game->IsWatching() && !Controller->IsPauseMenuOpen() && Phase != EScrapPhase::GameOver && Phase != EScrapPhase::Victory;
	Screen->SetVisibility(bHandsOff ? EVisibility::HitTestInvisible : EVisibility::SelfHitTestInvisible);
	const bool bMenuBehind = Phase == EScrapPhase::MainMenu || Controller->IsPauseMenuOpen();
	if (!bMenuBehind && !(Phase == EScrapPhase::GameOver && Page == EScrapPage::ContinueWarning)
		&& !(Phase == EScrapPhase::Shop && Page == EScrapPage::Items)) Page = EScrapPage::None;
	// Every visit from the main menu starts without a clanker chosen.
	if (Phase == EScrapPhase::MainMenu && Page == EScrapPage::None) Chosen = NAME_None;
	// A different screen starts with its main button selected.
	if (const int32 Now = static_cast<int32>(Phase) * 1000 + static_cast<int32>(Page) * 10 + (Controller->IsPauseMenuOpen() ? 1 : 0);
		Now != LastScreen)
	{
		// Going back lands on the button you left by.
		const bool bBack = bGoingBack || (Page == EScrapPage::None && LastPage != EScrapPage::None
			&& LastScreen - static_cast<int32>(LastPage) * 10 == Now);
		if (LastScreen >= 0) LeftBy.Add(LastScreen, Selected);
		LastScreen = Now;
		LastPage = Page;
		OpenedAt = FPlatformTime::Seconds();
		LeftStick = FVector2D::ZeroVector;
		RightStickY = 0.f;
		StickWay = FKey();
		bStickWait = true;
		Selected = bBack ? LeftBy.FindRef(Now) : FString();
		GiveNotice.Reset();
		GiveSearch.Reset();
		if ((Phase == EScrapPhase::GameOver || Phase == EScrapPhase::Victory) && !bBack) SetItemScroll(0.f);
	}
	switch (Page)
	{
	case EScrapPage::Characters: Screen->SetContent(BuildCharacters()); return;
	case EScrapPage::Settings: Screen->SetContent(BuildSettings()); return;
	case EScrapPage::Maps: Screen->SetContent(BuildMaps()); return;
	case EScrapPage::HowToPlay: Screen->SetContent(BuildHowToPlay()); return;
	case EScrapPage::Cheats: Screen->SetContent(BuildCheats()); return;
	case EScrapPage::Help:
	case EScrapPage::Give: Screen->SetContent(BuildHelp()); return;
	case EScrapPage::Achievements: Screen->SetContent(BuildAchievements()); return;
	case EScrapPage::Keys: Screen->SetContent(BuildKeys()); return;
	case EScrapPage::CheatWarning: Screen->SetContent(BuildCheatWarning()); return;
	case EScrapPage::Items: Screen->SetContent(BuildOwned()); return;
	case EScrapPage::ContinueWarning: Screen->SetContent(BuildContinueWarning()); return;
	default: break;
	}
	if (Controller->IsPauseMenuOpen()) { Screen->SetContent(BuildPause()); return; }
	switch (Phase)
	{
	case EScrapPhase::MainMenu: Screen->SetContent(BuildMainMenu()); break;
	case EScrapPhase::Shop: Screen->SetContent(BuildShop()); break;
	case EScrapPhase::LevelUp: Screen->SetContent(BuildLevelUp()); break;
	case EScrapPhase::Loot: OpenedAt = FPlatformTime::Seconds(); Screen->SetContent(BuildLoot()); break;
	case EScrapPhase::Special: Screen->SetContent(BuildSpecialPick()); break;
	case EScrapPhase::GameOver: Screen->SetContent(BuildEnd(false)); break;
	case EScrapPhase::Victory: Screen->SetContent(BuildEnd(true)); break;
	default: Notice.Reset(); Screen->SetContent(SNullWidget::NullWidget); break;
	}
}

void SScrapRoot::ShowNotice(const FString& Text)
{
	Notice = Text;
	Rebuild();
}

bool SScrapRoot::IsDrawn() const { return Screen && !Screen->GetChildren()->GetChildAt(0)->GetCachedGeometry().GetLocalSize().IsNearlyZero(); }

float SScrapRoot::GetScroll() const { return HelpList ? HelpList->GetScrollOffset() : 0.f; }

void SScrapRoot::Tick(const FGeometry& Geometry, const double Time, const float Dt)
{
	SCompoundWidget::Tick(Geometry, Time, Dt);
	if (!Controller.IsValid()) return;
	// A click on an empty spot gives the keys and the controller to the game behind the menu. Take them back once the button is up.
	FSlateApplication& App = FSlateApplication::Get();
	if (const UGameViewportClient* View = Controller->GetWorld()->GetGameViewport(); View && !Controller->CanAct() && App.GetPressedMouseButtons()
		.IsEmpty())
		if (const TSharedPtr<SWidget> Focus = App.GetUserFocusedWidget(App.GetUserIndexForKeyboard()); Focus
			&& Focus == View->GetGameViewportWidget()) App.SetUserFocus(App.GetUserIndexForKeyboard(), AsShared());
	const int32 Before = Builds;
	// This redraws the menu, so never do it halfway through a click.
	if (MouseTravel > 12.f && Controller->IsUsingPad() && !Buttons.IsEmpty() && FSlateApplication::Get().GetPressedMouseButtons()
		.IsEmpty()) SwitchPad(false);
	TickHold();
	TickSticks(Dt);
	// The answer about a newer version can come while the main menu is open.
	if (UpdateShown != ScrapUpdate::Newer() && Page == EScrapPage::None && GetGame() && GetGame()->GetPhase() == EScrapPhase::MainMenu
		&& App.GetPressedMouseButtons().IsEmpty()) Rebuild();
	// The sizes for this frame are worked out already, so a screen made just now needs its own, or everything on it is missing for one frame.
	if (Builds != Before) Screen->SlatePrepass(Screen->GetCachedGeometry().Scale);
	// The place of the popup for this frame was set before it moved, so this makes up for it.
	const FVector2D TipWas = TipAt;
	UpdateTip(Geometry);
	Tip->GetParentWidget()->SetRenderTransform(FSlateRenderTransform(FVector2f(TipAt - TipWas)));
	if (!Controller->IsUsingPad() || Buttons.IsEmpty()) return;

	if (Buttons.Contains(Selected)) { CentreOf(Selected, LastCentre); return; }
	if (Selected.IsEmpty()) { Selected = DefaultButton(); return; }
	// The button went away, for example a card that was just bought: take the closest one left.
	FString Best;
	float BestDist = MAX_flt;
	for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons)
	{
		FVector2D At;
		if (IsStatRow(B.Key) || !CentreOf(B.Key, At)) continue;
		const float Dist = FVector2D::Distance(At, LastCentre);
		if (Dist < BestDist) { BestDist = Dist; Best = B.Key; }
	}
	if (!Best.IsEmpty()) Selected = Best;
}

TArray<FString> SScrapRoot::FindMisfits() const
{
	struct FLeaf { FString Name; FSlateRect Rect; bool bText; };
	TArray<FLeaf> Leaves;
	TArray<FString> Out;
	const float Normal = Screen->GetCachedGeometry().Scale;
	TFunction<void(const TSharedRef<SWidget>&, TArray<FSlateRect>, FSlateRect)> Walk = [&](const TSharedRef<SWidget>& W, TArray<FSlateRect> Around,
		FSlateRect Seen)
	{
		if (!W->GetVisibility().IsVisible()) return;
		const FGeometry& G = W->GetCachedGeometry();
		const FSlateRect Rect = G.GetLayoutBoundingRect();
		if (G.GetLocalSize().IsNearlyZero()) return;
		const bool bInSight = Rect.Top > Seen.Top - 1.f && Rect.Bottom < Seen.Bottom + 1.f;
		const FName Type = W->GetType();
		if (Type == "STextBlock")
		{
			const FString Text = StaticCastSharedRef<STextBlock>(W)->GetText().ToString().TrimStartAndEnd().Replace(TEXT("\n"), TEXT(" / "));
			if (Text.IsEmpty() || Text == TEXT("LOCKED")) return; // that one lies on its padlock
			const FVector2D Wants = W->GetDesiredSize(), Has = G.GetLocalSize();
			if (Wants.X > Has.X + 1.5 || Wants.Y > Has.Y * 1.15
				+ 1.5) Out.Add(FString::Printf(TEXT("cut off (%.0f x %.0f in %.0f x %.0f): %s"), Wants.X, Wants.Y, Has.X, Has.Y, *Text));
			for (const FSlateRect& Box : Around)
				if (Rect.Left < Box.Left - 2.f || Rect.Top < Box.Top - 2.f || Rect.Right > Box.Right + 2.f || Rect.Bottom > Box.Bottom
					+ 2.f) { Out.Add(TEXT("sticks out: ") + Text); break; }
			if (G.Scale < Normal * 0.6f) Out.Add(FString::Printf(TEXT("shrunk to %.0f%%: %s"), 100.f * G.Scale / Normal, *Text));
			if (bInSight) Leaves.Add({ Text, Rect, true });
			return;
		}
		if (Type == "SImage")
		{
			if (W->GetTag() == "Glow") return; // only a shine behind a picture
			// Long flat ones are the shadows at the ends of a list.
			if (bInSight && Rect.GetSize().Y < 260.f && Rect.GetSize().X < Rect.GetSize().Y * 6.f) Leaves.Add({ TEXT("a picture"), Rect, false });
			return;
		}
		// What is out of sight in a list is fine, so only what is inside it counts from here.
		if (Type == "SScrollBox" || Type == "SScrollPanel") { Around.Reset(); if (Type == "SScrollBox") Seen = Rect; } else Around.Add(Rect);
		FChildren* Children = W->GetChildren();
		for (int32 i = 0; i < Children->Num(); ++i) Walk(Children->GetChildAt(i), Around, Seen);
	};
	Walk(Screen.ToSharedRef(), {}, FSlateRect(-1e6f, -1e6f, 1e6f, 1e6f));
	for (int32 i = 0; i < Leaves.Num(); ++i)
		for (int32 j = i + 1; j < Leaves.Num(); ++j)
		{
			if (!Leaves[i].bText && !Leaves[j].bText) continue;
			const FSlateRect &A = Leaves[i].Rect, &B = Leaves[j].Rect;
			if (FMath::Min(A.Right, B.Right) - FMath::Max(A.Left, B.Left) > 4.f
				&& FMath::Min(A.Bottom, B.Bottom) - FMath::Max(A.Top, B.Top) > 5.f) Out.Add(FString::Printf(TEXT("overlap: %s  AND  %s"),
					*Leaves[i].Name, *Leaves[j].Name));
		}
	return Out;
}

void SScrapRoot::FindSpots(TMap<const SWidget*, TPair<FString, FSlateRect>>& Out) const
{
	TFunction<void(const TSharedRef<SWidget>&)> Walk = [&](const TSharedRef<SWidget>& W)
	{
		if (!W->GetVisibility().IsVisible()) return;
		const FName Type = W->GetType();
		if (Type == "STextBlock" || Type == "SImage" || Type == "SButton")
			Out.Add(&W.Get(), { Type == "STextBlock" ? StaticCastSharedRef<STextBlock>(W)->GetText().ToString().Replace(TEXT("\n"), TEXT(" / "))
				: Type.ToString(), W->GetCachedGeometry().GetLayoutBoundingRect() });
		FChildren* Children = W->GetChildren();
		for (int32 i = 0; i < Children->Num(); ++i) Walk(Children->GetChildAt(i));
	};
	Walk(Screen.ToSharedRef());
}

int32 SScrapRoot::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer,
	const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = SCompoundWidget::OnPaint(Args, Geo, Cull, Out, Layer, Style, bEnabled);
	// The button fills up from the left while it is held, in its own shape with its round corners.
	if (const TSharedPtr<SWidget> Holding = HoldName.IsEmpty() ? nullptr : FindButton(HoldName))
	{
		const FGeometry& H = Holding->GetCachedGeometry();
		const FVector2f From = FVector2f(Geo.AbsoluteToLocal(H.LocalToAbsolute(FVector2D::ZeroVector))),
			To = FVector2f(Geo.AbsoluteToLocal(H.LocalToAbsolute(H.GetLocalSize())));
		const float Part = FMath::Clamp(static_cast<float>((FPlatformTime::Seconds() - HoldFrom) / HoldTime(HoldName)), 0.f, 1.f);
		static const FSlateRoundedBoxBrush Shape(FLinearColor::White, 8.f); // as round as the buttons in ScrapStyle
		const FVector2f Size = FVector2f(H.GetLocalSize());
		Out.PushClip(FSlateClippingZone(Geo.ToPaintGeometry(FVector2f((To.X - From.X) * Part, To.Y - From.Y), FSlateLayoutTransform(From))));
		FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform((To.X - From.X) / FMath::Max(1.f, Size.X), From)),
			&Shape, ESlateDrawEffect::None, ScrapStyle::Gold.CopyWithNewOpacity(0.5f));
		Out.PopClip();
	}
	const TSharedPtr<SWidget> Button = Controller.IsValid() && Controller->IsUsingPad() ? SpotOf(Selected) : nullptr;
	if (!Button || Button->GetCachedGeometry().GetLocalSize().IsNearlyZero() || (IsStatRow(Selected) && !IsRowVisible(Selected))) return Layer;
	const FGeometry& B = Button->GetCachedGeometry();
	const FVector2f Pad(5.f, 5.f);
	const FVector2f A = FVector2f(Geo.AbsoluteToLocal(B.LocalToAbsolute(FVector2D::ZeroVector))) - Pad,
		Z = FVector2f(Geo.AbsoluteToLocal(B.LocalToAbsolute(B.GetLocalSize()))) + Pad;
	const float Pulse = 0.75f + 0.25f * FMath::Sin(FPlatformTime::Seconds() * 6.0);
	// Round corners like the cards and buttons. One outline instead of a line around it, which left a gap where its ends met.
	constexpr float Thick = 5.f;
	const FVector2f From = A - FVector2f(Thick, Thick) * 0.5f, Size = Z - A + FVector2f(Thick, Thick);
	static FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 14.5f, ScrapStyle::Gold, Thick);
	const float Round = FMath::Min3(14.5f, Size.X / 3.f, Size.Y / 3.f);
	Ring.OutlineSettings.CornerRadii = FVector4(Round, Round, Round, Round);
	Ring.OutlineSettings.Color = ScrapStyle::Gold.CopyWithNewOpacity(Pulse);
	FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(From)), &Ring, ESlateDrawEffect::None,
		FLinearColor::Transparent);
	return Layer;
}

TSharedRef<SWidget> SScrapRoot::MakeButton(const FString& Text, bool bPrimary, TFunction<void()> Action, bool bEnabled, int32 FontSize, float Width,
	const FString& TestName, TSharedPtr<SWidget> Icon) const
{
	const TFunction<void()> Press = [Action, PC = Controller]() { AScrapAudio::Play(PC.Get(), "Click"); Action(); };
	const FString Known = TestName.IsEmpty() ? Text : TestName;
	SScrapRoot* Me = const_cast<SScrapRoot*>(this);
	TSharedPtr<SButton> Button;
	TSharedRef<SWidget> Inside = Label(Text, FontSize, bEnabled ? ScrapStyle::Cream : ScrapStyle::Muted);
	if (Icon) Inside = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
	[
		Inside
	] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[ Icon.ToSharedRef() ];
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
		.OnClicked_Lambda([Me, Press, Known]()
		{
			Me->Selected = Known;
			Press(); // only a controller has to hold a button
			return FReply::Handled();
		})
		[ Fit(Inside, VAlign_Center) ]
	];
	if (bEnabled)
	{
		Buttons.Add(Known, Button);
		Presses.Add(Known, Press);
	}
	return Result;
}

TSharedRef<SWidget> SScrapRoot::Dim(TSharedRef<SWidget> Content, float Opacity) const
{
	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SImage).Image(ScrapStyle::White()).ColorAndOpacity(ScrapStyle::Ink.CopyWithNewOpacity(Opacity)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Content ];
}

/**
 * Every full screen uses this, so the title, the row under it and the buttons at the bottom never move.
 * What is in the middle shrinks if it is ever too big. Without a note and buttons, it gets their room as well.
 */
TSharedRef<SWidget> SScrapRoot::Frame(const FString& Title, TSharedRef<SWidget> Top, TSharedRef<SWidget> Body, const FString& Note,
	TSharedRef<SWidget> Bottom, float Opacity, const FLinearColor& Color) const
{
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(58).VAlign(VAlign_Center)[ Label(Title, 42, Color) ] ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(46).VAlign(VAlign_Center)[ Top ] ]
		+ SVerticalBox::Slot().FillHeight(1).Padding(0, 10, 0, 0)[ Fit(Body, VAlign_Top) ];
	if (Bottom != SNullWidget::NullWidget)
	{
		Rows->AddSlot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(44).VAlign(VAlign_Center)[ Label(Note, 14, Soft, false) ] ];
		Rows->AddSlot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(52).VAlign(VAlign_Center)[ Bottom ] ];
	}
	return Dim(Fit(SNew(SBox).WidthOverride(1600).HeightOverride(900).Padding(FMargin(20, 28, 20, 24))[ Rows ], VAlign_Center), Opacity);
}
