// Twarde miejsca na miękkiej drodze: lód na śniegu, odsłonięty stary asfalt i ubity żwir w błocie. Tę samą tabelę czyta fizyka i obraz (Shaders/Firm.ush).
#pragma once
#include <memory>
#include <vector>
#include "Drift/Car.h"
namespace drift {
class Track; class Route; class Puddles;
class DRIFTCORE_API Firm {
public:
	/** s0, s1: początek i koniec, d: środek w poprzek drogi, b: połowa szerokości; kind: 'i' lód, 'a' stary asfalt, 'g' ubity żwir. */
	struct Spot { double s0, s1, d, b, slant; char kind; double look; };
	/** Co ile metrów drogi jest wpis i wymiary obrazu, w którym tabela trafia do materiałów. */
	enum { STEP = 2, W = 512, H = 16 };
	/** Pusty wynik, gdy droga nie jest miękka. Ta sama droga i ziarno dają te same miejsca; w trybie bez końca każdy odcinek ma swoje, więc powtórka początku też się zgadza. */
	static std::unique_ptr<Firm> Make(const Track& t, const Route* r, uint32_t seed);
	/** Pas twardego miejsca w poprzek drogi; b ujemne oznacza, że go tu nie ma. */
	void Lane(double s, double& c, double& b) const;
	/** Ile metrów do brzegu, dodatnie w środku. Brzeg jest poszarpany tym samym szumem co w obrazie. */
	double In(double x, double z, double s, double d) const; const Surface* Under(double x, double z, double s, double d) const;
	/** Kolejno B, G, R, A dla W na H punktów. */
	std::vector<unsigned char> Pixels() const;
	std::vector<Spot> spots; const Puddles* noise = nullptr; bool ice = false;
private:
	struct Cell { unsigned char c = 128, b = 0, look = 0; }; std::vector<Cell> cells; const Surface *first = nullptr, *second = nullptr; void Put(const Spot& q);
};
}
