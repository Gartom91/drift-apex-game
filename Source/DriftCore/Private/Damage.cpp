#include "Drift/Damage.h"
namespace drift {
static const double V0 = 2.4, V1 = 17;
double Severity(double v) { return clampd((v * v - V0 * V0) / (V1 * V1 - V0 * V0), 0, 1); }
P2 Skin(const CarSpec& s, double x, double z, double ox, double oz) {
	const auto& H = s.hull; const double a = x - ox * 1.2, b = z - oz * 1.2; bool has = false; double best = 0;
	for (size_t i = 0; i < H.size(); i++) { const P2 &p = H[i], &q = H[(i + 1) % H.size()]; const double ex = q[0] - p[0], ez = q[1] - p[1], den = ox * ez - oz * ex; if (std::fabs(den) < 1e-7) continue; const double t = ((p[0] - a) * ez - (p[1] - b) * ex) / den, u = ((p[0] - a) * oz - (p[1] - b) * ox) / den; if (u < -1e-4 || u > 1.0001 || t < 0) continue; if (!has || t > best) { best = t; has = true; } }
	return has ? P2{a + ox * best, b + oz * best} : P2{clampd(x, -0.85, 0.85), clampd(z, -2.1, 2.1)};
}
HitResult Damage::Roof(double v, double x, double z) {
	HitResult o; const double e = Severity(v * 1.35); if (e <= 0) return o; o.ok = true; o.e = e; roof = std::min(1.0, roof + e * 0.8); o.face = "roof"; o.x = x; o.z = z; o.nx = -sgn(x) * 0.35; o.dent = {x, 1.24, z, -sgn(x) * 0.3, -0.95, 0, std::min(0.22, 0.03 + 0.26 * std::pow(e, 0.6)), 0.5 + 0.35 * e, 0.34, 0.7};
	if (!glass && (e > 0.03 || roof > 0.08)) { glass = true; glassX = clampd(x * 0.5, -0.5, 0.5); glassK = std::min(1.0, 0.55 + e); } if (std::fabs(x) > 0.3) { bool& k = x > 0 ? mirrorL : mirrorR; if (!k) { k = true; o.lost.push_back(x > 0 ? "mirrorL" : "mirrorR"); } } if (z < -0.7 && roof > 0.15 && !wing) { wing = true; o.lost.push_back("wing"); } Apply(); return o;
}
void Damage::Reset() { roof = 0; front = rear = left = right = cool = heat = pull = 0; arm = {}; lamp = {}; glass = false; glassX = glassK = 0; wing = mirrorL = mirrorR = false; Apply(); }
void Damage::PatchUp() { cool *= 0.5; heat = 0; pull *= 0.4; for (double& a : arm) a *= 0.5; Apply(); }
double Damage::Worn() const { return clampd(0.24 * (front + rear + left + right) + 0.3 * cool + 0.12 * (arm[0] + arm[1] + arm[2] + arm[3]), 0, 1); }
HitResult Damage::Hit(double v, double x, double z, double nx, double nz, bool thin) {
	HitResult o; const double e = Severity(v); if (e <= 0) return o; o.ok = true; o.e = e; const double l = hyp(nx, nz);
	if (l < 0.3) { for (double& a : arm) a = std::min(1.0, a + e * 0.35); Apply(); o.land = true; return o; }
	nx /= l; nz /= l; const CarSpec& S = *spec; const P2 P = Skin(S, x, z, -nx, -nz); const double px = P[0], pz = P[1]; const bool end = std::fabs(nz) > 0.62 || std::fabs(pz) > (pz > 0 ? S.a : S.b) + 0.45; o.face = end ? (pz > 0 ? "front" : "rear") : px > 0 ? "left" : "right"; o.x = px; o.z = pz; o.nx = nx; o.nz = nz;
	double& f = o.face == "front" ? front : o.face == "rear" ? rear : o.face == "left" ? left : right; f = std::min(1.0, f + e * 0.75); if (o.face == "front") cool = std::min(1.0, cool + e * 0.85);
	{ const bool F = pz > 0; const int i = (F ? 0 : 2) + (px > 0 ? 0 : 1); const double d = std::fabs(pz - (F ? S.a : -S.b)), near = smooth(1.15, 0.35, d) * smooth(0.25, 0.65, std::fabs(px)); arm[i] = std::min(1.0, arm[i] + e * 0.9 * near); if (F) pull = clampd(pull + sgn(px) * e * near, -1, 1); }
	const int li = (pz > 0 ? 0 : 2) + (px > 0 ? 0 : 1); if (end && e > 0.075) { std::vector<int> L; if (std::fabs(px) < 0.38 && e > 0.25) L = {li & 2, (li & 2) + 1}; else L = {li}; for (int i : L) if (!lamp[i]) { lamp[i] = 1; o.lamps.push_back(i); } }
	auto lose = [&](bool& k, const char* n) { if (!k) { k = true; o.lost.push_back(n); } }; if (o.face == "rear" && rear > 0.42) lose(wing, "wing"); if (!end && e > 0.05 && pz > 0.1 && pz < 1.15) { if (px > 0) lose(mirrorL, "mirrorL"); else lose(mirrorR, "mirrorR"); }
	if (e > 0.3 && !glass && (o.face == "front" || thin)) { glass = true; glassX = clampd(px * 0.6 + 0.12, -0.5, 0.5); glassK = std::min(1.0, e); }
	o.dent = {px, 0.58, pz, nx, -0.12 * e, nz, std::min(0.3, 0.035 + 0.3 * std::pow(e, 0.62)) * (end ? 1 : 0.6), thin ? 0.3 : 0.42 + 0.45 * e, thin ? 0.75 : 0.4 + 0.2 * e, thin ? 0.55 : 0.62}; Apply(); return o;
}
void Damage::Apply() { toe = pull * 1.55 * kDeg * k; for (int i = 0; i < 4; i++) grip[i] = 1 - 0.2 * arm[i] * k; drag = 1 + 0.3 * front * k; down = 1 - 0.7 * rear * k * (wing ? 1 : 0.6); rub = 0.35 * k * std::max(0.0, *std::max_element(arm.begin(), arm.end()) - 0.55); power = 1 - 0.1 * front * k - 0.27 * k * smooth(0.45, 1, heat); }
void Damage::Update(double dt, double thr, double speed) { if (cool < 0.12 && !heat) return; const double h = heat; heat = clampd(h + dt * (0.045 * cool * thr - 0.03 * (1 - thr) - 0.012 * (1 - cool) * std::min(1.0, speed / 20)), 0, 1); if (h != heat) Apply(); }
}
