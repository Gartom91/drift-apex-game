#include "Drift/World.h"
#include "Drift/Route.h"
namespace drift {
static const double REACH = 116, REACH2 = REACH * REACH, UP = -0.7071067811865476; static const int RES = 72, N = RES + 3;
static int64_t key(int a, int b) { return (static_cast<int64_t>(a) << 32) ^ static_cast<uint32_t>(b); }
World::World(const Track& t) : path(t) {}
World::World(const Track& t, std::shared_ptr<const Route> r) : path(t), route(std::move(r)) {}
/** Świat widoczny na każdym łączeniu: nieskończona prosta droga o średnim spadku. */
struct World::Plain { TrackDef def; std::unique_ptr<Track> track; std::unique_ptr<World> world; std::vector<int> set; };
World::~World() = default;
void World::Seams(const std::vector<std::array<double, 2>>& at, const std::vector<double>& y) {
	for (size_t i = 0; i < at.size(); i++) seams[static_cast<int>(std::lround(-at[i][1] / TILE))] = {at[i][0], y[i], at[i][1]}; const int n = 1200; plain = std::make_unique<Plain>(); TrackDef& d = plain->def; d = path.def; d.bridges.clear(); d.tunnels.clear(); d.dips.clear(); d.houses.clear(); Track::Data q;
	for (int i = 0; i <= 2 * n; i++) { q.x.push_back(0); q.y.push_back((i - n) * d.grade); q.z.push_back(n - i); q.h.push_back(kPi); q.k.push_back(0); q.hw.push_back(5); q.g.push_back(d.grade); q.left.push_back(0); q.right.push_back(0); } plain->track = std::make_unique<Track>(d, std::move(q)); plain->world = std::make_unique<World>(*plain->track); for (int i = n - 150; i <= n + 150; i++) if (i % 3 == 0) plain->set.push_back(i);
}
Ground3 World::Terrain(double x, double z, const std::vector<int>& cand, const std::vector<const House*>& near) const {
	Ground3 o = Raw(x, z, cand, near); if (seams.empty()) return o; const auto it = seams.find(static_cast<int>(std::floor(-z / TILE + 0.5))); if (it == seams.end()) return o; const Seam& q = it->second; const double t = std::fabs(z - q.z); if (t >= 24) return o;
	const double k = smooth(24, 8, t); const Ground3 c = plain->world->Raw(x - q.x, z - q.z, plain->set, {}); o.y = mix(o.y, c.y + q.y, k); o.e = mix(o.e, c.e, k); return o;
}
void World::Cell(double x, double z, int& tx, int& tz) const { if (route) { const Route::Slot& q = route->At(z); x -= q.dx; z -= q.dz; } tx = static_cast<int>(std::floor(x / TILE)); tz = static_cast<int>(std::floor(z / TILE)); }
Ground3 World::Raw(double x, double z, const std::vector<int>& cand, const std::vector<const House*>& near) const {
	const Track& p = path; const Theme& th = p.def.theme; const int32_t seed = p.def.seed; double best = 1e9, sw = 0, sy = 0, sx = 0, sz = 0; int bi = 0;
	for (int i : cand) { const double dx = p.x[i] - x, dz = p.z[i] - z, d2 = dx * dx + dz * dz; if (d2 < best) { best = d2; bi = i; } const double c = 1 - d2 / REACH2; if (c <= 0) continue; const double w = (c * c) / ((d2 + 6) * (d2 + 6)); sw += w; sy += w * p.Street(i); sx += w * p.x[i]; sz += w * p.z[i]; }
	if (!sw) { sw = 1; sy = p.Street(bi); sx = p.x[bi]; sz = p.z[bi]; }
	for (int i = std::max(0, bi - 3), lim = std::min(p.Length() - 1, bi + 3); i <= std::min(p.Length() - 1, bi + 3); i++) { (void)lim; const double dx = p.x[i] - x, dz = p.z[i] - z, d2 = dx * dx + dz * dz; if (d2 < best) { best = d2; bi = i; } }
	const double h = p.h[bi], d = (x - p.x[bi]) * std::cos(h) - (z - p.z[bi]) * std::sin(h); const int side = d > 0 ? 1 : -1; const double dist = std::sqrt(best), lim = p.hw[bi] + p.Shoulder(bi, side), e = dist - lim, yr = p.Street(bi) - p.BankOf(p.k[bi]) * clampd(d, -lim, lim); double y = yr;
	if (e > 0) {
		y = mix(yr, sy / sw, smooth(2, 16, e)); const double mac = clampd(((x - sx / sw) + (z - sz / sw)) * UP, -45, 45), t = smooth(0.4, 20, e);
		y += t * (mac * th.slope + fbm(x / 46, z / 46, 4, seed) * th.hillAmp * smooth(1, 40, e)) + smooth(0.5, 5, e) * (th.hillAmp ? 0.35 : 0.04) * fbm(x / 5, z / 5, 3, 5);
		if (th.crag && e > 3) y += smooth(3, 14, e) * th.crag * (0.55 - std::fabs(fbm(x / 13, z / 13, 3, 77)) * 2.2);
	}
	if (e > 0.7 && th.hillAmp) { const double k = smooth(0.7, 3, e); y += k * (0.13 * noise2(x / 1.9, z / 1.9, 91) + 0.07 * noise2(x / 0.95, z / 0.95, 92)) - 0.16 * k * std::max(0.0, 1 - std::fabs(noise2(x / 9, z / 9, 93)) * 9) - 0.12 * smooth(0.8, 1.5, e) * smooth(2.6, 1.7, e); }
	y -= 0.32 * smooth(0.55, -0.35, e) + 0.05;
	if (const Span* br = InRange(p.def.bridges, bi)) { const double m = smooth(br->s0, br->s0 + 11, bi) * smooth(br->s1, br->s1 - 11, bi); y -= m * (13 + 3 * noise2(x / 6, z / 6, 3)) * (e < 0 ? 1 : 1 - 0.35 * smooth(10, 45, e)); }
	if (const Span* tn = InRange(p.def.tunnels, bi, 1)) if (e > 0.6 && !th.night) y += smooth(0.6, 4, e) * smooth(tn->s0 - 1, tn->s0 + 5, bi) * smooth(tn->s1 + 1, tn->s1 - 5, bi) * 3.4;
	for (const House* b : near) { const double dx = x - b->x, dz = z - b->z, c = std::cos(b->h), s = std::sin(b->h), u = std::fabs(dx * c - dz * s) - b->hx, w = std::fabs(dx * s + dz * c) - b->hz, k = smooth(4.5, 0.8, std::max(u, w)); if (k > 0) y = mix(y, b->y - 0.02, k); }
	if (e < 1.25 && !p.dip.empty()) y -= p.dip[bi]; // wykop: grunt przy drodze leży tak nisko jak ona, a za murem na poziomie ulicy
	return {y, e, bi, side};
}
const World::Tile& World::TileAt(int tx, int tz) { auto& T = tiles[key(tx, tz)]; if (!T) T = Build(tx, tz); return *T; }
bool World::Has(int tx, int tz) const { if (route) return route->bank->Has(tx, tz); return tiles.count(key(tx, tz)) > 0; }
void World::Put(int tx, int tz, std::unique_ptr<Tile> t) { if (route) { route->bank->Put(tx, tz, std::move(t)); return; } auto& T = tiles[key(tx, tz)]; if (!T) T = std::move(t); }
std::unique_ptr<World::Tile> World::Build(int tx, int tz) const {
	if (route) return route->bank->Build(tx, tz); auto T = std::make_unique<Tile>(); T->x0 = tx * TILE; T->z0 = tz * TILE; std::vector<int> set; path.ForNear(T->x0 + TILE / 2, T->z0 + TILE / 2, REACH + 34, [&](int i, double) { if (i % 3 == 0) set.push_back(i); }); if (set.empty()) return T;
	std::vector<const House*> near; for (const House& b : path.def.houses) if (std::fabs(b.x - T->x0 - TILE / 2) < TILE / 2 + 18 && std::fabs(b.z - T->z0 - TILE / 2) < TILE / 2 + 18) near.push_back(&b);
	T->H.resize(N * N); T->E.resize(N * N); double minE = 1e9; const double STEP = TILE / RES; for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { const Ground3 o = Terrain(T->x0 + (i - 1) * STEP, T->z0 + (j - 1) * STEP, set, near); T->H[j * N + i] = static_cast<float>(o.y); T->E[j * N + i] = static_cast<float>(o.e); minE = std::min(minE, o.e); }
	T->empty = minE > 92; return T;
}
double World::GroundAt(double x, double z) {
	if (route) { const Route::Slot& q = route->At(z); return route->bank->GroundAt(x - q.dx, z - q.dz) + q.dy; }
	const Tile& T = TileAt(static_cast<int>(std::floor(x / TILE)), static_cast<int>(std::floor(z / TILE))); double y, e; int bi = -1;
	if (!T.empty) {
		const double STEP = TILE / RES, u = clampd((x - T.x0) / STEP + 1, 0, N - 1.001), w = clampd((z - T.z0) / STEP + 1, 0, N - 1.001); const int i = static_cast<int>(u), j = static_cast<int>(w), k = j * N + i; const double f = u - i, g = w - j;
		const auto tri = [&](const std::vector<float>& a) { const double A = a[k], B = a[k + 1], C = a[k + N], D = a[k + N + 1]; return f + g < 1 ? A + (B - A) * f + (C - A) * g : D + (C - D) * (1 - f) + (B - D) * (1 - g); }; y = tri(T.H); e = tri(T.E);
		if (e < 3) { double b = 1e9; path.ForNear(x, z, 14, [&](int n, double d2) { if (d2 < b) { b = d2; bi = n; } }); }
	} else {
		std::vector<int> set; path.ForNear(x, z, REACH + 8, [&](int i, double) { if (i % 3 == 0) set.push_back(i); }); if (set.empty()) return last; std::vector<const House*> near; for (const House& b : path.def.houses) if (std::fabs(b.x - x) < 30 && std::fabs(b.z - z) < 30) near.push_back(&b);
		const Ground3 o = Terrain(x, z, set, near); y = o.y; if (o.e < 2.2) bi = o.i;
	}
	if (bi >= 0) { const Proj q = path.Project(x, z, bi); const int side = q.d > 0 ? 1 : -1; const double over = std::fabs(q.d) - q.hw - path.Shoulder(q.s, side); const bool br = over > 0 && InRange(path.def.bridges, q.s); const double w = br ? 0.3 : 1.3; if (over < w) { const double r = q.y - (br ? 0.05 : 0.3) * std::max(0.0, over / w); y = over <= 0 ? r : std::max(y, r); } }
	return last = y;
}
Edge& World::EdgeAt(double s, int side) {
	const int i = static_cast<int>(std::floor(s / 20)), kk = i * 2 + (side > 0 ? 1 : 0); const auto it = edges.find(kk); if (it != edges.end()) return it->second; Edge e; if (route) { const Edge& b = route->bank->EdgeAt(i * 20 + 1 - route->Along(i * 20 + 1).ds, side); e.t = b.t; e.dh = b.dh; e.dl = b.dl; return edges.emplace(kk, std::move(e)).first->second; } const Track& p = path; const Theme& th = p.def.theme; const int32_t seed = p.def.seed; const int a = i * 20, m = std::max(0, std::min(a + 10, p.Length() - 2));
	if (InRange(p.def.tunnels, m, 0) || p.Sunk(m)) e.t = "tunnel"; else if (InRange(p.def.bridges, m, 8)) e.t = "bridge";
	else {
		const bool grid = m < p.startS + 25 || (p.finishS && m > p.finishS - 20); const int blk = static_cast<int>(std::floor(a / 60.0)); const double roll = hash2(blk, side * 3 + 7, seed), kind = hash2(blk, side * 5 + 2, seed + 9); using L = std::vector<std::pair<std::string, double>>; const auto pick = [&](const L& T) { double q = roll; for (const auto& t : T) if ((q -= t.second) < 0) return t.first; return T.back().first; }; const bool turn = std::fabs(p.k[m]) > 1 / (40 * p.S) && p.k[m] * side < 0;
		if (th.night) e.t = grid ? "jersey" : turn && kind < 0.45 ? "tyres" : pick(L{{"none", 0.2}, {"cones", 0.12}, {"plastic", 0.17}, {"blocks", 0.17}, {"jersey", 1}});
		else {
			const Proj f = p.At(m); std::vector<int> cand; p.ForNear(f.cx, f.cz, 95, [&](int j, double) { if (j % 3 == 0) cand.push_back(j); }); double Q[2]; int n = 0; for (int u : {4, 14}) { const Proj q = p.At(std::min(a + u, p.Length() - 2)); const double d = (q.hw + 7.5) * side; Q[n++] = Terrain(q.cx + q.lx * d, q.cz + q.lz * d, cand, {}).y - q.cy; } e.dh = std::max(Q[0], Q[1]); e.dl = std::min(Q[0], Q[1]);
			const std::string rail = th.rail == "stone" ? (e.dl > -3.2 && kind < 0.62 ? "stone" : "metal") : th.rail; const bool own = !th.edges.empty();
			e.t = e.dh > (own ? 2.2 : 1.5) ? (th.rail == "bank" ? "bank" : "wall") : own ? (grid ? rail : turn && kind > 0.72 && e.dl > -2.5 ? th.edgeTurn : pick(th.edges)) : grid ? rail : turn && kind > 0.8 && e.dl > -2.5 ? "tyres" : e.dl > -1.9 ? pick(L{{"none", 0.33}, {"cones", 0.07}, {"blocks", 0.1}, {"plastic", 0.07}, {rail, 1}}) : pick(L{{"none", 0.13}, {"blocks", 0.14}, {rail, 1}});
		}
	}
	return edges.emplace(kk, std::move(e)).first->second;
}
void World::IndexSolids() { solidGrid.clear(); for (int i = 0; i < static_cast<int>(solids.size()); i++) solidGrid[key(static_cast<int>(std::floor(solids[i].x / 16)), static_cast<int>(std::floor(solids[i].z / 16)))].push_back(i); }
void World::Near(double x, double z, std::vector<const Solid*>& out) const {
	out.clear(); const int cx = static_cast<int>(std::floor(x / 16)), cz = static_cast<int>(std::floor(z / 16));
	std::vector<int> L; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const auto it = solidGrid.find(key(cx + i, cz + j)); if (it != solidGrid.end()) L.insert(L.end(), it->second.begin(), it->second.end()); } std::sort(L.begin(), L.end()); // kolejność z oryginału: przy styku z dwiema przeszkodami naraz ma znaczenie
	{ for (int n : L) { const Solid& o = solids[n]; const double R = (o.r ? o.r : hyp(o.hx, o.hz)) + 3; if (std::fabs(o.x - x) < R && std::fabs(o.z - z) < R) out.push_back(&o); } }
}
void World::Wide(double x, double z, double r, std::vector<const Solid*>& out) const {
	out.clear(); const auto c = [](double v) { return static_cast<int>(std::floor(v / 16)); }; for (int i = c(x - r); i <= c(x + r); i++) for (int j = c(z - r); j <= c(z + r); j++) if (const auto it = solidGrid.find(key(i, j)); it != solidGrid.end()) for (int n : it->second) if (hyp(solids[n].x - x, solids[n].z - z) < r) out.push_back(&solids[n]);
}
void World::Mend() { for (auto& e : edges) { e.second.dmg = 0; e.second.holes.clear(); e.second.push.clear(); } }
}
