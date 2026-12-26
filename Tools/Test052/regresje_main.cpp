// Regresje poprawek po przegladzie (miedzyczasy w kroku 240 Hz, punktacja po podbiciach): Tools\Test052\regresje.cmd
//   regresje.exe [s|p|r]   s: punkty kontrolne (Run::Checkpoints), p: premia przy podbiciach i przerwaniach driftu, r: powtorzenia i kolejnosc w klatce
// Kompilowane z kodem DriftCore; `private` jest otwierane tylko po to, zeby odczytac multF/groundBreak/gapT bez zmiany kodu gry.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#define private public
#include "Drift/Drive.h"
#include "Drift/Route.h"
#undef private
using namespace drift;

static int gFail = 0, gPass = 0;
#define CHECK(cond, ...) do { if (cond) { gPass++; } else { gFail++; std::printf("  FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

namespace {
struct Ctx {
	std::unique_ptr<Track> T; std::unique_ptr<World> W; std::unique_ptr<Run> r; double thr[4] = {}, len = 0;
	explicit Ctx(Mode m, bool world, bool bot, const char* id = "akiyama") {
		T = std::make_unique<Track>(TrackOf(id)); if (world) W = std::make_unique<World>(*T); r = std::make_unique<Run>(*T, W.get(), CarOf("s13x"), Tune{}, 1, 1, T->def.mu); if (world) r->sim.Real(); r->auto_ = bot; r->mode = m; r->Restart();
		len = T->finishS - T->startS; for (int k = 0; k < 4; k++) thr[k] = T->startS + len * (k + 1) / 5;
	}
	size_t N() const { return r->Splits().size(); }
	void Steps(int n) { for (int i = 0; i < n; i++) r->Step(); }
};
}

// ---------- s: punkty kontrolne w rdzeniu ----------
static void TestS() {
	std::printf("[s] punkty kontrolne i miedzyczasy zapisywane w kroku 240 Hz\n");
	{ Ctx c(Mode::Race, false, true); std::printf("  akiyama: start %.1f m, meta %.1f m, progi %.1f %.1f %.1f %.1f\n", c.T->startS, c.T->finishS, c.thr[0], c.thr[1], c.thr[2], c.thr[3]); CHECK(c.len > 1000, "dlugosc trasy %.1f", c.len); }
	// niezalezne przeliczenie: pierwszy krok, po ktorym s > prog, na drodze i bez powrotu
	std::vector<double> ref; uint64_t finishStep = 0;
	for (int fps : {240, 120, 60, 30}) {
		Ctx c(Mode::Race, false, true); const int per = 240 / fps; size_t next = 0; std::vector<double> mine; std::vector<int> announced; int sounds = 0, frames = 0, aligned = 0; uint64_t step = 0, endStep = 0; bool done = false;
		while (step < 240ull * 400 && !done) {
			const size_t before = c.N(); std::vector<std::pair<size_t, uint64_t>> pushedAt;
			for (int k = 0; k < per; k++) { c.r->Step(); step++; if (next < 4 && c.r->sim.s > c.thr[next] && !c.r->sim.off && !c.r->back.On()) { mine.push_back(c.r->RaceTime()); next++; pushedAt.push_back({next, step}); } if (c.r->finished && !endStep) endStep = step; }
			frames++; if (c.N() > before) { announced.push_back(int(c.N()) - 1); sounds++; for (auto& p : pushedAt) aligned += p.second % uint64_t(per) == 0; }  // jak ADriftCar::Tick: jedno ShowCheckpoint z ostatnim indeksem
			if (c.r->finished) { c.r->done = true; if (step > endStep + 480) done = true; }
		}
		const auto& sp = c.r->Splits(); char b[200]; std::snprintf(b, sizeof b, "  %3d FPS: %zu punkty, czasy", fps, sp.size()); std::string line = b; for (double v : sp) { std::snprintf(b, sizeof b, " %.4f", v); line += b; } std::printf("%s, ogloszen %zu (dzwiekow %d), pushniec nie na granicy klatki: %d\n", line.c_str(), announced.size(), sounds, int(sp.size()) - aligned);
		CHECK(sp.size() == 4 && c.r->finished, "oczekiwano 4 punktow i mety, jest %zu, meta %d", sp.size(), int(c.r->finished));
		CHECK(sp.size() == mine.size(), "niezalezny licznik: %zu vs %zu", mine.size(), sp.size()); for (size_t i = 0; i < sp.size() && i < mine.size(); i++) CHECK(sp[i] == mine[i], "punkt %zu: Run %.9f vs niezalezne %.9f", i, sp[i], mine[i]);
		for (size_t i = 0; i < sp.size(); i++) { const double q = sp[i] / kDt; CHECK(std::fabs(q - std::round(q)) < 1e-6, "czas punktu %zu = %.9f nie jest wielokrotnoscia kroku", i, sp[i]); CHECK(i == 0 || sp[i] > sp[i - 1], "czasy nie rosna scisle w %zu", i); CHECK(sp[i] < c.r->time + 1e-9, "punkt %zu po mecie", i); }
		CHECK(announced == std::vector<int>({0, 1, 2, 3}), "ogloszenia w kolejnosci 0,1,2,3 (po jednym), jest %zu", announced.size()); CHECK(sounds == 4, "dzwiekow %d, oczekiwano 4 (jeden na punkt)", sounds);
		if (ref.empty()) ref = sp; else CHECK(sp == ref, "miedzyczasy zaleza od FPS (%d)", fps);
	}
	{ Ctx c(Mode::Free, false, true); c.Steps(240 * 60); CHECK(c.N() == 0, "tryb jazdy dowolnej zapisuje punkty: %zu", c.N()); c.r->sim.Place(c.thr[3] + 5, 20); c.Steps(10); CHECK(c.N() == 0, "Free po przeniesieniu za punkty: %zu", c.N()); }
	{ // Endless: droga ulozona z odcinkow nie ma mety, wiec punktow tez nie ma
		const auto R = Route::File("endless", "Content/Drift/endless.odc", 5); if (!R) { std::printf("  brak endless.odc: pominieto\n"); return; } Track& t = *R->track; Run r(t, nullptr, CarOf("s13x"), Tune{}, 1, 1, t.def.mu); r.auto_ = true; r.mode = Mode::Endless; r.Restart(); for (int i = 0; i < 240 * 90; i++) r.Step(); r.sim.Place(t.startS + 3000, 20); for (int i = 0; i < 100; i++) r.Step();
		std::printf("  endless: finishS=%.1f, hops %d, s=%.0f, punkty %zu\n", t.finishS, r.hops, r.sim.s, r.Splits().size()); CHECK(r.Splits().empty(), "Endless zapisuje punkty: %zu", r.Splits().size());
	}
}

// ---------- r: przeniesienia, powrot, wylot, reset, okrazenie, kilka punktow w jednym kroku ----------
static void TestR() {
	std::printf("[r] respawn/off, reset/okrazenie, kilka punktow w jednym kroku\n");
	{ // kilka progow w jednym kroku: wszystkie z tym samym czasem tego kroku, w kolejnosci
		Ctx c(Mode::Race, true, true); c.r->sim.Place(c.thr[2] + 5, 0); c.Steps(1); CHECK(c.N() == 3, "po jednym kroku za 3. progiem: %zu punktow", c.N()); const auto& sp = c.r->Splits(); if (c.N() == 3) CHECK(sp[0] == sp[1] && sp[1] == sp[2] && sp[2] == c.r->RaceTime() && sp[0] == kDt, "czasy %.6f %.6f %.6f, zegar %.6f", sp[0], sp[1], sp[2], c.r->RaceTime());
		const size_t before = c.N(); c.Steps(5); CHECK(c.N() == before, "kolejne kroki dodaja punkty bez przekroczenia progu: %zu", c.N());
		// w klatce z kilkoma punktami UE ogloszi tylko ostatni (ShowCheckpoint(size-1)): tu notujemy, ze pozostale nie dostaja delty ani dzwieku
		std::printf("  jedna klatka z %zu punktami: UE ogłasza tylko indeks %zu (Tick: ShowCheckpoint(size-1, back))\n", before, before - 1);
		c.r->sim.Place(c.thr[3] + 5, 0); c.Steps(1); CHECK(c.N() == 4 && c.r->Splits()[3] > sp[2], "czwarty punkt: %zu, czasy %.4f -> %.4f", c.N(), c.r->Splits()[2], c.r->Splits().back());
		c.Steps(2000); CHECK(c.N() == 4, "wiecej niz 4 punkty: %zu", c.N());
		// reset: wszystko od zera; ten sam scenariusz po Restart daje to samo co swiezy przejazd
		c.r->Restart(); CHECK(c.N() == 0 && c.r->time == 0 && c.r->RaceTime() == 0, "Restart nie czysci punktow: %zu", c.N()); c.r->sim.Place(c.thr[1] + 5, 0); c.Steps(1); CHECK(c.N() == 2 && c.r->Splits()[0] == kDt, "po Restart: %zu punkty, pierwszy %.6f", c.N(), c.N() ? c.r->Splits()[0] : -1.0);
		Ctx d(Mode::Race, true, true); d.r->sim.Place(d.thr[1] + 5, 0); d.Steps(1); CHECK(d.r->Splits() == c.r->Splits(), "Restart + scenariusz != swiezy przejazd");
	}
	{ // cofniecie samochodu za punkt nie dubluje i nie cofa kolejnosci
		Ctx c(Mode::Race, true, true); c.r->sim.Place(c.thr[0] + 5, 0); c.Steps(1); CHECK(c.N() == 1, "pierwszy punkt"); c.r->sim.Place(c.thr[0] - 80, 0); c.Steps(30); CHECK(c.N() == 1, "po cofnieciu za pierwszy prog: %zu", c.N()); c.r->sim.Place(c.thr[0] + 5, 0); c.Steps(30); CHECK(c.N() == 1, "ponowny przejazd pierwszego progu dubluje punkt: %zu", c.N()); c.r->sim.Place(c.thr[1] + 5, 0); c.Steps(1); CHECK(c.N() == 2, "drugi punkt: %zu", c.N());
	}
	{ // wylot z drogi (off): punkt nie powstaje, dopoki auto nie wroci na jezdnie
		Ctx c(Mode::Race, true, true); c.r->sim.Place(c.thr[0] + 10, 0); c.r->sim.off = true; c.r->sim.offS = c.r->sim.s; c.r->sim.offT = 0; int offSteps = 0, onAt = -1; for (int i = 0; i < 240; i++) { const bool was = c.r->sim.off; const size_t n = c.N(); c.Steps(1); if (c.r->sim.off) { offSteps++; CHECK(c.N() == n && c.N() == 0, "punkt zapisany w kroku %d przy sim.off", i); } else if (was && onAt < 0) onAt = i; }
		std::printf("  off: %d krokow poza droga, powrot na jezdnie w kroku %d, punkty %zu, pierwszy %.4f s\n", offSteps, onAt, c.N(), c.N() ? c.r->Splits()[0] : -1.0); CHECK(offSteps > 20 && onAt > 0, "scenariusz off nie zadzialal (off %d krokow, powrot %d)", offSteps, onAt); CHECK(c.N() == 1, "po powrocie na jezdnie brak zalegleg punktu: %zu", c.N()); if (c.N()) CHECK(c.r->Splits()[0] == double(onAt + 1) * kDt, "czas punktu %.5f != krok powrotu %d", c.r->Splits()[0], onAt + 1);
	}
	{ // powrot klawiszem R: komora ma auto zablokowane, punkty dopiero po zwolnieniu
		Ctx c(Mode::Race, true, true); c.r->sim.Place(c.thr[0] + 10, 0); c.r->Respawn(); CHECK(c.r->back.On(), "Respawn nie wlaczyl powrotu"); int freeAt = -1; for (int i = 0; i < 960; i++) { const bool on = c.r->back.On(); const size_t n = c.N(); c.Steps(1); if (on && c.r->back.On()) CHECK(c.N() == n, "punkt zapisany w trakcie powrotu, krok %d", i); if (on && !c.r->back.On() && freeAt < 0) freeAt = i; }
		std::printf("  respawn: powrot zwolniony po kroku %d (%.2f s), returns %d, punkty %zu, pierwszy %.4f s\n", freeAt, (freeAt + 1) * kDt, c.r->returns, c.N(), c.N() ? c.r->Splits()[0] : -1.0); CHECK(freeAt > 0 && c.r->returns == 1, "powrot: zwolnienie %d, returns %d", freeAt, c.r->returns); CHECK(c.N() >= 1 && c.r->Splits()[0] >= 2.0 - 1e-9, "punkt przed koncem 2 s blokady: %.4f", c.N() ? c.r->Splits()[0] : -1.0);
		const size_t n = c.N(); c.r->Respawn(); c.Steps(960); CHECK(c.N() >= n && c.N() <= 4, "drugi powrot zmienil liczbe punktow w niedozwolony sposob: %zu -> %zu", n, c.N());
	}
	{ // wlasciwosc: kazde dopisanie punktu dzieje sie tylko na jezdni i bez powrotu; czasy nie malejace; max 4 (bot z powrotami i wymuszonymi wylotami)
		Ctx c(Mode::Race, true, true); uint64_t step = 0; size_t viol = 0, pushes = 0; int forced = 0; for (; step < 240ull * 600 && !c.r->finished; step++) { const size_t n = c.N(); if (step % (240 * 40) == 240 * 20) c.r->Respawn(); if (step % (240 * 55) == 240 * 30 && !c.r->sim.off && !c.r->back.On()) { c.r->sim.off = true; c.r->sim.offS = c.r->sim.s; c.r->sim.offT = 0; forced++; } c.Steps(1); if (c.N() > n) { pushes += c.N() - n; if (c.r->sim.off || c.r->back.On()) viol++; } }
		const auto& sp = c.r->Splits(); bool mono = true; for (size_t i = 1; i < sp.size(); i++) mono &= sp[i] >= sp[i - 1]; std::printf("  bot ze wstrzyknietymi powrotami (%d) i wylotami (%d): %.0f s, meta %d, returns %d, punkty %zu, dopisan %zu\n", int(step / (240 * 40)), forced, step * kDt, int(c.r->finished), c.r->returns, sp.size(), pushes); CHECK(viol == 0, "%zu dopisan przy off/powrocie", viol); CHECK(mono && sp.size() <= 4, "czasy nie rosna albo za duzo punktow (%zu)", sp.size()); CHECK(c.r->finished ? sp.size() == 4 : true, "meta bez 4 punktow: %zu", sp.size());
	}
	{ // okrazenie w jezdzie dowolnej: Lap() nie rusza punktow, a reset po nim jest czysty
		Ctx c(Mode::Free, true, true); c.r->sim.Place(c.T->finishS - 3, 20); for (int i = 0; i < 480 && c.r->laps == 0; i++) c.Steps(1); CHECK(c.r->laps >= 1, "okrazenie nie zaliczone"); CHECK(c.N() == 0, "Lap w Free zapisal punkty: %zu", c.N()); c.r->Restart(); CHECK(c.N() == 0 && c.r->laps == 0, "Restart po okrazeniu");
	}
}

// ---------- p: premia przy podbiciach i prawdziwym przerwaniu driftu ----------
namespace {
struct Rig {
	std::unique_ptr<Track> T; std::unique_ptr<Run> r; double v = 25, maxJump = 0, lastF = 0; int jumps = 0;
	Rig() { T = std::make_unique<Track>(TrackOf("akiyama")); r = std::make_unique<Run>(*T, nullptr, CarOf("s13x"), Tune{}, 1, 1, T->def.mu); r->sim.Place(T->startS + 100, 25); r->score.Reset(r->sim.s); lastF = r->score.multF; }
	double F() const { return r->score.multF; }
	void Tick(bool air, bool slide, int wheels = 4, bool bodyOn = false) {
		Simulation& s = r->sim; Car& c = s.car; const double h = s.proj.h, b = slide ? 30 * kDeg : 0; s.s += v * kDt; s.air = air; c.body.on = bodyOn; c.body.wheels = wheels; c.speed = v; c.beta = b; c.vf = v * std::cos(b); c.vl = v * std::sin(b); c.vx = v * std::sin(h); c.vz = v * std::cos(h); c.yaw = h; c.daze = 0; s.off = false; s.hits.clear(); r->score.Update(kDt, s);
		const double d = F() - lastF; if (d > maxJump) maxJump = d; if (d > 0.3) jumps++; lastF = F();
	}
	void Run1(double sec, bool air, bool slide, int wheels = 4, bool bodyOn = false) { for (int i = 0; i < int(sec * 240 + .5); i++) Tick(air, slide, wheels, bodyOn); }
};
}
static void TestP() {
	std::printf("[p] premia: brak +0,35 przy podbiciach, jest przy prawdziwym przerwaniu driftu na ziemi\n");
	{ Rig g; g.Run1(2, false, true); CHECK(g.jumps == 0 && g.r->score.active, "start driftu dal skok mnoznika (jumps %d, maxJump %.4f)", g.jumps, g.maxJump); std::printf("  start: multF %.3f, skok maks. %.4f\n", g.F(), g.maxJump); }
	{ Rig g; g.Run1(1, false, true); const double chain0 = g.r->score.chain, m0 = g.F(); g.Run1(0.3, true, true); const double mAir = g.F(); const bool act = g.r->score.active, gb = g.r->score.groundBreak; g.Run1(1, false, true);
	  std::printf("  podbicie 0,3 s: multF %.3f -> %.3f (w locie) -> %.3f, seria %.0f -> %.0f, skok maks. %.4f\n", m0, mAir, g.F(), chain0, g.r->score.chain, g.maxJump); CHECK(mAir == m0, "mnoznik rosnie w locie: %.4f -> %.4f", m0, mAir); CHECK(!act && !gb, "po locie: active %d, groundBreak %d", int(act), int(gb)); CHECK(g.jumps == 0, "+0,35 po podbiciu (skok %.4f)", g.maxJump); CHECK(g.r->score.chain > chain0 && g.r->score.active, "seria nie wznawia sie po ladowaniu: %.0f -> %.0f", chain0, g.r->score.chain); CHECK(g.r->score.mult >= 1, "mult"); }
	{ Rig g; g.Run1(1, false, true); for (int k = 0; k < 6; k++) { g.Run1(0.2, true, true); g.Run1(0.5, false, true); } std::printf("  6 podbic po 0,2 s: multF %.3f, skok maks. %.4f, seria %.0f, total %.0f\n", g.F(), g.maxJump, g.r->score.chain, g.r->score.total); CHECK(g.jumps == 0, "seria podbic daje +0,35 (%d razy)", g.jumps); CHECK(g.F() < 1.5, "mnoznik %.3f urosl za bardzo przy 6 podbiciach", g.F()); }
	{ Rig g; g.Run1(1, false, true); g.Run1(0.3, false, true, 0, true); g.Run1(1, false, true); CHECK(g.jumps == 0, "bryla bez kol (0 kol) traktowana jak przerwanie driftu na ziemi: %d skok", g.jumps); }
	{ Rig g; g.Run1(1, false, true); const double chain0 = g.r->score.chain, tot0 = g.r->score.total; g.Run1(0.5, false, false); const bool gb = g.r->score.groundBreak; const double mid = g.r->score.chain; CHECK(gb && !g.r->score.active, "prawdziwe przerwanie: groundBreak %d, active %d", int(gb), int(g.r->score.active)); CHECK(mid == chain0 && g.r->score.total == tot0, "seria zmieniona w czasie przerwania: %.0f -> %.0f, total %.0f -> %.0f", chain0, mid, tot0, g.r->score.total);
	  g.Run1(1, false, true); std::printf("  przerwanie na ziemi 0,5 s: multF skok %.4f (oczekiwane ~0,35), jumps %d, seria %.0f -> %.0f, total %.0f\n", g.maxJump, g.jumps, chain0, g.r->score.chain, g.r->score.total); CHECK(g.jumps == 1 && g.maxJump >= 0.34 && g.maxJump < 0.37, "po przerwaniu na ziemi brak +0,35: jumps %d, maxJump %.4f", g.jumps, g.maxJump); CHECK(g.r->score.chain > chain0 && g.r->score.total == tot0 && g.r->score.active && !g.r->score.groundBreak, "seria nie utrzymana po wznowieniu: chain %.0f, total %.0f, active %d, groundBreak %d", g.r->score.chain, g.r->score.total, int(g.r->score.active), int(g.r->score.groundBreak)); }
	{ Rig g; g.Run1(1, false, true); g.Run1(0.3, false, false); g.Run1(0.3, true, true); g.Run1(1, false, true); CHECK(g.jumps == 1, "przerwanie na ziemi + pozniejszy lot: premia raz (jumps %d)", g.jumps); }
	{ Rig g; g.Run1(1, false, true); g.Run1(0.3, true, true); g.Run1(0.3, false, false); g.Run1(1, false, true); CHECK(g.jumps == 1, "lot + pozniejsze przerwanie na ziemi: premia raz (jumps %d)", g.jumps); }
	{ Rig g; g.Run1(1, false, true); g.Run1(2.6, false, false); CHECK(g.r->score.chain == 0 && g.r->score.mult == 1 && g.r->score.total > 0, "po 2,6 s bez driftu na ziemi seria nie zostala wyplacona (chain %.0f, mult %d, total %.0f)", g.r->score.chain, g.r->score.mult, g.r->score.total); const double t0 = g.r->score.total; g.Run1(1.5, false, true); CHECK(g.jumps == 0, "po wyplacie nowy drift dostaje +0,35 (%d)", g.jumps); CHECK(g.r->score.total == t0, "total ruszony przez nowy drift"); CHECK(!g.r->score.groundBreak || g.r->score.active, "flaga groundBreak zostala po wyplacie"); }
	{ Rig g; g.Run1(1, false, true); g.Run1(0.3, false, false); CHECK(g.r->score.groundBreak, "groundBreak ustawiony"); g.r->score.Fail("TEST"); CHECK(!g.r->score.groundBreak, "Fail nie czysci groundBreak"); g.Run1(1, false, true); CHECK(g.jumps == 0, "po Fail drift startuje z premia +0,35 (%d)", g.jumps); g.Run1(0.3, false, false); CHECK(g.r->score.groundBreak, "groundBreak"); g.r->score.Reset(g.r->sim.s); CHECK(!g.r->score.groundBreak, "Reset nie czysci groundBreak"); }
	{ Rig g; g.Run1(1, false, true); g.Run1(0.3, false, false); g.r->score.Bank(); CHECK(!g.r->score.groundBreak && g.r->score.chain == 0, "Bank nie czysci groundBreak"); }
	{ // premia dziala przy tym samym przerwaniu niezaleznie od tego, czy ma sie 1 czy kilka krokow przerwy (granica hold)
		for (int gap : {1, 3, 30, 119, 440}) { Rig g; g.Run1(1, false, true); const int before = g.jumps; for (int i = 0; i < gap; i++) g.Tick(false, false); g.Run1(1, false, true); std::printf("  przerwa %3d krokow na ziemi: skokow %d\n", gap, g.jumps - before); CHECK(g.jumps - before == 1, "przerwa %d krokow na ziemi: skokow %d, oczekiwano 1", gap, g.jumps - before); }
		// po 2 s przerwy (480 krokow + 0,12 s trzymania driftu) seria wygasa i jest wyplacana, a nowy drift nie dostaje premii
		{ Rig g; g.Run1(1, false, true); const int before = g.jumps; for (int i = 0; i < 480; i++) g.Tick(false, false); g.Run1(1, false, true); std::printf("  przerwa 480 krokow na ziemi: skokow %d, total %.0f\n", g.jumps - before, g.r->score.total); CHECK(g.jumps - before == 0 && g.r->score.total > 0, "po 2 s przerwy: skokow %d, total %.0f", g.jumps - before, g.r->score.total); }
	}
}

int main(int n, char** a) {
	std::set<std::string> want; for (int i = 1; i < n; i++) want.insert(a[i]); const auto on = [&](const char* k) { return want.empty() || want.count(k); };
	const auto t0 = std::chrono::steady_clock::now(); if (on("s")) TestS(); if (on("r")) TestR(); if (on("p")) TestP();
	std::printf("\n%s: %d sprawdzen OK, %d bledow, %.1f s\n", gFail ? "BLEDY" : "OK", gPass, gFail, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); return gFail ? 1 : 0;
}
