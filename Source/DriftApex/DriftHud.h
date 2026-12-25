// HUD oryginalnej gry w Slate: układ, kroje, kolory i animacje z src/ui/style.css i src/ui/ui.js, rozmiary w pikselach CSS.
#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
class ADriftCar; class UTexture2D;
namespace drift { class Track; }

/** Wszystko, co HUD pokazuje w jednej klatce. Wypełnia je auto, a w podglądzie do porównania z wzorcem stałe wartości. */
struct FHudState
{
	double Score = 0, Speed = 0, Rpm = 0, Throttle = 0, Brake = 0, Chain = 0, Angle = 0, Gap = 1, Time = 0, S = 0, Record = 0; int32 Gear = 1, Mult = 1; bool /** Widok z kabiny: premie idą pod lusterko. */ bCab = false, bDrift = false, bWrong = false, bDamage = false;
	/** Rywale na mapie: miejsce na trasie i kolor. */ struct FDot { double S; FColor C; }; TArray<FDot> Dots; /** Miejsce w wyścigu, na przykład 2/6; puste poza wyścigiem. */ FString Pos; /** Rekord liczony czasem, a nie punktami. */ bool bTimed = false, bEndless = false; double RecordTime = 0, Flash = 0, Dist = 0;
	double Wear[9] = {}; float Black = 0; bool bLoading = true; float Loaded = 0; FString LoadText, Track, Blurb, /** Licznik klatek (klawisz F); pusty, gdy wyłączony. */ Fps;
};
/** Zdarzenia z przejazdu: premie, zaliczone i stracone serie, odliczanie, komunikaty. */
struct FHudEvent { FName Kind; FString Text; double Value = 0; };

class SDriftHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDriftHud) {} SLATE_END_ARGS()
	void Construct(const FArguments&); virtual ~SDriftHud() override;
	void SetTrack(const drift::Track& T); void Feed(const FHudState& S, float Dt); void Fonts(); bool bKana = false; void Event(const FHudEvent& E); void Reset();
	/** Ustalone wartości jak w Tools/hud-ref.mjs: idle, drift, count, wrong, load. */
	void Demo(const FString& Kind);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1200); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
private:
	struct FBonus { FString Text, Points; double Born; }; struct FPen;
	FHudState D; double Now = 0, Shown = 0, Seen = 0, Held = 0, HeldTime = 0, HeldSpeed = 0, HoldTill = 0, PopAt = -9, CountAt = -9, ToastTill = -9, DeltaTill = -9, MapT = 0; float DriftA = 0, ToastA = 0, WearA = 0; FString Points = TEXT("0"), Under, Count, Toast, Delta; bool bHeld = false, bFail = false, bBank = false, bDeltaGood = false, bDemo = false; TArray<FBonus> Bonus;
	TSharedPtr<const FCompositeFont> Saira[3], Barlow[2];
	// minimapa: odległość każdego piksela od całej drogi i od części już przejechanej
	static constexpr int32 Map = 392; const drift::Track* Road = nullptr; TArray<FVector2f> Line; TArray<float> Far, Done; TStrongObjectPtr<UTexture2D> Tex; FSlateBrush MapBrush; int32 DoneTo = 0, First = 0; double StartS = 0, FinishS = 1;
	void Stroke(TArray<float>& Field, FVector2f A, FVector2f B, float R) const; void Trace(int32 From, int32 To); void PaintMap(double S);
};
