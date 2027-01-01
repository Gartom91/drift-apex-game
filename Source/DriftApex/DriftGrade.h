#pragma once
#include "CoreMinimal.h"
class APostProcessVolume; class UMaterialInstanceDynamic;
/** Końcowy obraz: krzywa jasności i barwy z oryginału (Shaders/Final.ush), osobne dla każdej trasy i garażu. */
struct FPostProcessSettings;
struct DRIFTAPEX_API FDriftGrade
{
	double Exposure = 1, Sat = 1, Contrast = 1.07, Bloom = .06, Vignette = .22; FLinearColor Lift = FLinearColor(0, 0, 0), Gain = FLinearColor::White;
	/** Wartości z Content/Drift/grades.json; klucz to nazwa trasy albo „garage”. */ static FDriftGrade Of(const FString& Key);
	/** Objętość na cały świat z ręczną ekspozycją i podmienioną krzywą. */ APostProcessVolume* Make(UWorld* W) const;
	/** Głębia ostrości obiektywu: odległość ostrości w cm i przysłona; 0 wyłącza. Przy path tracingu nie działa, bo rozmywałaby szum przed odszumianiem. */ static void Focus(struct FPostProcessSettings& P, double Cm, double Stop); /** Wybór z ustawień. */ static inline bool bDepth = true;
	/** Obiektyw kamery: Rain 1 gdy pada na szkło (krople schną same), Speed 0–1 spycha je od środka kadru. Woła się co klatkę. */ static void Lens(double Dt, double Rain, double Speed); /** Ile kropel jest teraz na szkle, 0–1. */ static inline double WetNow = 0; /** Smugi od mocnych świateł i kurz na szkle, z danych nieba trasy. */ static void Optics(double Streak, double Dirt); /** Wybór z ustawień i widok z wnętrza auta. */ static inline bool bLens = true; /** Kamera we wnętrzu auta: krople są wtedy na szybie, a nie na obiektywie. */ static inline bool bCab = false; /** Kamera z góry. */ static inline bool bTop = false;
	/** Kamera z góry patrzy przez kilkadziesiąt metrów mgły, więc dostaje jej mniej; false przywraca zwykłą. */ static void Clear(UWorld* W, bool bTop);
	/** Rozmycie ruchu: Amount z ustawień (0–1), Speed 0–1 wydłuża smugi przy dużej prędkości. */ static void Motion(FPostProcessSettings& P, double Speed); static inline double Blur = .35;
	/** Wyostrzenie z ustawień, 0 do 1. */ static void Sharpen(double V); /** Rozszczepienie barw przy brzegach kadru, jak w obiektywie; 0 wyłącza. Woła się przed Make. */ static void Fringe(double V); /** Mgła odległości przy path tracingu. */ static void RenderMode(class APostProcessVolume* V, bool bTop, bool bPt);
	static void Mist(class APostProcessVolume* V, const FLinearColor& Haze, const FLinearColor& Glow, const FVector& Sun, double Density, double Start);
};
