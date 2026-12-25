// Podłoże i krawędzie drogi: wysokość terenu i rodzaje barier z src/world/world.js.
#pragma once
#include <memory>
#include <array>
#include <mutex>
#include "Drift/Track.h"
namespace drift {
struct Ground3 { double y = 0, e = 0; int i = 0, side = 1; };
struct Edge { std::string t = "metal"; double dmg = 0, dh = 0, dl = 0; std::vector<double> holes; struct Push { double s, d; }; std::vector<Push> push; };
/** Przeszkoda na mapie: okrąg (r > 0) albo prostokąt. kind: 't' drzewo, 'r' głaz, 's' pień, 'b' budynek, 'p' słup. */
struct Solid { double x = 0, z = 0, r = 0, hx = 0, hz = 0, c = 1, s = 0, top = 0; char kind = 'r'; double y = 0, H = 0; /** Cienkie drzewko: ugina się pod autem zamiast je zatrzymać; tylko w wersji UE. */ bool soft = false; mutable double lash = -9; /** Obrys wypukły z widocznej bryły zamiast okręgu i prostokąta; tylko w wersji UE. */ const std::array<double, 2>* hull = nullptr; int hullN = 0; };
class Route;
class DRIFTCORE_API World {
public:
	explicit World(const Track& t); World(const World&) = delete; World& operator=(const World&) = delete; // eksport z DLL próbowałby kopiować płytki
	/** Droga ułożona z odcinków: teren i rodzaje band liczy świat banku, a przeszkody i zniszczenia ma ta trasa własne. */ World(const Track& t, std::shared_ptr<const Route> r); ~World();
	/** Łączenia odcinków w banku: blisko nich teren przechodzi we wspólny wzór (seam w Tools/bezkonca.mjs). */ void Seams(const std::vector<std::array<double, 2>>& at, const std::vector<double>& y);
	const Track& path; std::vector<Solid> solids; std::vector<std::array<double, 2>> hulls;
	Ground3 Terrain(double x, double z, const std::vector<int>& cand, const std::vector<const House*>& near) const;
	/** Wysokość podłoża w punkcie, czytana z tej samej siatki 0,67 m, którą widać. */
	double GroundAt(double x, double z);
	Edge& EdgeAt(double s, int side);
	/** Drzewa, głazy i budynki w pobliżu. */
	void Near(double x, double z, std::vector<const Solid*>& out) const; /** Wszystkie przeszkody w promieniu r. */ void Wide(double x, double z, double r, std::vector<const Solid*>& out) const;
	/** Kwadrat terenu 48 m: wysokości i odległość od krawędzi drogi. Build nie zmienia świata, więc może działać w innym wątku; Put wstawia gotowy. */ struct Tile { bool empty = true; double x0 = 0, z0 = 0; std::vector<float> H, E; }; static constexpr double TILE = 48; /** Który kwadrat terenu leży w tym miejscu. */ void Cell(double x, double z, int& tx, int& tz) const; std::unique_ptr<Tile> Build(int tx, int tz) const; bool Has(int tx, int tz) const; void Put(int tx, int tz, std::unique_ptr<Tile> t);
	void IndexSolids(); void Mend();
	static const Span* InRange(const std::vector<Span>& l, double s, double pad = 0) { for (const Span& o : l) if (s > o.s0 - pad && s < o.s1 + pad) return &o; return nullptr; }
private:
	std::shared_ptr<const Route> route; struct Seam { double x, y, z; }; std::unordered_map<int, Seam> seams; struct Plain; std::unique_ptr<Plain> plain; Ground3 Raw(double x, double z, const std::vector<int>& cand, const std::vector<const House*>& near) const;
	const Tile& TileAt(int tx, int tz); std::unordered_map<int64_t, std::unique_ptr<Tile>> tiles; std::unordered_map<int, Edge> edges; std::unordered_map<int64_t, std::vector<int>> solidGrid; double last = 0;
};
}
