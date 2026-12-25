// Porównanie bez Unreala: Tools/compare.cmd. compare.exe <wzorzec> [raport] albo compare.exe <wzorzec> -p <część>
#include "Drift/Surfaces.h"
#include "Drift/Simulation.h"
#include <cmath>
#include <iterator>
#include "Drift/Compare.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
int main(int n, char** a) {
	if (n > 2 && !strcmp(a[1], "-kaluze")) { std::ifstream f(a[2], std::ios::binary); const std::string b((std::istreambuf_iterator<char>(f)), {}); drift::Puddles P; if (!P.Load(reinterpret_cast<const uint8_t*>(b.data()), b.size())) return 1; P.wet = .82; for (int i = 0; i < 4000; i++) { const double x = std::sin(i * 1.7) * 900 + i * .13, z = std::cos(i * 2.3) * 800, d = std::sin(i * .37) * 5.4; printf("%.12f\n", P.At(x, z, 0, d, 5)); } return 0; }
	if (n > 1 && !strcmp(a[1], "-nawierzchnie")) { fputs(drift::SurfaceTable(n > 2 ? a[2] : "s13x", n > 3 ? atoi(a[3]) : 1, n > 4 && !strcmp(a[4], "bryla")).c_str(), stdout); return 0; }
	bool ok; const auto t = std::chrono::steady_clock::now(); const bool one = n > 3 && !strcmp(a[2], "-p"); const std::string r = one ? drift::ComparePart(a[1], a[3], ok) : drift::CompareWithOriginal(n > 1 ? a[1] : "Tools/reference.bin", ok);
	if (n > 2 && !one) std::ofstream(a[2], std::ios::binary) << r; fputs(r.c_str(), stdout); printf("\n%s, %.1f s\n", ok ? "OK" : "ROZNICE", std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count()); fflush(stdout); return ok ? 0 : 1;
}
