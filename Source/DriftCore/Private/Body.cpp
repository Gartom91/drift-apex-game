// Auto 3D na trasie (tylko wersja UE): ziemia pod kołami, blacha szorująca o grunt, bariery i dachowanie.
#include "Drift/Simulation.h"
namespace drift {
static bool within(const Solid& o, double x, double z) {
	if (o.r > 0 && !o.hull) return (x - o.x) * (x - o.x) + (z - o.z) * (z - o.z) < o.r * o.r;
	if (!o.hull) { const double dx = x - o.x, dz = z - o.z; return std::fabs(dx * o.c - dz * o.s) < o.hx && std::fabs(dx * o.s + dz * o.c) < o.hz; }
	double s = 0; for (int i = 0; i < o.hullN; i++) { const auto &a = o.hull[i], &b = o.hull[(i + 1) % o.hullN]; const double c = (b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0]); if (std::fabs(c) < 1e-9) continue; if (s != 0 && sgn(c) != s) return false; s = sgn(c); } return true;
}
Pose Between(const Pose& a, const Pose& b, double t) {
	Pose o; o.x = mix(a.x, b.x, t); o.y = mix(a.y, b.y, t); o.z = mix(a.z, b.z, t); o.yaw = a.yaw + wrapPi(b.yaw - a.yaw) * t; o.pitch = mix(a.pitch, b.pitch, t); o.roll = a.roll + wrapPi(b.roll - a.roll) * t;
	if (a.full && b.full) { const double k = a.q.x * b.q.x + a.q.y * b.q.y + a.q.z * b.q.z + a.q.w * b.q.w < 0 ? -1 : 1; o.full = true; o.q = {mix(a.q.x, b.q.x * k, t), mix(a.q.y, b.q.y * k, t), mix(a.q.z, b.q.z * k, t), mix(a.q.w, b.q.w * k, t)}; o.q.Unit(); } else if (b.full) { o.full = true; o.q = b.q; } return o;
}
void Simulation::Aim(double yaw, double v) {
	Car& c = car; if (!c.body.on) return; c.yaw = yaw; const double sn = std::sin(yaw), cs = std::cos(yaw); c.vx = sn * v; c.vz = cs * v; c.speed = v; c.r = 0; c.gear = v > 26 ? 4 : v > 18 ? 3 : v > 10 ? 2 : 1; for (Wheel& w : c.wheels) w.omega = v / c.spec->wheelR; Tilt();
	if (const int side = proj.d > 0 ? 1 : -1; world && std::fabs(proj.d) > proj.hw + path.Shoulder(proj.s, side) + 0.15) { off = true; offS = s; offT = 0; const auto G = [&](double x, double z) { return world->GroundAt(x, z); }; const double e = 1.2, f0 = G(c.x + sn * e, c.z + cs * e), f1 = G(c.x - sn * e, c.z - cs * e), l0 = G(c.x + cs * 0.75, c.z - sn * 0.75), l1 = G(c.x - cs * 0.75, c.z + sn * 0.75); c.y = std::max((f0 + f1) / 2, (l0 + l1) / 2); pitch = std::atan((f0 - f1) / (2 * e)); rollRoad = std::atan((l0 - l1) / 1.5); }
	c.Set(pitch, rollRoad); sampled = false; lying = 0; ride.clear(); was = false; Patches(); prev = view = Snap();
}
void Simulation::Full() { car.Full(true); car.Set(pitch, rollRoad); sampled = false; Patches(); }

/** Ziemia pod kołami, przodem i tyłem: na jezdni wprost z trasy, dalej z siatki terenu, a na głazie albo pniu, na który auto wjechało, z jego wierzchu. */
void Simulation::Patches() {
	Car& c = car; Chassis& B = c.body; const CarSpec& S = *c.spec; const Proj& p = proj; const V3 fw = B.F(), lf = B.L(), up = B.U(); const bool wet = pt++ % 6 == 0; turn++; const double sh = std::sin(p.h), ch = std::cos(p.h);
	for (int i = 0; i < 6; i++) {
		const double f = i < 2 ? S.a : i < 4 ? -S.b : i == 4 ? S.a + 0.85 : -S.b - 0.85, l = i < 4 ? (i % 2 ? -0.5 : 0.5) * S.track : 0; const V3 P = B.x + lf * l + up * -B.h + fw * f; const double dx = P.x - p.cx, dz = P.z - p.cz, d = dx * p.lx + dz * p.lz, al = dx * sh + dz * ch, dd = d - 0.5 * p.k * al * al;
		Chassis::Patch& G = base[i]; const bool road = !world || std::fabs(dd) <= p.hw + path.Shoulder(p.s, dd > 0 ? 1 : -1);
		if (road) { G.x = P.x; G.z = P.z; G.y = p.cy + p.g * al - p.bank * d; const V3 n{-(p.g * sh - p.bank * p.lx), 1, -(p.g * ch - p.bank * p.lz)}; G.n = n * (1 / n.Len()); }
		else if (!sampled || !rough[i] || turn % 3 == i % 3 || hyp(P.x - G.x, P.z - G.z) > 0.6) { const double e = 0.35, y = world->GroundAt(P.x, P.z), gx = clampd((world->GroundAt(P.x + e, P.z) - y) / e, -2.2, 2.2), gz = clampd((world->GroundAt(P.x, P.z + e) - y) / e, -2.2, 2.2); const V3 n{-gx, 1, -gz}; G = {P.x, P.z, y, n * (1 / n.Len())}; }
		rough[i] = !road; Chassis::Patch& Q = B.patch[i]; Q = G; for (const Solid* o : ride) if (within(*o, P.x, P.z) && o->top > G.At(P.x, P.z) && P.y > o->top - 0.4) Q = {P.x, P.z, o->top, {0, 1, 0}};
		if (i > 3) continue; Wheel& w = c.wheels[i]; w.x = P.x; w.z = P.z; w.y = Q.At(P.x, P.z); w.d = dd; Under(i, dd, p.hw, wet);
	}
	sampled = true; double y = 0; for (int i = 0; i < 4; i++) y += c.wheels[i].y / 4; gy = y;
}
/** Nadwozie o ziemię: dobicie podwozia, zarycie zderzakiem, ślizg na boku i na dachu. */
void Simulation::Skin() {
	Car& c = car; Chassis& B = c.body; const size_t N = c.spec->hull.size(); double worst = 0, slide = 0; size_t at = 0; V3 where;
	for (int it = 0; it < 2; it++) for (size_t k = 0; k < B.skin.size(); k++) {
		const V3 P = B.At(B.skin[k]); int b = 0; double m = 1e9; for (int i = 0; i < 6; i++) { const double q = (P.x - base[i].x) * (P.x - base[i].x) + (P.z - base[i].z) * (P.z - base[i].z); if (q < m) { m = q; b = i; } } double y = base[b].At(P.x, P.z); V3 n = base[b].n; if (P.y > y + 1.5) continue;
		if (rough[b] && m > 0.3 && P.y < y + 0.25) y = world->GroundAt(P.x, P.z); for (const Solid* o : ride) if (o->top > y && P.y > o->top - 0.45 && within(*o, P.x, P.z)) { y = o->top; n = {0, 1, 0}; }
		const double deep = (y - P.y) * n.y; if (deep <= 0) continue; const Surface* K = env.kind[b < 4 ? b : b == 4 ? 0 : 2]; const double mu = K ? clampd(K->grip * 0.95, 0.2, 0.62) : 0.44 * std::min(1.0, c.muTrack + 0.1); const V3 u = B.Vel(P);
		const double v = B.Strike(P, n, u.Dot(n) < -1 ? 0.12 : 0, mu, std::min(deep * 5, 1.2)); if (deep > 0.06) B.x += n * std::min(0.02, deep - 0.06); if (it) continue; if (v > worst) { worst = v; at = k; where = P; } slide = std::max(slide, (u - n * u.Dot(n)).Len());
	}
	// głaz albo pień między kołami podpiera podwozie, choć nie ma tam żadnego narożnika
	for (const Solid* o : ride) { const V3 u = B.U(), l = B.L(), f = B.F(); if (u.y < 0.5) break; const V3 r = V3{o->x, o->top, o->z} - B.O(); const double z0 = r.Dot(f), R = o->r > 0 ? o->r : hyp(o->hx, o->hz); double deep = 0; V3 P; for (int i = -1; i <= 1; i++) for (int j = -4; j <= 4; j++) { const double z = j * 0.45; if (std::fabs(z - z0) > R + 0.5) continue; const V3 Q = B.At({i * 0.62, B.clear, z}); if (o->top - Q.y > deep && within(*o, Q.x, Q.z)) { deep = o->top - Q.y; P = Q; } } if (deep <= 0 || deep > 0.75) continue; const double v = B.Strike(P, {0, 1, 0}, 0, 0.4, std::min(deep * 6, 1.5)); if (deep > 0.04) B.x.y += std::min(0.03, deep - 0.04); if (v > worst) { worst = v; at = 0; where = P; } }
	if (slide > 2) scrape = std::max(scrape, std::min(1.0, slide / 14)); if (worst < 1.6 || time - slammed < 0.12) return; slammed = time;
	Hit h; h.v = std::min(12.0, worst * 0.8); h.vt = slide; h.x = where.x; h.y = where.y; h.z = where.z; const V3& s = B.skin[at]; h.own = true; h.px = s.x; h.pz = s.z; h.roof = at >= 2 * N; if (!h.roof && B.U().y < 0.75) { if (std::fabs(s.z) > 1.6 && std::fabs(B.F().y) > 0.45) h.fz = -sgn(s.z); else h.fx = -sgn(s.x); } AddHit(h);
}
// ── bariery ──
static double tallOf(const std::string& t) { return t == "metal" ? 0.80 : t == "bank" ? 0.72 : t == "tyres" ? 0.95 : t == "wall" || t == "tunnel" ? 1e9 : t == "bridge" ? 1.0 : 0.87; }
/** Ile stalowa banda jest już wygięta w tym miejscu. */
static double sagOf(const Edge& e, double s) { double m = 0; for (const auto& p : e.push) { const double k = (p.s - s) / 2.4; if (std::fabs(k) < 2.5) m = std::max(m, p.d * std::exp(-k * k)); } return m; }
static double pushedOf(const Edge& e, double s) { double m = 0; for (const auto& p : e.push) if (std::fabs(p.s - s) < 1.5) m = std::max(m, p.d); return m; }
/** Ile auto może zostać przesunięte w jednym kroku, gdy zachodzi na coś twardego: to, co samo właśnie wjechało, i najwyżej 3 m/s ponad to, więc zamiast przeskoku widać wypychanie. */
static double ease(double deep, double vn) { return std::min(deep, std::max(0.0, vn) * kDt + 0.0125); }
double SAG = 0.74, YIELD = 84, RUB0 = 0.24, RUB1 = 0.34, ARM = 0.17, SPRING = 3.2; // banda ustępuje najwyżej 74 cm i hamuje auto w poprzek około 6 g, jak w teście MASH 3-10
void Simulation::Walls() {
	Car& c = car; Chassis& B = c.body; const Proj& p = proj; bool open = false, wall = false; double wallS = 0; clearL = clearR = 9; static const EdgeKind HARD = *EdgeOf("hard"); const double sh = std::sin(p.h), ch = std::cos(p.h); const bool tilted = B.U().y < 0.94; const size_t N = tilted ? B.skin.size() : 2 * c.spec->hull.size();
	for (int side : {1, -1}) {
		const double L0 = p.hw + path.Shoulder(p.s, side); if (world && p.d * side > L0 + 0.15) { open = true; continue; }
		const double wx = p.lx * side, wz = p.lz * side; double far[3] = {-1e9, -1e9, -1e9}; V3 pt[3]; std::vector<std::pair<double, V3>>& L = edge; L.clear(); std::array<int, 128> of{}; for (size_t k = 0; k < N; k++) { const V3 P = B.At(B.skin[k]); const double dx = P.x - p.cx, dz = P.z - p.cz, al = dx * sh + dz * ch, r = dx * wx + dz * wz - 0.5 * p.k * al * al * side; if (world && P.y > p.cy + p.g * al - p.bank * (dx * p.lx + dz * p.lz) + 1.0) continue; const int g = B.skin[k].z > 0.5 ? 0 : B.skin[k].z < -0.5 ? 1 : 2; of[L.size()] = g; L.push_back({r, P}); far[g] = std::max(far[g], r); }
		// styk na szerokości, na której blacha dolega do bariery: przód prostopadle do muru uderza środkiem, a nie jednym rogiem
		{ const double tol = 0.05 + 0.012 * std::max(0.0, c.vx * wx + c.vz * wz); double sw[3] = {}; for (size_t k = 0; k < L.size(); k++) { const int g = of[k]; const double w = smooth(far[g] - tol, far[g], L[k].first) + 1e-9; sw[g] += w; pt[g] += L[k].second * w; } for (int g = 0; g < 3; g++) if (sw[g] > 0) { pt[g] = pt[g] * (1 / sw[g]); const double q = far[g] - ((pt[g].x - p.cx) * wx + (pt[g].z - p.cz) * wz) - 0.0; if (q > 0 && q < 0.3) { pt[g].x += wx * q; pt[g].z += wz * q; } } }
		const int G = tilted || (p.k * side > 0.007 && std::fabs(wx * std::cos(c.yaw) - wz * std::sin(c.yaw)) > 0.8) ? 3 : 2;
		for (int g = 0; g < G; g++) {
			if (far[g] < -1e8) continue; const V3 P = pt[g]; const Proj q = path.Project(P.x, P.z, s); const double lim = q.hw + path.Shoulder(q.s, side); double gap = lim - q.d * side; Edge* e = gap < 4 && world ? &world->EdgeAt(q.s, side) : nullptr; if (gap < 0.6) open = true; if (e && Free(*e, q.s)) continue; double& cl = side > 0 ? clearL : clearR;
			if (e && this->side && e->t == "blocks") { if (gap < 1.4) { wall = true; wallS = q.s; } cl = std::min(cl, gap + pushedOf(*e, q.s)); continue; }
			const EdgeKind* ek = e ? EdgeOf(e->t) : nullptr; const EdgeKind& K = ek ? *ek : HARD; const std::string t = e ? e->t : ""; const bool rail = t == "metal"; const double sag = !e ? 0 : rail ? sagOf(*e, q.s) : pushedOf(*e, q.s); gap += sag; cl = std::min(cl, gap); if (gap >= 0) continue;
			const double tall = e ? tallOf(t) : 1e9; if (P.y > q.y + tall) continue; // przelatuje nad barierą
			const double nx = -side * q.lx, nz = -side * q.lz; const V3 u = B.Vel(P); const double vn = -(u.x * nx + u.z * nz), vt = std::fabs(c.vx * -nz + c.vz * nx); B.top = q.y + tall; Hit h; h.v = vn; h.vt = vt; h.x = P.x; h.z = P.z; h.y = q.y; h.nx = nx; h.nz = nz;
			const auto tear = [&] { e->holes.push_back(q.s); tears.push_back({q.s, P.x, P.z, nx, nz, side, e->t}); if (this->side) this->side->Broke(tears.back()); B.most = 1e300; B.lift = 0.06; B.rub = 0.1; const double k = K.loss; c.Take(); B.Push(V3{nx, 0.05, nz} * (c.m * std::max(0.0, vn) * k * 0.6), {P.x, B.x.y - 0.05, P.z}); c.Give(); B.Plain(); scrape = 1; AddHit(h); };
			if (rail && this->side) {
				// stalowa banda ugina się pod autem i zabiera mu pęd stopniowo; rozrywa się dopiero wtedy, gdy nie ma już dokąd ustąpić
				const double left = SAG - sag; if (left < 0.02 && vn > 3) { tear(); continue; } const bool gives = (vn > 2 || gap < -0.03) && left > 0.02; /* auto sunące wzdłuż wygiętej bandy ugina ją dalej, zamiast przeskoczyć na jej prosty odcinek */ if (gives) { const double d = sag + std::min(left, -gap); Edge::Push* near = nullptr; for (auto& o : e->push) if (std::fabs(o.s - q.s) < 0.7) near = &o; if (near) near->d = std::max(near->d, d); else { e->push.push_back({q.s, d}); if (e->push.size() > 40) e->push.erase(e->push.begin()); } if (d > bent + 0.04 || std::fabs(q.s - bentS) > 0.6) { bent = d; bentS = q.s; this->side->Bend(q.s, P.x + nx * d, P.z + nz * d, nx, nz, d); } B.most = c.m * YIELD * kDt * (0.45 + 0.55 * sat(d / 0.4)); }
				B.rub = RUB0 + RUB1 * smooth(2.5, 9, vn + sag * 12); B.arm = ARM; c.Impulse(P.x, P.z, nx, nz, K.rest, K.fric); B.Plain();
				// wygięta stal częściowo wraca i odpycha auto od bandy (w teście z 73 cm ugięcia zostało 48)
				if (const double out = SPRING * sag / 0.74; sag > 0.12 && -vn < out && vn < 1.2) { c.Take(); B.Push(V3{nx, 0, nz} * (c.m * std::min(16 * kDt, out + vn)), {mix(P.x, B.x.x, 0.55), B.x.y, mix(P.z, B.x.z, 0.55)}); c.Give(); } if (!gives) { const double m = ease(-gap, vn); c.x += nx * m; c.z += nz * m; SLAD_(0, m); } if (vn > 0.35) { scrape = std::max(scrape, std::min(1.0, vt / 15)); if (time - railT > 0.18 || vn > railV + 1) { railT = time; railV = vn; AddHit(h); } } continue;
			}
			if (const double Bk = ek ? ek->breakV * 1.55 : 0; Bk && vn > 1.6) { const double k = vn / Bk; if (vn > 3) e->dmg += k * k * 0.6; if (vn > Bk || e->dmg > 1) { tear(); continue; } }
			B.arm = 0.1; B.lift = t == "jersey" ? 0.16 : t == "bank" ? 0.2 : t == "stone" ? 0.05 : t == "tyres" ? 0.06 : 0; B.rub = t == "wall" ? 0.42 : t == "stone" ? 0.34 : t == "bank" ? 0.3 : t == "tyres" ? 0.5 : e ? 0.2 : K.fric; B.deep = -gap; const double hit = c.Impulse(P.x, P.z, nx, nz, K.rest, K.fric); B.Plain();
			const double in = std::max(0.0, -gap - B.give), m = ease(in, vn); c.x += nx * m; c.z += nz * m; SLAD_(1, m); if (hit > 0.35) { scrape = std::max(scrape, std::min(1.0, vt / 15)); h.v = hit; h.soft = t == "bank" || t == "tyres" || t == "hay"; AddHit(h); }
		}
	}
	if (world && off) {
		const int side = p.d > 0 ? 1 : -1; const double lim = p.hw + path.Shoulder(p.s, side); if (offT > 0.4 && std::fabs(p.d) > lim && std::fabs(p.d) < lim + 3.2 && c.y < p.y + 0.7 && c.y > p.y - 1.2) { // cała bariera zatrzymuje też auto wracające z zewnątrz
			double m = 1e300, al = 0; P2 at{}; Outline(c, hull); for (const P2& q : hull) { const double dx = q[0] - c.x, dz = q[1] - c.z, a = dx * sh + dz * ch, d = (p.d + dx * p.lx + dz * p.lz - 0.5 * p.k * a * a) * side; if (d < m) { m = d; at = q; al = a; } }
			const double deep = lim + 0.2 - m; if (deep > 0) { const Edge& e = world->EdgeAt(p.s + al, side); if (!(this->side && e.t == "blocks") && !Free(e, p.s + al) && !Free(e, p.s)) { const double nx = p.lx * side, nz = p.lz * side, q = std::min(deep, 0.05); c.Impulse(at[0], at[1], nx, nz); c.x += nx * q; c.z += nz * q; SLAD_(2, q); } } }
		if (std::fabs(std::fabs(p.d) - lim) < 2.6 && std::fabs(c.y - p.y) < 0.8) Rip(side, lim);
	}
	if (wall || (verge && this->side)) Concrete(wall ? wallS : s); (void)open; Solids();
}
void Simulation::StepBody(const Input& in) {
	Car& c = car; Chassis& B = c.body; Proj& p = proj; const double dt = kDt; if (breeze) Wind(); c.Take(); if (!std::isfinite(B.x.x + B.x.y + B.x.z + B.v.x + B.v.y + B.v.z + B.w.x + B.w.y + B.w.z + B.q.w)) { SLAD_(5, 1); Place(off ? offS : s); return; }
	p = path.Project(c.x, c.z, off ? offS : s); scrape *= 0.985; if (off) { offT += dt; s = offS; } else s = p.s; const bool flew = B.wheels == 0; const double drop = B.v.y;
	Patches(); c.StepFull(in, env); Skin(); c.Give(); Walls(); c.Take(); c.Give();
	if (flew && B.wheels > 0) { V3 n; for (int i = 0; i < 4; i++) n += B.patch[i].n * 0.25; if (const double slam = -V3{B.v.x, drop, B.v.z}.Dot(n); slam > 2.5 && time - slammed > 0.12) { slammed = time; Hit h; h.v = std::min(12.0, slam * 0.8); h.x = c.x; h.z = c.z; h.y = gy; AddHit(h); } }
	// ratunek, gdyby auto mimo wszystko znalazło się pod ziemią
	if (const double g = world ? gy : p.y; B.x.y < g - 0.35) { B.x.y = g + B.h; B.v.y = std::max(0.0, B.v.y); c.Give(); sampled = false; }
	air = B.wheels == 0 && B.Low(0) > gy + 0.05; vy = B.v.y; double yw; B.Angles(yw, pitch, rollRoad); lying = B.U().y < 0.45 && c.speed < 2.5 && B.w.Len() < 1.5 ? lying + dt : 0; time += dt;
	if (!world) return; const int side = p.d > 0 ? 1 : -1; const double lim = p.hw + path.Shoulder(p.s, side);
	if (!off && std::fabs(p.d) > lim + 0.15) { off = true; offS = s; offT = 0; }
	else if (off && offT > 0.3 && B.wheels > 0 && std::fabs(p.s - offS) < 120 && std::fabs(p.d) < lim - 0.3 && std::fabs(c.y - p.y) < 0.7) { off = false; s = p.s; }
}
}
