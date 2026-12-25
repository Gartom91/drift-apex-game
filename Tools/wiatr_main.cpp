// Jak wiatr znosi auto, bez silnika: puszczona i trzymana prosto kierownica na prostym odcinku. Użycie: wiatr.exe [m/s]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include "Drift/Simulation.h"
using namespace drift;
int main(int n, char** a) {
	const double V = n > 1 ? std::atof(a[1]) : 28; std::printf("%-8s %7s %7s %8s %9s %9s %9s\n", "trasa", "śr m/s", "max m/s", "max push", "znios 1s", "znios 2s", "obrót 2s");
	for (const char* id : {"akiyama", "alpine", "canyon", "storm", "frost", "mud", "neon"}) {
		const Track T(TrackOf(id)); int at = 0, best = 0; for (int i = 60, run = 0; i < T.Length() - 60; i++) { run = std::fabs(T.k[i]) < 0.0025 ? run + 1 : 0; if (run > best) { best = run; at = i - run; } }
		double sum = 0, top = 0, mp = 0, m1 = 0, m2 = 0, mr = 0; int c = 0; for (int q = 0; q < 60; q++) {
			World W(T); Breeze B(id, 7 + q % 5); double x[2][3] = {}; double yaw[2] = {}; for (int w = 0; w < 2; w++) { std::optional<Simulation> S; S.emplace(T, CarOf("s13x"), Tune{}, 0, T.def.mu); S->world = &W; S->Real(); B.t = q * 3.7; if (w) S->breeze = &B; S->Place(at + 10, V); Input in; in.throttle = 0.35; for (int k = 0; k < 480; k++) { B.t += kDt; S->Step(in); if (k == 239 || k == 479) x[w][k == 479] = S->proj.d; if (w) { sum += S->blow; c++; top = std::max(top, S->blow); mp = std::max(mp, std::fabs(S->push)); } } yaw[w] = S->car.yaw; }
			m1 = std::max(m1, std::fabs(x[1][0] - x[0][0])); m2 = std::max(m2, std::fabs(x[1][1] - x[0][1])); mr = std::max(mr, std::fabs(yaw[1] - yaw[0])); }
		std::printf("%-8s %7.1f %7.1f %8.2f %8.2fm %8.2fm %8.1f° (prosta %d m)\n", id, sum / c, top, mp, m1, m2, mr / kDeg, best); }
	return 0;
}
