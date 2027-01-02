// The Help screen with its lists and the strategy guide, and the cheats, which use the same lists.
#include "SScrapRoot.h"
#include "Framework/Application/SlateApplication.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapRun.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "ScrapWidgets.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace ScrapUI;

namespace
{
	const TCHAR* const HelpTabs[] = { TEXT("Weapons"), TEXT("Items"), TEXT("Specials"), TEXT("Weapon sets"), TEXT("Evil clankers"), TEXT("Clankers"),
		TEXT("Strategy guide") };

	constexpr int32 NotGiven = 4; // the last tabs are only for reading: sets, both kinds of clankers and the guide

	const TCHAR* const GuideTabs[] = { TEXT("Quick advice"), TEXT("Difficulties"), TEXT("Best plans"), TEXT("Weapons ranked"), TEXT("Items ranked"),
		TEXT("Specials and sets"), TEXT("Maps and enemies") };

	const TCHAR* const GuideNotes[] = {
		TEXT("What worked best over thousands of runs played by the test bot. It aims perfectly, so expect to win less often than it does."),
		TEXT("A good bot played difficulties 1 and 2, and an expert one played 3 to 5. The hard ones are meant to take several tries."),
		TEXT("The two plans that got each clanker furthest. Each plan was only tried a few times, so read them as hints."),
		TEXT("Best first. Half of a grade comes from short tests with only that weapon, and half from how often long runs with it were won."),
		TEXT("Each item tested by itself, best first. Grade S is worth buying in almost any run. A low grade can still be right for the build it is made for."),
		TEXT("After round 10 you choose one of three specials. Two or more weapons from a set give a bonus that grows with each one."),
		TEXT("The five evil clankers that did the most damage on each map, and how to deal with them.") };
	struct FGuideCard { int32 Section; const TCHAR* Image; const TCHAR* Name; const TCHAR* Kind; const TCHAR* Text; const TCHAR* Foot; int32 Tier;
		const TCHAR* Id; };

	const FGuideCard GuideCards[] = {
#include "ScrapGuideText.inl"
	};
}

void SScrapRoot::TurnHelpTab(int32 By)
{
	const int32 NumTabs = UE_ARRAY_COUNT(HelpTabs) - (Page == EScrapPage::Give ? NotGiven : 0);
	HelpTab = (HelpTab + By + NumTabs) % NumTabs;
	GiveNotice.Reset();
	GiveSearch.Reset();
	AScrapAudio::Play(Controller.Get(), "Hover");
	Rebuild();
	if (Page == EScrapPage::Give) Selected = DefaultButton();
}

/** The second row of buttons on some Help tabs: rarities, maps, or the pages of the strategy guide. */
void SScrapRoot::TurnHelpPage(int32 By)
{
	auto Turn = [By](int32& Now, int32 Num) { Now = (Now + By + Num) % Num; };
	if (HelpTab == 1) Turn(Rarity, UScrapRun::MaxTier + 1);
	else if (HelpTab == 4) Turn(HelpMap, UScrapBalance::Get().Maps.Num());
	else if (HelpTab == 6) Turn(GuideTab, UE_ARRAY_COUNT(GuideTabs));
	else return;
	AScrapAudio::Play(Controller.Get(), "Hover");
	Rebuild();
}

void SScrapRoot::ScrollHelp(float By)
{
	if (HelpList) ScrollGoal = FMath::Clamp((ScrollGoal >= 0.f ? ScrollGoal : HelpList->GetScrollOffset()) + By, 0.f,
		HelpList->GetScrollOffsetOfEnd());
}

/** The cards of the open tab, or while searching in Give items, everything with that name. */
TSharedRef<SWidget> SScrapRoot::BuildHelpCards(FString& Note)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(6.f);
	const bool bGive = Page == EScrapPage::Give;
	GiveNames.Reset();
	// Only letters and digits count, so "catchers" finds the Catcher's Mitt.
	auto Plain = [](const FString& Text) { FString Out; for (const TCHAR C : Text) if (FChar::IsAlnum(C)) Out += FChar::ToLower(C); return Out; };
	const FString Wanted = bGive ? Plain(GiveSearch) : FString();
	const bool bSearch = !Wanted.IsEmpty();
	int32 Tab = bSearch ? 0 : HelpTab;
	int32 Count = 0;
	auto Left = [](const FString& Text, int32 Size, const FLinearColor& Color, bool bBold)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(270.f);
	};
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, const FString& Effect, const FString& Flavor, int32 Tier,
		const FScrapOffer& Offer = FScrapOffer(), const FScrapWeaponDef* Gun = nullptr)
	{
		if (bSearch && !Plain(Name).Contains(Wanted)) return;
		TSharedRef<SWidget> Get = SNullWidget::NullWidget;
		if (bGive)
		{
			GiveNames.Add(TEXT("Get ") + Name);
			Get = MakeButton(TEXT("Get"), true, [this, Offer, Name]() { Give(Offer, Name); }, true, 14, 90, GiveNames.Last());
		}
		Grid->AddSlot(Count % 3, Count / 3)
		[
			SNew(SBox).WidthOverride(430)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Tier)).Padding(FMargin(12, 10))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
					[
						SNew(SBox).WidthOverride(110).HAlign(HAlign_Center)[ Picture(Image, Image.StartsWith(TEXT("Gun_")) ? 68 : 92) ]
					]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							Left(Name, 18, Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream, true)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, Gun ? 3 : 0)
						[
							Gun ? SetBadges(*Gun, nullptr, 11) : SNullWidget::NullWidget
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							Left(Kind, Tab == 1 ? 13 : 12, Tab == 1 ? FMath::Lerp(ScrapStyle::Tier(Tier), FLinearColor::White, 0.45f)
								: ScrapStyle::Gold, Tab == 1)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
						[
							Gun ? WeaponTable(*Gun, Tier, 268.f, 12, HAlign_Left)
								: StaticCastSharedRef<SWidget>(Left(Effect, 14, ScrapStyle::Cream, true))
						]
						+ SVerticalBox::Slot().AutoHeight()[ Left(Flavor, 12, ScrapStyle::Cream.CopyWithNewOpacity(0.65f), false) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, bGive ? 6 : 0, 0, 0)[ Get ]
					]
				]
			]
		];
		++Count;
	};
	auto FromShop = [](int32 Round) { return Round > 1 ? FString::Printf(TEXT("In the shop from round %d"), Round)
		: FString(TEXT("In the shop from the start")); };

	auto OnlyOn = [&B](FName Map) { return Map.IsNone() ? FString() : TEXT("\nOnly on ") + B.FindMap(Map).DisplayName; };
	auto Card = [](EScrapOfferKind Kind, FName Id, int32 Tier) { FScrapOffer O; O.Kind = Kind; O.Id = Id; O.Tier = Tier; return O; };

	// Weapons, items and specials are searched together.
	for (const int32 Last = bSearch ? 2 : HelpTab; Tab <= Last; ++Tab) switch (Tab)
	{
	case 0:
		Note = TEXT("Numbers are for tier I. Two of a kind combine into the next tier, up to IV. Weapons from the same set give a bonus together.");
		for (const FScrapWeaponDef& W : B.Weapons)
		{
			const int32 Tier = FMath::Max(W.MinTier, bGive ? GiveTier : 1);
			Add(TEXT("Gun_") + W.Id.ToString(), W.DisplayName, bGive ? TEXT("Tier") + (Tier > 1 ? TierName(Tier) : FString(TEXT(" I")))
				: FromShop(W.MinRound) + (W.MinTier > 1 ? TEXT(", tier") + TierName(W.MinTier) + TEXT(" only") : TEXT("")) + OnlyOn(W.Map), FString(),
					W.Description, Tier, Card(EScrapOfferKind::Weapon, W.Id, Tier), &W);
		}
		break;
	case 1:
		Note = TEXT("The rarer an item, the more useful it is. Rare ones turn up in later rounds, and Luck makes them more likely.");
		for (int32 Tier = 1; Tier <= UScrapRun::MaxTier; ++Tier)
			for (const FScrapItemDef& I : B.Items)
			{
				if (I.Tier != Tier || (!bSearch && Rarity > 0 && Rarity != Tier)) continue;
				Add(ItemPicture(I), I.DisplayName, FString(UScrapRun::RarityName(Tier))
					+ (I.MaxOwned > 0 ? FString::Printf(TEXT(", limit %d"), I.MaxOwned) : FString()) + OnlyOn(I.Map), UScrapRun::DescribeItem(I),
						I.Description, Tier, Card(EScrapOfferKind::Item, I.Id, Tier));
			}
		break;
	case 2:
		Note = FString::Printf(TEXT("After round %d you choose one of three, and keep it for the run. Deal damage to charge it, then press %s. It starts empty every round."), B.SpecialRound, *ScrapKeys::Hint("Special", Controller->IsUsingPad()));
		for (const FScrapSpecialDef& S : B.Specials)
			Add(S.Picture, S.DisplayName, ChargeSpeed(S), SpecialEffect(S), S.Description, 4, Card(EScrapOfferKind::Special, S.Id, 1));
		break;
	case 3:
		Note = TEXT("Hold two or more weapons from a set, or two of the same weapon, and you get its bonus for as long as you hold them. Each extra one adds the same again, up to six.");
		for (const FScrapSetDef& Set : B.Sets)
		{
			FString Members, Image;
			for (const FScrapWeaponDef& W : B.Weapons)
				if (W.Sets.Contains(Set.Id)) { Members += (Members.IsEmpty() ? TEXT("") : TEXT(", ")) + W.DisplayName;
					if (Image.IsEmpty() && W.Sets[0] == Set.Id) Image = TEXT("Gun_") + W.Id.ToString(); }
			Add(Image, Set.DisplayName, Set.Description, FString::Printf(TEXT("2 weapons:  %s\n6 weapons:  %s"), *UScrapRun::DescribeMods(Set.Mods),
				*UScrapRun::DescribeMods(Set.Mods, 5.f)), Members, 1);
		}
		break;
	case 5:
		Note = TEXT("Every clanker you can play, on any map. Pick one that suits how you like to fight.");
		for (const FScrapCharacterDef& C : B.Characters)
		{
			const FScrapWeaponDef* W = B.FindWeapon(C.StartingWeapon);
			Add(TEXT("Char_") + C.Id.ToString(), C.DisplayName,
				(W ? TEXT("Starts with the ") + W->DisplayName : FString(TEXT("Fights without weapons")))
					+ (C.Home.IsNone() ? FString() : TEXT("\nFrom ") + B.FindMap(C.Home).DisplayName), ClankerEffects(C), C.Description, 1);
		}
		break;
	case 6:
		Note = GuideNotes[GuideTab];
		for (const FGuideCard& G : GuideCards)
		{
			if (G.Section != GuideTab) continue;
			if (const FScrapWeaponDef* W = G.Section == 3 ? B.FindWeapon(G.Id) : nullptr) Add(TEXT("Gun_") + W->Id.ToString(), W->DisplayName, G.Kind
				+ OnlyOn(W->Map), WeaponEffect(*W, W->MinTier), G.Foot, G.Tier);
			else if (const FScrapItemDef* I = G.Section == 4 ? B.FindItem(G.Id) : nullptr) Add(ItemPicture(*I), I->DisplayName,
				FString::Printf(TEXT("%s, %s"), G.Kind, UScrapRun::RarityName(I->Tier)) + OnlyOn(I->Map), UScrapRun::DescribeItem(*I), G.Foot,
					G.Tier);
			else if (*G.Name) Add(G.Image, G.Name, G.Kind, G.Text, G.Foot, G.Tier);
		}
		break;
	default:
		Note = TEXT("They all get tougher every round. Pink ones are elites, with more health and more bolts. Named mini bosses start at difficulty 2, and every difficulty has its own final boss.");
		if (B.Maps.IsValidIndex(HelpMap) && HelpMap > 0) Note = B.Maps[HelpMap].DisplayName
			+ TEXT(" has its own evil clankers. They do the same jobs as the ones you know, with a nasty new trick each.");
		for (const FScrapEnemyDef& Own : B.Enemies)
		{
			// Rounds and difficulties only name the first map's enemies, so look those up and show who took over.
			if (!Own.Map.IsNone()) continue;
			const FScrapEnemyDef& Shown = B.Enemies[FMath::Max(0, B.FindLocalEnemy(Own.Id, B.Maps[FMath::Clamp(HelpMap, 0, B.Maps.Num() - 1)]))];
			FScrapEnemyDef E = Shown;
			const FName Face = E.Id;
			E.Id = Own.Id;
			if (E.IsProp())
			{
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, TEXT("Not an enemy. Break it!"),
					FString::Printf(TEXT("%.0f health,  about %.0f a round"), E.HP, B.DataCentersPerRound), E.Description, 2);
				continue;
			}
			int32 First = B.Rounds.IndexOfByPredicate([&E](const FScrapRoundDef& R) { return R.Boss == E.Id || R.Enemies.Contains(E.Id); });
			int32 FromLevel = INDEX_NONE;
			for (int32 L = 0; L < B.DifficultyLevels.Num() && FromLevel == INDEX_NONE; ++L)
				if (const FScrapMiniBoss* M = B.DifficultyLevels[L].MiniBosses.FindByPredicate([&E](const FScrapMiniBoss& Mini) { return Mini.Enemy == E.Id; })) { FromLevel = L; First = M->Round - 1; }
			const bool bBoss = E.Brain == EScrapBrain::Boss;
			if (bBoss)
			{
				const int32 Level = B.DifficultyLevels.IndexOfByPredicate([&E](const FScrapLevelDef& L) { return L.Boss == E.Id; });
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, FString::Printf(TEXT("Final boss of difficulty %d"), Level + 1),
					FString::Printf(TEXT("%.0f health,  %.0f damage"), E.HP, E.Damage), E.Description, 4);
				continue;
			}
			if (E.Id == B.BanditEnemy)
			{
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, FString::Printf(TEXT("A rare visitor from round %d"), B.BanditFromRound),
					FString::Printf(TEXT("%.0f health,  carries %d bolts"), E.HP + E.HPPerRound * (B.BanditFromRound - 1), E.Bolts
						+ FMath::RoundToInt(B.BanditBoltsPerRound * B.BanditFromRound)), E.Description, 2);
				continue;
			}
			bool bNew = false;
			for (int32 L = 0; L < B.DifficultyLevels.Num() && FromLevel == INDEX_NONE && First == INDEX_NONE; ++L)
				if (const FScrapNewcomer* N = B.DifficultyLevels[L].Newcomers.FindByPredicate([&E](const FScrapNewcomer& O) { return O.Enemy == E.Id;
					})) { FromLevel = L; First = N->FromRound - 1; bNew = true; }
			Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, First == INDEX_NONE ? FString() : bNew
				? FString::Printf(TEXT("From round %d on difficulty %d"), First + 1, FromLevel + 1) : FromLevel != INDEX_NONE
					? FString::Printf(TEXT("Mini boss from difficulty %d"), FromLevel + 1)
						: FString::Printf(TEXT("First seen in round %d"), First + 1),
				FString::Printf(TEXT("%.0f health,  %.0f damage"), E.HP + E.HPPerRound * FMath::Max(0, First), E.Damage
					+ E.DamagePerRound * FMath::Max(0, First)), E.Description, E.bMiniBoss ? 3 : 1);
		}
		break;
	}

	if (bSearch && Count == 0) return SNew(SBox).Padding(FMargin(0, 60))
	[
		Label(FString::Printf(TEXT("Nothing is called \"%s\"."), *GiveSearch), 20, Soft, false)
	];
	return Grid;
}

/** Only the cards are made again, so the box you are typing in stays as it is. */
void SScrapRoot::SearchGive(const FString& Text)
{
	if (Page != EScrapPage::Give || !HelpList || Text == GiveSearch) return;
	GiveSearch = Text;
	for (const FString& Name : GiveNames) { Buttons.Remove(Name); Presses.Remove(Name); }
	FString Note;
	HelpList->ClearChildren();
	HelpList->AddSlot()[ BuildHelpCards(Note) ];
	HelpList->SetScrollOffset(0.f);
	ScrollGoal = -1.f;
}

/** Everything that can turn up in a run. It reads the same data as the game, so it is never out of date. */
TSharedRef<SWidget> SScrapRoot::BuildHelp()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const bool bGive = Page == EScrapPage::Give;
	const int32 NumTabs = UE_ARRAY_COUNT(HelpTabs) - (bGive ? NotGiven : 0); // nobody wants to be given an enemy
	HelpTab = FMath::Min(HelpTab, NumTabs - 1);
	FString Note;
	const TSharedRef<SWidget> Cards = BuildHelpCards(Note);
	const TSharedRef<SHorizontalBox> Tiers = SNew(SHorizontalBox);
	if (bGive)
	{
		SAssignNew(SearchBox, SEditableTextBox)
			.Text(FText::FromString(GiveSearch))
			.HintText(FText::FromString(TEXT("Search everything")))
			.Font(ScrapStyle::Font(15, true))
			.SelectAllTextWhenFocused(true)
			.OnTextChanged_Lambda([this](const FText& Typed) { SearchGive(Typed.ToString()); })
			.OnKeyDownHandler_Lambda([this](const FGeometry&, const FKeyEvent& Event)
			{
				if (Event.GetKey() != EKeys::Escape) return FReply::Unhandled();
				ClosePage(); // the box would keep this key for itself
				return FReply::Handled();
			})
			.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type How) { if (How == ETextCommit::OnEnter) FSlateApplication::Get()
				.SetKeyboardFocus(SharedThis(this)); });
		Fields.Add(TEXT("Search"), SearchBox);
		Tiers->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)[ SNew(SBox).WidthOverride(300)[ SearchBox.ToSharedRef() ] ];
		FString Guns;
		for (const FScrapOwnedWeapon& W : GetGame()->GetRun()->Weapons) if (const FScrapWeaponDef* D = B.FindWeapon(W.Id)) Guns += (Guns.IsEmpty()
			? TEXT("") : TEXT(",  ")) + D->DisplayName + TierName(W.Tier);
		Note = GiveNotice.IsEmpty() ? TEXT("Everything is free. If your weapon slots are full, a new weapon replaces your weakest one.") : GiveNotice;
		if (HelpTab == 0) Note += TEXT("\nYou have:  ") + Guns;
		if (HelpTab == 0)
			for (int32 T = 1; T <= UScrapRun::MaxTier; ++T)
				Tiers->AddSlot().AutoWidth().Padding(4, 0)
				[
					MakeButton(TEXT("Tier") + (T > 1 ? TierName(T) : FString(TEXT(" I"))), T == GiveTier, [this, T]() { SetGiveTier(T); }, true, 14,
						110)
				];
	}
	if (HelpTab == 1)
		for (int32 T = 0; T <= UScrapRun::MaxTier; ++T)
		{
			const int32 Many = B.Items.FilterByPredicate([T](const FScrapItemDef& I) { return T == 0 || I.Tier == T; }).Num();
			const FString Name = T == 0 ? FString(TEXT("All")) : FString(UScrapRun::RarityName(T));
			Tiers->AddSlot().AutoWidth().Padding(4, 0)
			[
				MakeButton(FString::Printf(TEXT("%s  %d"), *Name, Many), T == Rarity, [this, T]() { SetRarity(T); }, true, 14, 150, TEXT("Rarity ")
					+ Name)
			];
		}
	if (HelpTab == 6)
		for (int32 i = 0; i < UE_ARRAY_COUNT(GuideTabs); ++i)
			Tiers->AddSlot().AutoWidth().Padding(4, 0)
			[
				MakeButton(GuideTabs[i], i == GuideTab, [this, i]() { GuideTab = i; Rebuild(); }, true, 14, 172, TEXT("Guide ")
					+ FString(GuideTabs[i]))
			];
	FString PadHint;
	if (Controller->IsUsingPad() && !bGive)
		PadHint = TEXT("LB and RB switch tabs.") + FString(HelpTab == 6 ? TEXT("  Left and right switch pages.") : HelpTab == 1
			? TEXT("  Left and right switch rarity.") : HelpTab == 4 ? TEXT("  Left and right switch maps.") : TEXT(""))
				+ TEXT("  Up and down scroll.");
	const TSharedRef<SWidget> Above = HelpTab == 4 ? MapTabs(HelpMap, TEXT("Help ")) : StaticCastSharedRef<SWidget>(Tiers);
	const float Scroll = bKeepScroll && HelpList ? HelpList->GetScrollOffset() : 0.f;
	bKeepScroll = false;

	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < NumTabs; ++i)
		Tabs->AddSlot().AutoWidth().Padding(5, 0)[ MakeButton(HelpTabs[i], i == HelpTab, [this, i]() { TurnHelpTab(i - HelpTab); }, true, 15, 158) ];

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)
		[
			Label(Note, 15, bGive ? ScrapStyle::Cream : Soft, false, 1300.f)
		];
	if (bGive || HelpTab == 1 || HelpTab == 4 || HelpTab == 6) Middle->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Above ];
	Middle->AddSlot().FillHeight(1).HAlign(HAlign_Center)
	[
		SAssignNew(HelpList, SScrollBox).ScrollBarAlwaysVisible(true) + SScrollBox::Slot()[ Cards ]
	];
	const TSharedRef<SWidget> Result = Frame(bGive ? TEXT("GIVE ITEMS") : TEXT("HELP"), Tabs, SNew(SBox).HeightOverride(BodyHeight)
	[
		Middle
	], PadHint,
		MakeButton(bGive ? TEXT("Back") : TEXT("Close"), true, [this]() { ClosePage(); }, true, 20, 260), 0.88f);
	HelpList->SetScrollOffset(Scroll);
	return Result;
}

void SScrapRoot::Give(const FScrapOffer& Offer, const FString& Name)
{
	AScrapGameMode* Game = GetGame();
	if (!Game) return;
	const EScrapBuyResult Result = Game->Give(Offer);
	const bool bOk = Result == EScrapBuyResult::Bought || Result == EScrapBuyResult::Combined;
	const bool bTiered = Offer.Kind == EScrapOfferKind::Weapon;
	GiveNotice = !bOk ? TEXT("That did not work.") : Result == EScrapBuyResult::Combined ? Name + TEXT(": combined with the one you had.")
		: FString::Printf(TEXT("You got: %s%s"), *Name, bTiered ? *TierName(Offer.Tier) : TEXT(""));
	AScrapAudio::Play(Game, bOk ? "Buy" : "Deny");
	bKeepScroll = true;
	const bool bTyping = SearchBox && SearchBox->HasKeyboardFocus();
	Rebuild();
	if (bTyping) FSlateApplication::Get().SetKeyboardFocus(SharedThis(this)); // the box it was in is gone
}

void SScrapRoot::SetRarity(int32 Tier)
{
	Rarity = Tier;
	AScrapAudio::Play(Controller.Get(), "Hover");
	Rebuild();
}

void SScrapRoot::SetGiveTier(int32 Tier)
{
	GiveTier = Tier;
	bKeepScroll = true;
	Rebuild();
}

/** The list scrolls, so a controller walks it in order instead of looking for the closest button. */
bool SScrapRoot::OnGivePadKey(const FKey& Key, bool bRepeat)
{
	int32 Step = 0;
	if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) Step = -3;
	else if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) Step = 3;
	else if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) Step = -1;
	else if (Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right) Step = 1;
	if (Step != 0 && !GiveNames.IsEmpty())
	{
		const int32 At = GiveNames.Find(Selected);
		const int32 To = At == INDEX_NONE ? 0 : At + Step;
		if (!GiveNames.IsValidIndex(To)) return true;
		Selected = GiveNames[To];
		AScrapAudio::Play(Controller.Get(), "Hover");
		if (HelpList) HelpList->ScrollDescendantIntoView(FindButton(Selected), true, EDescendantScrollDestination::Center);
		return true;
	}
	if (bRepeat || FPlatformTime::Seconds() - OpenedAt < 0.4) return true;
	if (Key == EKeys::Gamepad_LeftShoulder) TurnHelpTab(-1);
	else if (Key == EKeys::Gamepad_RightShoulder) TurnHelpTab(1);
	else if ((Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top)
		&& HelpTab == 1) SetRarity((Rarity + 1) % (UScrapRun::MaxTier + 1));
	else if (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top) SetGiveTier(GiveTier % UScrapRun::MaxTier + 1);
	else if (Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right) ClosePage();
	else if (Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (!GiveNames.Contains(Selected)) Selected = DefaultButton();
		PressSelected();
	}
	return true;
}

TSharedRef<SWidget> SScrapRoot::BuildCheatWarning()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	return Dim(Panel(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)[ Label(TEXT("ENABLE CHEATS?"), 38, ScrapStyle::Orange) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			Label(TEXT("Achievements will be disabled, and this run will not count towards your stats. It cannot give you a win or a new best round."),
				18, ScrapStyle::Cream, false, 560.f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 24)
		[
			Label(TEXT("This cannot be undone for this run, even if you turn every cheat off again. Your next new run counts as normal."), 18,
				ScrapStyle::Gold, false, 560.f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Cancel"), false, [this]() { ClosePage(); }, true, 20, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Enable cheats"), true, [this, Game]() { if (!Game.IsValid()) return; Game->EnableCheats();
					OpenPage(EScrapPage::Cheats); }, true, 20, 240)
			]
		], 660, 30), 0.8f);
}

TSharedRef<SWidget> SScrapRoot::BuildCheats()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	auto Switch = [this](const FString& Name, bool bOn, TFunction<void()> Flip) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 20, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeButton(bOn ? TEXT("On") : TEXT("Off"), bOn, [this, Flip]() { Flip(); Rebuild(); }, true, 20, 160, Name)
			];
	};
	const TSharedRef<SUniformGridPanel> Levels = SNew(SUniformGridPanel).SlotPadding(2.f);
	for (int32 i = 0; i < (Game->GetMode() == EScrapMode::Rounds ? Game->GetRoundCount() : 0); ++i)
		Levels->AddSlot(i % 10, i / 10)
		[
			MakeButton(FString::FromInt(i + 1), i + 1 == Game->GetRound(), [Game, i]() { if (Game.IsValid()) Game->JumpToRound(i + 1); }, true, 14,
				0.f, FString::Printf(TEXT("Level %d"), i + 1))
		];
	const TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	const int32 Total = static_cast<int32>(EScrapStat::Count), Half = (Total + 2) / 2;
	for (int32 Start = 0; Start <= Total; Start += Half)
	{
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (int32 i = Start; i < FMath::Min(Total + 1, Start + Half); ++i)
		{
			const EScrapStat Stat = static_cast<EScrapStat>(i);
			const bool bLevel = i == Total; // one more row, for the clanker's own level
			const FString Name = bLevel ? FString(TEXT("Clanker level")) : UScrapRun::StatName(Stat);
			auto Nudge = [this, Game, Stat, bLevel](int32 Steps) { return [this, Game, Stat, bLevel,
				Steps]() { if (Game.IsValid() && bLevel) Game->SetLevel(Game->GetRun()->Level + Steps);
					else if (Game.IsValid()) Game->NudgeStat(Stat, Steps); Rebuild(); }; };
			TSharedPtr<SEditableTextBox> Field;
			SAssignNew(Field, SEditableTextBox)
				.Text(FText::FromString(FString::FromInt(bLevel ? Game->GetRun()->Level : FMath::RoundToInt(Game->GetRun()->GetStat(Stat)))))
				.Font(ScrapStyle::Font(16, true))
				.Justification(ETextJustify::Center)
				.SelectAllTextWhenFocused(true)
				.OnTextCommitted_Lambda([this, Game, Stat, bLevel](const FText& Typed, ETextCommit::Type How)
				{
					const FString Value = Typed.ToString().TrimStartAndEnd();
					if (How == ETextCommit::OnCleared || !Game.IsValid() || Game->GetPhase() == EScrapPhase::MainMenu) return;
					if (Value.IsNumeric() && bLevel) Game->SetLevel(FMath::RoundToInt(FCString::Atof(*Value)));
					else if (Value.IsNumeric()) Game->SetStat(Stat, FMath::RoundToFloat(FCString::Atof(*Value)));
					if (How != ETextCommit::OnEnter) return; // rebuilding now would swallow the click that ended the typing
					Rebuild();
					FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
				});
			Fields.Add(Name + TEXT(" value"), Field);
			List->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 15, ScrapStyle::Cream, false) ]
				+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("\u2013"), false, Nudge(-1), true, 14, 44, Name + TEXT(" -")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0)[ SNew(SBox).WidthOverride(84)[ Field.ToSharedRef() ] ]
				+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("+"), false, Nudge(1), true, 14, 44, Name + TEXT(" +")) ]
			];
		}
		Columns->AddSlot().FillWidth(1).Padding(Start > 0 ? FMargin(36, 0, 0, 0) : FMargin(0))[ List ];
	}

	return Frame(TEXT("CHEATS"), Line(TEXT("This run does not count towards your stats.")), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						Switch(TEXT("Unlimited money"), Game->HasFreeMoney(),
							[Game]() { if (Game.IsValid()) Game->SetFreeMoney(!Game->HasFreeMoney()); })
					]
					+ SHorizontalBox::Slot().FillWidth(1).Padding(36, 0, 0, 0)
					[
						Switch(TEXT("Unlimited health"), Game->HasNoDamage(),
							[Game]() { if (Game.IsValid()) Game->SetNoDamage(!Game->HasNoDamage()); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						Switch(TEXT("Infinite ammo"), Game->HasRapidFire(),
							[Game]() { if (Game.IsValid()) Game->SetRapidFire(!Game->HasRapidFire()); })
					]
					+ SHorizontalBox::Slot().FillWidth(1).Padding(36, 0, 0, 0)
					[
						MakeButton(TEXT("Give items"), true, [this]() { OpenPage(EScrapPage::Give); }, true, 18, 0.f)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
					[
						Label(Game->GetMode() == EScrapMode::Rounds ? TEXT("Jump to\nlevel")
							: TEXT("There are no levels to jump to in Never Ending mode"), 16, ScrapStyle::Cream, false)
					]
					+ SHorizontalBox::Slot().FillWidth(1)[ Levels ]
				], 860, 14)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Panel(Columns, 860, 16) ],
		TEXT("Infinite ammo makes every weapon fire as fast as it can. Levels start right away, with everything you own.\nClick a number to type your own, then press Enter. Changing your clanker level gives no upgrades."),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)
			[
				MakeButton(TEXT("Undo stat changes"), false, [this, Game]() { if (Game.IsValid()) Game->UndoStatCheats(); Rebuild(); }, true, 18, 260)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Done"), true, [this]() { ClosePage(); }, true, 20, 240) ],
		0.82f);
}
