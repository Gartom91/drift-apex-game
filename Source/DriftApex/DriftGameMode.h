#pragma once
#include "DriftApex.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DriftGameMode.generated.h"
class ADriftCar; class ADriftGarage; class ADriftTrackActor;
/** Prędkość, bieg, obroty, punkty i ściemnienie przy powrocie na drogę. */
UCLASS()
class ADriftHud : public AHUD { GENERATED_BODY() public: virtual void BeginPlay() override; virtual void EndPlay(const EEndPlayReason::Type Why) override; virtual void Tick(float Dt) override; ADriftHud() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; } TSharedPtr<class SDriftHud> View; bool bTrack = false; UPROPERTY() TObjectPtr<ADriftCar> Car; UPROPERTY() TObjectPtr<class USkyLightComponent> SkyLight; };
/**
 * Buduje całą scenę z danych oryginału na pustej mapie. Parametry uruchomienia:
 * -DriftBot jedzie sam, -DriftLevel=0..2, -DriftNoDamage, -DriftBench=60 mierzy klatki przez 60 s i zamyka grę, -DriftShots zapisuje zrzuty co 10 s albo co -DriftEvery=, -DriftTour=100 stawia auto co 100 m przez całą trasę i mierzy każde miejsce, -DriftZoo=/sciezka,/sciezka stawia modele przy drodze przed autem, -DriftCheck sprawdza powrót na drogę, -DriftSay=nazwa pliku wyniku.
 */
UCLASS()
class DRIFTAPEX_API ADriftGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADriftGameMode(); virtual void StartPlay() override; virtual void Tick(float Dt) override;
	void UpdateTrackRenderMode(bool bPtChanged);
	/** Ile kształtów (stron Nanite) czeka jeszcze na doczytanie z dysku. */ static int32 Shapes();
private:
	void Light(); bool Ready(); void Told(float P, const TCHAR* What); void OpenGarage(); float Loaded = 0; bool bMenu = false; void Try(); void Crash(); TArray<FString> Crashes; TArray<int32> When = {12, 30, 60, 150}; int32 CrashN = 0, CrashF = -1; float CrashMs = 0, CrashGpu = 0, GpuSum = 0; int32 GpuN = 0, GpuK = 0; float GpuRow = 0; FString GpuText; void Tour(); void Zoo(const FString& List); void Bench(float Dt); void Report();
	UPROPERTY() TObjectPtr<ADriftTrackActor> Track;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> SkyDome;
	UPROPERTY() TObjectPtr<class APostProcessVolume> TrackGrade; UPROPERTY() TObjectPtr<ADriftCar> Car; UPROPERTY() TObjectPtr<ADriftGarage> Room; UPROPERTY() TObjectPtr<class USkyLightComponent> SkyLight; TArray<float> Frames, Gpu; int64 Shown = 0; int32 Peak = 1, Stage = 0; double Idle = 0, Waited = 0, Stuck = 0, LateSay = 0, StageAt = 0, Hung = -9, LoadSay = 1; int32 Peeked = 0, CamWas = 4; void Record(); int32 RecN = 0, RecI = -1, RecSkip = 2; double RecFps = 60; double BenchFor = 0, Warm = 12, Since = 0, NextShot = 0, ShotEvery = 10, Clock = 0; int32 Captured = 0, TryN = 0; TArray<FString> Tries; double TryAt = 0, At = -1; bool bTaken = false, bCheck = false, bLog = false; double LogAt = 0; double TourStep = 0, TourS = -1, TourT = 0; TArray<FVector> Spots; TArray<double> Places; bool bShots = false, bReady = false; int32 Shot = 0; FString Say = TEXT("bench");
	int32 JobsWas = MAX_int32;
};
