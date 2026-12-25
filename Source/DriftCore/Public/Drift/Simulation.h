// Auto na trasie: src/physics/simulation.js i hull.js. Podłoże, bariery, jazda poza drogą i stały krok 240 Hz z interpolacją.
#pragma once
#include <functional>
#include "Drift/Car.h"
#include "Drift/Breeze.h"
#include "Drift/World.h"
#include "Drift/Firm.h"
namespace drift {
struct Bite { double d = 0, nx = 0, nz = 0, px = 0, pz = 0; };
/** Zderzenie: miejsce, normalna, prędkość prostopadła i wzdłuż ściany. seen/kiss oznacza punktacja. */
struct Hit { double v = 0, vt = 0, x = 0, y = 0, z = 0, nx = 0, nz = 0; const Solid* o = nullptr; bool soft = false, seen = false, kiss = false; /** Uderzenie w inne auto: wgniecenia policzyło już zderzenie aut. */ bool car = false; /** Uderzenie dachem albo słupkiem o ziemię. */ bool roof = false; /** Miejsce i kierunek podane od razu w układzie auta (x w lewo, z w przód): przy dachowaniu sam kąt auta nie wystarcza. */ bool own = false; double px = 0, pz = 0, fx = 0, fz = 0; };
/** full: obrót bierze się z q, bo auto może leżeć na boku albo dachu; kąty są wtedy tylko przybliżeniem dla kamery i dźwięku. */
struct Pose { double x = 0, y = 0, z = 0, yaw = 0, pitch = 0, roll = 0; Quat q{}; bool full = false; };
/** Położenie między dwoma krokami fizyki, t od 0 do 1. */ DRIFTCORE_API Pose Between(const Pose& a, const Pose& b, double t);
/** Przebita bariera: obraz ma w tym miejscu pokazać wyrwę. */
struct Tear { double s, x, z, nx, nz; int side; std::string kind; };
/** Ruchome otoczenie: betonowe zapory, uginanie i pękanie bandy. Bez niego symulacja zna tylko bariery stałe. */
struct DRIFTCORE_API Roadside { virtual ~Roadside(); virtual void Heavy(double s, double x, double z, std::vector<Solid>& out) = 0; virtual void Bend(double s, double x, double z, double nx, double nz, double amt) = 0; virtual void Shove(double s, double x, double z, double nx, double nz, double d) = 0; virtual void Broke(const Tear& t) = 0; virtual void Mend() = 0; };
#ifdef DRIFT_SLAD
/** Tylko testy: ile metrów i która część kodu przesunęła auto poza zwykłym ruchem. */ inline double SLAD[8] = {};
#define SLAD_(k, d) (SLAD[k] += (d))
#else
#define SLAD_(k, d) ((void)0)
#endif
/** top: tylko części auta poniżej tej wysokości, gdy leży albo jest przechylone. */ DRIFTCORE_API void Outline(const Car& c, std::vector<P2>& out, double top = 1e9);
/** Styk dwóch obrysów: głębokość, normalna od Q do P i środek strefy styku (mid, gdy żaden róg nie jest w środku drugiego obrysu). */ DRIFTCORE_API bool HullBite(const std::vector<P2>& P, const std::vector<P2>& Q, const P2& mid, Bite& b);
DRIFTCORE_API bool BiteOf(const std::vector<P2>& P, const Solid& o, Bite& b);
/** Kałuże z tego samego szumu, którego używa materiał drogi, więc auto traci przyczepność dokładnie w tych, które widać: src/physics/ground.js. Na błotnistej drodze woda stoi w koleinach, wzór jak w Shaders/CoverMud.ush. */
class DRIFTCORE_API Puddles {
public:
	/** Tylko wersja UE: jej materiał drogi przesuwa plamy wody wygładzonym szumem. Bez tego auto rozbryzgiwałoby kałużę metr obok tej, którą widać. */ void Soften(); bool Load(const uint8_t* data, size_t size); double At(double x, double z, double s, double d, double hw) const; double wet = 0; bool mud = false; double Noise(double u, double v, int c) const { return noise.n ? Tap(noise, u, v, c) : .5; }
private:
	struct Map { int n = 0; std::vector<uint8_t> d; } noise, macro, low3, low4; static double Tap(const Map& t, double u, double v, int c);
};
class DRIFTCORE_API Simulation {
public: /** Uderzenie z zewnątrz, na przykład w auto rywala. */ void AddHit(const Hit& h);
	Simulation(const Track& path, const CarSpec& spec, const Tune& tune, int assist, double mu = 1);
	/** Ustawia auto na jezdni: od pierwszej klatki równolegle do toru, z pochyleniem drogi (poprawka 1.1.1). */
	void Place(double s, double v = 0, double d = 0); /** Tylko pełna bryła: obraca stojące auto i stawia je na terenie, także poza drogą; v: prędkość do przodu. */ void Aim(double yaw, double v = 0);
	/** Przenosi auto w inne miejsce trasy bez zatrzymania: to samo położenie względem drogi, ta sama prędkość, przechył i obroty kół. */ void Hop(double s);
	void Step(const Input& in);
	Pose Update(double dt, Input& in, const std::function<void(double)>& onStep = nullptr);
	const Track& path; Car car; World* world = nullptr; Roadside* side = nullptr; Proj proj; Env env; Pose prev, view; std::vector<Hit> hits; std::vector<Tear> tears;
	double s = 0, acc = 0, scrape = 0, time = 0, pitch = 0, rollRoad = 0, offS = 0, offT = 0, vy = 0, clearL = 9, clearR = 9; bool off = false, air = false;
	/** Wersja UE: osobne podłoże na poboczu i dalej od drogi. Bez wywołania Real() jazda poza asfaltem jest taka jak w oryginale. */
	/** Głazy, pnie i dachy, na których auto właśnie stoi. */ std::vector<const Solid*> ride;
	const Surface *verge = nullptr, *field = nullptr; void Real(); /** Auto jako bryła 3D na zawieszeniu; Real() włącza ją samo, rywalom trzeba osobno. */ void Full(); /** Ile sekund auto leży na boku albo dachu i już się nie toczy. */ double lying = 0; Pose Snap() const; /** Średnia wysokość ziemi pod kołami. */ double Floor() const { return gy; } const Puddles* puddles = nullptr; /** Lód albo twarde miejsca na miękkiej drodze. */ const Firm* firm = nullptr; /** Wiatr: bez niego auto jedzie jak w oryginale. lee: osłona 0–1, blow: prędkość wiatru przy aucie, m/s, push: przyspieszenie boczne od wiatru. */ const Breeze* breeze = nullptr; double lee = 1, blow = 0, push = 0;
private:
	int tick = 0, nearT = 0, pt = 0; double sf = 0, sl = 0, gy = 0; std::vector<P2> hull; std::vector<const Solid*> near; std::vector<Solid> heavy; double mvT = 0, mvD = 0, mvV = 0; bool moving = false; double wasX = 0, wasZ = 0, wasYaw = 0; bool was = false; double perch = -1e9;
	void Tilt(); void Under(int i, double dd, double hw, bool wet); void UpdateWheels(); void StepBody(const Input& in); void Patches(); void Skin(); void Walls(); int turn = 0; bool sampled = false; std::vector<std::pair<double, V3>> edge; std::array<Chassis::Patch, 6> base; std::array<bool, 6> rough{}; double slammed = -9, bent = 0, bentS = -99, railT = -9, railV = 0; void Leave(double vn, double px, double pz, double nx, double nz, double loss); void Drive(); void Solids(); void Concrete(double S); void Rip(int side, double lim); void StepOff(const Input& in); void Wind(); int breath = 0; double shade = 1; static bool Free(const Edge& e, double s);
};
}
