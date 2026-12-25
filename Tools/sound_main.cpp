// Porównanie dźwięku z oryginałem: te same przejazdy, wynik obok wzorca. sound.exe <folder> [zapisz]
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include "Drift/Sound.h"
using namespace drift; template <class T> static std::vector<T> Get(const std::string& f) { std::ifstream s(f, std::ios::binary); s.seekg(0, std::ios::end); std::vector<T> v(size_t(s.tellg()) / sizeof(T)); s.seekg(0); s.read(reinterpret_cast<char*>(v.data()), v.size() * sizeof(T)); return v; }
int main(int argc, char** argv)
{
	if (std::string(argv[1]) == "cisza") // po wyjściu z każdej trasy do menu ma być cicho: jazda 8 s, potem StopCar i pomiar bez muzyki
	{
		bool fine = true; for (const char* id : {"akiyama", "neon", "alpine", "canyon", "storm", "frost", "mud", "endless"})
		{
			Track t(TrackOf(id)); Simulation sim(t, CarOf("s13x"), Tune{}, 2); Sound S(48000, 5); S.SetCar({}); S.Music(false); S.Active(true); const Theme& T = t.def.theme; SoundWorld W; W.cover = T.cover; W.wet = T.wet > .5; W.rain = T.rain; W.low = true; W.blow = 9;
			std::vector<float> b(1600); const auto run = [&](double sec, bool drive) { double e = 0; int n = 0; for (int f = 0; f < int(sec * 60); f++) { if (drive) { for (int k = 0; k < 4; k++) sim.Step({1, 0, std::sin(f * .05) * .6, f % 200 > 170 ? 1. : 0.}); for (Wheel& q : sim.car.wheels) if (T.wet > .5) q.water = .8; } S.Update(sim, W, 1 / 60.); S.Render(b.data(), 800); for (float v : b) e += double(v) * v; n += 1600; } return std::sqrt(e / n); };
			run(4, true); const double loud = run(4, true); S.StopCar(); run(1.5, false); const double after = run(3, false); const bool good = after < loud * .001; fine &= good; printf("%-8s jazda %.4f, menu %.6f %s\n", id, loud, after, good ? "cisza" : "SŁYCHAĆ");
		}
		return fine ? 0 : 1;
	}
	const std::string dir = argv[1]; const char* UI[] = {"move", "ok", "back", "bonus", "mult", "bank", "fail", "count", "go"}; Track tr(TrackOf("akiyama")); bool ok = true;
	for (const std::string id : {"silnik", "v8", "opony", "tunel", "zdarzenia", "muzyka"})
	{
		const auto in = Get<double>(dir + "/" + id + ".in"); const auto ref = Get<float>(dir + "/" + id + ".ref"); CarSpec sp = CarOf("s13x"); sp.redline = 7600; Simulation sim(tr, sp, Tune{}, 2); sim.car.spec = &sp; Sound S(48000, 5); const bool bCar = in[0] > 0; if (bCar) S.SetCar({int(in[0]), in[1], in[2], in[3], in[4]}); else S.Music(true); S.Active(true); std::vector<float> out(ref.size()); const int N = int((in.size() - 5) / 36); const auto t0 = std::chrono::steady_clock::now();
		for (int k = 0; k < N; k++)
		{
			const double* o = &in[5 + size_t(k) * 36]; if (!bCar) S.Intensity(o[34]); else { const int e = int(o[33]); if (e == 1) S.Impact(o[34]); else if (e == 2) S.Crash(o[34], int(o[35])); else if (e == 3) S.Shift(1); else if (e == 4) S.Pop(); else if (e == 5) S.Rustle(o[34]); else if (e == 6) S.Wipe(o[34], o[35]); else if (e == 7) S.Bov(o[34]); else if (e >= 8) S.Ui(e < 17 ? UI[e - 8] : "move");
				Car& c = sim.car; c.rpm = o[0]; c.throttle = o[1]; c.clutch = o[2]; c.limiter = o[3] != 0; c.boost = o[4]; c.speed = o[5]; c.beta = o[6]; for (int w = 0; w < 4; w++) { Wheel& q = c.wheels[w]; q.slip = o[7 + w * 4]; q.slideV = o[8 + w * 4]; q.load = o[9 + w * 4]; q.surf = int(o[10 + w * 4]); } sim.clearL = o[23]; sim.clearR = o[24]; sim.off = o[25] != 0; sim.s = o[26]; sim.scrape = o[27]; SoundWorld W; W.cover = o[28] == 1 ? "mud" : o[28] == 2 ? "snow" : ""; W.wet = o[29] > 0; W.rain = o[30] > 0; W.tunnel = o[31] > 0; W.low = o[32] > 0; S.Update(sim, W, 1024 / 48000.); }
			S.Render(&out[size_t(k) * 2048], 1024);
		}
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); double e = 0, r = 0, m = 0, c = 0, w2 = 0, worst = 0; for (size_t i = 0; i < ref.size(); i++) { const double d = out[i] - ref[i]; e += d * d; r += double(ref[i]) * ref[i]; w2 += double(out[i]) * out[i]; c += double(out[i]) * ref[i]; m = std::max(m, std::fabs(d)); }
		for (size_t b = 0; b + 9600 <= ref.size(); b += 9600) { double x = 0, y = 0; for (size_t i = b; i < b + 9600; i++) { x += double(out[i]) * out[i]; y += double(ref[i]) * ref[i]; } if (y / 9600 > 1e-6) worst = std::max(worst, std::fabs(10 * std::log10((x + 1e-12) / y))); }
		const double db = 10 * std::log10(e / r), cor = c / std::sqrt(r * w2); printf("%-10s głośność wzorca %.4f, moja %.4f, różnica %.1f dB, zgodność %.5f, największa różnica próbki %.4f, głośność co 0,1 s: do %.2f dB, obciążenie %.2f %% rdzenia\n", id.c_str(), std::sqrt(r / ref.size()), std::sqrt(w2 / ref.size()), db, cor, m, worst, ms / 80); ok &= cor > .99 && worst < .5; std::ofstream(dir + "/" + id + ".out", std::ios::binary).write(reinterpret_cast<char*>(out.data()), out.size() * 4);
	}
	printf("%s\n", ok ? "DŹWIĘK ZGODNY" : "DŹWIĘK RÓŻNY"); return ok ? 0 : 1;
}
