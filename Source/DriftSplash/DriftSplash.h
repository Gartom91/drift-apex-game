#pragma once
#include "Widgets/SLeafWidget.h"
/** Ekran ładowania bez przeglądarki: ten sam napis i pasek co w menu (#load w menu.css). Widać go od utworzenia okna do chwili, gdy menu narysuje swój. */
class DRIFTSPLASH_API SDriftSplash : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDriftSplash) {} SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1200); }
private:
	EActiveTimerReturnType Again(double, float) { return EActiveTimerReturnType::Continue; }
};
