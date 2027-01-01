#pragma once

#include "CoreMinimal.h"

struct FDriftSettings;

/** Poziomy jakości z ustawień gry (LOW…REALISTIC) i śledzenie ścieżek przełożone na ustawienia silnika. ULTRA to wartości z plików projektu. */
struct FDriftQuality
{
	static void Apply(const FDriftSettings& S, UWorld* World = nullptr);
	/** Nowa scena określa, czy wolno włączyć śledzenie ścieżek. W garażu jest wyłączone. */
	static void Scene(bool bTrack);
	/** Śledzenie ścieżek: obraz liczony od zera w każdej klatce, odszumiany przez DLSS. */
	static bool PathTracing();
	static bool SupportsPathTracing();
	static bool WantsPathTracing(const FDriftSettings& Settings);
	/** Zwykłe światło (Lumen): czy drzewa zasłaniają światło nieba. Bez tego korony świecą równo i las nie ma głębi; kosztuje ok. 1,2 ms. */
	static bool LeafRays();
	/** Ile traw i drobnych liści zostaje na trasie (0…1). */
	static float Plants();
	/** Czy generowanie klatek da się włączyć bez ponownego uruchomienia gry. */
	static bool FrameGen();
	/** Ile klatek karta wyświetla na jedną policzoną: 1 bez generowania klatek. Liczba pochodzi z modułu NVIDII, nie z ustawień. */
	static int32 Shown();
	/** Path tracing: w dzień świecące przedmioty nie oświetlają otoczenia, bo nie widać różnicy, a klatka jest krótsza o 1–2 ms. Same nadal świecą. */
	static void Glow(bool bNight);
	/** Obniża skalę trybu Zrównoważonego z path tracingiem przy dużej liczbie rywali. */
	static void Crowd(bool bMany);
	static void Keep(bool bRace);
	/** Aktualizuje skalę trybu Zrównoważonego z path tracingiem po zmianie kamery. */
	static void Above(bool bTop, bool bForce = false, bool bCab = false);
	static int32 Level(const FString& Name);

private:
	static inline bool bCrowd = false, bCity = false, bHigh = false, bIn = false;
};
