#include "Drift/Drive.h"
namespace drift {
const Input& Bot::Update(double dt) {
	Car& c = sim.car; const bool sure = c.assist < 2, hard = c.level == 2; const Track& P = sim.path; const double v = std::max(c.speed, 1.0); const int n = P.Length() - 2; const auto at = [n](double s) { return static_cast<int>(std::min<double>(n, std::max(0.0, jsRound(s)))); };
	const double look = 5 + v * 0.42; const int i = at(sim.s + look);
	// lód widać dopiero z bliska: kierowca odchyla tor, jeśli obok jest miejsce, a przed płatem trochę zwalnia
	double iced = 1e9; if (sim.firm && sim.firm->ice) { double to = 0; for (double q = 4; q < 6 + v * 0.9; q += 3) { double c0, b0; sim.firm->Lane(sim.s + q, c0, b0); if (b0 < 0.3) continue; const double hw = P.hw[at(sim.s + q)], line = lane, gap = b0 + 1.1 - std::fabs(line - c0); if (gap <= 0) continue; const double L = c0 + b0 + 1.1, R = c0 - b0 - 1.1; if (L < hw - 1.0 || R > 1.0 - hw) to = (L < hw - 1.0 && (R <= 1.0 - hw || std::fabs(L - line) < std::fabs(R - line)) ? L : R) - line; else if (q < iced) iced = q; break; } dodge += clampd(to - dodge, -2.6 * dt, 2.6 * dt); } const double kAp = P.k[at(sim.s + look)], off = clampd(kAp * 60 * P.S, -1, 1) * P.hw[i] * 0.3 * (std::fabs(lane) > 0.6 ? 0.4 : 1) + lane + dodge, tx = P.x[i] + std::cos(P.h[i]) * off, tz = P.z[i] - std::sin(P.h[i]) * off;
	double worn = 1; if (c.body.on && c.dmg) { const auto& G = c.dmg->grip; worn = std::max(0.5, std::min(G[0] + G[1], G[2] + G[3]) / 2); } /* pogięte zawieszenie: kierowca wchodzi w zakręty wolniej */
	const double wantH = std::atan2(tx - c.x, tz - c.z), trav = c.speed > 2 ? std::atan2(c.vx, c.vz) : c.yaw, err = wrapPi(wantH - trav); double vmax = 60;
	for (double q = 0; q < 8 + v * 1.9; q += 2) { const double k = std::fabs(P.k[at(sim.s + q)]), lim = std::sqrt((10.4 * worn * c.muTrack * pace * (sure ? (hard ? 0.86 : 0.94) : 1)) / std::max(k, 0.004)), al = std::sqrt(lim * lim + 2 * 5.5 * worn * std::min(1.0, c.muTrack * 1.05) * q); if (al < vmax) vmax = al; } if (iced < 1e8) vmax = std::min(vmax, std::max(13.0, vmax * 0.86));
	const double kNow = P.k[at(sim.s + 4 + v * 0.35)]; const bool drifting = std::fabs(c.beta) > 12 * kDeg; double st = err * 3.2, goal = 0;
	if (drift && std::fabs(kNow) > 1 / (75 * P.S)) { goal = -sgn(kNow) * (sure ? (hard ? 24 : 26) : 34) * kDeg * smooth(6, 13, v); st = err * 2.6 + (c.beta - goal) * 1.5 - c.r * 0.22 + kNow * 9; }
	if (sure) st = err * 2.6 + (c.beta - goal) * (hard ? 2.4 : 2.2) - (c.r - v * kNow * 0.8) + kNow * 9;
	cool -= dt; hbT -= dt; if (drift && !drifting && std::fabs(kNow) > 1 / (68 * P.S) && v > 9 && cool <= 0 && sgn(err ? err : kNow) == sgn(kNow)) { hbT = 0.6; cool = 1; }
	if (std::fabs(c.beta) > 19 * kDeg) hbT = 0;
	st = clampd(st, -1, 1); const double rate = sure ? 9 : 7; steer += clampd(st - steer, -rate * dt, rate * dt); input.steer = steer; input.handbrake = hbT > 0 ? 1 : 0;
	const double e = vmax - v; input.throttle = clampd(e * 0.55 + (drifting ? 0.72 : 0.35), 0, 1); input.brake = e < -2 ? clampd((-e - 2) * 0.22, 0, 1) : 0;
	if (sure) { const double g0 = std::max(std::fabs(goal), 14 * kDeg); input.throttle *= 1 - 0.92 * smooth(g0 + 3 * kDeg, g0 + 24 * kDeg, std::fabs(c.beta)); if (!drifting && c.road->loose) input.throttle *= 1 - 0.75 * smooth(0.6, 1.8, (std::max(c.wheels[2].omega, c.wheels[3].omega) * c.spec->wheelR - c.vf) / std::max(c.vf, 5.0)); }
	// wersja UE: gaz nie ma już ukrytej pomocy, więc kierowca sam odpuszcza, gdy w zakręcie czuje, że tył zaczyna się ślizgać
	if (c.body.on) { const double over = std::max(c.wheels[2].slip, c.wheels[3].slip), turn = smooth(0.15, 0.6, std::fabs(steer)) * smooth(3, 7, v); input.throttle *= 1 - Levels()[c.level].feel * (1 - c.want) * mix(turn, 1, FEEL.gas) * smooth(0.68, 1.02, over); }
	if (input.brake > 0.05) input.throttle = 0;
	held = c.speed < 1 && input.throttle > 0.3 && back <= 0 ? held + dt : 0; if (held > 1.1) { held = 0; back = 1.9; }
	if (back > 0) { back -= dt; const double q = wrapPi(P.h[at(sim.s)] - c.yaw); input.throttle = 0; input.handbrake = 0; input.brake = 1; input.steer = steer = -clampd(q * 2, -1, 1); if (std::fabs(q) < 0.35 && c.vf < -1) back = 0; }
	return input;
}
static const double OUT_T = 0.35, HOLD_T = 0.5, INTO_T = 0.6, LOCK_T = 2;
Comeback::Event Comeback::Update(double dt) { if (!On()) return Event::None; t += dt; if (!moved && t >= OUT_T) { moved = true; return Event::Move; } if (moved && t >= LOCK_T) { Clear(); return Event::Free; } return Event::None; }
double Comeback::Black() const { return !On() ? 0 : t < OUT_T ? smooth(0, OUT_T, t) : 1 - smooth(OUT_T + HOLD_T, OUT_T + HOLD_T + INTO_T, t); }
void PutBack(Simulation& sim, KeySteer& keys, Input& in, Damage* dmg, double d) { const double at = clampd((sim.off ? sim.offS : sim.s) - 4, 6, (sim.path.finishS ? sim.path.finishS : 1e9) - 6); if (dmg) dmg->PatchUp(); keys.v = 0; in.steer = 0; sim.Place(at, 0, d); sim.Update(0, in); }
// ── punktacja ──
void Scoring::Reset(double s) { total = best = longest = bestAngle = angle = 0; hiT = 0; stats.clear(); front = s; trans = offT = hold = 0; spun = false; cool.clear(); lastBreak.clear(); Clear(); for (Zone& z : zones) z.hit = false; }
void Scoring::Clear() { chain = 0; mult = 1; multF = gapT = driftT = driftD = dir = peak = hold = 0; insane = groundBreak = false; longN = 0; active = false; }
void Scoring::Award(const std::string& n, double pts) { double& c = cool[n]; if (c > 0) return; c = n == "WALL KISS" ? 1.2 : 2.5; chain += pts; stats[n]++; if (onEvent) onEvent("bonus", n, pts); }
void Scoring::Bank() { if (chain >= 1) { const double v = jsRound(chain * mult); total += v; best = std::max(best, v); if (onEvent) onEvent("bank", "", v); } Clear(); }
void Scoring::Fail(const std::string& why) { if (chain > 0 && onEvent) onEvent("fail", why, jsRound(chain * mult)); lastBreak = why; Clear(); }
void Scoring::AddMult(double a) { multF = std::min(9.0, multF + a); const int m = 1 + static_cast<int>(std::floor(multF + 1e-6)); if (m > mult) { mult = m; if (onEvent) onEvent("mult", "", m); } }
void Scoring::Update(double dt, Simulation& sim) {
	const double optA = 30 * kDeg, optB = 55 * kDeg, minA = 12 * kDeg; const Car& c = sim.car; const Proj& p = sim.proj; for (auto& q : cool) q.second -= dt; const double ang = std::fabs(c.beta), along = c.vx * std::sin(p.h) + c.vz * std::cos(p.h); const int out = sim.env.surf[0] + sim.env.surf[1] + sim.env.surf[2] + sim.env.surf[3]; angle = ang;
	const double fresh = std::max(0.0, sim.s - front); if (sim.s > front) front = std::min(sim.s, front + 4 + fresh);
	for (Hit& h : sim.hits) if (h.v > (h.car && c.body.on ? 1.5 : 4.2) && !h.seen) { h.seen = true; Fail("KOLIZJA"); }
	if (ang > 100 * kDeg && c.speed > 3) Fail("OBRÓT");
	// wersja UE: znos w c.beta kończy się na 90°, więc obrót poznaje się po aucie jadącym drogą tyłem do przodu albo stojącym tyłem do trasy; do wyprostowania auta nic się nie liczy
	if (c.body.on) { if ((c.speed > 3 && along > 0 && std::atan2(std::fabs(c.vl), c.vf) > 100 * kDeg) || (chain > 0 && std::cos(c.yaw - p.h) < -0.5)) { Fail("OBRÓT"); spun = true; } else if (spun && c.vf > 3 && ang < minA) spun = false; }
	offT = out >= 4 ? offT + dt : 0; if (offT > 0.35) Fail("POZA TRASĄ");
	const bool contact = !sim.air && (!c.body.on || c.body.wheels > 0);
	const bool ok = contact && c.speed > 25 / 3.6 && ang > minA && ang < 95 * kDeg && c.vf > 0 && along > 3 && offT == 0 && !(c.daze > 0) /* obrót po zderzeniu to nie drift */ && !spun;
	hold = ok ? hold + dt : 0;
	if (contact && !ok) groundBreak = true;
	if (ok && hold > 0.12) {
		// Sama utrata kontaktu nie jest ponownym zainicjowaniem driftu.
		if (!active && groundBreak && gapT > 0) AddMult(0.35);
		active = true;
		groundBreak = false;
		const double d = sgn(c.beta); if (dir != 0 && d != dir) { if (driftT > 0.6 && trans < 1.6) Award("CLEAN TRANSITION", 350); AddMult(0.5); peak = 0; } dir = d; trans = 0; gapT = 0; driftT += dt;
		if (fresh > 0) { const double af = ang < optA ? mix(0.35, 1, smooth(minA, optA, ang)) : mix(1, 0.55, smooth(optB, 80 * kDeg, ang)), vf = 0.5 + c.speed / 18, near = std::min(sim.clearL, sim.clearR), nf = 1 + 0.7 * smooth(1.6, 0.25, near), prec = out ? 0.55 : 1; chain += 11 * fresh * af * vf * nf * prec; driftD += fresh; AddMult(fresh * 0.0105 * af);
			if (near < 0.5 && near > 0.02 && c.speed > 10) Award("NEAR MISS", 250); for (Zone& z : zones) if (!z.hit && sim.s > z.s0 && sim.s < z.s1 && p.d * z.side > p.hw - 3.4) { z.hit = true; Award("PERFECT DRIFT", 800); AddMult(0.5); } }
		if (ang > peak) peak = ang; if (ang > 52 * kDeg && ang < 85 * kDeg) { hiT += dt; if (hiT > 0.55) { hiT = -2; Award("HIGH ANGLE", 400); } } else hiT = 0; bestAngle = std::max(bestAngle, ang); longest = std::max(longest, driftT);
		if (driftD > (longN + 1) * 110) { longN++; Award("LONG SLIDE", 500 * longN); } for (Hit& h : sim.hits) if (h.v > 0.35 && h.v <= 2.2 && !h.kiss && !(h.car && c.body.on)) { h.kiss = true; Award("WALL KISS", 300); }
	} else { active = false; trans += dt; if (chain > 0) { gapT += dt; if (gapT > 2.0) Bank(); } }
	if (mult >= 8 && !insane) { insane = true; Award("INSANE COMBO", 2500); }
}
// ── przejazd ──
Run::Run(const Track& t, World* w, const CarSpec& c, const Tune& tune, int level, int assist, double mu) : sim(t, c, tune, assist, mu), bot(sim), wounds(c, Levels()[level].hurt), dmg(wounds.dmg) { sim.world = w; sim.car.level = level; from = t.startS; score.Reset(from); }
void Run::Respawn() { if (!finished && !done && back.Start()) score.Fail("RESET"); }
void Run::Restart() { if (sim.world) sim.world->Mend(); if (sim.side) sim.side->Mend(); wounds.Mend(); mends++; crashes = bumps = laps = 0; hopT = -1; before = hops = 0; done = failed = false; keys.v = keyThrottle = keyBrake = 0; in = Input(); back.Clear(); sim.tears.clear(); sim.Place(from); score.Reset(from); time = 0; returns = 0; n = 0; wasOff = finished = false; fresh.clear(); splits.clear(); }
void Wounds::Mend() { dmg.Reset(); wrecks.clear(); scuffs.clear(); scuffT = -1; }
void Wounds::Wreck(const Car& c, const Hit& h, double sg, double time) {
	const double sn = std::sin(c.yaw), cs = std::cos(c.yaw), dx = h.x - c.x, dz = h.z - c.z, lx = dx * cs - dz * sn, lz = dx * sn + dz * cs, nx = (h.nx * cs - h.nz * sn) * sg, nz = (h.nx * sn + h.nz * cs) * sg; if (h.own) { const HitResult r = h.roof ? dmg.Roof(h.v, h.px, h.pz) : dmg.Hit(h.v, h.px, h.pz, h.fx, h.fz); if (r.ok && !r.land && wrecks.size() < 32) wrecks.push_back(r); return; } const HitResult r = dmg.Hit(h.v * (h.soft ? 0.5 : 1), lx, lz, nx, nz, h.o && h.o->r && h.o->r < 0.7);
	if (r.ok && !r.land) { if (wrecks.size() < 32) wrecks.push_back(r); return; } if (r.ok || h.soft || (h.vt <= 4 && h.v <= 1.2) || time - scuffT <= 0.12) return; scuffT = time; const double l = hyp(nx, nz); if (l > 0.3 && scuffs.size() < 32) { const P2 p = Skin(*c.spec, lx, lz, -nx / l, -nz / l); scuffs.push_back({p[0], p[1], 0.5 + std::min(0.35, h.vt * 0.015)}); }
}
/** Nowe okrążenie jazdy dowolnej: auto jak nowe, punkty zostają. */
void Run::Lap() { const double v = std::min(sim.car.speed, 14.0); wounds.Mend(); mends++; score.front = sim.path.startS; for (Zone& z : score.zones) z.hit = false; sim.tears.clear(); sim.Place(sim.path.startS, v); laps++; }
std::vector<Zone> ZonesOf(const Track& t) {
	std::vector<Zone> out; for (const auto& z : t.zones) out.push_back({z.s0, z.s1, z.side}); if (!out.empty()) return out; const double end = t.Length() - (t.def.endless ? 60 : 0); int id = 0; for (const Corner& c : t.corners) { if (c.end >= end - 2) continue; const int i = id++; if (i % 3 != 1 || c.end - c.start <= 26) continue; bool in = false; for (const Span& q : t.def.tunnels) in |= c.apex > q.s0 - 20 && c.apex < q.s1 + 20; if (!in) out.push_back({c.apex - 11.0, c.apex + 11.0, i % 2 == 0 ? -c.sign : c.sign}); } return out;
}
/** Koniec gotowej drogi na trasie bez końca: krótkie ściemnienie i auto jedzie dalej od początku z tą samą prędkością, serią i punktami. */
void Run::Around() {
	const Track& p = sim.path; glide = p.seam && !sim.off && !sim.air && hopT < 0 && sim.s > p.loopS && !back.On();
	// na drodze z odcinków oba miejsca wyglądają tak samo, więc ściemnienie zostaje tylko dla auta, które długo jest poza drogą
	if (hopT < 0 && !glide) { if (sim.s > p.loopS + (p.seam ? 200 : 0) && !back.On() && (!sim.off || sim.s > p.loopS + 200)) hopT = 0; return; } if (!glide) { const bool was = hopT >= 0.24; hopT += kDt; if (hopT > 0.65) hopT = -1; if (was || hopT < 0.24) return; }
	const double from = sim.s, to = p.loopTo + clampd(from - p.loopS, 0, glide ? 220 : 12); if (glide) { const Proj a = p.At(p.loopS), b = p.At(p.loopTo); shift = V3{b.cx - a.cx, b.cy - a.cy, b.cz - a.cz}; } if (sim.world) sim.world->Mend(); if (sim.side) sim.side->Mend(); if (sim.off || sim.air) sim.Place(to, std::min(sim.car.speed, 14.0)); else sim.Hop(to); before += from - to; score.front = to; for (Zone& z : score.zones) z.hit = false; wasOff = false; hops++;
}
void Run::Checkpoints() {
	const Track& path = sim.path;
	const double length = path.finishS - path.startS;
	if (mode == Mode::Free || length <= 0 || sim.off || back.On()) return;

	constexpr int count = 4;
	while (splits.size() < count && sim.s > path.startS + length * (splits.size() + 1) / (count + 1))
		splits.push_back(time);
}
void Run::Step() {
	sim.car.dmg = hurt ? &dmg : nullptr;
	const uint64_t tick = n++;
	const bool stopped = finished || done;
	if (!stopped) time = RaceTime();
	else if (back.On()) back.Clear();
	if (back.Update(kDt) == Comeback::Event::Move) { { const double at = clampd((sim.off ? sim.offS : sim.s) - 4, 6, (sim.path.finishS ? sim.path.finishS : 1e9) - 6); PutBack(sim, keys, in, hurt ? &dmg : nullptr, lane ? lane(at, sim.path.At(at).hw) : 0); } returns++; }
	if (back.Frozen()) { if (auto_) { bot.Update(kDt); bot.held = 0; } return; }
	if (auto_) in = bot.Update(kDt); else in.steer = hasAnalog ? (keys.v += clampd(analog - keys.v, -9 * kDt, 9 * kDt)) : keys.Update(dir, sim.car.speed, kDt * (sim.car.body.on ? FEEL.keys : 1));
	if (stopped) { in.throttle = in.handbrake = 0; in.brake = sim.car.speed > 1 ? 0.55 : 0; if (auto_) bot.input = in; }
	if (back.On()) { in.throttle = in.brake = in.handbrake = 0; if (auto_) bot.input = in; }
	sim.Step(in); if (!sim.off && !back.On() && !stopped) score.Update(kDt, sim); if (sim.off && !wasOff && !stopped) score.Fail("POZA TRASĄ"); wasOff = sim.off;
	if (tick % 4 == 3) { for (const Hit& h : sim.hits) { if (!h.car) Wreck(h); if (!stopped) Count(h.v); if (fresh.size() < 64) fresh.push_back(h); } sim.hits.clear(); }
	if (hurt) dmg.Update(kDt, sim.car.throttle, sim.car.speed); if (stopped) return; if (auto_ && sim.off && sim.offT > 2.5) Respawn(); if (auto_ && sim.car.body.on) { wedged = sim.car.speed < 1.5 ? wedged + kDt : std::max(0.0, wedged - kDt * 2); if (wedged > 6 && !back.On()) { wedged = 0; Respawn(); } } /* zaklinowany między zaporami */ if (sim.lying > 1.8 && !back.On()) Respawn(); /* auto leży na boku albo dachu */ if (sim.off && tick % 60 == 0 && !back.On()) { const Proj& p = sim.proj; if (hyp(sim.car.x - p.cx, sim.car.z - p.cz) - p.hw > 75) Respawn(); }
	Checkpoints();
	if (sim.path.loopS) Around();
	if (mode == Mode::Endless && crashes >= 3) { score.Bank(); finished = failed = true; return; }
	if (sim.path.finishS && sim.s >= sim.path.finishS) { score.Bank(); if (mode == Mode::Free) Lap(); else finished = true; }
}
}
