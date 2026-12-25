// Uszkodzenia auta: src/physics/damage.js. Nowe auto jest zawsze całe; stan zmienia wyłącznie Hit().
#pragma once
#include "Drift/Data.h"
namespace drift {
struct Dent { double x = 0, y = 0, z = 0, dx = 0, dy = 0, dz = 0, depth = 0, across = 0, up = 0, deep = 0; };
struct HitResult { bool ok = false, land = false; double e = 0; std::string face; std::vector<int> lamps; std::vector<std::string> lost; double x = 0, z = 0, nx = 0, nz = 0; Dent dent; };
DRIFTCORE_API double Severity(double v);
/** Punkt na obrysie auta w kierunku (ox, oz) od środka. */
DRIFTCORE_API P2 Skin(const CarSpec& s, double x, double z, double ox, double oz);
class DRIFTCORE_API Damage {
public:
	explicit Damage(const CarSpec& s, double k = 1) : spec(&s), k(k) { Reset(); }
	const CarSpec* spec; double k;
	double front = 0, rear = 0, left = 0, right = 0, roof = 0, cool = 0, heat = 0, pull = 0; std::array<double, 4> arm{}; std::array<int, 4> lamp{}; bool glass = false; double glassX = 0, glassK = 0; bool wing = false, mirrorL = false, mirrorR = false;
	double toe = 0, drag = 1, down = 1, rub = 0, power = 1; std::array<double, 4> grip{1, 1, 1, 1};
	void Reset(); void PatchUp(); double Worn() const; HitResult Hit(double v, double x, double z, double nx, double nz, bool thin = false); /** Dachowanie: zgnieciony dach i pęknięte szyby. */ HitResult Roof(double v, double x, double z); void Apply(); void Update(double dt, double throttle, double speed);
	/** Czy na ekranie auto ma wyglądać na nietknięte: żadnej rozbitej lampy, pękniętej szyby ani brakującej części. */
	bool Whole() const { return !glass && !lamp[0] && !lamp[1] && !lamp[2] && !lamp[3] && !wing && !mirrorL && !mirrorR; }
};
}
