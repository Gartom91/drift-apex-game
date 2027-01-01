// Ludzie i zwierzęta przy trasie: siatki i ruch z Tools/folk_dax.py, motyle i biegacze pustynne z Tools/life.py, wszystko porusza Shaders/Life.ush. Oryginał ich nie ma.
// Rozstawienie wynika z odcinka trasy i ziarna, więc działa też na trasie bez końca. Zwierzę nigdy nie wbiega na drogę, a ptaki zawsze zdążą odlecieć.
#pragma once
#include "CoreMinimal.h"
#include "DriftBreeze.h"
#include "DriftLife.generated.h"
struct FDriftTheme;
/** Instancje zmieniają miejsce w każdej klatce, więc granice obejmują całą trasę, a niewidoczne sztuki odrzuca karta graficzna. */
UCLASS()
class UDriftFauna : public UDriftForest
{
	GENERATED_BODY()
public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override { return FBoxSphereBounds(FVector::ZeroVector, FVector(3000000), 5200000); }
};
class FDriftLife
{
public:
	void Setup(AActor& Owner, const drift::Track& P, drift::World& W, const FDriftTheme& T, uint32 Seed, const class FDriftPlants* Green); /** Wszystko wraca na swoje miejsca. */ void Reset();
	void RenderMode(bool bPt);
	struct FCar { double X, Z, Vx, Vz; }; /** Przedmiot na chodniku, który trzeba obejść: środek i połowy boków w układzie obróconym jak w drift::Solid. */ struct FBlock { double X, Z, C, S, Hx, Hz; /** Spód i wysokość w metrach oraz miejsce podstawy: słup zajmuje tylko swoją podstawę, a rzecz wisząca nad głowami niczego. */ double Y, H, Bx, Bz; }; TFunction<void(TArray<FBlock>&)> Blocks; /** Zderzenie z tej klatki: miejsce i siła w m/s. Ludzie kucają albo uciekają, zwierzęta się płoszą; Step czyta spis i go czyści. */ struct FBang { double X, Z, K; }; TArray<FBang> Bangs; /** S: miejsce gracza na trasie; Time: czas świata w sekundach. */ void Step(double Time, double S, const drift::Breeze* Air, TConstArrayView<FCar> Cars, bool bSoil);
	/** Odgłosy do zagrania w tej klatce. */ enum ECue { Wings, Caw, Chirp }; struct FCue { ECue Kind; double X, Z, K; }; TArray<FCue> Cues; int32 Num() const { return All.Num(); } /** Najdłuższe liczenie jednej klatki, ms. */ double Worst = 0; FString Tell() const;
private:
	enum EMesh { Crow, Finch, Pigeon, Hawk, Fly, Weed, Deer, Fox, Man0, ManN = Man0 + 15, Meshes }; enum EState { Sit, Leave, Pass, Circle, Flit, Roll, Graze, Rise, Walk, Run, Stand, Scare, Hop, Duck }; /** Czym zajmuje się stojący człowiek. */ enum ERole { Stroll, Watch, Talk, Type, Call, Idle };
	struct FBeast
	{
		int32 Mesh = 0, Slot = -1, Cell = 0; EState State = Sit; double X = 0, Y = 0, Z = 0, Vx = 0, Vy = 0, Vz = 0, Yaw = 0, Ph = 0, Am = 0, Hd = 0, T = 0, Wait = 0, S = 0, Size = 1, Ox = 0, Oy = 0, Oz = 0, R = 0, Bank = 0, Side = 1, Seen = 0; FQuat Q = FQuat::Identity; float Was[4] = {}; FLinearColor Tint = FLinearColor::White;
		/** Ruch grany teraz i ten, z którego właśnie przechodzi: numery w spisie DriftFolk.inl, chwile w klatkach; Mix: udział poprzedniego. */ int32 Ca = -1, Cb = -1; double Pa = 0, Pb = 0, Mix = 0, Fade = .25, Rate = 1; /** Zwrot głowy i barwa dodatku (parasol + wilgoć). */ double Look = 0, Extra = 0;
		/** Człowiek: zajęcie, czas do zmiany, własne miejsce na chodniku i zwrot; potem odruch: co, za ile, dokąd patrzy i jak długo jeszcze ucieka. */ ERole Role = Stroll; double ActT = 0, Home = 0, Turn0 = 0, Due = -1, Calm = 0, Rx = 0, Rz = 0, Alert = 0, Flee = 0, Hold = 0; int32 Gait = 0, Act = 0; EState Next = Stand;
	};
	struct FPool { UDriftFauna* C = nullptr; TArray<int32> Free; }; FPool Pools[Meshes]; TArray<FBeast> All; TSet<int32> Cells; TArray<TFunction<void()>> Queue; const drift::Track* Path = nullptr; drift::World* Ground = nullptr; FString Id; uint32 Salt = 0; double Last = -1, Song = 3, Dense = 1; drift::Rng Die{1}; bool bSnow = false; const FDriftPlants* Plants = nullptr;
	static void Play(FBeast& B, int32 Clip, double Fade = .25, double From = -1); /** Way: droga przebyta w tej klatce, metry. */ static void Move(FBeast& B, double Dt, double Way = 0); static bool Done(const FBeast& B); int32 Told[4] = {}; /* odruchy: odskoki, kucnięcia, ucieczki ludzi, płoszenia zwierząt */ bool Take(FBeast& B, int32 Mesh); void Drop(FBeast& B); void Draw(FBeast& B); void Populate(int32 Cell); bool Spot(double S, double D, double R, double Slope, double& X, double& Y, double& Z) const; double Floor(double X, double Z, double& S) const;
	void Bird(FBeast& B, double Dt, const drift::Breeze* Air, TConstArrayView<FCar> Cars); void Beast(FBeast& B, double Dt, TConstArrayView<FCar> Cars); void Tumble(FBeast& B, double Dt, const drift::Breeze* Air, TConstArrayView<FCar> Cars); /** Przechodzień na chodniku; false: znika, bo nie ma już dokąd uskoczyć. */ bool Person(FBeast& B, double Dt, TConstArrayView<FCar> Cars); bool Taken(double X, double Z, double R) const; void Fence(); void Crowd(int32 Cell, drift::Rng& R); TArray<FBlock> Things; TMap<FIntPoint, TArray<int32>> Yard; bool bYard = false; mutable std::vector<const drift::Solid*> Near;
};
/** Auta jadące po wiaduktach nad trasą. Miejsce każdego wynika z czasu, więc nic nie trzeba zapamiętywać; jeżdżą tylko po dwóch najbliższych wiaduktach. */
class FDriftTraffic
{
public:
	/** Folder: katalog siatek trasy; Decks: ustawienie wiaduktów, x wzdłuż trasy. */ void Setup(AActor& Owner, const FString& Folder, TConstArrayView<FTransform> Decks, uint32 Seed); void Step(double Time, const FVector& Eye);
	void RenderMode(bool bPt);
private:
	struct FKind { UDriftFauna* Body = nullptr; UDriftFauna* Glass = nullptr; double Half = 2.3; int32 Used = 0; }; TArray<FKind> Kinds; UDriftFauna* Lamps = nullptr; struct FRide { int32 Kind = 0, Slot = 0, Near = 0, Lane = 1, Deck = -1; double Off = 0, X = 0; }; TArray<FRide> Rides; TArray<FTransform> At; int32 Now[2] = {-1, -1}; static constexpr double Long = 78;
};
