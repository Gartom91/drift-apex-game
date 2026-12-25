// Dźwięk gry: src/audio/audio.js. Wszystko liczone na bieżąco (silnik z pętli cyklu spalania, opony, wiatr, turbo, uderzenia, muzyka), bez nagrań.
// Filtry, wygładzanie, kompresor i pogłos liczą się tak samo jak w Web Audio, więc wynik da się porównać z oryginałem próbka po próbce (Tools/sound.sh).
#pragma once
#include <memory>
#include <string>
#include "Drift/Simulation.h"
namespace drift {
/** Otoczenie, które słychać: pokrycie drogi, deszcz, tunel i to, czy kamera jest nisko przy aucie. */
struct SoundWorld { std::string cover; bool wet = false, rain = false, tunnel = false, low = false; /** Prędkość wiatru przy aucie, m/s; poniżej zera: szum jak w oryginale. */ double blow = -1; };
class DRIFTCORE_API Sound {
public:
	Sound(int rate, unsigned seed); ~Sound(); Sound(const Sound&) = delete; Sound& operator=(const Sound&) = delete;
	void Volumes(double engine, double effects, double music); void SetCar(const CarSound& a); void StopCar(); void Active(bool on); void Music(bool on); void Intensity(double v);
	void Update(const Simulation& sim, const SoundWorld& w, double dt);
	void Bov(double g); void Shift(int dir); void Pop(); void Rustle(double k); /** Ptaki: 0 trzepot skrzydeł, 1 krakanie, 2 śpiew. */ void Wild(int kind, double k); void Wipe(double T, double wet); void Impact(double v); void Crash(double e, int glass = 0); /** Uderzenie w przedmiot z danego materiału (litery jak w Scenery::MadeOf, 's' piasek); v w m/s. */ void Knock(char made, double v, double mass); void Ui(const std::string& k = "move");
	/** Woła wątek dźwięku: przeplatane L, P. Liczba klatek dowolna, w środku idą porcje po 128. */
	void Render(float* out, int frames);
private:
	struct Core; std::unique_ptr<Core> c;
};
}
