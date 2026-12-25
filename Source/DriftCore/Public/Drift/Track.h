// Generator tras: src/track/path.js. Z tego samego ziarna powstaje ta sama droga.
#pragma once
#include <functional>
#include <unordered_map>
#include "Drift/Data.h"
namespace drift {
struct Proj { double s = 0, h = 0, k = 0, cx = 0, cy = 0, cz = 0, hw = 0, g = 0, lx = 0, lz = 0, bank = 0, d = 0, y = 0; };
struct Corner { int sign = 0, start = 0, end = 0, apex = 0; double angle = 0, maxK = 0; };
class DRIFTCORE_API Track {
public:
	explicit Track(const TrackDef& def);
	/** Gotowa droga: bank odcinków trasy bez końca albo droga z nich ułożona (Route.cpp). left i right: nierówność pobocza, zones: strefy premii. */ struct Zone3 { double s0, s1; int side; }; struct Data { std::vector<double> x, y, z, h, k, hw, g, left, right; std::vector<Zone3> zones; double loopS = 0, loopTo = 14; }; Track(const TrackDef& def, Data&& d); std::vector<Zone3> zones;
	const TrackDef& def; double S; std::vector<double> x, y, z, h, k, hw, g; double startS = 45, finishS = 0; std::vector<Corner> corners;
	/** O ile metrów droga leży pod ulicą; puste, gdy trasa nie ma zjazdów. */ std::vector<double> dip; double Street(int i) const { return dip.empty() ? y[i] : y[i] + dip[i]; } /** 0–1: na ile jezdnia pod budynkami jest sucha; deszcz zawiewa przy wlotach, a woda z opon sięga jeszcze kilkanaście metrów w głąb. Ten sam wzór ma dryAt w Tools/tunel.mjs. */ double Dry(double s) const { if (!dip.empty()) for (const Span& t : def.tunnels) if (s > t.s0 && s < t.s1) return smooth(t.s0 + 2, t.s0 + 24, s) * smooth(t.s1 - 2, t.s1 - 18, s); return 0; } bool Sunk(double s) const { for (const Dip& d : def.dips) if (s > d.s0 && s < d.s1) return true; return false; }
	int Length() const { return static_cast<int>(x.size()); }
	/** Dla trasy bez końca: dobudowuje drogę do podanej długości. */
	void Extend(double target); /** Cała trasa bez końca naraz, taka jak w wyeksportowanym świecie, razem z miejscem, z którego auto wraca na jej początek. */ void Whole(double len); double loopS = 0, loopTo = 14; /** Za loopS droga i otoczenie są takie same jak za loopTo, więc auto może wrócić niezauważalnie. */ bool seam = false;
	Proj Project(double px, double pz, double hint) const; Proj At(double s) const; Proj At(double s, double px, double pz) const;
	double BankOf(double k) const { return def.bank * clampd(k * 26 * S, -1, 1); }
	double Shoulder(double s, int side) const;
	std::vector<Corner> FindCorners(int from, int to) const;
	template <class F> void ForNear(double px, double pz, double r, F&& fn) const {
		const int c = static_cast<int>(std::ceil(r / 16)); const int64_t cx = static_cast<int64_t>(std::floor(px / 16)), cz = static_cast<int64_t>(std::floor(pz / 16)); const double r2 = r * r;
		for (int i = -c; i <= c; i++) for (int j = -c; j <= c; j++) { const auto it = grid.find(Key(cx + i, cz + j)); if (it == grid.end()) continue; for (int id : it->second) { const double dx = x[id] - px, dz = z[id] - pz, d2 = dx * dx + dz * dz; if (d2 <= r2) fn(id, d2); } }
	}
private:
	static int64_t Key(int64_t a, int64_t b) { return a * 73856093 + b; }
	std::vector<double> verge[2]; Rng rand; std::vector<double> rawK, rawW; std::unordered_map<int64_t, std::vector<int>> grid; int gridded = 0; double lastSign = 1; std::vector<int> log;
	void Sink(bool move); void Straight(int len, double w); void Arc(double deg, double R, double w); void Integrate(int from); void GridTo(int n); void Ungrid(int n); bool Clear(int from) const; bool TryMotif(const std::string& name, double sign, double straight); bool AddMotif(); void PopMotif();
};
}
