#include "Drift/Effects.h"
#include <cmath>
namespace drift {
static Rgb Of(const std::array<double, 3>& c) { return {float(c[0]), float(c[1]), float(c[2])}; }
Effects::Effects(World& w, const Theme& t, const FxCar& c, const FxLevel& l) : world(w), th(t), car(c), q(l), rnd(4711), wet(t.wet > 0.5 && t.cover.empty())
{
	smoke.resize(q.smoke); streaks.resize(420); flames.resize(24); skids.resize(q.skids); lumps.resize(q.clods); const bool tuft = !th.trees.empty() && th.cover != "snow"; if (tuft) tufts.resize(size_t(std::ceil(q.clods * 0.4)));
	soil = th.cover == "snow" ? Soil{{0.80, 0.825, 0.86}, 0.035, 0.12, 0.05, 1.9, 0.75} : th.cover == "mud" ? Soil{{0.047, 0.029, 0.017}, 0.025, 0.085, 0.04, 1.7, 0.45} : !th.trees.empty() ? Soil{{0.074, 0.05, 0.031}, 0.018, 0.06, 0.24, 1, 0.9} : th.night ? Soil{{0.1, 0.1, 0.105}, 0.01, 0.026, 0.38, 0.6, 1} : Soil{{0.23, 0.115, 0.058}, 0.014, 0.048, 0.3, 1, 0.9};
	if (th.leaves && !th.treeCols.empty()) { leaves.resize(q.leaves); for (Leaf& o : leaves) { o.r = rnd() * 6; o.s = 0.8 + rnd() * 0.7; o.kind = int(rnd() * 3); o.c = Of(th.treeCols[size_t(rnd() * th.treeCols.size())]) * (0.7 + rnd() * 0.5); } }
}
void Effects::Clear() { for (Puff& p : smoke) p.life = 0; for (Streak& s : streaks) s.l = 0; for (Flame& f : flames) f.l = 0; for (auto* L : {&lumps, &tufts}) for (Clod& o : *L) { o.r = 0; o.moved = true; } for (Feet& o : feet) o = Feet(); skidN = 0; cleared++; flash = steam = 0; }
void Effects::Move(const V3& d, double x, double z) {
	const auto by = [&d](auto& o) { o.x += d.x; o.y += d.y; o.z += d.z; }; for (Puff& p : smoke) by(p); for (Streak& s : streaks) { by(s); s.floor += d.y; } for (Feet& f : feet) for (auto* A : {f.last, f.trail}) for (int i = 0; i < 4; i++) { Last& o = A[i]; by(o); o.e[0] += d.x; o.e[1] += d.z; o.e[2] += d.x; o.e[3] += d.z; }
	for (Leaf& l : leaves) if (l.ok) { by(l); l.g += d.y; l.moved = true; } for (auto* L : {&lumps, &tufts}) for (Clod& o : *L) if (o.r > 0) { by(o); o.g += d.y; o.moved = true; }
	// ślady opon: zostają te przy aucie, dalsze leżałyby po przesunięciu poza drogą
	std::vector<Skid> keep; const int64_t size = int64_t(skids.size()); for (int64_t n = std::max<int64_t>(0, skidN - size); n < skidN; n++) { Skid s = skids[size_t(n % size)]; for (int i = 0; i < 12; i += 3) { s.p[i] = float(s.p[i] + d.x); s.p[i + 1] = float(s.p[i + 1] + d.y); s.p[i + 2] = float(s.p[i + 2] + d.z); } if (hyp(s.p[0] - x, s.p[2] - z) < 150) keep.push_back(s); }
	std::copy(keep.begin(), keep.end(), skids.begin()); skidN = int64_t(keep.size()); cleared++;
}
Puff& Effects::Emit(double x, double y, double z, double vx, double vy, double vz, double size, double grow, double life, double op, const Rgb& c) { Puff& p = smoke[si]; si = (si + 1) % smoke.size(); p = Puff(); p.x = x; p.y = y; p.z = z; p.vx = vx; p.vy = vy; p.vz = vz; p.life = p.max = life; p.size = size; p.grow = grow; p.op = op; p.seed = float(rnd()); p.c = c; return p; }
Streak& Effects::Fly(double x, double y, double z, double vx, double vy, double vz, double life, double w, double len, const Rgb& c, double a, double grav, double floor, double bounce) { Streak& o = streaks[ti]; ti = (ti + 1) % streaks.size(); o = Streak(); o.x = x; o.y = y; o.z = z; o.vx = vx; o.vy = vy; o.vz = vz; o.l = o.m = life; o.w = w; o.len = len; o.c = c; o.a = a; o.grav = grav; o.floor = floor; o.bounce = bounce; return o; }
bool Effects::RoadY(double x, double z, double& y) const { const Track& p = world.path; double b = 1e9; int bi = -1; p.ForNear(x, z, 12, [&](int i, double d2) { if (d2 < b) { b = d2; bi = i; } }); if (bi < 0) return false; const double d = (x - p.x[bi]) * std::cos(p.h[bi]) - (z - p.z[bi]) * std::sin(p.h[bi]); y = p.y[bi] - p.BankOf(p.k[bi]) * d; return true; }
void Effects::Mark(Last& L, double x, double y, double z, double half, double I, int kind, double step)
{
	if (I < 0.03) { L.on = false; return; } if (!L.on) { L = Last(); L.on = true; L.x = x; L.y = y; L.z = z; return; } const double dx = x - L.x, dz = z - L.z, d = std::sqrt(dx * dx + dz * dz); if (d < step) return; if (d > 3) { L.on = false; return; }
	const double nx = -dz / d * half, nz = dx / d * half, e0[4] = {L.ex ? L.e[0] : L.x - nx, L.ex ? L.e[1] : L.z - nz, L.ex ? L.e[2] : L.x + nx, L.ex ? L.e[3] : L.z + nz}, e1[4] = {x - nx, z - nz, x + nx, z + nz}, u = 0.016; Skid& s = skids[size_t(skidN++ % int64_t(skids.size()))];
	const double P[12] = {e0[0], L.y + u, e0[1], e0[2], L.y + u, e0[3], e1[2], y + u, e1[3], e1[0], y + u, e1[1]}; for (int i = 0; i < 12; i++) s.p[i] = float(P[i]); s.i0 = float(L.I); s.i1 = float(I); s.t = time; s.kind = kind; L.x = x; L.y = y; L.z = z; L.I = I; L.ex = true; for (int i = 0; i < 4; i++) L.e[i] = e1[i];
}
void Effects::Other(int id, double dt, const Simulation& sim, const Car& player)
{
	if (size_t(id) >= feet.size()) feet.resize(size_t(id) + 1); const double far = hyp(sim.car.x - player.x, sim.car.z - player.z), k = smooth(80, 30, far) * 0.7; if (k <= 0.02 || dt <= 0) { feet[size_t(id)] = Feet(); return; } Wheels(dt, sim, feet[size_t(id)], k, false); Dig(dt, sim, feet[size_t(id)], k * 0.6);
}
/** Koło rozrywa kałużę: głównie drobne krople tuż nad drogą i cienkie, przezroczyste strugi na boki. Wysoki rozbryzg robi tylko głęboka woda przy dużej prędkości. */
void Effects::Splash(double dt, const Simulation& sim, int i, Feet& o, double q0)
{
	const Car& c = sim.car; const Wheel& w = c.wheels[i]; if (w.water <= 0.25 || w.surf == 1 || sim.off || sim.air || c.speed < 1.5) { o.splash[i] = 0; return; }
	const bool mud = th.cover == "mud"; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), side = w.left ? 1 : -1, big = smooth(.55, 1, w.water) * smooth(14, 34, c.speed), k = w.water * smooth(1, 26, c.speed) * (0.50 + 0.50 * big); const Rgb col = mud ? Rgb{.080f, .064f, .048f} : Rgb{.30f, .33f, .37f}; o.splash[i] += dt * q0 * (0.07 + k) * (w.front ? 190 : 80);
	while (o.splash[i] > 1)
	{
		o.splash[i]--; const double u = rnd(), out = (0.7 + 3.4 * u * u + 1.1 * u) * (0.25 + 0.75 * k) * (rnd() < .86 ? side : -side), up = (0.35 + 1.75 * rnd() * (1 - 0.4 * u)) * (0.42 + 0.32 * k + 0.82 * big), a = 0.20 + 0.30 * rnd(), px = w.x + cs * side * .12, pz = w.z - sn * side * .12, part = rnd();
		if (part < .30) Emit(px, w.y + 0.04, pz, c.vx * a + cs * out, up, c.vz * a - sn * out, 0.04 + 0.04 * rnd(), 0.12 + 0.30 * k * (0.5 + rnd()), 0.24 + 0.20 * rnd() + 0.14 * big, (0.22 + 0.26 * k) * (mud ? 1.4 : 1), col * float(.8 + .5 * rnd())).water = true;
		else if (part < .34 && k > .3) Emit(w.x, w.y + 0.10, w.z, c.vx * .45 + R(1.0), 0.4 + rnd() * 0.6, c.vz * .45 + R(1.0), 0.16, 0.8 + 0.6 * k, 0.4 + rnd() * 0.4, 0.02 + 0.04 * k, col * 1.2);
		else Fly(px + R(.05), w.y + 0.04, pz + R(.05), c.vx * a + cs * out * 1.25 + R(.5), up * (0.8 + 0.6 * rnd()), c.vz * a - sn * out * 1.25 + R(.5), 0.28 + rnd() * 0.36, 0.003 + 0.007 * rnd() * rnd(), 0.030, col * 1.25, 0.55, 9.8, w.y, 0);
	}
}
/** Wszystko, co jedna klatka jazdy wyrzuca spod kół i zostawia na drodze. k0: gęstość, własne auto ma 1. */
void Effects::Wheels(double dt, const Simulation& sim, Feet& o, double k0, bool own)
{
	const Car& c = sim.car; const Rgb dust = Of(th.dust); int alive = 0; for (const Puff& p : smoke) alive += p.life > 0; const double rate = q.rate * k0 * mix(1, 0.5, sat((alive - 420) / 260.0)); /* gęsta chmura i tak jest nieprzezroczysta */ const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), vf = c.vx * sn + c.vz * cs; const bool snow = th.cover == "snow", mud = th.cover == "mud", cov = snow || mud;
	for (int i = 0; i < 4; i++)
	{
		const Wheel& w = c.wheels[i]; const double sl = std::max(0.0, w.slideV - 1.6), over = smooth(1.0, 2.4, w.slip), I = over * sat(w.load / 3200); const bool grass = w.surf == 1; const double hard = w.firm ? 0.12 + 0.88 * w.carry : 1; if (sim.off || cov) o.last[i].on = false; else Mark(o.last[i], w.x, w.y, w.z, car.tireHalf, c.speed > 0.6 || sl > 3 ? (grass ? sat(sl * 0.12) * 0.5 : sat(over * (0.25 + sl * 0.055)) * (w.front ? 0.5 : 1) * (wet ? 0.35 + 0.65 * w.dry : 1)) : 0, grass ? 1 : 0);
		// co bieżnik zabrał z poprzedniej nawierzchni, zostaje na czystym asfalcie coraz słabszym śladem; na śniegu i w błocie rysuje to mapa kolein
		const bool clean = !cov && !sim.off && !grass && !sim.air && w.on && w.load > 150; if (clean && w.carry > 0.03 && w.what != 's' && w.water <= 0.25) Mark(o.trail[i], w.x, w.y, w.z, car.tireHalf * (w.what == 'w' ? 1.04 : 0.98), w.carry * (c.speed > 0.6 ? 1 : 0), w.what == 'w' ? 2 : 4, 0.35);
		else if (clean && wet && w.dry < 0.35 && !w.front && own && w.water <= 0.25 && c.speed > 3) Mark(o.trail[i], w.x, w.y, w.z, car.tireHalf, 0.35 + 0.5 * smooth(4, 22, c.speed), 3, 0.9); else o.trail[i].on = false;
		Splash(dt, sim, i, o, k0);
		if (cov)
		{
			// luźna nawierzchnia: koła stale odrzucają śnieg albo błoto
			if (c.speed < 2 && sl < 1) continue; const double spin = std::max(0.0, w.omega * c.spec->wheelR - vf), wild = sat(sl / 8), puff = snow ? 0.8 : 0.3, haze = snow ? 1 : 0.45, size = snow ? 0.02 : 0.024; const int n = snow ? 1 : 3; const Rgb clod = snow ? Rgb{.62f, .68f, .76f} : Rgb{.05f, .032f, .018f}; o.acc[i] += k0 * dt * sat(w.load / 2600) * (c.speed * 0.35 + sl * 3 + spin * 2) * (w.front ? 0.5 : 1) * (grass ? 1.4 : 1) * (snow ? 1 : 0.8) * hard;
			while (o.acc[i] > 1) { o.acc[i]--; const double k = 0.8 + rnd() * 0.4, bx = -sn * spin * 0.32, bz = -cs * spin * 0.32; if (rnd() < puff) Emit(w.x, w.y + 0.12, w.z, c.vx * 0.28 + bx + R(1.1), 0.5 + rnd() * (0.8 + wild), c.vz * 0.28 + bz + R(1.1), 0.22, 1.1 + 1.5 * wild, (0.5 + rnd() * 0.8) * (0.6 + 0.6 * wild), (0.05 + 0.2 * wild) * haze, dust * k); for (int j = 0; j < n; j++) if (rnd() < 0.25 + 0.75 * wild) Fly(w.x + R(0.1), w.y + 0.08, w.z + R(0.1), c.vx * 0.42 + bx * 1.5 + R(1.2 + sl * 0.22), 1.2 + rnd() * (1.8 + sl * 0.3), c.vz * 0.42 + bz * 1.5 + R(1.2 + sl * 0.22), 0.55 + rnd() * 0.35, size * (0.6 + rnd()), -size * 1.6, clod * k, 1, 9.8, w.y + 0.02, 0.1); } continue;
		}
		if (grass && c.speed > 3) { o.acc[i] += k0 * dt * (1.5 + c.speed * 0.7 + sl * 2); while (o.acc[i] > 1) { o.acc[i]--; const double k = 0.8 + rnd() * 0.4; Emit(w.x, w.y + 0.12, w.z, c.vx * 0.25 + R(1.4), 0.5 + rnd() * 0.9, c.vz * 0.25 + R(1.4), 0.28, 1.6, 1.1 + rnd() * 0.8, 0.09 + 0.2 * sat(sl / 9), dust * k); if (rnd() < 0.5) Fly(w.x, w.y + 0.05, w.z, c.vx * 0.35 + R(3), 1.5 + rnd() * 3, c.vz * 0.35 + R(3), 0.7, 0.016, 0.004, {.09f, .08f, .065f}, 1, 9.8, w.y + 0.02); } }
		else if (wet && w.dry < 0.6 && c.speed > 5) { o.acc[i] += k0 * dt * (c.speed * 0.9 + sl * 3.2) * (w.front ? 0.6 : 1); while (o.acc[i] > 1) { o.acc[i]--; const double k = 0.72 + sl * 0.02; Emit(w.x, w.y + 0.12, w.z, c.vx * 0.32 + R(1.6), 0.8 + rnd(), c.vz * 0.32 + R(1.6), 0.18, 1.15 + sl * 0.05, 0.45 + rnd() * 0.45, (0.035 + 0.075 * sat(c.speed / 38) + 0.06 * sat(sl / 11)) * (0.6 + rnd() * 0.8), {float(k), float(k * 1.02), float(k * 1.08)}); if (rnd() < 0.45) Fly(w.x, w.y + 0.06, w.z, c.vx * 0.3 + R(3.4), 1.4 + rnd() * 2.6, c.vz * 0.3 + R(3.4), 0.5, 0.011, 0.03, {.16f, .18f, .23f}, 0.25, 9.8, w.y); } }
		if (grass || w.front || I <= 0.05 || sl <= 0.8) continue; // zimna guma prawie nie dymi, chmura rośnie z każdą sekundą poślizgu
		const double heat = smooth(0.08, 0.7, w.hot) * w.lay; o.acc[i] += dt * rate * I * sat(0.15 + sl / 11) * (0.05 + 0.95 * heat); const double ss = w.omega * c.spec->wheelR > vf ? 1 : 0;
		while (o.acc[i] > 1) { o.acc[i]--; const double u = rnd(), k = 0.86 + rnd() * 0.14, dens = sat(0.35 + sl / 12) * sat(I * 1.3); Emit(w.x - c.vx * dt * u + R(0.12), w.y + 0.1, w.z - c.vz * dt * u + R(0.12), c.vx * 0.2 - sn * ss * sl * 0.16 + R(0.8), 0.35 + rnd() * 0.8, c.vz * 0.2 - cs * ss * sl * 0.16 + R(0.8), 0.2, (1.9 + 2.3 * dens + rnd() * 1.5) * (0.38 + 0.62 * heat), (1.5 + rnd() * 2.6 * dens + 0.5) * (0.35 + 0.65 * heat), (0.11 + 0.2 * dens) * (0.07 + 0.93 * heat) * (0.6 + rnd() * 0.8) * (wet ? 0.75 : 1), {float(k), float(k), float(k * 1.02)}); }
	}
}
void Effects::Update(double dt, Simulation& sim, const Damage* dmg, double ex, double ey, double ez, bool tunnel)
{
	const Car& c = sim.car; time += dt; const Rgb dust = Of(th.dust); if (dt > 0) Wheels(dt, sim, feet[0], 1, true);
	if (dt > 0) { Dig(dt, sim, feet[0], 1); if (dmg) Ailing(dt, sim, *dmg); }
	// pyłki nad drogą: stoją w miejscu, a mijane z dużą prędkością rozciągają się w smugi
	if (c.speed > 11 && !tunnel) for (motes += dt * 60 * sat((c.speed - 11) / 32); motes > 1; motes--) { const double fx = c.vx / c.speed, fz = c.vz / c.speed, k = th.night ? 0.19 : 0.75, d = 12 + rnd() * 26, l = (rnd() - 0.5) * 15, y = c.y + 0.2 + std::pow(rnd(), 1.4) * 3.6; Fly(ex + fx * d + fz * l, y, ez + fz * d - fx * l, 0.3, -0.05, 0.2, 1.4, 0.006 + rnd() * 0.006, 0.011, dust * k, 0.32, 0).rel = true; }
	lee = breeze ? sim.lee : 0; if (breeze) Gale(dt, c); Blow(dt, c); Fall(dt, ex, ey, ez, lumps); Fall(dt, ex, ey, ez, tufts); flash = std::max(0.0, flash - dt);
	const double dr = std::exp(-dt * 1.9), ww = breeze ? breeze->Speed(c.x, c.z) * lee * 0.55 : 0, wx = breeze ? breeze->dx * ww : 0, wz = breeze ? breeze->dz * ww : 0; for (Puff& p : smoke)
	{
		if (p.life <= 0) { p.a = 0; continue; } p.life -= dt; const double t = std::min(1.0, 1 - p.life / p.max), s = p.seed * 40; if (p.water) { const double k = std::exp(-dt * 0.9); p.vx *= k; p.vz *= k; p.vy -= 9.8 * dt; p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt; if (p.y < c.y - 1.5) p.life = 0; p.s = float(p.size + p.grow * std::pow(t, 0.7)); p.t = float(t); p.a = float(p.op * smooth(0, 0.05, t) * (1 - t * t)); continue; } p.vx = wx + (p.vx - wx) * dr + (std::sin(p.z * 0.9 + time * 1.3 + s) * 0.9 + 0.35) * dt; p.vz = wz + (p.vz - wz) * dr + (std::cos(p.x * 0.8 - time * 1.1 + s) * 0.9 - 0.15) * dt; p.vy = p.vy * dr + 0.42 * dt * (1 - t);
		p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt; p.s = float(p.size + p.grow * std::pow(t, 0.6)); p.t = float(t); p.a = float(p.op * smooth(0, 0.06, t) * std::pow(1 - t, 1.35));
	}
	for (Streak& o : streaks) { if (o.l <= 0) continue; o.l -= dt; o.vy -= o.grav * dt; o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt; if (o.y < o.floor) { o.y = o.floor; o.vy = std::fabs(o.vy) * o.bounce; o.vx *= 0.7; o.vz *= 0.7; } }
	for (Flame& f : flames) if (f.l > 0) { if (f.m) f.l -= dt; else f.m = f.l; }
}
/** Buksujące koło sypie ziemią do tyłu, sunące bokiem w stronę poślizgu. */
void Effects::Dig(double dt, const Simulation& sim, Feet& f0, double k0)
{
	double* dig = f0.dig; const Car& c = sim.car; if (sim.air) return; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), vf = c.vx * sn + c.vz * cs, sl = c.vx * cs - c.vz * sn; const bool soft = !th.cover.empty();
	for (int i = 0; i < 4; i++)
	{
		const Wheel& w = c.wheels[i]; if (!(sim.off || w.surf == 1 || soft) || w.load < 200) { dig[i] = 0; continue; } const double road = !sim.off && w.surf != 1 ? 0.55 : 1, wr = w.omega * c.spec->wheelR, spin = std::fabs(wr - vf), slide = std::max(0.0, w.slideV - 0.6); if (c.speed < 1 && spin < 1.2) continue; dig[i] += dt * std::min(40.0, (c.speed * 0.42 + spin * 3.2 + slide * 3.4) * sat(w.load / 2600)) * soil.rate * road * q.dens * 2.0 * k0 * (w.firm ? 0.05 + 0.6 * w.carry : 1);
		while (dig[i] > 1)
		{
			dig[i]--; const double a = 0.2 + rnd() * 0.75, f = clampd(vf - wr * std::cos(a), -9, 9) * (0.45 + rnd() * 0.4), up = std::min(5.2, std::fabs(wr) * std::sin(a) * 0.42 + slide * 0.22 + 0.5) * (0.4 + rnd() * 0.75), si2 = clampd(sl * 0.42, -5, 5) * rnd() + R(0.7 + slide * 0.12); const bool tuft = tufts.size() && rnd() < (road < 1 ? 0 : 0.26); const double u = rnd(), r = tuft ? 0.04 + rnd() * 0.045 : (soil.r0 * 0.38 + (soil.r1 - soil.r0) * 0.40 * std::pow(u, 4.2)) * (1 + std::min(0.4, slide * 0.04)) /* bryły o połowę mniejsze i liczniejsze niż w oryginale: z bliska tamte wyglądały jak głazy */;
			std::vector<Clod>& L = tuft ? tufts : lumps; size_t& n = tuft ? gi : li; Clod& o = L[n]; n = (n + 1) % L.size(); o = Clod(); o.x = w.x + R(0.12); o.y = w.y + 0.05; o.z = w.z + R(0.12); o.vx = sn * f + cs * si2 + R(0.3); o.vy = up; o.vz = cs * f - sn * si2 + R(0.3); o.r = r; o.l = 9 + rnd() * 9; o.a = rnd() * 6.3; o.b = rnd() * 6.3; o.wa = R(13); o.wb = R(13); o.g = o.y; o.fresh = true; const double k = 0.7 + rnd() * 0.6; o.c = tuft && th.grassCol.size() ? Of(th.grassCol[size_t(rnd() * th.grassCol.size())]) * k : Rgb{float(soil.c[0]), float(soil.c[1]), float(soil.c[2])} * k;
		}
	}
}
void Effects::Fall(double dt, double ex, double ey, double ez, std::vector<Clod>& L)
{
	for (Clod& o : L)
	{
		if (o.r <= 0) continue; const double was = o.l; o.l -= dt; if (o.l <= 0) { o.r = 0; o.moved = true; continue; } if (o.on) { o.moved |= was <= 1; continue; } o.moved = true;
		o.vy -= 9.81 * dt; o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt; o.a += o.wa * dt; o.b += o.wb * dt; if (o.vy >= 0 || o.y >= o.g + 0.25) continue; o.g = world.GroundAt(o.x, o.z) + o.r * 0.3; if (o.y > o.g) continue; o.y = o.g; if (-o.vy * soil.b > 0.45) { o.vy *= -soil.b; o.vx *= 0.55; o.vz *= 0.55; o.wa *= 0.6; o.wb *= 0.6; } else { o.on = true; o.fl = soil.splat; }
	}
}
/** Liście leżące przy drodze: przejeżdżające auto je podrywa, a część spada z drzew. */
void Effects::Blow(double dt, const Car& c)
{
	const double rad = 34, h = std::atan2(c.vx, c.vz); int i = 0; for (Leaf& l : leaves)
	{
		i++; const double dx = l.x - c.x, dz = l.z - c.z, d = std::sqrt(dx * dx + dz * dz);
		if (d > rad) { const bool far = d > 200; const double a = far ? rnd() * kTau : h + (rnd() - 0.5) * 2.2, r = far ? rnd() * rad : rad * 0.98; l.x = c.x + std::sin(a) * r; l.z = c.z + std::cos(a) * r; double y = 0; l.ok = RoadY(l.x, l.z, y); l.y = l.g = (l.ok ? y : -999) + 0.02; l.air = false; l.moved = true; l.vx = l.vy = l.vz = l.a = 0; if (l.ok && rnd() < 0.18) { l.air = true; l.y += 3 + rnd() * 5; l.vx = 0.8; l.vz = -0.3; l.vy = -0.6; } }
		else if (d < 2.6 && c.speed > 4 && l.y - l.g < 1.2 && l.ok) { const double k = std::min(c.speed, 32.0) * 0.13; l.air = true; l.vx += c.vx * 0.045 + dx / (d + 0.3) * k * 0.5 + (rnd() - 0.5) * 1.5; l.vz += c.vz * 0.045 + dz / (d + 0.3) * k * 0.5 + (rnd() - 0.5) * 1.5; l.vy = std::max(l.vy, rnd() * k); }
		if (breeze) // podmuch podrywa liście z ziemi, każdy przy innej sile, i niesie je z wiatrem
		{
			const double V = breeze->Speed(l.x, l.z) * lee, need = 5 + 8 * std::fmod(i * 0.618034, 1.0); if (!l.air && l.ok && d < rad && V > need && rnd() < dt * 0.35 * (V - need)) { l.air = true; l.vx = breeze->dx * V * 0.4; l.vz = breeze->dz * V * 0.4; l.vy = 0.4 + rnd() * 0.17 * V; }
			if (l.air) { const double h = 0.45 + 0.35 * sat((l.y - l.g) / 2.5), k = std::min(1.0, dt * 1.6); l.vx += (breeze->dx * V * h - l.vx) * k; l.vz += (breeze->dz * V * h - l.vz) * k; l.vy += (0.5 + 0.8 * std::sin(time * 2.2 + i * 1.9)) * std::min(1.4, V / 9) * dt * 1.8; }
		}
		if (!l.air) continue; l.moved = true; l.vy += (-1.1 - l.vy) * dt * 1.8; const double dr = std::exp(-dt * 1.2); l.vx = l.vx * dr + std::sin(time * 3 + i) * dt * 2; l.vz = l.vz * dr + std::cos(time * 2.6 + i) * dt * 2; l.x += l.vx * dt; l.y += l.vy * dt; l.z += l.vz * dt; l.a += dt * 6; if (l.y > l.g) continue; double y = 0; if (RoadY(l.x, l.z, y)) l.g = y + 0.02; l.y = l.g; if (l.vy < 0) { l.air = false; l.vx = l.vy = l.vz = l.a = 0; }
	}
}
/** Silny podmuch: smugi śniegu, piasku i pyłu ciągną się nisko nad ziemią, a z koron sypią się liście albo śnieg. */
void Effects::Gale(double dt, const Car& c)
{
	const Breeze& w = *breeze; const bool snow = th.cover == "snow", sand = th.treeCols.empty() || !th.leaves; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), peak = w.Speed(c.x + sn * 25, c.z + cs * 25) * lee; if (peak < 5) return;
	const double rate = snow ? 4.2 : wet ? 0.9 : sand ? 3.0 : 0.7; const Rgb col = snow ? Rgb{.84f, .87f, .92f} : wet ? Rgb{.55f, .59f, .63f} : Of(th.dust) * 1.15; gale = std::min(gale + dt * rate * std::max(0.0, peak - 6.5), 6.0);
	while (gale > 1)
	{
		gale--; const double f = 5 + 46 * std::pow(rnd(), 1.4), s = (rnd() - 0.5) * (14 + f * 0.7), x = c.x + sn * f + cs * s, z = c.z + cs * f - sn * s, V = w.Speed(x, z) * lee; if (V < 6.5) continue; const double y = std::max(world.GroundAt(x, z), -1e6); double r = 0; const double g = RoadY(x, z, r) && std::fabs(r - y) < 1.2 ? std::max(r, y) : y, k = sat((V - 6.5) / 9), life = 1.0 + rnd() * 0.9;
		for (int i = 0; i < 3; i++) { const double b = i * (0.55 + 0.3 * rnd()); Emit(x - w.dx * b + R(0.12), g + 0.05 + 0.10 * rnd(), z - w.dz * b + R(0.12), w.dx * V * 0.8 + R(0.3), 0.06 + 0.10 * rnd(), w.dz * V * 0.8 + R(0.3), 0.20 + 0.12 * rnd(), 0.85 + 0.5 * k, life, (snow ? 0.13 : 0.085) * (0.45 + 0.55 * k), col); }
	}
	if ((shed -= dt) > 0) return; shed = 0.12 + rnd() * 0.3; world.Wide(c.x + sn * 26, c.z + cs * 26, 30, crowns); if (crowns.empty()) return; const Solid& o = *crowns[size_t(rnd() * crowns.size()) % crowns.size()]; if (o.kind != 't' || o.H < 4) return; const double V = w.Speed(o.x, o.z) * lee; if (V < 5.5 || rnd() > (V - 4) * 0.09) return;
	for (int n = 0; n < (snow ? 3 : 4); n++)
	{
		const double a = rnd() * kTau, r = std::sqrt(rnd()) * o.H * 0.2, x = o.x + std::cos(a) * r, z = o.z + std::sin(a) * r, y = o.y + o.H * (0.4 + 0.45 * rnd());
		if (snow) { Emit(x, y, z, w.dx * V * 0.45, -0.5 - rnd() * 0.5, w.dz * V * 0.45, 0.22, 1.1, 1.4 + rnd(), 0.16, col); for (int i = 0; i < 4; i++) Fly(x + R(0.4), y + R(0.3), z + R(0.4), w.dx * V * 0.5 + R(0.5), -0.6, w.dz * V * 0.5 + R(0.5), 1.6, 0.012 + 0.014 * rnd(), 0.008, col, 0.9, 3.0, o.y, 0.02); continue; }
		if (leaves.empty()) return; Leaf* b = nullptr; double far = 80; for (int j = 0; j < 8; j++) { Leaf& l = leaves[size_t(rnd() * leaves.size())]; const double dx = l.x - c.x, dz = l.z - c.z, d2 = dx * dx + dz * dz; if (!l.air && d2 > far) { far = d2; b = &l; } } if (!b) continue; b->x = x; b->y = y; b->z = z; b->g = o.y + 0.03; b->vx = w.dx * V * 0.3; b->vy = 0.2; b->vz = w.dz * V * 0.3; b->a = rnd() * 6; b->air = b->ok = b->moved = true;
	}
}
/** Para z rozbitej chłodnicy i dym z opony ocierającej o skrzywiony wahacz. */
void Effects::Ailing(double dt, const Simulation& sim, const Damage& D)
{
	const Car& c = sim.car; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw); const auto H = [this] { return rnd() - 0.5; };
	if (D.cool >= 0.22) { steam += dt * (5 + 16 * D.cool + 14 * D.heat); while (steam > 1) { steam--; const double z = car.zf - 0.35 - rnd() * 0.3, x = H() * 0.9, k = 0.84 + 0.12 * rnd(); Emit(c.x + sn * z + cs * x, c.y + 0.78, c.z + cs * z - sn * x, c.vx * 0.55 + H(), 0.9 + rnd() * 0.9, c.vz * 0.55 + H(), 0.16, 1.1 + D.heat, 0.9 + rnd() * 1.1, (0.20 + 0.20 * D.heat) * std::min(1.0, 0.4 + D.cool), {float(k), float(k), float(k * 1.02)}); } }
	if (D.rub > 0 && c.speed > 6 && rnd() < dt * 14) { const size_t i = size_t(std::max_element(D.arm.begin(), D.arm.end()) - D.arm.begin()); const Wheel& w = c.wheels[i]; Emit(w.x, w.y + 0.45, w.z, c.vx * 0.4 + H(), 0.5, c.vz * 0.4 + H(), 0.14, 1.3, 0.8, 0.1, {.55f, .55f, .57f}); }
}
void Effects::Hit(const drift::Hit& h, const Car& c)
{
	const Rgb d = Of(th.dust); const char k = h.o ? h.o->kind : 0; const bool wood = k == 't' || k == 's';
	// z korony lecą liście, igły albo śnieg
	if (k == 't' && h.v > 0.6) { const bool snow = th.cover == "snow"; const double H = h.o->H > 0 ? h.o->H : 6; const int n = int(std::min(60.0, 6 + h.v * 5) * std::min(1.0, 0.4 + q.leaves / 380.0)); for (int i = 0; i < n; i++) { const double a = rnd() * 6.28, r = std::pow(rnd(), 0.6) * H * 0.24, y = h.o->y + H * (0.35 + rnd() * 0.5), x = h.o->x + std::cos(a) * r, z = h.o->z + std::sin(a) * r; if (snow) { if (i % 2) Emit(x, y, z, R(0.6) - h.nx, -0.6 - rnd(), R(0.6) - h.nz, 0.3, 1.5, 1.2 + rnd(), 0.26, d); else Fly(x, y, z, R(1), -1, R(1), 1.4, 0.03 + rnd() * 0.05, 0.01, {.8f, .83f, .88f}, 1, 8, h.o->y + 0.03, 0.05); } else if (leaves.size() && i % 4)
		{
			// prawdziwy liść z puli: bierze ten, który leży najdalej od oczu
			Leaf* b = nullptr; double far = 100; for (int j = 0; j < 12; j++) { Leaf& l = leaves[size_t(rnd() * leaves.size())]; const double dx = l.x - c.x, dz = l.z - c.z, d2 = dx * dx + dz * dz; if (!l.air && d2 > far) { far = d2; b = &l; } } if (!b) continue; b->x = x; b->y = y; b->z = z; b->g = h.o->y + 0.03; b->vx = R(1.3) - h.nx * 0.8; b->vy = R(0.6); b->vz = R(1.3) - h.nz * 0.8; b->a = rnd() * 6; b->air = b->ok = b->moved = true;
		}
		else if (th.treeCols.size()) Fly(x, y, z, R(1.3) - h.nx * 0.8, R(0.6), R(1.3) - h.nz * 0.8, 2 + rnd() * 2.4, th.trees == "fir" ? 0.012 : 0.026, 0.012, Of(th.treeCols[size_t(rnd() * th.treeCols.size())]) * (0.7 + rnd() * 0.6), 1, 1.1 + rnd(), h.o->y + 0.04, 0); } }
	if (k && k != 'p' && h.v > 1)
	{
		const Rgb B = wood ? Rgb{.16f, .1f, .055f} : d * 0.8; for (int i = 0; i < std::min(18.0, h.v * 2.4); i++) Fly(h.x + R(0.2), h.y + 0.3 + rnd() * 0.6, h.z + R(0.2), h.nx * rnd() * 3 + R(3), 0.6 + rnd() * 2.4, h.nz * rnd() * 3 + R(3), 0.8, 0.014, 0.03, B, 1, 9.8, h.y + 0.02, 0.2);
		if (!wood) for (int i = 0; i < std::min(8.0, h.v); i++) Emit(h.x + R(0.4), h.y + 0.3 + rnd() * 0.4, h.z + R(0.4), h.nx * 1.2 + R(1), 0.5, h.nz * 1.2 + R(1), 0.3, 1.6, 0.9 + rnd() * 0.6, 0.16, d); if (wood || h.v < 4) return;
	}
	const int n = int(std::min(16.0, 2 + h.v * 3 + (h.vt > 5 ? 3 : 0))); for (int i = 0; i < n; i++) { const double s = 0.3 + rnd() * 0.7; Fly(h.x + R(0.1), h.y + 0.35 + rnd() * 0.4, h.z + R(0.1), c.vx * s + h.nx * rnd() * 3 + R(2.5), rnd() * 4.2, c.vz * s + h.nz * rnd() * 3 + R(2.5), 0.3 + rnd() * 0.5, 0.012, 0.035, {14, float(6 + rnd() * 3), 1.6f}, 0, 9.8, h.y + 0.02, 0.45); }
}
void Effects::Shatter(double X, double Y, double Z, double ox, double oz, double e, const std::vector<int>& lamps, const Car& c)
{
	for (int i = 0; i < 5 + e * 34; i++) { const double k = 0.3 + rnd() * 0.7, m = 0.6 + rnd() * 0.7; Fly(X + R(0.25), Y + R(0.2), Z + R(0.25), c.vx * k + ox * rnd() * 3 + R(2.5), 0.6 + rnd() * 3.6, c.vz * k + oz * rnd() * 3 + R(2.5), 1.1 + rnd() * 0.9, 0.012 + rnd() * 0.02, 0.012, i % 3 ? car.paint * m : Rgb{.02f, .02f, .022f}, 1, 9.8, c.y + 0.02, 0.32); }
	for (int l : lamps) for (int i = 0; i < 18; i++) Fly(X + R(0.15), Y + 0.1 + R(0.075), Z + R(0.15), c.vx * 0.6 + R(2.5), 0.8 + rnd() * 2.6, c.vz * 0.6 + R(2.5), 1 + rnd(), 0.009, 0.012, l > 1 ? Rgb{.5f, .03f, .02f} : Rgb{.75f, .8f, .85f}, 1, 9.8, c.y + 0.02, 0.4);
}
void Effects::Bump(double x, double y, double z, double vx, double vz, double v, double mass, bool rock, double floor) { if (v <= 4) return; const double k = v * std::min(1.0, 0.14 + mass / 260); const bool metal = mass > 200 && !rock; for (int i = 0; i < std::min(14.0, 2 + k); i++) Fly(x + R(0.2), y + 0.1, z + R(0.2), vx * 0.6 + R(2.5), 1 + rnd() * 3, vz * 0.6 + R(2.5), metal ? 0.45 : 0.7, metal ? 0.012 : 0.018, metal ? 0.035 : 0.02, metal ? Rgb{14, 6.5f, 1.7f} : Of(th.dust), metal ? 0 : 1, 9.8, floor); }
void Effects::Scatter(char m, double x, double y, double z, double vx, double vz, double k, double floor)
{
	const Rgb Sand{.50f, .39f, .245f}, Wood{.40f, .27f, .15f}, Snow{.80f, .84f, .90f}, Straw{.52f, .38f, .14f}, Card{.36f, .25f, .15f}, Stone{.34f, .33f, .31f}, Red{.75f, .12f, .03f}, Dark{.03f, .03f, .032f}; const Rgb D = Of(th.dust);
	const auto bits = [&](int n, const Rgb& c, double life, double w, double len, double up, double wide, double grav) { for (int i = 0; i < n; i++) Fly(x + R(0.28), y + rnd() * 0.35, z + R(0.28), vx * (0.35 + rnd() * 0.75) + R(wide), rnd() * up, vz * (0.35 + rnd() * 0.75) + R(wide), life * (0.6 + rnd() * 0.8), w * (0.5 + rnd()), len * (0.5 + rnd()), c * (0.6 + rnd() * 0.7), 1, grav, floor, 0.25); };
	const auto cloud = [&](int n, const Rgb& c, double size, double op, double life) { for (int i = 0; i < n; i++) Emit(x + R(0.35), y + rnd() * 0.3, z + R(0.35), vx * 0.3 + R(1.2), 0.3 + rnd() * 0.9, vz * 0.3 + R(1.2), size, size * 3.4, life * (0.7 + rnd() * 0.6), op, c); };
	const int N = int(4 + 26 * k); if (m == 'w') { bits(N, Wood, 1.6, 0.012, 0.055, 1.5 + 3.5 * k, 2.6, 9.8); cloud(int(1 + 4 * k), Rgb{.42f, .34f, .25f}, 0.28, 0.10, 0.9); } else if (m == 's') { bits(24 + int(70 * k), Sand, 1.1, 0.010, 0.014, 2.0 + 3.5 * k, 2.8, 9.8); cloud(6 + int(14 * k), Sand, 0.34, 0.30, 1.2); } else if (m == 'n') { bits(12 + int(50 * k), Snow, 1.2, 0.028, 0.022, 1.5 + 3 * k, 2.6, 9.8); cloud(4 + int(12 * k), Snow, 0.36, 0.30, 1.1); }
	else if (m == 'h') { bits(16 + int(60 * k), Straw, 2.6, 0.006, 0.09, 1.5 + 3 * k, 2.4, 3.2); cloud(2 + int(6 * k), Straw * 0.9, 0.3, 0.12, 1.2); } else if (m == 'c') { bits(N / 2, Card, 1.6, 0.03, 0.05, 1.5 + 2 * k, 2.2, 5.5); cloud(int(1 + 2 * k), D, 0.24, 0.08, 0.8); } else if (m == 'b') { bits(N, Stone, 1.2, 0.016, 0.018, 1.5 + 3 * k, 2.6, 9.8); cloud(int(2 + 6 * k), Stone, 0.28, 0.16, 1); } else if (m == 'p') bits(N / 3, Red, 1.3, 0.016, 0.022, 1.5 + 2.5 * k, 2.4, 9.8); else if (m == 'r') cloud(int(1 + 3 * k), Dark * 4, 0.2, 0.10, 0.7); else bits(N / 2, Rgb{14, 6.5f, 1.7f}, 0.4, 0.010, 0.03, 1 + 3 * k, 2.6, 9.8);
}
void Effects::Brush(double x, double y, double z, double H, double vx, double vz, double k)
{
	const bool snow = th.cover == "snow"; const int n = int((4 + 16 * k) * std::min(1.0, 0.4 + H * 0.35)); for (int i = 0; i < n; i++)
	{
		const double a = rnd() * 6.28, r = std::sqrt(rnd()) * H * 0.35, h = y + H * (0.2 + rnd() * 0.7), s = 0.15 + rnd() * 0.45; if (snow) { if (i % 3 == 0) Emit(x + std::cos(a) * r, h, z + std::sin(a) * r, vx * s, 0.4 + rnd(), vz * s, 0.22, 1.1, 0.9 + rnd() * 0.5, 0.24, {.80f, .84f, .90f}); else Fly(x + std::cos(a) * r, h, z + std::sin(a) * r, vx * s + R(1.4), rnd() * 2, vz * s + R(1.4), 1.1, 0.012 + rnd() * 0.02, 0.012, {.80f, .83f, .88f}, 1, 7, y + 0.03, 0.05); }
		else if (th.treeCols.size()) Fly(x + std::cos(a) * r, h, z + std::sin(a) * r, vx * s + R(1.6), 0.4 + rnd() * 2.2, vz * s + R(1.6), 1.6 + rnd() * 2.0, 0.010 + rnd() * 0.012, 0.012, Of(th.treeCols[size_t(rnd() * th.treeCols.size())]) * (0.7 + rnd() * 0.6), 1, 1.5 + rnd() * 1.5, y + 0.03, 0);
	}
}
void Effects::Vent(double x, double y, double z, double dt, const Car& c)
{
	const double puls = 0.65 + 0.35 * std::sin(time * 0.9 + x * 0.7 + z * 1.3), dx = c.x - x, dz = c.z - z, near = 1 - smooth(9, 40, dx * dx + dz * dz); double n = 7 * puls * dt; for (n += rnd(); n > 1; n--) { const double k = 0.50 + 0.10 * rnd(); Emit(x + R(0.20), y + 0.06, z + R(0.20), R(0.22) + c.vx * 0.22 * near, 0.75 + rnd() * 0.65, R(0.22) + c.vz * 0.22 * near, 0.26, 1.7 + rnd() * 1.4, 2.6 + rnd() * 2.0, 0.15 + 0.11 * rnd(), {float(k), float(k * 1.02), float(k * 1.05)}); }
}
void Effects::Pour(bool water, double x, double y, double z, double dx, double dz, double k, double dt, double floor)
{
	double n = (water ? 260 : 170 * k) * dt; for (n += rnd(); n > 1; n--) { if (water) { const double a = rnd() * 6.28, s = 0.3 + rnd() * 0.9; Fly(x + R(0.05), y + 0.1 + rnd() * 0.3, z + R(0.05), std::cos(a) * s, 7.5 + rnd() * 3.2, std::sin(a) * s, 1.8, 0.010 + rnd() * 0.012, 0.05, {.58f, .64f, .70f}, 0.75, 9.8, floor, 0.12); if (rnd() < 0.10) Emit(x + R(0.3), y + 1 + rnd() * 2.6, z + R(0.3), R(0.5), 0.5, R(0.5), 0.35, 1.3, 1, 0.12, {.72f, .77f, .82f}); }
		else { Fly(x + R(0.10), y + R(0.05), z + R(0.10), dx * (0.3 + rnd() * 0.7) + R(0.25), 0.2, dz * (0.3 + rnd() * 0.7) + R(0.25), 0.7, 0.006 + rnd() * 0.006, 0.02, {.50f, .39f, .245f}, 1, 9.8, floor, 0.05); if (rnd() < 0.05) Emit(x, floor + 0.08, z, R(0.4), 0.15, R(0.4), 0.14, 0.5, 0.8, 0.12, {.50f, .39f, .245f}); } }
}
void Effects::Snap(double x, double y, double z, const Car& c) { for (int i = 0; i < 14; i++) Fly(x, y + 0.6, z, c.vx * rnd() + R(2.5), rnd() * 4, c.vz * rnd() + R(2.5), 0.5, 0.013, 0.03, {14, 7, 1.8f}, 0, 9.8, y, 0.45); }
void Effects::Torn(double x, double z, bool stone, const Car& c) { for (int i = 0; i < (stone ? 10 : 4); i++) Emit(x + R(0.5), c.y + 0.4, z + R(0.5), c.vx * 0.3 + R(1.5), 0.8, c.vz * 0.3 + R(1.5), 0.3, 1.8, 0.9 + rnd(), 0.22, Of(th.dust)); }
void Effects::Backfire(const Car& c)
{
	flash = 0.09; const double sn = std::sin(c.yaw), cs = std::cos(c.yaw); for (const FxCar::Pipe& e : car.pipes)
	{
		for (int i = 0; i < 2; i++) { Flame& o = flames[fi]; fi = (fi + 1) % flames.size(); o = Flame(); o.x = e.x; o.y = e.y; o.z = e.z - i * 0.04; o.l = 0.075 + rnd() * 0.075; o.s = float(rnd()); o.L = 0.34 + rnd() * 0.34; o.w = 0.09 + rnd() * 0.05; o.dx = R(0.16); o.up = 0.05 + rnd() * 0.14; }
		for (int i = 0; i < 4; i++) Fly(c.x + sn * e.z + cs * e.x, c.y + e.y, c.z + cs * e.z - sn * e.x, c.vx - sn * (3 + rnd() * 6) + R(1), R(0.8) + 0.3, c.vz - cs * (3 + rnd() * 6) + R(1), 0.12 + rnd() * 0.2, 0.004, 0.012, {15, 6, 1.2f}, 0, 4, c.y + 0.02);
	}
}
bool Effects::JetOf(const Flame& f, const Car& c, Jet& o) const { if (f.l <= 0 || !f.m) return false; const double s = std::sin(c.yaw), k = std::cos(c.yaw), a = 1 - f.l / f.m, dx = -s + k * f.dx, dz = -k - s * f.dx, l = std::sqrt(dx * dx + f.up * f.up + dz * dz), g = 0.55 + 0.45 * std::min(1.0, a * 5); o = {c.x + s * f.z + k * f.x, c.y + f.y, c.z + k * f.z - s * f.x, dx / l, f.up / l, dz / l, a, f.L * g, f.w * g, f.s}; return true; }
}
