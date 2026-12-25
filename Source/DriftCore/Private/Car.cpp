#include "Drift/Car.h"
namespace drift {
static double tireHeat(double t) { return 0.94 + 0.06 * smooth(25, 75, t) - 0.09 * smooth(125, 210, t); }
static double roadBump(double x, double z, int gravel) { return (std::sin(x * 2.1 + z * 1.3) * std::sin(z * 2.7 - x * 0.8) + 0.5 * std::sin(x * 5.3 - z * 4.1)) * (gravel ? 0.011 : 0.0028); }
static double tireCurve(double r, double slide) { return r <= 1 ? r * (1.5 - 0.5 * r * r) : slide + (1 - slide) / (1 + 0.55 * (r - 1) * (r - 1)); }
static double aqua(double w, double v) { return 1 - w * (0.12 + 0.5 * smooth(11, 25, v)); }
/** Strojenie jazdy w wersji UE, dobrane próbą „zwrot” (Tools/zderzenia_main.cpp): 0 chwyt przodu, 1–2 ile zabiera kałuża wolno i szybko, 3 chwyt tyłu w drifcie, 4 dodatkowy chwyt tyłu poza driftem, 5 chwyt mokrej drogi, 6 tłumienie obrotu, 7 wyczucie gazu na wprost, 8 pomoc przy obracaniu ręcznym na poziomie TRUDNYM. */
Feel FEEL;
static const double PEAK_KAPPA = 0.12, PEAK_F = 8.0 * kDeg, PEAK_R = 9.5 * kDeg, PEAK_STICK = 7.2 * kDeg;

Car::Car(const CarSpec& s, const Tune& t, int a) : spec(&s), road(&GroundOf("dry")), assist(a) {
	for (int i = 0; i < 4; i++) { wheels[i].front = i < 2; wheels[i].left = i % 2 == 0; }
	Configure(s, t); Reset(0, 0, 0);
}
void Car::Configure(const CarSpec& s, const Tune& t) {
	spec = &s; tune = t; m = s.mass * t.weight; Iz = m * s.inertia * s.a * s.b * 0.98; L = s.a + s.b; lock = s.lock * kDeg * t.lock; Iw = 1.5; cg = s.cg + t.height * 0.5;
}
void Car::Reset(double X, double Z, double Yaw, double v) {
	x = X; z = Z; y = 0; yaw = Yaw; vx = std::sin(Yaw) * v; vz = std::cos(Yaw) * v; r = steer = steerIn = tx = ty = dtx = dty = ax = ay = 0; rpm = spec->idle; gear = v > 14 ? 2 : 1; shiftT = surge = fly = 0; shiftDir = 0; sinceShift = 1; throttle = brake = handbrake = beta = 0; speed = v; limiter = false; clutch = 1; stopT = boost = 0; discT = 20; vf = v; vl = want = wantT = 0;
	for (Wheel& w : wheels) { w.omega = v / spec->wheelR; w.slip = w.slideV = w.fx = w.fy = 0; w.temp = 70; w.carry = 0; w.firm = false; w.hot = w.lay = w.water = w.lag = w.bump = w.bv = 0; }
}
double Car::TorqueAt(double q) const {
	const auto& c = spec->torque; if (q <= c[0][0]) return c[0][1];
	for (size_t i = 1; i < c.size(); i++) if (q <= c[i][0]) return mix(c[i - 1][1], c[i][1], (q - c[i - 1][0]) / (c[i][0] - c[i - 1][0]));
	return c.back()[1] * 0.5;
}
double Car::Ratio(int g) const { return (g < 0 ? -3.2 : g == 0 ? 0 : spec->gears[g - 1]) * spec->final; }
bool Car::Shift(int dir) {
	const int g = std::max(1, std::min(static_cast<int>(spec->gears.size()), gear + dir)); if (gear < 0 || g == gear || shiftT > 0) return false;
	if (dir < 0) { const double q = (speed / spec->wheelR) * Ratio(g) * 9.549; if (q > spec->redline * 1.04) return false; }
	// wersja UE: skrzynia sekwencyjna, bieg wchodzi dwa razy szybciej, a po dopięciu auto dostaje kopa
	if (body.on && dir > 0 && throttle > 0.4) { surge = 0.12; fly = std::max(0.0, rpm * (1 - spec->gears[g - 1] / spec->gears[gear - 1])); }
	gear = g; shiftT = body.on ? (dir > 0 ? 0.06 : 0.075) : 0.13; shiftDir = dir; sinceShift = 0; return true;
}
void Car::Autobox() {
	const CarSpec& S = *spec; sinceShift += kDt; const bool ue = body.on; if (gear < 1 || shiftT > 0 || sinceShift < (ue ? 0.18 : 0.38)) return;
	const double ground = (std::max(speed, 0.0) / S.wheelR) * 9.549; const bool drifting = std::fabs(beta) > 0.2 && speed > 7;
	if (rpm > S.redline * (ue ? 0.975 : 0.965) && gear < static_cast<int>(S.gears.size())) { const double next = ground * Ratio(gear + 1); if (next > S.redline * (drifting ? 0.6 : 0.42)) { Shift(1); return; } }
	if (gear > 1) { const double lower = ground * Ratio(gear - 1), th = drifting ? 0.74 : ue ? std::max(mix(0.5, 0.77, throttle), brake > 0.3 ? 0.68 : 0.0) /* przy hamowaniu redukuje od razu, żeby na wyjściu z zakrętu była moc */ : mix(0.5, 0.74, throttle); if (lower < S.redline * th && !(ue && shiftDir > 0 && sinceShift < 0.7)) Shift(-1); }
}
// ── wspólne części kroku: wersja płaska (jak w oryginale) i pełna bryła (Chassis.cpp) ──
/** Przyczepność czy drift, bieg i skręt kół z samoczynną kontrą. Vf, Vl: prędkość wzdłuż i w bok auta. */
void Car::Cockpit(Drv& q, const Input& in, double Vf, double Vl, double sp, double quick) {
	const double dt = kDt; const CarSpec& S = *spec; auto& w = wheels; const Ground& g = *road; const Level& H = Levels()[level]; q.A = Assists()[assist]; Assist& A = q.A; if (!assist) { A.caster = H.offCaster; A.damp = H.offDamp; } if (body.on && daze > 0) { const double k = 1 - Loose(); A.limit *= k; A.damp *= k; A.caster *= 0.35 + 0.65 * k; }
	{ const double b = std::fabs(beta); if ((in.handbrake > 0.3 && sp > 4) || b > (g.loose ? 30 : 17) * kDeg) { want = std::min(1.0, want + dt * 14); wantT = 0.5; } else if (b > 9 * kDeg && want > 0.5 && !(body.on && in.throttle < 0.25 && !g.loose)) wantT = 0.5; else { wantT -= dt * (body.on && in.throttle < 0.25 ? 2.6 /* noga z gazu kończy drift */ : std::fabs(r) > 0.4 ? 0.7 : 1.6); if (wantT <= 0) want = std::max(0.0, want - dt * 2.5); } }
	q.grippy = 1 - want; const double over0 = std::max(w[2].slip, w[3].slip), side = std::max(smooth(0.2, 0.5, std::max(std::fabs(w[2].lag), std::fabs(w[3].lag))), smooth(0.15, 0.6, std::fabs(in.steer))) * smooth(3, 7, sp);
	q.tame = 1 - H.feel * q.grippy * (body.on ? FEEL.cut * mix(side, 1, FEEL.gas) * smooth(FEEL.from, FEEL.to, over0) : side * smooth(0.68, 1.02, over0));

	// ── wsteczny / hamulec ──
	double &thr = q.thr, &brk = q.brk; thr = in.throttle; brk = in.brake;
	if (gear > 0 && brk > 0.1 && thr < 0.1 && sp < 0.8) { stopT += dt; if (stopT > 0.18) gear = -1; } else if (gear > 0) stopT = 0;
	if (gear < 0) { if (thr > 0.1 && Vf > -1.0) { gear = 1; stopT = 0; } else std::swap(thr, brk); }
	if (automatic) Autobox();
	if (shiftT > 0) shiftT -= dt;

	// ── skręt: polecenie gracza + samoczynna kontra ──
	const double sv = std::max(sp, 3.0), betaR = sp > 3 && Vf > 0 ? std::atan2(Vl - S.b * r, std::max(Vf, 1.5)) : 0, dz = sgn(betaR) * std::max(0.0, std::fabs(betaR) - 3 * kDeg) * smooth(3, 8, sp), grip = 12.5 * muTrack;
	double theta = std::min(lock, std::atan((L * grip) / (sv * sv)) + mix(13, 8.6, A.caster) * kDeg); q.into = in.steer * betaR < 0;
	if (q.into) theta *= 1 - 0.8 * sat(A.limit) * smooth(36 * kDeg, 62 * kDeg, std::fabs(betaR)); else if (std::fabs(betaR) > 0.1) theta = std::max(theta, 17 * kDeg);
	const double target = clampd(in.steer * theta + A.caster * dz, -lock, lock); steer += clampd(target - steer, -quick * dt, quick * dt); steerIn = in.steer;
}
/** Silnik, sprzęgło i szpera: moment na osi napędzanej i jego podział. */
void Car::Motor(Drv& q, const Input& in, double Vf, double sp) {
	const double dt = kDt, thr = q.thr, brk = q.brk; const CarSpec& S = *spec; const Tune& T = tune; const Damage* D = dmg; const Assist& A = q.A; auto& w = wheels; const Ground& g = *road;
	const double gr = Ratio(gear), wr = (w[2].omega + w[3].omega) / 2, coupled = std::fabs(wr * gr) * 9.549, launch = S.idle + thr * 2600; clutch = shiftT > 0 ? 0 : in.handbrake > 0.3 ? 0.1 : 1;
	double rpmT = clutch > 0.5 ? std::max({launch * smooth(1.3, 0.6, coupled / std::max(launch, 1.0)), coupled, S.idle}) : clampd(rpm + (thr * 14000 - 5200) * dt * 1.0, S.idle, S.redline);
	if (clutch <= 0.5 && shiftT > 0) rpmT = mix(rpm, std::max(coupled, S.idle), body.on ? 0.14 : 0.05);
	rpm = mix(rpm, rpmT, clutch > 0.5 ? 0.22 : 1);
	if (rpm > S.redline) { limiter = true; limT = 0.05; } else if ((limT -= dt) <= 0) limiter = false;
	boost = mix(boost, thr * smooth(1800, 4200, rpm), dt * (thr > boost ? 5 : 9));
	double eng = TorqueAt(rpm) * T.power * (D ? D->power : 1) * (S.turbo ? 0.78 + 0.22 * boost : 1) * thr; if (limiter) eng = 0;
	if (surge > 0 && clutch > 0.5) { eng += std::min(0.35 * S.engineI * (fly / 9.549) / 0.12, 0.45 * TorqueAt(rpm)) * thr * (1 - 0.5 * want); surge -= dt; }
	if (g.loose) { if (A.tcL && thr > 0.05) { const double over = (std::max(w[2].omega, w[3].omega) * S.wheelR - std::fabs(Vf)) / std::max(std::fabs(Vf), 5.0), fr = smooth(7 * kDeg, 24 * kDeg, std::fabs(beta)), lim = 0.3 + 0.75 * fr; eng *= 1 - A.tcL * smooth(lim * 0.6, lim * 1.7, over); } }
	else if (A.tc && sp > 4) { const double over = std::max(w[2].kappa, w[3].kappa); eng *= 1 - A.tc * smooth(0.7, 1.6, over); }
	tamed = q.tame; eng *= q.tame; eng -= q.tame * (1 - thr) * (18 + rpm * 0.0085) * (coupled > S.idle * 0.9 ? 1 : 0);
	q.axle = eng * gr * 0.9 * (clutch > 0.5 ? 1 : clutch); throttle = thr; brake = brk; handbrake = in.handbrake;

	// ── szpera ──
	const double dw = w[2].omega - w[3].omega, kd = 30 + 640 * T.diff * T.diff; q.Ieff = Iw + (clutch > 0.5 ? (S.engineI * gr * gr) / 2 : 0); const double Ieff = q.Ieff; q.lockT = clampd((dw * kd) / (1 + (kd * dt) / Ieff), -1, 1) * std::min((std::fabs(dw) * kd) / (1 + (kd * dt) / Ieff), 40 + T.diff * T.diff * (420 + 0.85 * std::fabs(q.axle)));
	const double fade = 1 - (0.3 / (T.brakes * T.brakes)) * smooth(320, 760, discT), bk = S.brake * T.brakes * fade * brk; q.brakeF = 900 * bk; q.brakeR = 430 * bk; q.hb = 1080 * T.handbrake * in.handbrake; q.camber = 1 - (0.05 / (T.stiff * T.stiff)) * std::min(1.0, std::fabs(ty) / 11);
	q.stick = mix(body.on ? 1 + FEEL.drift : 1, std::max(1.0, (S.gripF * (1 + Levels()[level].stick + (body.on ? FEEL.rear : 0))) / S.gripR), q.grippy); q.mu0 = muTrack * (body.on && !g.loose && muTrack < 0.9 ? FEEL.wet : 1) * (g.loose ? (1 + (T.grip - 1) * 0.3) * T.loose : T.grip);
}
/** Jedno koło: siła opony z poślizgu, ciepło i obrót. vwf, vwl: prędkość styku wzdłuż i w bok auta; bx, by: siła wzdłuż i w bok auta. */
void Car::Tyre(const Drv& d, int i, const Surface* K, int surf, double vwf, double vwl, double sp, double lag0, double floor, double fine, double& bx, double& by) {
	const double dt = kDt, R = spec->wheelR, mg = m * kG; const CarSpec& S = *spec; const Damage* D = dmg; const Level& H = Levels()[level]; const Ground& g = *road; Wheel& q = wheels[i];
	const double pks = K ? K->peak : g.peak, dig = K ? K->dig : g.dig, st = q.front ? steer * (1 + (q.left ? 1 : -1) * std::sin(steer) * 0.06) + (D ? D->toe : 0) : 0, c = std::cos(st), s = std::sin(st), wx = vwf * c + vwl * s, wy = vwl * c - vwf * s;
	const double den = std::max(std::fabs(wx), 2.2), pk = (q.front ? PEAK_F : mix(PEAK_R, PEAK_STICK, d.grippy)) * pks, pkap = PEAK_KAPPA * pks, kap = (q.omega * R - wx) / den / pkap;
	q.lag += (wy / den / std::tan(pk) - q.lag) * std::min(1.0, (dt * std::max({std::fabs(wx), std::fabs(wy), 3.0})) / (K ? K->lag : lag0)); const double al = q.lag, rho = hyp(kap, al) + 1e-6; q.surf = surf;
	const double loadSens = std::max(floor, 1 - 0.085 * (q.load / (mg / 4) - 1)), mu = (q.front ? S.gripF * (body.on ? FEEL.front : 1) : S.gripR * d.stick) * d.mu0 * (D ? D->grip[i] : 1) * (K ? K->grip / muTrack : q.surf ? g.verge : (body.on ? 1 - q.water * (FEEL.pool + FEEL.poolFast * smooth(19, 33, sp)) /* prawdziwa opona zaczyna płynąć dopiero powyżej 70 km/h */ : aqua(q.water, sp)) * (1 + 0.13 * q.dry)) * (q.carry > 0 && !q.surf ? 1 - (q.what == 'w' ? 0.05 : 0.10) * q.carry : 1) /* mokry albo oblepiony bieżnik trzyma gorzej, dopóki się nie oczyści */ * d.camber * loadSens * (g.heat ? tireHeat(q.temp) : 1) * (1 - fine * q.slideV);
	const double F = mu * q.load * tireCurve(rho, std::min(1.0, (q.front ? 0.9 : mix(0.84 * H.slide, 0.93, d.grippy)) * (K ? K->slide : g.slide))), wetStop = body.on && !K && !q.surf && !g.loose && muTrack < 0.9 ? mix(1, FEEL.stop - FEEL.stopPool * q.water, smooth(0, 400, q.front ? d.brakeF : d.brakeR)) : 1, fx = (F * kap) / rho * (kap < 0 ? wetStop : 1), fy = (-F * al) / rho;
	q.kappa = kap * pkap; q.alpha = std::atan2(wy, std::fabs(wx)); q.slip = rho; q.fx = fx; q.fy = fy; q.slideV = hyp(q.omega * R - wx, wy); q.temp += (hyp(fx, fy) * q.slideV * 0.00042 - (q.temp - 45) * (0.05 + sp * 0.0035)) * dt;
	{ const double P = clampd((hyp(fx, fy) * q.slideV) / 42000, 0, 1.6), wet = q.surf ? 0 : g.heat * (1 - q.water); q.hot = clampd(q.hot + (P * wet * (1 - q.hot) * (0.06 + 0.12 * smooth(80, 190, q.temp)) - q.hot * 0.5 * (1 - 0.8 * std::min(1.0, P))) * dt, 0, 1); const double on = q.slideV > 2.5 ? 1 : 0; q.lay += (on - q.lay) * (dt / (on ? 1.5 : 0.35)); }
	bx = fx * c - fy * s; by = fy * c + fx * s;
	// obrót koła: krok półniejawny, stabilny przy małej prędkości
	const double drive = q.front ? 0 : d.axle / 2 + (q.left ? -d.lockT : d.lockT) / 2 - (dig ? dig * std::max(0.0, q.omega * R - std::max(wx, 0.0)) : 0), bt = (q.front ? d.brakeF : d.brakeR * d.tame) * (d.A.abs && kap < -0.9 && sp > 2 ? 0.25 : 1) + (q.front ? 0 : d.hb), I = q.front ? Iw : d.Ieff;
	const double dF = (mu * q.load * (rho < 1 ? 1.5 : 0.35) * R) / (den * pkap); double om = q.omega + (dt * (drive - fx * R)) / (I + dt * R * dF); const double bd = (dt * bt) / (I + dt * R * dF * 0.4); om = std::fabs(om) <= bd ? 0 : om - sgn(om) * bd;
	q.omega = om; q.angle = std::fmod(q.angle + om * dt, kPi * 2);
}
void Car::Hop(int i, const Surface* K, double sp, double low) { Wheel& q = wheels[i]; const Ground& g = *road; const double dt = kDt, h = (K ? roadBump(q.x, q.z, 0) * K->bump : roadBump(q.x, q.z, q.surf) * (q.surf ? 1 : g.bump)) * smooth(1, 9, sp), acc = 5200 * (h - q.bump) - 88 * q.bv; q.bv += acc * dt; q.bump += q.bv * dt; q.load = std::max(low, q.load + clampd((h - q.bump) * 95000, -0.28 * q.load, 0.28 * q.load)); }
/** Przechył z bezwładnością (obraz, kamera i dźwięk) oraz temperatura tarcz. */
void Car::Lean(const Input& in, double af, double al, double sp) {
	const double dt = kDt, wn = spec->rideHz * tune.stiff, ze = std::min(0.95, spec->rideDamp * (0.5 + 0.5 * tune.stiff));
	dtx += (wn * wn * (clampd(af, -13, 13) - tx) - 2 * ze * wn * dtx) * dt; tx += dtx * dt; dty += (wn * wn * (clampd(al, -13, 13) - ty) - 2 * ze * wn * dty) * dt; ty += dty * dt;
	discT += ((brake * sp * 0.085 * 60 + in.handbrake * sp * 2) - (discT - 20) * (0.12 + sp * 0.004)) * dt;
}
void Car::Step(const Input& in, const Env* env) {
	const double dt = kDt; const CarSpec& S = *spec; const Tune& T = tune; const Damage* D = dmg; const Level& H = Levels()[level]; const Ground& g = *road; auto& w = wheels;
	const double sn = std::sin(yaw), cs = std::cos(yaw); const double Vf = vx * sn + vz * cs, Vl = vx * cs - vz * sn; const double sp = hyp(Vf, Vl); speed = sp; beta = sp > 1.5 ? std::atan2(Vl, std::fabs(Vf)) : 0;
	Drv q; Cockpit(q, in, Vf, Vl, sp, 9.5); const Assist& A = q.A; const auto kind = [env](int i) { return env ? env->kind[i] : nullptr; };

	// ── obciążenia kół ──
	const double mg = m * kG, wf = S.b / L, lng = (m * cg * tx) / L / 2, latF = ((m * cg * ty) / S.track) * 0.54, latR = ((m * cg * ty) / S.track) * 0.46, aero = 0.35 * T.aero * (D ? D->down : 1) * sp * sp;
	w[0].load = std::max(150.0, (mg * wf + aero * 0.45) / 2 - lng - latF); w[1].load = std::max(150.0, (mg * wf + aero * 0.45) / 2 - lng + latF);
	w[2].load = std::max(150.0, (mg * (1 - wf) + aero * 0.55) / 2 + lng - latR); w[3].load = std::max(150.0, (mg * (1 - wf) + aero * 0.55) / 2 + lng + latR);
	for (int i = 0; i < 4; i++) Hop(i, kind(i), sp, 150);
	Motor(q, in, Vf, sp);

	double Fx = 0, Fz = 0, Mz = 0; for (int i = 0; i < 4; i++) { const double px = w[i].front ? S.a : -S.b, py = (w[i].left ? 1 : -1) * S.track * 0.5; double bx, by; Tyre(q, i, kind(i), env ? env->surf[i] : 0, Vf - r * py, Vl + r * px, sp, 0.22, -1e9, 0, bx, by); Fx += bx; Fz += by; Mz += px * by - py * bx; }

	// ── opory, nachylenie, asysta ──
	const double thr = q.thr, dip = (w[0].water + w[1].water + w[2].water + w[3].water) / 4; double gRoll = g.roll, gPl = g.plough; for (int i = 0; i < 4; i++) if (const Surface* K = kind(i)) { gRoll += (K->roll - g.roll) / 4; gPl += (K->plough - g.plough) / 4; } const double roll = m * (gRoll + gPl * std::fabs(Vl) + dip * sp * 0.055 + (D ? D->rub : 0)) * sgn(Vf) * std::min(1.0, std::fabs(Vf));
	Fx -= 0.5 * 1.2 * S.cdA * (D ? D->drag : 1) * sp * Vf + roll; Fz -= 0.5 * 1.2 * S.cdA * 1.6 * sp * Vl;
	double aX = (Fx * sn + Fz * cs) / m, aZ = (Fx * cs - Fz * sn) / m; if (env) { aX -= kG * env->gx; aZ -= kG * env->gz; }
	if (sp > 3 && Vf > 0) {
		Mz += Iz * in.handbrake * in.steer * 1.75 * T.handbrake * smooth(4, 11, sp) * smooth(70 * kDeg, 30 * kDeg, std::fabs(beta));
		const double grow = -r * sgn(beta), b = std::fabs(beta); if (grow > 0) Mz -= Iz * r * A.limit * 5.5 * smooth(34 * kDeg, 66 * kDeg, b);
		if (A.limit && b > 48 * kDeg) Mz += Iz * sgn(beta) * A.limit * 5.0 * smooth(48 * kDeg, 78 * kDeg, b);
		Mz -= Iz * r * (0.25 + A.damp * 0.5 * smooth(0.06, 0.3, b) * (q.into ? 0.55 : 1));
		if (b > 12 * kDeg && thr > 0.3) { const double k = 1.7 * H.hold * std::min(1.0, muTrack * 1.15) * thr * smooth(12 * kDeg, 32 * kDeg, b) * smooth(65 * kDeg, 48 * kDeg, b) * smooth(4, 10, sp) * (0.6 + 0.4 * sat(A.caster)); aX += (vx / sp) * k; aZ += (vz / sp) * k; }
	}
	const double af = Fx / m, al = Fz / m; ax = af; ay = al; vx += aX * dt; vz += aZ * dt; r += (Mz / Iz) * dt;
	if (sp < 0.4 && thr < 0.05) { vx *= 0.97; vz *= 0.97; r *= 0.95; }
	x += vx * dt; z += vz * dt; yaw = wrapPi(yaw + r * dt); vf = Vf; vl = Vl; Lean(in, af, al, sp);
}
double Car::Impulse(double px, double pz, double nx, double nz, double rest, double fric) {
	if (body.on) return Knock(px, pz, nx, nz, rest, fric);
	const double rx = px - x, rz = pz - z, ux = vx + r * rz, uz = vz - r * rx, vn = ux * nx + uz * nz; if (vn >= 0) return 0;
	const double rn = rz * nx - rx * nz, k = 1 / m + (rn * rn) / Iz, j = (-(1 + rest) * vn) / k; vx += (j * nx) / m; vz += (j * nz) / m; r += (rn * j) / Iz * 0.6;
	const double tx1 = -nz, tz1 = nx, vt = ux * tx1 + uz * tz1, rt = rz * tx1 - rx * tz1, jt = clampd(-vt / (1 / m + (rt * rt) / Iz), -fric * j, fric * j); vx += (jt * tx1) / m; vz += (jt * tz1) / m; r += ((rt * jt) / Iz) * 0.6; return -vn;
}
}
