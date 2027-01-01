#pragma once
#include "Async/Future.h"
#include "Drift/Rivals.h"
#include "Drift/Route.h"
#include "Drift/Scenery.h"
#include "Drift/Sound.h"
#include "DriftApex.h"
#include "DriftModel.h"
#include "DriftCabin.h"
#include "GameFramework/Pawn.h"
#include "DriftHud.h"
#include "DriftFx.h"
#include "DriftTrample.h"
#include "DriftCar.generated.h"
class UCameraComponent;
/** Auto: fizyka oryginału w stałym kroku 240 Hz, obraz między krokami, kamery z src/game/camera.js, zasady przejazdu i rywale z src/game/race.js. */
UCLASS()
class DRIFTAPEX_API ADriftCar : public APawn
{
	GENERATED_BODY()
public:
	ADriftCar();
	/** Stawia auto na trasie; D to odsunięcie od osi, Turn obrót względem drogi w radianach. */
	void PlaceAt(double S, double D = 0, double Turn = 0, int32 Level = -1);
	/** Test powrotu: wyrzuca auto z drogi w kolejnych miejscach i poziomach, wraca klawiszem R i mierzy narysowane auto w pierwszych klatkach. */
	void StartReturnTest(); bool ReturnTestDone() const { return TestN >= 9; }
	/** Wczytuje trasę, auto, rywali i zasady wybranego trybu. */
	/** Droga trasy bez końca, ułożona przed Setup. */ std::shared_ptr<drift::Route> Way; bool Setup(const FDriftRace& R, bool bBot); /** Próby: auto jedzie samo. */ void Bot(bool bOn) { if (Run) Run->auto_ = bOn; }
	/** Menu: ustawienia od razu, pauza, przejazd od nowa i wynik w JSON (pola jak w src/game/race.js, finish). */ void Apply(const FDriftSettings& S); void Pause(bool bOn) { bPause = bOn; if (drift::Sound* A = Snd()) A->Active(!bOn); } void Again(); FString ResultJson(bool bFinished) const;
	/** Kamera 0..6: izometryczna, bliska, daleka, obrotowa, za autem, z maski, z kabiny. */ void SetCam(int32 I); int32 GetCam() const { return CamMode; } /** Ekran ładowania: na kilka klatek zakłada wszystkim autom ledwo widoczne wgniecenie. Pogięta blacha ma przy path tracingu własne shadery i pierwsze zderzenie zatrzymywało obraz na 100–250 ms. */ void Crumple(bool bOn);
	/** Pod planszą przełączania path tracingu, przy zatrzymanym aucie: widok z kabiny, wgniecenie i po jednej niewidocznej cząstce, czyli to, co ekran ładowania pokazuje karcie w trybie z początku jazdy. */ void WarmUp(bool bOn);
	virtual void Tick(float Dt) override;
	const drift::Run* GetRun() const { return Run.Get(); } drift::Scenery* GetRoad() const { return Road.Get(); } /** Trasa, na której widać potrącone przedmioty i pogięte bandy. */ UPROPERTY() TObjectPtr<class ADriftTrackActor> Track; void Attach(ADriftTrackActor* T);
	/** Test zderzeń: czyści trasę i wypuszcza auto z prędkością V (m/s), obrócone o Turn. Eye: stała kamera obok drogi (metry wzdłuż, w bok i w górę od miejsca startu). */
	void Tell();
	void Launch(double S, double D, double Turn, double V, const FVector& Eye, bool bWith = false); /** Kamera próbna patrzy stale w to miejsce (-DriftLook="wzdłuż,w bok,w górę" od startu), a nie na auto. */ FVector Look = FVector::ZeroVector; /** Próby ze zdjęciami: każda klatka to 1/60 s. */ bool bStep = false; /** Kamera próbna jedzie razem z autem: Watch w jego układzie (przód, prawo, góra). */ bool bRide = false; /** Próba: pełny gaz bez skręcania. */ bool bFull = false; /** Próba poślizgu: gaz i pełny skręt w tę stronę, na początku z ręcznym; 2: strzały z wydechu. */ double Drill = 0, DrillT = 0; void SetLevel(int32 L) { Run->sim.car.level = L; Run->sim.car.assist = drift::Levels()[L].assist; Run->dmg.k = drift::Levels()[L].hurt; Run->dmg.Apply(); } FVector Watch = FVector::ZeroVector;
	/** Próba śladów: rusza z danego miejsca z prędkością V, jedzie T sekund ze stałym gazem i skrętem, po czym wszystko staje, a kamera dalej słucha drift.Eye. */
	void Demo(double S, double D, double Turn, double V, double Steer, double Gas, double T); /** Punkt na trasie: metry od startu i metry w lewo. */ FVector Spot(double S, double D) const { const drift::Proj P = Path->At(S); return DriftSpace::Pos(P.cx + P.lx * D, P.cy, P.cz + P.lz * D); }
	/** Ściemnienie obrazu przy powrocie na drogę, 0..1. */
	float Black() const { return Run ? static_cast<float>(Run->Black()) : 0; }
	/** Dane dla HUD-u i zdarzenia od ostatniej klatki; kto je pokazuje, ten czyści listę. */
	struct FHudState Hud() const; TArray<struct FHudEvent> Events; /** Odliczanie 3-2-1 przed startem, tak jak w grze; pomiary i testy jadą bez niego. */ void Countdown(); bool bCountdown = false; const UDriftModel* GetModel() const { return Model; } const std::vector<std::unique_ptr<drift::Rival>>& GetField() const { return Field; }
	int32 Hops = 0; void Glide();
	double Wall = 0, PilotT = 0, PilotAt = 1, PilotWall = 0; int64 PilotSteps = 0; int64 Steps = 0; /** Fizyka stoi, dopóki scena nie jest gotowa do pokazania. */ bool bHold = true; /** nagranie: auto i kamera stoją nieruchomo */ bool bFreeze = false; float Loaded = 0; FString LoadText = TEXT("Drzewa i otoczenie");
private:
	/** Dźwięk oryginału liczony na żywo; bez karty dźwiękowej wskaźnik jest pusty. */ UPROPERTY() TObjectPtr<class UDriftSynth> Synth; drift::Sound* Snd() const; void Noise(double Dt, int32 Gear); bool bWasLim = false; double LastBump = -1, LastKnock = -1, LastBrush = -1; bool bCracked = false; UPROPERTY() TObjectPtr<ADriftFx> Fx; void Particles(double Dt, bool bWarm);
public:
	void RenderMode(bool bPt);
	bool bWarmUp = false, bWarmCut = false; int32 WarmCam = 4; TArray<double> WarmEye; TSet<UDriftModel*> Creased; /** Obraz zatrzymanego auta bez ruchu czasu. */ void Still(bool bWarm);
	ADriftFx* GetFx() const { return Fx; } /** Strzał z wydechu po zmianie biegu albo na ograniczniku. */ void Backfire();
private:

	/** Woda na drodze, wspólna z obrazem. */ drift::Puddles Water; /** Lód na śniegu albo twarde miejsca w błocie. */ std::unique_ptr<drift::Firm> Hard; /** Wiatr na tej trasie. */ TUniquePtr<drift::Breeze> Air; double DemoT = 0, DemoSteer = 0, DemoGas = 0, DemoD = 0; bool bPark = false;
	/** Brud na aucie (błoto lub kurz, śnieg, osad na szybach, smugi) i wycieraczki, jak grimy w race.js. */ void Grimy(double Dt); void Washed(); FLinearColor Dirt = FLinearColor(0, 0, 0, 0), Wip = FLinearColor(9, 1, 0, 0); double Wash = 0, Muck = 0; bool bCleaning = false, bWiping = false; float RainK = 0;
	/** Reflektory i światło stopu na drodze. */ void Beams(); UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Heads; UPROPERTY() TObjectPtr<class USpotLightComponent> StopL;
	/** Koleiny pod kołami wszystkich aut. */ FDriftTrample Ruts; void Soft(double Dt); void Live(); /** Liczy w tle teren przed autem; prawda, gdy wszystko w zasięgu jest gotowe. */ bool Soil(); TArray<TPair<FIntPoint, TFuture<std::unique_ptr<drift::World::Tile>>>> Soils; virtual void EndPlay(const EEndPlayReason::Type Why) override; drift::Pose Low(const drift::Pose& V, int32 Id, const drift::Simulation& S, double Dt) { drift::Pose P = V; P.y -= Ruts.Sink(Id, S, Dt); return P; }
	void Impacts(double Dt); /** Ślady uderzeń: wgniecenia i rysy na modelu, odpadające części, odłamki; Prefix odróżnia części aut rywali. */ bool Wounds(drift::Wounds& W, UDriftModel* M, const drift::Car& C, const drift::Pose& V, const FString& Prefix, bool bLoud);
	int32 Mends = 0; void ReturnTest(double Dt); int32 TestN = -1, TestFrame = 0; double TestT = 0, TestWorst = 0;
	// przebieg przejazdu: src/game/race.js
	void Rules(double Dt);
	void ShowCheckpoint(int32 Index, double Time);
	void Finish(); void Rumble(double Strong, double Weak, double Ms); friend class UDriftMenu; /** Jedna linia do prób: prędkość, pedały, skręt, bieg, kamera, asysta, wibracje. */ FString Line() const; double RumbleTill = 0; float RumbleS = 0, RumbleW = 0; void Say(const TCHAR* Kind, const FString& Text, double Value = 0); FString TrackId, CarId; double CountT = 0, WrongT = 0, OffHint = 0, BestTime = 0, Best = 0; int32 LastCount = 0; bool bWasBack = false, bWasOff = false, bDamaged = false, bPause = false, bMenu = false, bTold = false, bManual = false; double DoneT = 0, Flash = 0; int32 Laps = 0, Place = 1, Crashes = 0; FDriftRace Order; FDriftSettings Opt; TArray<double> BestSplits;
	void ReadInput(double Dt); void Show(double Dt); void Camera(double Dt, bool bSnap); void High(double Dt, bool bSnap); void Reveal(double Dt, bool bSnap); void Low(double Dt, bool bSnap); double Aspect() const; void Rivals(double Dt, bool bRun); void Duel(double Dt);
	TUniquePtr<drift::Track> Path; TUniquePtr<drift::World> Ground; TUniquePtr<drift::Run> Run; TUniquePtr<drift::Scenery> Road; drift::Pose View; double Acc = 0;
	/** Wnętrze widziane z kabiny. */ UPROPERTY() TObjectPtr<UDriftCabin> Cabin; bool Inside() const;
	UPROPERTY() TObjectPtr<UDriftModel> Model; UPROPERTY() TObjectPtr<UCameraComponent> Cam; UPROPERTY() TArray<TObjectPtr<UDriftModel>> Others; std::vector<std::unique_ptr<drift::Rival>> Field; std::vector<drift::CarHit> Pairs;
	int32 Returns = 0; double Shake = 0, Clock = 0;
	// stan kamery, nazwy jak w LowCam
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> CutSet; double CutH = 0; bool bAbove = false;
	double CamYaw = 0, CamY = 0, CamF = 54, CamSp = 0, CamAc = 0, CamLat = 0, CamG = 0, CamLook = 0, CamSway = 0; int32 CamMode = 4; bool bCut = false;
	// kamery z góry, nazwy jak w race.js, aim
	double TopAz = .7853981634, TopD = 56, TopP = 42, TopLx = 0, TopLz = 0, TopSp = 0, TopF = 30; FVector TopAt = FVector::ZeroVector;
};
