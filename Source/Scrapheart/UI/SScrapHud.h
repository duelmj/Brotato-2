#pragma once

#include "Widgets/SLeafWidget.h"

class AScrapController;

/** Everything drawn over live play: health, timer, bolts, crosshair, radar and damage numbers. */
class SScrapHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SScrapHud) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, TWeakObjectPtr<AScrapController> InController);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 100); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	TWeakObjectPtr<AScrapController> Controller;
};
