// Matematyka przeniesiona jeden do jednego z src/core/util.js. Wszystko w double, tak jak w JavaScripcie.
#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <algorithm>
#ifndef DRIFTCORE_API
#define DRIFTCORE_API
#else
#include "HAL/Platform.h" // w silniku makro eksportu rozwija się do DLLEXPORT
#endif
namespace drift {
constexpr double kPi = 3.141592653589793, kTau = kPi * 2, kDeg = kPi / 180, kG = 9.81, kDt = 1.0 / 240;
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double sat(double v) { return clampd(v, 0, 1); }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double a, double b, double v) { const double t = sat((v - a) / (b - a)); return t * t * (3 - 2 * t); }
inline double damp(double a, double b, double rate, double dt) { return mix(a, b, 1 - std::exp(-rate * dt)); }
inline double sgn(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
/** Math.round: połówki zawsze w górę. */
inline double jsRound(double v) { return std::floor(v + 0.5); }
inline double wrapPi(double a) { a = std::fmod(a + kPi, kTau); return a < 0 ? a + kPi : a - kPi; }
/** Math.hypot z V8: skalowanie i sumowanie Kahana, żeby ostatnie bity zgadzały się z oryginałem. */
inline double hyp(std::initializer_list<double> L) {
	double m = 0; for (double v : L) m = std::max(m, std::fabs(v));
	if (m == 0) return 0;
	double s = 0, c = 0; for (double v : L) { const double n = std::fabs(v) / m, a = n * n - c, p = s + a; c = (p - s) - a; s = p; }
	return std::sqrt(s) * m;
}
inline double hyp(double a, double b) { return hyp({a, b}); }
struct Rng {
	uint32_t a; explicit Rng(double seed = 0) : a(static_cast<uint32_t>(static_cast<int64_t>(seed))) {}
	double operator()() { a += 0x6d2b79f5u; uint32_t t = (a ^ (a >> 15)) * (1u | a); t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t; return static_cast<double>(t ^ (t >> 14)) / 4294967296.0; }
	double range(double lo, double hi) { return lo + (hi - lo) * (*this)(); }
};
inline double hash2(int32_t x, int32_t y, int32_t s = 0) {
	uint32_t h = static_cast<uint32_t>(x) * 374761393u ^ static_cast<uint32_t>(y) * 668265263u ^ static_cast<uint32_t>(s) * 1274126177u;
	h = (h ^ (h >> 13)) * 1274126177u; return static_cast<double>(h ^ (h >> 16)) / 4294967296.0;
}
inline double noise2(double x, double y, int32_t s = 0) {
	const double fx = std::floor(x), fy = std::floor(y), xf = x - fx, yf = y - fy; const int32_t xi = static_cast<int32_t>(fx), yi = static_cast<int32_t>(fy);
	const double u = xf * xf * xf * (xf * (xf * 6 - 15) + 10), v = yf * yf * yf * (yf * (yf * 6 - 15) + 10);
	return mix(mix(hash2(xi, yi, s), hash2(xi + 1, yi, s), u), mix(hash2(xi, yi + 1, s), hash2(xi + 1, yi + 1, s), u), v) * 2 - 1;
}
inline double fbm(double x, double y, int oct = 4, int32_t s = 0) { double a = 0.5, f = 1, r = 0; for (int i = 0; i < oct; i++) { r += a * noise2(x * f, y * f, s + i * 17); a *= 0.5; f *= 2.03; } return r; }
struct V3 {
	double x = 0, y = 0, z = 0; V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; } V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; } V3 operator*(double k) const { return {x * k, y * k, z * k}; } V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
	double Dot(const V3& o) const { return x * o.x + y * o.y + z * o.z; } V3 Cross(const V3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; } double Sq() const { return Dot(*this); } double Len() const { return std::sqrt(Sq()); }
};
struct Quat {
	double x = 0, y = 0, z = 0, w = 1; Quat operator*(const Quat& b) const { return {x * b.w + w * b.x + y * b.z - z * b.y, y * b.w + w * b.y + z * b.x - x * b.z, z * b.w + w * b.z + x * b.y - y * b.x, w * b.w - x * b.x - y * b.y - z * b.z}; } Quat Inv() const { return {-x, -y, -z, w}; }
	V3 Turn(const V3& v) const { const V3 q{x, y, z}, t = q.Cross(v) * 2; return v + t * w + q.Cross(t); } void Unit() { const double l = std::sqrt(x * x + y * y + z * z + w * w); if (l > 0) { x /= l; y /= l; z /= l; w /= l; } } static Quat Axis(const V3& a, double t) { const double s = std::sin(t / 2); return {a.x * s, a.y * s, a.z * s, std::cos(t / 2)}; }
};
}
