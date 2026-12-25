// Podłoża poza asfaltem i tabela, która pokazuje, czym różni się jazda po każdej nawierzchni.
#include <cstdio>
#include "Drift/Car.h"
#include "Drift/Data.h"
#include "Drift/Surfaces.h"
namespace drift {
const std::vector<Surface>& Surfaces()
{
	static const std::vector<Surface> L = {
		//  nazwa       chwyt  szczyt poślizg  toczenie spychanie nierówności zakopywanie  hamowanie       droga łapania  głośność
		{"gravel",     .64, 1.75, 1.06,    .30,  .05,  3.6,   70,    .040, .0030,   .34, 1}, {"wetgravel", .55, 1.75, 1.05, .36, .06, 3.4, 80, .050, .0035, .34, 0.85},
		{"grass",      .52, 1.45, 1.00,    .34,  .06,  3.2,   60,    .045, .0030,   .30, 0.45}, {"wetgrass",  .36, 1.30,  .92, .36, .06, 3.0, 45, .045, .0030, .30, 0.4},
		{"sand",       .48, 2.10, 1.12,    .80,  .14,  3.0,  130,    .140, .0070,   .42, 0.6},
		{"drift",      .40, 1.90, 1.10,    .45,  .10,  2.8,  100,    .060, .0040,   .36, 0.5}, {"powder",    .37, 2.00, 1.12, .60, .14, 2.6, 110, .130, .0080, .42, 0.42},
		{"clay",       .50, 1.90, 1.10,    .55,  .12,  4.2,  130,    .070, .0045,   .38, 0.75}, {"mire",      .42, 2.10, 1.10, .75, .16, 4.4, 150, .150, .0080, .42, 0.8},
		// twarde miejsca na miękkiej drodze (Firm.cpp): lód na śniegu, stary asfalt i ubity żwir w błocie
		{"ice",       .23, 1.15,  .84, .10, .01,  .25,  12,    .004, .0004,   .30, 0.15}, {"oldroad", .84, 1.10, .96, .16, .01, 1.5, 10, .008, .0006, .24, 0.5}, {"hardpack", .72, 1.45, 1.02, .24, .03, 2.4, 40, .016, .0014, .28, 0.8}}; return L;
}
const Surface* SurfaceOf(const std::string& id) { for (const Surface& s : Surfaces()) if (id == s.id) return &s; return nullptr; }
std::string SurfaceTable(const std::string& car, int level, bool full)
{
	struct Row { const char* name; const char* road; double mu; const char* kind; double water; }; const Row L[] = {{"suchy asfalt", "dry", 1, nullptr, 0}, {"mokry asfalt", "wet", .84, nullptr, 0}, {"mokry asfalt, kałuża", "wet", .84, nullptr, .8}, {"śnieg na drodze", "snow", .46, nullptr, 0}, {"błoto na drodze", "mud", .56, nullptr, 0}, {"suchy żwir", "dry", 1, "gravel", 0}, {"mokry żwir", "wet", .84, "wetgravel", 0}, {"sucha trawa", "dry", 1, "grass", 0}, {"mokra trawa", "wet", .84, "wetgrass", 0}, {"piasek", "dry", 1, "sand", 0}, {"zaspa przy drodze", "snow", .46, "drift", 0}, {"głęboki śnieg", "snow", .46, "powder", 0}, {"lód na drodze", "snow", .46, "ice", 0}, {"stary asfalt w błocie", "mud", .56, "oldroad", 0}, {"ubity żwir w błocie", "mud", .56, "hardpack", 0}, {"glina przy drodze", "mud", .56, "clay", 0}, {"głębokie błoto", "mud", .56, "mire", 0}};
	std::string R = "| Nawierzchnia | 0-60 km/h | 80-0 km/h | Największe przeciążenie w zakręcie | Drift: ile trwa i jaki kąt | Prędkość po 6 s gazu |\n|---|---|---|---|---|---|\n";
	for (const Row& q : L)
	{
		const Surface* K = q.kind ? SurfaceOf(q.kind) : nullptr; Env env; if (K) { env.kind.fill(K); env.surf.fill(1); }
		const auto Make = [&](double v) { Car c(CarOf(car), {}, 1); c.level = level; c.assist = Levels()[level].assist; c.muTrack = q.mu; c.road = &GroundOf(q.road); c.Reset(0, 0, 0, v / 3.6); if (full) { c.gear = v > 75 ? 3 : v > 50 ? 2 : 1; c.Full(true); } return c; };
		const auto Go = [&](Car& c, const Input& in) { for (Wheel& w : c.wheels) w.water = q.water; if (full) { for (auto& p : c.body.patch) p = {}; c.StepFull(in, env); c.Give(); return; } c.Step(in, &env); if (K) { const double d = 1 - (K->drag + K->dragV * c.speed) * kDt; c.vx *= d; c.vz *= d; } };
		double t60 = 0, v6 = 0; { Car c = Make(0); for (int i = 0; i < 240 * 12; i++) { Go(c, {1, 0, 0, 0}); if (!t60 && c.speed > 60 / 3.6) t60 = (i + 1) * kDt; if (i == 240 * 6) v6 = c.speed * 3.6; } }
		double stop = 0; { Car c = Make(80); const double z = c.z; for (int i = 0; i < 240 * 20 && c.speed > .6; i++) Go(c, {0, 1, 0, 0}); stop = c.z - z; }
		double g = 0; { for (double st = .2; st <= 1; st += .1) { Car c = Make(60); double a = 0; int n = 0; for (int i = 0; i < 240 * 4; i++) { Go(c, {.35, 0, st, 0}); if (i > 300 && std::fabs(c.beta) < .3) { a += std::fabs(c.r * c.speed) / 9.81; n++; } } if (n > 200) g = std::max(g, a / n); } }
		double hold = 0, ang = 0; { Car c = Make(70); int n = 0; for (int i = 0; i < 240 * 12; i++) { const double b = std::fabs(c.beta); if (full) { const double be = -c.beta; const bool on = i < 170 && be < 24 * kDeg; Go(c, on ? Input{.5, 0, 1, 1} : Input{clampd(.72 + (38 * kDeg - be) * 1.6, .15, 1), 0, clampd(-(be - 36 * kDeg) * 1.7, -1, 1), 0}); } else Go(c, {i < 60 ? .3 : 1, 0, i < 90 ? 1. : std::fabs(c.beta) > .55 ? -.1 : .55, i >= 24 && i < 84 ? 1. : 0.}); if (b > 12 * kDeg && b < 80 * kDeg && c.speed > 4) { hold += kDt; ang += b / kDeg; n++; } } ang = n ? ang / n : 0; }
		char B[400]; std::snprintf(B, sizeof B, "| %s | %s | %.1f m | %.2f g | %.1f s, %.0f° | %.0f km/h |\n", q.name, t60 ? (std::to_string(t60).substr(0, 4) + " s").c_str() : "nie osiąga", stop, g, hold, ang, v6); R += B;
	}
	return R;
}
}
