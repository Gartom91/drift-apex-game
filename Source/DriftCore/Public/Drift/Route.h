// Droga trasy bez końca: przy każdym starcie losowa kolejność odcinków z banku (Tools/bezkonca.mjs).
// Każdy odcinek zaczyna się i kończy prostą w tym samym kierunku, więc składanie to samo przesuwanie. Teren, bandy i przeszkody liczy świat banku.
#pragma once
#include <memory>
#include "Drift/World.h"
namespace drift {
class DRIFTCORE_API Route {
public:
	/** Miejsce w drodze: numer odcinka i przesunięcie względem banku. z maleje wzdłuż drogi; ds jest wielokrotnością 40 m. */
	struct Slot { int sec = 0; double s0 = 0, s1 = 0, ds = 0, dx = 0, dy = 0, dz = 0, top = 0, end = 0; };
	struct Joint { double s, x, y, z; };
	/** data: plik .odc; seed: ziarno kolejności; most: ile różnych odcinków w jednej drodze. */
	static std::shared_ptr<Route> Make(const std::string& id, const uint8_t* data, size_t size, uint32_t seed, int most = 16); static std::shared_ptr<Route> File(const std::string& id, const std::string& file, uint32_t seed, int most = 16);
	Route(const Route&) = delete; Route& operator=(const Route&) = delete;
	/** Dane zderzeń banku (.hit) przełożone na tę drogę. */
	std::vector<uint8_t> Hit(const uint8_t* data, size_t size) const;
	const Slot& At(double z) const { return slots[static_cast<size_t>(Of(z))]; } int Of(double z) const; const Slot& Along(double s) const;
	/** Odcinek banku, do którego należy punkt albo kawałek drogi. */ int SecAtZ(double z) const; int SecAtS(double s) const;
	std::string Order() const;
	std::vector<Slot> slots; std::vector<Joint> joints; TrackDef def, bankDef; std::unique_ptr<Track> track, bankTrack; std::unique_ptr<World> bank; uint32_t seed = 0;
private:
	Route() = default;
};
}
