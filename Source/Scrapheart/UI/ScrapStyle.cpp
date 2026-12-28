#include "UI/ScrapStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

FSlateFontInfo ScrapStyle::Font(int32 Size, bool bBold)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

const FSlateBrush* ScrapStyle::White()
{
	static const FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

const FSlateBrush* ScrapStyle::PanelBrush()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor(0.02f, 0.021f, 0.03f, 0.94f), 10.f, FLinearColor(0.1f, 0.095f, 0.09f), 1.5f);
	return &Brush;
}

const FSlateBrush* ScrapStyle::CardBrush(int32 Kind)
{
	static const FSlateRoundedBoxBrush Brushes[] = {
		FSlateRoundedBoxBrush(FLinearColor(0.045f, 0.022f, 0.014f, 0.98f), 12.f, Orange, 2.f),
		FSlateRoundedBoxBrush(FLinearColor(0.012f, 0.032f, 0.034f, 0.98f), 12.f, Teal, 2.f),
		FSlateRoundedBoxBrush(FLinearColor(0.036f, 0.028f, 0.012f, 0.98f), 12.f, Gold, 2.f) };
	return &Brushes[FMath::Clamp(Kind, 0, 2)];
}

const FSlateBrush* ScrapStyle::RadarDisc()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor(0.01f, 0.012f, 0.018f, 0.72f), 92.f, FLinearColor(0.3f, 0.27f, 0.22f), 2.f);
	return &Brush;
}

const FButtonStyle* ScrapStyle::Button(bool bPrimary)
{
	auto Make = [](const FLinearColor& Base, const FLinearColor& Hover)
	{
		FButtonStyle S;
		S.SetNormal(FSlateRoundedBoxBrush(Base, 8.f));
		S.SetHovered(FSlateRoundedBoxBrush(Hover, 8.f, Cream, 2.f));
		S.SetPressed(FSlateRoundedBoxBrush(Base * 0.6f, 8.f, Cream, 2.f));
		S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.05f, 0.05f, 0.055f, 0.9f), 8.f));
		S.SetNormalPadding(FMargin(0));
		S.SetPressedPadding(FMargin(0, 2, 0, -2));
		return S;
	};
	static const FButtonStyle Primary = Make(FLinearColor(0.72f, 0.17f, 0.02f), FLinearColor(0.95f, 0.27f, 0.04f));
	static const FButtonStyle Plain = Make(FLinearColor(0.085f, 0.085f, 0.1f), FLinearColor(0.15f, 0.15f, 0.17f));
	return bPrimary ? &Primary : &Plain;
}
