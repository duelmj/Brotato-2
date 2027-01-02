#include "ScrapWidgets.h"
#include "Layout/ArrangedChildren.h"
#include "ScrapBalance.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapStyle.h"
#include "ScrapText.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace ScrapUI
{
	TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold, float Wrap)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(ScrapStyle::Font(Size, bBold)).ColorAndOpacity(Color)
			.Justification(ETextJustify::Center).WrapTextAt(Wrap);
	}

	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, float Width, float Pad)
	{
		return SNew(SBox).WidthOverride(Width)[ SNew(SBorder).BorderImage(ScrapStyle::PanelBrush()).Padding(Pad)[ Content ] ];
	}

	namespace
	{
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
						const float Best = FMath::FloorToFloat(FMath::Clamp(FMath::Min((Room.X + 0.5) / Wants.X, (Room.Y + 0.5) / Wants.Y), 0.05,
							1.0) * 200.0) / 200.f;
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
			virtual FVector2D ComputeDesiredSize(float LayoutScale) const override { return Scale < 1.f ? Full
				: SCompoundWidget::ComputeDesiredSize(LayoutScale); }

			/** Tells text what size it will be drawn at, or its lines keep the spacing of the full size and run into what is below. */
			virtual float GetRelativeLayoutScale(int32, float) const override { return Scale; }

		private:
			EVerticalAlignment Align = VAlign_Center;
			mutable float Scale = 1.f, LastArea = 0.f;
			mutable FVector2D LastRoom = FVector2D::ZeroVector, LastWants = FVector2D::ZeroVector, Full = FVector2D::ZeroVector;
		};
	}

	TSharedRef<SWidget> Fit(TSharedRef<SWidget> Content, EVerticalAlignment Align)
	{
		return SNew(SFit).Align(Align)[ Content ];
	}

	TSharedRef<SWidget> Line(const FString& Text, int32 Size)
	{
		return Label(Text, Size, ScrapStyle::Cream, false);
	}

	TSharedRef<SWidget> Picture(const FString& Name, float Height)
	{
		if (!Name.StartsWith(TEXT("Lucky_"))) return SNew(SImage).Image(ScrapStyle::Picture(Name, Height));
		// The stat, with a lucky clover in the corner.
		return SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SImage).Image(ScrapStyle::Picture(TEXT("Stat_") + Name.RightChop(6), Height)) ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
			[
				SNew(SImage).Image(ScrapStyle::Picture(TEXT("Stat_Luck"), Height * 0.5f))
			];
	}

	TSharedRef<SWidget> Glowing(const FString& Name, float Height, int32 Tier)
	{
		const FLinearColor Shine = Tier > 1 ? ScrapStyle::Tier(Tier).CopyWithNewOpacity(0.75f) : FLinearColor(0.55f, 0.58f, 0.66f, 0.28f);
		return SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(-Height * 0.45f))
			[
				SNew(SImage).Tag("Glow").Image(ScrapStyle::Picture(TEXT("Glow"), Height * 1.9f)).ColorAndOpacity(Shine)
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(Name, Height) ];
	}

	TSharedRef<SWidget> Badge(FName Difficulty, float Size, bool bEarned)
	{
		return SNew(SImage).Image(ScrapStyle::Picture(TEXT("Badge_") + Difficulty.ToString(), Size))
			.ColorAndOpacity(bEarned ? FLinearColor::White : FLinearColor(0.12f, 0.12f, 0.15f, 0.7f));
	}

	TSharedRef<SWidget> BadgeRow(FName Character, float Size)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const FScrapLevelDef& L : UScrapBalance::Get().DifficultyLevels) Row->AddSlot().AutoWidth().Padding(1, 0)
		[
			Badge(L.Id, Size, UScrapSave::Get().GetWins(UScrapSave::LevelKey(L.Id, UScrapSave::Get().PickedMap), Character) > 0)
		];
		return Row;
	}

	const FSlateBrush* SetPicture(const FScrapSetDef& Set, int32 Size) { return ScrapStyle::Picture(TEXT("Set_") + Set.Id.ToString(), Size); }

	TSharedRef<SWidget> SetBadge(const FScrapSetDef& Set, const FString& Count, const FString& Bonus, int32 Size, bool bStrong)
	{
		const FLinearColor Color = SetColor(Set.Id), Text = FMath::Lerp(Color, FLinearColor::White, 0.35f).CopyWithNewOpacity(bStrong ? 1.f : 0.65f);
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				SNew(SImage).Image(SetPicture(Set, Size + 5)).ColorAndOpacity(FLinearColor(1, 1, 1, bStrong ? 1.f : 0.5f))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Set.DisplayName, Size, Text) ];
		// What it costs is red.
		const TSharedRef<SHorizontalBox> Bonuses = SNew(SHorizontalBox);
		TArray<FString> Parts;
		Bonus.ParseIntoArray(Parts, TEXT(", "));
		for (const FString& Part : Parts) Bonuses->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
		[
			Label(Part, Size, !bStrong ? ScrapStyle::Muted : Part.StartsWith(TEXT("-")) ? FLinearColor(1.f, 0.42f, 0.35f) : ScrapStyle::Green)
		];
		if (!Count.IsEmpty()) Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
		[
			Label(Count, Size, bStrong ? ScrapStyle::Cream : ScrapStyle::Muted)
		];
		if (!Bonus.IsEmpty()) Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(7, 0, 0, 0)[ Bonuses ];
		return SNew(SBorder).BorderImage(ScrapStyle::Pill())
			.BorderBackgroundColor(FLinearColor(Color * 0.16f).CopyWithNewOpacity(bStrong ? 0.95f : 0.45f)).Padding(FMargin(6, 2))
		[
			Row
		];
	}

	TSharedRef<SWidget> SetChip(const FScrapSetDef& Set, const UScrapRun& Run, int32 Size)
	{
		const int32 Have = Run.GetSetCount(Set.Id);
		const bool bWorks = Have >= 2;
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			SNew(SImage).Image(SetPicture(Set, Size + 9)).ColorAndOpacity(FLinearColor(1, 1, 1, bWorks ? 1.f : 0.5f))
		];
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			Label(FString::Printf(TEXT("%d/6"), FMath::Min(Have, 6)), Size, bWorks ? ScrapStyle::Cream : ScrapStyle::Muted)
		];
		if (bWorks) // one weapon gives nothing yet
		for (const FScrapStatMod& M : Set.Mods)
		{
			FScrapStatMod Shown = M;
			Shown.Amount = UScrapRun::IsGood(M.Stat, 1.f) ? 1.f : -1.f; // the picture of a stat is the same either way
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 3, 0)
			[
				SNew(SImage).Image(ScrapStyle::Picture(StatPicture({ Shown }), Size + 3))
			];
			const float Amount = M.Amount * FMath::Min(Have - 1, 5) * Run.GetCharacter().SetScale;
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(FString::Printf(TEXT("%+g%s"), FMath::RoundToFloat(Amount * 10.f) / 10.f, UScrapRun::StatName(M.Stat).StartsWith(TEXT("%"))
					? TEXT("%") : TEXT("")), Size, UScrapRun::IsGood(M.Stat, M.Amount) ? ScrapStyle::Green : FLinearColor(1.f, 0.42f, 0.35f))
			];
		}
		return SNew(SBorder).BorderImage(ScrapStyle::Pill())
			.BorderBackgroundColor(FLinearColor(SetColor(Set.Id) * 0.16f).CopyWithNewOpacity(bWorks ? 0.95f : 0.45f)).Padding(FMargin(8, 1))
		[
			Row
		];
	}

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

	TSharedRef<SWidget> WeaponTable(const FScrapWeaponDef& W, int32 Tier, float Width, int32 Size, EHorizontalAlignment ExtrasAt,
		const UScrapRun* Run)
	{
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		auto Add = [&](const TCHAR* Image, const TCHAR* Name, const FString& Value, const FLinearColor& Color)
		{
			Rows->AddSlot().AutoHeight().Padding(0, 1)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(Size + 12)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ Picture(Image, Size + 4) ] ]
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(Name, Size, Soft, false) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Label(Value, Size, Color) ]
			];
		};
		const float Base = UScrapRun::WeaponDamage(W, Tier), Damage = Run ? Run->GetWeaponDamage(W, Tier) : Base, Rate = Run ? Run->GetWeaponRate(W)
			: 1.f / W.Cooldown, PerSecond = Damage * W.Pellets * Rate;
		const float Crit = FMath::Clamp(W.CritChance + (Run ? Run->GetStat(EScrapStat::CritChance) : 0.f), 0.f, 100.f), Reach = Run
			? Run->GetWeaponReach(W) : W.Range;
		auto Shade = [](float Now, float Was) { return Now > Was * 1.005f ? ScrapStyle::Green : Now < Was * 0.995f ? ScrapStyle::Red
			: ScrapStyle::Cream; };
		const FString One = Damage < 10.f ? FString::Printf(TEXT("%.1f"), Damage) : FString::Printf(TEXT("%.0f"), Damage);
		Add(TEXT("Stat_Damage"), TEXT("Damage"), W.Pellets > 1 ? FString::Printf(TEXT("%s x %d"), *One, W.Pellets) : One, Shade(Damage, Base));
		Add(TEXT("Stat_AttackSpeed"), TEXT("Attack speed"), FString::Printf(TEXT("%.1f / sec"), Rate), Shade(Rate, 1.f / W.Cooldown));
		Add(TEXT("Stat_BigGame"), TEXT("Damage per second"), FString::Printf(TEXT("%.0f"), PerSecond), ScrapStyle::Gold);
		Add(TEXT("Stat_CritChance"), TEXT("Crit"), Crit > 0.f ? FString::Printf(TEXT("%.0f%%  x%g"), Crit, W.CritMultiplier) : FString(TEXT("None")),
			Shade(Crit, W.CritChance));
		Add(TEXT("Stat_Range"), TEXT("Range"), FString::Printf(TEXT("%.0f"), Reach), Shade(Reach, W.Range));
		// How much of your points each hit gets.
		const TSharedRef<SHorizontalBox> Shares = SNew(SHorizontalBox);
		for (const FScrapStatMod& M : W.Shares)
		{
			Shares->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 2, 0)
			[
				Label(FString::Printf(TEXT("%.0f%%"), UScrapRun::WeaponShare(W, Tier, M.Stat)), Size, ScrapStyle::Cream)
			];
			Shares->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Picture(StatPicture({ M }), Size + 4) ];
		}
		Rows->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(Size + 12) ]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Left)[ Label(TEXT("Uses"), Size, Soft, false) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Shares ]
		];
		if (const FString Extras = WeaponExtras(W, Tier, Run); !Extras.IsEmpty()) Rows->AddSlot().AutoHeight().HAlign(ExtrasAt).Padding(0, 3, 0, 0)
		[
			Label(Extras, Size, ScrapStyle::Teal, true, Width)
		];
		return SNew(SBox).WidthOverride(Width)[ Rows ];
	}

	TSharedRef<SWidget> MaxBadge() { return SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(ScrapStyle::Gold)
		.Padding(FMargin(6, 0))
	[
		Label(TEXT("MAX"), 11, ScrapStyle::Ink)
	]; }

	TSharedRef<SWidget> WithWarning(TSharedRef<SWidget> What, const FString& Warning, int32 Size, float Wrap)
	{
		if (Warning.IsEmpty()) return What;
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ What ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)
			[
				SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.35f, 0.09f, 0.01f, 0.95f)).Padding(FMargin(8, 3))
				[
					Label(Warning, Size, ScrapStyle::Gold, true, Wrap - 16.f)
				]
			];
	}

	TSharedRef<SWidget> WithLinks(TSharedRef<SWidget> What, const TArray<FScrapStatMod>& Links, int32 Size,
		const TArray<const FScrapItemDef*>& Source)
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
				SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f)).VAlign(VAlign_Center)
					.Padding(FMargin(8, 2))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)[ Picture(StatPicture({ Shown }), Size + 5) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						Label(bNamed ? UScrapRun::DescribeMods({ Any[0] })
							: FString::Printf(TEXT("%+g%s"), FMath::RoundToFloat(M.Amount * 10.f) / 10.f, UScrapRun::StatName(M.Stat)
								.StartsWith(TEXT("%")) ? TEXT("%") : TEXT("")), Size, M.Amount == 0.f ? ScrapStyle::Muted
									: UScrapRun::IsGood(M.Stat, M.Amount) ? ScrapStyle::Green : FLinearColor(1.f, 0.32f, 0.25f))
					]
				]
			];
			const TSharedRef<SHorizontalBox> Causes = SNew(SHorizontalBox);
			for (const FScrapItemDef* I : Source)
				if (I->FromMods.ContainsByPredicate([&M](const FScrapStatMod& F) { return F.Stat == M.Stat; })) Causes->AddSlot().AutoWidth()
					.VAlign(VAlign_Center)
				[
					Picture(ItemPicture(*I), Size + 11)
				];
			if (Causes->NumSlots() > 0)
				Side->AddSlot().AutoWidth().VAlign(VAlign_Fill).Padding(0, 0, 3, 0)
				[
					SNew(SBorder).BorderImage(ScrapStyle::Pill()).BorderBackgroundColor(FLinearColor(0.3f, 0.3f, 0.34f, 0.6f)).VAlign(VAlign_Center)
						.Padding(FMargin(4, 1))
					[
						Causes
					]
				];
		}
		return Lines;
	}
}
