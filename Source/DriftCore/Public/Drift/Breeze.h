// Wiatr: podmuchy wędrujące przez trasę. Ten sam wzór liczy DaxGust w Shaders/Wind.ush, więc drzewa, trawa, liście, dym i auto dostają ten sam podmuch w tym samym miejscu.
// W oryginale wiatr tylko kołysze trawą; bez tego obiektu symulacja jedzie tak jak oryginał.
#pragma once
#include "Drift/World.h"
namespace drift {
class DRIFTCORE_API Breeze {
public:
	/** Siła i kierunek dla trasy; seed zmienia kierunek między przejazdami. */ Breeze(const std::string& theme, uint32_t seed);
	/** Podmuch 0–1 w miejscu x, z (metry). */ double Gust(double x, double z) const;
	/** Prędkość wiatru w m/s bez osłony. */ double Speed(double x, double z) const { return Mean() + Rise() * Gust(x, z); }
	double Mean() const { return 2.2 + 4.6 * power; } double Rise() const { return 4.5 + 9.5 * power; }
	/** Osłona: 0 w tunelu, ok. 0,4 w gęstym lesie, 1 w polu, trochę więcej na moście. */ double Lee(const World& w, double s, double x, double z) const;
	/** Czas w sekundach, ten sam co w materiałach (węzeł Time). */ double t = 0; double power = 0.5, dx = 0.8, dz = 0.6;
	/** Prędkość wędrówki podmuchów, m/s. */ static constexpr double RUN = 11;
private:
	mutable std::vector<const Solid*> near;
};
}
