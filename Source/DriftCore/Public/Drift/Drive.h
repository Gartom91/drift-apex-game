// Sterowanie i zasady przejazdu: keysteer.js, bot.js, comeback.js, scoring.js.
#pragma once
#include "Drift/Simulation.h"
namespace drift {
/** Progresywny skręt z klawiatury. */
struct KeySteer { double v = 0; double Update(double dir, double speed, double dt) { const double up = 4.6 - std::min(speed, 45.0) * 0.035, back = 7.5; if (dir == 0) v -= clampd(v, -back * dt, back * dt); else { const double rate = v * dir < 0 ? back + up : up; v = clampd(v + dir * rate * dt, -1, 1); } return v; } };
/** Siła wciśnięcia triggera → gaz albo hamulec. */
inline double Trigger(double v, double e) { return v < 0.04 ? 0 : std::min(1.0, std::pow((v - 0.04) / 0.94, e)); }
/** Kierowca testowy: jedzie wyłącznie przez wejścia gracza. */
class DRIFTCORE_API Bot {
public:
	Bot& operator=(const Bot& o) { lane = o.lane; pace = o.pace; drift = o.drift; input = o.input; held = o.held; hbT = o.hbT; cool = o.cool; steer = o.steer; back = o.back; dodge = o.dodge; return *this; } Bot(const Bot&) = default; explicit Bot(Simulation& s, double lane = 0, double pace = 1, bool drift = true) : sim(s), lane(lane), pace(pace), drift(drift) {}
	const Input& Update(double dt); Simulation& sim; double lane, pace; bool drift; Input input; double held = 0;
private:
	double hbT = 0, cool = 0, steer = 0, back = 0, dodge = 0;
};
/** Powrót na drogę klawiszem R: ściemnienie, przestawienie na czarnym ekranie, 2 s blokady sterów. */
class DRIFTCORE_API Comeback {
public:
	enum class Event { None, Move, Free }; double t = -1; bool moved = false;
	void Clear() { t = -1; moved = false; } bool On() const { return t >= 0; } bool Frozen() const { return On() && moved; } bool Start() { if (On()) return false; t = 0; moved = false; return true; }
	Event Update(double dt); double Black() const;
};
/** Przestawia auto na jezdnię w miejscu wypadnięcia. Kierownica wraca na wprost, a mechanicy naprawiają połowę usterek. */
DRIFTCORE_API void PutBack(Simulation& sim, KeySteer& keys, Input& in, Damage* dmg = nullptr, double d = 0);
struct Zone { double s0, s1; int side; bool hit = false; };
/** Strefy premii PERFECT DRIFT namalowane w co trzecim zakręcie (world.js, extendPlan). */ DRIFTCORE_API std::vector<Zone> ZonesOf(const Track& t);
class DRIFTCORE_API Scoring {
public:
	explicit Scoring(std::vector<Zone> z = {}) : zones(std::move(z)) { Reset(0); }
	void Reset(double s); void Update(double dt, Simulation& sim); void Bank(); void Fail(const std::string& why);
	std::vector<Zone> zones; std::function<void(const char*, const std::string&, double)> onEvent; double total = 0, chain = 0, angle = 0, best = 0, longest = 0, bestAngle = 0; int mult = 1; bool active = false; std::string lastBreak; /** Ile razy padła każda premia, na ekran wyniku. */ std::map<std::string, int> stats; double front = 0; /** Ile z 2 s zostało na podtrzymanie serii, 1..0. */ double Gap() const { return active ? 1 : std::max(0.0, 1 - gapT / 2); }
private:
	double multF = 0, gapT = 0, driftT = 0, driftD = 0, dir = 0, peak = 0, hold = 0, trans = 0, offT = 0, hiT = 0; int longN = 0; bool insane = false, spun = false, groundBreak = false; std::map<std::string, double> cool; void Clear(); void Award(const std::string& n, double pts); void AddMult(double a);
};
/** Ślady i skutki uderzeń jednego auta: wgniecenia, rozbite lampy, odpadające części oraz same rysy na lakierze. */
struct DRIFTCORE_API Wounds { explicit Wounds(const CarSpec& s, double k = 1) : dmg(s, k) {} Damage dmg; struct Scuff { double x, z, k; }; std::vector<HitResult> wrecks; std::vector<Scuff> scuffs; double scuffT = -1; /** sg: zwrot normalnej względem tego auta. */ void Wreck(const Car& c, const Hit& h, double sg, double time); void Mend(); };
enum class Mode { Attack, Time, Free, Race, Endless };
/** Jeden przejazd krok po kroku: kolejność działań z src/game/race.js. Wejście gracza albo bot, powrót na drogę, punkty i uszkodzenia. */
class DRIFTCORE_API Run {
public:
	Run(const Track& t, World* w, const CarSpec& c, const Tune& tune, int level, int assist, double mu);
	Simulation sim; KeySteer keys; Bot bot; Comeback back; Scoring score; Wounds wounds; Damage& dmg; Input in; bool auto_ = false, hurt = false; double time = 0; int returns = 0; bool finished = false;
	Mode mode = Mode::Attack; /** Po mecie auto samo hamuje, a zegar i punkty stoją. */ bool done = false; /** Trasa bez końca: trzy mocne uderzenia kończą przejazd. */ bool failed = false; /** Uderzenia ponad 5 i ponad 2,2 m/s: liczą się do końca trasy bez końca i do premii za czystą jazdę. */ int crashes = 0, bumps = 0; int laps = 0; /** Wolny pas przy powrocie na drogę, gdy na trasie są rywale. */ std::function<double(double s, double hw)> lane; void Count(double v) { crashes += v > 5; bumps += v > 2.2; } void Lap();
	/** Klawisze albo pad: kierunek -1..1, analog ważniejszy, gdy hasAnalog. */
	double dir = 0, analog = 0; bool hasAnalog = false;
	/** Stan pedałów klawiatury przed uwzględnieniem spustów pada i blokady sterowania. */
	double keyThrottle = 0, keyBrake = 0;
	/** Wspólny czas od startu, liczony także po mecie gracza. */ double RaceTime() const { return n * kDt; }
	/** Czasy zaliczonych punkt?w kontrolnych, od startu przejazdu. */
	const std::vector<double>& Splits() const { return splits; }
	void Respawn(); void Step(); void Restart(); /** Zderzenia od ostatniego odczytu; kto je pokazuje, ten czyści listę. */ std::vector<Hit> fresh;
	void Wreck(const Hit& h) { if (hurt) wounds.Wreck(sim.car, h, 1, RaceTime()); } /** Ile razy auto było naprawiane od nowa: po zmianie obraz ma pokazać auto bez śladów. */ int mends = 0;
private:
	bool wasOff = false; double wedged = 0, hopT = -1; uint64_t n = 0; void Around();
	std::vector<double> splits;
	void Checkpoints();
public: /** Trasa bez końca: ile razy auto wróciło na początek drogi, ile metrów ma już za sobą i jak ciemny jest wtedy obraz. */ int hops = 0; /* ostatni powrót bez ściemnienia: o ile przesunęło się auto z całym otoczeniem */ bool glide = false; V3 shift{}; double before = 0, from = 0; /* miejsce startu */ double Black() const { return std::max(back.Black(), hopT < 0 ? 0.0 : hopT < 0.24 ? std::min(1.0, hopT / 0.2) : clampd(1 - (hopT - 0.3) / 0.35, 0, 1)); } double Distance() const { const double k = sim.s - from; return hops ? before + k : std::max(0.0, k); }
};
}
