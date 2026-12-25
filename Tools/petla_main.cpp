// Trasa bez końca ułożona z odcinków:
//   petla.exe jazda <okrążenia> <trasa> <ziarno> [auto]  przejazd z przeszkodami, skoki na początek, dystans
//   petla.exe teren <trasa> <plik>                       wysokości z siatek (Intermediate/teren.mjs) a World::GroundAt banku i ułożonej drogi
//   petla.exe miejsca <trasa> <ziarno>                   gdzie zaczynają się odcinki
//   petla.exe droga <trasa> <ile ziaren>                 ciągłość drogi, odstęp od samej siebie, różne kolejności
#include "Drift/Drive.h"
#include "Drift/Route.h"
#include "Drift/Scenery.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
using namespace drift;
static std::vector<char> Bytes(const std::string& f) { std::ifstream in(f, std::ios::binary); return std::vector<char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); }
static std::shared_ptr<Route> Open(const std::string& id, uint32_t seed) { auto r = Route::File(id, "Content/Drift/" + id + ".odc", seed); if (!r) { std::printf("brak albo zly plik %s.odc\n", id.c_str()); std::exit(1); } return r; }
int main(int n, char** a) {
	const std::string what = n > 1 ? a[1] : ""; const auto now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	if (what == "droga") {
		const std::string id = a[2]; const int N = std::atoi(a[3]); std::set<std::string> orders; double jump = 0, turn = 0, near = 1e9, lo = 1e9, hi = 0, step = 0, hop = 0; int bad = 0;
		for (int q = 1; q <= N; q++) {
			const auto r = Open(id, uint32_t(q) * 7919u); const Track& t = *r->track; orders.insert(r->Order()); lo = std::min(lo, t.loopS); hi = std::max(hi, t.loopS);
			for (int i = 1; i < t.Length(); i++) { const double d = std::sqrt(hyp(t.x[i] - t.x[i - 1], t.z[i] - t.z[i - 1]) * hyp(t.x[i] - t.x[i - 1], t.z[i] - t.z[i - 1])); step = std::max(step, std::fabs(d - 1)); jump = std::max(jump, std::fabs(t.y[i] - t.y[i - 1])); turn = std::max(turn, std::fabs(t.h[i] - t.h[i - 1])); }
			for (int i = 0; i < t.Length(); i += 4) t.ForNear(t.x[i], t.z[i], 80, [&](int j, double d2) { if (i - j > 85 * t.S) near = std::min(near, std::sqrt(d2)); });
			const int A = int(t.loopTo), B = int(t.loopS); for (int i = 0; i < 700; i++) hop = std::max({hop, std::fabs((t.x[B + i] - t.x[B]) - (t.x[A + i] - t.x[A])), std::fabs((t.z[B + i] - t.z[B]) - (t.z[A + i] - t.z[A])), std::fabs((t.y[B + i] - t.y[B]) - (t.y[A + i] - t.y[A]))});
			for (const auto& s : r->slots) { const int i = int(s.s0); if (i && (std::fabs(t.k[i]) > 1e-9 || std::fabs(t.hw[i] - 5) > 1e-9 || std::fabs(t.Shoulder(i, 1) - 1.5) > 1e-9 || std::fabs(s.top / 48 - std::round(s.top / 48)) > 1e-6)) bad++; }
		}
		std::printf("%s: %d ziaren, %d roznych kolejnosci, petla %.0f-%.0f m, krok drogi rozni sie od 1 m o %.4f, najwieksza zmiana wysokosci %.3f m i kierunku %.4f na metr, droga najblizej siebie %.1f m, po skoku 700 m drogi rozni sie o %.1e m, zlych laczen %d\n", id.c_str(), N, int(orders.size()), lo, hi, step, jump, turn, near, hop, bad); return 0;
	}
	if (what == "twarde") { // petla.exe twarde <trasa> [ziarno]: lód i twarde miejsca, a potem przejazd kierowcy z nimi i bez nich
		const std::string id = a[2]; std::shared_ptr<Route> r; std::unique_ptr<Track> own; TrackDef def = TrackOf(id); if (def.endless) r = Open(id, uint32_t(n > 3 ? std::atoi(a[3]) : 5)); else own = std::make_unique<Track>(def); const Track& t = r ? *r->track : *own; const auto F = Firm::Make(t, r.get(), r ? r->seed : 20261224u); const auto raw = Bytes("Content/Drift/puddles.bin"); Puddles P; P.Load(reinterpret_cast<const uint8_t*>(raw.data()), raw.size()); P.Soften(); P.wet = def.theme.wet; P.mud = BaseOf(id) == "mud";
		if (F) { F->noise = &P; double len = 0; for (const auto& q : F->spots) { len += q.s1 - q.s0; if (n > 4) std::printf("%c s=%.0f-%.0f srodek %.1f polowa %.1f krzywizna 1/%.0f\n", q.kind, q.s0, q.s1, q.d, q.b, 1 / std::max(1e-4, std::fabs(t.k[size_t((q.s0 + q.s1) / 2)]))); } std::printf("%s: %d miejsc, %.0f m z %d m drogi\n", id.c_str(), int(F->spots.size()), len, t.Length()); }
		else { double best = 0; std::string o; for (double s = 60; s < t.Length() - 60; s += 1) { const Proj p = t.At(s); double m = 0, md = 0; for (double d = -p.hw + .5; d < p.hw - .4; d += .4) { const double v = P.At(p.cx + p.lx * d, p.cz + p.lz * d, s, d, p.hw); if (v > m) { m = v; md = d; } } if (m > .7 && s > best + 60) { best = s; char B[64]; std::snprintf(B, 64, "%.0f,%.1f(%.2f) ", s, md, m); o += B; } } std::printf("%s: kaluze %s\n", id.c_str(), o.c_str()); }
		for (const char* car : {"s13x", "kaiser"}) for (int level : {0, 2}) for (int with = 0; with < 2; with++) {
			World W(t); Simulation S(t, CarOf(car), {}, Levels()[level].assist, def.mu); S.world = r ? nullptr : &W; S.car.level = level; S.puddles = P.wet > .01 && def.theme.cover != "snow" ? &P : nullptr; S.firm = with ? F.get() : nullptr; S.Real(); S.Place(t.startS); Bot B(S, 0, 1, level < 2); double time = 0, on = 0, load = 0, worst = 0, last = 0; int out = 0; bool was = false; std::map<char, double> what;
			const double end = r ? t.loopS : t.finishS - 5; while (S.s < end && time < 600) { const Input in = B.Update(kDt); S.Step(in); S.hits.clear(); if (!F && !with) for (Wheel& w : S.car.wheels) w.carry = 0; time += kDt; for (const Wheel& w : S.car.wheels) { on += w.firm ? kDt / 4 : 0; if (w.carry > .03) what[w.what] += kDt / 4; } const bool o = S.off || std::fabs(S.proj.d) > S.proj.hw; if (o && !was) out++; was = o; worst = std::max(worst, std::fabs(S.car.beta) / kDeg); if (S.s > last + .5) { last = S.s; load = time; } if (time - load > 6) { if (!with || !F) std::printf("    utkniecie: s=%.0f d=%.1f predkosc %.1f kat drogi %.0f st., cofanie %d\n", S.s, S.proj.d, S.car.speed, wrapPi(S.car.yaw - S.proj.h) / kDeg, int(in.brake > .5)); S.Place(S.s + 5); load = time; out += 100; } }
			std::printf("  %s poziom %d %s: %.1f s, na twardym %.1f s, wyjazdy poza droge %d, najwiekszy kat %.0f; material na oponach", car, level, F ? with ? "z miejscami" : "bez miejsc " : with ? "mokre i brudne opony" : "opony zawsze czyste   ", time, on, out, worst); for (const auto& [k, v] : what) std::printf(" %c %.0f s", k, v); std::printf("\n");
		}
		return 0;
	}
	if (what == "trasa") { // petla.exe trasa <trasa>: przejazd z przeszkodami przez zwykłą trasę; osobno liczy to, co dzieje się na zjazdach pod ulicę
		const std::string id = a[2]; const TrackDef def = TrackOf(id); const Track t(def); const auto hit = Bytes("Content/Drift/" + id + ".hit"); const auto raw = Bytes("Content/Drift/puddles.bin"); Puddles P; P.Load(reinterpret_cast<const uint8_t*>(raw.data()), raw.size()); P.Soften(); P.wet = def.theme.wet; P.mud = BaseOf(id) == "mud";
		double bend = 0, grade = 0, gap = 0; for (int i = 1; i + 1 < t.Length(); i++) { gap = std::max(gap, std::fabs(t.y[i] - t.y[i - 1])); grade = std::max(grade, std::fabs(t.g[i])); bend = std::max(bend, std::fabs(t.y[i + 1] - 2 * t.y[i] + t.y[i - 1])); } std::printf("%s: %d m, zjazdy %d, najwiekszy spadek %.1f%%, najmniejszy promien pionowy %.0f m\n", id.c_str(), t.Length(), int(def.dips.size()), grade * 100, 1 / std::max(bend, 1e-9)); for (const Dip& d : def.dips) for (double s = d.s0 - 5; s <= d.s1 + 5; s += 24) { const Proj p = t.At(s); std::printf(" %.0f: y %.2f grunt za murem %.2f sucho %.2f;", s, p.cy, World(t).GroundAt(p.cx + p.lx * (p.hw + 4.2), p.cz + p.lz * (p.hw + 4.2)), t.Dry(s)); } if (!def.dips.empty()) std::printf("\n");
		for (const char* car : {"s13x", "kaiser"}) for (int level : {0, 2}) {
			World W(t); Run R(t, &W, CarOf(car), Tune{}, level, Levels()[level].assist, def.mu); Scenery Q(W, R.sim); Q.real = true; if (!Q.Load(reinterpret_cast<const uint8_t*>(hit.data()), hit.size())) { std::printf("zle dane zderzen\n"); return 1; } R.sim.puddles = P.wet > .01 ? &P : nullptr; R.sim.Real(); R.auto_ = true; R.hurt = true; R.dmg.k = 0; R.mode = Mode::Free; R.score.zones = ZonesOf(t); R.Restart(); double lo = 9, hi = 0, off = 0, top = 0, slow = 1e9, in = 0; int bumps = 0, k = 0, air = 0; std::string where; int ret = 0;
			for (; R.sim.s < t.finishS - 3 && k < 240 * 600; k++) { R.Step(); if (k % 4 == 3) Q.Update(kDt * 4); const Car& c = R.sim.car; if (R.returns != ret) { ret = R.returns; char B[40]; std::snprintf(B, 40, " %.0f", R.sim.s); where += B; } for (const Dip& d : def.dips) if (R.sim.s > d.s0 && R.sim.s < d.s1) { in += kDt; double l = 0; for (const Wheel& w : c.wheels) l += w.load; const double f = l / (c.spec->mass * 9.81); lo = std::min(lo, f); hi = std::max(hi, f); off = std::max(off, std::fabs(c.y - R.sim.proj.y)); top = std::max(top, c.speed); slow = std::min(slow, c.speed); air += R.sim.air; } }
			std::printf("  %s poziom %d: %.0f s, powroty %d (%s ), wypadki %d; na zjazdach %.1f s, predkosc %.0f-%.0f km/h, nacisk kol %.2f-%.2f ciezaru, w powietrzu %.2f s, odejscie od drogi %.2f m\n", car, level, k * kDt, R.returns, where.c_str(), R.crashes, in, slow * 3.6, top * 3.6, lo, hi, air * kDt, off);
		}
		return 0;
	}
	if (what == "miejsca") { const auto r = Open(a[2], uint32_t(std::atoi(a[3]))); std::string o; for (const auto& q : r->slots) std::printf("%d:%.0f ", q.sec, q.s0); std::printf("\npetla %.0f\n", r->track->loopS); return 0; }
	if (what == "teren") {
		const std::string id = a[2]; const auto r = Open(id, 5); const auto b = Bytes(a[3]); const size_t N = b.size() / 24; const auto* p = reinterpret_cast<const double*>(b.data()); World W(*r->track, r); double m1 = 0, m2 = 0, s1 = 0; int far = 0, n2 = 0, edge = 0, cnt = 0; double me = 0;
		for (size_t i = 0; i < N; i++) { const double x = p[i * 3], z = p[i * 3 + 1], y = p[i * 3 + 2], g = r->bank->GroundAt(x, z), d = std::fabs(g - y); std::vector<int> c; double q2 = 1e9; r->bankTrack->ForNear(x, z, 75, [&](int, double d2) { q2 = std::min(q2, d2); }); if (q2 < 144 || q2 > 5000) continue; /* poza drogą, ale tam, gdzie da się dojechać */ cnt++; m1 = std::max(m1, d); s1 += d; far += d > 0.02; const int k = r->SecAtZ(z - 1e-6); if (k) { const double t = std::fabs(z - r->joints[k].z); if (t < 1e-3) { edge++; me = std::max(me, d); } } for (const auto& s : r->slots) if (s.sec == k) { n2++; m2 = std::max(m2, std::fabs(W.GroundAt(x + s.dx, z - 1e-6 + s.dz) - s.dy - y)); break; } }
		std::printf("%s: %zu punktow siatki poza droga, bank: srednio %.4f m, najwiecej %.3f m, ponad 2 cm: %d; na samych laczeniach %d punktow, najwiecej %.4f m; ulozona droga: %d punktow, najwiecej %.3f m\n", id.c_str(), size_t(cnt), s1 / cnt, m1, far, edge, me, n2, m2); return 0;
	}
	const int laps = std::atoi(a[2]); const std::string id = a[3]; const uint32_t seed = uint32_t(std::atoi(a[4])); const std::string only = n > 5 ? a[5] : ""; const double t0 = now(); const auto r = Open(id, seed); const double t1 = now(); const auto raw = Bytes("Content/Drift/" + id + ".hit"); const std::vector<uint8_t> hit = r->Hit(reinterpret_cast<const uint8_t*>(raw.data()), raw.size()); const double t2 = now(); const Track& t = *r->track;
	std::printf("== %s ziarno %u: %s\n   droga %d m, petla %.0f -> %.0f, ukladanie drogi %.2f s, przeszkod %.2f s (%.1f MB)\n", id.c_str(), seed, r->Order().c_str(), t.Length(), t.loopS, t.loopTo, t1 - t0, t2 - t1, double(hit.size()) / 1048576);
	for (const char* car : {"s13x", "kaiser"}) for (int level : {0, 2}) {
		if (!only.empty() && only != car) continue; World W(t, r); Run R(t, &W, CarOf(car), Tune{}, level, Levels()[level].assist, r->def.mu); Scenery Q(W, R.sim); Q.real = true; if (!Q.Load(hit.data(), hit.size())) { std::printf("zle dane zderzen\n"); return 1; } R.sim.Real(); R.auto_ = true; R.hurt = true; R.dmg.k = 0; R.mode = Mode::Free; R.score.zones = ZonesOf(t); R.Restart(); int hops = 0, perfect = 0, k = 0; R.score.onEvent = [&](const char*, const std::string& s, double) { if (s == "PERFECT DRIFT") perfect++; }; double worst = 0, last = 0, gap = 0, py = R.sim.proj.y;
		for (; hops < laps && k < 240 * 1500; k++) { const double v0 = R.sim.car.speed, d0 = R.sim.proj.d, y0 = wrapPi(R.sim.car.yaw - R.sim.proj.h), D0 = R.Distance(), rise = R.sim.car.y - R.sim.proj.y, s0 = R.sim.s; R.Step(); if (k % 4 == 3) Q.Update(kDt * 4); if (R.hops == hops && std::fabs(R.sim.s - s0) < 1) gap = std::max(gap, std::fabs(R.sim.proj.cy - py)); py = R.sim.proj.cy; if (R.hops != hops) { hops = R.hops; const Car& c = R.sim.car; std::printf("  %s poziom %d, skok %d po %.0f s: predkosc %.2f->%.2f, d %.2f->%.2f, kat do drogi %.4f->%.4f, nad droga %.3f->%.3f, dystans %.1f->%.1f, s %.1f->%.1f\n", car, level, hops, k * kDt, v0, c.speed, d0, R.sim.proj.d, y0, wrapPi(c.yaw - R.sim.proj.h), rise, c.y - R.sim.proj.y, D0, R.Distance(), s0, R.sim.s); last = 0; } if (hops && last < 1) { last += kDt; worst = std::max(worst, std::fabs(R.sim.car.y - R.sim.proj.y)); } }
		std::printf("%s poziom %d: %.0f s jazdy, %.0f m, powroty %d, wypadki %d, potracone %d, PERFECT DRIFT %d, punkty %.0f, najwieksze odejscie od drogi w 1 s po skoku %.3f m, najwiekszy uskok drogi %.3f m\n", car, level, k * kDt, R.Distance(), R.returns, R.crashes, Q.knocked, perfect, R.score.total, worst, gap);
	}
	return 0;
}
