// Ile prędkości zabiera sam skręt: auto jedzie z pełnym gazem prosto, potem z klawiaturą skręconą do oporu albo w połowie.
// Użycie: skret.exe [auto] [poziom] [asysta]. Zmienna FEEL jak w zderzenia_main.cpp.
#include <cstdio>
#include <cstdlib>
#include <string>
#include "Drift/Drive.h"
using namespace drift;
int main(int n, char** a) {
	const std::string id = n > 1 ? a[1] : "s13x"; const int lv = n > 2 ? std::atoi(a[2]) : 2, as = n > 3 ? std::atoi(a[3]) : 0; 
	std::printf("%s, poziom %d, asysta %d; pełny gaz, przyspieszenie w km/h na sekundę (średnio przez 1,5 s)\n%-8s %5s %-10s %-7s %8s %8s | w skręcie: opony bokiem, napęd, gaz ucięty, skręt kół, znos, przeciążenie\n", id.c_str(), lv, as, "", "km/h", "skręt", "wersja", "prosto", "skręt");
	if (as == 9) { // skan: skret.exe auto poziom 9 — jedna linia na układ: przyspieszenie w pełnym i lekkim skręcie, potem największy znos przy trzymaniu gazu i skrętu przez 4 s
		std::printf("%-22s | sucho, do oporu 50/80/110/140 | lekko 50/80/110/140 | mokro do oporu | znos po 4 s gazu w skręcie: sucho 2./3. bieg, mokro 2./3. | g\n", "od do udział przód");
		for (double cut : {1., .75, .6, .45}) for (double from : {.68, .85, 1.}) for (double front : {1.10, 1.04}) {
			FEEL.cut = cut; FEEL.from = from; FEEL.to = from + .34; FEEL.front = front; std::printf("%.2f %.2f %.2f %.2f    |", FEEL.from, FEEL.to, cut, front); double gs = 0; int gn = 0;
			const auto Go = [&](double V, double part, double mu, int gear, double secs, double& dv, double& worst) { Car C(CarOf(id), {}, 1); C.level = lv; C.assist = 0; C.muTrack = mu; C.road = &GroundOf(mu < 1 ? "wet" : "dry"); C.Reset(0, 0, 0, V / 3.6); C.Full(true); C.gear = gear; KeySteer ks; Env env; double v0 = 0; worst = 0; const int N = int(240 * (.5 + secs)); for (int i = 0; i < N; i++) { Input in; in.throttle = 1; in.steer = ks.Update(i > 60 ? 1 : 0, C.speed, kDt * FEEL.keys) * (part < 1 ? part : 1); for (auto& p : C.body.patch) p = {}; C.StepFull(in, env); C.Give(); if (i == 119) v0 = C.speed; if (i > 119) { worst = std::max(worst, std::fabs(C.beta) / kDeg); gs += std::fabs(C.r * C.speed) / kG; gn++; } } dv = (C.speed - v0) / secs * 3.6; };
			double dv, w; for (double part : {1., .35}) { for (double V : {50., 80., 110., 140.}) { Go(V, part, 1, V < 55 ? 2 : V < 95 ? 3 : 4, 1.5, dv, w); std::printf(" %5.1f", dv); } std::printf(" |"); } for (double V : {50., 80., 110., 140.}) { Go(V, 1, .84, V < 55 ? 2 : V < 95 ? 3 : 4, 1.5, dv, w); std::printf(" %5.1f", dv); } std::printf(" |"); for (double mu : {1., .84}) for (int g : {2, 3}) { Go(g == 2 ? 50 : 85, 1, mu, g, 4, dv, w); std::printf(" %4.0f°", w); } std::printf(" | %.2f\n", gs / gn);
		}
		return 0;
	}
	if (as == 8) { // skan bez ukrytej pomocy (cut = 0): dodatek przyczepności tyłu poza driftem; skręt klawiaturą lekko, w połowie i do oporu
		std::printf("tył przód | sucho: lekko/pół/opór przy 50 (2.), 85 (3.), 130 (4.): przyrost km/h na s i największy znos po 4 s | mokro tak samo\n");
		for (double rear : {.08, .12, .16, .20, .26}) for (double front : {1.10, 1.05}) { FEEL.cut = 0; FEEL.rear = rear; FEEL.front = front; std::printf("%.2f %.2f |", rear, front);
			for (double mu : {1., .84}) { for (int g : {2, 3, 4}) { for (double part : {.35, .6, 1.}) { Car C(CarOf(id), {}, 1); C.level = lv; C.assist = 0; C.muTrack = mu; C.road = &GroundOf(mu < 1 ? "wet" : "dry"); C.Reset(0, 0, 0, (g == 2 ? 50 : g == 3 ? 85 : 130) / 3.6); C.Full(true); C.gear = g; KeySteer ks; Env env; double v0 = 0, v1 = 0, worst = 0; for (int i = 0; i < 240 * 4.5; i++) { Input in; in.throttle = 1; in.steer = ks.Update(i > 60 ? 1 : 0, C.speed, kDt * FEEL.keys) * part; for (auto& p : C.body.patch) p = {}; C.StepFull(in, env); C.Give(); if (i == 119) v0 = C.speed; if (i == 479) v1 = C.speed; if (i > 119) worst = std::max(worst, std::fabs(C.beta) / kDeg); } std::printf(" %3.0f/%2.0f°", (v1 - v0) / 1.5 * 3.6, worst); } std::printf(","); } std::printf(" |"); } std::printf("\n"); }
		return 0;
	}
	struct Sf { const char* name; const char* road; double mu; }; 
	for (const Sf& q : {Sf{"sucho", "dry", 1}, Sf{"mokro", "wet", .84}}) for (int full = 1; full >= 0; full--) for (double V : {50., 80., 110., 140., 170.}) for (double part : {.35, 1.}) {
		double res[2] = {}, front = 0, drive = 0, tame = 0, st = 0, be = 0, g = 0; int m = 0;
		for (int turn = 0; turn < 2; turn++) {
			Car C(CarOf(id), {}, 1); C.level = lv; C.assist = as; C.muTrack = q.mu; C.road = &GroundOf(q.road); C.Reset(0, 0, 0, V / 3.6); if (full) C.Full(true); C.gear = V < 55 ? 2 : V < 95 ? 3 : V < 150 ? 4 : 5; KeySteer ks; Env env; double v0 = 0;
			for (int i = 0; i < 240 * 2; i++) {
				Input in; in.throttle = 1; in.steer = ks.Update(i > 60 && turn ? 1 : 0, C.speed, kDt * (full ? FEEL.keys : 1)) * (part < 1 ? part : 1); if (full) { for (auto& p : C.body.patch) p = {}; C.StepFull(in, env); C.Give(); } else C.Step(in, &env);
				if (i == 119) v0 = C.speed; if (i == 479) res[turn] = (C.speed - v0) / 1.5 * 3.6;
				if (turn && i >= 120) { double f = 0, dr = 0; for (int k = 0; k < 4; k++) { const Wheel& w = C.wheels[k]; const double s = k < 2 ? C.steer : 0, cb = std::cos(C.beta), sb = std::sin(C.beta), x = w.fx * std::cos(s) - w.fy * std::sin(s), y = w.fy * std::cos(s) + w.fx * std::sin(s); (void)x; (void)y; const double lx = -w.fy * std::sin(s), ly = w.fy * std::cos(s); f += lx * cb + ly * sb; const double dx = w.fx * std::cos(s), dy = w.fx * std::sin(s); dr += dx * cb + dy * sb; } front += f / C.m * 3.6; drive += dr / C.m * 3.6; tame += C.tamed; st += std::fabs(C.steer) / kDeg; be += C.beta / kDeg; g += std::fabs(C.r * C.speed) / kG; m++; }
			}
		}
		std::printf("%-8s %5.0f %-10s %-7s %8.1f %8.1f | %6.1f %6.1f %5.0f%% %5.1f° %5.1f° %5.2f g\n", q.name, V, part < 1 ? "lekki" : "do oporu", full ? "nowa" : "stara", res[0], res[1], front / m, drive / m, (1 - tame / m) * 100, st / m, be / m, g / m);
	}
}
