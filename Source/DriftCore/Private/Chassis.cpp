// Pełna bryła auta, tylko w wersji UE: cztery zawieszenia, przechyły, wyskoki, dachowanie i uderzenia liczone w trzech wymiarach.
// Liczby dobrane do opisanych testów zderzeniowych (docs/port-ue5.md): bariera stalowa i betonowa przy 98 km/h i 25–26°, drzewo poza osią auta, dachowania.
#include "Drift/Car.h"
namespace drift {
static V3 unit(const V3& a) { const double l = a.Len(); return l > 1e-9 ? a * (1 / l) : V3{0, 1, 0}; }
static const double DROOP = -0.085, STOP = 0.085, SPIN = 14;

// ── bryła ──
V3 Chassis::Spin(const V3& t) const { const V3 a = q.Inv().Turn(t); return q.Turn({a.x / J.x, a.y / J.y, a.z / J.z}); }
void Chassis::Push(const V3& j, const V3& p) { v += j * (1 / m); w += Spin((p - x).Cross(j)); }
/** Uderzenie w punkcie p wzdłuż normalnej n: odbicie, tarcie i pełny obrót we wszystkich osiach. Zwraca prędkość zbliżania. bias: prędkość rozsuwania. */
double Chassis::Strike(const V3& p, const V3& n, double rest, double fric, double bias) {
	const V3 r = p - x, u = Vel(p); const double vn = u.Dot(n); if (vn >= bias) return 0;
	const V3 rn = r.Cross(n); const double kn = 1 / m + rn.Dot(Spin(rn)), j = std::min(most, (std::max(bias, -rest * vn) - vn) / kn); Push(n * j, p);
	V3 s = u - n * vn; s.y *= vert; const double l = s.Len(); if (l > 1e-6 && fric > 0) { const V3 t = s * (-1 / l), rt = r.Cross(t); const double kt = 1 / m + rt.Dot(Spin(rt)), now = std::max(0.0, -Vel(p).Dot(t)); Push(t * std::min(fric * j, now / kt), p); }
	return std::max(0.0, -vn);
}
void Chassis::Move(double dt) {
	const double W = w.Len(); if (W > SPIN) w = w * (SPIN / W); x += v * dt; const double a = std::min(W, SPIN) * dt; if (a > 1e-9) { q = Quat::Axis(w * (1 / w.Len()), a) * q; q.Unit(); }
	const V3 b = q.Inv().Turn(w), t{(J.y - J.z) * b.y * b.z / J.x, (J.z - J.x) * b.z * b.x / J.y, (J.x - J.y) * b.x * b.y / J.z}; w += q.Turn(t) * dt; // swobodny obrót nieokrągłej bryły
}
void Chassis::Angles(double& yaw, double& pitch, double& roll) const { const V3 f = F(); yaw = std::atan2(f.x, f.z); pitch = std::asin(clampd(f.y, -1, 1)); roll = std::atan2(L().y, U().y); }
Quat Chassis::Of(double yaw, double pitch, double roll) { return Quat::Axis({0, 1, 0}, yaw) * Quat::Axis({1, 0, 0}, -pitch) * Quat::Axis({0, 0, 1}, roll); }
double Chassis::Low(double wheelR) const { double y = 1e9; for (const V3& p : skin) y = std::min(y, At(p).y); const V3 u = U(); if (u.y > 0) y = std::min(y, O().y - 0.75 * std::fabs(L().y) - 1.25 * std::fabs(F().y)); (void)wheelR; return y; }

// ── most między bryłą a płaskimi liczbami auta ──
void Car::Full(bool bOn) {
	body.on = bOn; if (!bOn) return; Chassis& B = body; const auto& H = spec->hull; double x1 = 0, z0 = 0, z1 = 0; for (const P2& p : H) { x1 = std::max(x1, p[0]); z0 = std::min(z0, p[1]); z1 = std::max(z1, p[1]); }
	// punkty blachy, które mogą dotknąć ziemi: dolna krawędź, linia boków, słupki i dach
	B.skin.clear(); for (const P2& p : H) B.skin.push_back({p[0] * 0.94, B.clear + (std::fabs(p[1]) > std::min(spec->a, spec->b) + 0.45 ? 0.05 : 0.0), p[1] * 0.97}); for (const P2& p : H) B.skin.push_back({p[0] * 0.985, 0.68, p[1] * 0.98});
	for (double z : {-0.95, -0.35, 0.28}) for (double s : {1.0, -1.0}) B.skin.push_back({s * x1 * 0.62, B.roof - (z < -0.5 ? 0.07 : 0.0) - (z > 0 ? 0.03 : 0.0), z}); for (double s : {1.0, -1.0}) { B.skin.push_back({s * x1 * 0.76, 0.92, z1 * 0.42}); B.skin.push_back({s * x1 * 0.76, 0.94, z0 * 0.78}); }
	Set(0, 0);
}
/** Stawia bryłę tam, gdzie płaskie auto, z podanym pochyleniem; zawieszenie jest w spoczynku. */
void Car::Set(double pitch, double roll) {
	Chassis& B = body; if (!B.on) return; B.m = m; B.h = cg; B.J = {Iz * 0.94, Iz, Iz * 0.27}; B.q = Chassis::Of(yaw, pitch, roll); const V3 f = B.F(); const double V = vx * std::sin(yaw) + vz * std::cos(yaw); B.v = {vx, V * f.y / std::max(0.2, std::sqrt(1 - f.y * f.y)), vz}; B.w = B.U() * r; B.x = V3{x, y, z} + B.U() * B.h; B.wheels = 4; B.Plain(); B.giveT = B.give = 0; daze = 0;
	for (Wheel& q : wheels) { q.travel = 0; q.on = true; } gave.x = x; gave.y = y; gave.z = z; gave.yaw = yaw; gave.vx = vx; gave.vz = vz; gave.r = r;
}
void Car::Take() {
	Chassis& B = body; if (!B.on) return; B.x += V3{x - gave.x, y - gave.y, z - gave.z}; if (const double t = wrapPi(yaw - gave.yaw); std::fabs(t) > 1e-12) { const Quat k = Quat::Axis({0, 1, 0}, t); B.q = k * B.q; B.q.Unit(); B.w = k.Turn(B.w); B.x = V3{x, y, z} + B.U() * B.h; }
	const V3 d{vx - gave.vx, 0, vz - gave.vz}; B.v += d; if (const double k = d.Len(); k > 0.25 && k < 9) B.w += B.Spin(V3{0, -0.06, 0}.Cross(d * B.m)); // potrącona rzecz ciągnie auto poniżej środka masy
	B.w.y += r - gave.r; gave.x = x; gave.y = y; gave.z = z; gave.yaw = yaw; gave.vx = vx; gave.vz = vz; gave.r = r;
}
void Car::Give() { const Chassis& B = body; if (!B.on) return; const V3 o = B.O(); double p, l; B.Angles(yaw, p, l); x = o.x; y = o.y; z = o.z; vx = B.v.x; vz = B.v.z; r = B.w.y; gave.x = x; gave.y = y; gave.z = z; gave.yaw = yaw; gave.vx = vx; gave.vz = vz; gave.r = r; }
/** Zderzenie z przeszkodą w miejscu (px, pz). Styk wypada tuż pod środkiem masy, a przy niskiej przeszkodzie na jej krawędzi, więc auto się o nią potyka. */
double Car::Knock(double px, double pz, double nx, double nz, double rest, double fric) {
	Take(); Chassis& B = body; const double y = std::min(B.top < B.x.y + 0.1 ? B.top - 0.12 : 1e9, B.x.y - B.arm); const V3 p{px, clampd(y, B.x.y - 0.42, B.x.y + 0.3), pz}, n = B.lift > 0 ? unit({nx, B.lift, nz}) : V3{nx, 0, nz}, u = B.Vel(p); const double vn = -u.Dot(n), flat = -(u.x * nx + u.z * nz); if (vn <= 0 && B.giveT <= 0) return 0;
	const bool fresh = B.giveT <= 0; if (B.most > 1e299 && fresh && vn > 4) { const double sn = std::sin(yaw), cs = std::cos(yaw); B.give = dmg ? (std::fabs(nx * sn + nz * cs) > 0.62 ? 1 : 0.6) * std::min(0.26, 0.03 + 0.26 * std::pow(Severity(vn), 0.62)) : 0.04; /* tyle, ile wgniecie się blacha w Damage::Hit */ B.giveA = vn * vn / (2 * B.give); B.giveT = 0.14; B.giveV = vn; }
	const double keep = B.most; if (B.giveT > 0 && B.deep < B.give && B.most > 1e299) { const V3 a = (p - B.x).Cross(n); B.most = B.giveA * kDt / (1 / B.m + a.Dot(B.Spin(a))); }
	// blacha pochłania prawie wszystko: odbicie maleje z prędkością do około jednej dziesiątej powyżej 25 km/h
	const auto E = [rest](double v) { return v < 0.4 ? 0 : rest * 0.6 * (1 + 2.2 * std::exp(-v / 2.5)); }; B.vert = 0.25; /* zgnieciony przód zsuwa się w dół, więc tył auta się podnosi */ B.Strike(p, n, E(vn), B.rub >= 0 ? B.rub : fric, B.giveT > 0 ? E(B.giveV) * B.giveV : 0); B.most = keep; B.vert = 1; Give(); return fresh || vn > 1.3 * B.giveA * 0.14 ? std::max(0.0, flat) : 0;
}

// ── krok jazdy ──
void Car::StepFull(const Input& in, const Env& env) {
	const double dt = kDt; const CarSpec& S = *spec; const Tune& T = tune; const Damage* D = dmg; const Level& H = Levels()[level]; const Ground& g = *road; Chassis& B = body; auto& w = wheels;
	if (daze > 0) daze -= dt; const double help = (level == 0 ? std::max(0.6, FEEL.ease) : level == 1 ? FEEL.ease : FEEL.help) * (1 - Loose()); // ile zostaje sił pomocniczych oryginału, których prawdziwe auto nie ma
	const V3 fw = B.F(), up = B.U(), lf = B.L(); V3 n; for (int i = 0; i < 4; i++) n += B.patch[i].n; n = unit(n); const V3 ahead = unit(fw - n * fw.Dot(n)), aside = n.Cross(ahead);
	const double Vf = B.v.Dot(ahead), Vl = B.v.Dot(aside), sp = hyp(Vf, Vl); speed = hyp(B.v.x, B.v.z); beta = sp > 1.5 ? std::atan2(Vl, std::fabs(Vf)) : 0; r = B.w.Dot(up);
	Drv q; Cockpit(q, in, Vf, Vl, sp, (level == 0 ? 9.5 : level == 1 ? 8 : 7) * FEEL.quick); const Assist& A = q.A;

	// ── zawieszenie: siła w każdym kole z ugięcia i jego szybkości ──
	const double mg = m * kG, wf = S.b / L, aero = 0.35 * T.aero * (D ? D->down : 1) * sp * sp, wn = S.rideHz * T.stiff, ze = std::min(0.9, S.rideDamp * (0.55 + 0.45 * T.stiff)); double d[4], vd[4]; V3 arm[4]; B.wheels = 0;
	for (int i = 0; i < 4; i++) {
		Wheel& k = w[i]; const Chassis::Patch& G = B.patch[i]; arm[i] = lf * ((k.left ? 1 : -1) * S.track * 0.5) + up * -B.h + fw * (k.front ? S.a : -S.b); const V3 P = B.x + arm[i]; const double flat = up.Dot(G.n);
		if (flat > 0.3) { d[i] = (G.At(P.x, P.z) - P.y) * G.n.y / flat; vd[i] = -(B.v + B.w.Cross(arm[i])).Dot(G.n) / flat; k.on = d[i] > DROOP && d[i] < 0.6; } else { d[i] = DROOP; vd[i] = 0; k.on = false; } k.gy = G.At(P.x, P.z); B.wheels += k.on;
	}
	for (int i = 0; i < 4; i++) {
		Wheel& k = w[i]; if (!k.on) { k.load = 0; k.travel += (DROOP - k.travel) * std::min(1.0, dt * 22); Hop(i, env.kind[i], sp, 0); continue; }
		const double F0 = mg * (k.front ? wf : 1 - wf) / 2, K = F0 * wn * wn / kG, c = 2 * ze * wn * F0 / kG, arb = K * (k.front ? 0.42 : 0.24) * (d[i] - std::max(d[i ^ 1], DROOP)); double N = F0 + K * std::min(d[i], STOP) + arb + clampd(c * vd[i] * (vd[i] > 0 ? 0.85 : 1.2), -1.3 * F0, 2.2 * F0);
		if (d[i] > STOP) N += K * 11 * (d[i] - STOP); k.load = clampd(N, 0, 11 * F0); k.travel = clampd(d[i], DROOP, 0.12); arm[i] += up * d[i]; Hop(i, env.kind[i], sp, 0);
	}
	Motor(q, in, Vf, sp);

	V3 F{0, -mg, 0}, M; const auto add = [&](const V3& f, const V3& at) { F += f; M += at.Cross(f); }; double bodyF = 0, bodyL = 0;
	for (int i = 0; i < 4; i++) {
		Wheel& k = w[i]; const Surface* K = env.kind[i]; const V3 N = B.patch[i].n, ft = unit(fw - N * fw.Dot(N)), lt = N.Cross(ft), V = B.v + B.w.Cross(arm[i]); const double vwf = V.Dot(ft), vwl = V.Dot(lt); double bx, by; Tyre(q, i, K, env.surf[i], vwf, vwl, sp, 0.26, 0.5, 0.0035, bx, by); if (!k.on) continue;
		// miękki grunt: koło jadące bokiem ryje i zbiera przed sobą wał ziemi, stąd potknięcia i dachowania poza drogą
		if (K && K->drag > 0) { const double dig = std::min(0.62, 0.045 * std::max(0.0, std::fabs(vwl) - 1.5)) * smooth(0.9, 1.5, k.load / (mg / 4)); by -= sgn(vwl) * dig * k.load; }
		add(N * k.load + ft * bx + lt * by, arm[i]); bodyF += bx; bodyL += by;
	}
	if (aero > 0) { add(up * (-aero * 0.45), fw * S.a); add(up * (-aero * 0.55), fw * -S.b); }

	// ── opory ──
	const double on = B.wheels / 4.0, dip = (w[0].water + w[1].water + w[2].water + w[3].water) / 4; double gRoll = 0, gPl = 0, soft = 0, softV = 0; for (int i = 0; i < 4; i++) { const Surface* K = env.kind[i]; if (!w[i].on) continue; gRoll += (K ? K->roll : g.roll) / 4; gPl += (K ? K->plough : g.plough) / 4; if (K) { soft += K->drag / 4; softV += K->dragV / 4; } }
	const double roll = m * (gRoll + gPl * std::fabs(Vl) + on * (dip * sp * 0.055 + (D ? D->rub : 0))) * sgn(Vf) * std::min(1.0, std::fabs(Vf)), df = 0.5 * 1.2 * S.cdA * (D ? D->drag : 1) * sp * Vf + roll, dl = 0.5 * 1.2 * S.cdA * 1.6 * sp * Vl; F += ahead * -df + aside * -dl; bodyF -= df; bodyL -= dl;
	if (soft > 0) add((ahead * Vf + aside * Vl) * (-m * (soft + softV * sp)), up * -B.h * 0.8);

	// ── asysta: tylko z kołami na ziemi, tym słabsza, im wyższy poziom ──
	if (sp > 3 && Vf > 0 && B.wheels > 2) {
		double Mz = Iz * in.handbrake * in.steer * 1.75 * help * T.handbrake * smooth(4, 11, sp) * smooth(70 * kDeg, 30 * kDeg, std::fabs(beta));
		const double grow = -r * sgn(beta), b = std::fabs(beta); if (grow > 0) Mz -= Iz * r * A.limit * 5.5 * smooth(34 * kDeg, 66 * kDeg, b);
		if (A.limit && b > 48 * kDeg) Mz += Iz * sgn(beta) * A.limit * 5.0 * smooth(48 * kDeg, 78 * kDeg, b);
		Mz -= Iz * r * (FEEL.damp * (1 - 0.7 * Loose()) + 0.13 * help + A.damp * 0.5 * smooth(0.06, 0.3, b) * (q.into ? 0.55 : 1));
		// rozdział momentu na koła: przód od razu idzie za kierownicą, a tył nie wyprzedza przodu. W drifcie i na ręcznym nie działa.
		{ const double hold = q.grippy * smooth(4, 9, sp) * smooth(16 * kDeg, 8 * kDeg, b) * (1 - 0.6 * Loose()), most = FEEL.swing * kG * muTrack * FEEL.front * T.grip / std::max(sp, 5.0), go = clampd(sp * std::tan(steer) / L, -most, most); if (hold > 0) Mz += Iz * FEEL.follow * hold * (go - r); }
		M += up * Mz;
		if (b > 12 * kDeg && q.thr > 0.3) { const double k = 1.7 * help * H.hold * std::min(1.0, muTrack * 1.15) * q.thr * smooth(12 * kDeg, 32 * kDeg, b) * smooth(65 * kDeg, 48 * kDeg, b) * smooth(4, 10, sp) * (0.6 + 0.4 * sat(A.caster)); F += (ahead * (Vf / sp) + aside * (Vl / sp)) * (k * m); }
	}
	ax = bodyF / m; ay = bodyL / m; B.v += F * (dt / m); B.w += B.Spin(M) * dt; if (sp < 0.4 && q.thr < 0.05 && B.wheels > 2) { const V3 a = n * B.v.Dot(n); B.v = a + (B.v - a) * 0.97; B.w = B.w - up * (B.w.Dot(up) * 0.05); }
	if (B.giveT > 0) B.giveT -= dt; else B.give = std::max(0.0, B.give - 0.45 * dt); B.Move(dt); vf = Vf; vl = Vl; Lean(in, ax, ay, sp);
}
}
