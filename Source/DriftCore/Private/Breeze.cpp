#include "Drift/Breeze.h"
#include <cmath>
#include "Drift/Maths.h"
namespace drift {
Breeze::Breeze(const std::string& theme, uint32_t seed) {
	static const std::pair<const char*, double> P[] = {{"neon", 0.3}, {"alpine", 0.35}, {"canyon", 0.4}, {"storm", 1.1}, {"frost", 0.5}, {"mud", 0.45}}; for (const auto& q : P) if (theme == q.first) power = q.second; // themes.js: wind
	const double a = double((seed * 2654435761u) >> 8) / double(1u << 24) * kTau; dx = std::cos(a); dz = std::sin(a);
}
double Breeze::Gust(double x, double z) const {
	const double u = x * dx + z * dz - RUN * t, v = z * dx - x * dz; return smooth(-0.6, 1.1, 0.62 * std::sin(u * 0.041 + 1.3 * std::sin(v * 0.017 + u * 0.006)) + 0.38 * std::sin(u * 0.0235 + v * 0.029 + 1.9) + 0.30 * std::sin(u * 0.093 - v * 0.021 + 4.1));
}
double Breeze::Lee(const World& w, double s, double x, double z) const {
	for (const Span& q : w.path.def.tunnels) if (s > q.s0 - 1 && s < q.s1 + 1) return 0; for (const Span& q : w.path.def.bridges) if (s > q.s0 && s < q.s1) return 1.15;
	w.Wide(x, z, 30, near); double n = 0; for (const Solid* o : near) { const double ax = x - o->x, az = z - o->z, d = std::sqrt(ax * ax + az * az), up = (ax * dx + az * dz) / std::max(1.0, d); /* 1: przeszkoda stoi od strony wiatru */ if (d > 30 || up < 0.1) continue; if (o->kind == 't') { if (o->H > 4) n += up * std::min(1.0, 14 / (d + 4)) * 0.13; } else if (!o->r && !o->hull && o->hx + o->hz > 4) n += up * 0.5; } return 1 - 0.62 * std::min(1.0, n);
}
}
