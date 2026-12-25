#include "Drift/Scenery.h"
#include <cstring>
#include <fstream>
#include <set>
namespace drift {
static const double CH = 40, GAP = 0.07;
static int chunkOf(double s) { return static_cast<int>(std::floor(s / CH)); }
static int64_t cell(double x, double z) { return static_cast<int64_t>(std::floor(x / 48)) * 73856093 + static_cast<int64_t>(std::floor(z / 48)); }
// ── macierze ──
static void split(const M4& m, V3& p, Quat& q, V3& s) { // Matrix4.decompose
	s = {V3{m[0], m[1], m[2]}.Len(), V3{m[4], m[5], m[6]}.Len(), V3{m[8], m[9], m[10]}.Len()}; if (V3{m[0], m[1], m[2]}.Cross({m[4], m[5], m[6]}).Dot({m[8], m[9], m[10]}) < 0) s.x = -s.x; p = {m[12], m[13], m[14]};
	const double a = m[0] / s.x, b = m[1] / s.x, c = m[2] / s.x, d = m[4] / s.y, e = m[5] / s.y, f = m[6] / s.y, g = m[8] / s.z, h = m[9] / s.z, i = m[10] / s.z, t = a + e + i;
	if (t > 0) { const double k = 0.5 / std::sqrt(t + 1); q = {(f - h) * k, (g - c) * k, (b - d) * k, 0.25 / k}; } else if (a > e && a > i) { const double k = 2 * std::sqrt(1 + a - e - i); q = {0.25 * k, (d + b) / k, (g + c) / k, (f - h) / k}; } else if (e > i) { const double k = 2 * std::sqrt(1 + e - a - i); q = {(d + b) / k, 0.25 * k, (h + f) / k, (g - c) / k}; } else { const double k = 2 * std::sqrt(1 + i - a - e); q = {(g + c) / k, (h + f) / k, 0.25 * k, (b - d) / k}; }
}
static M4 join(const V3& p, const Quat& q, const V3& s) { const V3 X = q.Turn({s.x, 0, 0}), Y = q.Turn({0, s.y, 0}), Z = q.Turn({0, 0, s.z}); const auto f = [](double v) { return static_cast<float>(v); }; return {f(X.x), f(X.y), f(X.z), 0, f(Y.x), f(Y.y), f(Y.z), 0, f(Z.x), f(Z.y), f(Z.z), 0, f(p.x), f(p.y), f(p.z), 1}; }
M4 Body::Matrix() const { return join(x - q.Turn(mid), q, scale); }
void Swing::At(double& ox, double& oz) const { const double e = std::exp(-d * t), a = A * e * std::sin(w * t), c = A * 0.22 * e * std::sin(w * 1.31 * t + 0.6) - A * 0.22 * e * 0.56, k = std::pow(H / 6, 1.65) / std::max(1.0, H); ox = (dx * a - dz * c) * k; oz = (dz * a + dx * c) * k; }
// ── pęknięcie bandy (railbreak.js) ──
class RailBreak {
public:
	static constexpr double STEP = 0.5; // co ile metrów taśma ma wiersz wierzchołków
	struct V { Rail* o; int i; double off, h, no, ny, nt, j; };
	struct Row { double s, x, y, z, ox, oz, tx, tz, u; std::vector<V> v; double nx = 0, nz = 0, X = 0, Z = 0, dx = 0, dz = 0, fall = 0, tw = 0, press = 0; };
	struct End { double g; bool back; double L, th = 0, v = 0, to, tw; std::map<double, Row> rows; std::vector<Row*> list; };
	struct Pole { int i; double u, k = 0; M4 m; double x, y, z, lean, yaw; bool flat = false; };
	Scenery& w; int side; double t = 0, T, dir, a; bool split = false, snap = false, tight = false, near = false; End r[2]; std::vector<Pole> poles; std::vector<Rail*> meshes; std::vector<P2> hull;
	/** Czyje auto wyrwało kawałek; puste: gracza. */ const Car* by = nullptr;
	RailBreak(Scenery& W, double s, int sd, double angle, double dr, double speed) : w(W), side(sd), dir(dr), a(angle) {
		T = clampd(jsRound(s / 4) * 4, std::ceil((s - 1.4) / STEP) * STEP, std::floor((s + 1.4) / STEP) * STEP); const double f = smooth(8, 32, speed), q = std::fabs(angle);
		// koniec za autem układa się wzdłuż jego boku, koniec przed autem zostaje zawinięty do przodu
		for (int i = 0; i < 2; i++) { const double g = i ? 1 : -1; const bool back = g == -dir; r[i].g = g; r[i].back = back; r[i].L = back ? mix(5.5, 8, f) : mix(4, 6, f); r[i].to = back ? clampd(q * 1.15 + 0.22, 0.5, 1.15) : mix(1.35, 2.25, f); r[i].tw = back ? 0.75 : 1.5; } Collect();
	}
	void Collect() {
		const Track& P = w.world.path; const double Lm = std::max(r[0].L, r[1].L); const int c0 = chunkOf(T);
		for (int ci = c0 - 1; ci <= c0 + 1; ci++) { if (ci < 0 || ci >= static_cast<int>(w.chunkRails.size())) continue;
			for (int n : w.chunkPosts[ci]) { const Post& o = w.posts[n]; const M4& m = o.m; const Proj q = P.Project(m[12], m[14], T); const double u = q.s - T; if (q.d * side < 0 || std::fabs(u) > Lm || !m[5] || hyp(m[12] - q.cx, m[14] - q.cz) > 14) continue; const int id = o.order * 16, Ti = static_cast<int>(T); poles.push_back({n, u, 0, m, m[12], m[13], m[14], std::fabs(u) < 1.7 ? 1.42 + 0.12 * hash2(id, Ti, 3) : 1.05 * std::exp(-((std::fabs(u) - 1.7) * (std::fabs(u) - 1.7)) / 5), (hash2(id, Ti, 9) - 0.5) * 0.5}); }
			for (int n : w.chunkRails[ci]) {
				Rail& o = *w.rails[n]; if (o.sign || o.mat != "metal") continue; bool used = false;
				for (int i = 0, N = static_cast<int>(o.uv.size() / 2); i < N; i++) {
					const double s = o.uv[i * 2], u = s - T; if (s < 2 || std::fabs(u) > Lm + 0.01) continue; End& E = u <= 0.01 ? r[0] : r[1]; if (std::fabs(u) > E.L) continue; auto it = E.rows.find(s); Row R;
					if (it == E.rows.end()) { const Proj q = P.At(s); const double lim = q.hw + P.Shoulder(s, side); R.s = s; R.x = q.cx + q.lx * lim * side; R.z = q.cz + q.lz * lim * side; R.y = q.cy - q.bank * lim * side; R.ox = q.lx * side; R.oz = q.lz * side; R.tx = std::sin(q.h) * E.g; R.tz = std::cos(q.h) * E.g; R.u = std::fabs(u); } // t: od pęknięcia ku zawiasowi
					Row& K = it == E.rows.end() ? R : it->second; const double dx = o.pos0[i * 3] - K.x, dz = o.pos0[i * 3 + 2] - K.z, off = dx * K.ox + dz * K.oz; if (std::fabs(off) > 1.2) continue; Row& Q = it == E.rows.end() ? (E.rows[s] = R) : K;
					const double nx = o.nor0[i * 3], nz = o.nor0[i * 3 + 2]; Q.v.push_back({&o, i * 3, off, o.pos0[i * 3 + 1] - Q.y, nx * Q.ox + nz * Q.oz, o.nor0[i * 3 + 1], nx * Q.tx + nz * Q.tz, hash2(static_cast<int>(jsRound(o.uv[i * 2 + 1] * 50)), static_cast<int>(T), static_cast<int>(E.g + 3))}); used = true;
				}
				if (used) { meshes.push_back(&o); o.touched = true; }
			} }
		r[1].rows.erase(T); for (End& E : r) { for (auto& q : E.rows) E.list.push_back(&q.second); std::sort(E.list.begin(), E.list.end(), [](const Row* A, const Row* B) { return A->u > B->u; }); } // od zawiasu do pęknięcia
	}
	void Gap() {
		const Track& P = w.world.path; for (Rail* o : meshes) {
			const auto in = [&](uint32_t k) { const double s = o->uv[k * 2]; if (s < T - 0.01 || s > T + STEP + 0.01) return false; const Proj q = P.At(s); return ((o->pos0[k * 3] - q.cx) * q.lx + (o->pos0[k * 3 + 2] - q.cz) * q.lz) * side > 0; };
			auto& I = o->idx; for (size_t k = 0; k + 2 < I.size(); k += 3) if (I[k] != I[k + 1] && in(I[k]) && in(I[k + 1]) && in(I[k + 2])) I[k] = I[k + 1] = I[k + 2] = 0; o->cut = o->dirty = true; }
	}
	/** Dwa pęknięcia blisko siebie dzielą się taśmą w połowie drogi, każde rusza tylko swoją częścią. */
	void Share(RailBreak& o) { const double A = T, B = o.T; for (End& E : r) std::erase_if(E.list, [&](Row* R) { return std::fabs(R->s - A) > std::fabs(R->s - B); }); for (End& E : o.r) std::erase_if(E.list, [&](Row* R) { return std::fabs(R->s - B) > std::fabs(R->s - A) - 0.01; }); }
	/** Jak daleko za linię bariery wjechało auto w miejscu pęknięcia. */
	double Depth(const Car& c) const { const Proj q = w.world.path.At(T); const double lim = q.hw + w.world.path.Shoulder(T, side), sn = std::sin(c.yaw), cs = std::cos(c.yaw); double m = -1; for (double f : {2.1, -1.9}) for (double l : {0.88, -0.88}) m = std::max(m, ((c.x + sn * f + cs * l - q.cx) * q.lx + (c.z + cs * f - sn * l - q.cz) * q.lz) * side - lim); return m; }
	bool Update(double dt, const Car& c) {
		t += dt; const double p = Depth(c); const Proj f0 = w.world.path.At(T); near = hyp(c.x - f0.cx, c.z - f0.cz) < f0.hw + 16; if (near) Outline(c, hull); if (!split && (p > 0.8 || tight || t > 0.35)) { split = true; Gap(); snap = true; }
		const int N = std::max(1, static_cast<int>(std::ceil(dt / 0.006))); const double h = dt / N;
		for (End& E : r) { if (!split) { const double th = clampd(p, 0, 0.9) / (E.L * 0.36); E.v = (th - E.th) / std::max(dt, 0.004); E.th = std::max(E.th, th); continue; } const double W = E.back ? 9 : 13; for (int k = 0; k < N; k++) { E.v += (W * W * (E.to - E.th) - 0.75 * W * E.v) * h; E.th += E.v * h; } }
		Pose(); for (Pole& q : poles) { const bool nr = std::fabs(q.u) < 1.7; const double go = split ? 1 : clampd(p / 0.9, 0, 1) * 0.45; Bite b; Solid o; o.x = q.x; o.z = q.z; o.r = 0.12; if (near && !q.flat && split && BiteOf(hull, o, b)) { q.flat = true; q.lean = std::max(q.lean, 1.5); } q.k += ((q.flat ? 1 : go) - q.k) * std::min(1.0, dt * (nr || q.flat ? 16 : 8)); Lean(q); }
		for (Rail* o : meshes) o->dirty = true; return t < 2.2 || near; // póki auto jest w pobliżu, taśma dalej ustępuje mu z drogi
	}
	void Pose() {
		const double open = split ? smooth(0, 0.5, t) : 0;
		for (End& E : r) {
			bool first = true; double X = 0, Z = 0, lx = 0, lz = 0, ldx = 0, ldz = 0;
			for (Row* q : E.list) { Row& R = *q; const double e = std::max(0.0, 1 - R.u / E.L), f = E.th * std::pow(e, E.back ? 1.25 : 1.7), c = std::cos(f), s = std::sin(f), dx = -R.tx * c + R.ox * s, dz = -R.tz * c + R.oz * s; // kąt odgięcia rośnie ku pęknięciu
				R.nx = R.ox * c + R.tx * s; R.nz = R.oz * c + R.tz * s; if (first) { X = R.x; Z = R.z; first = false; } else { const double d = hyp(R.x - lx, R.z - lz); X += (dx + ldx) * 0.5 * d; Z += (dz + ldz) * 0.5 * d; } lx = R.x; lz = R.z; ldx = dx; ldz = dz; R.X = X; R.Z = Z; R.dx = dx; R.dz = dz; R.fall = open * std::pow(e, 0.8); R.tw = open * E.tw * std::pow(e, 1.4); }
			Solid o; Bite b; const auto hit = [&](const Row& R, double rad) { o.x = R.X; o.z = R.Z; o.r = rad; return BiteOf(hull, o, b); };
			// póki taśma trzyma, układa się na karoserii, a nie w niej
			if (near && !split) for (Row* R : E.list) { double q = 0; for (int i = 0; i < 3; i++) { if (!hit(*R, 0.12)) break; const double k = b.d / std::max(0.35, -(b.nx * R->ox + b.nz * R->oz)); R->X += R->ox * k; R->Z += R->oz * k; q += k; } if (q > 0.9) tight = true; }
			// auto najeżdża na rozerwaną taśmę: przygniata ją do ziemi razem z kawałkiem po obu stronach, a ona już tak zostaje
			if (near && split) for (Row* R : E.list) { if (!hit(*R, 0.5)) continue; for (Row* Q : E.list) { const double k = smooth(3.2, 1.1, hyp(Q->X - R->X, Q->Z - R->Z)); if (k > Q->press) Q->press = k; } }
			for (Row* q : E.list) { Row& R = *q;
				const double k = R.press, g = R.fall > 0.02 || k ? w.world.GroundAt(R.X, R.Z) : R.y, tw = mix(R.tw, kPi / 2, k), ct = std::cos(tw), st = std::sin(tw), yb = mix(mix(R.y, std::min(g, R.y + 0.4) - 0.28, R.fall), g - 0.54, k); const bool end = R.u < STEP + 0.01;
				for (const V& v : R.v) { const double y0 = v.h - 0.6, off = v.off * ct + y0 * st, y = y0 * ct - v.off * st, jag = split && end ? (v.j - 0.55) * 0.75 : 0, no = v.no * ct + v.ny * st; float *P = &v.o->pos[v.i], *n = &v.o->nor[v.i]; P[0] = static_cast<float>(R.X + R.nx * off + R.dx * jag); P[1] = static_cast<float>(std::max(yb + 0.6 + y, R.fall > 0.3 || k > 0.3 ? g + 0.03 : -1e9)); P[2] = static_cast<float>(R.Z + R.nz * off + R.dz * jag); n[0] = static_cast<float>(R.nx * no - R.dx * v.nt); n[1] = static_cast<float>(v.ny * ct - v.no * st); n[2] = static_cast<float>(R.nz * no - R.dz * v.nt); }
			}
		}
	}
	/** Słupek obraca się wokół punktu tuż pod ziemią, w kierunku jazdy auta. */
	void Lean(const Pole& q) {
		const Proj f = w.world.path.At(T); const double A = a + q.yaw, tx = std::sin(f.h) * dir, tz = std::cos(f.h) * dir, c = std::cos(A), s = std::fabs(std::sin(A)), dx = tx * c + f.lx * side * s, dz = tz * c + f.lz * side * s, l = hyp(dx, dz), L = l ? l : 1; const Quat Q = Quat::Axis({dz / L, 0, -dx / L}, q.lean * q.k); const V3 O{q.x, q.y - 0.12, q.z};
		M4 m = q.m; for (int j = 0; j < 4; j++) { V3 v{q.m[j * 4], q.m[j * 4 + 1], q.m[j * 4 + 2]}; v = j == 3 ? Q.Turn(v - O) + O : Q.Turn(v); m[j * 4] = static_cast<float>(v.x); m[j * 4 + 1] = static_cast<float>(v.y); m[j * 4 + 2] = static_cast<float>(v.z); } w.posts[q.i].m = m; w.changes.push_back({'s', q.i});
	}
};
// ── wczytanie i porządek ──
Hit Scenery::Blow(const V3& at, double speed, double mass, const Car& c) { const double dx = c.x - at.x, dz = c.z - at.z; double l = std::sqrt(dx * dx + dz * dz); if (l == 0) l = 1; Hit h; h.v = speed * std::min(1.0, mass / (mass + 260)); h.x = at.x + dx * 0.3; h.z = at.z + dz * 0.3; h.y = at.y; h.nx = dx / l; h.nz = dz / l; return h; }
struct Scenery::Escort : Roadside {
	Scenery& Q; Simulation& S; Escort(Scenery& Q, Simulation& S) : Q(Q), S(S) {} void Mend() override {}
	void Heavy(double s, double x, double z, std::vector<Solid>& out) override { Q.Heavy(s, x, z, out); } void Bend(double s, double x, double z, double nx, double nz, double amt) override { Q.Bend(s, x, z, nx, nz, amt); } void Shove(double s, double x, double z, double nx, double nz, double d) override { Q.Shove(s, x, z, nx, nz, d); }
	void Broke(const Tear& t) override { Q.who = &S; Q.Broke(t); Q.who = nullptr; }
};
void Scenery::Join(Simulation& guest) { escorts.push_back(std::make_unique<Escort>(*this, guest)); guest.side = escorts.back().get(); }
Scenery::Scenery(World& W, Simulation& S) : world(W), sim(S) { S.side = this; }
Scenery::~Scenery() { if (sim.side == this) sim.side = nullptr; }
bool Scenery::LoadFile(const std::string& file) { std::ifstream in(file, std::ios::binary); if (!in) return false; const std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); return Load(reinterpret_cast<const uint8_t*>(b.data()), b.size()); }
bool Scenery::Load(const uint8_t* data, size_t size) {
	if (size < 4 || std::memcmp(data, "HIT1", 4)) return false; const uint8_t *p = data + 4, *end = data + size; const int nc = static_cast<int>(world.path.Length() / CH) + 2; chunkPieces.assign(nc, {}); chunkPosts.assign(nc, {}); chunkRails.assign(nc, {}); mid.clear(); std::map<std::string, std::vector<double>> D; std::map<int, Rail*> G;
	for (int i = 0; i < nc; i++) { const int m = static_cast<int>(std::min<double>(i * CH + CH / 2, world.path.Length() - 1)); mid.push_back({world.path.x[m], world.path.z[m]}); }
	while (p + 12 <= end) {
		uint32_t h[3]; std::memcpy(h, p, 12); p += 12; const size_t bytes = size_t(h[2]) * (h[1] == 8 ? 8 : h[1] == 1 ? 1 : 4); if (p + h[0] + bytes > end) return false; const std::string n(reinterpret_cast<const char*>(p), h[0]); p += h[0]; std::vector<std::string> K; for (size_t a = 0; a <= n.size();) { size_t b = n.find('/', a); if (b == std::string::npos) b = n.size(); K.push_back(n.substr(a, b - a)); a = b + 1; }
		if (K[0] == "g") { const int id = std::stoi(K[1]); if (K[2] == "info") { auto R = std::make_unique<Rail>(); R->chunk = std::stoi(K[3]); R->sign = K[4] == "sign"; R->name = K[5]; R->mat = K[6]; G[id] = R.get(); if (R->chunk < nc) chunkRails[R->chunk].push_back(static_cast<int>(rails.size())); rails.push_back(std::move(R)); } else { Rail& R = *G[id]; const auto put = [&](auto& v) { v.resize(h[2]); std::memcpy(v.data(), p, bytes); }; if (K[2] == "pos") put(R.pos); else if (K[2] == "nor") put(R.nor); else if (K[2] == "uv") put(R.uv); else if (K[2] == "col") put(R.col); else if (K[2] == "idx") put(R.idx); } }
		else if (K[0] == "name") { const size_t i = std::stoul(K[1]); if (names.size() <= i) names.resize(i + 1); names[i].n = K[2]; }
		else { auto& v = D[n]; v.resize(h[2]); std::memcpy(v.data(), p, bytes); }
		p += bytes;
	}
	for (auto& R : rails) { R->pos0 = R->pos; R->nor0 = R->nor; R->idx0 = R->idx; } { const auto& B = D["box"]; for (size_t i = 0; i < names.size() && i * 6 + 5 < B.size(); i++) { names[i].lo = {B[i * 6], B[i * 6 + 1], B[i * 6 + 2]}; names[i].hi = {B[i * 6 + 3], B[i * 6 + 4], B[i * 6 + 5]}; } }
	const auto mat = [](const double* a) { M4 m; for (int i = 0; i < 16; i++) m[i] = static_cast<float>(a[i]); return m; };
	{ const auto& S = D["solids"]; world.solids.clear(); for (size_t i = 0; i + 10 < S.size(); i += 11) { const double* a = &S[i]; Solid o; o.kind = "trsbp"[static_cast<int>(a[0])]; o.x = a[1]; o.y = a[2]; o.z = a[3]; o.r = a[4]; o.hx = a[5]; o.hz = a[6]; o.c = a[7]; o.s = a[8]; o.top = a[9]; o.H = a[10]; o.soft = real && o.kind == 't' && o.H > 0 && o.H < 4.75; world.solids.push_back(o); }
		// w grze: pnie, głazy i skały o kształcie tego, co widać (Tools/ksztalty.mjs)
		if (const auto& V = D["solids2"]; real && !V.empty()) { const auto& Hl = D["hull"]; world.solids.clear(); world.hulls.clear(); for (size_t i = 0; i + 1 < Hl.size(); i += 2) world.hulls.push_back({Hl[i], Hl[i + 1]}); for (size_t i = 0; i + 13 < V.size(); i += 14) { const double* a = &V[i]; Solid o; o.kind = "trsbp"[static_cast<int>(a[0])]; o.x = a[1]; o.y = a[2]; o.z = a[3]; o.r = a[4]; o.hx = a[5]; o.hz = a[6]; o.c = a[7]; o.s = a[8]; o.top = a[9]; o.H = a[10]; o.soft = a[11] > 0; if (a[13] > 2 && a[12] + a[13] <= double(world.hulls.size())) { o.hull = &world.hulls[static_cast<size_t>(a[12])]; o.hullN = static_cast<int>(a[13]); } world.solids.push_back(o); } }
		world.IndexSolids(); }
	{ const auto& S = D["pieces"]; for (size_t i = 0; i + 44 < S.size(); i += 45) { const double* a = &S[i]; Piece o; o.mesh = static_cast<int>(a[0]); o.chunk = static_cast<int>(a[1]); o.fixed = a[2] > 0; o.mass = a[3]; o.m = o.m0 = mat(a + 4); a += 20; o.p = {a[0], a[1], a[2]}; o.q = {a[3], a[4], a[5], a[6]}; o.h = {a[7], a[8], a[9]}; o.ax = a[10]; o.az = a[11]; o.y0 = a[12]; o.y1 = a[13]; o.r = a[14]; o.fx = a[15]; o.fz = a[16]; o.fhx = a[17]; o.fhz = a[18]; o.fR = a[19]; o.twin = static_cast<int>(a[20]); o.twinDy = a[21]; for (int k = 0; k < 3; k++) o.col[k] = static_cast<float>(a[22 + k]); if (o.chunk < nc) chunkPieces[o.chunk].push_back(static_cast<int>(pieces.size())); pieces.push_back(o); } }
	{ const auto& S = D["small"]; for (size_t i = 0; i + 20 < S.size(); i += 21) { const double* a = &S[i]; pebbleGrid[cell(a[1], a[2])].push_back(static_cast<int>(pebbles.size())); pebbles.push_back({static_cast<int>(a[0]), a[1], a[2], a[3], a[4], mat(a + 5)}); } }
	{ const auto& S = D["posts"]; std::map<int, int> n; for (size_t i = 0; i + 17 < S.size(); i += 18) { const double* a = &S[i]; const int c = static_cast<int>(a[1]); if (c < nc) chunkPosts[c].push_back(static_cast<int>(posts.size())); posts.push_back({static_cast<int>(a[0]), c, n[c]++, mat(a + 2), mat(a + 2)}); } }
	{ const auto& S = D["stands"]; for (size_t i = 0; i + 3 < S.size(); i += 4) stands.push_back({static_cast<int>(S[i]), S[i + 1], S[i + 2], S[i + 3]}); }
	{ const auto& S = D["kit"]; for (size_t i = 0; i + 4 < S.size(); i += 5) { Name& n = names[static_cast<int>(S[i])]; n.kit.push_back({static_cast<int>(S[i + 1]), S[i + 2], static_cast<int>(S[i + 3])}); n.hard = S[i + 4]; } }
	{ const auto& S = D["soft"]; for (size_t i = 0; i + 7 < S.size(); i += 8) { Name& n = names[static_cast<int>(S[i])]; const auto I = [&](int k) { return static_cast<int>(S[i + k]); }; n.mass = S[i + 1]; n.shape = I(2); n.soft = I(3); n.sand = I(4); n.hit = I(5); n.hitV = S[i + 6]; n.over = I(7); } } heapMesh = -1; for (size_t i = 0; i < names.size(); i++) if (!names[i].n.compare(0, 9, "sand_heap")) heapMesh = static_cast<int>(i);
	return !world.solids.empty();
}
void Scenery::Extra(const std::string& name, const V3& lo, const V3& hi, double mass, int shape, const M4& m) {
	double best = 70; int c = -1; for (size_t i = 0; i < mid.size(); i++) if (const double d = hyp(mid[i][0] - m[12], mid[i][1] - m[14]); d < best) { best = d; c = static_cast<int>(i); } if (c < 0) return;
	size_t id = 0; while (id < names.size() && names[id].n != name) id++; if (id == names.size()) { Name n; n.n = name; n.lo = lo; n.hi = hi; n.mass = mass; n.shape = shape; names.push_back(n); }
	Piece o; o.mesh = static_cast<int>(id); o.chunk = c; o.mass = mass; o.m = o.m0 = m; Refresh(o); o.fx = (lo.x + hi.x) / 2; o.fz = (lo.z + hi.z) / 2; o.fhx = (hi.x - lo.x) / 2; o.fhz = (hi.z - lo.z) / 2; const double l = hyp(m[8], m[10]), far = (hyp(o.fhx, o.fhz) + hyp(o.fx, o.fz)) * l + 3.2; o.fR = far * far; chunkPieces[c].push_back(static_cast<int>(pieces.size())); pieces.push_back(o);
}
/** Nowe pudełko w świecie po przesunięciu zapory (support.js, piece). */
void Scenery::Refresh(Piece& o) { V3 s; split(o.m, o.p, o.q, s); const Name& n = names[o.mesh]; const V3 c = (n.lo + n.hi) * 0.5, d = (n.hi - n.lo) * 0.5; o.h = {d.x * s.x, d.y * s.y, d.z * s.z}; o.p += o.q.Turn({c.x * s.x, c.y * s.y, c.z * s.z}); const V3 X = o.q.Turn({1, 0, 0}), Y = o.q.Turn({0, 1, 0}), Z = o.q.Turn({0, 0, 1}); o.ax = std::fabs(X.x) * o.h.x + std::fabs(Y.x) * o.h.y + std::fabs(Z.x) * o.h.z; o.az = std::fabs(X.z) * o.h.x + std::fabs(Y.z) * o.h.y + std::fabs(Z.z) * o.h.z; const double ay = std::fabs(X.y) * o.h.x + std::fabs(Y.y) * o.h.y + std::fabs(Z.y) * o.h.z; o.y0 = o.p.y - ay; o.y1 = o.p.y + ay; o.r = o.h.Len(); }
void Scenery::Mend() {
	for (auto& o : rails) { if (!o->touched) continue; o->pos = o->pos0; o->nor = o->nor0; o->idx = o->idx0; o->cut = o->touched = false; o->dirty = true; }
	for (Piece& o : pieces) { const bool moved = o.m != o.m0; o.gone = o.busy = o.pushed = false; if (moved) { o.m = o.m0; Refresh(o); } } for (Pebble& o : pebbles) o.gone = false; for (Post& o : posts) o.m = o.m0; for (Stand& o : stands) o.down = false;
	bodies.clear(); breaks.clear(); slides.clear(); swings.clear(); bumps.clear(); events.clear(); jolts.clear(); jets.clear(); snaps.clear(); changes.clear(); sim.tears.clear(); out.clear(); broken = knocked = 0; restored = true;
}
// ── banda i zapory (world.js) ──
void Scenery::Heavy(double s, double x, double z, std::vector<Solid>& L) {
	const int c0 = chunkOf(s); for (int ci = std::max(0, c0 - 1); ci <= std::min(c0 + 1, static_cast<int>(chunkPieces.size()) - 1); ci++) for (int i : chunkPieces[ci]) { const Piece& p = pieces[i]; if (!p.fixed) continue; const M4& a = p.m; if ((a[12] - x) * (a[12] - x) + (a[14] - z) * (a[14] - z) > 16) continue; double l = hyp(a[8], a[10]); if (l == 0) l = 1; Solid o; o.x = a[12]; o.z = a[14]; o.hx = names[p.mesh].hi.x; o.hz = names[p.mesh].hi.z; o.c = a[10] / l; o.s = a[8] / l; o.top = 1e9; L.push_back(o); }
}
void Scenery::Bend(double s, double x, double z, double nx, double nz, double amt) {
	const double R = 2.1; const int c0 = chunkOf(s); const auto push = [&](float* a, const float* O, double& k) { const double dx = O[0] - x, dz = O[2] - z, d2 = dx * dx + dz * dz; if (d2 > R * R * 5) return false; k = amt * std::exp(-d2 / (R * R)); if (k < 0.02) return false; const double px = O[0] - nx * k, pz = O[2] - nz * k; if ((a[0] - px) * nx + (a[2] - pz) * nz < 0) return false; /* głębsze wgniecenie już jest */ a[0] = static_cast<float>(px); a[2] = static_cast<float>(pz); a[1] = static_cast<float>(O[1] - std::min(0.55, k * k * 0.28)); return true; };
	for (int ci = std::max(0, c0 - 1); ci <= std::min(c0 + 1, static_cast<int>(chunkRails.size()) - 1); ci++) {
		for (int n : chunkRails[ci]) { Rail& o = *rails[n]; if (o.sign) continue; double k; bool hit = false; for (size_t i = 0; i < o.pos.size(); i += 3) hit |= push(&o.pos[i], &o.pos0[i], k); if (hit) o.dirty = o.touched = true; }
		for (int n : chunkPosts[ci]) { Post& o = posts[n]; double k; if (!push(&o.m[12], &o.m0[12], k)) continue; const double t = std::min(1.25, k * 0.8), S = std::sin(t), C = std::cos(t); o.m[4] = static_cast<float>(o.m0[4] * C - nx * S); o.m[5] = static_cast<float>(o.m0[5] * C); o.m[6] = static_cast<float>(o.m0[6] * C - nz * S); changes.push_back({'s', n}); }
	}
}
void Scenery::Shove(double s, double x, double z, double nx, double nz, double d) {
	const int c0 = chunkOf(s); for (int ci = std::max(0, c0 - 1); ci <= std::min(c0 + 1, static_cast<int>(chunkPieces.size()) - 1); ci++) for (int i : chunkPieces[ci]) { const Piece& p = pieces[i]; if (!p.fixed) continue; const double dx = p.m[12] - x, dz = p.m[14] - z, u = -dx * nz + dz * nx, w = hyp(dx, dz); if (w > 2.6) continue; const double k = d * smooth(2.5, 0.6, w); if (k < 0.03) continue; slides.push_back({i, p.m, -nx * k, -nz * k, clampd(-u * 0.22 * std::min(1.4, d), -0.7, 0.7), 0, 0.18 + d * 0.16}); }
}
void Scenery::Broke(const Tear& t) {
	broken++; const Car& c = who ? who->car : sim.car; if (t.kind == "tyres" || t.kind == "bank") return; const auto R = [&] { return rnd() - 0.5; };
	if (t.kind == "stone") { for (Torn& p : Cut(t.s, t.x, t.z, t.nx, t.nz, 3.3)) for (int i = 0; i < 7; i++) { const double a = 0.12 + rnd() * 0.18, k = 0.3 + rnd() * 0.65; Body& b = Add(Shape::Shard, p.at + V3{R() * 1.8, 0.1 + rnd() * 0.4, R() * 1.8}, {c.vx * k - t.nx * 1.5 + R() * 2, 0.8 + rnd() * 1.6, c.vz * k - t.nz * 1.5 + R() * 2}, {a, a * 0.7, a}, 7, 6); b.rock = true; if (!pebbles.empty()) { b.shape = Shape::Mesh; b.from = 'k'; b.src = 0; b.mesh = pebbles[0].mesh; const Name& q = names[b.mesh]; const V3 e = (q.hi - q.lo) * 0.5, m = (q.hi + q.lo) * 0.5; b.scale = {a / e.x, a * 0.7 / e.y, a / e.z}; b.mid = {m.x * b.scale.x, m.y * b.scale.y, m.z * b.scale.z}; } } return; }
	const Proj f = world.path.At(t.s); const double al = c.vx * std::sin(f.h) + c.vz * std::cos(f.h), across = std::fabs(c.vx * f.lx + c.vz * f.lz); auto nb = std::make_unique<RailBreak>(*this, t.s, t.nx * f.lx + t.nz * f.lz < 0 ? 1 : -1, std::atan2(across, std::fabs(al)), al >= 0 ? 1 : -1, c.speed); if (who) nb->by = &who->car; for (auto& b : breaks) if (b->side == nb->side && std::fabs(b->T - nb->T) < 16) b->Share(*nb); breaks.push_back(std::move(nb));
}
/** Wyrywa trójkąty wokół punktu: dla H < 1 tylko ze znaków. Środek kawałka w początku układu, oś Z wzdłuż drogi. */
std::vector<Scenery::Torn> Scenery::Cut(double s, double x, double z, double nx, double nz, double H) {
	const double tx = -nz, tz = nx, cut = (rnd() - 0.5) * 1.2; Shred bag[3]; const int c0 = chunkOf(s); std::vector<Torn> L;
	for (int ci = std::max(0, c0 - 1); ci <= std::min(c0 + 1, static_cast<int>(chunkRails.size()) - 1); ci++) {
		if (H >= 1) for (int n : chunkPosts[ci]) { Post& o = posts[n]; const double dx = o.m[12] - x, dz = o.m[14] - z; if (std::fabs(dx * tx + dz * tz) > H || std::fabs(dx * nx + dz * nz) > 1.6 || !o.m[5]) continue; for (int k = 0; k < 12; k++) o.m[k] = 0; changes.push_back({'s', n}); }
		for (int n : chunkRails[ci]) { Rail& o = *rails[n]; if (H < 1 && !o.sign) continue; bool hit = false;
			for (size_t i = 0; i + 2 < o.idx.size(); i += 3) { const uint32_t q[3] = {o.idx[i], o.idx[i + 1], o.idx[i + 2]}; if (q[0] == q[1]) continue; const auto M = [&](int k) { return (o.pos[q[0] * 3 + k] + o.pos[q[1] * 3 + k] + o.pos[q[2] * 3 + k]) / 3.0; }; const double cx = M(0) - x, cz = M(2) - z, u = cx * tx + cz * tz; if (std::fabs(cx * nx + cz * nz) > 1.7) continue; if (std::fabs(u) > H + (H > 1 && !o.sign ? 0.7 : 0) * (hash2(static_cast<int>(i / 6), 3, 7) - 0.5)) continue;
				Shred& B = bag[o.sign ? 2 : u < cut ? 0 : 1]; B.mat = o.mat; for (uint32_t k : q) { for (int e = 0; e < 3; e++) { B.pos.push_back(o.pos[k * 3 + e]); B.nor.push_back(o.nor[k * 3 + e]); } B.uv.push_back(o.uv[k * 2]); B.uv.push_back(o.uv[k * 2 + 1]); for (int e = 0; e < 4; e++) B.col.push_back(o.col[k * 4 + e]); } o.idx[i] = o.idx[i + 1] = o.idx[i + 2] = 0; hit = true; }
			if (hit) o.cut = o.touched = o.dirty = true; }
	}
	for (Shred& B : bag) { if (B.pos.size() <= (&B == &bag[2] ? 9u : 30u)) continue; const size_t N = B.pos.size() / 3; V3 m, lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; for (size_t i = 0; i < N; i++) m += V3{B.pos[i * 3], B.pos[i * 3 + 1], B.pos[i * 3 + 2]} * (1.0 / N); const double bow = &B == &bag[2] || H < 1 ? 0 : 0.1 + rnd() * 0.14; const auto turn = [&](const V3& v) { return V3{v.x * nx + v.z * nz, v.y, v.x * tx + v.z * tz}; };
		for (size_t i = 0; i < N; i++) { V3 a = turn(V3{B.pos[i * 3], B.pos[i * 3 + 1], B.pos[i * 3 + 2]} - m); const V3 b = turn({B.nor[i * 3], B.nor[i * 3 + 1], B.nor[i * 3 + 2]}); a.x += bow * a.z * a.z; const double A[3] = {a.x, a.y, a.z}, C[3] = {b.x, b.y, b.z}; for (int e = 0; e < 3; e++) { B.pos[i * 3 + e] = static_cast<float>(A[e]); B.nor[i * 3 + e] = static_cast<float>(C[e]); } lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)}; hi = {std::max(hi.x, a.x), std::max(hi.y, a.y), std::max(hi.z, a.z)}; }
		const V3 h = (hi - lo) * 0.5; L.push_back({std::make_shared<Shred>(std::move(B)), m, {std::max(0.03, h.x), std::max(0.03, h.y), std::max(0.03, h.z)}, std::atan2(tx, tz)}); }
	return L;
}
// ── oparcie i potrącanie (support.js, world.js) ──
std::vector<int> Scenery::Around(double x, double z, double r) const {
	std::vector<int> L; for (size_t c = 0; c < chunkPieces.size(); c++) { if (chunkPieces[c].empty() || std::fabs(mid[c][0] - x) > 46 || std::fabs(mid[c][1] - z) > 46) continue; for (int i : chunkPieces[c]) { const Piece& p = pieces[i]; if (!p.gone && std::fabs(p.p.x - x) < r + p.ax && std::fabs(p.p.z - z) < r + p.az) L.push_back(i); } } return L;
}
/** Czy p ma na czym stać: na gruncie albo na przedmiotach z listy, tak by środek ciężkości nie wypadał poza oparcie. */
bool Scenery::Held(const Piece& p, int self, const std::vector<int>& list, const std::vector<char>& gone) const {
	if (p.fixed || p.y0 < world.GroundAt(p.p.x, p.p.z) + 0.1) return true; double x0 = 9, x1 = -9, z0 = 9, z1 = -9;
	for (size_t n = 0; n < list.size(); n++) { const Piece& k = pieces[list[n]]; if (list[n] == self || gone[n] || std::fabs(k.y1 - p.y0) > GAP || k.gone) continue; const double dx = k.p.x - p.p.x, dz = k.p.z - p.p.z, ox = std::min(p.ax, dx + k.ax) - std::max(-p.ax, dx - k.ax), oz = std::min(p.az, dz + k.az) - std::max(-p.az, dz - k.az); if (ox < 0.02 || oz < 0.02) continue; x0 = std::min(x0, std::max(-p.ax, dx - k.ax)); x1 = std::max(x1, std::min(p.ax, dx + k.ax)); z0 = std::min(z0, std::max(-p.az, dz - k.az)); z1 = std::max(z1, std::min(p.az, dz + k.az)); }
	return x0 < 0.02 && x1 > -0.02 && z0 < 0.02 && z1 > -0.02;
}
void Scenery::Release(const std::vector<int>& hit, const V3* v) {
	std::vector<int> list; std::set<int> seen; for (int i : hit) for (int k : Around(pieces[i].p.x, pieces[i].p.z, 2.6)) if (seen.insert(k).second) list.push_back(k);
	std::vector<char> gone(list.size(), 0); std::vector<int> all = hit, fall; for (size_t n = 0; n < list.size(); n++) if (std::find(hit.begin(), hit.end(), list[n]) != hit.end()) gone[n] = 1;
	for (bool again = true; again;) { again = false; for (size_t n = 0; n < list.size(); n++) { const Piece& p = pieces[list[n]]; if (gone[n] || p.fixed || p.gone) continue; bool near = false; for (int q : all) { const Piece& k = pieces[q]; if (p.y0 > k.y0 + 0.03 && p.y0 < k.y1 + 0.3 && std::fabs(k.p.x - p.p.x) < k.ax + p.ax && std::fabs(k.p.z - p.p.z) < k.az + p.az) { near = true; break; } } if (near && !Held(p, list[n], list, gone)) { gone[n] = 1; all.push_back(list[n]); again = true; } } }
	for (size_t n = 0; n < all.size(); n++) { Piece& p = pieces[all[n]]; if (p.gone) continue; p.gone = true; changes.push_back({'p', all[n]}); knocked++; Body& b = Loose(p.mesh, p.m, p.col, p.mass, false, n < hit.size() ? v : nullptr); b.from = 'p'; b.src = all[n]; if (real && names[p.mesh].sand == 2) jets.push_back({{p.p.x, p.y0 + 0.05, p.p.z}, 14}); if (real && !names[p.mesh].kit.empty() && names[p.mesh].hard <= 0) Burst(bodies.size() - 1); }
}
Body& Scenery::Loose(int mesh, const M4& m, const float* col, double mass, bool rock, const V3* v) {
	V3 p, s; Quat q; split(m, p, q, s); const Name& n = names[mesh]; const V3 lo = n.lo, hi = n.hi, h{std::fabs((hi.x - lo.x) * s.x) / 2, (hi.y - lo.y) * s.y / 2, (hi.z - lo.z) * s.z / 2}, c{(hi.x + lo.x) * s.x / 2, (hi.y + lo.y) * s.y / 2, (hi.z + lo.z) * s.z / 2}; Body& b = Add(Shape::Mesh, p + q.Turn(c), {}, h, 0, mass); b.mesh = mesh; b.scale = s; b.mid = c; b.q = q; b.rock = rock; for (int k = 0; k < 3; k++) b.col[k] = col[k]; if (v) b.v = *v; return b;
}
void Scenery::Knock(double dt, const Simulation& who) {
	Car c = who.car; const double s = who.off ? who.offS : who.s, x = c.x, y = c.y, z = c.z, sn = std::sin(c.yaw), cs = std::cos(c.yaw); c.x += c.vx * dt; c.z += c.vz * dt; Outline(c, outline); // obrys o klatkę do przodu: przedmiot odskakuje, zanim zderzak w niego wejdzie
	const auto inside = [&](double px, double pz, double m) { const double dx = px - x, dz = pz - z; return std::fabs(dx * cs - dz * sn) < 0.95 + m && std::fabs(dx * sn + dz * cs) < 2.25 + m; }; const int c0 = chunkOf(s); std::vector<int> got; /* w grze liczy się miejsce, a nie metr trasy: na zakręcie i poza drogą przedmiot obok auta bywa z innego odcinka */
	for (int ci = real ? 0 : std::max(0, c0 - 1), last = real ? static_cast<int>(chunkPieces.size()) - 1 : std::min(c0 + 1, static_cast<int>(chunkPieces.size()) - 1); ci <= last; ci++) if (!real || (std::fabs(mid[ci][0] - x) < 60 && std::fabs(mid[ci][1] - z) < 60)) for (int i : chunkPieces[ci]) { const Piece& k = pieces[i]; if (k.fixed || k.gone) continue; const M4& a = k.m; const double dx = a[12] - x, dz = a[14] - z; if (dx * dx + dz * dz > k.fR || k.y0 > y + 1.05) continue; double l = hyp(a[8], a[10]); if (l == 0) l = 1; const double C = a[10] / l, S = a[8] / l; Solid o; o.x = a[12] + (k.fx * C + k.fz * S) * l; o.z = a[14] + (k.fz * C - k.fx * S) * l; o.hx = k.fhx * l; o.hz = k.fhz * l; o.c = C; o.s = S; Bite b; if (BiteOf(outline, o, b)) got.push_back(i); }
	for (Stand& p : stands) if (std::abs(p.chunk - c0) <= 1 && !p.down && inside(p.x, p.z, 0.05)) { p.down = true; knocked++; for (Torn& q : Cut(p.s, p.x, p.z, sn, cs, 0.62)) { Body& b = Add(Shape::Shred, q.at, {}, q.half, 0.2, 5); b.shred = q.g; b.q = Quat::Axis({0, 1, 0}, q.yaw); } }
	if (!got.empty()) Release(got, nullptr);
	for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const auto it = pebbleGrid.find(cell(x + i * 48, z + j * 48)); if (it == pebbleGrid.end()) continue; for (int n : it->second) { Pebble& e = pebbles[n]; if (e.gone || !inside(e.x, e.z, real ? e.r * 0.75 : 0.05)) continue; e.gone = true; knocked++; changes.push_back({'k', n}); const float w[3] = {1, 1, 1}; Body& b = Loose(e.mesh, e.m, w, e.mass, true, nullptr); b.from = 'k'; b.src = n; } } // drobne kamienie poza drogą
}
// ── bryły sztywne (debris.js) ──
struct Scenery::Box { const V3* x; const Quat* q; V3 h; double mass, I; bool dyn, fixed; Body* b; Piece* p; };
Body& Scenery::Add(Shape shape, const V3& at, const V3& v, const V3& half, double spin, double mass) {
	auto o = std::make_unique<Body>(); o->shape = shape; o->id = ++serial; o->x = at; o->v = v; o->h = half; const double u = rnd() * 2 - 1, a = rnd() * kTau, f = std::sqrt(1 - u * u); o->w = V3{f * std::cos(a), u, f * std::sin(a)} * (spin * (0.5 + rnd() * 0.6)); const double L = 2 * std::max({half.x, half.y, half.z}); o->R = half.Len(); o->mass = mass; o->I = (L * L) / 12 + 0.02;
	if (bodies.size() >= Most()) { size_t k = 0; double far = -1; for (size_t i = 0; i < bodies.size(); i++) { const double d = (bodies[i]->x - at).Sq(); if (d > far) { far = d; k = i; } } bodies.erase(bodies.begin() + static_cast<std::ptrdiff_t>(k)); } bodies.push_back(std::move(o)); return *bodies.back();
}
/** Połówki prostopadłościanu, w którym mieści się obrócona bryła: wzdłuż osi auta i w pionie. */
void Scenery::Span(Body& o, double sn, double cs) const { const V3 X = o.q.Turn({1, 0, 0}), Y = o.q.Turn({0, 1, 0}), Z = o.q.Turn({0, 0, 1}); const auto f = [&](double a, double b, double d) { return std::fabs(a) * o.h.x + std::fabs(b) * o.h.y + std::fabs(d) * o.h.z; }; o.ex = f(X.x * cs - X.z * sn, Y.x * cs - Y.z * sn, Z.x * cs - Z.z * sn); o.ez = f(X.x * sn + X.z * cs, Y.x * sn + Y.z * cs, Z.x * sn + Z.z * cs); o.ey = f(X.y, Y.y, Z.y); }
/** Zderzenie z autem: impuls dzielony według mas, więc pachołek odlatuje, a ciężka rzecz ledwo się przesuwa i hamuje auto. */
void Scenery::Hit_(Body& o) {
	Car& car = sim.car; V3& p = o.x; const double sn = std::sin(car.yaw), cs = std::cos(car.yaw), dx = p.x - car.x, dz = p.z - car.z; if (dx * dx + dz * dz > 30) return; Span(o, sn, cs); const double lx = dx * cs - dz * sn, lz = dx * sn + dz * cs, px = 0.9 + o.ex - std::fabs(lx), pz = 2.2 + o.ez - std::fabs(lz); if (px <= 0 || pz <= 0 || p.y - o.ey > car.y + 1.25 || p.y + o.ey < car.y + 0.05) return;
	const bool side = px < pz; double s = sgn(side ? lx : lz); if (s == 0) s = 1; const double nx = side ? cs * s : sn * s, nz = side ? -sn * s : cs * s, rx = dx - nx * (side ? o.ex : o.ez), rz = dz - nz * (side ? o.ex : o.ez), vx = o.v.x - (car.vx + car.r * rz), vz = o.v.z - (car.vz - car.r * rx), vn = vx * nx + vz * nz, k = std::min(1.0, (side ? px : pz) / 0.5), mc = car.m ? car.m : 1250; if (car.speed > 0.4 || o.v.Sq() > 0.2) { const double q = (side ? px : pz) * (o.mass > 200 ? 0.35 : 0.8); p.x += nx * q; p.z += nz * q; }
	if (vn > -0.15) return; const double e = o.mass > 200 ? 0.12 : 0.28, j = (-(1 + e) * vn) / (1 / o.mass + 1 / mc); o.v.x += (nx * j) / o.mass; o.v.z += (nz * j) / o.mass; car.vx -= (nx * j) / mc; car.vz -= (nz * j) / mc; const double light = 1 / (1 + o.mass / 25); o.v.y = std::max(o.v.y, -vn * (0.05 + 0.13 * light) * (0.7 + rnd() * 0.6)); // auto podbija lekkie rzeczy zderzakiem
	const double u = rnd() * 2 - 1, a = rnd() * kTau, f = std::sqrt(1 - u * u); o.w += V3{nz, 0, -nx} * (-vn * 0.55 * light) + V3{f * std::cos(a), u, f * std::sin(a)} * (-vn * 0.25 * light); o.w.y += ((rx * nz - rz * nx) * -vn * 0.35) / (1 + o.mass / 300); if (o.rest) Wake(o); o.rest = false; o.still = 0; car.r += clampd(((rx * nz - rz * nx) * -j) / (mc * 2.2), -0.6, 0.6) * k * 0.4; if (-vn > 1.2 && bumps.size() < 32) bumps.push_back({o.x, o.v, o.h, -vn, o.mass, o.rock});
}
void Scenery::Wake(Body& o) { for (auto& b : bodies) if (b.get() != &o && b->rest && (b->x - o.x).Sq() < (b->R + o.R + 0.12) * (b->R + o.R + 0.12)) { b->rest = false; b->still = 0; Wake(*b); } }
/** Jeden punkt styku: impuls wzdłuż normalnej N i tarcie. */
void Scenery::Contact(Body& a, const Box& b, const V3& P, double pen) {
	const V3 ra = P - a.x, rb = P - *b.x; V3 v = a.w.Cross(ra) + a.v; if (b.dyn) v = v - b.b->w.Cross(rb) - b.b->v; const double vn = v.Dot(N); const bool loose = !b.dyn && !b.fixed && -vn > 0.9 && a.mass * -vn > b.mass * 0.7; const double mb = b.dyn || loose ? b.mass : 1e9;
	a.x += N * (std::min(0.04, pen * 0.3) * (b.dyn ? mb / (mb + a.mass) : 1)); if (b.dyn) b.b->x += N * (-std::min(0.04, pen * 0.3) * (a.mass / (mb + a.mass))); if (vn >= 0) return;
	const double ka = (1 + ra.Cross(N).Sq() / a.I) / a.mass, kb = b.dyn ? (1 + rb.Cross(N).Sq() / b.I) / mb : loose ? 1 / mb : 0, J = (-(vn < -1 ? 1.15 : 1) * vn) / (ka + kb); const auto kick = [](Body& o, const V3& R, const V3& d, double k) { o.v += d * (k / o.mass); o.w += R.Cross(d) * (k / (o.mass * o.I)); };
	kick(a, ra, N, J); if (b.dyn) kick(*b.b, rb, N, -J); if (loose) { b.p->pushed = true; b.p->push = N * (-J / mb); return; }
	V3 c = v + N * -vn; const double s = c.Len(); if (s > 0.02) { c = c * (-1 / s); const double F = std::min(0.55 * J, s / (ka + kb)); kick(a, ra, c, F); if (b.dyn) kick(*b.b, rb, c, -F); }
}
/** Styk dwóch pudełek: kierunek o najmniejszym zachodzeniu i impulsy w punktach, które weszły w drugie pudełko. */
bool Scenery::Touch(Body& a, const Box& b) {
	const V3 E[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; V3 AX[6]; for (int k = 0; k < 3; k++) { AX[k] = a.q.Turn(E[k]); AX[k + 3] = b.q->Turn(E[k]); } const V3 d = a.x - *b.x; double pen = 1e9;
	for (const V3& u : AX) { const double e = std::fabs(u.Dot(AX[0])) * a.h.x + std::fabs(u.Dot(AX[1])) * a.h.y + std::fabs(u.Dot(AX[2])) * a.h.z + std::fabs(u.Dot(AX[3])) * b.h.x + std::fabs(u.Dot(AX[4])) * b.h.y + std::fabs(u.Dot(AX[5])) * b.h.z, l = d.Dot(u), o = e - std::fabs(l); if (o <= 0) return false; if (o < pen - 1e-4) { pen = o; N = u * (l < 0 ? -1 : 1); } }
	// rogi oraz środki krawędzi góry i dołu, bo same rogi nie wykrywają pudełek obróconych względem siebie
	static const double PT[9][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 1}, {0, -1}, {1, 0}, {-1, 0}, {0, 0}}; V3 CP[36]; int n = 0; const auto add = [&](const V3& h, const V3& p, const Quat& M, const Quat& Q, const V3& P, const V3& H) { const Quat I = Q.Inv(); for (double y : {-1.0, 1.0}) for (const auto& k : PT) { const V3 w = M.Turn({k[0] * h.x, y * h.y, k[1] * h.z}) + p, t = I.Turn(w - P); if (std::fabs(t.x) < H.x + 0.004 && std::fabs(t.y) < H.y + 0.004 && std::fabs(t.z) < H.z + 0.004) CP[n++] = w; } };
	add(a.h, a.x, a.q, *b.q, *b.x, b.h); add(b.h, *b.x, *b.q, a.q, a.x, a.h); if (!n) CP[n++] = (a.x + *b.x) * 0.5; for (int k = 0; k < n; k++) { Contact(a, b, CP[k], pen / n); if (b.p && b.p->pushed) return true; } return true;
}
/** Bryły opierają się o siebie nawzajem i o to, co jeszcze stoi przy drodze; mocno uderzony sąsiad też rusza z miejsca. */
void Scenery::Meet() {
	const size_t nb = bodies.size(); for (size_t i = 0; i < nb; i++) { Body& a = *bodies[i]; if (a.rest) continue;
		for (size_t j = 0; j < nb; j++) { Body& b = *bodies[j]; if (i == j || (!b.rest && j < i)) continue; const double R = a.R + b.R; if ((a.x - b.x).Sq() > R * R) continue; const double w2 = b.v.Sq(); const Box B{&b.x, &b.q, b.h, b.mass, b.I, true, false, &b, nullptr}; if (!Touch(a, B)) continue; a.on = b.on = true; if (b.rest) { if (b.v.Sq() + b.w.Sq() * 0.05 > 0.12 + w2) { b.rest = false; b.still = 0; Wake(b); } else { b.v = {}; b.w = {}; } } }
		if (!a.hasNear || (a.nx - a.x.x) * (a.nx - a.x.x) + (a.nz - a.x.z) * (a.nz - a.x.z) > 0.3) { a.near = Around(a.x.x, a.x.z, a.R + 0.7); a.nx = a.x.x; a.nz = a.x.z; a.hasNear = true; }
		for (int k : a.near) { Piece& b = pieces[k]; if (b.busy || b.gone) continue; const double R = a.R + b.r; if ((a.x - b.p).Sq() > R * R) continue; const Box B{&b.p, &b.q, b.h, b.mass, 1, false, b.fixed, nullptr, &b}; a.on = Touch(a, B) || a.on; if (b.pushed) { b.busy = true; out.push_back({k, b.push}); } } }
	if (!out.empty()) { const auto L = std::move(out); out.clear(); for (const auto& q : L) { Piece& b = pieces[q.first]; b.pushed = b.busy = false; if (!b.gone) Release({q.first}, &q.second); } }
}
void Scenery::Bodies(double dt) {
	dt = std::min(dt, 0.04); const int M = std::max(1, static_cast<int>(std::ceil(dt / 0.009))); const double h = dt / M; const auto G = [this](double x, double z) { return world.GroundAt(x, z); }; bool any = false;
	for (auto& q : bodies) { Body& o = *q; Hit_(o); if (o.rest) continue; any = true; const double L = std::max(0.18, std::min(0.5, std::max(o.h.x, o.h.z))); o.x0 = o.x.x + o.v.x * dt * 0.5; o.z0 = o.x.z + o.v.z * dt * 0.5; o.y0 = G(o.x0, o.z0); o.gx = clampd((G(o.x0 + L, o.z0) - G(o.x0 - L, o.z0)) / (2 * L), -1.6, 1.6); o.gz = clampd((G(o.x0, o.z0 + L) - G(o.x0, o.z0 - L)) / (2 * L), -1.6, 1.6); o.on = false; o.ready = true; }
	if (!any) return;
	for (int k = 0; k < M; k++) {
		for (auto& q : bodies) {
			Body& o = *q; if (o.rest || !o.ready) continue; V3 n{-o.gx, 1, -o.gz}; n = n * (1 / n.Len()); o.v.y -= 9.81 * h; o.v = o.v * (1 - 0.12 * h); o.x += o.v * h; const double w = o.w.Len(); if (w > 1e-4) { o.q = Quat::Axis(o.w * (1 / w), w * h) * o.q; o.q.Unit(); } double deep = 0;
			for (int i = 0; i < 8; i++) {
				const V3 r = o.q.Turn({i & 1 ? o.h.x : -o.h.x, i & 2 ? o.h.y : -o.h.y, i & 4 ? o.h.z : -o.h.z}); const double g = o.y0 + (o.x.x + r.x - o.x0) * o.gx + (o.x.z + r.z - o.z0) * o.gz, pen = g - (o.x.y + r.y); if (pen <= 0) continue; deep = std::max(deep, pen); const V3 pv = o.w.Cross(r) + o.v; const double vn = pv.Dot(n); if (vn >= 0) continue;
				const double j = (-(vn < -0.6 ? 1.22 : 1) * vn) / (1 + r.Cross(n).Sq() / o.I); o.v += n * j; o.w += r.Cross(n) * (j / o.I); V3 c = pv + n * -vn; const double s = c.Len(); if (s > 0.01) { c = c * (-1 / s); const double jt = std::min(0.62 * j, s / (1 + r.Sq() / o.I)); o.v += c * jt; o.w += r.Cross(c) * (jt / o.I); }
			}
			if (deep > 0) { o.on = true; o.x.y += deep * 0.6; o.w = o.w * (1 - 2.2 * h); }
		}
		Meet();
	}
	for (auto& q : bodies) {
		Body& o = *q; if (o.rest || !o.ready) continue; // szybki przedmiot mógł w jednej klatce minąć krawędź płaszczyzny: środek nigdy nie zostaje pod prawdziwym gruntem
		const double g = G(o.x.x, o.x.z), low = std::min({o.h.x, o.h.y, o.h.z}) * 0.9; if (o.x.y < g + low) { o.x.y = g + low; if (o.v.y < 0) o.v.y = 0; o.on = true; }
		if (o.on) o.w = o.w * (1 - std::min(0.5, 1.6 * dt)); if (o.w.Len() > 16) o.w = o.w * (16 / o.w.Len()); if (o.on && o.v.Sq() < 0.08 && o.w.Sq() < 0.3) { if ((o.still += dt) > 0.35) { o.rest = true; o.v = {}; o.w = {}; } } else o.still = 0; if (o.x.y < sim.car.y - 60) o.rest = true;
	}
}
// ── klatka ──
void Scenery::Struck(const Hit& h) {
	if (h.o && h.o->soft) return; if (!h.o || (h.o->kind != 't' && h.o->kind != 'p')) return; const Solid& o = *h.o; const bool pole = o.kind == 'p'; const double thick = std::max(0.6, o.r / 0.26), A = real ? (pole ? std::min(0.02, h.v * 0.002) : clampd(h.v * 0.0095 / std::pow(thick, 1.4), 0.012, 0.15)) : pole ? std::min(0.1, h.v * 0.0075) : std::min(0.42, (h.v * 0.026) / std::pow(thick, 0.6)); const auto old = std::find_if(swings.begin(), swings.end(), [&](const Swing& s) { return s.x == o.x && s.z == o.z; }); if (A < 0.008 || (old != swings.end() && old->t < 0.25)) return; if (old != swings.end()) swings.erase(old);
	swings.push_back({o.x, o.z, o.y, o.H > 0 ? o.H : 6, -h.nx, -h.nz, A, 0, 6.283 * (pole ? 3.4 : 1.25 / std::pow(thick, 0.35) + 0.35), pole ? 2.6 : real ? 0.85 : 1.15, pole ? 0 : std::min(1.0, h.v / 9), o.kind}); if (swings.size() > 6) swings.erase(swings.begin());
}
void Scenery::Update(double dt) {
	sim.tears.clear(); const Car& c = sim.car; if (dt <= 0) return;
	for (size_t i = breaks.size(); i-- > 0;) { RailBreak& b = *breaks[i]; const bool live = b.Update(dt, b.by ? *b.by : c); if (b.snap) { b.snap = false; snaps.push_back({b.T, b.side}); } if (!live) breaks.erase(breaks.begin() + static_cast<std::ptrdiff_t>(i)); }
	for (size_t i = slides.size(); i-- > 0;) { // od najnowszego, jak w oryginale: przy kilku naraz ostatnie słowo ma najstarszy
		Slide& b = slides[i]; b.t = std::min(1.0, b.t + dt / b.T); const double k = 1 - (1 - b.t) * (1 - b.t), C = std::cos(b.yaw * k), S = std::sin(b.yaw * k); Piece& p = pieces[b.i]; for (int j : {0, 8}) { const double x = b.from[j], z = b.from[j + 2]; p.m[j] = static_cast<float>(x * C + z * S); p.m[j + 2] = static_cast<float>(z * C - x * S); } p.m[12] = static_cast<float>(b.from[12] + b.dx * k); p.m[14] = static_cast<float>(b.from[14] + b.dz * k); Refresh(p); changes.push_back({'p', b.i}); if (b.t >= 1) slides.erase(slides.begin() + static_cast<std::ptrdiff_t>(i));
	}
	const double least = real ? 0.02 : 1.2; /* w grze nawet pełzające auto przewraca płotek, zamiast przez niego przejść */ if (c.speed >= least) Knock(dt, sim); for (const auto& e : escorts) if (e->S.car.speed >= least && hyp(e->S.car.x - c.x, e->S.car.z - c.z) < 160) Knock(dt, e->S); for (size_t i = 0; i < swings.size();) { Swing& h = swings[i]; h.t += dt; if (std::exp(-h.d * h.t) < 0.02) swings.erase(swings.begin() + static_cast<std::ptrdiff_t>(i)); else i++; } if (noBodies) bodies.clear(); if (!bodies.empty()) { if (real) Live(dt); else Bodies(dt); }
}
}
