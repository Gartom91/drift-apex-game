#pragma once
#include "Widgets/SLeafWidget.h"
class FActiveTimerHandle;
struct FCompositeFont;
/** Ekran ładowania bez przeglądarki: ten sam napis i pasek co w menu (#load w menu.css). Widać go od utworzenia okna do chwili, gdy menu narysuje swój. */
class DRIFTSPLASH_API SDriftSplash : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDriftSplash) {} SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	/** Zatrzymuje aktywny timer odświeżania po ukryciu ekranu ładowania. */
	void Stop();
	/** Zatrzymuje pasek i pokazuje komunikat błędu z podpowiedzią odzyskania. */
	void Fail(const FString& Title, const FString& Hint);
	/** Wraca z komunikatu błędu do paska ładowania i wznawia odświeżanie. */
	void Retry();
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1200); }
private:
	TWeakPtr<FActiveTimerHandle> Timer;
	bool bActive = true;
	FString ErrorTitle, ErrorHint;
	TSharedPtr<const FCompositeFont> MsgFont;
	EActiveTimerReturnType Again(double, float);
};
