#include "Drift/Sound.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <limits>
#include <thread>
namespace drift {
namespace {
constexpr int Q = 128; constexpr double PI2 = 6.283185307179586, PI1 = 3.141592653589793; using Cpx = std::complex<float>;
double sat01(double v) { return std::min(1.0, std::max(0.0, v)); }
/** Jak rng() w src/core/util.js. */
struct Mul { unsigned a; double operator()() { a += 0x6d2b79f5u; unsigned t = (a ^ (a >> 15)) * (1u | a); t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t; return double(t ^ (t >> 14)) / 4294967296.0; } };
void Fft(std::vector<Cpx>& a, bool inv)
{
	const int n = int(a.size()); for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
	static thread_local std::vector<Cpx> T[16]; int lg = 0; while (1 << lg < n) lg++; std::vector<Cpx>& w = T[lg]; if (w.empty()) { w.resize(n / 2); for (int i = 0; i < n / 2; i++) w[i] = Cpx(float(std::cos(PI2 * i / n)), float(-std::sin(PI2 * i / n))); }
	for (int len = 2; len <= n; len <<= 1) { const int h = len / 2, st = n / len; for (int i = 0; i < n; i += len) for (int k = 0; k < h; k++) { const Cpx t = w[k * st], v = a[i + k + h]; const float ti = inv ? -t.imag() : t.imag(), re = v.real() * t.real() - v.imag() * ti, im = v.real() * ti + v.imag() * t.real(); const Cpx u = a[i + k]; a[i + k] = Cpx(u.real() + re, u.imag() + im); a[i + k + h] = Cpx(u.real() - re, u.imag() - im); } }
	if (inv) for (Cpx& v : a) v *= 1.f / n;
}
/** Wartość sterowana z gry: dąży do celu wykładniczo, jak setTargetAtTime. */
struct Param { float v = 0, to = 0, k = 1; bool moving = false; void Set(double V) { v = to = float(V); moving = false; } void To(double T, double K) { to = float(T); k = float(K); moving = true; } float Next() { if (moving) { v += (to - v) * k; if (std::fabs(to - v) < 1e-7f + std::fabs(to) * 1e-6f) { v = to; moving = false; } } return v; } };
enum Kind { Low, High, Band };
struct Biquad {
	float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0; double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
	void Set(Kind t, double f, double q, double sr)
	{
		const double c = f / (sr / 2); if (c <= 0 || c >= 1) { b1 = b2 = a1 = a2 = 0; b0 = t == Band ? 0.f : (t == Low) == (c >= 1) ? 1.f : 0.f; return; } const double w = PI1 * c, cw = std::cos(w), al = std::sin(w) / (2 * (t == Band ? q : std::pow(10, q / 20))), n = 1 / (1 + al);
		if (t == Band) { b0 = float(al * n); b1 = 0; b2 = float(-al * n); } else { const double e = (t == Low ? 1 - cw : 1 + cw) / 2 * n; b0 = b2 = float(e); b1 = float(t == Low ? 2 * e : -2 * e); } a1 = float(-2 * cw * n); a2 = float((1 - al) * n);
	}
	float Run(float x) { const double y = b0 * double(x) + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return float(y); }
};
/** Splot z odpowiedzią impulsową pocięty na równe kawałki; dwa kanały w jednej transformacie. */
struct Conv {
	int B = 0, parts = 0, at = 0; std::vector<Cpx> Hl, Hr, Xl, Xr, buf, Yl, Yr; std::vector<float> pl, pr;
	void Init(const std::vector<float>& l, const std::vector<float>& r, int from, int to, int block)
	{
		B = block; parts = (to - from + B - 1) / B; const int n = B + 1; Hl.assign(size_t(parts) * n, {}); Hr = Xl = Xr = Hl; buf.assign(B * 2, {}); Yl.assign(n, {}); Yr = Yl; pl.assign(B, 0.f); pr = pl;
		for (int p = 0; p < parts; p++) { std::fill(buf.begin(), buf.end(), Cpx()); for (int i = 0; i < B; i++) { const int k = from + p * B + i; if (k < to) buf[i] = Cpx(l[k], r[k]); } Fft(buf, false); Split(&Hl[size_t(p) * n], &Hr[size_t(p) * n]); }
	}
	void Split(Cpx* L, Cpx* R) const { const int N = B * 2; for (int k = 0; k <= B; k++) { const Cpx a = buf[k], b = std::conj(buf[(N - k) % N]); L[k] = (a + b) * .5f; const Cpx d = (a - b) * .5f; R[k] = Cpx(d.imag(), -d.real()); } }
	void Run(const float* l, const float* r, float* ol, float* or_)
	{
		const int n = B + 1; for (int i = 0; i < B; i++) { buf[i] = Cpx(pl[i], pr[i]); buf[i + B] = Cpx(l[i], r[i]); pl[i] = l[i]; pr[i] = r[i]; } Fft(buf, false); at = (at + parts - 1) % parts; Split(&Xl[size_t(at) * n], &Xr[size_t(at) * n]); std::fill(Yl.begin(), Yl.end(), Cpx()); std::fill(Yr.begin(), Yr.end(), Cpx());
		for (int p = 0; p < parts; p++) { const size_t q = size_t((at + p) % parts) * n, h = size_t(p) * n; for (int c = 0; c < 2; c++) { const float *X = reinterpret_cast<const float*>(c ? &Xr[q] : &Xl[q]), *H = reinterpret_cast<const float*>(c ? &Hr[h] : &Hl[h]); float* Y = reinterpret_cast<float*>(c ? Yr.data() : Yl.data()); for (int k = 0; k < n * 2; k += 2) { Y[k] += X[k] * H[k] - X[k + 1] * H[k + 1]; Y[k + 1] += X[k] * H[k + 1] + X[k + 1] * H[k]; } } }
		for (int k = 0; k <= B; k++) { buf[k] = Yl[k] + Cpx(-Yr[k].imag(), Yr[k].real()); if (k && k < B) buf[B * 2 - k] = std::conj(Yl[k]) + Cpx(Yr[k].imag(), Yr[k].real()); } Fft(buf, true); for (int i = 0; i < B; i++) { ol[i] = buf[i + B].real(); or_[i] = buf[i + B].imag(); }
	}
};
/** Kompresor przeglądarki (DynamicsCompressorKernel): próg -14 dB, kolano 30 dB, 5:1, atak 4 ms, powrót 180 ms, wyprzedzenie 6 ms. */
struct Squash {
	double sr, thr = -14, knee = 30, ratio = 5, lt, kt, ktDb, ykDb, K, makeup, atkF, satF, ka, kb, kc, kd, ke; float det = 0, gain = 1, maxAtk = -1; std::vector<float> dl, dr; int w = 0, delay;
	static double Db(double v) { return 20 * std::log10(v); } static double Lin(double v) { return std::pow(10, v / 20); }
	double Curve(double x, double k) const { return x < lt ? x : lt + (1 - std::exp(-k * (x - lt))) / k; } double Shape(double x) const { return x < kt ? Curve(x, K) : Lin(ykDb + (Db(x) - ktDb) / ratio); }
	double Slope(double x, double k) const { if (x < lt) return 1; const double x2 = x * 1.001; return (Db(Curve(x2, k)) - Db(Curve(x, k))) / (Db(x2) - Db(x)); }
	explicit Squash(double SR) : sr(SR)
	{
		lt = Lin(thr); ktDb = thr + knee; kt = Lin(ktDb); double lo = .1, hi = 10000; K = 5; for (int i = 0; i < 15; i++) { if (Slope(kt, K) < 1 / ratio) hi = K; else lo = K; K = std::sqrt(lo * hi); } ykDb = Db(Curve(kt, K)); makeup = std::pow(1 / Shape(1), .6); atkF = .004 * sr; satF = .0025 * sr;
		const double r = .18 * sr, y1 = r * .09, y2 = r * .16, y3 = r * .42, y4 = r * .98; ka = y1; kb = -1.5788320352845888 * y1 + 2.3305837032074286 * y2 - .9141194204840429 * y3 + .1623677525612032 * y4; kc = .5334142869106424 * y1 - 1.272736789213631 * y2 + .9258856042207512 * y3 - .18656310191776226 * y4; kd = .08783463138207234 * y1 - .1694162967925622 * y2 + .08588057951595272 * y3 - .00429891410546283 * y4; ke = -.042416883008123074 * y1 + .1115693827987602 * y2 - .09764676325265872 * y3 + .028494263462021576 * y4;
		delay = int(.006 * sr); dl.assign(1024, 0.f); dr = dl;
	}
	void Run(float* l, float* r)
	{
		for (int d = 0; d < Q; d += 32)
		{
			const float want = std::asin(std::min(1.f, det)) / float(PI1 / 2); const bool rel = want > gain; float diff = want == 0 ? (rel ? -1.f : 1.f) : float(Db(gain / want)), env; if (!std::isfinite(diff)) diff = rel ? -1.f : 1.f;
			if (rel) { maxAtk = -1; const double x = .25 * (std::min(0.f, std::max(-12.f, diff)) + 12), f = ka + x * (kb + x * (kc + x * (kd + x * ke))); env = float(Lin(5 / f)); } else { if (maxAtk == -1 || maxAtk < diff) maxAtk = diff; env = float(1 - std::pow(.25 / std::max(.5f, maxAtk), 1 / atkF)); }
			for (int i = d; i < d + 32; i++)
			{
				const float x = std::max(std::fabs(l[i]), std::fabs(r[i])); dl[w] = l[i]; dr[w] = r[i]; const int rd = (w - delay) & 1023; w = (w + 1) & 1023; const float att = x <= .0001f ? 1.f : float(Shape(x) / x); const bool rl = att > det; float rate = 1; if (rl) rate = float(Lin(std::max(2.0, -Db(att)) / satF) - 1); det = std::min(1.f, det + (att - det) * rate); if (!std::isfinite(det)) det = 1;
				if (env < 1) gain += (want - gain) * env; else gain = std::min(1.f, gain * env); const float g = float(makeup) * std::sin(float(PI1 / 2) * gain); l[i] = dl[rd] * g; r[i] = dr[rd] * g;
			}
		}
	}
};
enum Wave { Sine, Triangle, Saw, Square };
/** Fale bez zakłóceń przy wysokich tonach: tablice po 1/3 oktawy, znormalizowane jak w przeglądarce. */
struct Waves {
	static constexpr int N = 4096, R = 36; std::vector<float> t[4]; double low;
	explicit Waves(double sr) : low(sr / 2 / (N / 2))
	{
		std::vector<Cpx> a(N); for (int w = 1; w < 4; w++) { t[w].assign(size_t(R) * (N + 1), 0.f); float peak = 1; for (int r = 0; r < R; r++) { const int m = int(std::pow(2, -r * 400 / 1200.) * (N / 2)); std::fill(a.begin(), a.end(), Cpx()); for (int n = 1; n < N / 2 && n <= m; n++) { const double p = PI1 * n, b = w == Saw ? 2 / p * (n & 1 ? 1 : -1) : w == Square ? (n & 1 ? 4 / p : 0) : (n & 1 ? 8 * std::sin(p / 2) / (p * p) : 0); a[n] = Cpx(0, float(b) * N / 2 * -1.f); a[N - n] = Cpx(0, float(b) * N / 2); } Fft(a, true); if (!r) { peak = 0; for (const Cpx& v : a) peak = std::max(peak, std::fabs(v.real())); } float* o = &t[w][size_t(r) * (N + 1)]; for (int i = 0; i < N; i++) o[i] = a[i].real() / peak; o[N] = o[0]; } }
	}
	float At(int w, double ph, double f) const { if (w == Sine) return float(std::sin(PI2 * ph)); const double pr = std::min(R - 1.0, std::max(0.0, 1 + std::log2(std::max(1e-3, f) / low) * 3)); const int r = int(pr), r2 = std::min(R - 1, r + 1); const float k = float(pr - r); const double x = ph * N; const int i = std::min(N - 1, int(x)); const float e = float(x - i); const float *a = &t[w][size_t(r) * (N + 1)], *b = &t[w][size_t(r2) * (N + 1)]; return (a[i] + (a[i + 1] - a[i]) * e) * (1 - k) + (b[i] + (b[i + 1] - b[i]) * e) * k; }
};
enum Bus { BE, BF, BU, BM };
/** Pojedynczy dźwięk: szum przez filtr albo ton, z obwiednią głośności i zjazdem częstotliwości. */
struct Voice { bool noise = false, own = false, lin = false, send = false, filt = false; int wave = 0; Kind type = Low; Bus bus = BF; long long t0 = 0; int len = 0, fl = 1, ta = 1, tb = 1, n = 0, lead = 0; double f = 0, fr = 1, f1 = 0, c = 0, cr = 1, c1 = 0, q = 1, g = 0, g1 = 0, r1 = 1, r2 = 1, ge = .0008, ph = 0; size_t pos = 0; Biquad b; };
enum { sq1, sq2, scrub, roll, wind, gravel, rain, water, scrape, passL, passR, hull, turbo, air, LOOPS };
constexpr int PF = 0, PG = LOOPS, PP = LOOPS * 2, SqO = LOOPS * 3, SqG = SqO + 1, SqF = SqO + 2, OnR = SqO + 3, OnF = SqO + 4, OnG = SqO + 5, OffR = SqO + 6, OffF = SqO + 7, OffG = SqO + 8, SubF = SqO + 9, SubG = SqO + 10, Duck = SqO + 11, DuckF = SqO + 12, VolE = SqO + 13, VolF = SqO + 14, VolM = SqO + 15, Rev = SqO + 16, PARAMS = SqO + 17;
struct LoopDef { Kind t; double f, q; bool eng; }; const LoopDef Defs[LOOPS] = {{Band, 950, 9, false}, {Band, 1480, 12, false}, {Band, 420, 1.1, false}, {Low, 260, .4, false}, {Band, 620, .5, false}, {Band, 1900, .6, false}, {High, 2600, .3, false}, {Band, 3300, .5, false}, {Band, 2300, 2.5, false}, {Band, 760, .7, false}, {Band, 760, .7, false}, {Low, 120, .6, false}, {Band, 5200, 14, true}, {Band, 1200, .7, true}};
/** Krótka blokada zamiast std::mutex, który wymaga najnowszej biblioteki Visual C++ na komputerze gracza. */
struct Lock { std::atomic_flag f = ATOMIC_FLAG_INIT; }; struct Hold { Lock& l; explicit Hold(Lock& L) : l(L) { while (l.f.test_and_set(std::memory_order_acquire)) std::this_thread::yield(); } ~Hold() { l.f.clear(std::memory_order_release); } };
struct Cycle { std::vector<float> on, off; };
struct Cmd { int id = 0; double v = 0, k = 0; Voice voice; std::shared_ptr<Cycle> car; };
}
struct Sound::Core {
	double sr; Mul rnd; std::vector<float> noise, mnoise; Waves waves; Squash comp; Conv head, tail; std::array<Param, PARAMS> P; Biquad lf[LOOPS], sf, onB, offB, mf; size_t lp[LOOPS]; double lk[LOOPS], sqPh = 0, onAt = 0, offAt = 0, subPh = 0; std::shared_ptr<Cycle> car; std::vector<Voice> live; std::vector<float> dly; int dw = 0, fill = 0, left = 0; float blk[Q * 2], tl[512] = {}, tr[512] = {}, cl[512] = {}, cr[512] = {};
	Lock m; std::vector<Cmd> in, work; std::atomic<long long> frame{0}; std::atomic<bool> music{false}; std::atomic<double> inten{.5}; int step = 0; double mt = -1; Mul mr;
	// strona gry
	double was[PARAMS], ld = 0, acc = 1, bovT = 0, pb = 0; CarSound A; bool has = false; double ve = .8, vf = .8, vm = .45;
	Core(int SR, unsigned seed) : sr(SR), rnd{seed}, waves(SR), comp(SR), mr{seed ^ 77u}
	{
		const int n = int(sr * 1.9); std::vector<float> ir[2]; double pw = 0; for (auto& d : ir) { d.resize(n); double lpv = 0; for (int i = 0; i < n; i++) { const double t = double(i) / n; lpv += ((rnd() * 2 - 1) - lpv) * (.55 - .4 * t); d[i] = float(lpv * std::pow(1 - t, 2.4) * (i < 900 ? i / 900. : 1)); pw += double(d[i]) * d[i]; } } const float sc = float(1 / std::sqrt(pw / (2. * n)) * .00125 * 44100 / sr); for (auto& d : ir) for (float& v : d) v *= sc; head.Init(ir[0], ir[1], 0, 512, Q); tail.Init(ir[0], ir[1], 512, n, 512);
		noise.resize(size_t(sr) * 3); for (float& v : noise) v = float(rnd() * 2 - 1); for (int i = 0; i < LOOPS; i++) { lp[i] = size_t(std::llround(rnd() * 2 * sr)) % noise.size(); P[PF + i].Set(Defs[i].f); lf[i].Set(Defs[i].t, Defs[i].f, Defs[i].q, sr); lk[i] = Defs[i].f; } P[SqO].Set(440); P[SqF].Set(1250); sf.Set(Band, 1250, 3.5, sr); P[VolE].Set(1); P[VolF].Set(1); P[VolM].Set(1); mf.Set(Low, 5200, 1, sr); mnoise.resize(size_t(sr)); for (float& v : mnoise) v = float(rnd() * 2 - 1); dly.assign(size_t(std::llround(.402 * sr)), 0.f); std::fill(std::begin(was), std::end(was), std::numeric_limits<double>::quiet_NaN()); live.reserve(128);
	}
	double Now() const { return frame.load() / sr; } void Push(Cmd&& c) { Hold l(m); in.push_back(std::move(c)); }
	void To(int id, double v, double tau) { Cmd c; c.id = id; c.v = v; c.k = 1 - std::exp(-1 / (sr * tau)); Push(std::move(c)); }
	void Set(int id, double v, double k = .04) { const double o = was[id]; if (!std::isnan(o) && std::fabs(v - o) <= std::fabs(o) * .004 + 1e-5) return; was[id] = v; To(id, v, k); }
	void Add(const Voice& v) { Cmd c; c.id = -1; c.voice = v; Push(std::move(c)); }
	static double Rate(double a, double b, double n) { return std::pow(b / a, 1 / std::max(1.0, n)); }
	void Burst(Kind t, double f0, double f1, double q, double g, double len, Bus b, double delay = 0) { Voice v; v.noise = v.filt = true; v.type = t; v.q = q; v.c = f0; v.c1 = std::max(30.0, f1); v.fl = int(len * sr); v.cr = Rate(f0, v.c1, len * sr); v.g = .0001; v.g1 = std::max(1e-6, g); v.ta = int(.006 * sr); v.tb = int(len * sr); v.r1 = Rate(.0001, v.g1, .006 * sr); v.r2 = Rate(v.g1, .0008, (len - .006) * sr); v.bus = b; v.pos = size_t(rnd() * 2 * sr); v.len = int((len + .05) * sr); v.t0 = frame.load() + (long long)std::ceil(delay * sr); Add(v); }
	void Tone(double f0, double f1, double g, double len, int w, Bus b, double delay = 0) { Voice v; v.wave = w; v.f = f0; v.f1 = std::max(20.0, f1); v.fl = int(len * sr); v.fr = Rate(f0, v.f1, len * sr); v.g = .0001; v.g1 = std::max(1e-6, g); v.ta = int(.008 * sr); v.tb = int(len * sr); v.r1 = Rate(.0001, v.g1, .008 * sr); v.r2 = Rate(v.g1, .0008, (len - .008) * sr); v.bus = b; v.len = int((len + .02) * sr); v.t0 = frame.load() + (long long)std::ceil(delay * sr); Add(v); }
	/** Kilka cykli pracy silnika: każdy wystrzał cylindra to tłumiony rezonans z własną barwą. */
	std::vector<float> Make(bool load) const
	{
		const double base = 3000; const int cyc = 6, N = int(std::llround(cyc * 2 * 60 * sr / base)), n = A.cyl * cyc; std::vector<float> d(N, 0.f); Mul r{unsigned(A.cyl * 31 + (load ? 7 : 1))}; const std::vector<double> un = A.cyl == 8 ? std::vector<double>{0, .12, -.1, .05, -.12, .1, .02, -.06} : std::vector<double>{0, .015, -.02, .01, .02, -.01}; std::vector<double> gains; for (int i = 0; i < A.cyl; i++) gains.push_back(.82 + r() * .36);
		for (int i = 0; i < n; i++) { const int cy = i % A.cyl; const double t0 = (i + un[cy % un.size()] * (.4 + A.rough)) / n * N, g = gains[cy] * (.92 + r() * .16), f1 = (load ? 165 : 115) * (.9 + r() * .08) * A.base, f2 = (load ? 620 : 330) * A.bright * (.95 + r() * .1), len = std::min(double(N), sr * .034); for (int k = 0; k < len; k++) { const double t = k / sr, e = std::exp(-t * 95), e2 = std::exp(-t * 190); const int id = int(t0 + k) % N; float& o = d[(id + N) % N]; o = float(o + g * (std::sin(6.283 * f1 * t) * e + (load ? .6 : .22) * std::sin(6.283 * f2 * t + .6) * e2 + (r() * 2 - 1) * e2 * (load ? .3 : .12) * (.5 + A.rough))); } }
		double mx = 0, av = 0; for (float v : d) av += v; av /= N; for (float& v : d) { v = float(v - av); mx = std::max(mx, std::fabs(double(v))); } for (float& v : d) v = float(std::tanh(v / mx * (load ? 2.1 : 1.3)) * .8); return d;
	}
	// strona dźwięku
	void Note(double f, double t, double l, double g, int w, double cut, bool send) { Voice v; v.wave = w; v.f = v.f1 = f; v.filt = true; v.type = Low; v.q = 1; v.c = cut; v.c1 = std::max(120.0, cut * .35); v.fl = int(l * sr); v.cr = Rate(cut, v.c1, l * sr); v.lin = true; v.g = .0001; v.g1 = g; v.ta = std::max(1, int(std::min(.02, l * .3) * sr)); v.tb = int(l * sr); v.r1 = (g - .0001) / v.ta; v.r2 = Rate(g, .0008, v.tb - v.ta); v.bus = BM; v.send = send; v.len = int((l + .05) * sr); v.t0 = (long long)std::ceil(t * sr); live.push_back(v); }
	void Hat(double t, double l, double g, double hp) { Voice v; v.noise = v.own = v.filt = true; v.type = High; v.q = 1; v.c = v.c1 = hp; v.g = v.g1 = g; v.ta = 0; v.tb = int(l * sr); v.r2 = Rate(g, .0008, l * sr); v.bus = BM; v.pos = size_t(mr() * .5 * sr); v.len = int((l + .02) * sr); v.t0 = (long long)std::ceil(t * sr); live.push_back(v); }
	/** Generatywna ścieżka: bas, pad, perkusja, sekwencja, 112 uderzeń na minutę, a-moll. */
	void Tick()
	{
		const double now = Now(), q = 60 / 112. / 4; if (!music) { mt = -1; return; } if (mt < 0) mt = now + .1; if (mt < now - .3) mt = now + .05; static const double roots[4] = {55, 43.65, 65.41, 49}; static const int ch[4][4] = {{0, 3, 7, 10}, {0, 4, 7, 11}, {0, 4, 7, 9}, {0, 4, 7, 9}};
		while (mt < now + .2)
		{
			const int s = step % 16, bar = (step / 16) % 8, i = bar / 2; const double R = roots[i], I = inten, t = mt; const auto k = [R](int n) { return R * std::pow(2, n / 12.); };
			if (s % 4 == 0 && I > .3) { Voice v; v.f = 140; v.f1 = 42; v.fl = int(.1 * sr); v.fr = Rate(140, 42, .1 * sr); v.g = v.g1 = .75; v.ta = 0; v.tb = int(.24 * sr); v.r2 = Rate(.75, .001, .24 * sr); v.ge = .001; v.bus = BM; v.len = int(.26 * sr); v.t0 = (long long)std::ceil(t * sr); live.push_back(v); }
			if (s % 8 == 4 && I > .3) Hat(t, .14, .26, 1500); if (s % 2 == 0) Hat(t, s % 4 == 2 ? .07 : .03, .09 * (.4 + I), 7500); if (s == 0 || s == 3 || s == 6 || s == 8 || s == 11 || s == 14) Note(R * (s == 14 ? 2 : 1), t, q * 2.2, .34, Saw, 260 + 500 * I, false);
			if (s == 0 && bar % 2 == 0) for (int n : ch[i]) for (double d : {-1.5, 1.5}) Note(k(n + 24) + d, t, q * 30, .035, Saw, 900 + 900 * I, false); if (I > .6 && (s == 0 || s == 2 || s == 5 || s == 7 || s == 10 || s == 13)) Note(k(ch[i][(s * 7 + bar) % 4] + 36), t, .2, .055, Square, 2400, true); mt += q; step++;
		}
	}
	void Block()
	{
		{ Hold l(m); work.swap(in); } for (Cmd& c : work) { if (c.id >= 0) P[c.id].To(c.v, c.k); else if (c.id == -1) live.push_back(c.voice); else { car = c.car; onAt = offAt = subPh = 0; onB = offB = Biquad(); P[OnR].Set(1); P[OffR].Set(1); P[OnF].Set(350); P[OffF].Set(350); P[OnG].Set(0); P[OffG].Set(0); P[SubF].Set(440); P[SubG].Set(0); } } work.clear(); Tick();
		float E[2][Q] = {}, F[2][Q] = {}, U[Q] = {}, M[Q] = {}, S[Q] = {}, L[Q], R[Q]; const long long f0 = frame.load();
		for (int i = 0; i < LOOPS; i++)
		{
			Param &f = P[PF + i], &g = P[PG + i], &p = P[PP + i]; size_t& at = lp[i]; if (!g.moving && g.v == 0) { at = (at + Q) % noise.size(); for (int n = 0; n < Q; n++) f.Next(); lf[i].x1 = lf[i].x2 = lf[i].y1 = lf[i].y2 = 0; continue; } auto& O = Defs[i].eng ? E : F; float pl = 0, pr = 0;
			for (int n = 0; n < Q; n++) { const float fv = f.Next(), pv = p.Next(); if (n % 16 == 0) { if (fv != lk[i]) { lk[i] = fv; lf[i].Set(Defs[i].t, fv, Defs[i].q, sr); } const float x = (pv + 1) * float(PI1 / 4); pl = std::cos(x); pr = std::sin(x); } const float v = lf[i].Run(noise[at]) * g.Next(); if (++at == noise.size()) at = 0; O[0][n] += v * pl; O[1][n] += v * pr; }
		}
		for (int n = 0; n < Q; n++) { const float f = P[SqO].Next(), c = P[SqF].Next(); if (n % 16 == 0) sf.Set(Band, c, 3.5, sr); const float v = sf.Run(waves.At(Saw, sqPh, f)) * P[SqG].Next(); sqPh += f / sr; sqPh -= std::floor(sqPh); F[0][n] += v; F[1][n] += v; }
		if (car)
		{
			const auto Run = [&](const std::vector<float>& b, double& at, Param& r, Param& f, Param& g, Biquad& q) { const size_t N = b.size(); const double rate = r.v; for (int n = 0; n < Q; n++) { r.Next(); const float fv = f.Next(); if (n % 16 == 0) q.Set(Low, fv, .8, sr); const size_t i = size_t(at); const float e = float(at - i), v = q.Run(b[i] * (1 - e) + b[i + 1 == N ? 0 : i + 1] * e) * g.Next(); at += rate; while (at >= N) at -= N; E[0][n] += v; E[1][n] += v; } };
			Run(car->on, onAt, P[OnR], P[OnF], P[OnG], onB); Run(car->off, offAt, P[OffR], P[OffF], P[OffG], offB); for (int n = 0; n < Q; n++) { const float f = P[SubF].Next(), v = waves.At(Triangle, subPh, f) * P[SubG].Next(); subPh += f / sr; subPh -= std::floor(subPh); E[0][n] += v; E[1][n] += v; }
		}
		for (size_t a = 0; a < live.size();)
		{
			Voice& v = live[a]; const long long off = v.t0 - f0; if (off >= Q) { a++; continue; } const std::vector<float>& src = v.own ? mnoise : noise; if (!v.n && off > 0) v.lead = int(std::min(off, Q - off)); // przeglądarka zaczyna ton w środku porcji od domyślnych 440 Hz, stąd „kliknięcie" stopy
			for (int n = int(std::max(0ll, off)); n < Q && v.n < v.len; n++, v.n++)
			{
				float x; if (v.noise) { x = src[v.pos]; if (++v.pos == src.size()) v.pos = 0; } else { const double hz = v.n < v.lead && v.fr != 1 ? 440 : v.f; x = waves.At(v.wave, v.ph, hz); v.ph += hz / sr; v.ph -= std::floor(v.ph); if (v.n < v.fl) v.f *= v.fr; else v.f = v.f1; } if (v.filt) { if (v.n % 8 == 0 && (v.n == 0 || v.n <= v.fl + 8)) v.b.Set(v.type, v.n < v.fl ? v.c : v.c1, v.q, sr); if (v.n < v.fl) v.c *= v.cr; x = v.b.Run(x); }
				x *= float(v.g); if (v.n < v.ta) { if (v.lin) v.g += v.r1; else v.g *= v.r1; if (v.n + 1 == v.ta) v.g = v.g1; } else if (v.n < v.tb) v.g *= v.r2; else v.g = v.ge; if (v.bus == BE) { E[0][n] += x; E[1][n] += x; } else if (v.bus == BF) { F[0][n] += x; F[1][n] += x; } else if (v.bus == BU) U[n] += x; else { M[n] += x; if (v.send) S[n] += x * .4f; }
			}
			if (v.n >= v.len) { live[a] = live.back(); live.pop_back(); } else a++;
		}
		for (int n = 0; n < Q; n++) { const float e = P[Duck].Next(), f = P[DuckF].Next(); for (int c = 0; c < 2; c++) { E[c][n] *= e; F[c][n] *= f; } L[n] = E[0][n] + F[0][n]; R[n] = E[1][n] + F[1][n]; }
		float hl[Q], hr[Q]; head.Run(L, R, hl, hr); for (int n = 0; n < Q; n++) { hl[n] += tl[fill + n]; hr[n] += tr[fill + n]; cl[fill + n] = L[n]; cr[fill + n] = R[n]; } fill += Q; if (fill == 512) { fill = 0; tail.Run(cl, cr, tl, tr); }
		for (int n = 0; n < Q; n++) { float& d = dly[dw]; const float w = d; d = S[n] + w * .36f; if (++dw == int(dly.size())) dw = 0; const float mu = mf.Run(M[n] + w) * P[VolM].Next(), e = P[VolE].Next(), f = P[VolF].Next(), rv = P[Rev].Next(); L[n] = .85f * (e * E[0][n] + f * (F[0][n] + U[n]) + mu + rv * hl[n]); R[n] = .85f * (e * E[1][n] + f * (F[1][n] + U[n]) + mu + rv * hr[n]); }
		comp.Run(L, R); for (int n = 0; n < Q; n++) { blk[n * 2] = L[n]; blk[n * 2 + 1] = R[n]; } frame += Q;
	}
};
Sound::Sound(int rate, unsigned seed) : c(new Core(rate, seed)) { Volumes(.8, .8, .45); } Sound::~Sound() = default;
void Sound::Render(float* out, int frames) { while (frames > 0) { if (!c->left) { c->Block(); c->left = Q; } const int n = std::min(frames, c->left); std::copy_n(c->blk + (Q - c->left) * 2, n * 2, out); out += n * 2; c->left -= n; frames -= n; } }
void Sound::Volumes(double e, double f, double m) { c->To(VolE, e * .9, .05); c->To(VolF, f, .05); c->To(VolM, m * .5, .05); }
void Sound::SetCar(const CarSound& a) { c->A = a; c->has = true; Cmd k; k.id = -2; k.car = std::make_shared<Cycle>(); k.car->on = c->Make(true); k.car->off = c->Make(false); c->Push(std::move(k)); for (int i = OnR; i <= SubG; i++) c->was[i] = std::numeric_limits<double>::quiet_NaN(); }
void Sound::StopCar() { c->has = false; /* razem z silnikiem milkną opony, wiatr, deszcz i woda, bo garaż otwiera ten sam dźwięk na nowo */ for (int i = 0; i < LOOPS; i++) c->Set(PG + i, 0, .05); c->Set(SqG, 0, .05); c->Set(Rev, .03, .15); Cmd k; k.id = -2; c->Push(std::move(k)); }
void Sound::Active(bool on) { c->To(Duck, on, .08); c->To(DuckF, on, .08); } void Sound::Music(bool on) { c->music = on; } void Sound::Intensity(double v) { c->inten = v; }
void Sound::Update(const Simulation& sim, const SoundWorld& W, double dt)
{
	Core& K = *c; if (!K.has) return; K.acc += dt; if (K.acc < .02) return; dt = K.acc; K.acc = 0; const auto set = [&K](int id, double v, double k = .04) { K.Set(id, v, k); };
	const double t = K.Now(); const Car& car = sim.car; const CarSound& A = K.A; const double load = car.limiter ? .15 : car.throttle * (car.clutch > .5 ? 1 : .12), r = car.rpm / car.spec->redline; K.ld += (load - K.ld) * std::min(1.0, dt * (car.sinceShift < .3 ? 45 : 16)); /* zmiana biegu: krótkie urwanie i od razu pełny głos */
	set(OnR, car.rpm / 3000, .022); set(OnF, 700 + 5200 * r * (.35 + .65 * K.ld) * A.bright); set(OnG, std::sqrt(K.ld) * (.2 + .34 * r) * .85); set(OffR, car.rpm / 3000, .022); set(OffF, 420 + 1500 * r); set(OffG, (1 - .75 * K.ld) * (.17 + .12 * r) * .85); set(SubF, car.rpm / 60 * (A.cyl / 4.) * .5 * (A.cyl == 8 ? 1 : 2)); set(SubG, .075 + .08 * K.ld);
	double sl = 0, scr = 0, gr = 0; for (int i = 0; i < 4; i++) { const auto& w = car.wheels[i]; const double s = smooth(1.05, 2.6, w.slip) * sat01((w.slideV - 1.2) / 6) * sat01(w.load / 3500); if (w.surf) gr += .25 * (sim.env.kind[i] ? sim.env.kind[i]->loud : 1); else { sl += s * (i < 2 ? .35 : .65); scr += s; } } const bool cov = !W.cover.empty(); double pool = 0, firm = 0; for (const Wheel& w : car.wheels) { pool += sim.off || w.surf ? 0 : w.water / 4; firm += w.firm ? .25 : 0; } if (cov) { gr = (W.cover == "mud" ? .75 : .5) * (1 - (W.cover == "mud" ? .55 : .85) * firm); sl *= W.cover == "mud" ? .35 * firm : 0; scr *= .6; } /* na lodzie robi się cicho, na odsłoniętym asfalcie opony znów piszczą */
	const double wet = W.wet && !cov ? 1 : 0, v = car.speed, wob = std::sin(t * 23) * 30 + std::sin(t * 7.3) * 60, dry = 1 - wet * .78;
	set(PG + sq1, sat01(sl) * .62 * dry); set(PF + sq1, 760 + v * 9 + wob); set(PG + sq2, sat01(sl) * .42 * dry); set(PF + sq2, 1210 + v * 13 - wob); set(PG + scrub, sat01(scr) * .3); set(SqO, 330 + v * 3.2 + wob * .35); set(SqG, sat01(sl * 1.1) * .055 * dry); set(SqF, 1050 + v * 11 + wob);
	set(PG + roll, sat01(v / 34) * .46); set(PF + roll, 150 + v * 9); const double low = W.low ? 1 : .55, gust = W.blow < 0 ? 1 + .16 * std::sin(t * 1.7) + .1 * std::sin(t * 4.3 + 1) : 1 + .30 * sat01((W.blow - 5) / 14); set(PG + wind, std::pow(sat01(v / 48), 1.12) * .92 * low * gust + (W.blow > 0 ? .17 * std::pow(sat01((W.blow - 3) / 18), 1.3) * low * (1 + .2 * std::sin(t * 1.7)) : 0)); set(PF + wind, 380 + v * 17 + std::max(0., W.blow) * 9); set(PG + hull, std::pow(sat01(v / 44), 1.25) * .62 * low); // pęd powietrza i dudnienie nadwozia
	for (int k = 0; k < 2; k++) { const int N = k ? passR : passL; const double gap = k ? sim.clearR : sim.clearL, nr = sim.off ? 0 : sat01((3.4 - gap) / 2.8), b = std::max(0.0, std::sin(sim.s * 6.283 / 4)), beat = .45 + .55 * b * b; set(PG + N, nr * nr * sat01((v - 9) / 26) * .75 * beat * low, .012); set(PF + N, 520 + v * 16); set(PP + N, k ? .75 : -.75); } // świst mijanych słupków, z tej strony, po której są
	set(PG + gravel, gr * sat01(v / 9) * .5); set(PG + rain, W.rain ? (W.tunnel ? .012 : .055) : 0, .2); set(PG + water, wet * sat01(v / 25) * .13 + wet * sat01(sl) * .12 + sat01(pool * 1.4) * sat01(v / 18) * .34); set(PG + scrape, sim.scrape * .5); set(PF + scrape, 1700 + v * 30);
	set(PG + turbo, A.turbo * car.boost * sat01(r * 1.2) * .1, .08); set(PF + turbo, 2600 + 5200 * car.boost * r, .08); if (A.turbo && K.pb > .55 && car.throttle < .25 && K.bovT <= 0) { Bov((K.pb - .3) * A.turbo); K.bovT = .6; } K.bovT = std::max(0.0, K.bovT - dt); K.pb = std::max(double(car.boost), K.pb - dt * 2.5);
	set(Rev, W.tunnel ? .6 : .03, .15); const double pan = std::min(.4, std::max(-.4, car.beta * .35)); set(PP + sq1, pan); set(PP + sq2, pan);
}
void Sound::Bov(double g) { c->Burst(Band, 3400, 1100, 1.6, sat01(g) * .4, .34, BE); c->Burst(High, 5200, 2600, .5, sat01(g) * .1, .22, BE); }
void Sound::Shift(int dir) { c->Burst(Band, dir > 0 ? 2100 : 1500, 600, 2, .34, .045, BE); c->Tone(dir > 0 ? 190 : 160, 58, .36, .085, Triangle, BE); }
void Sound::Pop() { for (int i = 0; i < 2 + c->rnd() * 2; i++) { const double d = i * (.05 + c->rnd() * .05); c->Burst(Low, 1900, 220, 1.2, .75, .085, BE, d); c->Tone(120, 48, .4, .08, Sine, BE, d); } }
void Sound::Wild(int kind, double k) {
	if (k < .02) return; const double r = c->rnd(); if (kind == 0) { for (int i = 0; i < 7; i++) c->Burst(Band, 1500 + 500 * c->rnd(), 700, .7, .10 * k * (1 - i * .11), .06, BF, i * (.085 + .01 * r)); return; }
	if (kind == 1) { const int n = 1 + int(r * 3); for (int i = 0; i < n; i++) { const double f = 560 + 90 * r, d = i * .46; c->Tone(f * 1.1, f * .78, .045 * k, .28, 2, BF, d); c->Burst(Band, 1450, 1050, 3.2, .13 * k, .27, BF, d); c->Burst(Band, 2500, 1900, 4, .05 * k, .22, BF, d); } return; }
	const int n = 2 + int(r * 6); const double f = 2700 + 2300 * c->rnd(), up = c->rnd() < .5 ? 1.35 : .72, gap = .09 + .12 * c->rnd(); for (int i = 0; i < n; i++) c->Tone(f * (i % 2 ? 1.12 : 1), f * up * (i % 2 ? .94 : 1), .022 * k, .05 + .05 * c->rnd(), 0, BF, i * gap);
}
void Sound::Rustle(double k) { c->Burst(Band, 2900, 1500, .6, .12 + k * .3, .5 + k * .5, BF); c->Burst(Low, 420, 120, .8, .2 + k * .4, .14, BF); }
void Sound::Wipe(double T, double wet) { const double k = 1 - sat01(wet), h = T / 2; for (double d : {0.0, h}) { c->Burst(Band, 700 + k * 500, 1100 + k * 700, 1.1, .07 + k * .05, h * .85, BF, d); c->Tone(92, 58, .09, .06, Sine, BF, d + h * .92); } if (wet > .35 && wet < .75) c->Burst(High, 4200, 5200, .6, .07, .45, BF); }
void Sound::Impact(double v) { const double g = sat01(v / 11); c->Burst(Low, 1400, 120, .8, .25 + g * .8, .16 + g * .2, BF); c->Tone(110, 38, .2 + g * .6, .2, Sine, BF); if (g > .3) c->Burst(Band, 3600, 1700, 3, g * .4, .3, BF, .02); }
void Sound::Crash(double e, int glass)
{
	const double g = .25 + .75 * std::sqrt(e); auto& r = c->rnd; for (int i = 0; i < 3 + e * 5; i++) { const double a = r(), b = r(), q = r(), l = r(), d = r(); c->Burst(Band, 700 + a * 1700, 300 + b * 500, 2 + q * 4, std::max(1e-4, g * (.5 - i * .05)), .06 + l * .12, BF, i * (.018 + d * .03)); } for (double f : {187., 263., 419., 611., 977.}) { const double a = r(), l = r(), d = r(); c->Tone(f * (.92 + a * .16), f * .86, g * .075, .12 + l * .3, Triangle, BF, d * .03); }
	for (int i = 0; i < std::min(18, glass * 9); i++) { const double a = r(), b = r(), v = r(), l = r(), d = r(); c->Tone(2600 + a * 5200, 2400 + b * 4000, .03 + .05 * v, .05 + l * .12, Sine, BF, .03 + d * .5); } if (glass) c->Burst(High, 5200, 3800, .8, .22 * g + .1, .22, BF, .02);
}
void Sound::Knock(char m, double v, double mass)
{
	auto& r = c->rnd; const double g = sat01(v / 12), big = sat01(mass / 160), j = .88 + r() * .24; if (g < .04) return;
	if (m == 'w') { const double f = (430 - 270 * big) * j; for (double k : {1., 2.33, 3.9}) c->Tone(f * k, f * k * .82, (.30 + .25 * big) * g / k, .05 + .09 * big / k, Triangle, BF); c->Burst(Band, 1500 * j, 600, 1.4, .35 * g, .07 + .05 * big, BF); if (g > .45) for (int i = 0; i < 3; i++) { const double d = r(); c->Burst(Band, 2400 + r() * 1800, 1200, 2.2, .22 * g, .03 + r() * .04, BF, .015 + d * .09); } }
	else if (m == 'p') { c->Burst(Band, 620 * j, 240, 1.6, .5 * g, .12 + .1 * big, BF); c->Tone(150 * j, 80, (.15 + .4 * big) * g, .14, Sine, BF); if (big > .5) c->Burst(Low, 900, 150, .7, .5 * g, .28, BF, .01); }
	else if (m == 's') { c->Burst(High, 3800, 2200, .5, .16 + .22 * g, .55, BF); c->Burst(Band, 1700, 900, .6, .14 + .2 * g, .7, BF, .05); }
	else if (m == 'n') { c->Burst(Low, 700, 160, .7, .5 * g, .22, BF); c->Burst(High, 3000, 1800, .5, .12 * g, .25, BF); } else if (m == 'h' || m == 'c') { c->Burst(Low, 520 * j, 130, .7, .5 * g, .16, BF); c->Burst(Band, 2600, 1400, .7, .16 * g, .2, BF); }
	else if (m == 'r') { c->Tone(105 * j, 62, .5 * g, .16, Sine, BF); c->Burst(Low, 480, 120, .8, .4 * g, .12, BF); } else if (m == 'b') { c->Burst(Low, 1500, 180, .8, .6 * g, .14, BF); c->Burst(Band, 2900 * j, 1700, 2, .24 * g, .09, BF); c->Tone(82, 40, .4 * g * big, .16, Sine, BF); }
	else { const double f = (520 - 250 * big) * j; for (double k : {1., 1.51, 2.27, 3.42, 4.9}) c->Tone(f * k, f * k * .985, .13 * g / std::sqrt(k), .16 + .3 * big / k, Triangle, BF); c->Burst(Band, 2600, 1100, 1.6, .38 * g, .07, BF); }
}
void Sound::Ui(const std::string& k)
{
	Core& K = *c; if (k == "move") K.Tone(1500, 1250, .05, .045, Triangle, BU); else if (k == "ok") { K.Tone(620, 930, .1, .09, Triangle, BU); K.Tone(1240, 1860, .05, .13, Sine, BU, .05); } else if (k == "back") K.Tone(620, 380, .08, .1, Triangle, BU); else if (k == "bonus") { K.Tone(880, 1320, .09, .14, Triangle, BU); K.Tone(1760, 1770, .045, .24, Sine, BU, .06); } else if (k == "mult") K.Tone(560, 1120, .1, .12, Square, BU);
	else if (k == "bank") { int i = 0; for (double f : {660., 830., 990.}) K.Tone(f, f, .07, .16, Triangle, BU, i++ * .05); } else if (k == "fail") K.Tone(260, 90, .16, .3, Saw, BU); else if (k == "count") K.Tone(520, 520, .16, .16, Triangle, BU); else if (k == "go") K.Tone(1040, 1040, .2, .42, Triangle, BU);
}
}
