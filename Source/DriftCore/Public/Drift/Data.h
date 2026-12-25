// Dane gry. Wartości wpisuje Tools/export-data.mjs prosto z oryginału (Private/Data.gen.cpp).
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>
#include "Drift/Maths.h"
namespace drift {
using P2 = std::array<double, 2>;
/** Charakter silnika: cylindry, wysokość, chropowatość, turbo, jasność. */
struct CarSound { int cyl = 4; double base = 1, rough = 0.25, turbo = 1, bright = 1; };
struct CarSpec {
	std::string id, name; double hp, mass, price, a, b, track, cg, inertia, wheelR, wheelW, cdA; std::vector<P2> torque; double idle, redline; std::vector<double> gears; double final, engineI, rideHz, rideDamp, gripF, gripR, brake, lock; bool turbo;
	double zf, zr; std::vector<P2> hull; double hullR; /** Do salonu: podpis, opis, kolor fabryczny i paski moc, zwinność, stabilność. */ std::string tag, desc, color; double power, agile, stable; CarSound sound;
};
struct Level { std::string name; int assist; double offCaster, offDamp, stick, feel, hold, slide, rival, hurt, pay; };
struct Assist { std::string name; double caster, damp, limit, tc, tcL; bool abs; };
struct Ground { double peak, slide, verge, roll, plough, bump, heat, loose, dig; };
struct EdgeKind { double rest, fric, loss, mass, breakV; };
struct Span { double s0, s1; };
/** Zjazd pod ulicę, tylko w wersji UE (Tools/tunel.mjs): początek rampy, płaskie dno od a do b, koniec rampy, głębokość. */ struct Dip { double s0, a, b, s1, depth; double At(double s) const { const auto f = [](double u) { u = clampd(u, 0, 1); return u < 0.5 ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u); }; return depth * std::min(f((s - s0) / (a - s0)), f((s1 - s) / (s1 - b))); } };
struct House { double x, z, y, h, hx, hz, H; };
struct Theme { double hillAmp, slope, crag; bool night; std::string rail; std::vector<std::pair<std::string, double>> edges; std::string edgeTurn; double wet; bool rain; std::string cover; /** Barwy pyłu, liści i trawy (liniowe) oraz opady. */ std::array<double, 3> dust; bool leaves, snowfall; std::string trees; std::vector<std::array<double, 3>> treeCols, grassCol; double headlights; };
struct TrackDef {
	std::string id, name; int32_t seed; bool endless; double length, scale, heading, grade, gradeVar, bank, clearance, widen, rScale, mu; std::string ground;
	std::vector<std::pair<std::string, double>> motifs; Theme theme; std::vector<Span> bridges, tunnels; std::vector<House> houses; std::vector<Dip> dips; /** Tunele z oryginału, gdy droga w wersji UE schodzi pod ulicę. */ std::vector<Span> tunnels0;
};
/** Wartości suwaków i części po złożeniu (effective z src/cars/upgrades.js). */
struct Tune { double power = 1, grip = 1, handbrake = 1, diff = 0.7, lock = 1, height = 0, weight = 1, brakes = 1, aero = 1, stiff = 1, loose = 1; };
DRIFTCORE_API const std::vector<CarSpec>& Cars();
DRIFTCORE_API const std::vector<Level>& Levels();
DRIFTCORE_API const std::vector<Assist>& Assists();
DRIFTCORE_API const std::vector<TrackDef>& Tracks();
DRIFTCORE_API const Ground& GroundOf(const std::string& id);
DRIFTCORE_API const EdgeKind* EdgeOf(const std::string& id);
inline const CarSpec& CarOf(const std::string& id) { for (const CarSpec& c : Cars()) if (c.id == id) return c; return Cars()[0]; }
/** Typ mapy, z którego powstała trasa bez końca: „endless_neon” to „neon”, a „endless” to „akiyama”. */ inline std::string BaseOf(const std::string& id) { return id == "endless" ? "akiyama" : id.rfind("endless_", 0) == 0 ? id.substr(8) : id; }
inline const TrackDef& TrackOf(const std::string& id) { for (const TrackDef& t : Tracks()) if (t.id == id) return t; return Tracks()[0]; }
}
