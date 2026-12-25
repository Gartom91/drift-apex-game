#include "Drift/Route.h"
#include <cstring>
#include <fstream>
#include <iterator>
namespace drift {
static const double CH = 40; static const int REPEAT = 4; // tyle pierwszych odcinków stoi jeszcze raz na końcu, żeby przeskok na początek trafiał w to samo otoczenie
namespace { struct Rec { std::string n; uint32_t type = 0, count = 0; const uint8_t *head = nullptr, *data = nullptr, *end = nullptr; std::vector<double> F() const { std::vector<double> v(type == 8 ? count : 0); if (!v.empty()) std::memcpy(v.data(), data, v.size() * 8); return v; } }; }
static std::vector<Rec> Read(const uint8_t* data, size_t size) {
	std::vector<Rec> L; if (size < 4 || std::memcmp(data, "HIT1", 4)) return L; const uint8_t *p = data + 4, *end = data + size;
	while (p + 12 <= end) { Rec r; uint32_t h[3]; std::memcpy(h, p, 12); r.head = p; r.type = h[1]; r.count = h[2]; const size_t bytes = size_t(h[2]) * (h[1] == 8 ? 8 : h[1] == 1 ? 1 : 4); p += 12; if (p + h[0] + bytes > end) break; r.n.assign(reinterpret_cast<const char*>(p), h[0]); p += h[0]; r.data = p; p += bytes; r.end = p; L.push_back(std::move(r)); }
	return L;
}
int Route::SecAtZ(double z) const { int k = 0; while (k + 1 < static_cast<int>(joints.size()) && z < joints[k + 1].z) k++; return k; }
int Route::SecAtS(double s) const { int k = 0; while (k + 1 < static_cast<int>(joints.size()) && s >= joints[k + 1].s) k++; return k; }
int Route::Of(double z) const { int a = 0, b = static_cast<int>(slots.size()) - 1; while (a < b) { const int m = (a + b + 1) / 2; if (z < slots[m].top) a = m; else b = m - 1; } return a; }
const Route::Slot& Route::Along(double s) const { int a = 0, b = static_cast<int>(slots.size()) - 1; while (a < b) { const int m = (a + b + 1) / 2; if (s >= slots[m].s0) a = m; else b = m - 1; } return slots[a]; }
std::string Route::Order() const { std::string o; for (const Slot& q : slots) o += (o.empty() ? "" : " ") + std::to_string(q.sec); return o; }
std::shared_ptr<Route> Route::File(const std::string& id, const std::string& file, uint32_t seed, int most) { std::ifstream in(file, std::ios::binary); if (!in) return nullptr; const std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); return Make(id, reinterpret_cast<const uint8_t*>(b.data()), b.size(), seed, most); }
std::shared_ptr<Route> Route::Make(const std::string& id, const uint8_t* data, size_t size, uint32_t seed, int most) {
	std::map<std::string, std::vector<double>> D; for (const Rec& r : Read(data, size)) D[r.n] = r.F(); const auto& J = D["joints"]; const size_t N = D["x"].size(); if (J.size() < 16 || N < 100) return nullptr; for (const char* k : {"y", "z", "h", "k", "hw", "g", "left", "right"}) if (D[k].size() != N) return nullptr;
	std::shared_ptr<Route> R(new Route()); R->seed = seed; for (size_t i = 0; i + 3 < J.size(); i += 4) R->joints.push_back({J[i], J[i + 1], J[i + 2], J[i + 3]}); const int n = static_cast<int>(R->joints.size()); const auto& Q = R->joints;
	// bank: jego droga, mosty, tunele i domy
	TrackDef& B = R->bankDef; B = TrackOf(id); B.endless = true; B.heading = kPi; const auto spans = [&](const char* k) { std::vector<Span> o; const auto& v = D[k]; for (size_t i = 0; i + 1 < v.size(); i += 2) o.push_back({v[i], v[i + 1]}); return o; }; B.bridges = spans("bridges"); B.tunnels = spans("tunnels"); B.dips.clear(); B.tunnels0.clear(); { const auto& v = D["dips"]; for (size_t i = 0; i + 4 < v.size(); i += 5) B.dips.push_back({v[i], v[i + 1], v[i + 2], v[i + 3], v[i + 4]}); } B.houses.clear(); { const auto& v = D["houses"]; for (size_t i = 0; i + 6 < v.size(); i += 7) B.houses.push_back({v[i], v[i + 1], v[i + 2], v[i + 3], v[i + 4], v[i + 5], v[i + 6]}); }
	Track::Data T; T.x = D["x"]; T.y = D["y"]; T.z = D["z"]; T.h = D["h"]; T.k = D["k"]; T.hw = D["hw"]; T.g = D["g"]; T.left = D["left"]; T.right = D["right"]; { const auto& v = D["zones"]; for (size_t i = 0; i + 2 < v.size(); i += 3) T.zones.push_back({v[i], v[i + 1], static_cast<int>(v[i + 2])}); } const Track::Data A = T; R->bankTrack = std::make_unique<Track>(B, std::move(T)); R->bank = std::make_unique<World>(*R->bankTrack); { std::vector<P2> at; std::vector<double> y; for (int i = 1; i < n; i++) { at.push_back({Q[i].x, Q[i].z}); y.push_back(Q[i].y); } R->bank->Seams(at, y); }
	// kolejność: odcinek startowy, wylosowane, powtórka początku i odcinek końcowy, którego auto nigdy nie dogoni
	std::vector<int> pool, order{0}; for (int i = 1; i < n - 1; i++) pool.push_back(i); Rng rnd(static_cast<int32_t>(seed * 2654435761u + 12345u)); for (int i = static_cast<int>(pool.size()) - 1; i > 0; i--) std::swap(pool[i], pool[std::min(i, static_cast<int>(rnd() * (i + 1)))]); if (most > REPEAT && static_cast<int>(pool.size()) > most) pool.resize(most); const int M = static_cast<int>(pool.size()); if (M <= REPEAT) return nullptr; order.insert(order.end(), pool.begin(), pool.end()); order.insert(order.end(), pool.begin(), pool.begin() + REPEAT); order.push_back(n - 1);
	Track::Data O; TrackDef& C = R->def; C = B; C.bridges.clear(); C.tunnels.clear(); C.dips.clear(); C.houses.clear(); double s = 0, x = 0, y = 0, z = 0;
	for (const int k : order) {
		const double e = k + 1 < n ? Q[k + 1].s : static_cast<double>(N); Slot q; q.sec = k; q.s0 = s; q.s1 = s + e - Q[k].s; q.ds = s - Q[k].s; q.dx = x - Q[k].x; q.dy = y - Q[k].y; q.dz = z - Q[k].z; q.top = z; q.end = k + 1 < n ? Q[k + 1].z + q.dz : -1e9; const size_t a = static_cast<size_t>(Q[k].s), b = static_cast<size_t>(e);
		const auto put = [&](std::vector<double>& to, const std::vector<double>& from, double d) { for (size_t i = a; i < b; i++) to.push_back(from[i] + d); }; put(O.x, A.x, q.dx); put(O.y, A.y, q.dy); put(O.z, A.z, q.dz); put(O.h, A.h, 0); put(O.k, A.k, 0); put(O.hw, A.hw, 0); put(O.g, A.g, 0); put(O.left, A.left, 0); put(O.right, A.right, 0);
		const auto in = [&](double v) { return v >= Q[k].s && v < e; }; for (const Span& v : B.bridges) if (in(v.s0)) C.bridges.push_back({v.s0 + q.ds, v.s1 + q.ds}); for (const Span& v : B.tunnels) if (in(v.s0)) C.tunnels.push_back({v.s0 + q.ds, v.s1 + q.ds}); for (const Dip& v : B.dips) if (in(v.s0)) C.dips.push_back({v.s0 + q.ds, v.a + q.ds, v.b + q.ds, v.s1 + q.ds, v.depth}); for (const auto& v : A.zones) if (in(v.s0)) O.zones.push_back({v.s0 + q.ds, v.s1 + q.ds, v.side});
		for (House v : B.houses) if (v.z <= Q[k].z && (k + 1 >= n || v.z > Q[k + 1].z)) { v.x += q.dx; v.y += q.dy; v.z += q.dz; C.houses.push_back(v); }
		R->slots.push_back(q); s = q.s1; if (k + 1 < n) { x += Q[k + 1].x - Q[k].x; y += Q[k + 1].y - Q[k].y; z += Q[k + 1].z - Q[k].z; }
	}
	// powrót: z miejsca tuż za początkiem powtórki w to samo miejsce za pierwszym razem
	O.loopTo = R->slots[1].s0 + 12; O.loopS = R->slots[1 + M].s0 + 12; R->track = std::make_unique<Track>(C, std::move(O)); return R;
}
std::vector<uint8_t> Route::Hit(const uint8_t* data, size_t size) const {
	const std::vector<Rec> L = Read(data, size); std::vector<uint8_t> out; if (L.empty()) return out; out.reserve(size); const auto raw = [&](const void* p, size_t n) { const auto* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); }; raw("HIT1", 4);
	const auto rec = [&](const std::string& n, uint32_t type, uint32_t count, const void* p) { const uint32_t h[3] = {static_cast<uint32_t>(n.size()), type, count}; raw(h, 12); raw(n.data(), n.size()); raw(p, size_t(count) * (type == 8 ? 8 : type == 1 ? 1 : 4)); }; const auto put = [&](const std::string& n, const std::vector<double>& v) { rec(n, 8, static_cast<uint32_t>(v.size()), v.data()); };
	const size_t K = joints.size(); std::vector<double> hull; for (const Rec& r : L) if (r.n == "hull") hull = r.F(); std::vector<double> hulls;
	/** Dzieli tablicę wierszy na odcinki, a potem układa je według kolejności drogi. */
	const auto deal = [&](const Rec& r, size_t w, auto&& sec, auto&& move) { const std::vector<double> v = r.F(); std::vector<std::vector<size_t>> by(K); for (size_t i = 0; i + w <= v.size(); i += w) by[static_cast<size_t>(sec(&v[i]))].push_back(i); std::vector<double> o; for (const Slot& q : slots) for (const size_t i : by[static_cast<size_t>(q.sec)]) { const size_t a = o.size(); o.insert(o.end(), v.begin() + static_cast<std::ptrdiff_t>(i), v.begin() + static_cast<std::ptrdiff_t>(i + w)); move(&o[a], q); } put(r.n, o); };
	const auto byZ = [&](size_t c) { return [this, c](const double* a) { return SecAtZ(a[c]); }; }; const auto byChunk = [&](size_t c) { return [this, c](const double* a) { return SecAtS(a[c] * CH + 1); }; }; const auto turn = [](double* m, const Slot& q) { m[12] += q.dx; m[13] += q.dy; m[14] += q.dz; };
	struct Mesh { int chunk; std::string tail; std::map<std::string, const Rec*> part; }; std::map<int, Mesh> G;
	for (const Rec& r : L) {
		if (r.n == "solids") deal(r, 11, byZ(3), [](double* a, const Slot& q) { a[1] += q.dx; a[2] += q.dy; a[3] += q.dz; a[9] += q.dy; });
		else if (r.n == "solids2") deal(r, 14, byZ(3), [&](double* a, const Slot& q) { a[1] += q.dx; a[2] += q.dy; a[3] += q.dz; a[9] += q.dy; if (a[13] > 0) { const size_t f = static_cast<size_t>(a[12]) * 2, c = static_cast<size_t>(a[13]) * 2; a[12] = static_cast<double>(hulls.size() / 2); for (size_t i = f; i + 1 < f + c + 1 && i + 1 < hull.size(); i += 2) { hulls.push_back(hull[i] + q.dx); hulls.push_back(hull[i + 1] + q.dz); } } });
		else if (r.n == "pieces") deal(r, 45, byChunk(1), [&](double* a, const Slot& q) { a[1] += q.ds / CH; turn(a + 4, q); a[20] += q.dx; a[21] += q.dy; a[22] += q.dz; a[32] += q.dy; a[33] += q.dy; });
		else if (r.n == "small") deal(r, 21, byZ(2), [&](double* a, const Slot& q) { a[1] += q.dx; a[2] += q.dz; turn(a + 5, q); });
		else if (r.n == "posts") deal(r, 18, byChunk(1), [&](double* a, const Slot& q) { a[1] += q.ds / CH; turn(a + 2, q); });
		else if (r.n == "stands") deal(r, 4, byChunk(0), [](double* a, const Slot& q) { a[0] += q.ds / CH; a[1] += q.dx; a[2] += q.dz; a[3] += q.ds; });
		else if (r.n == "hull") continue;
		else if (!r.n.compare(0, 2, "g/")) { const size_t a = r.n.find('/', 2); const int id = std::stoi(r.n.substr(2, a - 2)); const std::string what = r.n.substr(a + 1); if (!what.compare(0, 5, "info/")) { const size_t b = what.find('/', 5); G[id].chunk = std::stoi(what.substr(5, b - 5)); G[id].tail = what.substr(b); G[id].part["info"] = &r; } else G[id].part[what] = &r; }
		else raw(r.head, static_cast<size_t>(r.end - r.head));
	}
	put("hull", hulls); int id = 0; std::vector<float> P;
	for (size_t i = 0; i < slots.size(); i++) { const Slot& q = slots[i]; for (const auto& [old, g] : G) { if (SecAtS(g.chunk * CH + 1) != q.sec) continue; const std::string h = "g/" + std::to_string(id++) + "/"; for (const auto& [n, r] : g.part) if (n == "info") { std::string t = g.tail; const size_t c = t.rfind('/'); t.insert(c, "@" + std::to_string(i)); rec(h + "info/" + std::to_string(g.chunk + static_cast<int>(q.ds / CH)) + t, r->type, r->count, r->data); } for (const auto& [n, r] : g.part) if (n == "pos") { P.resize(r->count); std::memcpy(P.data(), r->data, P.size() * 4); for (size_t c = 0; c + 2 < P.size(); c += 3) { P[c] = static_cast<float>(P[c] + q.dx); P[c + 1] = static_cast<float>(P[c + 1] + q.dy); P[c + 2] = static_cast<float>(P[c + 2] + q.dz); } rec(h + n, r->type, r->count, P.data()); } else if (n != "info") rec(h + n, r->type, r->count, r->data); } }
	return out;
}
}
