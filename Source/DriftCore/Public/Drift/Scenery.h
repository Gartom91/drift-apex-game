// Wszystko przy drodze, co reaguje na auto: przeszkody, ruchome przedmioty, betonowe zapory i metalowa banda.
// Przeniesione z src/world/world.js (blockers, knock, release, heavy, shove, bend, tear), support.js, railbreak.js, src/fx/debris.js i trample.js (Sway).
#pragma once
#include <memory>
#include "Drift/Simulation.h"
namespace drift {
/** Macierz 4 na 4 kolumnami, tak jak w three.js. */
using M4 = std::array<float, 16>;
/** Siatka trzymana w pamięci, żeby dało się ją odkształcić: odcinek bandy albo znaków. */
struct Rail { int chunk = 0; bool sign = false, touched = false, dirty = false, cut = false; std::string name, mat; std::vector<float> pos, nor, uv, pos0, nor0; std::vector<uint8_t> col; std::vector<uint32_t> idx, idx0; };
/** Kawałek wyrwany z siatki, środek w początku układu. */
struct Shred { std::vector<float> pos, nor, uv; std::vector<uint8_t> col; std::string mat; };
/** Przedmiot przy drodze: pudełko w świecie i rzut na ziemię (f). mesh: numer w names. */
struct Piece { int mesh = 0, chunk = 0, twin = -1; bool fixed = false, gone = false, busy = false; double mass = 1.5, twinDy = 0; M4 m{}, m0{}; V3 p, h; Quat q; double ax = 0, az = 0, y0 = 0, y1 = 0, r = 0, fx = 0, fz = 0, fhx = 0, fhz = 0, fR = 0; float col[3] = {1, 1, 1}; bool pushed = false; V3 push; };
struct Pebble { int mesh = 0; double x = 0, z = 0, r = 0, mass = 1; M4 m{}; bool gone = false; };
struct Post { int mesh = 0, chunk = 0, order = 0; M4 m{}, m0{}; };
struct Stand { int chunk = 0; double x = 0, z = 0, s = 0; bool down = false; };
enum class Shape { Mesh, Shred, Shard, Part };
/** Bryła sztywna: potrącony przedmiot, kamień, odprysk albo część auta. */
struct DRIFTCORE_API Body {
	Shape shape = Shape::Mesh; int id = 0, mesh = -1; /** Skąd wyjęta: 'p' przedmiot, 'k' kamyk, i jego numer. */ char from = 0; int src = -1; std::string part; std::shared_ptr<Shred> shred; V3 scale{1, 1, 1}, mid; float col[3] = {1, 1, 1}; V3 x, v, w, h; Quat q; double R = 0, mass = 1, I = 1, still = 0; bool rest = false, rock = false, on = false;
	/** Wersja UE (Dynamics.cpp): hull 0 pudełko, 1 do 3 walec wzdłuż x, y, z; J bezwładność na kilogram; under: pod którym autem leży; leak: ile jeszcze sypie się z niej piasku. */
	int hull = 0, hitMesh = -1, overMesh = -1, under = 0, heap = -1; double hitV = 0, mu = 0.6, e = 0.15, leak = 0, pressT = 0, quiet = 0, hot = 0, hard = 0, s0 = -1; V3 J{1, 1, 1}; bool set = false, dead = false, ghost = false, tried = false;
	bool ready = false; double x0 = 0, y0 = 0, z0 = 0, gx = 0, gz = 0, ex = 0, ey = 0, ez = 0, nx = 0, nz = 0; bool hasNear = false; std::vector<int> near;
	/** Macierz obrazu: siatka przesunięta tak, żeby jej środek leżał w środku bryły. */
	M4 Matrix() const;
};
/** Metalowa taśma pęka na łączeniu, a jej końce rozchylają się jak brama. */
class RailBreak;
/** Potrącone drzewo ugina się i wraca, słup drga krótko. */
struct DRIFTCORE_API Swing { double x, z, y, H, dx, dz, A, t, w, d, s; char kind; /** Wychylenie czubka: ułamek wysokości w osiach x i z. */ void At(double& ox, double& oz) const; };
class DRIFTCORE_API Scenery : public Roadside {
public:
	Scenery(World& world, Simulation& sim); virtual ~Scenery(); Scenery(const Scenery&) = delete; Scenery& operator=(const Scenery&) = delete;
	/** Wczytuje dane z Tools/hit.mjs; przeszkody trafiają do World::solids. */
	/** Przedmiot, którego nie ma w pliku: w wersji UE powalone pnie, przez które w oryginale auto przenika. */ void Extra(const std::string& name, const V3& lo, const V3& hi, double mass, int shape, const M4& m);
	bool Load(const uint8_t* data, size_t size); bool LoadFile(const std::string& file);
	virtual void Heavy(double s, double x, double z, std::vector<Solid>& out) override; virtual void Bend(double s, double x, double z, double nx, double nz, double amt) override; virtual void Shove(double s, double x, double z, double nx, double nz, double d) override; virtual void Broke(const Tear& t) override;
	/** Raz na klatkę, po krokach fizyki. */
	/** Rywal na tym samym otoczeniu: jego uderzenia wyginają i przebijają te same bandy, przesuwają te same zapory i potrącają te same przedmioty. */ void Join(Simulation& guest);
	void Update(double dt); void Struck(const Hit& h); virtual void Mend() override;
	Body& Add(Shape shape, const V3& at, const V3& v, const V3& half, double spin, double mass); double Random() { return rnd(); }
	/** kit: elementy, na które rozpada się przedmiot; hit i over: odmiany po uderzeniu i po przejechaniu; sand: 1 w środku piasek, 2 woda. */ struct Name { std::string n; V3 lo, hi; struct Elem { int mesh; double mass; int shape; }; std::vector<Elem> kit; double hard = 0, mass = 0, hitV = 0; int shape = 0, soft = 0, sand = 0, hit = -1, over = -1; }; std::vector<Name> names; std::vector<Piece> pieces; std::vector<Pebble> pebbles; std::vector<Post> posts; std::vector<Stand> stands; std::vector<std::unique_ptr<Rail>> rails; std::vector<std::unique_ptr<Body>> bodies; std::vector<Swing> swings;
	/** Zmiany od ostatniego odczytu; obraz je czyta i czyści. what: 'p' przedmiot, 'k' kamyk, 's' słupek. */
	struct Change { char what; int i; }; std::vector<Change> changes; bool restored = false;
	/** Uderzenia w ruchome bryły i pęknięcia bandy, do dźwięku, wstrząsu i wgniotów. */
	struct Bump { V3 x, v, h; double speed, mass; bool rock; int mesh = -1; }; std::vector<Bump> bumps; struct Snap { double s; int side; }; std::vector<Snap> snaps;
	World& world; Simulation& sim; int broken = 0, knocked = 0; /** Do porównań z oryginałem: przedmioty znikają, ale nie stają się bryłami. */ bool noBodies = false;
	/** Włącza zachowanie z wersji UE; bez tego wszystko liczy się jak w oryginale. */ bool real = false; std::vector<Car*> others;
	/** Co się stało z przedmiotem: 'b' rozpadł się na części, 'd' wgniótł się lub pękł, 'o' wpadł pod auto lub koło, 'r' potrącił go rywal. */ struct Event { char kind; V3 x, v; int mesh; double speed; /** Przy 'r': który rywal (od 1) i masa przedmiotu. */ int car = 0; double mass = 0; }; /** Uderzenie przedmiotu w auto w postaci, z której liczą się wgniecenia; to samo dla gracza i rywali. */ static Hit Blow(const V3& at, double speed, double mass, const Car& c); std::vector<Event> events; /** Koło najechało na coś leżącego. */ struct Jolt { int wheel; double h; int car; }; std::vector<Jolt> jolts;
	/** Z czego jest przedmiot: 'w' drewno, 'p' plastik, 'm' blacha, 'c' karton i folia, 'h' słoma, 'n' śnieg, 'r' guma, 'b' kamień i beton. */ static char MadeOf(const std::string& name);
	/** Wyrwany hydrant: woda bije z tego miejsca jeszcze przez t sekund. */ struct Jet { V3 x; double t; }; std::vector<Jet> jets;
private:
	friend class RailBreak; Rng rnd{77}; int serial = 0; std::vector<std::vector<int>> chunkPieces, chunkPosts, chunkRails; std::vector<P2> mid; std::unordered_map<int64_t, std::vector<int>> pebbleGrid; std::vector<std::unique_ptr<RailBreak>> breaks;
	struct Slide { int i; M4 from; double dx, dz, yaw, t, T; }; std::vector<Slide> slides; std::vector<P2> outline;
	void Refresh(Piece& p); std::vector<int> Around(double x, double z, double r) const; bool Held(const Piece& p, int self, const std::vector<int>& list, const std::vector<char>& out) const; void Release(const std::vector<int>& hit, const V3* v); Body& Loose(int mesh, const M4& m, const float* col, double mass, bool rock, const V3* v); void Knock(double dt, const Simulation& who); struct Escort; std::vector<std::unique_ptr<Escort>> escorts; const Simulation* who = nullptr;
	struct Torn { std::shared_ptr<Shred> g; V3 at, half; double yaw; }; std::vector<Torn> Cut(double s, double x, double z, double nx, double nz, double H);
	struct Box; bool Touch(Body& a, const Box& b); void Contact(Body& a, const Box& b, const V3& P, double pen); void Hit_(Body& o); void Wake(Body& o); void Span(Body& o, double sn, double cs) const; void Meet(); void Bodies(double dt); std::vector<std::pair<int, V3>> out; V3 N;
	int heapMesh = -1; size_t Most() const; void Adopt(Body& b, int mesh); void Stock(Body& b); void Burst(size_t at); void Spill(Body& b, double dt); void Live(double dt); void Slice(double H, double ahead, std::vector<Car*>& cars);
};
}
