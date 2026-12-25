#pragma once
#include "CoreMinimal.h"
#include "RHIResources.h"
/** Róg czworokąta: położenie względem środka obłoku i cztery pary liczb dla shadera. */
struct FDriftCorner { FVector3f P; FVector2f Uv[4]; };
/** Lampa świecąca na dym: miejsce względem środka obłoku, zasięg, barwa w kandelach, kierunek i stożek (cosinusy; -2 to lampa dookólna). */
struct FDriftLamp { FVector3f P; float Reach = 1; FVector3f C; float In = -2; FVector3f D; float Out = -2; };
/** Wszystkie cząstki jednej klatki. Długości w centymetrach, układ silnika. */
struct FDriftCloud
{
	TArray<FDriftCorner> Smoke, Streaks, Flames; FVector Origin = FVector::ZeroVector; FVector3f Sun = FVector3f(0, 0, 1), SunC, Brake, Head, HeadD; float BrakeI = 0, HeadI = 0; TArray<FDriftLamp, TInlineAllocator<8>> Lamps; FTextureRHIRef Noise;
};
/** Śledzenie ścieżek pomija wszystko, co przezroczyste, więc dym, iskry, płomienie i opady dorysowuje ten moduł: po odszumianiu, w pełnej ostrości, a dym w połowie rozdzielczości. */
class DRIFTDRAW_API FDriftDraw
{
public:
	explicit FDriftDraw(UWorld* W); void Take(FDriftCloud&& C); /** Szyba kabiny bliżej niż tyle centymetrów jedzie razem z kamerą; 0 poza kabiną. */ static void Pane(float Cm);
private:
	TSharedPtr<class FDriftDrawPass, ESPMode::ThreadSafe> Pass;
};
/** Krycie liczników, mapy i menu z obrazu gotowego do pokazania (generowanie klatek liczy je osobno od świata). */
DRIFTDRAW_API class FRDGTexture* DriftUi(class FRDGBuilder& G, class FRHITexture* Screen, bool bPicture);
/** Krople na obiektywie dorysowane na gotowym obrazie; Lens jak w Shaders/Final.ush. */
DRIFTDRAW_API void DriftLens(class FRDGBuilder& G, class FRDGTexture* World, class FRDGTexture* Screen, const FVector4f& Lens, float Time);
/** Plik z wyborem generowania klatek na następne uruchomienie: „1” włącza. */
DRIFTDRAW_API FString DriftFrameGenFile();
