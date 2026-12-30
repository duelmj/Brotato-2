#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

struct FButtonStyle;
struct FSlateBrush;

/** Colours, fonts and brushes shared by every screen. */
namespace ScrapStyle
{
	inline const FLinearColor Ink(0.012f, 0.012f, 0.018f, 1.f);
	inline const FLinearColor Panel(0.02f, 0.021f, 0.03f, 0.88f);
	inline const FLinearColor Cream(0.93f, 0.86f, 0.72f, 1.f);
	inline const FLinearColor Muted(0.45f, 0.42f, 0.38f, 1.f);
	inline const FLinearColor Orange(1.f, 0.27f, 0.03f, 1.f);
	inline const FLinearColor Gold(1.f, 0.6f, 0.08f, 1.f);
	inline const FLinearColor Teal(0.05f, 0.55f, 0.5f, 1.f);
	inline const FLinearColor Red(0.85f, 0.03f, 0.02f, 1.f);
	inline const FLinearColor Green(0.25f, 0.75f, 0.2f, 1.f);

	/** Tier 1 to 4: grey, blue, purple, red-gold. */
	FLinearColor Tier(int32 Tier);
	FSlateFontInfo Font(int32 Size, bool bBold = true);
	const FSlateBrush* White();
	const FSlateBrush* PanelBrush();
	/** A white rounded label, to be tinted. */
	const FSlateBrush* Pill();
	/** A dark card with an outline in the given tier colour. */
	const FSlateBrush* CardBrush(int32 Tier, bool bHighlight = false);
	const FSlateBrush* RadarDisc();
	/** A picture from /Game/Pictures, drawn at the given height. Empty if it does not exist. */
	const FSlateBrush* Picture(const FString& Name, float Height);
	const FButtonStyle* Button(bool bPrimary);
}
