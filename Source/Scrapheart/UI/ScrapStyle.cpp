#include "ScrapStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

FSlateFontInfo ScrapStyle::Font(int32 Size, bool bBold) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

const FSlateBrush* ScrapStyle::White()
{
	static const FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

const FSlateBrush* ScrapStyle::Pill()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 6.f);
	return &Brush;
}

const FSlateBrush* ScrapStyle::PanelBrush()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor(0.02f, 0.021f, 0.03f, 0.94f), 10.f, FLinearColor(0.1f, 0.095f, 0.09f), 1.5f);
	return &Brush;
}

FLinearColor ScrapStyle::Tier(int32 Tier)
{
	static const FLinearColor Colors[] = { FLinearColor(0.42f, 0.4f, 0.37f), FLinearColor(0.06f, 0.35f, 0.85f), FLinearColor(0.45f, 0.1f, 0.85f),
		FLinearColor(1.f, 0.2f, 0.04f) };
	return Colors[FMath::Clamp(Tier - 1, 0, 3)];
}

const FSlateBrush* ScrapStyle::CardBrush(int32 Tier, bool bHighlight)
{
	auto Make = [](int32 T, bool bHigh)
	{
		const FLinearColor Edge = ScrapStyle::Tier(T);
		return FSlateRoundedBoxBrush((FLinearColor(0.018f, 0.018f, 0.024f) + Edge * (bHigh ? 0.12f : 0.045f)).CopyWithNewOpacity(0.98f), 12.f,
			bHigh ? Cream : Edge, bHigh ? 3.f : 2.f);
	};
	static const FSlateRoundedBoxBrush Brushes[] = { Make(1, false), Make(2, false), Make(3, false), Make(4, false), Make(1, true), Make(2, true),
		Make(3, true), Make(4, true) };
	return &Brushes[FMath::Clamp(Tier - 1, 0, 3) + (bHighlight ? 4 : 0)];
}

const FSlateBrush* ScrapStyle::Picture(const FString& Name, float Height)
{
	static TMap<FString, TUniquePtr<FSlateBrush>> Loaded;
	TUniquePtr<FSlateBrush>& Brush = Loaded.FindOrAdd(FString::Printf(TEXT("%s@%.0f"), *Name, Height));
	if (!Brush)
	{
		Brush = MakeUnique<FSlateNoResource>();
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *Name, *Name)))
		{
			Texture->AddToRoot(); // brushes do not keep their picture alive
			Brush = MakeUnique<FSlateBrush>();
			Brush->SetResourceObject(Texture);
			Brush->DrawAs = ESlateBrushDrawType::Image;
			const FIntPoint Size = Texture->GetImportedSize();
			Brush->ImageSize = FVector2f(Height * Size.X / FMath::Max(1, Size.Y), Height);
		}
	}
	return Brush.Get();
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
