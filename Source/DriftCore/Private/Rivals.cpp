#include "Drift/Rivals.h"
#include "Drift/Scenery.h"
namespace drift {
const std::array<Diff, 3>& Diffs() { static const std::array<Diff, 3> D{{{"ŁATWY", 0.5, 0.1, 0.92, 1}, {"ŚREDNI", 0.68, 0.07, 1, 1.6}, {"TRUDNY", 0.83, 0.03, 1.08, 2.4}}}; return D; }
static const char* NAMES[] = {"KAITO", "MIRA", "VOSS", "LENA", "RYO", "NOVA", "TASK", "IZU"}; static const char* COLORS[] = {"#e8b21a", "#1d6fd1", "#c31f1f", "#2f9e52", "#7a3bd0", "#e06a1b", "#d9dde2", "#111418"};
double FreeLane(double s, const std::vector<P2>& others, double hw) { double best = 0, far = -1; for (double d : {0.0, 2.1, -2.1, 3.4, -3.4}) { if (std::fabs(d) > hw - 1.2) continue; double m = 99; for (const P2& o : others) m = std::min(m, hyp((o[0] - s) * 0.5, o[1] - d)); if (m > far + 0.4) { far = m; best = d; } if (m > 2.6) return d; } return best; }
/** Przesuwa auto razem z obrazem, ale nie dalej niż do bariery. Zwraca część przesunięcia, której nie dało się wykonać. */
static double shift(Simulation& s, double dx, double dz) {
	double k = 1; const Proj& p = s.proj; if (!s.off) { const double l = dx * p.lx + dz * p.lz; double &to = l > 0 ? s.clearL : s.clearR, &from = l > 0 ? s.clearR : s.clearL; const double room = std::max(0.0, to); if (std::fabs(l) > room) k = room / std::fabs(l); to -= std::fabs(l) * k; from += std::fabs(l) * k; }
	s.car.x += dx * k; s.car.z += dz * k; for (Pose* q : {&s.view, &s.prev}) { q->x += dx * k; q->z += dz * k; } return 1 - k;
}
double Overlap(const Simulation& a, const Simulation& b) { if (hyp(a.car.x - b.car.x, a.car.z - b.car.z) > a.car.spec->hullR + b.car.spec->hullR) return 0; std::vector<P2> P, Q; Outline(a.car, P); Outline(b.car, Q); Bite c; return HullBite(P, Q, {0, 0}, c) ? c.d : 0; }
void Collide(const std::vector<Simulation*>& sims, std::vector<CarHit>& all, Hit& mine) {
	mine = Hit(); std::vector<P2> P, Q; for (int it = 0; it < 8; it++) { bool any = false;
		for (int a = 0; a < static_cast<int>(sims.size()); a++) for (int b = a + 1; b < static_cast<int>(sims.size()); b++) {
			Simulation &SA = *sims[a], &SB = *sims[b]; Car &A = SA.car, &B = SB.car; const double R = A.spec->hullR + B.spec->hullR, qx = A.x - B.x, qz = A.z - B.z; if (std::fabs(A.y - B.y) > 1.25 || qx * qx + qz * qz > R * R) continue;
			Outline(A, P); Outline(B, Q); Bite c; if (!HullBite(P, Q, {(A.x + B.x) / 2, (A.z + B.z) / 2}, c)) continue; any = true; const double nx = c.nx, nz = c.nz, d = c.d;
			if (it == 0) { // impuls w środku strefy styku, z tarciem blachy o blachę
				const double px = c.px, pz = c.pz, ax = px - A.x, az = pz - A.z, bx = px - B.x, bz = pz - B.z, rvx = A.vx + A.r * az - B.vx - B.r * bz, rvz = A.vz - A.r * ax - B.vz + B.r * bx, vn = rvx * nx + rvz * nz;
				if (vn < 0 && A.body.on && B.body.on) { // pełne bryły: styk na wysokości zderzaków, więc auta też się przechylają i podbijają
					A.Take(); B.Take(); const V3 p{px, (A.body.x.y + B.body.x.y) / 2 - 0.04, pz}, n{nx, 0, nz}, u = A.body.Vel(p) - B.body.Vel(p); const double w = u.Dot(n); const auto K3 = [&](const V3& k) { const V3 a = (p - A.body.x).Cross(k), b = (p - B.body.x).Cross(k); return 1 / A.m + 1 / B.m + a.Dot(A.body.Spin(a)) + b.Dot(B.body.Spin(b)); };
					if (w < 0) { const double j = -w * (1 + (w > -0.4 ? 0 : 0.1 * (1 + 2.2 * std::exp(w / 2.5)))) / K3(n); V3 J = n * j; const V3 t = u - n * w; if (const double l = t.Len(); l > 1e-6) { const V3 k = t * (-1 / l); J += k * std::min(0.35 * j, l / K3(k)); } const double wa = A.body.w.y, wb = B.body.w.y; A.body.Push(J, p); B.body.Push(J * -1, p); A.Jar(J.Len() / A.m + std::fabs(A.body.w.y - wa) * 1.3); B.Jar(J.Len() / B.m + std::fabs(B.body.w.y - wb) * 1.3); } A.Give(); B.Give();
					CarHit H; H.a = a; H.b = b; H.h.v = -vn; H.h.vt = std::fabs(rvx * -nz + rvz * nx); H.h.x = px; H.h.z = pz; H.h.y = A.y; H.h.nx = nx; H.h.nz = nz; all.push_back(H); if (a == 0 && -vn > (mine.v > 0 ? mine.v : 0.5)) mine = H.h;
				} else if (vn < 0) { const double tx = -nz, tz = nx, vt = rvx * tx + rvz * tz; const auto K = [&](double ux, double uz) { const double u = az * ux - ax * uz, v = bz * ux - bx * uz; return 1 / A.m + 1 / B.m + u * u / A.Iz + v * v / B.Iz; }; const double j = (-1.15 * vn) / K(nx, nz), f = std::max(-0.22 * j, std::min(0.22 * j, -vt / K(tx, tz))), jx = j * nx + f * tx, jz = j * nz + f * tz; const auto ap = [&](Car& q, double s, double rx, double rz) { q.vx += (s * jx) / q.m; q.vz += (s * jz) / q.m; q.r += ((s * (rz * jx - rx * jz)) / q.Iz) * 0.6; }; ap(A, 1, ax, az); ap(B, -1, bx, bz);
					CarHit H; H.a = a; H.b = b; H.h.v = -vn; H.h.vt = std::fabs(vt); H.h.x = px; H.h.z = pz; H.h.y = A.y; H.h.nx = nx; H.h.nz = nz; all.push_back(H); if (a == 0 && -vn > (mine.v > 0 ? mine.v : 0.5)) mine = H.h; } }
			const double wa = B.m / (A.m + B.m), e = d + 0.002, ra = shift(SA, nx * e * wa, nz * e * wa), rb = shift(SB, -nx * e * (1 - wa), -nz * e * (1 - wa)); if (ra > 0) shift(SB, -nx * e * wa * ra, -nz * e * wa * ra); if (rb > 0) shift(SA, nx * e * (1 - wa) * rb, nz * e * (1 - wa) * rb);
		} if (!any) break; }
}
static Tune tuneOf(const CarSpec& K, const CarSpec& P, double power, const Diff& D, int i) { Tune t; const double want = ((P.hp * (power ? power : 1)) / P.mass) * D.power * (1 - 0.03 * i); t.power = clampd((want * K.mass) / K.hp, 0.45, 1.8); return t; }
static int indexOf(const std::string& id) { const auto& L = Cars(); for (size_t i = 0; i < L.size(); i++) if (L[i].id == id) return static_cast<int>(i); return 0; }
Rival::Rival(int i, int n, const Track& path, double mu, int diff, const std::string& playerCar, double power, int seed, double k, double harm) : i(i), n(n), D(Diffs()[static_cast<size_t>(clampd(diff, 0, 2))]), name(NAMES[(i + seed) % 8]), carId(Cars()[(indexOf(playerCar) + 1 + i + seed) % Cars().size()].id), tune(tuneOf(CarOf(carId), CarOf(playerCar), power, D, i)), sim(path, CarOf(carId), tune, 3, mu), bot(sim, 0, 1, false), wounds(CarOf(carId), harm), hurt(harm >= 0) {
	D.pace *= k; bot.pace = D.pace; const std::string& own = CarOf(carId).color; color = COLORS[(i * 3 + seed) % 8]; if (color == own) color = COLORS[(i * 3 + seed + 1) % 8]; sim.car.level = 0; Grid(); }
void Rival::Enter(World& w, Scenery& q, const Simulation& player) { sim.world = &w; q.Join(sim); sim.breeze = player.breeze; sim.puddles = player.puddles; sim.firm = player.firm; sim.car.dazeK = 1; sim.Real(); Grid(); }
void Rival::Grid() { fresh.clear(); returns = 0; const int k = n - i; const Track& P = sim.path; const double s = P.startS + k * 6.5, hw = P.At(s).hw, d = (k % 2 ? 1 : -1) * hw * 0.42; sim.Place(s, 0, d); bot = Bot(sim, d, D.pace, false); time = -1; stuck = clock = 0; view = sim.view; lane = d; }
void Rival::Update(double dt, bool run, double playerS, const std::vector<Simulation*>& all, double raceTime) {
	Car& c = sim.car; c.dmg = hurt ? &wounds.dmg : nullptr; clock += dt; if (!run) { view = sim.Update(0, bot.input); c.rpm = damp(c.rpm, c.spec->idle * 2.6, 3, dt); return; }
	bot.pace = D.pace * (1 - 0.018 * i) * (1 + D.band * clampd((playerS - sim.s) / 50, -1, 1));
	// szukanie wolnego pasa: jeśli ktoś wolniejszy jest tuż przed nami, omijamy go z drugiej strony
	const double hw = sim.proj.hw ? sim.proj.hw : 4; double want = 0, near = 16; for (const Simulation* o : all) { if (o == &sim || o->off) continue; const double d = o->s - sim.s; if (d > -5 && d < near && c.speed > o->car.speed - 3) { near = d; want = o->proj.d > sim.proj.d * 0.3 ? -hw * 0.55 : hw * 0.55; } } lane = damp(lane, want, 1.6, dt); bot.lane = lane;
	if (time >= 0) bot.pace = 0.25; view = sim.Update(dt, bot.input, [this, raceTime](double h) { const double st = bot.input.steer; bot.Update(h); if (sim.car.daze > 0) { calm += h; if (calm < 0.38) { bot.input.steer = st; bot.input.throttle = std::min(bot.input.throttle, 0.3); } } else calm = 0; /* zaskoczony kierowca reaguje po chwili */ if (sim.world && time >= 0 && raceTime - time > 3) { bot.input.throttle = bot.input.handbrake = 0; bot.input.brake = sim.car.speed > 0.5 ? 0.3 : 0; } /* za metą zwalnia i staje */ }); for (const Hit& h : sim.hits) { if (hurt) wounds.Wreck(c, h, 1, clock); if (sim.world && fresh.size() < 32) fresh.push_back(h); } sim.hits.clear(); if (hurt) wounds.dmg.Update(dt, c.throttle, c.speed);
	if (sim.world) { // poza drogą, na dachu albo zaklinowany: po chwili wraca na trasę jak gracz
		stuck = c.speed < 1.5 && time < 0 ? stuck + dt : std::max(0.0, stuck - dt * 2); const double at = sim.off ? sim.offS : sim.s;
		if ((sim.off && (sim.offT > 2.5 || hyp(c.x - sim.proj.cx, c.z - sim.proj.cz) - sim.proj.hw > 75)) || sim.lying > 1.8 || stuck > 4) { std::vector<P2> L; for (const Simulation* o : all) if (o != &sim) L.push_back({o->s, o->proj.d}); if (hurt) wounds.dmg.PatchUp(); const double to = clampd(at + 2, 6, sim.path.Length() - 8.0); lane = FreeLane(to, L, sim.path.At(to).hw); sim.Place(to, 0, lane); bot = Bot(sim, lane, bot.pace, false); view = sim.view; stuck = 0; if (time < 0) returns++; }
	} else { stuck = c.speed < 1.5 && time < 0 ? stuck + dt : 0; } if (!sim.world && stuck > 2.5) { sim.Place(sim.s + 2); stuck = 0; } if (time < 0 && sim.path.finishS && sim.s >= sim.path.finishS) time = raceTime;
}
int PlaceOf(double s, double time, bool done, const std::vector<std::unique_ptr<Rival>>& rivals) { int n = 1; for (const auto& r : rivals) n += r->time >= 0 ? !done || r->time < time : !done && r->sim.s > s; return n; }
}
