// Rywale i zderzenia między autami: src/game/rivals.js oraz collide z src/physics/hull.js.
#pragma once
#include "Drift/Drive.h"
namespace drift {
struct Diff { const char* name; double pace, band, power, pay; };
DRIFTCORE_API const std::array<Diff, 3>& Diffs();
/** Uderzenie dwóch aut: numery na liście, normalna od b do a. */
struct CarHit { int a = 0, b = 0; Hit h; };
/** Rozsuwa nachodzące na siebie auta i wymienia ich pędy; wołać raz na klatkę. all zbiera wszystkie uderzenia, mine to najmocniejsze w pierwsze auto (v = 0: żadnego). */
DRIFTCORE_API void Collide(const std::vector<Simulation*>& sims, std::vector<CarHit>& all, Hit& mine);
/** Głębokość wejścia auta a w b [m]. */ DRIFTCORE_API double Overlap(const Simulation& a, const Simulation& b);
/** Miejsce w poprzek drogi, w którym auto nie wyląduje na rywalu. */ DRIFTCORE_API double FreeLane(double s, const std::vector<P2>& others, double hw);
/** Rywal AI: ta sama fizyka i te same wejścia co gracz, tylko inny kierowca. */
class DRIFTCORE_API Rival {
public:
	/** harm: waga usterek (0: same wgniecenia, poniżej zera: bez uszkodzeń). */
	Rival(int i, int n, const Track& path, double mu, int diff, const std::string& playerCar, double playerPower, int seed, double k, double harm = -1);
	/** Wersja UE: rywal dostaje te same bandy, drzewa, pobocze i wiatr co gracz, więc wypada z drogi, przebija bandy i dachuje tak samo. */ void Enter(World& w, class Scenery& q, const Simulation& player);
	void Grid(); void Update(double dt, bool run, double playerS, const std::vector<Simulation*>& all, double raceTime);
	int i, n; Diff D; std::string name, carId, color; Tune tune; Simulation sim; Bot bot; double lane = 0, time = -1, stuck = 0; Pose view; Wounds wounds; bool hurt = false; double clock = 0; /** Uderzenia od ostatniej klatki, do iskier i dźwięku. */ std::vector<Hit> fresh; int returns = 0; double calm = 0;
};
/** Miejsce gracza: rywale, którzy już dojechali, są przed nim, reszta według pozycji na trasie. */
DRIFTCORE_API int PlaceOf(double s, double time, bool done, const std::vector<std::unique_ptr<Rival>>& rivals);
}
