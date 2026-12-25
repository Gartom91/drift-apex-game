#pragma once
/** Dodatkowe klatki DLSS: liczniki liczone osobno od świata. */
struct DriftFrames { static void Start(); /** Czy karta potrafi dobierać liczbę dodatkowych klatek do odświeżania ekranu i czy pokazywać je w jego rytmie. */ static bool Matches(); static bool Synced(); /** Włącza generowanie: 1–3 dodatkowe klatki na stałe, 4 dobierane do ekranu, 0 nic. */ static void Generate(int32 Fg); /** Krople na obiektywie rysowane osobno od świata; zwraca false, gdy generowanie klatek jest wyłączone i robi to materiał końcowy. */ static bool Lens(const struct FLinearColor& L); };
