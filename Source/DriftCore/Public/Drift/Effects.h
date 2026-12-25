// Efekty jazdy: src/fx/effects.js i flames.js oraz cząstki z src/game/race.js. Tu jest sam ruch cząstek w układzie gry; rysuje je DriftApex/DriftFx.
#pragma once
#include "Drift/Damage.h"
#include "Drift/Simulation.h"
namespace drift {
struct Rgb { float r = 0, g = 0, b = 0; Rgb operator*(double k) const { return {float(r * k), float(g * k), float(b * k)}; } };
/** Ile cząstek naraz: poziomy LOW…REALISTIC z src/render/scenekit.js. */
struct FxLevel { int smoke = 1500; double rate = 110; int skids = 6000, leaves = 380, clods = 720; double dens = 1; };
/** Rury wydechu w układzie auta oraz przód i tył karoserii. */
struct FxCar { struct Pipe { double x, y, z; }; std::vector<Pipe> pipes; double zf = 2.12, zr = -2.08, tireHalf = 0.11; Rgb paint{.505f, .520f, .535f}; };
/** Kłąb dymu, kurzu albo pary. */
struct Puff { double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, life = 0, max = 1, size = 0, grow = 0, op = 0; float seed = 0, s = 0, t = 0, a = 0; Rgb c; /** Struga wody: leci po łuku i spada, a obraz rwie ją na krople. */ bool water = false; };
/** Kreska lecąca po łuku: iskra (a = 0, świeci), kamyk, odprysk, kropla. len < 0 to stała długość. */
struct Streak { double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, l = 0, m = 1, w = 0, len = 0, a = 0, grav = 9.8, floor = 0, bounce = 0.35; Rgb c; bool rel = false; };
struct Flame { double x = 0, y = 0, z = 0, l = 0, m = 0, L = 0, w = 0, dx = 0, up = 0; float s = 0; };
/** Kawałek śladu opony: cztery rogi (x, y, z), siła na początku i końcu, czas powstania. */
struct Skid { float p[12]; float i0, i1; double t; /** 0 guma, 1 zdarta ziemia, 2 woda wyniesiona z kałuży, 3 przetarty pas na mokrym asfalcie, 4 ziemia i błoto z bieżnika. */ int kind; };
struct Leaf { double x = 1e6, y = 0, z = 0, vx = 0, vy = 0, vz = 0, r = 0, s = 1, a = 0, g = 0; bool air = false, ok = false, moved = true; int kind = 0; Rgb c; };
/** Grudka ziemi albo kępka trawy z korzeniami; r = 0 to wolne miejsce. */
struct Clod { double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, r = 0, l = 0, a = 0, b = 0, wa = 0, wb = 0, g = 0, fl = 1; bool on = false, moved = false, fresh = false; Rgb c; };
class DRIFTCORE_API Effects {
public:
	Effects(World& w, const Theme& th, const FxCar& car, const FxLevel& q); Effects(const Effects&) = delete; Effects& operator=(const Effects&) = delete;
	/** Jedna klatka: emisja ze stanu kół, uszkodzeń i ruch wszystkich cząstek. ex, ey, ez: położenie kamery. */
	void Update(double dt, Simulation& sim, const Damage* dmg, double ex, double ey, double ez, bool tunnel);
	/** Koła rywala: dym, rozbryzgi, ślady. id od 1; dalekie auta są pomijane. */ void Other(int id, double dt, const Simulation& sim, const Car& player);
	/** Zderzenie z przeszkodą albo bandą; damp: 0–1 dla lekkich otarć. */ void Hit(const drift::Hit& h, const Car& c);
	/** Ułamki lakieru i lamp z miejsca uderzenia (x, y, z), out: kierunek od przeszkody. */ void Shatter(double x, double y, double z, double ox, double oz, double e, const std::vector<int>& lamps, const Car& c);
	/** Potrącony przedmiot. */ void Bump(double x, double y, double z, double vx, double vz, double speed, double mass, bool rock, double floor);
	/** Odpryski z rozbitego przedmiotu: made jak w Scenery::MadeOf, 's' to piasek z zapory; k: siła 0–1. */ void Scatter(char made, double x, double y, double z, double vx, double vz, double k, double floor);
	/** Piasek sypiący się z pękniętej zapory i woda z hydrantu, na klatkę. */ void Pour(bool water, double x, double y, double z, double dx, double dz, double k, double dt, double floor);
	/** Para ze studzienki; auto przejeżdżające obok porywa ją za sobą. */ void Vent(double x, double y, double z, double dt, const Car& c);
	/** Liście, igły albo śnieg strącone z krzewu, przez który przejechało auto; H wysokość rośliny. */ void Brush(double x, double y, double z, double H, double vx, double vz, double k);
	/** Pęknięta taśma bandy. */ void Snap(double x, double y, double z, const Car& c); /** Kurz z przebitej bariery. */ void Torn(double x, double z, bool stone, const Car& c);
	void Backfire(const Car& c); void Clear(); /** Cały świat przesunął się razem z autem (Run::shift): dym, ślady i liście zostają przy nim. x, z: nowe miejsce auta. */ void Move(const V3& d, double x, double z);
	std::vector<Puff> smoke; std::vector<Streak> streaks; std::vector<Flame> flames; std::vector<Leaf> leaves; std::vector<Clod> lumps, tufts; std::vector<Skid> skids; /** Kolejny numer śladu: ślad n leży w skids[n % skids.size()]. */ int64_t skidN = 0; int cleared = 0;
	/** Wiatr i osłona przy aucie; bez niego liście i dym zachowują się jak w oryginale. */ const Breeze* breeze = nullptr; double lee = 1;
	double time = 0, flash = 0; /** Płomień w układzie świata: początek, kierunek, wiek 0–1 i wymiary. */ struct Jet { double x, y, z, dx, dy, dz, a, L, w; float s; }; bool JetOf(const Flame& f, const Car& c, Jet& out) const;
	/** Barwa ziemi spod kół, tą samą brudzi się auto. */ Rgb SoilColour() const { return {float(soil.c[0]), float(soil.c[1]), float(soil.c[2])}; } bool OnRoad(double x, double z, double& y) const { return RoadY(x, z, y); }
private:
	World& world; Theme th; FxCar car; FxLevel q; Rng rnd; size_t si = 0, ti = 0, fi = 0, li = 0, gi = 0; double steam = 0, motes = 0; bool wet; struct Last { bool on = false, ex = false; double x = 0, y = 0, z = 0, I = 0, e[4]{}; }; /** Koła jednego auta: ślad gumy, ślad tego, co niesie bieżnik, i liczniki cząstek. */ struct Feet { Last last[4], trail[4]; double acc[4]{}, dig[4]{}, splash[4]{}; }; std::vector<Feet> feet{Feet()}; struct Soil { double c[3], r0, r1, b, rate, splat; } soil;
	double R(double s) { return (rnd() - 0.5) * 2 * s; }
	Puff& Emit(double x, double y, double z, double vx, double vy, double vz, double size, double grow, double life, double op, const Rgb& c); Streak& Fly(double x, double y, double z, double vx, double vy, double vz, double life, double w, double len, const Rgb& c, double a, double grav = 9.8, double floor = -1e9, double bounce = 0.35);
	void Mark(Last& L, double x, double y, double z, double half, double I, int kind, double step = 0.16); void Wheels(double dt, const Simulation& sim, Feet& o, double k, bool own); void Splash(double dt, const Simulation& sim, int i, Feet& o, double q); void Dig(double dt, const Simulation& sim, Feet& f, double k); void Ailing(double dt, const Simulation& sim, const Damage& d); bool RoadY(double x, double z, double& y) const; void Blow(double dt, const Car& c); void Gale(double dt, const Car& c); double gale = 0, shed = 0; std::vector<const Solid*> crowns; void Fall(double dt, double ex, double ey, double ez, std::vector<Clod>& L);
};
}
