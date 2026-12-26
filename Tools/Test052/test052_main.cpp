// Testy poprawek fizyki 0.5.2 (rdzen DriftCore, bez Unreala). Budowanie i uruchomienie: Tools\Test052\test052.cmd
//   test052.exe [a|b|c|d|e|f|g ...]   bez argumentow: wszystkie
//   a  meta przy grupowaniu krokow 30/60/120/240 (czas, punkty, rywale po finiszu gracza, miejsce)
//   b  punkty bez kontaktu z podlozem (powietrze, bryla bez kol)
//   c  spusty pada i pedaly klawiatury (Trigger, Restart zeruje stan, blokada po mecie)
//   d  Endless: deterministyczne laczenia (Route::Make / Route::Hit) i zakresy indeksow
//   e  powrot klawiszem R po mecie nie liczy sie jako RESET
//   f  rywale w pelnym swiecie hamuja po swojej mecie, gdy gracz juz skonczyl
//   g  generator Rng: zakres [0,1)
// Z -DBASELINE test kompiluje sie tez ze zrodlami sprzed poprawek (HEAD): sprawdza, czy testy wykrywaja stare bledy.
#include "Drift/Drive.h"
#include "Drift/Rivals.h"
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
#include <string>
#include <vector>
using namespace drift;

#ifdef BASELINE
#define RT(r) ((r).time)
#else
#define RT(r) ((r).RaceTime())
#endif

static int gFail = 0, gPass = 0;
#define CHECK(cond, ...) do { if (cond) { gPass++; } else { gFail++; std::printf("  FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::vector<char> Bytes(const std::string& f) { std::ifstream in(f, std::ios::binary); return std::vector<char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); }
static uint64_t Fnv(const void* p, size_t n, uint64_t h = 1469598103934665603ull) { const auto* b = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } return h; }

// ---------- a: meta i rywale przy roznym grupowaniu krokow ----------
namespace {
struct Out {
	uint64_t finishStep = 0, steps = 0; double tFinish = 0, tAtDone = 0, tEnd = 0, scoreFinish = 0, scoreEnd = 0, speedFinish = 0, speedEnd = 0; std::vector<double> rt; int place = 0, placeEnd = 0; bool all = false, ok = false; int doneAfter = 0;
};
void Duel(Run& r, std::vector<std::unique_ptr<Rival>>& L, std::vector<Simulation*>& all) { // jak ADriftCar::Duel
	for (auto& v : L) v->Update(kDt, true, r.sim.s, all, RT(r));
	std::vector<CarHit> pairs; Hit mine; Collide(all, pairs, mine); if (mine.v > 0) { mine.car = true; r.sim.AddHit(mine); }
	for (const CarHit& p : pairs) { Hit h = p.h; h.v *= .75; if (p.a == 0) r.Wreck(h); else if (L[size_t(p.a - 1)]->hurt) L[size_t(p.a - 1)]->wounds.Wreck(L[size_t(p.a - 1)]->sim.car, h, 1, 0); if (Rival& b = *L[size_t(p.b - 1)]; b.hurt) b.wounds.Wreck(b.sim.car, h, -1, 0); }
}
Out Race(int fps, int diff, const std::string& id = "akiyama") {
	Out o; const Track T(TrackOf(id)); Run r(T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T.def.mu); r.auto_ = true; r.hurt = true; r.mode = Mode::Race; r.Restart();
	std::vector<std::unique_ptr<Rival>> L; std::vector<Simulation*> all{&r.sim}; for (int i = 0; i < 5; i++) { L.push_back(std::make_unique<Rival>(i, 5, T, T.def.mu, diff, "s13x", 1, 3, 1, 0.4)); all.push_back(&L.back()->sim); }
	const int per = 240 / fps; bool fin = false, done = false; uint64_t lastRival = 0; const uint64_t cap = 240ull * 600;
	while (o.steps < cap) {
		for (int k = 0; k < per; k++) {
			r.Step(); o.steps++;
			if (r.finished && !fin) { fin = true; o.finishStep = o.steps; o.tFinish = r.time; o.scoreFinish = r.score.total; o.speedFinish = r.sim.car.speed; }
			Duel(r, L, all);
		}
		if (r.finished && !r.done) { r.done = true; done = true; o.tAtDone = r.time; }
		if (done) o.doneAfter++;
		bool every = true; for (auto& v : L) every &= v->time >= 0; if (every && !lastRival) lastRival = o.steps;
		if (fin && every && o.steps > lastRival + 240 * 4 && o.steps > o.finishStep + 240 * 10) break;
	}
	o.tEnd = r.time; o.scoreEnd = r.score.total; o.speedEnd = r.sim.car.speed; o.all = true; for (auto& v : L) { o.rt.push_back(v->time); o.all &= v->time >= 0; } o.ok = fin;
	if (fin) { double mine = o.tFinish; int n = 1; for (double t : o.rt) n += t >= 0 && t < mine; o.place = n; o.placeEnd = PlaceOf(T.finishS, o.tFinish, true, L); }
	return o;
}
void TestA() {
	std::printf("[a] meta i rywale przy grupowaniu 30/60/120/240 FPS\n");
	for (int diff : {0, 1, 2}) {
		Out base; bool have = false; int after = 0;
		for (int fps : {240, 120, 60, 30}) {
			const double t0 = Now(); const Out o = Race(fps, diff); std::string rts; for (double t : o.rt) { char b[32]; std::snprintf(b, sizeof b, " %.4f", t); rts += b; }
			std::printf("  trudnosc %d, %3d FPS: meta w kroku %llu (%.4f s), czas po klatce meta %.4f, czas na koncu %.4f, punkty %.0f -> %.0f, rywale:%s, miejsce %d/%d, %.1f s\n", diff, fps, (unsigned long long)o.finishStep, o.tFinish, o.tAtDone, o.tEnd, o.scoreFinish, o.scoreEnd, rts.c_str(), o.place, o.placeEnd, Now() - t0);
			CHECK(o.ok, "gracz nie dojechal do mety w limicie czasu (fps %d)", fps); if (!o.ok) continue;
			CHECK(o.finishStep > 0 && o.tFinish == double(o.finishStep) * kDt, "czas mety %.12f != krok %llu * kDt", o.tFinish, (unsigned long long)o.finishStep);
			CHECK(o.tAtDone == o.tFinish, "czas po klatce z meta %.12f != czas mety %.12f: zegar nie stoi miedzy meta a done", o.tAtDone, o.tFinish);
			CHECK(o.tEnd == o.tFinish, "czas na koncu %.12f != czas mety %.12f", o.tEnd, o.tFinish);
			CHECK(o.scoreEnd == o.scoreFinish, "punkty rosna po mecie: %.1f -> %.1f", o.scoreFinish, o.scoreEnd);
			CHECK(o.speedEnd < o.speedFinish * 0.5, "auto po mecie nie hamuje: %.1f -> %.1f m/s", o.speedFinish, o.speedEnd);
			CHECK(o.all, "nie wszyscy rywale dojechali");
			for (size_t i = 0; i < o.rt.size(); i++) { const double q = o.rt[i] / kDt; CHECK(o.rt[i] < 0 || std::fabs(q - std::round(q)) < 1e-6, "czas rywala %zu = %.9f nie jest wielokrotnoscia kroku", i, o.rt[i]); if (o.rt[i] > o.tFinish) after++; }
			CHECK(o.place == o.placeEnd, "miejsce z czasow (%d) != PlaceOf (%d)", o.place, o.placeEnd);
			if (!have) { base = o; have = true; }
			else { CHECK(o.finishStep == base.finishStep, "krok mety zalezy od FPS: %llu vs %llu", (unsigned long long)o.finishStep, (unsigned long long)base.finishStep); CHECK(o.tFinish == base.tFinish, "czas mety zalezy od FPS"); CHECK(o.scoreFinish == base.scoreFinish, "punkty na mecie zaleza od FPS"); CHECK(o.rt == base.rt, "czasy rywali zaleza od FPS"); CHECK(o.place == base.place, "miejsce zalezy od FPS"); }
		}
		if (diff == 0) CHECK(after > 0, "brak rywala, ktory dojechal po graczu: test nic nie sprawdza");
		std::printf("  trudnosc %d: rywali z czasem po finiszu gracza (suma po 4 uruchomieniach): %d\n", diff, after);
		if (diff == 0) for (double t : base.rt) CHECK(t > base.tFinish, "rywal ze stalym czasem %.4f <= czas gracza %.4f (zamrozony zegar)", t, base.tFinish);
	}
}
}

// ---------- b: punkty bez kontaktu ----------
namespace {
// Wymusza stan auta, ktory spelnia wszystkie warunki driftu poza kontaktem, i liczy tyki punktacji.
struct Rig {
	std::unique_ptr<Track> T; std::unique_ptr<Run> r; double v = 25;
	Rig() { T = std::make_unique<Track>(TrackOf("akiyama")); r = std::make_unique<Run>(*T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T->def.mu); r->sim.Place(T->startS + 100, 25); r->score.Reset(r->sim.s); }
	void Tick(bool air, bool bodyOn, int wheels, bool slide = true) {
		Simulation& s = r->sim; Car& c = s.car; const double h = s.proj.h, b = slide ? 30 * kDeg : 0; s.s += v * kDt; s.air = air; c.body.on = bodyOn; c.body.wheels = wheels; c.speed = v; c.beta = b; c.vf = v * std::cos(b); c.vl = v * std::sin(b); c.vx = v * std::sin(h); c.vz = v * std::cos(h); c.yaw = h; c.daze = 0; s.off = false; s.hits.clear(); r->score.Update(kDt, s);
	}
	double Run1(double sec, bool air, bool bodyOn, int wheels) { for (int i = 0; i < int(sec * 240); i++) Tick(air, bodyOn, wheels); return r->score.chain; }
};
void TestB() {
	std::printf("[b] punkty bez kontaktu z podlozem\n");
	{ Rig g; const double c = g.Run1(1.5, false, false, 4); CHECK(c > 50, "kontrola: drift na ziemi powinien liczyc punkty, jest %.1f", c); std::printf("  na ziemi (plaski model): serie %.0f\n", c); }
	{ Rig g; const double c = g.Run1(1.5, true, false, 4); CHECK(c == 0 && !g.r->score.active, "w powietrzu (sim.air) serie %.1f, active %d", c, int(g.r->score.active)); std::printf("  w powietrzu: serie %.0f\n", c); }
	{ Rig g; const double c = g.Run1(1.5, false, true, 4); CHECK(c > 50, "kontrola: bryla na 4 kolach powinna liczyc, jest %.1f", c); std::printf("  bryla, 4 kola: serie %.0f\n", c); }
	{ Rig g; const double c = g.Run1(1.5, false, true, 1); CHECK(c > 50, "bryla na 1 kole (kontakt) powinna liczyc, jest %.1f", c); }
	{ Rig g; const double c = g.Run1(1.5, false, true, 0); CHECK(c == 0 && !g.r->score.active, "bryla bez kol (leży/zawieszona) serie %.1f", c); std::printf("  bryla, 0 kol, nie w powietrzu: serie %.0f\n", c); }
	{ Rig g; const double c = g.Run1(1.5, true, true, 4); CHECK(c == 0, "powietrze ma pierwszenstwo nad kolami: %.1f", c); }
	{ // zlot w powietrze w srodku serii: licznik stoi, po ladowaniu rusza dalej
		Rig g; const double a = g.Run1(1.0, false, false, 4); const double mult0 = g.r->score.mult; const double b = g.Run1(1.0, true, false, 4); const bool act = g.r->score.active; const double c = g.Run1(1.0, false, false, 4);
		CHECK(b == a, "w locie serie rosna: %.2f -> %.2f", a, b); CHECK(!act, "w locie serie jest aktywna"); CHECK(c > b, "po ladowaniu serie nie rusza: %.2f -> %.2f", b, c); CHECK(g.r->score.mult >= mult0, "mnoznik spadl"); std::printf("  lot w srodku serii: %.0f -> %.0f (w locie) -> %.0f (po ladowaniu)\n", a, b, c);
	}
	{ // dlugi lot: po 2 s przerwy seria jest wyplacana, ale nie rosnie
		Rig g; g.Run1(1.0, false, false, 4); const double total0 = g.r->score.total; g.Run1(2.5, true, false, 4); CHECK(g.r->score.chain == 0, "po 2,5 s w locie seria nie zostala wyplacona"); CHECK(g.r->score.total > total0, "wyplata serii nie trafila do total"); std::printf("  lot 2,5 s: seria wyplacona, total %.0f -> %.0f\n", total0, g.r->score.total);
	}
}
}

// ---------- c: spusty i pedaly ----------
namespace {
// Lustro wyrazen z ADriftCar::ReadInput (DriftCar.cpp); zgodnosc tekstu pilnuje Tools/Test052/zrodla.mjs.
double MixThrottle(bool up, double key, double g) { return !up && g > 0 ? g : std::max(key, g); }
void TestC() {
	std::printf("[c] spusty pada i pedaly klawiatury\n");
	CHECK(Trigger(0, 1) == 0 && Trigger(0.039, 1) == 0, "martwa strefa"); CHECK(Trigger(1, 1) == 1 && Trigger(2, 0.5) == 1, "pelne wychylenie"); double prev = -1; bool mono = true; for (int i = 0; i <= 1000; i++) { const double v = Trigger(i / 1000.0, 0.62); mono &= v >= prev && v >= 0 && v <= 1; prev = v; } CHECK(mono, "Trigger nie jest monotoniczny w [0,1]");
	CHECK(MixThrottle(false, 0, 0.7) == 0.7, "sam spust"); CHECK(MixThrottle(true, 0.4, 0) == 0.4, "sama klawiatura"); CHECK(MixThrottle(true, 0.4, 0.7) == 0.7 && MixThrottle(true, 0.9, 0.3) == 0.9, "oba: wiekszy"); CHECK(MixThrottle(false, 0.6, 0.7) == 0.7, "puszczony klawisz, zanikajacy pedal nie miesza sie ze spustem"); CHECK(MixThrottle(false, 0.6, 0) == 0.6, "puszczony klawisz zanika, bez spustu");
#ifndef BASELINE
	const Track T(TrackOf("akiyama")); Run r(T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T.def.mu); r.Restart();
	CHECK(r.keyThrottle == 0 && r.keyBrake == 0, "start: pedaly niezerowe"); r.keyThrottle = .8; r.keyBrake = .6; r.keys.v = .5; r.Restart(); CHECK(r.keyThrottle == 0 && r.keyBrake == 0 && r.keys.v == 0, "Restart nie zeruje pedalow: %.2f %.2f %.2f", r.keyThrottle, r.keyBrake, r.keys.v);
	r.keyThrottle = .8; r.keyBrake = .3; for (int i = 0; i < 480; i++) r.Step(); CHECK(r.keyThrottle == .8 && r.keyBrake == .3, "Step zmienia stan pedalow klawiatury (to robi tylko wejscie z gry)");
	// po mecie sterowanie jest zablokowane, ale stan pedalow klawiatury ma przetrwac
	r.Restart(); r.auto_ = false; r.keyThrottle = .8; r.in.throttle = 1; r.finished = true; r.sim.car.speed = 20; r.Step(); CHECK(r.in.throttle == 0 && r.in.handbrake == 0 && r.in.brake > 0, "po mecie wejscia nie sa zablokowane: gaz %.2f hamulec %.2f", r.in.throttle, r.in.brake); CHECK(r.keyThrottle == .8, "blokada po mecie zjadla stan pedalu klawiatury");
	CHECK(RT(r) == r.RaceTime() && r.RaceTime() == 1 * kDt, "RaceTime po Restart+1 kroku (finished): %.9f", r.RaceTime());
	r.Restart(); CHECK(r.RaceTime() == 0 && r.time == 0, "Restart nie zeruje zegara wyscigu"); for (int i = 0; i < 1000; i++) r.Step(); CHECK(r.RaceTime() == 1000 * kDt && r.time == 1000 * kDt, "zegar: %.9f / %.9f", r.RaceTime(), r.time);
	{ Run q(T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T.def.mu); q.Restart(); double acc = 0; for (int i = 0; i < 240 * 600; i++) { q.Step(); acc += kDt; } CHECK(std::fabs(q.time - acc) < 1e-6 && q.time == 240 * 600 * kDt, "dryf zegara po 600 s: %.12f vs sumowanie %.12f", q.time, acc); std::printf("  zegar po 600 s: %.12f (suma kDt: %.12f)\n", q.time, acc); }
#else
	std::printf("  (BASELINE: pola keyThrottle/keyBrake/RaceTime nie istnieja w HEAD)\n");
#endif
}
}

// ---------- e: powrot R po mecie ----------
void TestE() {
	std::printf("[e] Respawn po mecie\n");
	const Track T(TrackOf("akiyama")); Run r(T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T.def.mu); r.Restart(); r.auto_ = true;
	r.Respawn(); CHECK(r.back.On(), "kontrola: Respawn w trakcie jazdy powinien ruszyc powrot"); r.back.Clear(); r.score.lastBreak.clear();
	r.finished = true; r.Respawn(); CHECK(!r.back.On() && r.score.lastBreak != "RESET", "Respawn po mecie rusza powrot (finished)");
	r.finished = false; r.done = true; r.Respawn(); CHECK(!r.back.On() && r.score.lastBreak != "RESET", "Respawn po done rusza powrot");
	r.done = false; r.Respawn(); CHECK(r.back.On(), "Respawn po Restart-owym zdjeciu done znowu dziala");
}

// ---------- g: Rng ----------
void TestG() {
	std::printf("[g] Rng [0,1)\n");
	double lo = 1, hi = 0; for (uint32_t seed : {0u, 1u, 2u, 12345u, 0x7fffffffu, 0x80000000u, 0xffffffffu, 2654435761u}) { Rng q(static_cast<int32_t>(seed * 2654435761u + 12345u)); for (int i = 0; i < 2000000; i++) { const double v = q(); lo = std::min(lo, v); hi = std::max(hi, v); if (!(v >= 0 && v < 1)) { CHECK(false, "Rng poza [0,1): %.17g (seed %u, krok %d)", v, seed, i); return; } } }
	CHECK(true, ""); std::printf("  16M losowan: min %.3e, max %.9f\n", lo, hi);
}

// ---------- d: Endless ----------
namespace {
struct Rec { std::string n; uint32_t type = 0, count = 0; size_t off = 0; };
bool ReadHit(const std::vector<uint8_t>& b, std::vector<Rec>& L) {
	L.clear(); if (b.size() < 4 || std::memcmp(b.data(), "HIT1", 4)) return false; size_t p = 4; while (p + 12 <= b.size()) { uint32_t h[3]; std::memcpy(h, &b[p], 12); const size_t bytes = size_t(h[2]) * (h[1] == 8 ? 8 : h[1] == 1 ? 1 : 4); p += 12; if (p + h[0] + bytes > b.size()) return false; Rec r; r.n.assign(reinterpret_cast<const char*>(&b[p]), h[0]); r.type = h[1]; r.count = h[2]; p += h[0]; r.off = p; p += bytes; L.push_back(std::move(r)); } return p == b.size();
}
std::vector<double> Doubles(const std::vector<uint8_t>& b, const Rec& r) { std::vector<double> v(r.type == 8 ? r.count : 0); if (!v.empty()) std::memcpy(v.data(), &b[r.off], v.size() * 8); return v; }
uint64_t Digest(const Route& R) {
	uint64_t h = Fnv(R.Order().data(), R.Order().size()); const Track& t = *R.track; for (const auto* a : {&t.x, &t.y, &t.z, &t.h, &t.k, &t.hw, &t.g}) h = Fnv(a->data(), a->size() * 8, h);
	for (const auto& q : R.slots) { const double d[9] = {double(q.sec), q.s0, q.s1, q.ds, q.dx, q.dy, q.dz, q.top, q.end}; h = Fnv(d, sizeof d, h); } const double lp[2] = {t.loopS, t.loopTo}; return Fnv(lp, sizeof lp, h);
}
bool SameSlots(const Route& a, const Route& b) { if (a.slots.size() != b.slots.size() || a.joints.size() != b.joints.size()) return false; for (size_t i = 0; i < a.slots.size(); i++) { const auto &p = a.slots[i], &q = b.slots[i]; if (p.sec != q.sec || p.s0 != q.s0 || p.s1 != q.s1 || p.ds != q.ds || p.dx != q.dx || p.dy != q.dy || p.dz != q.dz || p.top != q.top || p.end != q.end) return false; } return true; }
// Niezmienniki ukladu drogi; zwraca liczbe odcinkow banku.
int RouteInvariants(const Route& R, const std::string& tag, int most) {
	const int n = int(R.joints.size()); const size_t S = R.slots.size(); const Track& t = *R.track; if (n < 6 || S == 0) { CHECK(false, "%s: za malo odcinkow (%d) albo pusta droga", tag.c_str(), n); return n; }
	const int pool = n - 2; const int M = (most > 4 && pool > most) ? most : pool;
	CHECK(int(S) == M + 4 + 2, "%s: liczba miejsc %zu != %d (M=%d)", tag.c_str(), S, M + 6, M);
	CHECK(R.slots.front().sec == 0 && R.slots.back().sec == n - 1, "%s: pierwszy/ostatni odcinek %d/%d", tag.c_str(), R.slots.front().sec, R.slots.back().sec);
	std::set<int> mid; bool inRange = true; for (size_t i = 1; i + 1 < S; i++) { const int k = R.slots[i].sec; inRange &= k >= 1 && k <= n - 2; if (i <= size_t(M)) mid.insert(k); } for (const auto& q : R.slots) inRange &= q.sec >= 0 && q.sec < n; CHECK(inRange, "%s: numer odcinka poza zakresem [0,%d)", tag.c_str(), n); CHECK(int(mid.size()) == M, "%s: %zu roznych odcinkow w srodku, oczekiwano %d", tag.c_str(), mid.size(), M);
	bool rep = S >= size_t(M + 6); for (int i = 0; rep && i < 4; i++) rep &= R.slots[size_t(M + 1 + i)].sec == R.slots[size_t(1 + i)].sec; CHECK(rep, "%s: powtorka pierwszych 4 odcinkow nie zgadza sie", tag.c_str());
	bool contig = R.slots[0].s0 == 0, down = true, ordered = true; for (size_t i = 0; i + 1 < S; i++) { contig &= R.slots[i].s1 == R.slots[i + 1].s0; down &= R.slots[i + 1].top < R.slots[i].top; ordered &= R.slots[i].s1 > R.slots[i].s0; } ordered &= R.slots.back().s1 > R.slots.back().s0;
	CHECK(contig, "%s: miejsca drogi nie przylegaja (s1 != s0 nastepnego)", tag.c_str()); CHECK(down, "%s: top nie maleje wzdluz drogi", tag.c_str()); CHECK(ordered, "%s: odcinek o zerowej albo ujemnej dlugosci", tag.c_str());
	CHECK(std::fabs(R.slots.back().s1 - double(t.Length())) <= 1, "%s: dlugosc drogi %d vs koniec ostatniego miejsca %.1f", tag.c_str(), t.Length(), R.slots.back().s1);
	CHECK(t.loopTo >= 0 && t.loopS > t.loopTo && t.loopS < t.Length(), "%s: petla loopTo=%.1f loopS=%.1f dlugosc %d", tag.c_str(), t.loopTo, t.loopS, t.Length());
	CHECK(t.loopTo == R.slots[1].s0 + 12 && t.loopS == R.slots[size_t(1 + M)].s0 + 12, "%s: petla nie stoi 12 m za poczatkiem odcinka 1 i jego powtorki", tag.c_str());
	// wyszukiwania na skrajnych argumentach zawsze zwracaja indeks w zakresie
	bool ok = true; for (double z : {-1e300, -1e12, -1e6, -1.0, 0.0, 1.0, 1e6, 1e12, 1e300, std::nan("")}) { const int a = R.Of(z), b = R.SecAtZ(z), c = R.SecAtS(z); ok &= a >= 0 && size_t(a) < S && b >= 0 && b < n && c >= 0 && c < n; const int d = int(&R.Along(z) - R.slots.data()); ok &= d >= 0 && size_t(d) < S; } CHECK(ok, "%s: Of/Along/SecAtZ/SecAtS poza zakresem dla skrajnych argumentow", tag.c_str());
	bool at = true; for (size_t i = 0; i < S; i++) { const double mid2 = (R.slots[i].s0 + R.slots[i].s1) / 2; at &= size_t(&R.Along(mid2) - R.slots.data()) == i; at &= size_t(&R.Along(R.slots[i].s0) - R.slots.data()) == i; at &= R.Of(R.slots[i].top - 1e-6) >= int(i); } CHECK(at, "%s: Along(s) nie wraca do tego samego miejsca", tag.c_str());
	return n;
}
void HitInvariants(const Route& R, const std::vector<uint8_t>& in, const std::vector<uint8_t>& out, const std::string& tag) {
	std::vector<Rec> A, B; CHECK(ReadHit(in, A), "%s: wejscie .hit nie parsuje", tag.c_str()); CHECK(ReadHit(out, B), "%s: wynik Route::Hit nie parsuje sie do konca (urwany albo smieci)", tag.c_str()); if (A.empty() || B.empty()) return;
	const int n = int(R.joints.size()); const double CH = 40; std::map<std::string, std::pair<size_t, int>> spec{{"solids", {11, 3}}, {"solids2", {14, 3}}, {"small", {21, 2}}, {"pieces", {45, 1}}, {"posts", {18, 1}}, {"stands", {4, 0}}}; std::map<std::string, bool> chunked{{"pieces", true}, {"posts", true}, {"stands", true}};
	std::map<std::string, const Rec*> inN, outN; for (const Rec& r : A) inN[r.n] = &r; for (const Rec& r : B) outN[r.n] = &r; bool finite = true;
	for (const auto& [name, w] : spec) {
		const auto it = inN.find(name); if (it == inN.end()) continue; const auto ot = outN.find(name); CHECK(ot != outN.end(), "%s: brak rekordu %s w wyniku", tag.c_str(), name.c_str()); if (ot == outN.end()) continue;
		const std::vector<double> v = Doubles(in, *it->second), o = Doubles(out, *ot->second); CHECK(o.size() % w.first == 0, "%s %s: %zu liczb nie dzieli sie na wiersze po %zu", tag.c_str(), name.c_str(), o.size(), w.first);
		std::vector<size_t> per(size_t(n), 0); for (size_t i = 0; i + w.first <= v.size(); i += w.first) { const double c = v[i + size_t(w.second)]; const int sec = chunked.count(name) ? R.SecAtS(c * CH + 1) : R.SecAtZ(c); per[size_t(sec)]++; } size_t want = 0; for (const auto& q : R.slots) want += per[size_t(q.sec)];
		CHECK(o.size() / w.first == want, "%s %s: wierszy %zu, oczekiwano %zu (suma po miejscach drogi)", tag.c_str(), name.c_str(), o.size() / w.first, want); for (double d : o) finite &= std::isfinite(d);
	}
	CHECK(finite, "%s: w wyniku sa NaN/inf", tag.c_str());
	// bryly zderzen: odwolania do tablicy hull musza lezec w jej granicach
	const auto h = outN.find("hull"), s2 = outN.find("solids2"); if (h != outN.end() && s2 != outN.end()) { const auto hull = Doubles(out, *h->second), v = Doubles(out, *s2->second); const double N = double(hull.size() / 2); size_t bad = 0, refs = 0; for (size_t i = 0; i + 14 <= v.size(); i += 14) if (v[i + 13] > 0) { refs++; if (!(v[i + 12] >= 0 && v[i + 12] + v[i + 13] <= N)) bad++; } CHECK(bad == 0, "%s: %zu wierszy solids2 odwoluje sie poza tablice hull (%zu odwolan, hull %.0f par)", tag.c_str(), bad, refs, N); }
	// siatki g/<id>/...: numery po kolei, indeks miejsca @k w zakresie, zgodna liczba grup
	std::map<int, int> ids; size_t infos = 0; bool atOk = true, nameOk = true; for (const Rec& r : B) if (!r.n.compare(0, 2, "g/")) { const size_t a = r.n.find('/', 2); if (a == std::string::npos) { nameOk = false; continue; } ids[std::atoi(r.n.substr(2, a - 2).c_str())]++; if (!r.n.compare(a + 1, 5, "info/")) { infos++; const size_t at = r.n.find('@'); if (at == std::string::npos) { atOk = false; continue; } const long k = std::atol(r.n.c_str() + at + 1); atOk &= k >= 0 && size_t(k) < R.slots.size(); } }
	CHECK(nameOk && atOk, "%s: nazwa siatki bez numeru albo indeks miejsca @k poza [0,%zu)", tag.c_str(), R.slots.size()); int expect = 0; { std::set<int> seen; for (const Rec& r : A) if (!r.n.compare(0, 2, "g/")) { const size_t a = r.n.find('/', 2); const int id = std::atoi(r.n.substr(2, a - 2).c_str()); if (r.n.compare(a + 1, 5, "info/") || !seen.insert(id).second) continue; const size_t b = r.n.find('/', a + 6); const int chunk = std::atoi(r.n.substr(a + 6, b - a - 6).c_str()); const int sec = R.SecAtS(chunk * CH + 1); for (const auto& q : R.slots) expect += q.sec == sec; } }
	bool dense = !ids.empty(); int want = 0; for (const auto& [id, c] : ids) dense &= id == want++; CHECK(dense, "%s: numery siatek nie ida od 0 bez dziur", tag.c_str()); CHECK(int(ids.size()) == expect && infos == size_t(expect), "%s: siatek %zu (info %zu), oczekiwano %d", tag.c_str(), ids.size(), infos, expect);
	std::printf("  %s: Route::Hit %.1f MB -> %.1f MB, siatek %zu, rekordow %zu\n", tag.c_str(), double(in.size()) / 1048576, double(out.size()) / 1048576, ids.size(), B.size());
}
void TestD(bool heavy) {
	std::printf("[d] Endless: deterministyczne laczenia i zakresy indeksow\n");
	const char* maps[] = {"endless", "endless_alpine", "endless_canyon", "endless_frost", "endless_mud", "endless_neon", "endless_storm"}; bool any = false;
	for (const char* id : maps) {
		const std::string f = std::string("Content/Drift/") + id + ".odc"; const auto raw = Bytes(f); if (raw.empty()) { std::printf("  %s: BRAK %s (pominieto)\n", id, f.c_str()); continue; } any = true; const double t0 = Now();
		const auto* d = reinterpret_cast<const uint8_t*>(raw.data()); std::set<std::string> orders; int n = 0;
		for (uint32_t seed : {1u, 2u, 5u, 7919u, 0u, 0xffffffffu, 0x80000000u, 0x7fffffffu, 123456789u}) {
			const auto a = Route::Make(id, d, raw.size(), seed), b = Route::Make(id, d, raw.size(), seed); CHECK(a && b, "%s seed %u: Make zwrocilo nullptr", id, seed); if (!a || !b) continue;
			CHECK(a->Order() == b->Order() && SameSlots(*a, *b) && Digest(*a) == Digest(*b), "%s seed %u: dwa wywolania daja rozne drogi", id, seed); CHECK(a->seed == seed, "seed zapamietany %u != %u", a->seed, seed);
			n = RouteInvariants(*a, std::string(id) + " seed " + std::to_string(seed), 16); orders.insert(a->Order());
		}
		CHECK(orders.size() == 9, "%s: tylko %zu roznych kolejnosci dla 9 ziaren", id, orders.size());
		// parametr most: granice
		for (int most : {-5, 0, 1, 4, 5, 6, 10, 16, n - 3, n - 2, n - 1, n, 1000}) { const auto r = Route::Make(id, d, raw.size(), 5, most); if (!r) { CHECK(most > 4 || (n - 2) <= 4, "%s most=%d: nullptr", id, most); continue; } RouteInvariants(*r, std::string(id) + " most " + std::to_string(most), most); }
		{ const auto s = Route::Make(id, d, raw.size(), 5, 100000); CHECK(s != nullptr, "%s: most=100000 -> nullptr", id); }
		CHECK(Route::Make(id, d, 10, 5) == nullptr && Route::Make(id, d, 0, 5) == nullptr, "%s: ucieta paczka powinna dac nullptr", id); { std::vector<uint8_t> half(d, d + raw.size() / 2); const auto h = Route::Make(id, half.data(), half.size(), 5); (void)h; /* ucieta w polowie paczka nie moze sie wysypac; wynik dowolny */ }
		const auto A = Route::Make(id, d, raw.size(), 5), B = Route::Make(id, d, raw.size(), 5); const uint64_t dg = Digest(*A);
		if (heavy || !std::strcmp(id, "endless")) {
			const auto hit = Bytes(std::string("Content/Drift/") + id + ".hit"); if (!hit.empty()) { const auto* hp = reinterpret_cast<const uint8_t*>(hit.data()); const std::vector<uint8_t> o1 = A->Hit(hp, hit.size()), o2 = B->Hit(hp, hit.size()); CHECK(!o1.empty() && o1 == o2, "%s: Route::Hit nie jest deterministyczny (%zu vs %zu bajtow)", id, o1.size(), o2.size()); HitInvariants(*A, std::vector<uint8_t>(hp, hp + hit.size()), o1, id); std::printf("  %s: hash drogi %016llx, hash hit %016llx\n", id, (unsigned long long)dg, (unsigned long long)Fnv(o1.data(), o1.size())); const auto C = Route::Make(id, d, raw.size(), 7); const std::vector<uint8_t> o3 = C->Hit(hp, hit.size()); CHECK(o3 != o1, "%s: rozne ziarna daja ten sam .hit", id); HitInvariants(*C, std::vector<uint8_t>(hp, hp + hit.size()), o3, std::string(id) + " seed 7"); CHECK(A->Hit(hp, 3).empty(), "%s: Hit na urwanych danych nie jest pusty", id); const std::vector<uint8_t> cut = A->Hit(hp, hit.size() / 3); std::vector<Rec> L; CHECK(cut.empty() || ReadHit(cut, L), "%s: Hit na 1/3 danych daje uszkodzony strumien", id); }
			else std::printf("  %s: brak .hit, pominieto Route::Hit\n", id);
		}
		std::printf("  %s: %d odcinkow banku, droga %d m, petla %.0f->%.0f, %.1f s\n", id, n, A->track->Length(), A->track->loopS, A->track->loopTo, Now() - t0);
		std::printf("DIGEST %s %016llx\n", id, (unsigned long long)dg);
	}
	CHECK(any, "nie znaleziono zadnego pliku .odc: uruchom z folderu projektu");
}
}

// ---------- f: rywale hamuja po swojej mecie w pelnym swiecie ----------
void TestF() {
	std::printf("[f] rywale w pelnym swiecie po mecie gracza\n");
	const std::string id = "akiyama"; const Track T(TrackOf(id)); World W(T); Run r(T, &W, CarOf("s13x"), Tune{}, 1, 1, T.def.mu); Scenery Q(W, r.sim); Q.real = true; if (!Q.LoadFile("Content/Drift/" + id + ".hit")) { std::printf("  brak Content/Drift/%s.hit: pominieto\n", id.c_str()); return; }
	r.sim.Real(); r.auto_ = r.hurt = true; r.mode = Mode::Race; r.Restart(); std::vector<std::unique_ptr<Rival>> L; std::vector<Simulation*> all{&r.sim}; const int N = 3; for (int i = 0; i < N; i++) { L.push_back(std::make_unique<Rival>(i, N, T, T.def.mu, 0, "s13x", 1, 3, 0.4 /* wolniejsi od gracza: dojada po nim */, 0.4)); L.back()->Enter(W, Q, r.sim); all.push_back(&L.back()->sim); Q.others.push_back(&L.back()->sim.car); }
	std::vector<double> vAt(size_t(N), -1), v10(size_t(N), -1); std::vector<uint64_t> at(size_t(N), 0); uint64_t steps = 0; bool done = false; const double t0 = Now();
	for (int frame = 0; frame < 60 * 900; frame++) {
		for (int k = 0; k < 4; k++) { r.Step(); steps++; Duel(r, L, all); }
		if (r.finished && !r.done) { r.done = true; done = true; } r.fresh.clear(); for (auto& v : L) { v->fresh.clear(); v->sim.tears.clear(); } Q.Update(1 / 60.0); Q.events.clear(); Q.bumps.clear(); Q.jolts.clear();
		bool every = true; for (size_t i = 0; i < size_t(N); i++) { Rival& v = *L[i]; if (v.time >= 0 && !at[i]) { at[i] = steps; vAt[i] = v.sim.car.speed; } if (at[i] && v10[i] < 0 && steps >= at[i] + 240 * 10) v10[i] = v.sim.car.speed; every &= v10[i] >= 0; } if (every && r.finished) break;
	}
	std::printf("  gracz: meta %s, czas %.2f s, s=%.0f z %.0f, powroty %d, mocne uderzenia %d, predkosc %.1f; %.1f s\n", r.finished ? "tak" : "NIE", r.time, r.sim.s, T.finishS, r.returns, r.crashes, r.sim.car.speed, Now() - t0); CHECK(r.finished, "gracz nie dojechal");
	int after = 0; for (size_t i = 0; i < size_t(N); i++) { Rival& v = *L[i]; std::printf("  rywal %zu: czas %.3f s%s, predkosc na mecie %.1f m/s, po 10 s %.1f m/s, powroty %d\n", i, v.time, v.time > r.time ? " (po graczu)" : "", vAt[i], v10[i], v.returns); if (v.time > r.time) { after++; CHECK(v10[i] >= 0 && v10[i] < vAt[i] * 0.5, "rywal %zu po finiszu gracza nie hamuje: %.1f -> %.1f m/s", i, vAt[i], v10[i]); } }
	CHECK(after > 0, "zaden rywal nie dojechal po graczu: nic nie sprawdzono");
}

int main(int n, char** a) {
	std::set<std::string> want; for (int i = 1; i < n; i++) want.insert(a[i]); const auto on = [&](const char* k) { return want.empty() || want.count(k); }; const double t0 = Now();
	if (on("g")) TestG(); if (on("b")) TestB(); if (on("c")) TestC(); if (on("e")) TestE(); if (on("a")) TestA(); if (on("d")) TestD(want.count("d") > 0); if (on("f")) TestF();
	std::printf("\n%s: %d sprawdzen OK, %d bledow, %.1f s\n", gFail ? "BLEDY" : "OK", gPass, gFail, Now() - t0); return gFail ? 1 : 0;
}
