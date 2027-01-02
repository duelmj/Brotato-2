#include "UI/SScrapRoot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapRun.h"
#include "ScrapSwarm.h"
#include "ScrapUpdate.h"
#include "ScrapSave.h"
#include "UI/SScrapHud.h"
#include "Styling/CoreStyle.h"
#include "UI/ScrapStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Layout/ArrangedChildren.h"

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

	/** Shrinks something that does not fit, instead of cutting it off. The engine's own SScaleBox now and then draws nothing at all. */
	class SFit : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFit) : _Align(VAlign_Center) {}
			SLATE_ARGUMENT(EVerticalAlignment, Align)
			SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			Align = Args._Align;
			bHasRelativeLayoutScale = true;
			ChildSlot[ Args._Content.Widget ];
		}

		virtual void OnArrangeChildren(const FGeometry& Area, FArrangedChildren& Out) const override
		{
			const TSharedRef<SWidget> Child = ChildSlot.GetWidget();
			const FVector2D Room = Area.GetLocalSize();
			FVector2D Wants = Child->GetDesiredSize();
			if (!Out.Accepts(Child->GetVisibility()) || Wants.X <= 0.f || Wants.Y <= 0.f) return;
			// Only look again when the room or what is in it has changed, and always start from the full size and only get smaller.
			// Otherwise something that just fits can flip between two sizes forever, which looks like shaking.
			if (!Room.Equals(LastRoom, 0.01) || !Wants.Equals(LastWants, 0.01) || Area.Scale != LastArea)
			{
				auto Measure = [&]() { Child->MarkPrepassAsDirty(); Child->SlatePrepass(Area.Scale * Scale); Wants = Child->GetDesiredSize(); };
				Scale = 1.f;
				Measure();
				Full = Wants;
				// Letters do not shrink by exactly the same amount as the room for them, and lines can break in another place, so it can take a few looks.
				for (int32 Try = 0; Try < 4; ++Try)
				{
					// Half a unit too much is only rounding.
					const float Best = FMath::FloorToFloat(FMath::Clamp(FMath::Min((Room.X + 0.5) / Wants.X, (Room.Y + 0.5) / Wants.Y), 0.05, 1.0) * 200.0) / 200.f;
					if (Best >= Scale) break;
					Scale = Best;
					Measure(); // now, or the first frame is wrong
				}
				LastRoom = Room;
				LastWants = Wants;
				LastArea = Area.Scale;
			}
			const FVector2D Spare = Room - Wants * Scale;
			Out.AddWidget(Area.MakeChild(Child, FVector2D(Spare.X * 0.5, Align == VAlign_Top ? 0.0 : Spare.Y * 0.5), Wants, Scale));
		}

		/** Asks for the room it needs at full size. If it asked for less once shrunk, the box around it would shrink too, and the two would chase each other. */
		virtual FVector2D ComputeDesiredSize(float LayoutScale) const override { return Scale < 1.f ? Full : SCompoundWidget::ComputeDesiredSize(LayoutScale); }

		/** Tells text what size it will be drawn at, or its lines keep the spacing of the full size and run into what is below. */
		virtual float GetRelativeLayoutScale(int32, float) const override { return Scale; }

	private:
		EVerticalAlignment Align = VAlign_Center;
		mutable float Scale = 1.f, LastArea = 0.f;
		mutable FVector2D LastRoom = FVector2D::ZeroVector, LastWants = FVector2D::ZeroVector, Full = FVector2D::ZeroVector;
	};

	TSharedRef<SWidget> Fit(TSharedRef<SWidget> Content, EVerticalAlignment Align)
	{
		return SNew(SFit).Align(Align)[ Content ];
	}

	/** The View button of an Xbox controller: two squares, one on top of the other. */
	class SViewIcon : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SViewIcon) : _Size(22.f) {}
			SLATE_ARGUMENT(float, Size)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Size = Args._Size; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const float A = Size * 0.08f, B = Size * 0.62f, C = Size * 0.36f, D = Size * 0.92f;
			// The square behind stops where the one in front covers it.
			const TArray<FVector2f> Behind = { { C, B }, { A, B }, { A, A }, { B, A }, { B, C } }, Front = { { C, C }, { D, C }, { D, D }, { C, D }, { C, C }, { D, C } };
			for (const TArray<FVector2f>& Lines : { Behind, Front }) FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Lines, ESlateDrawEffect::None, ScrapStyle::Cream, true, Size * 0.11f);
			return Layer;
		}
	private:
		float Size = 22.f;
	};

	/** How a stat compares with winning builds: a green dot, a red arrow down or a green arrow up. */
	class SGoalMark : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGoalMark) : _Way(0) {}
			SLATE_ARGUMENT(int32, Way)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Way = Args._Way; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			if (Way == 0)
			{
				static const FSlateRoundedBoxBrush Dot(FLinearColor::White, 5.f);
				FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(10.f, 10.f), FSlateLayoutTransform(FVector2f(1.f, 1.f))), &Dot, ESlateDrawEffect::None, ScrapStyle::Green);
				return Layer;
			}
			auto At = [this](float X, float Y) { return FVector2f(Size * X, Size * (Way > 0 ? Y : 1.f - Y)); };
			const TArray<FVector2f> Shaft = { At(0.5f, 0.95f), At(0.5f, 0.12f) }, Head = { At(0.14f, 0.5f), At(0.5f, 0.1f), At(0.86f, 0.5f) };
			for (const TArray<FVector2f>& Lines : { Shaft, Head }) FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Lines, ESlateDrawEffect::None, Way > 0 ? ScrapStyle::Green : ScrapStyle::Red, true, 2.4f);
			return Layer;
		}
	private:
		static constexpr float Size = 12.f;
		int32 Way = 0;
	};

	/** A line of text for the row under a title. */
	TSharedRef<SWidget> Line(const FString& Text, int32 Size = 17)
	{
		return Label(Text, Size, ScrapStyle::Cream, false);
	}

	const FLinearColor Soft = ScrapStyle::Cream.CopyWithNewOpacity(0.75f);
	constexpr float BodyHeight = 638.f; // the room between the rows at the top and the bottom

	const TCHAR* ChargeSpeed(const FScrapSpecialDef& S) { return S.ChargeScale > 1.05f ? TEXT("Charges slowly") : S.ChargeScale < 0.95f ? TEXT("Charges quickly") : TEXT("Charges at normal speed"); }

	TSharedRef<SWidget> Picture(const FString& Name, float Height)
	{
		if (!Name.StartsWith(TEXT("Lucky_"))) return SNew(SImage).Image(ScrapStyle::Picture(Name, Height));
		// The stat, with a lucky clover in the corner.
		return SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SImage).Image(ScrapStyle::Picture(TEXT("Stat_") + Name.RightChop(6), Height)) ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[ SNew(SImage).Image(ScrapStyle::Picture(TEXT("Stat_Luck"), Height * 0.5f)) ];
	}

	/** A picture on a soft glow in the color of its rarity. The glow takes no extra room. */
	TSharedRef<SWidget> Glowing(const FString& Name, float Height, int32 Tier)
	{
		const FLinearColor Shine = Tier > 1 ? ScrapStyle::Tier(Tier).CopyWithNewOpacity(0.75f) : FLinearColor(0.55f, 0.58f, 0.66f, 0.28f);
		return SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(-Height * 0.45f))[ SNew(SImage).Tag("Glow").Image(ScrapStyle::Picture(TEXT("Glow"), Height * 1.9f)).ColorAndOpacity(Shine) ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(Name, Height) ];
	}

	const TCHAR* const AwardTabs[] = { TEXT("Achievements"), TEXT("Win badges"), TEXT("Records"), TEXT("Lifetime stats") };
	FString AwardButton(int32 Tab) { return TEXT("Tab ") + FString(AwardTabs[Tab]); }

	/** A win badge, or its shadow while it has not been earned. */
	TSharedRef<SWidget> Badge(FName Difficulty, float Size, bool bEarned)
	{
		return SNew(SImage).Image(ScrapStyle::Picture(TEXT("Badge_") + Difficulty.ToString(), Size)).ColorAndOpacity(bEarned ? FLinearColor::White : FLinearColor(0.12f, 0.12f, 0.15f, 0.7f));
	}

	TSharedRef<SWidget> BadgeRow(FName Character, float Size)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const FScrapLevelDef& L : UScrapBalance::Get().DifficultyLevels) Row->AddSlot().AutoWidth().Padding(1, 0)[ Badge(L.Id, Size, UScrapSave::Get().GetWins(UScrapSave::LevelKey(L.Id, UScrapSave::Get().PickedMap), Character) > 0) ];
		return Row;
	}

	/** Items show the first good thing they do. */
	FString StatPicture(const TArray<FScrapStatMod>& Mods)
	{
		const FScrapStatMod* Good = Mods.FindByPredicate([](const FScrapStatMod& M) { return UScrapRun::IsGood(M.Stat, M.Amount); });
		return Good ? TEXT("Stat_") + StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Good->Stat)) : FString();
	}

	FString ItemPicture(const FScrapItemDef& I)
	{
		if (!I.Picture.IsEmpty()) return I.Picture;
		if (I.Perk != EScrapPerk::None) return TEXT("Stat_") + StaticEnum<EScrapPerk>()->GetNameStringByValue(static_cast<int64>(I.Perk));
		if (I.Mods.IsEmpty() && I.IsBuild()) return StatPicture(I.ForMods.IsEmpty() ? I.FromMods : I.ForMods);
		if (I.Mods.IsEmpty() && !I.RoundMods.IsEmpty()) return StatPicture(I.RoundMods);
		return I.IsLucky() ? TEXT("Lucky_") + StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(I.LuckStat)) : StatPicture(I.Mods);
	}

	FString WeaponEffect(const FScrapWeaponDef& W, int32 Tier)
	{
		const float Damage = UScrapRun::WeaponDamage(W, Tier);
		FString Effect = W.Pellets > 1 ? FString::Printf(TEXT("%.0f damage x %d"), Damage, W.Pellets) : Damage < 10.f ? FString::Printf(TEXT("%.1f damage"), Damage) : FString::Printf(TEXT("%.0f damage"), Damage);
		Effect += FString::Printf(TEXT("\n%.1f %s a second"), 1.f / W.Cooldown, W.IsMelee() ? TEXT("swings") : TEXT("shots"));
		if (W.IsMelee()) Effect += W.Melee == EScrapMelee::Swing ? TEXT("\nSweeps in front of you") : W.Melee == EScrapMelee::Thrust ? TEXT("\nStabs in a line") : W.Melee == EScrapMelee::Slam ? TEXT("\nSmashes the ground") : TEXT("\nHits all around you");
		if (W.Bounces > 0) Effect += FString::Printf(TEXT("\nBounces to %d more"), W.Bounces);
		if (W.Slow > 0) Effect += TEXT("\nSlows them down");
		if (W.ExplosionRadius > 0) Effect += TEXT("\nExplodes");
		if (W.Chains > 0) Effect += FString::Printf(TEXT("\nJumps to %d more"), W.Chains);
		if (W.BurnPerSecond > 0) Effect += TEXT("\nSets things on fire");
		if (W.Homing > 0) Effect += TEXT("\nSeeks targets in overhead");
		if (W.Pierce > 20) Effect += TEXT("\nHits all in reach");
		else if (W.Pierce > 0) Effect += FString::Printf(TEXT("\nPierces %d"), W.Pierce);
		return Effect;
	}

	/** Each class of weapon has its own color wherever it is named. */
	FLinearColor SetColor(FName Id)
	{
		static const FLinearColor Colors[] = { FLinearColor(0.25f, 0.75f, 1.f), FLinearColor(1.f, 0.78f, 0.12f), FLinearColor(1.f, 0.3f, 0.12f), FLinearColor(0.55f, 1.f, 0.2f), FLinearColor(1.f, 0.35f, 0.55f), FLinearColor(0.72f, 0.45f, 1.f), FLinearColor(1.f, 0.55f, 0.15f), FLinearColor(0.2f, 0.95f, 0.75f), FLinearColor(0.75f, 0.75f, 0.85f) };
		return Colors[FMath::Max(0, UScrapBalance::Get().Sets.IndexOfByPredicate([Id](const FScrapSetDef& S) { return S.Id == Id; })) % UE_ARRAY_COUNT(Colors)];
	}

	/** Every class of weapon has a picture of its own. */
	const FSlateBrush* SetPicture(const FScrapSetDef& Set, int32 Size) { return ScrapStyle::Picture(TEXT("Set_") + Set.Id.ToString(), Size); }

	/** A class as a badge: its picture, its name, how many you hold and what that gives. */
	TSharedRef<SWidget> SetBadge(const FScrapSetDef& Set, const FString& Count, const FString& Bonus, int32 Size, bool bStrong = true)
	{
		const FLinearColor Color = SetColor(Set.Id), Text = FMath::Lerp(Color, FLinearColor::White, 0.35f).CopyWithNewOpacity(bStrong ? 1.f : 0.65f);
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)[ SNew(SImage).Image(SetPicture(Set, Size + 5)).ColorAndOpacity(FLinearColor(1, 1, 1, bStrong ? 1.f : 0.5f)) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Set.DisplayName, Size, Text) ];
		// What it costs is red.
		const TSharedRef<SHorizontalBox> Bonuses = SNew(SHorizontalBox);
		TArray<FString> Parts;
		Bonus.ParseIntoArray(Parts, TEXT(", "));
		for (const FString& Part : Parts) Bonuses->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[ Label(Part, Size, !bStrong ? ScrapStyle::Muted : Part.StartsWith(TEXT("-")) ? FLinearColor(1.f, 0.42f, 0.35f) : ScrapStyle::Green) ];
		if (!Count.IsEmpty()) Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)[ Label(Count, Size, bStrong ? ScrapStyle::Cream : ScrapStyle::Muted) ];
		if (!Bonus.IsEmpty()) Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(7, 0, 0, 0)[ Bonuses ];
		return SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(Color * 0.16f).CopyWithNewOpacity(bStrong ? 0.95f : 0.45f)).Padding(FMargin(6, 2))[ Row ];
	}

	/** A class under your weapons, without words: its picture, how many you hold, and a picture and an amount for each stat it changes. */
	TSharedRef<SWidget> SetChip(const FScrapSetDef& Set, const UScrapRun& Run, int32 Size)
	{
		const int32 Have = Run.GetSetCount(Set.Id);
		const bool bWorks = Have >= 2;
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)[ SNew(SImage).Image(SetPicture(Set, Size + 9)).ColorAndOpacity(FLinearColor(1, 1, 1, bWorks ? 1.f : 0.5f)) ];
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Label(FString::Printf(TEXT("%d/6"), FMath::Min(Have, 6)), Size, bWorks ? ScrapStyle::Cream : ScrapStyle::Muted) ];
		if (bWorks) // one weapon gives nothing yet
		for (const FScrapStatMod& M : Set.Mods)
		{
			FScrapStatMod Shown = M;
			Shown.Amount = UScrapRun::IsGood(M.Stat, 1.f) ? 1.f : -1.f; // the picture of a stat is the same either way
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 3, 0)[ SNew(SImage).Image(ScrapStyle::Picture(StatPicture({ Shown }), Size + 3))];
			const float Amount = M.Amount * FMath::Min(Have - 1, 5) * Run.GetCharacter().SetScale;
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Label(FString::Printf(TEXT("%+g%s"), FMath::RoundToFloat(Amount * 10.f) / 10.f, UScrapRun::StatName(M.Stat).StartsWith(TEXT("%")) ? TEXT("%") : TEXT("")), Size, UScrapRun::IsGood(M.Stat, M.Amount) ? ScrapStyle::Green : FLinearColor(1.f, 0.42f, 0.35f)) ];
		}
		return SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(SetColor(Set.Id) * 0.16f).CopyWithNewOpacity(bWorks ? 0.95f : 0.45f)).Padding(FMargin(8, 1))[ Row ];
	}

	/** The classes of one weapon side by side. With a run, it shows how many you hold already. */
	TSharedRef<SWidget> SetBadges(const FScrapWeaponDef& W, const UScrapRun* Run, int32 Size)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const FName& Id : W.Sets)
			if (const FScrapSetDef* Set = UScrapBalance::Get().FindSet(Id))
			{
				const int32 Have = Run ? Run->GetSetCount(Id) : 0;
				Row->AddSlot().AutoWidth().Padding(2, 0)[ SetBadge(*Set, Have > 0 ? FString::Printf(TEXT("%d"), Have) : FString(), FString(), Size) ];
			}
		return Row;
	}

	/** What a weapon does that numbers do not show. */
	FString WeaponExtras(const FScrapWeaponDef& W, int32 Tier, const UScrapRun* Run = nullptr)
	{
		TArray<FString> Out;
		if (W.IsMelee() && W.Turret <= 0) Out.Add(W.Melee == EScrapMelee::Swing ? TEXT("Sweeps in front") : W.Melee == EScrapMelee::Thrust ? TEXT("Stabs in a line") : W.Melee == EScrapMelee::Slam ? TEXT("Smashes the ground") : TEXT("Hits all around you"));
		if (W.Turret > 0)
		{
			static const TCHAR* const Kinds[] = { TEXT("Builds a turret"), TEXT("Builds a flame turret"), TEXT(""), TEXT("Builds a laser turret"), TEXT("Builds a rocket turret") };
			Out.Add(Kinds[static_cast<int32>(UScrapRun::TurretOfTier(Tier))]);
		}
		if (W.MineSeconds > 0) Out.Add(FString::Printf(TEXT("Leaves a mine every %.1f s"), UScrapRun::MineWait(W, Tier)));
		if (W.SecondHit > 1.f) Out.Add(W.SecondHit == 2.f ? FString(TEXT("Every 2nd hit on the same enemy does double")) : FString::Printf(TEXT("Every 2nd hit on the same enemy does x%g"), W.SecondHit));
		if (W.WaveTier > 0 && Tier >= W.WaveTier) Out.Add(TEXT("Pushes and slows everyone around"));
		if (W.ExplosionRadius > 0) Out.Add(TEXT("Explodes"));
		if (W.BurnPerSecond > 0 || W.GroundFire > 0) Out.Add(TEXT("Sets fires"));
		if (W.Slow > 0) Out.Add(TEXT("Slows"));
		if (W.Chains > 0) Out.Add(FString::Printf(TEXT("Jumps to %d more"), W.Chains));
		if (W.Bounces > 0) Out.Add(FString::Printf(TEXT("Bounces to %d more"), W.Bounces));
		const int32 Pierce = W.Pierce + (Run && !W.IsMelee() ? FMath::Max(0, FMath::RoundToInt(Run->GetStat(EScrapStat::Pierce))) : 0);
		if (W.Pierce > 20) Out.Add(TEXT("Pierces everything"));
		else if (Pierce > 0 && W.ExplosionRadius <= 0)
		{
			const float Loss = Run ? Run->GetPierceLoss(W) : W.PierceLoss;
			Out.Add(FString::Printf(TEXT("Pierces %d"), Pierce) + (Loss > 0.f ? FString::Printf(TEXT(" (-%.0f%% each)"), Loss) : TEXT(" at full damage")));
		}
		if (W.Homing > 0) Out.Add(TEXT("Seeks targets in overhead"));
		return FString::Join(Out, TEXT(",  "));
	}

	/** The numbers of a weapon as a little table. With a run, they count your stats, and green or red is better or worse than the weapon by itself. */
	TSharedRef<SWidget> WeaponTable(const FScrapWeaponDef& W, int32 Tier, float Width, int32 Size, EHorizontalAlignment ExtrasAt = HAlign_Center, const UScrapRun* Run = nullptr)
	{
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		auto Add = [&](const TCHAR* Image, const TCHAR* Name, const FString& Value, const FLinearColor& Color)
		{
			Rows->AddSlot().AutoHeight().Padding(0, 1)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(Size + 12)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ Picture(Image, Size + 4) ] ] ]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, Size, Soft, false) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Value, Size, Color) ]
			];
		};
		const float Base = UScrapRun::WeaponDamage(W, Tier), Damage = Run ? Run->GetWeaponDamage(W, Tier) : Base, Rate = Run ? Run->GetWeaponRate(W) : 1.f / W.Cooldown, PerSecond = Damage * W.Pellets * Rate;
		const float Crit = FMath::Clamp(W.CritChance + (Run ? Run->GetStat(EScrapStat::CritChance) : 0.f), 0.f, 100.f), Reach = Run ? Run->GetWeaponReach(W) : W.Range;
		auto Shade = [](float Now, float Was) { return Now > Was * 1.005f ? ScrapStyle::Green : Now < Was * 0.995f ? ScrapStyle::Red : ScrapStyle::Cream; };
		const FString One = Damage < 10.f ? FString::Printf(TEXT("%.1f"), Damage) : FString::Printf(TEXT("%.0f"), Damage);
		Add(TEXT("Stat_Damage"), TEXT("Damage"), W.Pellets > 1 ? FString::Printf(TEXT("%s x %d"), *One, W.Pellets) : One, Shade(Damage, Base));
		Add(TEXT("Stat_AttackSpeed"), TEXT("Attack speed"), FString::Printf(TEXT("%.1f / sec"), Rate), Shade(Rate, 1.f / W.Cooldown));
		Add(TEXT("Stat_BigGame"), TEXT("Damage per second"), FString::Printf(TEXT("%.0f"), PerSecond), ScrapStyle::Gold);
		Add(TEXT("Stat_CritChance"), TEXT("Crit"), Crit > 0.f ? FString::Printf(TEXT("%.0f%%  x%g"), Crit, W.CritMultiplier) : FString(TEXT("None")), Shade(Crit, W.CritChance));
		Add(TEXT("Stat_Range"), TEXT("Range"), FString::Printf(TEXT("%.0f"), Reach), Shade(Reach, W.Range));
		// How much of your points each hit gets.
		const TSharedRef<SHorizontalBox> Shares = SNew(SHorizontalBox);
		for (const FScrapStatMod& M : W.Shares)
		{
			Shares->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 2, 0)[ Label(FString::Printf(TEXT("%.0f%%"), UScrapRun::WeaponShare(W, Tier, M.Stat)), Size, ScrapStyle::Cream) ];
			Shares->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Picture(StatPicture({ M }), Size + 4) ];
		}
		Rows->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(Size + 12) ]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(TEXT("Uses"), Size, Soft, false) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Shares ]
		];
		if (const FString Extras = WeaponExtras(W, Tier, Run); !Extras.IsEmpty()) Rows->AddSlot().AutoHeight().HAlign(ExtrasAt).Padding(0, 3, 0, 0)[ Label(Extras, Size, ScrapStyle::Teal, true, Width) ];
		return SNew(SBox).WidthOverride(Width)[ Rows ];
	}

	/** 1,234, then 12.3k, then 123k, so it always fits. */
	FString Amount(double Value) { return Value >= 99950.0 ? FString::Printf(TEXT("%.0fk"), Value / 1000.0) : Value >= 10000.0 ? FString::Printf(TEXT("%.1fk"), Value / 1000.0) : FText::AsNumber(FMath::RoundToInt(Value)).ToString(); }

	FString SpecialEffect(const FScrapSpecialDef& S)
	{
		switch (S.Kind)
		{
		case EScrapSpecial::Bomb: return TEXT("Heavy damage to everything on\nscreen. Small ones are scrapped");
		case EScrapSpecial::Shield: return FString::Printf(TEXT("Take no damage\nfor %.0f seconds"), S.Duration);
		case EScrapSpecial::Speed: return FString::Printf(TEXT("+%.0f%% move speed\nfor %.0f seconds"), S.Power, S.Duration);
		case EScrapSpecial::Stun: return FString::Printf(TEXT("Freezes all but the boss\nfor %.0f seconds"), S.Duration);
		default: return FString::Printf(TEXT("+%.0f%% attack speed\nfor %.0f seconds"), S.Power, S.Duration);
		}
	}

	FString StatId(EScrapStat Stat) { return StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Stat)); }

	/** The word MAX, for a stat that cannot do any more. */
	TSharedRef<SWidget> MaxBadge() { return SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(ScrapStyle::Gold).Padding(FMargin(6, 0))[ Label(TEXT("MAX"), 11, ScrapStyle::Ink) ]; }

	/** Something with a line under it about the part that would be wasted. */
	TSharedRef<SWidget> WithWarning(TSharedRef<SWidget> What, const FString& Warning, int32 Size, float Wrap)
	{
		if (Warning.IsEmpty()) return What;
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ What ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.35f, 0.09f, 0.01f, 0.95f)).Padding(FMargin(8, 3))[ Label(Warning, Size, ScrapStyle::Gold, true, Wrap - 16.f) ] ];
	}

	/** Which of your items turn these stats into the ones in Links. */
	TArray<const FScrapItemDef*> LinkSource(const UScrapRun& Run, const TArray<FScrapStatMod>& Mods, const TArray<FScrapStatMod>& Links)
	{
		TArray<const FScrapItemDef*> Out;
		for (const TPair<FName, int32>& Own : Run.Items)
			if (const FScrapItemDef* I = Own.Value > 0 ? UScrapBalance::Get().FindItem(Own.Key) : nullptr; I && !I->FromMods.IsEmpty())
				if (Mods.ContainsByPredicate([I](const FScrapStatMod& M) { return M.Stat == I->FromStat; }) && Links.ContainsByPredicate([I](const FScrapStatMod& L) { return I->FromMods.ContainsByPredicate([&L](const FScrapStatMod& M) { return M.Stat == L.Stat; }); }))
					Out.Add(I);
		return Out;
	}

	/** Something with a line under it for every other stat that would change too, and right beside each, in a box of its own, the item of yours that causes it. */
	TSharedRef<SWidget> WithLinks(TSharedRef<SWidget> What, const TArray<FScrapStatMod>& Links, int32 Size, const TArray<const FScrapItemDef*>& Source)
	{
		if (Links.IsEmpty()) return What;
		// One has room for its name. More of them stand side by side, two in a row, with only a picture and the amount.
		const bool bNamed = Links.Num() == 1;
		TSharedPtr<SHorizontalBox> Side;
		int32 Done = 0;
		const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ What ];
		for (const FScrapStatMod& M : Links)
		{
			const FScrapStatMod Any[] = { M };
			FScrapStatMod Shown = M;
			Shown.Amount = FMath::Max(1.f, FMath::Abs(M.Amount)) * (UScrapRun::IsGood(M.Stat, 1.f) ? 1.f : -1.f); // the picture of a stat is the same either way
			if (Done++ % 2 == 0) Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 3, 0, 0)[ SAssignNew(Side, SHorizontalBox) ];
			Side->AddSlot().AutoWidth().VAlign(VAlign_Fill).Padding(3, 0, 2, 0)
			[
				SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f)).VAlign(VAlign_Center).Padding(FMargin(8, 2))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)[ Picture(StatPicture({ Shown }), Size + 5) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(bNamed ? UScrapRun::DescribeMods({ Any[0] }) : FString::Printf(TEXT("%+g%s"), FMath::RoundToFloat(M.Amount * 10.f) / 10.f, UScrapRun::StatName(M.Stat).StartsWith(TEXT("%")) ? TEXT("%") : TEXT("")), Size, M.Amount == 0.f ? ScrapStyle::Muted : UScrapRun::IsGood(M.Stat, M.Amount) ? ScrapStyle::Green : FLinearColor(1.f, 0.32f, 0.25f)) ]
				]
			];
			const TSharedRef<SHorizontalBox> Causes = SNew(SHorizontalBox);
			for (const FScrapItemDef* I : Source)
				if (I->FromMods.ContainsByPredicate([&M](const FScrapStatMod& F) { return F.Stat == M.Stat; })) Causes->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Picture(ItemPicture(*I), Size + 11) ];
			if (Causes->NumSlots() > 0)
				Side->AddSlot().AutoWidth().VAlign(VAlign_Fill).Padding(0, 0, 3, 0)[ SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.3f, 0.3f, 0.34f, 0.6f)).VAlign(VAlign_Center).Padding(FMargin(4, 1))[ Causes ] ];
		}
		return Lines;
	}

	/** What a stat does, in plain words. */
	FString StatHelp(EScrapStat Stat)
	{
		switch (Stat)
		{
		case EScrapStat::MaxHP: return TEXT("Your health. At 0 you are scrapped.");
		case EScrapStat::Regen: return TEXT("Health you get back all the time during a round. Every 10 HP Regen is 1 HP a second.");
		case EScrapStat::LifeSteal: return FString::Printf(TEXT("The chance that a hit gives you 1 HP back, up to %d HP a second."), UScrapRun::MaxLeechPerSecond);
		case EScrapStat::Damage: return TEXT("Makes all your weapons hit harder, after everything else is added up. Chickens get half of it. Turrets, mines and other gadgets get nothing.");
		case EScrapStat::AttackSpeed: return TEXT("How fast your weapons attack.");
		case EScrapStat::CritChance: return TEXT("The chance of a critical hit. It is added to the crit chance of each weapon.");
		case EScrapStat::Range: return TEXT("How far your weapons reach. Melee weapons get half of it.");
		case EScrapStat::Armor: return TEXT("Takes a part off every hit. Each point adds a little less than the one before. Below 0 you take more damage.");
		case EScrapStat::Dodge: return TEXT("The chance that a hit misses you.");
		case EScrapStat::Speed: return TEXT("How fast you move.");
		case EScrapStat::Magnet: return TEXT("How far away you pick up bolts, and the chance that a dropped bolt flies to you from anywhere. At 100% they all do.");
		case EScrapStat::Luck: return TEXT("Better rarities in the shop and at level ups, and more drops.");
		case EScrapStat::Salvage: return TEXT("Bolts you are paid when a round ends.");
		case EScrapStat::Harvest: return TEXT("The share of the bolts left on the floor that you get when a round ends.");
		case EScrapStat::Melee: return TEXT("Added to each hit of your weapons, as far as they use it. Their cards show how much, and it grows with their tier. % Damage comes on top. Mostly for melee weapons.");
		case EScrapStat::Ranged: return TEXT("Added to each hit of your weapons, as far as they use it. Their cards show how much, and it grows with their tier. % Damage comes on top. Mostly for guns.");
		case EScrapStat::Fire: return TEXT("Added to each hit of weapons that use it, and to everything of yours that burns: fires, footprints and glowing.");
		case EScrapStat::Engineering: return TEXT("Turrets and mines grow with this and nothing else. Blades, shells, zaps and traps get some of it, and so do a few weapons.");
		case EScrapStat::Volatile: return TEXT("The chance that an enemy explodes when it is scrapped, which hurts the ones around it.");
		case EScrapStat::Explosive: return TEXT("Makes all your explosions stronger, on top of Damage.");
		case EScrapStat::Pierce: return TEXT("How many more enemies each shot goes through.");
		case EScrapStat::ExtraLives: return TEXT("Brings you back with full health when you get scrapped. Works once a run.");
		case EScrapStat::EnemyDamage: return TEXT("Changes how hard enemies hit you. Lower is better.");
		default: return FString();
		}
	}

	/** What the number means right now, for stats where it is not obvious. */
	FString StatNow(const UScrapRun& Run, EScrapStat Stat)
	{
		const float Taken = 100.f * (1.f - Run.GetDamageTakenMultiplier());
		switch (Stat)
		{
		case EScrapStat::MaxHP: return FString::Printf(TEXT("You have %.0f of %.0f HP."), FMath::CeilToFloat(Run.HP), Run.GetMaxHP());
		case EScrapStat::Regen: return FString::Printf(TEXT("Now: %.1f HP back every second."), FMath::Max(0.f, Run.GetStat(Stat)) / 10.f);
		case EScrapStat::Damage: return FString::Printf(TEXT("Now: %.2f times the normal damage."), FMath::Max(0.1f, 1.f + Run.GetStat(Stat) / 100.f));
		case EScrapStat::AttackSpeed: return FString::Printf(TEXT("Now: %.2f times as fast."), FMath::Max(0.25f, 1.f + Run.GetStat(Stat) / 100.f));
		case EScrapStat::Armor: return FString::Printf(TEXT("Now: hits do %.0f%% %s damage."), FMath::Abs(Taken), Taken < 0.f ? TEXT("more") : TEXT("less"));
		case EScrapStat::EnemyDamage: return FString::Printf(TEXT("Now: enemies do %.0f%% of their damage."), 100.f * Run.GetEnemyDamageMultiplier());
		default: return FString();
		}
	}

	FString ClankerEffects(const FScrapCharacterDef& Chosen)
	{
		const UScrapBalance& B = UScrapBalance::Get();
		FString Effects = UScrapRun::DescribeMods(Chosen.Mods);
		if (Chosen.MaxWeapons > 0) Effects += FString::Printf(TEXT("\n%s %d weapons"), Chosen.MaxWeapons > B.MaxWeapons ? TEXT("Holds up to") : TEXT("Only holds"), Chosen.MaxWeapons);
		if (!Chosen.WeaponMods.IsEmpty()) Effects += TEXT("\nFor every weapon held:\n") + UScrapRun::DescribeMods(Chosen.WeaponMods);
		if (Chosen.SetScale != 1.f) Effects += FString::Printf(TEXT("\nWeapon set bonuses x%.0f"), Chosen.SetScale);
		if (Chosen.ArenaScale != 1.f) Effects += FString::Printf(TEXT("\nThe arena is %.0f%% %s"), 100.f * FMath::Abs(Chosen.ArenaScale - 1.f), Chosen.ArenaScale > 1.f ? TEXT("bigger") : TEXT("smaller"));
		if (Chosen.ChickenFavor > 1.f) Effects += TEXT("\nThe shop has more\nfor its chicken");
		if (Chosen.bNoWeapons) Effects += TEXT("\nCannot hold any weapons");
		if (Chosen.MaxDodge > 0.f) Effects += FString::Printf(TEXT("\nDodge counts up to %.0f%%, not %.0f%%"), Chosen.MaxDodge, UScrapBalance::Get().MaxDodge);
		if (Chosen.TurretSpread != 1.f) Effects += TEXT("\nIts turrets stand close together");
		if (Chosen.bStandToAttack) Effects += TEXT("\nCannot attack while moving");
		if (Chosen.HurtBlast > 0.f) Effects += FString::Printf(TEXT("\nExplodes when hurt for %.0f damage,\n+%.0f per 1%% Damage, max every %.1f s"), Chosen.HurtBlast, Chosen.HurtBlastPerDamage, Chosen.HurtBlastSeconds);
		if (Chosen.RegenScale != 1.f) Effects += FString::Printf(TEXT("\nGains %.0f%% more HP regen\nfrom items and level ups"), 100.f * (Chosen.RegenScale - 1.f));
		if (Chosen.bMeleeOnly) Effects += TEXT("\nThe shop only offers it\nmelee weapons");
		for (const FScrapPerkMod& P : Chosen.Perks) Effects += TEXT("\n") + UScrapRun::DescribePerk(P.Perk, P.Amount);
		for (const FName& Id : Chosen.StartingItems) if (const FScrapItemDef* I = B.FindItem(Id)) Effects += TEXT("\nOwns: ") + I->DisplayName;
		Effects.TrimStartAndEndInline();
		if (Chosen.StartingBolts > 0) Effects += FString::Printf(TEXT("\nStarts with %d bolts"), Chosen.StartingBolts);
		return Effects;
	}

	const TCHAR* const HelpTabs[] = { TEXT("Weapons"), TEXT("Items"), TEXT("Specials"), TEXT("Weapon sets"), TEXT("Evil clankers"), TEXT("Clankers"), TEXT("Strategy guide") };
	constexpr int32 NotGiven = 4; // the last tabs are only for reading: sets, both kinds of clankers and the guide

	const TCHAR* const GuideTabs[] = { TEXT("Quick advice"), TEXT("Difficulties"), TEXT("Best plans"), TEXT("Weapons ranked"), TEXT("Items ranked"), TEXT("Specials and sets"), TEXT("Maps and enemies") };
	const TCHAR* const GuideNotes[] = {
		TEXT("What worked best over thousands of runs played by the test bot. It aims perfectly, so expect to win less often than it does."),
		TEXT("A good bot played difficulties 1 and 2, and an expert one played 3 to 5. The hard ones are meant to take several tries."),
		TEXT("The two plans that got each clanker furthest. Each plan was only tried a few times, so read them as hints."),
		TEXT("Best first. Half of a grade comes from short tests with only that weapon, and half from how often long runs with it were won."),
		TEXT("Each item tested by itself, best first. Grade S is worth buying in almost any run. A low grade can still be right for the build it is made for."),
		TEXT("After round 10 you choose one of three specials. Two or more weapons from a set give a bonus that grows with each one."),
		TEXT("The five evil clankers that did the most damage on each map, and how to deal with them.") };
	struct FGuideCard { int32 Section; const TCHAR* Image; const TCHAR* Name; const TCHAR* Kind; const TCHAR* Text; const TCHAR* Foot; int32 Tier; const TCHAR* Id; };
	const FGuideCard GuideCards[] = {
#include "ScrapGuideText.inl"
	};

	const TCHAR* Numerals[] = { TEXT(""), TEXT(" II"), TEXT(" III"), TEXT(" IV") };
	FString TierName(int32 Tier) { return Numerals[FMath::Clamp(Tier - 1, 0, 3)]; }
}

FString SScrapRoot::PictureOfItem(const FScrapItemDef& Item) { return ItemPicture(Item); }

void SScrapRoot::Construct(const FArguments& Args)
{
	Controller = Args._Controller;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			// The HUD makes way for full screens, or it shows through behind their titles.
			SNew(SBox).Visibility_Lambda([this]() { const AScrapGameMode* G = GetGame(); return G && G->GetPhase() == EScrapPhase::Combat && (Page != EScrapPage::None || Controller->IsPauseMenuOpen()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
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
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([this]() { return FMargin(TipAt.X, TipAt.Y, 0, 0); }))
		[ SNew(SDPIScaler).DPIScale(1.2f)[ SAssignNew(Tip, SBox).WidthOverride(330).Visibility(EVisibility::Collapsed) ] ]
	];
}

AScrapGameMode* SScrapRoot::GetGame() const
{
	return Controller.IsValid() ? Controller->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
}

TSharedPtr<SWidget> SScrapRoot::FindButton(const FString& Name) const
{
	const TWeakPtr<SWidget>* Found = Buttons.Find(Name);
	if (!Found) Found = Fields.Find(Name);
	return Found ? Found->Pin() : nullptr;
}

void SScrapRoot::OpenPage(EScrapPage NewPage)
{
	Page = NewPage;
	KeyAction = NAME_None;
	KeyNote.Reset();
	Rebuild();
}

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
	if (!bMenuBehind && !(Phase == EScrapPhase::GameOver && Page == EScrapPage::ContinueWarning) && !(Phase == EScrapPhase::Shop && Page == EScrapPage::Items)) Page = EScrapPage::None;
	// Every visit from the main menu starts without a clanker chosen.
	if (Phase == EScrapPhase::MainMenu && Page == EScrapPage::None) Chosen = NAME_None;
	// A different screen starts with its main button selected.
	if (const int32 Now = static_cast<int32>(Phase) * 1000 + static_cast<int32>(Page) * 10 + (Controller->IsPauseMenuOpen() ? 1 : 0); Now != LastScreen)
	{
		// Going back lands on the button you left by.
		const bool bBack = bGoingBack || (Page == EScrapPage::None && LastPage != EScrapPage::None && LastScreen - static_cast<int32>(LastPage) * 10 == Now);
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

FString SScrapRoot::Hint(const TCHAR* Keyboard, const TCHAR* Pad) const { return Controller.IsValid() && Controller->IsUsingPad() ? Pad : Keyboard; }

FString SScrapRoot::DefaultButton() const
{
	if (Page == EScrapPage::Characters)
		if (const FScrapCharacterDef* C = UScrapBalance::Get().FindCharacter(Picked)) return C->DisplayName;
	if (Page == EScrapPage::Maps) return UScrapBalance::Get().FindMap(UScrapSave::Get().PickedMap).DisplayName;
	if (Page == EScrapPage::Give && !GiveNames.IsEmpty()) return GiveNames[0];
	for (const TCHAR* Name : { TEXT("Got it"), TEXT("Close items"), TEXT("Pick 1"), TEXT("Take it"), TEXT("Jump 3"), *AwardButton(AwardTab), TEXT("Continue anyway"), TEXT("Cancel"), TEXT("Unlimited money"), TEXT("Sound effects +"), TEXT("Resume"), TEXT("New run"), TEXT("Restart run"), TEXT("Buy 1"), TEXT("Next round"), TEXT("Play") })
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
	if (bWrap && Best.IsEmpty() && !IsStatRow(Selected) && Way.Y != 0.f && Page == EScrapPage::None && (Controller->IsPauseMenuOpen() || (GetGame() && GetGame()->GetPhase() == EScrapPhase::MainMenu)))
	{
		float Furthest = -4.f;
		for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons)
			if (FVector2D At; !IsStatRow(B.Key) && CentreOf(B.Key, At) && ((At - From) | Way) < Furthest) { Furthest = (At - From) | Way; Best = B.Key; }
	}
	if (Best.IsEmpty()) return;
	Selected = Best;
	CentreOf(Selected, LastCentre);
	if (IsStatRow(Selected) && StatList) StatList->ScrollDescendantIntoView(FindButton(Selected), false, EDescendantScrollDestination::IntoView, 30.f);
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
	if (!Game || !Game->IsWatching() || Controller->IsPauseMenuOpen() || Game->GetPhase() == EScrapPhase::GameOver || Game->GetPhase() == EScrapPhase::Victory) return false;
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right || Key == ScrapKeys::Get("Pause", 0) || Key == ScrapKeys::Get("Pause", 1)) Controller->SetPauseMenu(true);
	else if (Key == EKeys::F || Key == EKeys::Gamepad_FaceButton_Top) { Game->CycleWatchSpeed(); Rebuild(); }
	return true;
}

void SScrapRoot::SetPilot(int32 Which)
{
	if (AScrapGameMode* Game = GetGame()) Game->NextPilot = (Which + 3) % 3;
	Rebuild();
}

void SScrapRoot::ShowNotice(const FString& Text)
{
	Notice = Text;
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
		else if (FPlatformTime::Seconds() - OpenedAt > 0.4 && (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)) ClosePage();
		return true;
	}
	if (Page == EScrapPage::Items)
	{
		if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_RightStick_Up) ScrollHelp(-140.f);
		else if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_RightStick_Down) ScrollHelp(140.f);
		else if (!bRepeat && FPlatformTime::Seconds() - OpenedAt > 0.4 && (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)) ClosePage();
		return true;
	}
	if (Page == EScrapPage::Achievements)
	{
		// The shoulder buttons turn the tabs and the right stick scrolls. The d-pad moves between buttons as usual.
		if (Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down) { ScrollHelp(Key == EKeys::Gamepad_RightStick_Up ? -140.f : 140.f); return true; }
		if (AwardTab == 0 && (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down))
		{
			ScrollHelp(Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up ? -140.f : 140.f);
			return true;
		}
		if (!bRepeat && (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)) { TurnAwardTab(Key == EKeys::Gamepad_LeftShoulder ? -1 : 1); return true; }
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
	const bool bBetween = bShop || Game->GetPhase() == EScrapPhase::Special || Game->GetPhase() == EScrapPhase::LevelUp || Game->GetPhase() == EScrapPhase::Loot;
	if (Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		// After the last card is bought the selection jumps to Reroll, so one A too many must not reroll.
		if (Selected == TEXT("Reroll") || Selected == TEXT("Recycle")) HoldReroll(Selected, Key);
		else if (IsSell(Selected)) HoldSell(Selected, Key);
		// Reading a stat at a mystery box, A still takes the item, just as Y still recycles it.
		else if (Game->GetPhase() == EScrapPhase::Loot && Page == EScrapPage::None && !Controller->IsPauseMenuOpen() && IsStatRow(Selected)) { AScrapAudio::Play(Controller.Get(), "Click"); TakeLoot(true); }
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
	else if (Page == EScrapPage::Characters && Key == EKeys::Gamepad_FaceButton_Left) SetMap(UScrapBalance::Get().FindMapIndex(UScrapSave::Get().PickedMap) + 1);
	else if (Page == EScrapPage::Characters && (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)) SetDifficulty(UScrapBalance::Get().FindLevelIndex(UScrapSave::Get().PickedDifficulty) + (Key == EKeys::Gamepad_RightShoulder ? 1 : -1));
	else if (Game->GetPhase() == EScrapPhase::GameOver && Page == EScrapPage::None && Key == EKeys::Gamepad_FaceButton_Left) AskContinue();
	else if (Game->GetPhase() == EScrapPhase::Victory && Key == EKeys::Gamepad_FaceButton_Left) Game->ContinueToEndless();
	else if (bShop && Key == EKeys::Gamepad_FaceButton_Left) LockSelected();
	else if (bShop && Key == EKeys::Gamepad_FaceButton_Top) HoldReroll(TEXT("Reroll"), Key);
	else if (Game->GetPhase() == EScrapPhase::Loot && Page == EScrapPage::None && !Controller->IsPauseMenuOpen() && Key == EKeys::Gamepad_FaceButton_Top) HoldReroll(TEXT("Recycle"), Key);
	else if (Game->GetPhase() == EScrapPhase::LevelUp && Page == EScrapPage::None && !Controller->IsPauseMenuOpen() && Key == EKeys::Gamepad_FaceButton_Top) RerollLevelUp();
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
	if (!Game || !StatList || Game->GetPhase() != EScrapPhase::Shop || Page != EScrapPage::None || Controller->IsPauseMenuOpen() || Game->IsWatching()) return FReply::Unhandled();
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

float SScrapRoot::GetStatScroll() const { return StatList ? StatList->GetScrollOffset() : 0.f; }
float SScrapRoot::GetItemScroll() const { return ItemList ? ItemList->GetScrollOffset() : 0.f; }
void SScrapRoot::SetItemScroll(float To) { if (ItemList) ItemList->SetScrollOffset(To); }

bool SScrapRoot::IsDrawn() const { return Screen && !Screen->GetChildren()->GetChildAt(0)->GetCachedGeometry().GetLocalSize().IsNearlyZero(); }

float SScrapRoot::GetScroll() const { return HelpList ? HelpList->GetScrollOffset() : 0.f; }

void SScrapRoot::TickSticks(float Dt)
{
	if (!KeyAction.IsNone()) return; // choosing a new button for something
	const double Now = FPlatformTime::Seconds();
	const bool bList = HelpList && (Page == EScrapPage::Help || Page == EScrapPage::Give || Page == EScrapPage::Achievements || Page == EScrapPage::Items);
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
	const bool bShopList = Beside && Page == EScrapPage::None && (Controller->IsPauseMenuOpen() || (bPicking && !GetGame()->IsWatching()) || Phase == EScrapPhase::GameOver || Phase == EScrapPhase::Victory);
	if ((bList || bShopList) && Scroll != 0.f)
	{
		SwitchPad(true);
		MouseTravel = 0.f;
		ScrollGoal = -1.f;
		SScrollBox& List = bList ? *HelpList : *Beside;
		List.SetScrollOffset(FMath::Clamp(List.GetScrollOffset() - FMath::Sign(Scroll) * FMath::Square(Scroll) * (bList ? 1500.f : 700.f) * FMath::Min(Dt, 0.05f), 0.f, List.GetScrollOffsetOfEnd()));
	}
	// Only the way it is pushed the most counts, and it has to be a real push.
	FKey Way;
	const double Needed = StickWay.IsValid() ? 0.35 : 0.55;
	if (Push.X > Push.Y && Push.X > Needed) Way = LeftStick.X > 0.0 ? EKeys::Gamepad_LeftStick_Right : EKeys::Gamepad_LeftStick_Left;
	else if (Push.Y >= Push.X && Push.Y > Needed && !bLeftScrolls) Way = LeftStick.Y > 0.0 ? EKeys::Gamepad_LeftStick_Up : EKeys::Gamepad_LeftStick_Down;
	if (!Way.IsValid() || Buttons.IsEmpty()) { StickWay = FKey(); return; }
	const bool bRepeat = Way == StickWay;
	if (bRepeat && Now < StickAgainAt) return;
	StickAgainAt = Now + (bRepeat ? 0.13 : 0.4);
	StickWay = Way;
	OnPadKey(Way, bRepeat);
}

void SScrapRoot::Tick(const FGeometry& Geometry, const double Time, const float Dt)
{
	SCompoundWidget::Tick(Geometry, Time, Dt);
	if (!Controller.IsValid()) return;
	// A click on an empty spot gives the keys and the controller to the game behind the menu. Take them back once the button is up.
	FSlateApplication& App = FSlateApplication::Get();
	if (const UGameViewportClient* View = Controller->GetWorld()->GetGameViewport(); View && !Controller->CanAct() && App.GetPressedMouseButtons().IsEmpty())
		if (const TSharedPtr<SWidget> Focus = App.GetUserFocusedWidget(App.GetUserIndexForKeyboard()); Focus && Focus == View->GetGameViewportWidget()) App.SetUserFocus(App.GetUserIndexForKeyboard(), AsShared());
	const int32 Before = Builds;
	// This redraws the menu, so never do it halfway through a click.
	if (MouseTravel > 12.f && Controller->IsUsingPad() && !Buttons.IsEmpty() && FSlateApplication::Get().GetPressedMouseButtons().IsEmpty()) SwitchPad(false);
	TickHold();
	TickSticks(Dt);
	// The answer about a newer version can come while the main menu is open.
	if (UpdateShown != ScrapUpdate::Newer() && Page == EScrapPage::None && GetGame() && GetGame()->GetPhase() == EScrapPhase::MainMenu && App.GetPressedMouseButtons().IsEmpty()) Rebuild();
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
	TFunction<void(const TSharedRef<SWidget>&, TArray<FSlateRect>, FSlateRect)> Walk = [&](const TSharedRef<SWidget>& W, TArray<FSlateRect> Around, FSlateRect Seen)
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
			if (Wants.X > Has.X + 1.5 || Wants.Y > Has.Y * 1.15 + 1.5) Out.Add(FString::Printf(TEXT("cut off (%.0f x %.0f in %.0f x %.0f): %s"), Wants.X, Wants.Y, Has.X, Has.Y, *Text));
			for (const FSlateRect& Box : Around)
				if (Rect.Left < Box.Left - 2.f || Rect.Top < Box.Top - 2.f || Rect.Right > Box.Right + 2.f || Rect.Bottom > Box.Bottom + 2.f) { Out.Add(TEXT("sticks out: ") + Text); break; }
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
			if (FMath::Min(A.Right, B.Right) - FMath::Max(A.Left, B.Left) > 4.f && FMath::Min(A.Bottom, B.Bottom) - FMath::Max(A.Top, B.Top) > 5.f) Out.Add(FString::Printf(TEXT("overlap: %s  AND  %s"), *Leaves[i].Name, *Leaves[j].Name));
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
			Out.Add(&W.Get(), { Type == "STextBlock" ? StaticCastSharedRef<STextBlock>(W)->GetText().ToString().Replace(TEXT("\n"), TEXT(" / ")) : Type.ToString(), W->GetCachedGeometry().GetLayoutBoundingRect() });
		FChildren* Children = W->GetChildren();
		for (int32 i = 0; i < Children->Num(); ++i) Walk(Children->GetChildAt(i));
	};
	Walk(Screen.ToSharedRef());
}

int32 SScrapRoot::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = SCompoundWidget::OnPaint(Args, Geo, Cull, Out, Layer, Style, bEnabled);
	// The button fills up from the left while it is held, in its own shape with its round corners.
	if (const TSharedPtr<SWidget> Holding = HoldName.IsEmpty() ? nullptr : FindButton(HoldName))
	{
		const FGeometry& H = Holding->GetCachedGeometry();
		const FVector2f From = FVector2f(Geo.AbsoluteToLocal(H.LocalToAbsolute(FVector2D::ZeroVector))), To = FVector2f(Geo.AbsoluteToLocal(H.LocalToAbsolute(H.GetLocalSize())));
		const float Part = FMath::Clamp(static_cast<float>((FPlatformTime::Seconds() - HoldFrom) / HoldTime(HoldName)), 0.f, 1.f);
		static const FSlateRoundedBoxBrush Shape(FLinearColor::White, 8.f); // as round as the buttons in ScrapStyle
		const FVector2f Size = FVector2f(H.GetLocalSize());
		Out.PushClip(FSlateClippingZone(Geo.ToPaintGeometry(FVector2f((To.X - From.X) * Part, To.Y - From.Y), FSlateLayoutTransform(From))));
		FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform((To.X - From.X) / FMath::Max(1.f, Size.X), From)), &Shape, ESlateDrawEffect::None, ScrapStyle::Gold.CopyWithNewOpacity(0.5f));
		Out.PopClip();
	}
	const TSharedPtr<SWidget> Button = Controller.IsValid() && Controller->IsUsingPad() ? SpotOf(Selected) : nullptr;
	if (!Button || Button->GetCachedGeometry().GetLocalSize().IsNearlyZero() || (IsStatRow(Selected) && !IsRowVisible(Selected))) return Layer;
	const FGeometry& B = Button->GetCachedGeometry();
	const FVector2f Pad(5.f, 5.f);
	const FVector2f A = FVector2f(Geo.AbsoluteToLocal(B.LocalToAbsolute(FVector2D::ZeroVector))) - Pad, Z = FVector2f(Geo.AbsoluteToLocal(B.LocalToAbsolute(B.GetLocalSize()))) + Pad;
	const float Pulse = 0.75f + 0.25f * FMath::Sin(FPlatformTime::Seconds() * 6.0);
	// Round corners like the cards and buttons. One outline instead of a line around it, which left a gap where its ends met.
	constexpr float Thick = 5.f;
	const FVector2f From = A - FVector2f(Thick, Thick) * 0.5f, Size = Z - A + FVector2f(Thick, Thick);
	static FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 14.5f, ScrapStyle::Gold, Thick);
	const float Round = FMath::Min3(14.5f, Size.X / 3.f, Size.Y / 3.f);
	Ring.OutlineSettings.CornerRadii = FVector4(Round, Round, Round, Round);
	Ring.OutlineSettings.Color = ScrapStyle::Gold.CopyWithNewOpacity(Pulse);
	FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(From)), &Ring, ESlateDrawEffect::None, FLinearColor::Transparent);
	return Layer;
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
	if ((Page == EScrapPage::Help || Page == EScrapPage::Give || Page == EScrapPage::Achievements || Page == EScrapPage::Items) && (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Down || Key == EKeys::S))
	{
		ScrollHelp(Key == EKeys::Up || Key == EKeys::W ? -140.f : 140.f);
		return FReply::Handled();
	}
	// The arrow keys scroll the table on the last screen.
	if (Game && ItemList && Page == EScrapPage::None && !Controller->IsPauseMenuOpen() && (Game->GetPhase() == EScrapPhase::GameOver || Game->GetPhase() == EScrapPhase::Victory) && (Key == EKeys::Up || Key == EKeys::Down))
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
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { SetMap(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2); return FReply::Handled(); }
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
	if ((bBack || Key == ScrapKeys::Get("Pause", 1)) && (Game->GetPhase() == EScrapPhase::Shop || Game->GetPhase() == EScrapPhase::Special || Game->GetPhase() == EScrapPhase::LevelUp || Game->GetPhase() == EScrapPhase::Loot))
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
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { PickSpecial(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2); return FReply::Handled(); }
		break;
	case EScrapPhase::LevelUp:
		if (Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) { PickLevelUp(Key == EKeys::One ? 0 : Key == EKeys::Two ? 1 : 2); return FReply::Handled(); }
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

TSharedRef<SWidget> SScrapRoot::MakeButton(const FString& Text, bool bPrimary, TFunction<void()> Action, bool bEnabled, int32 FontSize, float Width, const FString& TestName, TSharedPtr<SWidget> Icon) const
{
	const TFunction<void()> Press = [Action, PC = Controller]() { AScrapAudio::Play(PC.Get(), "Click"); Action(); };
	const FString Known = TestName.IsEmpty() ? Text : TestName;
	SScrapRoot* Me = const_cast<SScrapRoot*>(this);
	TSharedPtr<SButton> Button;
	TSharedRef<SWidget> Inside = Label(Text, FontSize, bEnabled ? ScrapStyle::Cream : ScrapStyle::Muted);
	if (Icon) Inside = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Inside ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[ Icon.ToSharedRef() ];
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
TSharedRef<SWidget> SScrapRoot::Frame(const FString& Title, TSharedRef<SWidget> Top, TSharedRef<SWidget> Body, const FString& Note, TSharedRef<SWidget> Bottom, float Opacity, const FLinearColor& Color) const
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

TSharedRef<SWidget> SScrapRoot::BuildMainMenu()
{
	TWeakObjectPtr<AScrapController> PC = Controller;
	const UScrapSave& Save = UScrapSave::Get();
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 Wins = FMath::RoundToInt(Save.Progress("Wins")), Badges = FMath::RoundToInt(Save.Progress("Badges"));
	int32 Best = 0;
	for (const FScrapLevelDef& L : B.DifficultyLevels) for (const FScrapMapDef& M : B.Maps) Best = FMath::Max(Best, Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(L.Id, M.Id)).BestRound);
	const FString Record = Best == 0 ? TEXT("No runs yet") : FString::Printf(TEXT("Best round %d        Wins %d        Badges %d of %d"), Best, Wins, Badges, B.DifficultyLevels.Num() * B.Characters.Num() * B.Maps.Num());
	const int32 Done = Save.NumCompleted(), All = B.Achievements.Num();

	// Under everything else, so that it never moves the other buttons.
	UpdateShown = ScrapUpdate::Newer();
	const TSharedRef<SWidget> Update = UpdateShown.IsEmpty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)[ Label(FString::Printf(TEXT("Version %s is out!"), *UpdateShown), 17, ScrapStyle::Gold) ]
		+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("Download"), false, []() { ScrapUpdate::OpenDownloads(); }, true, 16, 150) ]);

	// The robot stands on the right, so everything else keeps to the left.
	return SNew(SBox).HAlign(HAlign_Left)
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.015f, 0.03f, 0.55f)).VAlign(VAlign_Center).Padding(FMargin(70, 0, 50, 0))
		[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Picture(TEXT("Title"), 220) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 4, 0, 34)[ Label(TEXT("One small clanker. One very large junkyard."), 20, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Play"), true, [this]() { OpenPage(EScrapPage::Maps); }, true, 26) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(FString::Printf(TEXT("Achievements  %d / %d"), Done, All), false, [this]() { OpenAwards(0); }, true, 20, 320, TEXT("Achievements")) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Stats"), false, [this]() { OpenAwards(3); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Help"), false, [this]() { OpenPage(EScrapPage::Help); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 7)[ MakeButton(TEXT("Quit"), false, [PC]() { if (PC.IsValid()) PC->QuitGame(); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 34, 0, 0)[ Label(Record, 16, ScrapStyle::Cream, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(6, 8, 0, 0)[ Label(TEXT("Version ") + UScrapBalance::GetVersion(), 14, ScrapStyle::Cream, false) ]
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
	if (HelpList) ScrollGoal = FMath::Clamp((ScrollGoal >= 0.f ? ScrollGoal : HelpList->GetScrollOffset()) + By, 0.f, HelpList->GetScrollOffsetOfEnd());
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
		const FString Facts = i == 0 ? FString::Printf(TEXT("%d evil clankers\n5 final bosses"), Foes) : FString::Printf(TEXT("%d new evil clankers, 5 new final bosses\n%d weapons and %d items found only here"), Foes, Guns, Things);
		const FString Record = Best == 0 ? FString(TEXT("Not played yet")) : FString::Printf(TEXT("Best round %d     Wins %d     Badges %d / %d"), Best, Wins, Badges, B.DifficultyLevels.Num() * B.Characters.Num());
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
					.OnClicked_Lambda([this, i, bOn]() { AScrapAudio::Play(Controller.Get(), "Click"); if (bOn) OpenPage(EScrapPage::Characters); else SetMap(i); return FReply::Handled(); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[ Picture(TEXT("Map_") + M.Id.ToString(), 262) ]
							+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8)
							[ SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(i == 0 ? FLinearColor(0.1f, 0.09f, 0.1f, 0.85f) : M.Color.CopyWithNewOpacity(0.92f)).Padding(FMargin(12, 4))[ Label(i == 0 ? TEXT("THE ORIGINAL") : TEXT("EXPANSION"), 14, i == 0 ? ScrapStyle::Cream : ScrapStyle::Ink) ] ]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12, 0, 0)[ Label(M.DisplayName.ToUpper(), 32, Tint) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)[ Label(M.Tagline, 15, ScrapStyle::Gold, false, 440.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Label(M.Description, 15, ScrapStyle::Cream, false, 430.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Label(Facts, 14, Tint, true, 440.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Label(Record, 13, Best == 0 ? Soft : ScrapStyle::Gold, false) ]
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
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(FString::Printf(TEXT("Choose  (%s)"), *Hint(TEXT("Enter"), TEXT("A"))), true, [this]() { OpenPage(EScrapPage::Characters); }, true, 22, 320, TEXT("Choose map")) ],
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
		Bar->AddSlot().AutoWidth().Padding(5, 0)[ MakeButton(Maps[i].DisplayName, i == Index, [this, Which, i]() { *Which = i; Rebuild(); }, true, 15, 190, TestPrefix + Maps[i].DisplayName) ];
	return Bar;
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
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, const FString& Effect, const FString& Flavor, int32 Tier, const FScrapOffer& Offer = FScrapOffer(), const FScrapWeaponDef* Gun = nullptr)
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
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)[ SNew(SBox).WidthOverride(110).HAlign(HAlign_Center)[ Picture(Image, Image.StartsWith(TEXT("Gun_")) ? 68 : 92) ] ]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Left(Name, 18, Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream, true) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, Gun ? 3 : 0)[ Gun ? SetBadges(*Gun, nullptr, 11) : SNullWidget::NullWidget ]
						+ SVerticalBox::Slot().AutoHeight()[ Left(Kind, Tab == 1 ? 13 : 12, Tab == 1 ? FMath::Lerp(ScrapStyle::Tier(Tier), FLinearColor::White, 0.45f) : ScrapStyle::Gold, Tab == 1) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)[ Gun ? WeaponTable(*Gun, Tier, 268.f, 12, HAlign_Left) : StaticCastSharedRef<SWidget>(Left(Effect, 14, ScrapStyle::Cream, true)) ]
						+ SVerticalBox::Slot().AutoHeight()[ Left(Flavor, 12, ScrapStyle::Cream.CopyWithNewOpacity(0.65f), false) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, bGive ? 6 : 0, 0, 0)[ Get ]
					]
				]
			]
		];
		++Count;
	};
	auto FromShop = [](int32 Round) { return Round > 1 ? FString::Printf(TEXT("In the shop from round %d"), Round) : FString(TEXT("In the shop from the start")); };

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
			Add(TEXT("Gun_") + W.Id.ToString(), W.DisplayName, bGive ? TEXT("Tier") + (Tier > 1 ? TierName(Tier) : FString(TEXT(" I"))) : FromShop(W.MinRound) + (W.MinTier > 1 ? TEXT(", tier") + TierName(W.MinTier) + TEXT(" only") : TEXT("")) + OnlyOn(W.Map), FString(), W.Description, Tier, Card(EScrapOfferKind::Weapon, W.Id, Tier), &W);
		}
		break;
	case 1:
		Note = TEXT("The rarer an item, the more useful it is. Rare ones turn up in later rounds, and Luck makes them more likely.");
		for (int32 Tier = 1; Tier <= UScrapRun::MaxTier; ++Tier)
			for (const FScrapItemDef& I : B.Items)
			{
				if (I.Tier != Tier || (!bSearch && Rarity > 0 && Rarity != Tier)) continue;
				Add(ItemPicture(I), I.DisplayName, FString(UScrapRun::RarityName(Tier)) + (I.MaxOwned > 0 ? FString::Printf(TEXT(", limit %d"), I.MaxOwned) : FString()) + OnlyOn(I.Map), UScrapRun::DescribeItem(I), I.Description, Tier, Card(EScrapOfferKind::Item, I.Id, Tier));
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
				if (W.Sets.Contains(Set.Id)) { Members += (Members.IsEmpty() ? TEXT("") : TEXT(", ")) + W.DisplayName; if (Image.IsEmpty() && W.Sets[0] == Set.Id) Image = TEXT("Gun_") + W.Id.ToString(); }
			Add(Image, Set.DisplayName, Set.Description, FString::Printf(TEXT("2 weapons:  %s\n6 weapons:  %s"), *UScrapRun::DescribeMods(Set.Mods), *UScrapRun::DescribeMods(Set.Mods, 5.f)), Members, 1);
		}
		break;
	case 5:
		Note = TEXT("Every clanker you can play, on any map. Pick one that suits how you like to fight.");
		for (const FScrapCharacterDef& C : B.Characters)
		{
			const FScrapWeaponDef* W = B.FindWeapon(C.StartingWeapon);
			Add(TEXT("Char_") + C.Id.ToString(), C.DisplayName, (W ? TEXT("Starts with the ") + W->DisplayName : FString(TEXT("Fights without weapons"))) + (C.Home.IsNone() ? FString() : TEXT("\nFrom ") + B.FindMap(C.Home).DisplayName), ClankerEffects(C), C.Description, 1);
		}
		break;
	case 6:
		Note = GuideNotes[GuideTab];
		for (const FGuideCard& G : GuideCards)
		{
			if (G.Section != GuideTab) continue;
			if (const FScrapWeaponDef* W = G.Section == 3 ? B.FindWeapon(G.Id) : nullptr) Add(TEXT("Gun_") + W->Id.ToString(), W->DisplayName, G.Kind + OnlyOn(W->Map), WeaponEffect(*W, W->MinTier), G.Foot, G.Tier);
			else if (const FScrapItemDef* I = G.Section == 4 ? B.FindItem(G.Id) : nullptr) Add(ItemPicture(*I), I->DisplayName, FString::Printf(TEXT("%s, %s"), G.Kind, UScrapRun::RarityName(I->Tier)) + OnlyOn(I->Map), UScrapRun::DescribeItem(*I), G.Foot, G.Tier);
			else if (*G.Name) Add(G.Image, G.Name, G.Kind, G.Text, G.Foot, G.Tier);
		}
		break;
	default:
		Note = TEXT("They all get tougher every round. Pink ones are elites, with more health and more bolts. Named mini bosses start at difficulty 2, and every difficulty has its own final boss.");
		if (B.Maps.IsValidIndex(HelpMap) && HelpMap > 0) Note = B.Maps[HelpMap].DisplayName + TEXT(" has its own evil clankers. They do the same jobs as the ones you know, with a nasty new trick each.");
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
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, TEXT("Not an enemy. Break it!"), FString::Printf(TEXT("%.0f health,  about %.0f a round"), E.HP, B.DataCentersPerRound), E.Description, 2);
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
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, FString::Printf(TEXT("Final boss of difficulty %d"), Level + 1), FString::Printf(TEXT("%.0f health,  %.0f damage"), E.HP, E.Damage), E.Description, 4);
				continue;
			}
			if (E.Id == B.BanditEnemy)
			{
				Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, FString::Printf(TEXT("A rare visitor from round %d"), B.BanditFromRound), FString::Printf(TEXT("%.0f health,  carries %d bolts"), E.HP + E.HPPerRound * (B.BanditFromRound - 1), E.Bolts + FMath::RoundToInt(B.BanditBoltsPerRound * B.BanditFromRound)), E.Description, 2);
				continue;
			}
			bool bNew = false;
			for (int32 L = 0; L < B.DifficultyLevels.Num() && FromLevel == INDEX_NONE && First == INDEX_NONE; ++L)
				if (const FScrapNewcomer* N = B.DifficultyLevels[L].Newcomers.FindByPredicate([&E](const FScrapNewcomer& O) { return O.Enemy == E.Id; })) { FromLevel = L; First = N->FromRound - 1; bNew = true; }
			Add(TEXT("Enemy_") + Face.ToString(), E.DisplayName, First == INDEX_NONE ? FString() : bNew ? FString::Printf(TEXT("From round %d on difficulty %d"), First + 1, FromLevel + 1) : FromLevel != INDEX_NONE ? FString::Printf(TEXT("Mini boss from difficulty %d"), FromLevel + 1) : FString::Printf(TEXT("First seen in round %d"), First + 1),
				FString::Printf(TEXT("%.0f health,  %.0f damage"), E.HP + E.HPPerRound * FMath::Max(0, First), E.Damage + E.DamagePerRound * FMath::Max(0, First)), E.Description, E.bMiniBoss ? 3 : 1);
		}
		break;
	}

	if (bSearch && Count == 0) return SNew(SBox).Padding(FMargin(0, 60))[ Label(FString::Printf(TEXT("Nothing is called \"%s\"."), *GiveSearch), 20, Soft, false) ];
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
			.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type How) { if (How == ETextCommit::OnEnter) FSlateApplication::Get().SetKeyboardFocus(SharedThis(this)); });
		Fields.Add(TEXT("Search"), SearchBox);
		Tiers->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)[ SNew(SBox).WidthOverride(300)[ SearchBox.ToSharedRef() ] ];
		FString Guns;
		for (const FScrapOwnedWeapon& W : GetGame()->GetRun()->Weapons) if (const FScrapWeaponDef* D = B.FindWeapon(W.Id)) Guns += (Guns.IsEmpty() ? TEXT("") : TEXT(",  ")) + D->DisplayName + TierName(W.Tier);
		Note = GiveNotice.IsEmpty() ? TEXT("Everything is free. If your weapon slots are full, a new weapon replaces your weakest one.") : GiveNotice;
		if (HelpTab == 0) Note += TEXT("\nYou have:  ") + Guns;
		if (HelpTab == 0)
			for (int32 T = 1; T <= UScrapRun::MaxTier; ++T)
				Tiers->AddSlot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Tier") + (T > 1 ? TierName(T) : FString(TEXT(" I"))), T == GiveTier, [this, T]() { SetGiveTier(T); }, true, 14, 110) ];
	}
	if (HelpTab == 1)
		for (int32 T = 0; T <= UScrapRun::MaxTier; ++T)
		{
			const int32 Many = B.Items.FilterByPredicate([T](const FScrapItemDef& I) { return T == 0 || I.Tier == T; }).Num();
			const FString Name = T == 0 ? FString(TEXT("All")) : FString(UScrapRun::RarityName(T));
			Tiers->AddSlot().AutoWidth().Padding(4, 0)[ MakeButton(FString::Printf(TEXT("%s  %d"), *Name, Many), T == Rarity, [this, T]() { SetRarity(T); }, true, 14, 150, TEXT("Rarity ") + Name) ];
		}
	if (HelpTab == 6)
		for (int32 i = 0; i < UE_ARRAY_COUNT(GuideTabs); ++i)
			Tiers->AddSlot().AutoWidth().Padding(4, 0)[ MakeButton(GuideTabs[i], i == GuideTab, [this, i]() { GuideTab = i; Rebuild(); }, true, 14, 172, TEXT("Guide ") + FString(GuideTabs[i])) ];
	FString PadHint;
	if (Controller->IsUsingPad() && !bGive)
		PadHint = TEXT("LB and RB switch tabs.") + FString(HelpTab == 6 ? TEXT("  Left and right switch pages.") : HelpTab == 1 ? TEXT("  Left and right switch rarity.") : HelpTab == 4 ? TEXT("  Left and right switch maps.") : TEXT("")) + TEXT("  Up and down scroll.");
	const TSharedRef<SWidget> Above = HelpTab == 4 ? MapTabs(HelpMap, TEXT("Help ")) : StaticCastSharedRef<SWidget>(Tiers);
	const float Scroll = bKeepScroll && HelpList ? HelpList->GetScrollOffset() : 0.f;
	bKeepScroll = false;

	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < NumTabs; ++i)
		Tabs->AddSlot().AutoWidth().Padding(5, 0)[ MakeButton(HelpTabs[i], i == HelpTab, [this, i]() { TurnHelpTab(i - HelpTab); }, true, 15, 158) ];

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)[ Label(Note, 15, bGive ? ScrapStyle::Cream : Soft, false, 1300.f) ];
	if (bGive || HelpTab == 1 || HelpTab == 4 || HelpTab == 6) Middle->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Above ];
	Middle->AddSlot().FillHeight(1).HAlign(HAlign_Center)[ SAssignNew(HelpList, SScrollBox).ScrollBarAlwaysVisible(true) + SScrollBox::Slot()[ Cards ] ];
	const TSharedRef<SWidget> Result = Frame(bGive ? TEXT("GIVE ITEMS") : TEXT("HELP"), Tabs, SNew(SBox).HeightOverride(BodyHeight)[ Middle ], PadHint,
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
	GiveNotice = !bOk ? TEXT("That did not work.") : Result == EScrapBuyResult::Combined ? Name + TEXT(": combined with the one you had.") : FString::Printf(TEXT("You got: %s%s"), *Name, bTiered ? *TierName(Offer.Tier) : TEXT(""));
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
	else if ((Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top) && HelpTab == 1) SetRarity((Rarity + 1) % (UScrapRun::MaxTier + 1));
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
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(TEXT("Achievements will be disabled, and this run will not count towards your stats. It cannot give you a win or a new best round."), 18, ScrapStyle::Cream, false, 560.f) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 24)[ Label(TEXT("This cannot be undone for this run, even if you turn every cheat off again. Your next new run counts as normal."), 18, ScrapStyle::Gold, false, 560.f) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Cancel"), false, [this]() { ClosePage(); }, true, 20, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Enable cheats"), true, [this, Game]() { if (!Game.IsValid()) return; Game->EnableCheats(); OpenPage(EScrapPage::Cheats); }, true, 20, 240) ]
		], 660, 30), 0.8f);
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
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(FString::Printf(TEXT("You go to the shop first, then start round %d again. You keep what you owned before it, but not the bolts and experience from the lost try."), Game->GetRound()), 18, ScrapStyle::Cream, false, 560.f) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 24)[ Label(TEXT("From here on, this run no longer counts towards your stats and achievements. It cannot give you a win or a new best round. What you reached before losing is already saved."), 18, ScrapStyle::Gold, false, 560.f) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Cancel"), false, [this]() { ClosePage(); }, true, 20, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Continue anyway"), true, [Game]() { if (Game.IsValid()) Game->ContinueRun(); }, true, 20, 260) ]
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
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(FString::Printf(TEXT("Difficulty  (%s)"), *Hint(TEXT("1-5"), TEXT("LB / RB"))), 17, bRounds ? ScrapStyle::Cream : ScrapStyle::Muted, false) ];
	for (int32 i = 0; i < B.DifficultyLevels.Num(); ++i)
		LevelRow->AddSlot().AutoWidth().Padding(4, 0)[ MakeButton(FString::Printf(TEXT("%d  %s"), i + 1, *B.DifficultyLevels[i].DisplayName), bRounds && i == Level, [this, i]() { SetDifficulty(i); }, bRounds, 16, 184, FString::Printf(TEXT("Difficulty %d"), i + 1)) ];

	// Never more than three rows, or the start button falls off the screen.
	const int32 Columns = FMath::Max(6, FMath::DivideAndRoundUp(B.Characters.Num(), 3));
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(5.f);
	for (int32 i = 0; i < B.Characters.Num(); ++i)
	{
		const FScrapCharacterDef& C = B.Characters[i];
		const FName Id = C.Id;
		const int32 Best = Records.RoundBy.FindRef(Id), Wins = Records.WinsBy.FindRef(Id);
		const float Longest = Endless.LongestBy.FindRef(Id);
		const FString Record = Save.Mode == EScrapMode::NeverEnding ? (Longest > 0.f ? TEXT("Longest ") + UScrapRun::FormatTime(Longest) : FString(TEXT("New"))) : Wins > 0 ? FString::Printf(TEXT("Won %d"), Wins) : Best > 0 ? FString::Printf(TEXT("Best round %d"), Best) : FString(TEXT("New"));
		TSharedPtr<SButton> Button;
		Grid->AddSlot(i % Columns, i / Columns)
		[
			SNew(SBox).WidthOverride(1140.f / Columns - 10.f).HeightOverride(156)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Wins > 0 ? 4 : 1, Id == Chosen)).Padding(4)
				[
					SAssignNew(Button, SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
					.OnClicked_Lambda([this, Id, Name = C.DisplayName]() { AScrapAudio::Play(Controller.Get(), "Click"); Selected = Name; ChooseCharacter(Id); return FReply::Handled(); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Picture(TEXT("Char_") + Id.ToString(), 66) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)[ Label(C.DisplayName, C.DisplayName.Len() > 10 ? 15 : 17) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Id == Chosen ? Label(TEXT("SELECTED"), 13, ScrapStyle::Orange) : Label(Record, 13, Wins > 0 ? ScrapStyle::Gold : Soft, false) ]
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
		MapRow->AddSlot().AutoWidth().Padding(4, 0)[ MakeButton(B.Maps[i].DisplayName, B.Maps[i].Id == Map.Id, [this, i]() { SetMap(i); }, true, 16, 175, TEXT("Map ") + B.Maps[i].DisplayName) ];
	const TSharedRef<SWidget> Top = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(FString::Printf(TEXT("Map  (%s)"), *Hint(TEXT("M"), TEXT("X"))), 17, ScrapStyle::Cream, false) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 36, 0)[ MapRow ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(TEXT("Game mode"), 17, ScrapStyle::Cream, false) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("20 rounds"), Save.Mode == EScrapMode::Rounds, [this]() { SetMode(EScrapMode::Rounds); }, true, 16, 190) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Never ending"), Save.Mode == EScrapMode::NeverEnding, [this]() { SetMode(EScrapMode::NeverEnding); }, true, 16, 190) ];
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
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ SNew(SBox).HeightOverride(74)[ Fit(Label(Shown.Description, 15, Soft, false, 330.f), VAlign_Top) ] ]
						+ SVerticalBox::Slot().FillHeight(1).Padding(0, 4)[ Fit(Label(Effects, 17), VAlign_Center) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[ Label(W ? TEXT("Starts with the ") + W->DisplayName : FString(TEXT("Fights without weapons")), 16, ScrapStyle::Teal) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ W ? Picture(TEXT("Gun_") + Shown.StartingWeapon.ToString(), 80) : SNullWidget::NullWidget ], 370, 20)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)[ LevelRow ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ Label(bRounds ? B.DifficultyLevels[Level].Description : FString(TEXT("One big shop, then one fight that never stops. Difficulty levels are for the 20 round mode.")), 15, Soft, false) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(FString::Printf(TEXT("View  (%s)"), *Hint(TEXT("V"), TEXT("Y"))), 17, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("First person"), Save.bStartFirstPerson, [this]() { SetStartView(true); }, true, 18, 170) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Overhead"), !Save.bStartFirstPerson, [this]() { SetStartView(false); }, true, 18, 170) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0, 14, 0)[ Label(Controller->IsUsingPad() ? FString(TEXT("Who plays")) : FString(TEXT("Who plays  (B)")), 17, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Me"), Pilot == 0, [this]() { SetPilot(0); }, true, 18, 110) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Good bot"), Pilot == 1, [this]() { SetPilot(1); }, true, 18, 150) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ MakeButton(TEXT("Expert bot"), Pilot == 2, [this]() { SetPilot(2); }, true, 18, 160) ]
		]
		;
	return Frame(TEXT("CHOOSE YOUR CLANKER"), Top, Middle,
			Mine ? TEXT("Selected:  ") + Mine->DisplayName : Hint(TEXT("Click a clanker to select it"), TEXT("Press A on a clanker to select it")),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Back"), false, [this]() { ClosePage(); }, true, 20, 220) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(FString::Printf(TEXT("%s  (%s)"), Pilot > 0 ? TEXT("Watch the bot") : TEXT("Start run"), *Hint(TEXT("Enter"), TEXT("Menu"))), Mine != nullptr, [this]() { StartChosen(); }, Mine != nullptr, 22, 340, TEXT("Start run")) ],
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
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("\u2013"), false, [Less, Changed]() { Less(); Changed(); }, true, 16, 52, Name + TEXT(" -")) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(Value, 16) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("+"), false, [More, Changed]() { More(); Changed(); }, true, 16, 52, Name + TEXT(" +")) ]
		];
	};
	auto Toggle = [&](const FString& Name, bool bValue, const FString& On, const FString& Off, TFunction<void()> Flip)
	{
		Rows->AddSlot().AutoHeight().Padding(0, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 16, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(bValue ? On : Off, false, [Flip, Changed]() { Flip(); Changed(); }, true, 16, 254, Name) ]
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
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[ MakeButton(bOn ? TEXT("On") : TEXT("Off"), bOn, [&bOn, Changed]() { bOn = !bOn; Changed(); }, true, 16, 80, Name + TEXT(" switch")) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("\u2013"), false, [Step, Changed]() { Step(-0.1f); Changed(); }, true, 16, 52, Name + TEXT(" -")) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(FString::Printf(TEXT("%.0f%%"), Value * 100.f), 16, bOn ? ScrapStyle::Cream : ScrapStyle::Muted) ] ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("+"), false, [Step, Changed]() { Step(0.1f); Changed(); }, true, 16, 52, Name + TEXT(" +")) ]
		];
	};
	Sound(TEXT("Sound effects"), Save.bEffects, Save.EffectsVolume);
	Sound(TEXT("Music"), Save.bMusic, Save.MusicVolume);
	Row(TEXT("Mouse sensitivity"), FString::Printf(TEXT("%.1f"), Save.MouseSensitivity), [&Save]() { Save.MouseSensitivity = FMath::Max(0.1f, Save.MouseSensitivity - 0.1f); }, [&Save]() { Save.MouseSensitivity = FMath::Min(5.f, Save.MouseSensitivity + 0.1f); });
	Row(TEXT("Controller look speed"), FString::Printf(TEXT("%.1f"), Save.StickSpeed), [&Save]() { Save.StickSpeed = FMath::Max(0.3f, Save.StickSpeed - 0.1f); }, [&Save]() { Save.StickSpeed = FMath::Min(3.f, Save.StickSpeed + 0.1f); });
	Row(TEXT("Field of view"), FString::Printf(TEXT("%.0f"), Save.FieldOfView), [&Save]() { Save.FieldOfView = FMath::Max(70.f, Save.FieldOfView - 5.f); }, [&Save]() { Save.FieldOfView = FMath::Min(120.f, Save.FieldOfView + 5.f); });
	Row(TEXT("Picture detail"), FString::Printf(TEXT("%dp"), Save.RenderHeight), [StepHeight]() { StepHeight(-1); }, [StepHeight]() { StepHeight(1); });
	Toggle(TEXT("Look up and down"), Save.bInvertY, TEXT("Inverted"), TEXT("Normal"), [&Save]() { Save.bInvertY = !Save.bInvertY; });
	Toggle(TEXT("First person auto-fire"), Save.bAutoFire, TEXT("On"), TEXT("Off"), [&Save]() { Save.bAutoFire = !Save.bAutoFire; });
	Toggle(TEXT("Damage numbers"), Save.bDamageNumbers, TEXT("On"), TEXT("Off"), [&Save]() { Save.bDamageNumbers = !Save.bDamageNumbers; });
	Toggle(TEXT("Camera shake"), Save.bCameraShake, TEXT("On"), TEXT("Off"), [&Save]() { Save.bCameraShake = !Save.bCameraShake; });
	Toggle(TEXT("Display"), Save.bFullscreen, TEXT("Full screen"), TEXT("Window"), [&Save]() { Save.bFullscreen = !Save.bFullscreen; });

	return Frame(TEXT("SETTINGS"), Line(TEXT("Lower the picture detail if the game feels slow.")), Panel(Rows, 640, 24), FString(),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Change controls"), false, [this]() { OpenPage(EScrapPage::Keys); }, true, 18, 240) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Reset to normal"), false, [Changed]() { UScrapSave::Get().ResetSettings(); Changed(); }, true, 18, 240) ]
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
	const FString Walk = FString::Printf(TEXT("%s, %s, %s and %s"), *ScrapKeys::Hint("MoveUp", false), *ScrapKeys::Hint("MoveLeft", false), *ScrapKeys::Hint("MoveDown", false), *ScrapKeys::Hint("MoveRight", false));
	return Frame(TEXT("HOW TO PLAY"), Line(TEXT("Xbox controller buttons are in brackets. You can change every control in Settings.")),
			SNew(SUniformGridPanel).SlotPadding(7.f)
			+ SUniformGridPanel::Slot(0, 0)[ Block(TEXT("Survive"), TEXT("Each round is timed. Stay alive until the clock runs out. Evil clankers rear back with red eyes before they bite: step aside and they miss. In round 20, destroy the boss or outlast the clock to win.")) ]
			+ SUniformGridPanel::Slot(1, 0)[ Block(TEXT("Two views"), FString::Printf(TEXT("Pick your view before a run. Overhead, your weapons aim themselves. In first person you aim: %s turns auto-fire on or off, and %s fires by hand."), *K("AutoFire"), *K("Fire"))) ]
			+ SUniformGridPanel::Slot(2, 0)[ Block(TEXT("Move"), FString::Printf(TEXT("%s or the left stick to move, %s to jump. Leave the red circles on the floor, as something is about to land there. Jump over rolling shockwaves. %s makes the game 2x or 4x as fast."), *Walk, *K("Jump"), *K("GameSpeed"))) ]
			+ SUniformGridPanel::Slot(3, 0)[ Block(TEXT("Shop"), TEXT("Evil clankers drop bolts to spend between rounds. Bolts you miss are lost, except for the share your Harvest brings in. Lock a card to keep it, or pay to reroll. Two of the same weapon at the same tier combine, and weapons from one set give a bonus together.")) ]
			+ SUniformGridPanel::Slot(0, 1)[ Block(TEXT("Level ups"), TEXT("Every kill fills the green bar, and it carries on through the whole run. For each level, pick one of three small upgrades after the round, or pay bolts for three others.")) ]
			+ SUniformGridPanel::Slot(1, 1)[ Block(TEXT("Specials"), FString::Printf(TEXT("After round 10, choose one of three random specials. You keep it for the run. Deal damage to charge it, then press %s. It starts empty every round."), *K("Special"))) ]
			+ SUniformGridPanel::Slot(2, 1)[ Block(TEXT("Endless"), TEXT("After you win, you can carry on into endless, with no more shops or level ups. Or pick Never Ending mode: one big shop, then one fight, where level ups pause the fight.")) ]
			+ SUniformGridPanel::Slot(3, 1)[ Block(TEXT("Watch for"), TEXT("Mystery boxes hold a free item, and any you miss are brought to you after the round. A golden Bolt Bandit sometimes runs past with a sack of bolts. Catch it! Menders heal their friends, so scrap them first. The Help page lists every evil clanker.")) ],
		FString(), MakeButton(TEXT("Got it"), true, [this]() { ClosePage(); }, true, 20, 260),
		0.85f);
}

TSharedRef<SWidget> SScrapRoot::BuildPause()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	TWeakObjectPtr<AScrapController> PC = Controller;
	return Frame(TEXT("PAUSED"), Line(Game->CountsForStats() ? TEXT(" ") : Game->IsWatching() ? TEXT("A bot is playing, so this run does not count towards your stats") : TEXT("This run does not count towards your stats")),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 50, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Resume"), true, [PC]() { if (PC.IsValid()) PC->SetPauseMenu(false); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Settings"), false, [this]() { OpenPage(EScrapPage::Settings); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("How to play"), false, [this]() { OpenPage(EScrapPage::HowToPlay); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Help"), false, [this]() { OpenPage(EScrapPage::Help); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Cheats"), false, [this, Game]() { OpenPage(Game.IsValid() && Game->HasCheats() ? EScrapPage::Cheats : EScrapPage::CheatWarning); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Restart run"), false, [Game]() { if (Game.IsValid()) Game->StartRun(); }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }) ]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ BuildStats(320, 470) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ BuildItems() ]
		],
		FString(), SNullWidget::NullWidget, 0.78f);
}

TSharedRef<SWidget> SScrapRoot::BuildCheats()
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	auto Switch = [this](const FString& Name, bool bOn, TFunction<void()> Flip) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, 20, ScrapStyle::Cream, false) ]
			+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(bOn ? TEXT("On") : TEXT("Off"), bOn, [this, Flip]() { Flip(); Rebuild(); }, true, 20, 160, Name) ];
	};
	const TSharedRef<SUniformGridPanel> Levels = SNew(SUniformGridPanel).SlotPadding(2.f);
	for (int32 i = 0; i < (Game->GetMode() == EScrapMode::Rounds ? Game->GetRoundCount() : 0); ++i)
		Levels->AddSlot(i % 10, i / 10)[ MakeButton(FString::FromInt(i + 1), i + 1 == Game->GetRound(), [Game, i]() { if (Game.IsValid()) Game->JumpToRound(i + 1); }, true, 14, 0.f, FString::Printf(TEXT("Level %d"), i + 1)) ];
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
			auto Nudge = [this, Game, Stat, bLevel](int32 Steps) { return [this, Game, Stat, bLevel, Steps]() { if (Game.IsValid() && bLevel) Game->SetLevel(Game->GetRun()->Level + Steps); else if (Game.IsValid()) Game->NudgeStat(Stat, Steps); Rebuild(); }; };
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
					+ SHorizontalBox::Slot().FillWidth(1)[ Switch(TEXT("Unlimited money"), Game->HasFreeMoney(), [Game]() { if (Game.IsValid()) Game->SetFreeMoney(!Game->HasFreeMoney()); }) ]
					+ SHorizontalBox::Slot().FillWidth(1).Padding(36, 0, 0, 0)[ Switch(TEXT("Unlimited health"), Game->HasNoDamage(), [Game]() { if (Game.IsValid()) Game->SetNoDamage(!Game->HasNoDamage()); }) ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1)[ Switch(TEXT("Infinite ammo"), Game->HasRapidFire(), [Game]() { if (Game.IsValid()) Game->SetRapidFire(!Game->HasRapidFire()); }) ]
					+ SHorizontalBox::Slot().FillWidth(1).Padding(36, 0, 0, 0)[ MakeButton(TEXT("Give items"), true, [this]() { OpenPage(EScrapPage::Give); }, true, 18, 0.f) ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[ Label(Game->GetMode() == EScrapMode::Rounds ? TEXT("Jump to\nlevel") : TEXT("There are no levels to jump to in Never Ending mode"), 16, ScrapStyle::Cream, false) ]
					+ SHorizontalBox::Slot().FillWidth(1)[ Levels ]
				], 860, 14)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[ Panel(Columns, 860, 16) ],
		TEXT("Infinite ammo makes every weapon fire as fast as it can. Levels start right away, with everything you own.\nClick a number to type your own, then press Enter. Changing your clanker level gives no upgrades."),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Undo stat changes"), false, [this, Game]() { if (Game.IsValid()) Game->UndoStatCheats(); Rebuild(); }, true, 18, 260) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Done"), true, [this]() { ClosePage(); }, true, 20, 240) ],
		0.82f);
}

TSharedRef<SWidget> SScrapRoot::BuildEnd(bool bWon)
{
	TWeakObjectPtr<AScrapGameMode> Game = GetGame();
	const UScrapRun& Run = *Game->GetRun();
	const bool bEndless = Game->IsEndless();
	const FString Lasted = UScrapRun::FormatTime(Game->GetEndlessTime());
	const FString Summary = FString::Printf(TEXT("%s        %s        Level %d        Scrapped %d        Damage dealt %d        Score %d"), *Run.GetCharacter().DisplayName,
		bEndless ? *(TEXT("Survived ") + Lasted) : *FString::Printf(TEXT("Round %d of %d%s"), Game->GetRound(), Game->GetRoundCount(), Game->GetMode() == EScrapMode::Rounds ? *(TEXT("        ") + Game->GetLevel().DisplayName) : TEXT("")), Run.Level, Run.Kills, FMath::RoundToInt(Run.DamageDealt), Game->GetScore());
	const TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
	if (bWon) Choices->AddSlot().AutoWidth().Padding(8, 0)[ MakeButton(FString::Printf(TEXT("Continue to endless  (%s)"), *Hint(TEXT("C"), TEXT("X"))), true, [Game]() { if (Game.IsValid()) Game->ContinueToEndless(); }, true, 20, 420, TEXT("Endless")) ];
	else if (!bEndless) Choices->AddSlot().AutoWidth().Padding(8, 0)[ MakeButton(FString::Printf(TEXT("Restart level and continue  (%s)"), *Hint(TEXT("C"), TEXT("X"))), false, [this]() { AskContinue(); }, true, 20, 420, TEXT("Continue")) ];
	return Frame(bWon ? TEXT("STILL TICKING") : TEXT("SCRAPPED"), Line(bWon ? (!Game->GetBoss() ? FString() : Game->WasBossKilled() ? Game->GetBoss()->Outro : FString::Printf(TEXT("You outlasted %s."), *Game->GetBoss()->DisplayName)) + TEXT(" ") + Game->GetMap().DisplayName + TEXT(" is yours.") : !bEndless ? Game->GetMap().DisplayName + TEXT(" keeps what it breaks.") : FString(Game->GetMode() == EScrapMode::NeverEnding ? TEXT("You lasted ") : TEXT("You won, then lasted another ")) + Lasted + (Game->GetMode() == EScrapMode::NeverEnding ? TEXT(" in Never Ending mode.") : TEXT(" in endless.")), 20), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(!Game->GetKilledBy().IsEmpty() && !bWon ? TEXT("Scrapped by: ") + Game->GetKilledBy() : bWon && Game->IsNewBadge() ? FString::Printf(TEXT("New win badge: %s on %s"), *Run.GetCharacter().DisplayName, *Game->GetLevel().DisplayName) : FString(TEXT(" ")), 18, ScrapStyle::Gold) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(Game->IsNewBest() && bEndless ? FString(TEXT("New longest time!")) : Game->IsNewBest() ? FString::Printf(TEXT("New best for %s"), *Run.GetCharacter().DisplayName) : Game->CountsForStats() ? FString(TEXT(" ")) : FString(Game->IsWatching() ? TEXT("A bot played, so this run does not count towards your stats") : Game->HasCheats() ? TEXT("Cheats were on, so this run does not count towards your stats") : TEXT("You continued after losing, so this no longer counts towards your stats")), 18, ScrapStyle::Teal) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)[ Label(Summary, 17) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildStats(340, 500) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ BuildHaul(1160, 500) ]
		],
		bWon ? FString(Game->CountsForStats() ? TEXT("Your win is already saved. ") : TEXT("")) + TEXT("Endless is one last fight with no shops or level ups, and it lasts until you do.") + (UScrapBalance::Get().DifficultyLevels.IsValidIndex(Game->GetLevelIndex() + 1) ? FString::Printf(TEXT("\nReady for more? Try difficulty %d, %s."), Game->GetLevelIndex() + 2, *UScrapBalance::Get().DifficultyLevels[Game->GetLevelIndex() + 1].DisplayName) : FString(TEXT("\nThat was the hardest difficulty there is."))) : bEndless || !Game->CountsForStats() ? FString(TEXT(" ")) : FString(TEXT("If you continue, the rest of this run does not count towards your stats.")),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Main menu"), false, [Game]() { if (Game.IsValid()) Game->GoToMainMenu(); }, true, 20, 260) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Choices ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(FString::Printf(TEXT("%s  (%s)"), bWon ? TEXT("New run") : TEXT("Restart run"), *Hint(TEXT("Enter"), TEXT("A"))), true, [this]() { RunAgain(); }, true, 20, 320, bWon ? TEXT("New run") : TEXT("Restart run")) ],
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
	auto Text = [](const FString& What, int32 Size, const FLinearColor& Color, bool bBold, float Wrap) { return SNew(STextBlock).Text(FText::FromString(What)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(Wrap); };
	auto Row = [&](TSharedRef<SWidget> Image, TSharedRef<SWidget> Name, TSharedRef<SWidget> Count, TSharedRef<SWidget> Effect, TSharedRef<SWidget> Total) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(ImageWide).HAlign(HAlign_Center)[ Image ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[ SNew(SBox).WidthOverride(NameWide)[ Name ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(CountWide).HAlign(HAlign_Center)[ Count ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(EffectWide)[ Effect ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[ SNew(SBox).WidthOverride(TotalWide)[ Total ] ];
	};
	int32 Rows = 0, Things = 0;
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, int32 Count, const FString& Effect, const FString& Total, const FLinearColor& Color)
	{
		List->AddSlot().AutoHeight().Padding(0, 0, 8, 3)
		[
			SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, Rows++ % 2 == 0 ? 0.05f : 0.015f)).Padding(FMargin(4, 5))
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
			Add(TEXT("Gun_") + Own.Id.ToString(), W->DisplayName + TierName(Own.Tier), TEXT("Weapon,  ") + UScrapRun::SetNames(*W), 0, WeaponEffect(*W, Own.Tier).Replace(TEXT("\n"), TEXT(",  ")),
				Own.bFought ? FString::Printf(TEXT("%s damage and %d %s\nin the last fight"), *Amount(Own.RoundDamage), Own.RoundKills, Own.RoundKills == 1 ? TEXT("kill") : TEXT("kills")) : FString(), Bright(Own.Tier));
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName, TEXT("Special"), 0, SpecialEffect(*S), FString(), FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
	// The rarest first.
	TArray<const FScrapItemDef*> Mine;
	for (const TPair<FName, int32>& Pair : Run.Items) if (const FScrapItemDef* I = B.FindItem(Pair.Key); I) { Mine.Add(I); Things += Pair.Value; }
	Mine.StableSort([](const FScrapItemDef& X, const FScrapItemDef& Y) { return X.Tier != Y.Tier ? X.Tier > Y.Tier : X.DisplayName < Y.DisplayName; });
	for (const FScrapItemDef* I : Mine)
	{
		const int32 Count = Run.Items.FindRef(I->Id);
		// Lines that belong together keep their comma.
		FString Total = UScrapRun::DescribeMods(I->Mods, Count, Regen).Replace(TEXT("\n"), TEXT(",  "));
		Add(ItemPicture(*I), I->DisplayName, UScrapRun::RarityName(I->Tier) + FString(TEXT(" item")), Count, UScrapRun::DescribeItem(*I, Regen), Count > 1 ? Total : FString(), Bright(I->Tier));
	}
	const TSharedRef<SWidget> Body = Rows > 0 ? StaticCastSharedRef<SWidget>(List) : Label(TEXT("Nothing yet"), 14, Soft, false);
	const TSharedRef<SWidget> Inside = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(6, 0, 6, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left)[ Label(FString::Printf(TEXT("What you ended with:  %d weapons,  %d items"), Run.Weapons.Num(), Things), 15) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Hint(TEXT("Scroll with the mouse wheel or the arrow keys"), TEXT("Scroll with the right stick")), 11, Soft, false) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 4)
		[ Row(SNullWidget::NullWidget, Text(TEXT("Name"), 12, ScrapStyle::Gold, true, 0.f), Text(TEXT("Owned"), 12, ScrapStyle::Gold, true, 0.f), Text(TEXT("What it does"), 12, ScrapStyle::Gold, true, 0.f), Text(TEXT("All together"), 12, ScrapStyle::Gold, true, 0.f)) ]
		+ SVerticalBox::Slot().FillHeight(1)[ SAssignNew(ItemList, SScrollBox).ScrollBarAlwaysVisible(true) + SScrollBox::Slot()[ Body ] ];
	ItemList->SetScrollOffset(Place);
	return SNew(SBox).HeightOverride(Tall)[ Panel(Inside, Wide, 10) ];
}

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

void SScrapRoot::RerollLevelUp()
{
	AScrapGameMode* Game = GetGame();
	if (!Game || FPlatformTime::Seconds() - OpenedAt < 0.4) return; // it can open in the middle of a fight
	AScrapAudio::Play(Game, Game->RerollLevelUp() ? "Reroll" : "Deny");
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

/** Keeps a card for the next shop. A locked one is chained up, with the word on the padlock. */
TSharedRef<SWidget> SScrapRoot::MakeLock(int32 Index, bool bLocked)
{
	const TSharedRef<SOverlay> Lock = SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[ MakeButton(bLocked ? TEXT(" ") : Hint(TEXT("Lock"), TEXT("Lock  (X)")), false, [this, Index]() { ToggleLock(Index); }, true, 14, 0.f, FString::Printf(TEXT("Lock %d"), Index + 1)) ];
	if (bLocked)
	{
		Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)[ SNew(SImage).Image(ScrapStyle::Picture(TEXT("Lock_Chain"), 52)).Visibility(EVisibility::HitTestInvisible) ];
		Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 7)[ SNew(SBox).Visibility(EVisibility::HitTestInvisible)[ Label(TEXT("LOCKED"), 13, ScrapStyle::Gold) ] ];
	}
	else Lock->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, Controller->IsUsingPad() ? 100 : 66, 5)[ SNew(SImage).Image(ScrapStyle::Picture(TEXT("Lock_Open"), 24)).Visibility(EVisibility::HitTestInvisible) ];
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
		return SNew(SBox).WidthOverride(CardWide).HeightOverride(CardTall)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Label(TEXT("Sold"), 22, ScrapStyle::Muted) ] ];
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
	const float Tall = Offer.Kind == EScrapOfferKind::Weapon ? (Lines > 3 ? 46.f : 74.f) : Lines > 6 ? 36.f : Lines > 4 ? 58.f : Lines > 3 ? 68.f : Lines > 2 ? 78.f : Lines > 1 ? 100.f : 116.f;
	const float Wrap = CardWide - 32.f;
	if (!Top) Top = Label(Kind, 13, Accent, true, Wrap);
	if (!Middle) Middle = Fit(WithWarning(WithLinks(Label(Effect, 16, ScrapStyle::Cream, true, Wrap), Links, 13, Source), Waste, 13, Wrap), VAlign_Center);
	const TSharedRef<SWidget> Card = SNew(SBox).WidthOverride(CardWide).HeightOverride(CardTall)
	[
		SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Offer.Kind == EScrapOfferKind::Special ? 4 : Offer.Tier, Offer.bLocked)).Padding(FMargin(14, 10))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).HeightOverride(24).VAlign(VAlign_Center)[ Top.ToSharedRef() ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)[ Label(Name, 19, Offer.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Offer.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream, true, Wrap) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)[ Glowing(Image, Tall, Offer.Tier) ]
			+ SVerticalBox::Slot().FillHeight(1).Padding(0, 2)[ Middle.ToSharedRef() ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 6)[ Label(Flavor, 11, ScrapStyle::Cream.CopyWithNewOpacity(0.55f), false, Wrap) ]
			+ SVerticalBox::Slot().AutoHeight()[ MakeButton(FString::Printf(TEXT("Buy  %d"), Offer.Price), bAfford, [this, Index]() { Buy(Index); }, bAfford, 16, 0.f, FString::Printf(TEXT("Buy %d"), Index + 1)) ]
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
		const FLinearColor Color = bCapped ? ScrapStyle::Gold : Stat == EScrapStat::MaxHP || Value == 0 ? ScrapStyle::Cream : UScrapRun::IsGood(Stat, Value) ? ScrapStyle::Green : ScrapStyle::Red;
		const FString Name = TEXT("Stat ") + StatId(Stat);
		TSharedRef<SWidget> Mark = SNullWidget::NullWidget;
		if (float Low = 0.f, High = 0.f; !bCapped && Run.GetGoal(Stat, GoalRound, Low, High)) Mark = SNew(SGoalMark).Way(UScrapRun::CompareGoal(Has, Low, High));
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
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(26).HAlign(HAlign_Left)[ Picture(TEXT("Stat_") + StatId(Stat), 19) ] ]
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
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Hint(TEXT("Point at one to see what it does"), TEXT("Go to one to see what it does")), 11, Soft, false) ]
		]
		+ SVerticalBox::Slot().FillHeight(1)[ SAssignNew(StatList, SScrollBox).ScrollBarAlwaysVisible(!bStatGrid) + SScrollBox::Slot().Padding(0, 0, 6, 0)[ Lists ] ];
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
	FString Now;
	if (Controller->IsUsingPad())
	{
		if (IsStatRow(Selected)) Now = Selected;
		// On the buttons of a weapon you hold, that weapon.
		else if (Selected.StartsWith(TEXT("Sell ")) || Selected.StartsWith(TEXT("Combine ")))
			for (const TPair<FString, TWeakPtr<SWidget>>& G : GunCards) if (G.Key.StartsWith(TEXT("Gun ") + Selected.RightChop(Selected.Find(TEXT(" ")) + 1) + TEXT(" "))) Now = G.Key;
	}
	else for (const TPair<FString, TWeakPtr<SWidget>>& B : Buttons) if (IsStatRow(B.Key) && B.Value.IsValid() && B.Value.Pin()->IsHovered()) { Now = B.Key; break; }
	if (!Controller->IsUsingPad() && Now.IsEmpty()) for (const TPair<FString, TWeakPtr<SWidget>>& G : GunCards) if (G.Value.IsValid() && G.Value.Pin()->IsHovered()) { Now = G.Key; break; }
	AScrapGameMode* Game = GetGame();
	const TSharedPtr<SWidget> Gun = GunCards.Contains(Now) ? GunCards[Now].Pin() : nullptr;
	if (!Now.IsEmpty() && (!Game || !(Gun || IsRowVisible(Now)))) Now.Reset();
	if (Now != TipFor)
	{
		TipFor = Now;
		Tip->SetVisibility(Now.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
		if (Gun)
		{
			Tip->SetContent(GunTip(Now));
			Tip->GetParentWidget()->SlatePrepass(Geometry.Scale); // what is around it too, or its first frame has the size of the last one
		}
		else if (!Now.IsEmpty())
		{
			const UScrapRun& Run = *Game->GetRun();
			const EScrapStat Stat = static_cast<EScrapStat>(StaticEnum<EScrapStat>()->GetValueByNameString(Now.RightChop(5)));
			auto Text = [](const FString& What, int32 Size, const FLinearColor& Color, bool bBold = false) { return SNew(STextBlock).Text(FText::FromString(What)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(300.f); };
			const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[ Picture(TEXT("Stat_") + StatId(Stat), 28) ]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ Text(UScrapRun::StatName(Stat), 18, ScrapStyle::Gold, true) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("%g"), FMath::RoundToFloat(Run.GetStat(Stat) * 10.f) / 10.f), 18, ScrapStyle::Cream, true) ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[ Text(StatHelp(Stat), 14, ScrapStyle::Cream) ];
			if (const FString Means = StatNow(Run, Stat); !Means.IsEmpty()) Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[ Text(Means, 14, ScrapStyle::Green, true) ];
			// What the mark beside it means.
			if (float Low = 0.f, High = 0.f; !Run.IsCapped(Stat) && Run.GetGoal(Stat, GetGame()->GetGoalRound(), Low, High))
			{
				const int32 Way = UScrapRun::CompareGoal(Run.GetStat(Stat), Low, High);
				Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[ Text(FString::Printf(TEXT("%s for round %d. Winning builds often have %.0f to %.0f."), Way < 0 ? TEXT("Low") : Way > 0 ? TEXT("More than enough") : TEXT("About right"), GetGame()->GetGoalRound(), Low, High), 14, Way < 0 ? ScrapStyle::Orange : ScrapStyle::Green) ];
			}
			if (const TOptional<float> Cap = Run.GetStatCap(Stat))
				Lines->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[ Run.IsCapped(Stat) ? Text(FString::Printf(TEXT("At its max of %.0f. More does nothing."), *Cap), 14, ScrapStyle::Orange, true) : Text(FString::Printf(TEXT("It stops at %.0f."), *Cap), 14, Soft) ];
			Tip->SetContent(SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(ScrapStyle::Gold).Padding(1.5f)
				[ SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(FLinearColor(0.02f, 0.021f, 0.03f, 1.f)).Padding(14)[ Lines ] ]);
			Tip->GetParentWidget()->SlatePrepass(Geometry.Scale); // what is around it too, or its first frame has the size of the last one
		}
	}
	if (Gun)
	{
		// Right above the weapon, so that it and its buttons stay in sight.
		const FGeometry& Card = Gun->GetCachedGeometry();
		const FVector2D Size = Tip->GetDesiredSize() * 1.2f, From = Geometry.AbsoluteToLocal(Card.LocalToAbsolute(FVector2D::ZeroVector)), To = Geometry.AbsoluteToLocal(Card.LocalToAbsolute(Card.GetLocalSize()));
		TipAt.X = FMath::Clamp((From.X + To.X - Size.X) * 0.5, 10.0, FMath::Max(10.0, Geometry.GetLocalSize().X - Size.X - 10.0));
		TipAt.Y = FMath::Max(10.0, From.Y - Size.Y - 10.0);
		return;
	}
	FVector2D Middle;
	if (Now.IsEmpty() || !CentreOf(Now, Middle)) return;
	// Left of the list where there is room, or else to the right.
	const FGeometry& List = StatList->GetCachedGeometry();
	const FVector2D Size = Tip->GetDesiredSize() * 1.2f;
	const float Left = Geometry.AbsoluteToLocal(List.LocalToAbsolute(FVector2D::ZeroVector)).X - 24.f, Right = Geometry.AbsoluteToLocal(List.LocalToAbsolute(List.GetLocalSize())).X + 24.f;
	const float Wide = Geometry.GetLocalSize().X;
	if (const TSharedPtr<SWidget> Card = LootCard.Pin(); Card && bStatGrid)
	{
		// The stats under a mystery box fill the width of the screen. Right above them, on the near side of the item, nothing is covered.
		const FGeometry& G = Card->GetCachedGeometry();
		const float X = Geometry.AbsoluteToLocal(Middle).X, From = Geometry.AbsoluteToLocal(G.LocalToAbsolute(FVector2D::ZeroVector)).X, To = Geometry.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize())).X;
		TipAt.X = X <= (From + To) * 0.5f + 1.f ? FMath::Clamp(X - Size.X * 0.5, 10.0, FMath::Max(10.0, From - Size.X - 16.0)) : FMath::Clamp(X - Size.X * 0.5, To + 16.0, FMath::Max(To + 16.0, Wide - Size.X - 10.0));
		TipAt.Y = FMath::Max(10.0, Geometry.AbsoluteToLocal(List.LocalToAbsolute(FVector2D::ZeroVector)).Y - Size.Y - 50.0);
		return;
	}
	TipAt.X = Left - Size.X > 10.f ? Left - Size.X : FMath::Clamp(static_cast<double>(Right), 10.0, FMath::Max(10.0, Wide - Size.X - 10.0));
	TipAt.Y = FMath::Clamp(Geometry.AbsoluteToLocal(Middle).Y - Size.Y * 0.5, 10.0, FMath::Max(10.0, Geometry.GetLocalSize().Y - Size.Y - 10.0));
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
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(W->DisplayName + TierName(Own.Tier), 18, Own.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Own.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 8)[ SetBadges(*W, &Run, 11) ]
		+ SVerticalBox::Slot().AutoHeight()[ WeaponTable(*W, Own.Tier, 294.f, 14, HAlign_Center, &Run) ];
	if (const float Base = UScrapRun::WeaponDamage(*W, Own.Tier), Now = Run.GetWeaponDamage(*W, Own.Tier); FMath::Abs(Now - Base) > Base * 0.005f)
		Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[ Label(FString::Printf(TEXT("%.1f damage without your stats"), Base), 12, Soft, false) ];
	if (Own.bFought)
	{
		const double Total = Run.GetRoundDamage();
		Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)[ Label(FString::Printf(TEXT("Last round: %s (%.0f%%), %d %s"), *Amount(Own.RoundDamage), Total > 0.0 ? 100.0 * Own.RoundDamage / Total : 0.0, Own.RoundKills, Own.RoundKills == 1 ? TEXT("kill") : TEXT("kills")), 13, ScrapStyle::Gold) ];
	}
	return SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(ScrapStyle::Gold).Padding(1.5f)
		[ SNew(SBorder).BorderImage(ScrapStyle::White()).BorderBackgroundColor(FLinearColor(0.02f, 0.021f, 0.03f, 1.f)).Padding(14)[ Lines ] ];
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
		Grid->AddSlot(i % Columns, i / Columns)[ SNew(SBox).WidthOverride(48).HeightOverride(62).Padding(FMargin(2, 6))[ Fit(Picture(Images[i], 44), VAlign_Center) ] ];
	if (Shown < Images.Num())
		Grid->AddSlot(Shown % Columns, Shown / Columns)[ SNew(SBox).WidthOverride(48).HeightOverride(62).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Label(FString::Printf(TEXT("+%d"), Images.Num() - Shown), 16, Soft) ] ];
	const TSharedRef<SWidget> Body = Images.IsEmpty() ? StaticCastSharedRef<SWidget>(SNew(SBox).HAlign(HAlign_Center)[ Label(TEXT("Nothing yet"), 12, Soft, false) ]) : StaticCastSharedRef<SWidget>(Grid);

	const TFunction<void()> Open = [this]() { AScrapAudio::Play(Controller.Get(), "Click"); OpenPage(EScrapPage::Items); };
	TSharedPtr<SButton> Button;
	const TSharedRef<SWidget> Result = SNew(SBox).WidthOverride(320)
	[
		SAssignNew(Button, SButton).ButtonStyle(ScrapStyle::Button(false)).IsFocusable(false).ContentPadding(FMargin(12, 8)).HAlign(HAlign_Fill)
		.OnHovered_Lambda([PC = Controller]() { AScrapAudio::Play(PC.Get(), "Hover"); })
		.OnClicked_Lambda([this, Open]() { Selected = TEXT("Items"); Open(); return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 5)[ Label(Hint(TEXT("Items  (see all)"), TEXT("Items  (B)")), 15) ]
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
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Name)).Font(ScrapStyle::Font(13, true)).ColorAndOpacity(Color).WrapTextAt(220.f) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Effect)).Font(ScrapStyle::Font(12, false)).ColorAndOpacity(Soft).WrapTextAt(220.f) ]
			]
		];
	};
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName + TEXT("  (special)"), SpecialEffect(*S), FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
	// The newest first.
	for (int32 i = Run.ItemOrder.Num() - 1; i >= 0; --i)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run.ItemOrder[i]))
			Add(ItemPicture(*I), I->DisplayName + (Run.Items.FindRef(I->Id) > 1 ? FString::Printf(TEXT("  x%d, each:"), Run.Items.FindRef(I->Id)) : FString()), Run.DescribeForMe(*I), FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f));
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
	auto Left = [](const FString& Text, int32 Size, const FLinearColor& Color, bool bBold) { return SNew(STextBlock).Text(FText::FromString(Text)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(270.f); };
	auto Add = [&](const FString& Image, const FString& Name, const FString& Kind, const FString& Effect, const FString& Flavor, int32 Tier, const FLinearColor& Color)
	{
		Grid->AddSlot(Count % 3, Count / 3)
		[
			SNew(SBox).WidthOverride(430)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(Tier)).Padding(FMargin(12, 10))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)[ SNew(SBox).WidthOverride(110).HAlign(HAlign_Center)[ Picture(Image, 84) ] ]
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
	if (const FScrapSpecialDef* S = Run.GetSpecial()) Add(S->Picture, S->DisplayName, TEXT("Special"), SpecialEffect(*S), S->Description, 4, FMath::Lerp(S->Color, FLinearColor::White, 0.3f));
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
		Add(ItemPicture(*I), I->DisplayName + (Have > 1 ? FString::Printf(TEXT("  x%d"), Have) : FString()), UScrapRun::RarityName(I->Tier) + FString(TEXT(" item")), Effect, I->Description, I->Tier, FMath::Lerp(ScrapStyle::Tier(I->Tier), FLinearColor::White, 0.45f));
	}
	const TSharedRef<SWidget> Body = Count > 0 ? StaticCastSharedRef<SWidget>(Grid) : StaticCastSharedRef<SWidget>(Label(TEXT("Nothing yet. Items you buy or find in mystery boxes show up here."), 18, Soft, false));
	return Frame(TEXT("YOUR ITEMS"), Line(TEXT("Everything you own and what it gives you, the newest first.")),
		SNew(SBox).HeightOverride(BodyHeight)[ SAssignNew(HelpList, SScrollBox).ScrollBarAlwaysVisible(Count > 0) + SScrollBox::Slot().HAlign(HAlign_Center)[ Body ] ],
		FString(), MakeButton(FString::Printf(TEXT("Close  (%s)"), *Hint(TEXT("Esc"), TEXT("B"))), true, [this]() { ClosePage(); }, true, 20, 260, TEXT("Close items")), 0.9f);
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
			Grid->AddSlot(i % Columns, i / Columns)[ SNew(SBox).WidthOverride(Wide).HeightOverride(68)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).HAlign(HAlign_Center).VAlign(VAlign_Center)[ Label(TEXT("Empty slot"), 12, ScrapStyle::Muted, false) ] ] ];
			continue;
		}
		const FScrapOwnedWeapon& Own = Run.Weapons[i];
		const FScrapWeaponDef* W = B.FindWeapon(Own.Id);
		const FLinearColor Color = Own.Tier > 1 ? FMath::Lerp(ScrapStyle::Tier(Own.Tier), FLinearColor::White, 0.35f) : ScrapStyle::Cream;
		const float Share = Total > 0.0 ? static_cast<float>(Own.RoundDamage / Total) : 0.f;

		const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ Fit(Label((W ? W->DisplayName : TEXT("?")) + TierName(Own.Tier), 14, Color), VAlign_Center) ];
		if (W)
		{
			// What it does now, with your stats. Pointing at it shows the rest.
			const float Hit = Run.GetWeaponDamage(*W, Own.Tier);
			const FString One = Hit < 10.f ? FString::Printf(TEXT("%.1f"), Hit) : FString::Printf(TEXT("%.0f"), Hit);
			Middle->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 1, 0, 0)
			[
				Fit(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ Label(W->Pellets > 1 ? FString::Printf(TEXT("%s x %d"), *One, W->Pellets) : One, 12, ScrapStyle::Cream) ]
				// With many slots the cards are narrow, so a picture says it.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 7, 0)[ Slots > 6 ? Picture(TEXT("Stat_Damage"), 15) : StaticCastSharedRef<SWidget>(Label(TEXT("damage"), 11, Soft, false)) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Label(FString::Printf(TEXT("%.1f"), Run.GetWeaponRate(*W)), 12, ScrapStyle::Cream) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)[ Label(TEXT("/ sec"), 11, Soft, false) ], VAlign_Center)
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
						+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(FMath::Clamp(Share, 0.f, 1.f) * 108.f)[ SNew(SImage).Image(ScrapStyle::White()).ColorAndOpacity(ScrapStyle::Gold) ] ]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)[ Label(FString::Printf(TEXT("%.0f%%"), Share * 100.f), 10, Soft) ]
			];
		}
		else Middle->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 3, 0, 0)[ Label(TEXT("New"), 12, ScrapStyle::Teal) ];

		const TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
		if (Run.CanCombine(i))
			Side->AddSlot().AutoHeight().Padding(0, 0, 0, 3)[ MakeButton(TEXT("Combine"), true, [this, i]() { GetGame()->GetRun()->TryCombine(i); AScrapAudio::Play(Controller.Get(), "Combine"); Notice.Reset(); Rebuild(); }, true, Slots > 6 ? 11 : 10, Slots > 6 ? 70 : 66, FString::Printf(TEXT("Combine %d"), i + 1)) ];
		Side->AddSlot().AutoHeight()[ MakeButton(FString::Printf(TEXT("Sell +%d"), Run.GetSellValue(i)), false, [this, i]() { GetGame()->GetRun()->SellWeapon(i); AScrapAudio::Play(Controller.Get(), "Sell"); Notice.Reset(); Rebuild(); }, Run.Weapons.Num() > 1, Slots > 6 ? 11 : 10, Slots > 6 ? 70 : 66, FString::Printf(TEXT("Sell %d"), i + 1)) ];

		TSharedPtr<SBorder> Card;
		Grid->AddSlot(i % Columns, i / Columns)
		[
			SNew(SBox).WidthOverride(Wide).HeightOverride(68)
			[
				SAssignNew(Card, SBorder).BorderImage(ScrapStyle::CardBrush(Own.Tier)).Padding(FMargin(6, 1)).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)[ SNew(SBox).WidthOverride(54).HAlign(HAlign_Center)[ Picture(TEXT("Gun_") + Own.Id.ToString(), 34) ] ]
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
	if (!Run.GetCharacter().WeaponMods.IsEmpty()) Classes->AddSlot()[ Label(FString::Printf(TEXT("Holding %d:  %s"), Run.Weapons.Num(), *UScrapRun::DescribeMods(Run.GetCharacter().WeaponMods, Run.Weapons.Num()).Replace(TEXT("\n"), TEXT(", "))), 12, Soft) ];

	FString Last;
	if (bFought) Last = FString::Printf(TEXT("Last round:  %s damage,  %d kills"), *Amount(Total), Run.GetRoundKills());
	if (bFought && !bUnarmed && Run.OtherDamage >= 1.f) Last += FString::Printf(TEXT("   (%s from items)"), *Amount(Run.OtherDamage));
	// Always the same size, however many weapons and classes there are, so the box and the cards in it never grow or shrink during a run.
	const int32 RowsOfGuns = FMath::DivideAndRoundUp(FMath::Max(Slots, Run.Weapons.Num()), Columns);
	const TSharedRef<SWidget> Inside = SNew(SBox).WidthOverride(All).HeightOverride(bUnarmed ? 100.f : 24.f + RowsOfGuns * 74.f + (Slots > 6 ? 102.f : 53.f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(3, 0, 3, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Left).VAlign(VAlign_Center)[ Label(bUnarmed ? FString::Printf(TEXT("Explodes when hurt:  %.0f damage"), Run.GetHurtBlast() * Run.GetExplosiveMultiplier()) : FString::Printf(TEXT("Weapons  %d / %d"), Run.Weapons.Num(), Slots), 15) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Last, 12, Soft, false) ]
		]
		+ SVerticalBox::Slot().AutoHeight()[ Grid ]
		+ SVerticalBox::Slot().FillHeight(1).Padding(3, 5, 3, 0)[ Fit(Classes, VAlign_Top) ]
	];
	return SNew(SBox).WidthOverride(646).HeightOverride(308)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(12.f)[ Fit(Inside, VAlign_Top) ] ];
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
	if (Game->GetHarvestLeft() > 0) Sub += FString::Printf(TEXT("        Harvest %d%%: +%d of the %d bolts you missed"), FMath::RoundToInt(Game->GetHarvestedPart() * 100.f), Game->GetHarvested(), Game->GetHarvestLeft());
	if (Game->GetSalvagePaid() > 0) Sub += FString::Printf(TEXT("        Round pay: +%d"), Game->GetSalvagePaid());

	// Starting at 1 HP is easy to forget, so it stays on the screen until the round starts.
	const TSharedRef<SHorizontalBox> Told = SNew(SHorizontalBox);
	if (Run.bHurtNext)
	{
		Told->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(ScrapStyle::Pill()).Padding(FMargin(16, 2))
			.BorderBackgroundColor_Lambda([]() { return FSlateColor(FMath::Lerp(FLinearColor(0.62f, 0.f, 0.f), FLinearColor(1.f, 0.015f, 0.01f), 0.5f + 0.5f * FMath::Sin(FPlatformTime::Seconds() * 3.5))); })
			[ Label(TEXT("Careful! You start the next round with 1 HP"), 17, FLinearColor::White) ]
		];
	}
	if (!Notice.IsEmpty()) Told->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Run.bHurtNext ? 20 : 0, 0, 0, 0)[ Label(Notice, 16, ScrapStyle::Orange, false) ];

	// Who is waiting in the next round. The row keeps its height, so nothing moves when it is empty.
	const TSharedRef<SHorizontalBox> Coming = SNew(SHorizontalBox);
	for (const FScrapEnemyDef* Boss : Game->GetBossesOf(Next))
	{
		const bool bFirst = Coming->NumSlots() == 0;
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)[ Label(!bFirst ? TEXT("and") : Boss->bMiniBoss ? TEXT("Next: mini boss") : TEXT("Next: boss"), 13, ScrapStyle::Orange, false) ];
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Picture(TEXT("Enemy_") + Boss->Id.ToString(), 24) ];
		Coming->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 6, 0)[ Label(Boss->DisplayName, 13, ScrapStyle::Cream, false) ];
	}

	return Frame(TEXT("SALVAGE SHOP"),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[ Picture(TEXT("Stat_Salvage"), 34) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Game->HasFreeMoney() ? FString(TEXT("Unlimited bolts")) : FString::Printf(TEXT("%d bolts"), Run.Bolts), 24, ScrapStyle::Gold) ]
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
				+ SVerticalBox::Slot().AutoHeight()[ MakeButton(FString::Printf(TEXT("Reroll  %s  (%s)"), Run.GetRerollCost() > 0 ? *FString::FromInt(Run.GetRerollCost()) : Run.GetFreeRerolls() > 1 ? *FString::Printf(TEXT("free x%d"), Run.GetFreeRerolls()) : TEXT("free"), *Hint(TEXT("R"), TEXT("hold Y"))), Run.IsShelfEmpty(), [this]() { Reroll(); }, Run.Bolts >= Run.GetRerollCost(), 18, 320, TEXT("Reroll")) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[ MakeButton((bNever ? FString(TEXT("Start the fight")) : bBossNext ? (Game->GetBoss() ? TEXT("Face ") + Game->GetBoss()->DisplayName : FString(TEXT("Face the boss"))) : FString::Printf(TEXT("Start round %d"), Next)) + Hint(TEXT("  (Enter)"), TEXT("")), true, [Game]() { if (Game.IsValid()) Game->LeaveShop(); }, true, 18, 320, TEXT("Next round"), Controller->IsUsingPad() ? TSharedPtr<SWidget>(SNew(SViewIcon)) : nullptr) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).MaxDesiredWidth(320).HeightOverride(26)[ Fit(Coming, VAlign_Center) ] ]
				+ SVerticalBox::Slot().AutoHeight()[ BuildShopItems() ]
			]
		],
		FString(), SNullWidget::NullWidget, 0.82f);
}

void SScrapRoot::SetMode(EScrapMode Mode)
{
	UScrapSave::Get().Mode = Mode;
	UScrapSave::Get().Store();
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
	const TSharedRef<SWidget> Result = Frame(TEXT("MYSTERY BOX"), Line(Run.PendingBoxes > 1 ? FString::Printf(TEXT("Free, and yours to keep or recycle.  %d more to open."), Run.PendingBoxes - 1) : FString(TEXT("It is free. Keep what is inside, or recycle it for bolts.")), 20), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SAssignNew(Whole, SBox).WidthOverride(480).HeightOverride(520)
			[
				SNew(SBorder).BorderImage(ScrapStyle::CardBrush(I->Tier)).Padding(14)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(UScrapRun::RarityName(I->Tier) + FString(TEXT(" item")) + (Have > 0 ? FString::Printf(TEXT("  (have %d)"), Have) : FString()), 16, Shade) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)[ Label(I->DisplayName, 27, ScrapStyle::Cream, true, 430.f) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6)[ Glowing(ItemPicture(*I), 128, I->Tier) ]
					+ SVerticalBox::Slot().FillHeight(1).Padding(0, 4)[ Fit(WithWarning(WithLinks(Label(Run.DescribeForMe(*I), 19, ScrapStyle::Cream, true, 430.f), Run.GetLinked(I->Mods, I), 16, LinkSource(Run, I->Mods, Run.GetLinked(I->Mods, I))), Run.CapWarning(*I), 14, 430.f), VAlign_Center) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)[ Label(I->Description, 14, Soft, false, 430.f) ]
					+ SVerticalBox::Slot().AutoHeight()[ MakeButton(bPad ? TEXT("Take it  (A)") : TEXT("Take it  (1)"), true, [this]() { TakeLoot(true); }, true, 20, 0.f, TEXT("Take it")) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[ MakeButton(Bin + (bPad ? TEXT("  (hold Y)") : TEXT("  (2)")) + (GetGame()->IsEndless() ? FString() : FString::Printf(TEXT("    +%d"), Run.GetRecycleValue())), false, [this]() { TakeLoot(false); }, true, 18, 0.f, TEXT("Recycle"), GetGame()->IsEndless() ? nullptr : Picture(TEXT("Stat_Salvage"), 26).ToSharedPtr()) ]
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
static TSharedRef<SWidget> ChoiceCard(float Wide, float Tall, int32 Tier, const FString& Image, const FString& Name, const FLinearColor& Color, const FString& Kind, TSharedRef<SWidget> What, TSharedRef<SWidget> Button)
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
					+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HAlign(HAlign_Left).HeightOverride(34)[ Fit(Label(Name, 21, Color), VAlign_Center) ] ]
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
				MakeButton(bPad ? FString(TEXT("Choose")) : FString::Printf(TEXT("Choose  (%d)"), i + 1), false, [this, i]() { PickSpecial(i); }, true, 24, 0.f, FString::Printf(TEXT("Pick %d"), i + 1)))
		];
	}
	return Frame(TEXT("CHOOSE YOUR SPECIAL"), Line(TEXT("You get one, and keep it for the whole run."), 20), SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 90, 0, 0)[ Cards ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 36, 0, 0)[ Label(FString::Printf(TEXT("Deal damage to charge it, then press %s. It starts empty every round."), *ScrapKeys::Hint("Special", bPad)), 18, Soft, false) ],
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
	auto Key = [](const FString& Name) { return SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.16f, 0.16f, 0.19f, 1.f)).Padding(FMargin(10, 4))[ Label(Name, 15) ]; };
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
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(UScrapRun::DescribeMods({ Choice.Mod }, 1.f, Run.GetCharacter().RegenScale), 18, ScrapStyle::Green, true, 280.f) ],
			Run.GetLinked({ Choice.Mod }), 15, LinkSource(Run, { Choice.Mod }, Run.GetLinked({ Choice.Mod }))),
			Run.CapWarning({ Choice.Mod }), 14, 320.f);
		Cards->AddSlot().AutoWidth().Padding(i ? 14 : 0, 0, 0, 0)
		[
			ChoiceCard(364, 310, Choice.Tier, StatPicture({ Choice.Mod }), Name + TierName(Choice.Tier), Color, TEXT("Upgrade"), What,
				MakeButton(bPad ? FString(TEXT("Choose")) : FString::Printf(TEXT("Choose  (%d)"), i + 1), false, [this, i]() { PickLevelUp(i); }, true, 24, 0.f, FString::Printf(TEXT("Pick %d"), i + 1)))
		];
	}
	const TSharedRef<SWidget> Top = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Line(FString::Printf(TEXT("Level %d.  Choose one.%s"), Run.Level - Run.PendingLevels + 1, Run.PendingLevels > 1 ? *FString::Printf(TEXT("  %d more to go."), Run.PendingLevels - 1) : TEXT("")), 20) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(36, 0, 8, 0)[ Picture(TEXT("Stat_Salvage"), 28) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(GetGame()->HasFreeMoney() ? FString(TEXT("Unlimited bolts")) : FString::Printf(TEXT("%d bolts"), Run.Bolts), 20, ScrapStyle::Gold) ];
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
					+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(FString::Printf(TEXT("REROLL  \u2013  %d"), Cost), false, [this]() { RerollLevelUp(); }, Run.Bolts >= Cost, 22, 330, TEXT("Reroll level"), Picture(TEXT("Stat_Salvage"), 28)) ]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(24, 0, 0, 0)[ BuildStats(380, 690) ],
		FString(), SNullWidget::NullWidget, 0.75f, ScrapStyle::Green);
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
	else if (!ScrapKeys::IsAllowed(Key, bPad)) KeyNote = bPad ? TEXT("Press a button on the controller, or Esc to cancel.") : TEXT("Press a key or mouse button, or Esc to cancel.");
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
				KeyNote = FString::Printf(TEXT("\"%s\" has no %s now. Give it a new one."), A.Label, First == 0 ? TEXT("key") : TEXT("controller button"));
	if (Controller.IsValid()) Controller->ApplyKeys();
	Rebuild();
}

TSharedRef<SWidget> SScrapRoot::BuildKeys()
{
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	auto Row = [&](const TSharedRef<SWidget>& Name, TFunctionRef<TSharedRef<SWidget>(int32)> Cell)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(230).HAlign(HAlign_Left)[ Name ] ];
		for (int32 i = 0; i < ScrapKeys::NumSlots; ++i)
			Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(i == 2 ? 26 : 5, 0, 0, 0)[ SNew(SBox).WidthOverride(200).HAlign(HAlign_Fill)[ Cell(i) ] ];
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
			return MakeButton(bWaiting ? FString(i >= 2 ? TEXT("Press a button") : TEXT("Press a key")) : ScrapKeys::Name(ScrapKeys::Get(A.Id, i)), bWaiting,
				[this, Id = A.Id, i]() { KeyAction = Id; KeySlot = i; KeyNote.Reset(); Rebuild(); }, true, 15, 200, FString::Printf(TEXT("%s %d"), *A.Id.ToString(), i + 1));
		});
	return Frame(TEXT("CONTROLS"), Label(KeyNote.IsEmpty() ? FString(TEXT(" ")) : KeyNote, 17, ScrapStyle::Gold), Panel(Rows, 1130, 24),
		TEXT("Click a control, then press what you want to use. Esc cancels, and Delete empties a spare. Aiming always uses the mouse and right stick."),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ MakeButton(TEXT("Reset controls"), false, [this]() { ScrapKeys::Reset(); KeyAction = NAME_None; KeyNote = TEXT("Controls are back to normal."); if (Controller.IsValid()) Controller->ApplyKeys(); Rebuild(); }, true, 18, 240) ]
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
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)[ SNew(SImage).Image_Lambda([Def]() { const FScrapAchievementDef* A = Def(); return ScrapStyle::Picture(A ? A->Picture : FString(TEXT("Badge_Normal")), 64); }) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(TEXT("Achievement completed"))).Font(ScrapStyle::Font(14, false)).ColorAndOpacity(ScrapStyle::Teal) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([Def]() { const FScrapAchievementDef* A = Def(); return FText::FromString(A ? A->DisplayName : FString()); }).Font(ScrapStyle::Font(22, true)).ColorAndOpacity(ScrapStyle::Gold) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text_Lambda([Def]() { const FScrapAchievementDef* A = Def(); return FText::FromString(A ? A->Description : FString()); }).Font(ScrapStyle::Font(14, false)).ColorAndOpacity(ScrapStyle::Cream) ]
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
		Tabs->AddSlot().AutoWidth().Padding(5, 0)[ MakeButton(AwardTabs[i], i == AwardTab, [this, i]() { TurnAwardTab(i - AwardTab); }, true, 18, 230, AwardButton(i)) ];
	const TSharedRef<SWidget> Body = AwardTab == 0 ? BuildAwards() : AwardTab == 1 ? BuildBadges() : AwardTab == 2 ? BuildRecords() : BuildLifetime();
	const FString Note = AwardTab == 0 ? FString::Printf(TEXT("%d of %d completed.  "), Save.NumCompleted(), UScrapBalance::Get().Achievements.Num()) : FString();
	return Frame(AwardTab == 3 ? TEXT("STATS") : TEXT("ACHIEVEMENTS"), Tabs, SNew(SBox).HeightOverride(BodyHeight)[ Body ], Note + TEXT("Runs with cheats, or continued after losing, are not counted."),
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
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)[ SNew(SBox).WidthOverride(76).HAlign(HAlign_Center)[ SNew(SImage).Image(ScrapStyle::Picture(A.Picture, A.Picture.StartsWith(TEXT("Map_")) ? 43 : A.Picture.StartsWith(TEXT("Gun_")) ? 46 : 72)).ColorAndOpacity(bDone ? FLinearColor::White : FLinearColor(0.22f, 0.22f, 0.25f)) ] ]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Label(A.DisplayName, 17, bDone ? ScrapStyle::Gold : ScrapStyle::Cream) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 5)[ Label(A.Description, 13, Soft, false, 275.f) ]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f)) ]
							+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(275.f * (bDone ? 1.f : FMath::Clamp<float>(Now / A.Target, 0.f, 1.f)))[ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(bDone ? FLinearColor(0.45f, 0.26f, 0.02f) : FLinearColor(0.03f, 0.25f, 0.25f)) ] ]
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
	for (const FScrapLevelDef& L : B.DifficultyLevels) Head->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(150).HAlign(HAlign_Center)[ Label(L.DisplayName, 16, ScrapStyle::Orange) ] ];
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
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)[ Label(Wins > 1 ? FString::Printf(TEXT("x%d"), Wins) : FString(), 14, ScrapStyle::Gold) ] ] ];
		}
		Table->AddSlot().AutoHeight().Padding(0, 1)[ Row ];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)[ Label(FString::Printf(TEXT("Win a 20 round run to earn that clanker's badge.  %.0f of %d earned."), Save.Progress("Badges"), B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num()), 16, ScrapStyle::Cream, false) ]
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
	auto Enemy = [&B](const FString& Id) { const int32 i = B.FindEnemyIndex(FName(Id)); return i != INDEX_NONE ? B.Enemies[i].DisplayName : ScrapHazard::Name(FName(Id)); };
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	auto Block = [&](const TCHAR* Title, const TArray<TPair<FString, FString>>& Lines)
	{
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 6)[ Label(Title, 18, ScrapStyle::Orange) ];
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

	Block(TEXT("Career"), { { TEXT("Time played"), Minutes >= 60 ? FString::Printf(TEXT("%d h %d min"), Minutes / 60, Minutes % 60) : FString::Printf(TEXT("%d min"), Minutes) }, { TEXT("Runs finished"), Number(Runs) }, { TEXT("Wins"), Number(Wins) }, { TEXT("Win rate"), Share(Wins, Runs) },
		{ TEXT("Rounds survived"), Total(TEXT("Rounds")) }, { TEXT("Rounds without a scratch"), Total(TEXT("CleanRounds")) }, { TEXT("Highest level"), Total(TEXT("BestLevel")) }, { TEXT("Times scrapped"), Total(TEXT("Deaths")) } });
	Block(TEXT("Scrapping"), { { TEXT("Evil clankers scrapped"), Total(TEXT("Kills")) }, { TEXT("Pink elites"), Total(TEXT("Elites")) }, { TEXT("Mini bosses"), Total(TEXT("MiniBosses")) }, { TEXT("Final bosses destroyed"), Total(TEXT("Bosses")) },
		{ TEXT("Bolt Bandits caught"), Total(TEXT("Bandits")) }, { TEXT("Scrapped by chickens"), Total(TEXT("ChickenKills")) }, { TEXT("Specials used"), Total(TEXT("Specials")) }, { TEXT("Data centers unplugged"), Total(TEXT("DataCenters")) } });
	Block(TEXT("Damage"), { { TEXT("Damage dealt"), Total(TEXT("Damage")) }, { TEXT("Biggest hit"), Total(TEXT("BestHit")) }, { TEXT("Hits landed"), Total(TEXT("HitsLanded")) }, { TEXT("Critical hits"), Share(Save.GetTotal("Crits"), Save.GetTotal("HitsLanded")) },
		{ TEXT("Damage taken"), Total(TEXT("DamageTaken")) }, { TEXT("Hits taken"), Total(TEXT("HitsTaken")) }, { TEXT("Dodged or blocked"), Number(Save.GetTotal("Dodges") + Save.GetTotal("Blocks")) }, { TEXT("Health repaired"), Total(TEXT("Healed")) } });
	Block(TEXT("Money"), { { TEXT("Bolts earned"), Total(TEXT("BoltsEarned")) }, { TEXT("Bolts spent"), Total(TEXT("BoltsSpent")) }, { TEXT("Most bolts held"), Total(TEXT("BestBoltsHeld")) }, { TEXT("Weapons bought"), Total(TEXT("WeaponsBought")) },
		{ TEXT("Items bought"), Total(TEXT("ItemsBought")) }, { TEXT("Weapons combined"), Total(TEXT("Combines")) }, { TEXT("Shop rerolls"), Total(TEXT("Rerolls")) } });
	Block(TEXT("Favourites"), { { TEXT("Clanker"), Who ? Who->DisplayName : FString(TEXT("-")) }, { TEXT("Weapon bought most"), Weapon ? Weapon->DisplayName : FString(TEXT("-")) }, { TEXT("Item bought most"), Item ? Item->DisplayName : FString(TEXT("-")) },
		{ TEXT("Scrapped most"), Victim }, { TEXT("That many times"), Number(Killed) }, { TEXT("Scrapped you most"), Nemesis }, { TEXT("That many times"), Number(Lost) } });
	Block(TEXT("Discovered"), { { TEXT("Items bought"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Item:")), NumItems) }, { TEXT("Weapons bought"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Gun:")), B.Weapons.Num()) }, { TEXT("Evil clankers scrapped"), FString::Printf(TEXT("%d of %d"), Save.CountKinds(TEXT("Kill:")), B.CountEnemyKinds()) },
		{ TEXT("Clankers that have won"), FString::Printf(TEXT("%.0f of %d"), Save.Progress("Clankers"), B.Characters.Num()) }, { TEXT("Win badges"), FString::Printf(TEXT("%.0f of %d"), Save.Progress("Badges"), B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num()) }, { TEXT("Mystery boxes found"), Total(TEXT("Boxes")) },
		{ TEXT("Distance"), FString::Printf(TEXT("%.1f km"), Save.GetTotal("Metres") / 1000.0) }, { TEXT("Jumps"), Total(TEXT("Jumps")) } });
	return Grid;
}

TSharedRef<SWidget> SScrapRoot::BuildRecords()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapSave& Save = UScrapSave::Get();
	RecordDifficulty = FMath::Clamp(RecordDifficulty, 0, B.DifficultyLevels.Num() - 1);
	const TSharedRef<SWidget> Places = MapTabs(RecordMap, TEXT("Record "));
	const FName Difficulty = UScrapSave::LevelKey(B.DifficultyLevels[RecordMode == EScrapMode::NeverEnding ? 0 : RecordDifficulty].Id, B.Maps[RecordMap].Id);
	const FScrapRecord R = RecordView == 0 ? Save.GetRecord(RecordMode, Difficulty) : Save.GetRecord(RecordMode, Difficulty, RecordView == 1);
	const bool bNever = RecordMode == EScrapMode::NeverEnding;
	auto Time = [](float T) { return T > 0.f ? UScrapRun::FormatTime(T) : FString(TEXT("-")); };
	auto Number = [](int64 N) { return N > 0 ? FText::AsNumber(N).ToString() : FString(TEXT("-")); };

	auto Tab = [this](const TSharedRef<SHorizontalBox>& Bar, const FString& Text, bool bOn, TFunction<void()> Pick)
	{
		Bar->AddSlot().AutoWidth().Padding(5, 0)[ MakeButton(Text, bOn, [this, Pick]() { Pick(); Rebuild(); }, true, 15, 160, TEXT("Record ") + Text) ];
	};
	const TSharedRef<SHorizontalBox> Modes = SNew(SHorizontalBox), Views = SNew(SHorizontalBox), Levels = SNew(SHorizontalBox);
	Tab(Modes, TEXT("20 rounds"), !bNever, [this]() { RecordMode = EScrapMode::Rounds; });
	Tab(Modes, TEXT("Never ending"), bNever, [this]() { RecordMode = EScrapMode::NeverEnding; });
	static const TCHAR* const ViewNames[] = { TEXT("Both views"), TEXT("First person"), TEXT("Overhead") };
	for (int32 i = 0; i < 3; ++i) Tab(Views, ViewNames[i], RecordView == i, [this, i]() { RecordView = i; });
	if (B.DifficultyLevels.Num() > 1 && !bNever)
		for (int32 i = 0; i < B.DifficultyLevels.Num(); ++i) Tab(Levels, B.DifficultyLevels[i].DisplayName, RecordDifficulty == i, [this, i]() { RecordDifficulty = i; });

	const TSharedRef<SUniformGridPanel> Tiles = SNew(SUniformGridPanel).SlotPadding(6.f);
	int32 Count = 0;
	auto Tile = [&](const TCHAR* Name, const FString& Value)
	{
		Tiles->AddSlot(Count % 4, Count / 4)
		[
			Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Value, 28, Value == TEXT("-") ? ScrapStyle::Muted : ScrapStyle::Gold) ]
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
		const TSharedRef<SVerticalBox> List = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 6)[ Label(Title, 18, ScrapStyle::Orange) ];
		for (int32 L = 0; L < Lines.Num(); ++L)
		{
			const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
			for (int32 i = 0; i < Lines[L].Num(); ++i) Line->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(Widths[i]).HAlign(HAlign_Left)[ Label(Lines[L][i], 13, L == 0 ? Soft : ScrapStyle::Cream, L > 0) ] ];
			List->AddSlot().AutoHeight()[ Line ];
		}
		if (Lines.Num() < 2) List->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14)[ Label(Empty, 15, Soft, false, 400.f) ];
		return List;
	};
	TArray<TArray<FString>> Top = { { TEXT("Clanker"), bNever ? TEXT("Survived") : TEXT("Round"), TEXT("Level"), TEXT("Scrapped"), TEXT("Score") } };
	for (const FScrapBestRun& T : R.Top)
	{
		const FScrapCharacterDef* Who = B.FindCharacter(T.Character);
		Top.Add({ Who ? Who->DisplayName : T.Character.ToString(), bNever ? Time(T.Time) : !T.bWon ? FString::FromInt(T.Round) : T.Time > 0.f ? TEXT("Won, +") + Time(T.Time) : FString(TEXT("Won")), FString::FromInt(T.Level), Number(T.Kills), Number(T.Score) });
	}
	TArray<TArray<FString>> Each = { bNever ? TArray<FString>{ TEXT("Clanker"), TEXT("Longest survived") } : TArray<FString>{ TEXT("Clanker"), TEXT("Best round"), TEXT("Wins"), TEXT("Endless") } };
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
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[ Panel(Table(TEXT("Best runs"), Top, { 130, 150, 80, 110, 90 }, TEXT("Finish a run to see it here.")), 600, 10) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[ Panel(Table(TEXT("Each clanker"), Each, { 150, bNever ? 200.f : 130.f, 90, 120 }, TEXT("")), 550, 10) ]
			]
		];
}
