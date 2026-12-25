#include "Drift/Track.h"
namespace drift {
static const int WIN = 6;
struct Piece { bool line; double a, r, w; };
static std::vector<Piece> motif(const std::string& n, Rng& r) {
	auto R = [&](double a, double b) { return r.range(a, b); }; // listy w klamrach liczą się od lewej, tak jak tablice w JavaScripcie
	if (n == "hairpin") return {{false, R(165, 182), R(15.5, 19), 13}};
	if (n == "serpentine") return {{false, R(170, 180), R(16, 19), 13}, {true, R(24, 40), 0, 10.5}, {false, -R(170, 180), R(16, 19), 13}};
	if (n == "sweeper") return {{false, R(85, 120), R(38, 62), 11}};
	if (n == "longArc") return {{false, R(120, 160), R(42, 60), 11.5}};
	if (n == "ess") return {{false, R(55, 80), R(24, 34), 10.5}, {false, -R(60, 95), R(24, 34), 10.5}};
	if (n == "tripleS") return {{false, R(50, 70), R(24, 32), 11}, {false, -R(85, 110), R(24, 34), 11}, {false, R(55, 80), R(24, 32), 11}};
	if (n == "chicane") return {{false, 45, R(17, 22), 10}, {false, -R(60, 85), R(17, 22), 10}, {false, 45, R(17, 22), 10}};
	if (n == "tightening") return {{false, R(45, 60), 52, 11.5}, {false, R(40, 60), 30, 11}, {false, R(30, 45), 18, 11}};
	if (n == "opening") return {{false, R(45, 60), 19, 11.5}, {false, R(35, 50), 32, 11}, {false, R(25, 40), 55, 10.5}};
	if (n == "ninety") return {{false, 90, R(17, 28), 11.5}};
	if (n == "hook") return {{false, R(125, 140), R(18, 28), 12}};
	if (n == "kink") return {{false, 45, R(30, 45), 9.5}};
	return {{false, R(45, 60), R(26, 36), 8.4}, {false, -R(45, 65), R(26, 36), 8.4}}; // narrowS
}
Track::Track(const TrackDef& d) : def(d), S(d.scale), rand(d.seed) {
	Straight(60, 11); Integrate(0); if (def.endless) { Extend(1200); return; }
	GridTo(Length()); Extend(def.length - 10); const int st = std::max(0, Length() - WIN - 19); Ungrid(st); Straight(110, 11); Integrate(st); GridTo(Length()); startS = 45; finishS = Length() - 80; corners = FindCorners(0, Length()); Sink(true);
}
/** Zjazdy pod ulicę: ten sam wzór co sink() w Tools/tunel.mjs. move: czy zmienić też wysokość (w banku trasy bez końca jest już obniżona). */
void Track::Sink(bool move) { if (def.dips.empty()) return; const int n = Length(); dip.assign(n, 0); for (int i = 0; i < n; i++) for (const Dip& d : def.dips) if (i > d.s0 && i < d.s1) dip[i] = d.At(i); if (move) for (int i = 0; i < n; i++) { y[i] -= dip[i]; if (i + 1 < n) g[i] -= dip[i + 1] - dip[i]; } }
Track::Track(const TrackDef& d, Data&& q) : def(d), S(d.scale), x(std::move(q.x)), y(std::move(q.y)), z(std::move(q.z)), h(std::move(q.h)), k(std::move(q.k)), hw(std::move(q.hw)), g(std::move(q.g)), loopS(q.loopS), loopTo(q.loopTo), rand(d.seed) { zones = std::move(q.zones); seam = loopS > 0; verge[0] = std::move(q.left); verge[1] = std::move(q.right); GridTo(Length()); corners = FindCorners(0, Length() - 60); Sink(false); }
void Track::Straight(int len, double w) { for (int i = 0; i < len; i++) { rawK.push_back(0); rawW.push_back(w); } }
void Track::Arc(double deg, double R, double w) { const int n = static_cast<int>(std::max(4.0, jsRound(std::fabs(deg) * kDeg * R))); const double kk = (deg * kDeg) / n; for (int i = 0; i < n; i++) { rawK.push_back(kk); rawW.push_back(w); } }
void Track::Integrate(int from) {
	const int n = static_cast<int>(rawK.size()); from = std::max(0, from); for (auto* a : {&x, &y, &z, &h, &k, &hw, &g}) a->resize(n); const auto id = [n](int i) { return std::max(0, std::min(n - 1, i)); };
	for (int i = from; i < n; i++) {
		double K = 0, w = 0, tw = 0; for (int j = -WIN; j <= WIN; j++) { const double q = WIN + 1 - std::abs(j); K += rawK[id(i + j)] * q; w += rawW[id(i + j)] * q; tw += q; } K /= tw; w /= tw;
		double ws = 0; for (int j = -18; j <= 18; j += 3) ws += rawW[id(i + j)]; ws /= 13;
		k[i] = K; hw[i] = mix(w, ws, 0.7) / 2; g[i] = (def.grade + def.gradeVar * noise2(i / 130.0, 0.5, def.seed)) * smooth(20, 90, i);
		if (i == 0) { x[0] = y[0] = z[0] = 0; h[0] = def.heading; continue; }
		const double hm = h[i - 1] + k[i - 1] * 0.5; x[i] = x[i - 1] + std::sin(hm); z[i] = z[i - 1] + std::cos(hm); y[i] = y[i - 1] + g[i - 1]; h[i] = h[i - 1] + k[i - 1];
	}
}
void Track::GridTo(int n) { for (int i = gridded; i < n; i++) grid[Key(static_cast<int64_t>(std::floor(x[i] / 16)), static_cast<int64_t>(std::floor(z[i] / 16)))].push_back(i); gridded = std::max(gridded, n); }
void Track::Ungrid(int n) {
	for (int i = gridded - 1; i >= n; i--) { const auto it = grid.find(Key(static_cast<int64_t>(std::floor(x[i] / 16)), static_cast<int64_t>(std::floor(z[i] / 16)))); if (it == grid.end()) continue; auto& c = it->second; const auto q = std::find(c.begin(), c.end(), i); if (q != c.end()) c.erase(q); if (c.empty()) grid.erase(it); }
	gridded = std::min(gridded, n);
}
bool Track::Clear(int from) const { for (int i = from; i < Length(); i += 2) { bool bad = false; ForNear(x[i], z[i], def.clearance, [&](int j, double) { if (i - j > 85 * S) bad = true; }); if (bad) return false; } return true; }
bool Track::TryMotif(const std::string& name, double sign, double straight) {
	const int n0 = static_cast<int>(rawK.size()), start = std::max(0, n0 - WIN - 19); Ungrid(start);
	for (const Piece& p : motif(name, rand)) { if (p.line) Straight(static_cast<int>(jsRound(p.a * S)), p.w); else Arc(p.a * sign, std::min(65 * S, p.r * S * (std::fabs(p.a) > 160 ? 1.12 : def.rScale)), clampd(p.w + def.widen, 8, 14)); }
	Straight(static_cast<int>(jsRound(straight * S)), 10); Integrate(start);
	if (std::fabs(h.back() - def.heading) < 118 * kDeg && Clear(start)) { GridTo(Length()); log.push_back(n0); return true; }
	rawK.resize(n0); rawW.resize(n0); Integrate(start); GridTo(Length()); return false;
}
bool Track::AddMotif() {
	double sum = 0; for (const auto& m : def.motifs) sum += m.second;
	for (int a = 0; a < 60; a++) {
		const double rel = h.back() - def.heading; double sign = std::fabs(rel) > 35 * kDeg ? -sgn(rel) : rand() < 0.75 ? -lastSign : lastSign; if (a > 30) sign = rand() < 0.5 ? 1 : -1;
		double t = rand() * sum; const std::string* name = &def.motifs[0].first; for (const auto& m : def.motifs) if ((t -= m.second) <= 0) { name = &m.first; break; }
		const double diff = def.endless ? clampd(Length() / 9000.0, 0, 1) : 0.5, line = rand.range(7, mix(26, 14, diff));
		if (TryMotif(*name, sign, line)) { for (size_t i = rawK.size(); i-- > 0;) if (rawK[i] != 0) { lastSign = sgn(rawK[i]); break; } return true; }
	}
	return false;
}
void Track::PopMotif() { if (log.empty()) return; const int from = log.back(); log.pop_back(); const int start = std::max(0, from - WIN - 19); Ungrid(start); rawK.resize(from); rawW.resize(from); Integrate(start); GridTo(Length()); }
void Track::Extend(double target) { int guard = 0; while (Length() < target && guard++ < 900) if (!AddMotif()) { PopMotif(); PopMotif(); } }
void Track::Whole(double len) {
	while (Length() < len) Extend(Length() + 400.0); // te same porcje po 400 m co w Tools/headless.mjs, więc droga kończy się w tym samym miejscu
	corners = FindCorners(0, Length() - 60); int run = 0; for (int i = Length() - 420; i > Length() - 1600 && !loopS; i--) { run = std::fabs(k[i]) < 0.002 ? run + 1 : 0; if (run >= 26) loopS = i; } if (!loopS) loopS = Length() - 420;
}
std::vector<Corner> Track::FindCorners(int from, int to) const {
	std::vector<Corner> out; bool has = false; Corner c;
	for (int i = from; i < to; i++) { const double kk = k[i]; const int s = std::fabs(kk) > 1 / (130 * S) ? static_cast<int>(sgn(kk)) : 0; if (has && s != c.sign) { c.end = i; if (std::fabs(c.angle) > 25 * kDeg) out.push_back(c); has = false; } if (s && !has) { c = Corner(); c.sign = s; c.start = c.apex = i; has = true; } if (has) { c.angle += kk; if (std::fabs(kk) > c.maxK) { c.maxK = std::fabs(kk); c.apex = i; } } }
	return out;
}
Proj Track::Project(double px, double pz, double hint) const {
	double best = 1e300; int bi = 0; const int n = Length(), a = std::max(0, static_cast<int>(std::floor(hint)) - 14), b = std::min(n - 2, static_cast<int>(std::floor(hint)) + 14);
	for (int i = a; i <= b; i++) { const double dx = px - x[i], dz = pz - z[i], d = dx * dx + dz * dz; if (d < best) { best = d; bi = i; } }
	const double H = h[bi], along = (px - x[bi]) * std::sin(H) + (pz - z[bi]) * std::cos(H); return At(clampd(bi + along, 0, n - 1.001), px, pz);
}
Proj Track::At(double s) const { Proj o = At(s, 0, 0); o.d = 0; o.y = o.cy; return o; }
Proj Track::At(double s, double px, double pz) const {
	Proj o; s = clampd(s, 0, Length() - 1.001); const int i = static_cast<int>(std::floor(s)); const double t = s - i; const auto L = [i, t](const std::vector<double>& a) { return mix(a[i], a[i + 1], t); };
	o.s = s; o.h = L(h); o.k = L(k); o.cx = L(x); o.cz = L(z); o.cy = L(y); o.hw = L(hw); o.g = L(g); o.lx = std::cos(o.h); o.lz = -std::sin(o.h); o.bank = BankOf(o.k); o.d = (px - o.cx) * o.lx + (pz - o.cz) * o.lz; o.y = o.cy - o.bank * o.d; return o;
}
double Track::Shoulder(double s, int side) const { const int i = static_cast<int>(clampd(jsRound(s), 0, Length() - 1)); const double kk = k[i] * side; const auto& v = verge[side > 0 ? 0 : 1]; return 1.5 + 0.9 * clampd(-kk * 25 * S, 0, 1) + (v.empty() ? 0.35 * noise2(i / 40.0, side * 9, def.seed) : v[i]); }
}
