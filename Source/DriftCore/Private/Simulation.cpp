#include <cstring>
#include "Drift/Simulation.h"
namespace drift {
// ── obrysy (hull.js) ──
static void place(const Car& c, const std::vector<P2>& H, std::vector<P2>& out) { const double s = std::sin(c.yaw), k = std::cos(c.yaw); out.resize(H.size()); for (size_t i = 0; i < H.size(); i++) { const double x = H[i][0], z = H[i][1]; out[i] = {c.x + x * k + z * s, c.z - x * s + z * k}; } }
void Outline(const Car& c, std::vector<P2>& out, double top) {
	if (!c.body.on || c.body.U().y > 0.97) { place(c, c.spec->hull, out); return; }
	// przechylone albo leżące auto: otoczka cienia rzuconego przez całe nadwozie
	std::vector<P2> P; std::vector<V3> low, high; for (const V3& k : c.body.skin) { const V3 q = c.body.At(k); if (q.y < top) { low.push_back(q); P.push_back({q.x, q.z}); } else high.push_back(q); }
	/* przekrój na wysokości top: bez punktów przecięcia auto zadarte nad kamieniem miało tylko obrys tyłu i kamień wchodził pod środek */ for (const V3& a : low) for (const V3& b : high) { const double t = (top - a.y) / std::max(1e-6, b.y - a.y); P.push_back({mix(a.x, b.x, t), mix(a.z, b.z, t)}); } if (P.size() < 3) { out.clear(); return; } std::sort(P.begin(), P.end()); std::vector<P2> H(2 * P.size()); size_t k = 0; const auto cr = [](const P2& o, const P2& a, const P2& b) { return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]); };
	for (const P2& p : P) { while (k >= 2 && cr(H[k - 2], H[k - 1], p) <= 1e-6) k--; H[k++] = p; } for (size_t i = P.size() - 1, t = k + 1; i-- > 0;) { while (k >= t && cr(H[k - 2], H[k - 1], P[i]) <= 1e-6) k--; H[k++] = P[i]; } H.resize(k > 1 ? k - 1 : k); out.swap(H);
}
static bool satOf(const std::vector<P2>& P, const std::vector<P2>& Q, double& d, double& nx, double& nz) {
	d = 1e300; for (int pass = 0; pass < 2; pass++) { const auto &U = pass ? Q : P, &V = pass ? P : Q; const double sg = pass ? 1 : -1;
		for (size_t i = 0; i < U.size(); i++) {
			const P2 &a = U[i], &b = U[(i + 1) % U.size()]; double ex = b[1] - a[1], ez = a[0] - b[0]; const double l = hyp(ex, ez); if (l < 1e-5) continue; ex /= l; ez /= l; double m, lo; const auto span = [&] { m = -1e300; lo = 1e300; for (const P2& p : U) m = std::max(m, p[0] * ex + p[1] * ez); for (const P2& p : V) lo = std::min(lo, p[0] * ex + p[1] * ez); }; span();
			if (m - (a[0] * ex + a[1] * ez) > 1e-3) { ex = -ex; ez = -ez; span(); }
			const double o = m - lo; if (o <= 0) return false; if (o < d) { d = o; nx = ex * sg; nz = ez * sg; } } }
	return true;
}
static bool inside(const P2& p, const std::vector<P2>& Q) { double s = 0; for (size_t i = 0; i < Q.size(); i++) { const P2 &a = Q[i], &b = Q[(i + 1) % Q.size()]; const double c = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); if (std::fabs(c) < 1e-9) continue; if (s != 0 && sgn(c) != s) return false; s = sgn(c); } return true; }
bool HullBite(const std::vector<P2>& P, const std::vector<P2>& Q, const P2& mid, Bite& out) {
	if (!satOf(P, Q, out.d, out.nx, out.nz)) return false; double px = 0, pz = 0; int n = 0; const auto add = [&](const P2& p) { px += p[0]; pz += p[1]; n++; }; for (const P2& p : P) if (inside(p, Q)) add(p); for (const P2& q : Q) if (inside(q, P)) add(q); if (!n) add(mid); out.px = px / n; out.pz = pz / n; return true;
}
bool BiteOf(const std::vector<P2>& P, const Solid& o, Bite& out) {
	if (P.size() < 3) return false; /* sam odcinek nie ma wnętrza: styk wypadał w zerze układu, setki metrów od auta */ if (o.hull) return HullBite(P, std::vector<P2>(o.hull, o.hull + o.hullN), {o.x, o.z}, out);
	if (!o.r) {
		std::vector<P2> Q; for (const P2& q : {P2{1, 1}, P2{1, -1}, P2{-1, -1}, P2{-1, 1}}) Q.push_back({o.x + q[0] * o.hx * o.c + q[1] * o.hz * o.s, o.z - q[0] * o.hx * o.s + q[1] * o.hz * o.c}); if (!satOf(P, Q, out.d, out.nx, out.nz)) return false; double px = 0, pz = 0; int n = 0; const auto add = [&](const P2& p) { px += p[0]; pz += p[1]; n++; };
		for (const P2& p : P) if (inside(p, Q)) add(p); for (const P2& q : Q) if (inside(q, P)) add(q); if (!n) for (const P2& p : P) add(p); out.px = px / n; out.pz = pz / n; return true; }
	double m = 1e300, px = 0, pz = 0; for (size_t i = 0; i < P.size(); i++) { const P2 &a = P[i], &b = P[(i + 1) % P.size()]; const double ex = b[0] - a[0], ez = b[1] - a[1], q0 = ex * ex + ez * ez, t = std::max(0.0, std::min(1.0, ((o.x - a[0]) * ex + (o.z - a[1]) * ez) / (q0 ? q0 : 1))), x = a[0] + ex * t, z = a[1] + ez * t, q = (x - o.x) * (x - o.x) + (z - o.z) * (z - o.z); if (q < m) { m = q; px = x; pz = z; } }
	m = std::sqrt(m); const double k = inside({o.x, o.z}, P) ? -1 : 1, d = o.r - k * m; if (d <= 0) return false; const double l = m ? m : 1; out = {d, (k * (px - o.x)) / l, (k * (pz - o.z)) / l, px, pz}; return true;
}
// ── symulacja (simulation.js) ──
Roadside::~Roadside() {}
static double pushed(const Edge& e, double s) { double m = 0; for (const auto& p : e.push) if (std::fabs(p.s - s) < 1.5) m = std::max(m, p.d); return m; }
Simulation::Simulation(const Track& p, const CarSpec& spec, const Tune& tune, int assist, double mu) : path(p), car(spec, tune, assist) { car.muTrack = mu; car.road = &GroundOf(p.def.ground); Place(p.startS); }
void Simulation::Place(double S, double v, double d) {
	const Proj p = path.At(S); car.Reset(p.cx + p.lx * d, p.cz + p.lz * d, p.h, v); off = air = false; vy = offT = 0; s = S; proj = path.Project(car.x, car.z, S); car.y = proj.y; Tilt(); acc = 0; hits.clear(); scrape = 0; if (car.body.on) { car.Set(pitch, rollRoad); sampled = false; lying = 0; ride.clear(); Patches(); } prev = view = Snap(); if (!car.body.on) UpdateWheels();
}
void Simulation::Hop(double S) {
	const Proj a = proj, p = path.At(S); const double t = wrapPi(p.h - a.h), c = std::cos(t), n = std::sin(t), rise = car.y - a.y; const auto spin = [&](double& X, double& Z) { const double q = X * c + Z * n; Z = Z * c - X * n; X = q; };
	car.Take(); Chassis& B = car.body; const V3 was{car.x, car.y, car.z}; car.x = p.cx + p.lx * a.d; car.z = p.cz + p.lz * a.d; car.yaw = wrapPi(car.yaw + t); spin(car.vx, car.vz); s = S; proj = path.Project(car.x, car.z, S); car.y = proj.y + rise; off = air = false; vy = offT = 0; Tilt(); hits.clear(); scrape = 0;
	if (B.on) { const Quat k = Quat::Axis({0, 1, 0}, t); B.x = V3{car.x, car.y, car.z} + k.Turn(B.x - was); B.v = k.Turn(B.v); B.w = k.Turn(B.w); B.q = k * B.q; B.q.Unit(); B.giveT = B.give = 0; car.Give(); sampled = false; lying = 0; ride.clear(); Patches(); } prev = view = Snap(); if (!B.on) UpdateWheels();
}
void Simulation::Tilt() { const double cy = car.yaw; const Proj& p = proj; pitch = std::atan(p.g * std::cos(cy - p.h) + p.bank * std::sin(p.h - cy)); rollRoad = std::atan(-p.bank * std::cos(cy - p.h) - p.g * std::sin(p.h - cy)); }
Pose Simulation::Snap() const { Pose o{car.x, car.y, car.z, car.yaw, pitch, rollRoad}; if (car.body.on) { o.full = true; o.q = car.body.q; } return o; }
void Simulation::AddHit(const Hit& h) { hits.push_back(h); if (hits.size() > 24) hits.erase(hits.begin()); }
bool Simulation::Free(const Edge& e, double s) { if (e.t == "none" || e.t == "cones" || e.t == "plastic" || e.t == "wood" || e.t == "hay") return true; for (double h : e.holes) if (std::fabs(h - s) < 3.4) return true; return false; }
bool Puddles::Load(const uint8_t* p, size_t size)
{
	for (Map* m : {&noise, &macro}) { int32_t n = 0; if (size < 4) return false; std::memcpy(&n, p, 4); const size_t k = size_t(n) * n * 3; if (n < 2 || (n & (n - 1)) || size < 4 + k) return false; m->n = n; m->d.assign(p + 4, p + 4 + k); p += 4 + k; size -= 4 + k; } return true;
}
void Puddles::Soften()
{
	Map a = noise; for (int l = 1; l <= 4 && a.n > 2; l++) { Map b; b.n = a.n / 2; b.d.resize(size_t(b.n) * b.n * 3); for (int j = 0; j < b.n; j++) for (int i = 0; i < b.n; i++) for (int c = 0; c < 3; c++) { int s = 2; for (int k = 0; k < 4; k++) s += a.d[(size_t(j * 2 + k / 2) * a.n + i * 2 + k % 2) * 3 + c]; b.d[(size_t(j) * b.n + i) * 3 + c] = uint8_t(s / 4); } a = b; if (l == 3) low3 = a; if (l == 4) low4 = a; }
}
double Puddles::Tap(const Map& t, double u, double v, int c)
{
	const int n = t.n, m = n - 1; const double x = (u - std::floor(u)) * n - 0.5, y = (v - std::floor(v)) * n - 0.5; const int i = int(std::floor(x)), j = int(std::floor(y)); const double f = x - i, g = y - j; const auto D = [&](int a, int b) { return double(t.d[size_t((b & m) * n + (a & m)) * 3 + c]); };
	return ((D(i, j) * (1 - f) + D(i + 1, j) * f) * (1 - g) + (D(i, j + 1) * (1 - f) + D(i + 1, j + 1) * f) * g) / 255;
}
double Puddles::At(double x, double z, double s, double d, double hw) const
{
	const double ad = std::fabs(d); if (ad > hw + 0.4 || !noise.n) return 0; const auto T = [this](double u, double v, int c) { return Tap(noise, u, v, c); };
	if (mud)
	{
		const double wv = (T(s * .0057, .13, 0) - .5) * 1.7, L1 = std::fabs(std::fabs(std::fabs(d + wv) - hw * .46) - .78), L2 = std::fabs(std::fabs(d - wv * .7 + .4) - .74), r1 = smooth(.40, .12, L1) * (.35 + 1.3 * smooth(.30, .66, T(s * .013, .41 + .1 * sgn(d), 1))), r2 = smooth(.34, .10, L2) * smooth(.42, .60, T(s * .019, .77, 0)) * .9;
		const double low = T(s * .011, .31, 2) * .6 + T(x * .045, z * .045, 1) * .4, wl = mix(-.150, -.034, smooth(.40, .62, low)); return smooth(0, .045, wl + .080 * std::max(r1, r2));
	}
	const double a = x * 0.045, b = z * 0.045, e = x * 0.31, f = z * 0.31, r = T(a, b, 0), B = T(a, b, 2); const bool soft = low4.n > 0; const auto F = [&](int c) { return soft ? (Tap(low3, e, f, c) + Tap(low4, e, f, c)) / 2 : T(e, f, c); }; const auto Z = [&](int c) { return soft ? Tap(low4, a, b, c) : T(a, b, c); }; const double wx = x + (F(0) - 0.5) * 1.5 + (Z(1) - 0.5) * 3, wz = z + (F(2) - 0.5) * 1.5 + (Z(2) - 0.5) * 3, m = Tap(macro, wx / 27, wz / 27, 0), m2 = Tap(macro, (0.6 * x - 0.8 * z) / 63, (0.8 * x + 0.6 * z) / 63, 0);
	const double tr = smooth(0.55, 0.1, std::fabs(std::fabs(ad - hw * 0.5) - 0.78)), low = m2 * 0.55 + m * 0.3 + B * 0.13 + r * 0.12 + tr * 0.12 + smooth(1.4, 0.3, std::fabs(ad - hw + 0.7)) * 0.07; return sat(smooth(-0.05, 0.15, low - (0.8 - 0.305 * wet)));
}
void Simulation::Real() { const std::string t = BaseOf(path.def.id); const char* V = t == "frost" ? "drift" : t == "mud" ? "clay" : t == "storm" || t == "neon" ? "wetgravel" : "gravel"; const char* F = t == "frost" ? "powder" : t == "mud" ? "mire" : t == "storm" ? "wetgrass" : t == "neon" ? "wetgravel" : t == "canyon" ? "sand" : "grass"; verge = SurfaceOf(V); field = SurfaceOf(F); Full(); }
/** Podłoże pod kołem i to, co opona zabiera z niego na następne metry. wet: kolej na wolniejsze odczyty kałuż i twardych miejsc. */
void Simulation::Under(int i, double dd, double hw, bool wet) {
	Wheel& w = car.wheels[i]; const int was = env.surf[i]; const int out = std::fabs(dd) > hw + 0.12 ? 1 : 0; const Surface* K = out ? (std::fabs(dd) < hw + 2.4 ? verge : field) : env.kind[i]; if (!out && (wet || was || !firm)) K = firm && verge ? firm->Under(w.x, w.z, proj.s, dd) : nullptr;
	env.surf[i] = out; env.kind[i] = K; w.firm = !out && K; if (!path.dip.empty()) w.dry = out ? 0 : path.Dry(proj.s); if (puddles && wet) w.water = w.firm ? 0 : puddles->At(w.x, w.z, proj.s, dd, hw) * (1 - w.dry); if (!verge) return;
	// nabieranie trwa mniej niż obrót koła, a oczyszczanie kilkanaście metrów; śnieg odpada najszybciej, woda trzyma się najdłużej
	const std::string& cover = path.def.theme.cover; const char from = air || !w.on ? 0 : w.water > 0.25 && !out && cover.empty() ? 'w' : !cover.empty() ? (w.firm ? 0 : cover[0]) : out ? 'd' : 0; const double ds = std::max(car.speed, std::fabs(w.omega) * car.spec->wheelR * 0.5) * kDt; if (ds < 1e-5) return;
	if (from) { if (w.what != from) w.carry *= 0.5; w.what = from; w.carry += (1 - w.carry) * std::min(1.0, ds / 1.4); } else if (w.carry > 0 && !air) { w.carry *= 1 - std::min(0.5, ds / (w.what == 'w' ? 17 : w.what == 's' ? 9 : w.what == 'm' ? 15 : 11)); if (w.carry < 0.012) w.carry = 0; }
}
void Simulation::UpdateWheels() {
	const CarSpec& S = *car.spec; const Proj& p = proj; const double sn = std::sin(car.yaw), cs = std::cos(car.yaw); const bool wet = pt++ % 6 == 0;
	for (int i = 0; i < 4; i++) { Wheel& w = car.wheels[i]; const double f = w.front ? S.a : -S.b, l = (w.left ? 1 : -1) * S.track * 0.5; w.x = car.x + f * sn + l * cs; w.z = car.z + f * cs - l * sn; const double dx = w.x - p.cx, dz = w.z - p.cz, d = dx * p.lx + dz * p.lz, al = dx * std::sin(p.h) + dz * std::cos(p.h), dd = d - 0.5 * p.k * al * al; w.d = dd; w.y = p.cy + p.g * al - p.bank * d; Under(i, dd, p.hw, wet); }
}
void Simulation::Leave(double vn, double px, double pz, double nx, double nz, double loss) {
	Car& c = car; off = true; offS = s; offT = 0; tick = 0; air = true; vy = std::min(2.2, 0.5 + vn * 0.09); c.vx += nx * vn * loss; c.vz += nz * vn * loss; double q = (pz - c.z) * nx - (px - c.x) * nz; if (q == 0) q = 1; c.r += sgn(q) * 0.5; scrape = 1; Hit h; h.v = vn; h.vt = c.speed; h.x = px; h.z = pz; h.y = proj.y; h.nx = nx; h.nz = nz; hits.push_back(h);
}
void Simulation::Drive() { off = true; offS = s; offT = 0; tick = 0; air = false; vy = 0; sf = sl = 0; }
void Simulation::Solids() {
	if (!world || world->solids.empty()) return; Car& c = car; if (--nearT < 0) { nearT = 3; world->Near(c.x, c.z, near); } if (near.empty()) return; std::vector<P2>& P = hull; Outline(c, P); const double R = c.spec->hullR, sn = std::sin(c.yaw), cs = std::cos(c.yaw);
	// wersja UE: liczy się wysokość podwozia w miejscu styku; na głazie, pniu albo dachu, na który auto spadło z góry, staje ono jak na ziemi, zamiast się w nim zapaść
	Chassis& B = c.body; double uf = 0, ul = 0; const bool lies = B.on && B.U().y < 0.6; if (B.on && !lies) { const V3 u = B.U(); uf = -(u.x * sn + u.z * cs) / u.y; ul = -(u.x * cs - u.z * sn) / u.y; } const double low = lies ? B.Low(0) - c.y : 0;
	const auto tip = [&](const Bite& b) { const double dx = b.px - c.x, dz = b.pz - c.z; if (B.on) return lies ? low : uf * (dx * sn + dz * cs) + ul * (dx * cs - dz * sn); return off ? sf * (dx * sn + dz * cs) + sl * (dx * cs - dz * sn) : 0.0; };
	const auto over = [&](const Solid& o, const Bite& b) { const double y = c.y + tip(b); if (B.on) return y > o.top - (std::find(ride.begin(), ride.end(), &o) != ride.end() ? 0.35 : 0.02) || (o.top - world->GroundAt(o.x, o.z) < 0.16 && o.kind != 't' && o.kind != 'p'); return std::find(ride.begin(), ride.end(), &o) != ride.end() ? y > o.top - 0.3 : std::min(y, world->GroundAt(b.px, b.pz) + (off ? std::max(0.0, c.y - gy) : 0.0)) > o.top; };
	std::vector<const Solid*> on; perch = -1e9;
	for (const Solid* o : near) {
		const double reach = R + (o->r ? o->r : hyp(o->hx, o->hz)); if ((!verge && c.y > o->top) || (c.x - o->x) * (c.x - o->x) + (c.z - o->z) * (c.z - o->z) > reach * reach) continue; Bite b; if (B.on && !lies && B.U().y < 0.97) { Outline(c, P, o->top); if (P.size() < 3) continue; } if (!BiteOf(P, *o, b)) continue; if (verge && over(*o, b)) { if (!o->soft && (o->kind == 'r' || o->kind == 's' || o->kind == 'b')) { on.push_back(o); perch = std::max(perch, o->top - tip(b)); } continue; }
		if (o->soft) { // młode drzewko kładzie się: zabiera trochę pędu, ale nie zatrzymuje rozpędzonego auta
			const double vn = -(c.vx * b.nx + c.vz * b.nz); if (vn <= 0) continue; if (time - o->lash > 1.2) { o->lash = time; if (vn > 1) { Hit h; h.o = o; h.v = std::min(2.0, vn * 0.2); h.x = b.px; h.z = b.pz; h.y = c.y; h.nx = b.nx; h.nz = b.nz; hits.push_back(h); } } if (time - o->lash < 0.4) { const double q = std::min(vn, 1500 * o->H / (c.m ? c.m : 1250) * kDt); c.vx += b.nx * q; c.vz += b.nz * q; } continue; }
		if (B.on) { const char k = o->kind; const double up = o->top - world->GroundAt(o->x, o->z); B.top = o->top; B.deep = b.d; B.lift = k == 'r' ? mix(0.5, 0.06, smooth(0.3, 1.0, up)) : 0; B.rub = k == 't' || k == 'p' ? 0.6 : k == 'b' ? 0.4 : k == 'r' ? mix(0.2, 0.5, smooth(0.3, 1.0, up)) : 0.5; B.arm = 0.12;
			// cienki pień poza podłużnicami rozcina błotnik i spycha auto w bok, zamiast zatrzymać je w miejscu
			if (o->r > 0 && o->r < 0.7) { const double lx = (o->x - c.x) * cs - (o->z - c.z) * sn, lz = (o->x - c.x) * sn + (o->z - c.z) * cs, w = 1.15 * smooth(0.3, 0.9, std::fabs(lx)) * smooth(1.2, 1.7, std::fabs(lz)); if (w > 0) { double nx = b.nx - sgn(lx) * cs * w, nz = b.nz + sgn(lx) * sn * w; const double l = hyp(nx, nz); b.nx = nx / l; b.nz = nz / l; B.rub *= 1 - 0.6 * std::min(1.0, w); } } }
		const double hit = c.Impulse(b.px, b.pz, b.nx, b.nz), d = verge ? std::min(std::max(0.0, b.d - B.give), std::max(0.0, hit) * kDt + 0.02) /* płynne wypychanie zamiast przeskoku */ : b.d; c.x += b.nx * d; c.z += b.nz * d; SLAD_(3, d); for (P2& p : P) { p[0] += b.nx * d; p[1] += b.nz * d; } B.Plain();
		if (hit > 0.35) { if (o->kind != 't') scrape = std::max(scrape, 0.5); Hit h; h.o = o; h.v = hit; h.x = b.px; h.z = b.pz; h.y = c.y; h.nx = b.nx; h.nz = b.nz; AddHit(h); }
	}
	if (!verge) return; ride.swap(on);
	// klin między dwiema bryłami: każda spycha auto w drugą, więc samo rozsuwanie wpuszczało je do środka; wtedy auto wraca na miejsce sprzed kroku i traci pęd
	const auto stuckIn = [&](Bite& w) { double deep = 0; for (const Solid* o : near) { Bite b; if (o->soft || hyp(c.x - o->x, c.z - o->z) > R + (o->r ? o->r : hyp(o->hx, o->hz))) continue; if (B.on && !lies && B.U().y < 0.97) Outline(c, P, o->top); if (!BiteOf(P, *o, b) || over(*o, b)) continue; if (b.d > deep) { deep = b.d; w = b; } } return deep; };
	Bite w; const double deep = stuckIn(w); if (was && deep > B.give + 0.05 && hyp(c.x - wasX, c.z - wasZ) < 0.6) {
		const double x = c.x, z = c.z, yaw = c.yaw; SLAD_(4, hyp(c.x - wasX, c.z - wasZ)); c.x = wasX; c.z = wasZ; c.yaw = wasYaw; Outline(c, P); Bite q; if (deep <= stuckIn(q) + 1e-4) { c.x = x; c.z = z; c.yaw = yaw; } // wychodzi z bryły: tak wolno zawsze, na przykład po wylądowaniu na skale
		else { const double V = hyp(c.vx, c.vz); if (V > 0.05) { const double nx = -c.vx / V, nz = -c.vz / V, hit = c.Impulse(w.px, w.pz, nx, nz); if (hit > 0.35) { Hit h; h.v = hit; h.x = w.px; h.z = w.pz; h.y = c.y; h.nx = nx; h.nz = nz; AddHit(h); } } c.r *= 0.9; } }
	wasX = c.x; wasZ = c.z; wasYaw = c.yaw; was = true;
}
/** Betonowe zapory: każda jest osobną bryłą, którą auto przesuwa i obraca. */
void Simulation::Concrete(double S) {
	Car& c = car; static const EdgeKind K = *EdgeOf("blocks"); heavy.clear(); side->Heavy(S, c.x, c.z, heavy); if (heavy.empty()) return; std::vector<P2>& P = hull; Outline(c, P); if (moving && (mvT -= kDt) <= 0) moving = false;
	for (const Solid& o : heavy) {
		Bite b; if (!BiteOf(P, o, b)) continue; const double nx = b.nx, nz = b.nz, px = b.px, pz = b.pz, vn = -((c.vx + c.r * (pz - c.z)) * nx + (c.vz - c.r * (px - c.x)) * nz), vt = std::fabs(c.vx * -nz + c.vz * nx), q = c.body.on ? std::min(b.d, std::max(0.0, vn) * kDt + 0.0125) : std::min(b.d, 0.04); double hit = 0;
		if (moving) { const double v = mvV * (mvT / mvD), e = vn - v; if (e > 0) { c.vx += nx * e; c.vz += nz * e; } }
		else { if (c.body.on) { c.body.top = c.body.patch[0].At(px, pz) + 0.87; c.body.lift = 0.1; } hit = c.Impulse(px, pz, nx, nz, K.rest, K.fric); c.body.Plain(); if (vn > 2.2) { const double v = (vn * c.m) / (c.m + K.mass), d = std::min(2.2, (v * v) / (2 * 0.62 * kG)); if (d > 0.04) { c.vx -= nx * v * 0.8; c.vz -= nz * v * 0.8; side->Shove(S, px, pz, nx, nz, d); const double T = 0.18 + d * 0.16; moving = true; mvT = mvD = T; mvV = (2 * d) / T; } } }
		c.x += nx * q; c.z += nz * q; SLAD_(6, q); for (P2& p : P) { p[0] += nx * q; p[1] += nz * q; } if (hit > 0.35) { scrape = std::max(scrape, std::min(1.0, vt / 15)); Hit h; h.v = hit; h.vt = vt; h.x = px; h.z = pz; h.y = c.y; h.nx = nx; h.nz = nz; AddHit(h); }
	}
}
void Simulation::Rip(int side, double lim) {
	Car& c = car; const Proj& p = proj; std::vector<P2>& P = hull; Outline(c, P); const double sh = std::sin(p.h), ch = std::cos(p.h); const auto at = [&](const P2& q) { const double dx = q[0] - c.x, dz = q[1] - c.z, a = dx * sh + dz * ch; return P2{(p.d + dx * p.lx + dz * p.lz - 0.5 * p.k * a * a) * side - lim, a}; };
	for (size_t i = 0; i < P.size(); i++) {
		const P2 a = P[i], b = P[(i + 1) % P.size()], A = at(a), B = at(b); if (A[0] * B[0] >= 0) continue; const double t = A[0] / (A[0] - B[0]), al = A[1] + (B[1] - A[1]) * t, S = p.s + al; Edge& e = world->EdgeAt(S, side); if (Free(e, S) || (this->side && e.t == "blocks")) continue;
		const double x = a[0] + (b[0] - a[0]) * t, z = a[1] + (b[1] - a[1]) * t, g = sgn(al) ? sgn(al) : 1; const EdgeKind* K = EdgeOf(e.t);
		if (K && K->breakV && c.speed > 5) { const double H = S + g * 1.2; e.holes.push_back(H); tears.push_back({H, x + g * 1.2 * sh, z + g * 1.2 * ch, -p.lx * side, -p.lz * side, side, e.t}); if (this->side) this->side->Broke(tears.back()); c.vx *= 0.95; c.vz *= 0.95; Hit h; h.v = 3; h.vt = c.speed; h.x = x; h.z = z; h.y = p.y; h.nx = -p.lx * side; h.nz = -p.lz * side; AddHit(h); return; }
		const double nx = -g * sh, nz = -g * ch, hit = c.Impulse(x, z, nx, nz); c.x += nx * 0.03; c.z += nz * 0.03; SLAD_(7, 0.03); if (hit > 0.35) { Hit h; h.v = hit; h.x = x; h.z = z; h.y = p.y; h.nx = nx; h.nz = nz; AddHit(h); }
	}
}
void Simulation::StepOff(const Input& in) {
	Car& c = car; Proj& p = proj; const double dt = kDt, sn = std::sin(c.yaw), cs = std::cos(c.yaw); const CarSpec& S = *c.spec; offT += dt; scrape *= 0.985; clearL = clearR = 9; p = path.Project(c.x, c.z, offS); s = offS; World& W = *world;
	if (tick++ % 4 == 0) {
		const auto g = [&](double f, double l) { return W.GroundAt(c.x + sn * f + cs * l, c.z + cs * f - sn * l); }; const double a = g(1.3, 0), b = g(-1.3, 0), l = g(0, 0.8), q = g(0, -0.8); sf = clampd((a - b) / 2.6, -2.5, 2.5); sl = clampd((l - q) / 1.6, -2.5, 2.5); gy = (a + b + l + q) / 4;
		const double F = S.a + 0.85, B = S.b + 0.85, up = g(F, 0) - gy - sf * F - 0.12, ub = g(-B, 0) - gy + sf * B - 0.12; if (up > 0) { sf += (up * 0.5) / F; gy += up * 0.5; } if (ub > 0) { sf -= (ub * 0.5) / B; gy += ub * 0.5; }
	}
	Solids(); if (this->side && (verge || W.EdgeAt(s, p.d > 0 ? 1 : -1).t == "blocks")) Concrete(s); // w wersji UE kostka zatrzymuje też tuż za końcem swojego odcinka
	const double gx = sf * sn + sl * cs, gz = sf * cs - sl * sn, climb = c.vx * gx + c.vz * gz; gy += climb * dt; vy -= kG * dt; c.y += vy * dt; const double gy = std::max(this->gy, verge ? perch : -1e9);
	if (c.y <= gy) {
		const double slam = climb - vy; if (air && slam > 2.5) { Hit h; h.v = std::min(12.0, slam * 0.8); h.x = c.x; h.z = c.z; h.y = gy; hits.push_back(h); const double k = clampd(1 - slam * 0.03, 0.55, 1); c.vx *= k; c.vz *= k; c.r *= 0.6; }
		c.y = gy; vy = climb; air = false; const Surface* K = std::fabs(p.d) < p.hw + 2.4 ? verge : field; env.kind.fill(K); const double q = 1 + gx * gx + gz * gz; env.gx = gx / q; env.gz = gz / q; env.surf.fill(1); c.Step(in, &env); const double d = 1 - (K ? K->drag + K->dragV * c.speed : 0.32 + 0.05 * c.speed) * dt; c.vx *= d; c.vz *= d;
	} else if (c.y - gy > 0.06) {
		air = true; c.x += c.vx * dt; c.z += c.vz * dt; c.yaw = std::atan2(std::sin(c.yaw + c.r * dt), std::cos(c.yaw + c.r * dt)); c.speed = hyp(c.vx, c.vz); for (Wheel& w : c.wheels) { w.slip = w.slideV = w.fx = w.fy = 0; w.surf = 1; }
	} else { env.surf.fill(1); env.kind.fill(field); c.Step(in, &env); }
	const double k = std::min(1.0, dt * 11); if (air) pitch = std::max(-0.95, pitch - 0.45 * dt); else { pitch = mix(pitch, std::atan(sf), k); rollRoad = mix(rollRoad, std::atan(sl), k); }
	for (Wheel& w : c.wheels) { const double f = w.front ? S.a : -S.b, l = (w.left ? 1 : -1) * S.track * 0.5; w.x = c.x + f * sn + l * cs; w.z = c.z + f * cs - l * sn; w.y = c.y + sf * f + sl * l; w.d = 99; }
	if (!std::isfinite(c.x + c.y + c.vx + c.r)) { Place(offS); return; }
	const int side = p.d > 0 ? 1 : -1; const double lim = p.hw + path.Shoulder(p.s, side);
	if (!air && offT > 0.4 && std::fabs(p.d) > lim && std::fabs(p.d) < lim + 3.2 && c.y < p.y + 0.7 && c.y > p.y - 1.2) { // cała bariera zatrzymuje też auto wracające z zewnątrz
		double m = 1e300, al = 0; P2 at{}; Outline(c, hull); for (const P2& q : hull) { const double dx = q[0] - c.x, dz = q[1] - c.z, a = dx * std::sin(p.h) + dz * std::cos(p.h), d = (p.d + dx * p.lx + dz * p.lz - 0.5 * p.k * a * a) * side; if (d < m) { m = d; at = q; al = a; } }
		const double deep = lim + 0.2 - m; if (deep > 0) { const Edge& e = W.EdgeAt(p.s + al, side); if (!(this->side && e.t == "blocks") && !Free(e, p.s + al) && !Free(e, p.s)) { const double nx = p.lx * side, nz = p.lz * side, q = std::min(deep, 0.05); c.Impulse(at[0], at[1], nx, nz); c.x += nx * q; c.z += nz * q; } }
	}
	if (std::fabs(std::fabs(p.d) - lim) < 2.6 && std::fabs(c.y - p.y) < 0.8) Rip(side, lim);
	if (offT > 0.3 && !air && std::fabs(p.s - offS) < 120 && std::fabs(p.d) < p.hw + path.Shoulder(p.s, side) - 0.3 && std::fabs(c.y - p.y) < 0.7) { off = false; s = p.s; vy = 0; }
	time += dt;
}
/** Boczny podmuch spycha auto i lekko obraca je przodem z wiatrem; siła rośnie z prędkością auta, jak w opływie nadwozia. */
void Simulation::Wind() {
	const Breeze& w = *breeze; Car& c = car; if (breath++ % 24 == 0) shade = world ? w.Lee(*world, s, c.x, c.z) : 1; lee += (shade - lee) * kDt * 1.5; blow = w.Speed(c.x, c.z) * lee; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), wf = blow * (w.dx * sn + w.dz * cs), wl = blow * (w.dx * cs - w.dz * sn), v = c.vx * sn + c.vz * cs, q = hyp(wf - v, wl), k = 1250 / (c.m ? c.m : 1250) * smooth(1.5, 9, c.speed);
	push = 0.0012 * q * wl * k; const double f = 0.00045 * (q * (wf - v) + std::fabs(v) * v) * k; c.vx += (cs * push + sn * f) * kDt; c.vz += (-sn * push + cs * f) * kDt; c.r += push * 0.15 * kDt;
}
void Simulation::Step(const Input& in) {
	if (car.body.on) { StepBody(in); return; }
	if (breeze) Wind();
	if (off) { StepOff(in); return; }
	Car& c = car; Proj& p = proj; p = path.Project(c.x, c.z, s); s = p.s; env.gx = p.g * std::sin(p.h) - p.bank * p.lx; env.gz = p.g * std::cos(p.h) - p.bank * p.lz; UpdateWheels(); c.Step(in, &env);
	const double sn = std::sin(c.yaw), cs = std::cos(c.yaw); scrape *= 0.985; clearL = clearR = 9; bool open = false, wall = false; double wallS = 0; static const EdgeKind HARD = *EdgeOf("hard");
	for (int side : {1, -1}) {
		const double wx = p.lx * side, wz = p.lz * side, u = wx * cs - wz * sn, w = wx * sn + wz * cs; double far[3] = {-1e9, -1e9, -1e9}; const P2* pt[3] = {}; for (const P2& v : c.spec->hull) { const int g = v[1] > 0.5 ? 0 : v[1] < -0.5 ? 1 : 2; const double r = v[0] * u + v[1] * w; if (r > far[g]) { far[g] = r; pt[g] = &v; } }
		const int G = p.k * side > 0.007 && std::fabs(u) > 0.8 ? 3 : 2;
		for (int g = 0; g < G; g++) {
			if (!pt[g]) continue; const P2& v = *pt[g]; const double px = c.x + v[1] * sn + v[0] * cs, pz = c.z + v[1] * cs - v[0] * sn; const Proj q = path.Project(px, pz, s); const double lim = q.hw + path.Shoulder(q.s, side); double gap = lim - q.d * side;
			Edge* e = gap < 4 && world ? &world->EdgeAt(q.s, side) : nullptr; if (gap < 0.6) open = true; if (e && Free(*e, q.s)) { if (p.d * side > lim + 0.15) { Drive(); return; } continue; }
			if (e && this->side && e->t == "blocks") { if (gap < 1.4) { wall = true; wallS = q.s; } if (p.d * side > lim + 0.3) { Drive(); return; } double& cl = side > 0 ? clearL : clearR; cl = std::min(cl, gap + pushed(*e, q.s)); continue; }
			const EdgeKind* ek = e ? EdgeOf(e->t) : nullptr; const EdgeKind& K = ek ? *ek : HARD; if (e) gap += pushed(*e, q.s); if (side > 0) clearL = std::min(clearL, gap); else clearR = std::min(clearR, gap);
			if (gap < 0) {
				const double nx = -side * q.lx, nz = -side * q.lz, vn = -((c.vx + c.r * (pz - c.z)) * nx + (c.vz - c.r * (px - c.x)) * nz), B = ek ? ek->breakV : 0;
				if (B && vn > 1.6) { const double k = vn / B; if (vn > 3) e->dmg += k * k * 0.6; if (vn > B || e->dmg > 1) { e->holes.push_back(q.s); tears.push_back({q.s, px, pz, nx, nz, side, e->t}); if (this->side) this->side->Broke(tears.back()); Leave(vn, px, pz, nx, nz, K.loss); return; } if (this->side && e->t == "metal") this->side->Bend(q.s, px, pz, nx, nz, std::min(0.7, k * k * 0.75)); }
				const double vt = std::fabs(c.vx * -nz + c.vz * nx), hit = c.Impulse(px, pz, nx, nz, K.rest, K.fric); Hit h; h.v = hit; h.vt = vt; h.x = px; h.z = pz; h.y = q.y; h.nx = nx; h.nz = nz;
				if (K.mass && vn > 2.2 && world) { const double V = (vn * c.m) / (c.m + K.mass), d = std::min(2.2, (V * V) / (2 * 0.62 * kG)); if (d > 0.04) { e->push.push_back({q.s, pushed(*e, q.s) + d}); if (e->push.size() > 24) e->push.erase(e->push.begin()); c.vx -= nx * V * 0.8; c.vz -= nz * V * 0.8; hits.push_back(h); break; } }
				const double m = gap < -0.35 ? 0.05 : -gap; c.x += nx * m; c.z += nz * m; if (hit > 0.35) { scrape = std::max(scrape, std::min(1.0, vt / 15)); h.soft = e && (e->t == "bank" || e->t == "tyres" || e->t == "hay"); AddHit(h); }
			}
		}
	}
	if (wall || (verge && this->side)) Concrete(wall ? wallS : s);
	if (open) Solids(); // drzewo albo mur tuż za otwartym poboczem
	if (!std::isfinite(c.x + c.vx + c.r)) Place(s);
	c.y = p.y; Tilt(); time += kDt;
}
Pose Simulation::Update(double dt, Input& in, const std::function<void(double)>& onStep) {
	acc = std::min(acc + dt, 0.12); while (acc >= kDt) { prev = Snap(); Step(in); if (onStep) onStep(kDt); acc -= kDt; }
	if (car.body.on) return view = Between(prev, Snap(), acc / kDt); const double t = acc / kDt; const Car& c = car; view.x = mix(prev.x, c.x, t); view.y = mix(prev.y, c.y, t); view.z = mix(prev.z, c.z, t); double dy = c.yaw - prev.yaw; if (dy > kPi) dy -= kPi * 2; if (dy < -kPi) dy += kPi * 2; view.yaw = prev.yaw + dy * t; view.pitch = mix(prev.pitch, pitch, t); view.roll = mix(prev.roll, rollRoad, t); return view;
}
}
