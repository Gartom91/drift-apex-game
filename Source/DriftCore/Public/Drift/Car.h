// Model jazdy: src/physics/car.js. Krok 240 Hz, te same wzory i ta sama kolejność działań.
#pragma once
#include "Drift/Data.h"
#include "Drift/Damage.h"
namespace drift {
struct Input { double throttle = 0, brake = 0, steer = 0, handbrake = 0; };
/** Podłoże pod jednym kołem poza asfaltem, tylko w wersji UE. grip: przyczepność względem suchego asfaltu; peak: przy jakim poślizgu trzyma najlepiej; slide: ile zostaje w pełnym poślizgu; roll i plough: opór toczenia i spychania na boki [m/s²]; bump: nierówności; dig: opór kół, które się zakopują; drag, dragV: hamowanie całego auta w głębokim gruncie; lag: droga, na której opona łapie przyczepność [m]; loud: jak głośno szumi pod kołem. */
struct Surface { const char* id; double grip, peak, slide, roll, plough, bump, dig, drag, dragV, lag, loud; };
DRIFTCORE_API const std::vector<Surface>& Surfaces(); DRIFTCORE_API const Surface* SurfaceOf(const std::string& id);
/** kind: podłoże koła; puste oznacza wzory oryginału, więc porównanie z nim się nie zmienia. */
struct Env { double gx = 0, gz = 0; std::array<int, 4> surf{}; std::array<const Surface*, 4> kind{}; };
struct Wheel { bool front = false, left = false; double omega = 0, angle = 0, load = 0, slip = 0, kappa = 0, alpha = 0, fx = 0, fy = 0; int surf = 0; double slideV = 0, x = 0, z = 0, y = 0, d = 0, temp = 70, hot = 0, lay = 0, water = 0, /** Sucho pod dachem na mokrej trasie, 0–1. */ dry = 0, lag = 0, bump = 0, bv = 0; /** Tylko wersja UE: co opona niesie na sobie z poprzedniej nawierzchni ('w' woda, 's' śnieg, 'm' błoto, 'd' ziemia i żwir) i ile tego jeszcze jest, 0–1. firm: koło stoi na lodzie albo na twardym miejscu w błocie. */ char what = 0; double carry = 0; bool firm = false; /** Pełna bryła: ugięcie zawieszenia (dodatnie, gdy koło idzie w górę), wysokość ziemi pod kołem i styk. */ double travel = 0, gy = 0; bool on = true; };
/** Auto jako bryła 3D (tylko wersja UE): środek masy, obrót, prędkości i cztery zawieszenia. Reszta gry dalej czyta i zmienia płaskie liczby auta (x, z, yaw, vx, vz, r); Take() przenosi te zmiany do bryły, Give() oddaje jej ruch. */
struct DRIFTCORE_API Chassis {
	/** Kawałek ziemi pod autem: wysokość w punkcie (x, z) i normalna. Kolejno cztery koła, przód i tył. */ struct Patch { double x = 0, z = 0, y = 0; V3 n{0, 1, 0}; double At(double X, double Z) const { return y - ((X - x) * n.x + (Z - z) * n.z) / n.y; } };
	bool on = false; V3 x, v, w; Quat q; double m = 1200, h = 0.46, roof = 1.27, clear = 0.15; V3 J{2300, 2400, 600}; std::vector<V3> skin; std::array<Patch, 6> patch; int wheels = 4;
	/** Dla następnego uderzenia: wysokość górnej krawędzi przeszkody, ile przeszkoda podbija auto, tarcie (ujemne: z wywołania) i największy impuls, jaki przeszkoda wytrzyma [kg·m/s]. */ double top = 1e9, lift = 0, rub = -1, most = 1e300; /** Jak głęboko auto już weszło w przeszkodę [m]. */ double deep = 0; void Plain() { top = 1e9; lift = 0; rub = -1; most = 1e300; deep = 0; arm = 0.08; }
	/** Zgniatanie: przy mocnym uderzeniu blacha ustępuje o give metrów, więc auto staje przez kilka setnych sekundy, a nie w jednej chwili. */ double give = 0, giveA = 0, giveT = 0, giveV = 0, vert = 1; /** Ile poniżej środka masy wypada styk [m]: im niżej, tym mocniej auto się przechyla i zadziera. */ double arm = 0.08;
	V3 F() const { return q.Turn({0, 0, 1}); } V3 U() const { return q.Turn({0, 1, 0}); } V3 L() const { return q.Turn({1, 0, 0}); } V3 O() const { return x - U() * h; } V3 At(const V3& p) const { return x + q.Turn({p.x, p.y - h, p.z}); } V3 Vel(const V3& p) const { return v + w.Cross(p - x); }
	V3 Spin(const V3& t) const; void Push(const V3& j, const V3& p); double Strike(const V3& p, const V3& n, double rest, double fric, double bias = 0); void Move(double dt); void Angles(double& yaw, double& pitch, double& roll) const; static Quat Of(double yaw, double pitch, double roll);
	/** Najniższy punkt nadwozia albo opony. */ double Low(double wheelR) const;
};
/** Zachowanie auta liczonego pełną bryłą; dobrane próbą „zwrot” i „gracz” (Tools/zderzenia_main.cpp). Płaski model z oryginału z tego nie korzysta. */
struct Feel {
	double front = 1.10, drift = 0.10, rear = 0.20, wet = 1.05; // przyczepność: przód, dodatek tyłu w drifcie i poza nim, mokra jezdnia
	double stop = 0.74, stopPool = 0.16; // hamowanie na mokrej jezdni względem skręcania i ile jeszcze zabiera kałuża
	double pool = 0.06, poolFast = 0.30; // ile zabiera kałuża powoli i szybko
	double damp = 0.10, gas = 0.6; // tłumienie obrotu, wyczucie gazu na prostej
	double from = 0.68, to = 1.02, cut = 0; // ukryte ujmowanie gazu przy poślizgu tyłu: wyłączone, auto dostaje tyle gazu, ile wciska gracz (1: jak w oryginale)
	double help = 0.9, ease = 0.95; // pomoc przy ręcznym i w drifcie: poziom trudny i pozostałe
	double follow = 10, swing = 1.55; // jak szybko auto idzie za kierownicą i ile może obracać się ponad przyczepność
	double quick = 1.4, keys = 1.6; // szybkość skrętu kół i narastania skrętu z klawiatury
};
extern DRIFTCORE_API Feel FEEL;
class DRIFTCORE_API Car {
public:
	Car(const CarSpec& s, const Tune& t = {}, int assist = 2);
	void Configure(const CarSpec& s, const Tune& t); void Reset(double x, double z, double yaw, double v = 0);
	bool Shift(int dir); void Step(const Input& in, const Env* env);
	/** Wersja UE: te same opony i silnik, ale obciążenia kół, przechyły i wyskoki wynikają z ruchu bryły na zawieszeniu. */ void StepFull(const Input& in, const Env& env); void Full(bool bOn); void Set(double pitch, double roll); void Take(); void Give(); Chassis body;
	double Impulse(double px, double pz, double nx, double nz, double rest = 0.18, double fric = 0.16);
	double Ratio(int g) const; double TorqueAt(double rpm) const;
	const CarSpec* spec; Tune tune; const Damage* dmg = nullptr; const Ground* road; std::array<Wheel, 4> wheels;
	/** Tylko pełna bryła. Trafione auto: przez tyle sekund wspomaganie puszcza, więc uderzenie może je obrócić. dazeK: jaką część wspomagania to zabiera (ujemne: zależnie od poziomu). */ double daze = 0, dazeK = -1; void Jar(double dv) { if (dv > 0.5) daze = std::max(daze, std::min(2.2, 0.35 + dv * 0.45)); } double Loose() const { return daze <= 0 ? 0 : smooth(0, 0.35, daze) * (dazeK >= 0 ? dazeK : level == 0 ? 0.35 : level == 1 ? 0.65 : 1.0); }
	int assist, level = 1; double tamed = 1; /** Ile z gazu zostaje po wyczuciu, które broni przed zerwaniem tyłu. */ bool automatic = true; double muTrack = 1, m = 0, Iz = 0, L = 0, lock = 0, Iw = 1.5, cg = 0;
	double x = 0, y = 0, z = 0, yaw = 0, vx = 0, vz = 0, r = 0, steer = 0, steerIn = 0, tx = 0, ty = 0, dtx = 0, dty = 0, ax = 0, ay = 0, rpm = 0; int gear = 1, shiftDir = 0; double shiftT = 0, /** Tylko wersja UE: szarpnięcie po dopięciu wyższego biegu, gdy koło zamachowe oddaje swój pęd. */ surge = 0, fly = 0, sinceShift = 1, throttle = 0, brake = 0, handbrake = 0, beta = 0, speed = 0; bool limiter = false;
	double limT = 0, clutch = 1, stopT = 0, boost = 0, discT = 20, vf = 0, vl = 0, want = 0, wantT = 0;
private:
	struct Drv { Assist A; double thr = 0, brk = 0, grippy = 1, tame = 1, axle = 0, lockT = 0, Ieff = 1, brakeF = 0, brakeR = 0, hb = 0, camber = 1, stick = 1, mu0 = 1; bool into = false; };
	void Cockpit(Drv& q, const Input& in, double Vf, double Vl, double sp, double quick); void Motor(Drv& q, const Input& in, double Vf, double sp); void Tyre(const Drv& d, int i, const Surface* K, int surf, double vwf, double vwl, double sp, double lag0, double floor, double fine, double& bx, double& by); void Hop(int i, const Surface* K, double sp, double low); void Lean(const Input& in, double af, double al, double sp); double Knock(double px, double pz, double nx, double nz, double rest, double fric);
	struct { double x = 0, y = 0, z = 0, yaw = 0, vx = 0, vz = 0, r = 0; } gave; void Autobox();
};
}
