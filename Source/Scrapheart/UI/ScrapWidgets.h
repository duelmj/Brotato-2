#pragma once

#include "ScrapTypes.h"
#include "ScrapStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

class UScrapRun;

/** The building blocks every menu is made of: labels, panels, pictures, badges and the numbers of a weapon. */
namespace ScrapUI
{
	TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color = ScrapStyle::Cream, bool bBold = true, float Wrap = 0.f);

	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, float Width, float Pad = 16.f);

	TSharedRef<SWidget> Fit(TSharedRef<SWidget> Content, EVerticalAlignment Align);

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
	TSharedRef<SWidget> Line(const FString& Text, int32 Size = 17);

	const FLinearColor Soft = ScrapStyle::Cream.CopyWithNewOpacity(0.75f);

	constexpr float BodyHeight = 638.f; // the room between the rows at the top and the bottom

	TSharedRef<SWidget> Picture(const FString& Name, float Height);

	/** A picture on a soft glow in the color of its rarity. The glow takes no extra room. */
	TSharedRef<SWidget> Glowing(const FString& Name, float Height, int32 Tier);

	/** A win badge, or its shadow while it has not been earned. */
	TSharedRef<SWidget> Badge(FName Difficulty, float Size, bool bEarned);

	TSharedRef<SWidget> BadgeRow(FName Character, float Size);

	/** Every class of weapon has a picture of its own. */
	const FSlateBrush* SetPicture(const FScrapSetDef& Set, int32 Size);

	/** A class as a badge: its picture, its name, how many you hold and what that gives. */
	TSharedRef<SWidget> SetBadge(const FScrapSetDef& Set, const FString& Count, const FString& Bonus, int32 Size, bool bStrong = true);

	/** A class under your weapons, without words: its picture, how many you hold, and a picture and an amount for each stat it changes. */
	TSharedRef<SWidget> SetChip(const FScrapSetDef& Set, const UScrapRun& Run, int32 Size);

	/** The classes of one weapon side by side. With a run, it shows how many you hold already. */
	TSharedRef<SWidget> SetBadges(const FScrapWeaponDef& W, const UScrapRun* Run, int32 Size);

	/** The numbers of a weapon as a little table. With a run, they count your stats, and green or red is better or worse than the weapon by itself. */
	TSharedRef<SWidget> WeaponTable(const FScrapWeaponDef& W, int32 Tier, float Width, int32 Size, EHorizontalAlignment ExtrasAt = HAlign_Center, const UScrapRun* Run = nullptr);

	/** The word MAX, for a stat that cannot do any more. */
	TSharedRef<SWidget> MaxBadge();

	/** Something with a line under it about the part that would be wasted. */
	TSharedRef<SWidget> WithWarning(TSharedRef<SWidget> What, const FString& Warning, int32 Size, float Wrap);

	/** Something with a line under it for every other stat that would change too, and right beside each, in a box of its own, the item of yours that causes it. */
	TSharedRef<SWidget> WithLinks(TSharedRef<SWidget> What, const TArray<FScrapStatMod>& Links, int32 Size, const TArray<const FScrapItemDef*>& Source);
}
