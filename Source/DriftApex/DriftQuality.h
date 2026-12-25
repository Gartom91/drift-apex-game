#pragma once

#include "CoreMinimal.h"

struct FDriftSettings;

/** Poziomy jakości z ustawień gry (LOW…REALISTIC) i śledzenie ścieżek przełożone na ustawienia silnika. ULTRA to wartości z plików projektu. */
struct FDriftQuality
{
	static void Apply(const FDriftSettings& S);
	/** Nowa scena: śledzenie ścieżek zmienia się dopiero tutaj, bo wtedy drzewa i rośliny dostają swoje miejsce w śledzeniu promieni. W garażu jest wyłączone. */
	static void Scene(bool bTrack);
	/** Śledzenie ścieżek: obraz liczony od zera w każdej klatce, odszumiany przez DLSS. */
	static bool PathTracing();
	/** Zwykłe światło (Lumen): czy drzewa zasłaniają światło nieba. Bez tego korony świecą równo i las nie ma głębi; kosztuje ok. 1,2 ms. */
	static bool LeafRays();
	/** Ile traw i drobnych liści zostaje na trasie (0…1). */
	static float Plants();
	/** Czy generowanie klatek da się włączyć bez ponownego uruchomienia gry. */
	static bool FrameGen();
	/** Ile klatek karta wyświetla na jedną policzoną: 1 bez generowania klatek. Liczba pochodzi z modułu NVIDII, nie z ustawień. */
	static int32 Shown();
	/** Path tracing: w dzień świecące przedmioty nie oświetlają otoczenia, bo nie widać różnicy, a klatka jest krótsza o 1–2 ms. Same nadal świecą. */
	static void Glow(bool bNight); /** Wyścig z wieloma rywalami w mieście albo w ulewie: 57% zamiast 60% przy path tracingu. */ static void Crowd(bool bMany); static void Keep(bool bRace); /** Nocne miasto z góry pokazuje naraz najwięcej lamp i dachów, więc przy path tracingu liczy się wtedy 54% zamiast 60%. To samo w kabinie, bo obok drogi rysują się lusterka. */ static void Above(bool bTop, bool bForce = false, bool bCab = false); private: static inline float ScaleNow = 100; static inline bool bCrowd = false, bCity = false, bHigh = false, bIn = false; public:
	static int32 Level(const FString& Name);
};
