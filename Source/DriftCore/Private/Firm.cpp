#include "Drift/Firm.h"
#include "Drift/Route.h"
#include "Drift/Simulation.h"
namespace drift {
// zapis w bajtach: środek −8..8 m, połowa szerokości −4..8 m
static double CentreOf(double c) { return c / 255 * 16 - 8; } static double HalfOf(double b) { return b / 255 * 12 - 4; }
static unsigned char Byte(double v) { return static_cast<unsigned char>(clampd(std::floor(v * 255 + 0.5), 0, 255)); }
void Firm::Put(const Spot& q)
{
	const double mid = (q.s0 + q.s1) / 2, half = (q.s1 - q.s0) / 2; spots.push_back(q);
	for (int i = std::max(0, int((q.s0 - 6) / STEP)); i <= int((q.s1 + 6) / STEP) && i < int(cells.size()); i++)
	{
		const double u = i * double(STEP) - mid, in = half - std::fabs(u), b = in < 0 ? in : q.b * std::pow(std::min(1.0, in / std::min(half * 0.6, std::max(q.b, 1.0))), 0.6); if (b < HalfOf(cells[i].b)) continue;
		cells[i] = {Byte((q.d + q.slant * u + 8) / 16), Byte((b + 4) / 12), static_cast<unsigned char>(q.kind == 'g' ? 128 + Byte(q.look) / 2 : Byte(q.look) / 2)};
	}
}
std::unique_ptr<Firm> Firm::Make(const Track& t, const Route* r, uint32_t seed)
{
	const std::string& cover = t.def.theme.cover; if (cover != "snow" && cover != "mud") return nullptr; std::unique_ptr<Firm> F(new Firm()); const bool ice = F->ice = cover == "snow"; F->cells.resize(size_t(std::min(double(W * H), t.Length() / STEP + 1.0))); F->first = SurfaceOf(ice ? "ice" : "oldroad"); F->second = SurfaceOf(ice ? "ice" : "hardpack");
	const auto fill = [&](double from, double to, uint32_t salt)
	{
		Rng rnd(static_cast<int32_t>(salt)); const auto kAt = [&](double s) { return t.k[size_t(clampd(s, 0, t.Length() - 1))]; }; const auto among = [](const std::vector<Span>& l, double a, double b) { for (const Span& o : l) if (b > o.s0 && a < o.s1) return true; return false; };
		for (double s = from + rnd() * 50; s < to - 12;)
		{
			double k = 0; for (double q = 0; q < 34; q += 2) if (std::fabs(kAt(s + q)) > std::fabs(k)) k = kAt(s + q); const double hw = t.hw[size_t(clampd(s, 0, t.Length() - 1))], u = rnd(), side = rnd() < 0.5 ? -1 : 1; Spot q; q.s0 = s; q.slant = 0; q.look = rnd(); q.kind = ice ? 'i' : rnd() < 0.62 ? 'a' : 'g';
			double len; if (ice)
			{
				// na zakręcie płat leży tylko po jednej stronie, więc da się go ominąć; lód przez całą szerokość jest krótki i na prostej, a na moście, który zamarza pierwszy, dłuższy
				if (std::fabs(k) > 1 / (95 * t.S)) { len = rnd.range(11, 19); q.b = hw * rnd.range(.25, .38); q.d = side * hw * rnd.range(.38, .55); }
				else if (among(t.def.bridges, s, s + 20)) { len = rnd.range(20, 30); q.b = hw * rnd.range(.55, .75); q.d = side * hw * .15; }
				else if (u < .26) { len = rnd.range(6, 9); q.b = hw * 1.25; q.d = 0; }
				else { len = rnd.range(18, 36); q.b = hw * rnd.range(.32, .52); q.d = side * hw * rnd.range(.12, .46); q.slant = rnd.range(-.05, .05); }
			}
			else if (u < .30) { len = rnd.range(14, 28); q.b = hw * 1.3; q.d = 0; } else { len = rnd.range(26, 62); q.b = hw * rnd.range(.32, .48); q.d = side * hw * rnd.range(.32, .50); q.slant = rnd.range(-.03, .03); }
			q.s1 = std::min(s + len, to); if (among(t.def.tunnels, q.s0 - 5, q.s1 + 5)) { s += 25; continue; } if (q.s1 - q.s0 > 5) F->Put(q); s = q.s1 + (ice ? rnd.range(55, 165) : rnd.range(45, 135));
		}
	};
	if (r) for (size_t i = 0; i < r->slots.size(); i++) { const Route::Slot& q = r->slots[i]; fill((i ? q.s0 : t.startS + 60) + 16, q.s1 - 16, (seed ^ uint32_t(q.sec + 1) * 2654435761u)); } else fill(t.startS + 85, (t.finishS ? t.finishS : t.Length()) - 40, seed); return F;
}
void Firm::Lane(double s, double& c, double& b) const
{
	const double u = std::max(s, 0.0) / double(STEP); const size_t i = size_t(u); if (i + 1 >= cells.size()) { c = 0; b = -4; return; } const double w = u - double(i); const Cell &A = cells[i], &B = cells[i + 1]; c = CentreOf(A.c + (B.c - A.c) * w); b = HalfOf(A.b + (B.b - A.b) * w);
}
double Firm::In(double x, double z, double s, double d) const
{
	double c, b; Lane(s, c, b); const double e = b - std::fabs(d - c); if (e < -1 || !noise) return e; return e + (noise->Noise(x * .31, z * .31, 0) - .5) * 1.1 + (noise->Noise(x * 1.7, z * 1.7, 1) - .5) * .22;
}
const Surface* Firm::Under(double x, double z, double s, double d) const { if (In(x, z, s, d) < 0) return nullptr; const size_t i = size_t(std::max(s, 0.0) / double(STEP) + .5); return cells[std::min(i, cells.size() - 1)].look < 128 ? first : second; }
std::vector<unsigned char> Firm::Pixels() const
{
	std::vector<unsigned char> P(size_t(W * H) * 4); for (size_t i = 0; i < size_t(W * H); i++) { const Cell q = i < cells.size() ? cells[i] : Cell(); P[i * 4] = q.look; P[i * 4 + 1] = q.b; P[i * 4 + 2] = q.c; P[i * 4 + 3] = 255; } return P;
}
}
