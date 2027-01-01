#pragma once
#include "Containers/Ticker.h"
#include "Drift/Data.h"
#include "DriftApex.h"
#include "DriftModel.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DriftMenu.generated.h"
class ADriftCar; class ADriftGarage; class FJsonObject; class SWebBrowser; class SBorder; class SOverlay; class SDriftSplash;
namespace drift { class Sound; }
/**
 * Menu gry: strona Content/Web/menu.html (kod ekranów z oryginału) w przeglądarce silnika, nad obrazem z garażu albo z trasy.
 * Strona woła funkcje z „API strony”, a silnik odpowiada wywołaniami obiektu DA w JavaScripcie.
 */
UCLASS()
class DRIFTAPEX_API UDriftMenu : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& C) override; virtual void Deinitialize() override; static UDriftMenu* Get(const UObject* Any);
	/** Menu jest wyłączone w pomiarach i próbach, które same wybierają trasę i kończą grę. */
	bool On() const { return bOn; } bool Racing() const { return bRace; } const FDriftRace& Race() const { return Order; } const FDriftSettings& Set() const { return Opt; } bool Shown() const { return bShown; } bool Paused() const { return bPaused; }
	// ── API strony ──
	UFUNCTION() void Ready(); UFUNCTION() void Leave(bool bExit); UFUNCTION() bool LeaveSaved(const FString& Request, const FString& Json); UFUNCTION() void Fullscreen(); UFUNCTION() void Garage(const FString& Json); UFUNCTION() bool Save(const FString& Json); UFUNCTION() void Settings(const FString& Json); UFUNCTION() void Strings(const FString& Json); UFUNCTION() void Sound(const FString& Name); UFUNCTION() void Screen(const FString& Name, bool bFull); UFUNCTION() void Start(const FString& Json); UFUNCTION() void Restart(); UFUNCTION() void Resume(); UFUNCTION() void Drag(double Dx);
	UFUNCTION() void CancelLeave(const FString& Request);
	// ── gra ──
	/** Scena wczytana: pokazuje garaż albo oddaje stery. */ void SceneReady(); /** Trasy nie dało się wczytać: komunikat i powrót do garażu. */ void Failed(); void Progress(double P, const TCHAR* What); void Pause(); void CommitResult(const FString& Result); void Finish(); void ResetRun(); /** Zmiany klawiszami w trakcie jazdy, na przykład kamera. */ void Changed(const FString& Json);
	void Attach(ADriftCar* C); void Attach(ADriftGarage* G); /** Napis w języku gracza. */ static FString T(const FString& Pl); /** Jeden dźwięk na całą grę, żeby muzyka nie urywała się między garażem a trasą. */ TSharedPtr<drift::Sound> Audio;
	/** Klawisz albo przycisk pada; prawda, gdy menu go zużyło. */ bool Key(const FKey& K, bool bRepeat, bool bAlt); void Stick(double X, double Y); void Turn(double X); void SetPad(bool bNew);
private:
	bool Frame(float Dt); void Js(const FString& Code); void Show(bool bShow); void Open(); void Apply(); void Travel(); FString Profile() const; FIntPoint Size() const; static int32 Hz(); static FString Quote(const FString& S);
	FString LoadProfile(); bool SaveProfile(const FString& Json); bool WindowCloseRequested();
	FString ProfileWithPathTracingFallback(const FString& Json, bool* bConfirmedOff = nullptr) const;
	void PageLoading();
	void ApplySettingsNow();
	void TickRenderChange();
	bool RenderSlow() const;
	void EndRenderChange();
	void FinishRenderChange();
	void AbortRenderChange(const TCHAR* Stage);
	friend class FDriftKeys;
	TSharedPtr<class FDriftRenderChange, ESPMode::ThreadSafe> RenderChange;
	TSharedPtr<SBorder> RenderCover;
	FDelegateHandle RenderPresent;
	TOptional<int32> PreviousNonBlocking;
	/** Klatki rozgrzewki nowego trybu pod planszą: najpierw widok z kabiny, potem widok gracza, aż obraz się złoży. */ static constexpr int32 WarmCabin = 10; static constexpr int32 WarmFrames = 22; int32 RenderWarm = 0;
	/** Po wyłączeniu path tracingu: tyle klatek z rzędu bez doczytywania kształtów, zanim cienie zostaną w pamięci, ale nie dłużej niż ShapesLimit sekund. */ static constexpr int32 SettleFrames = 3; static constexpr double ShapesLimit = 3.; int32 RenderSettled = 0;
	double RenderRequestedAt = 0, RenderAppliedAt = 0, RenderApplyMs = 0, RenderLongestMs = 0;
	double RenderTickAt = 0, RenderStalledFor = 0;
	uint32 RenderPrecacheJobs = 0;
	int32 RenderShaderJobs = 0;
	enum class ERenderStage { Cover, Compilation, Scene, SceneFence };
	ERenderStage RenderStage = ERenderStage::Cover;
	enum class EAfterRender { None, Resume, Restart };
	EAfterRender AfterRender = EAfterRender::None;
	bool bRenderWasMinimized = false, bRenderFrameRequested = false, bReleaseRenderPause = false;
	bool bRenderSettingsQueued = false, bPtAutoQuality = false;
	bool CheckLeaveTimeout(float Dt);
	void ResetLeave(bool bResumeCar);
	bool ConfirmLeaveWithoutSave(const TCHAR* Message);
	void CompleteLeave();
	TOptional<FString> ProfileOnDisk;
	TOptional<FString> PtFallbackUp;
	bool bPtFallbackRestartNotice = false;
	FString ProfileWarningPath;
	FGuid TrialId;
	bool bProfileBlocked = false, bProfileWarning = false;
	bool bLeaving = false, bExitAfterSave = false, bLeaveDialog = false;
	TWeakObjectPtr<ADriftCar> CarPausedForLeave;
	FString LeaveRequest;
	double LeaveTickAt = 0, LeaveWaited = 0;
	FTSTicker::FDelegateHandle LeaveTick;
	TSharedPtr<SWebBrowser> Web; TSharedPtr<SOverlay> Root; TSharedPtr<SDriftSplash> Splash; TSharedPtr<class FDriftKeys> Keys; FTSTicker::FDelegateHandle Tick; FDriftRace Order; FDriftSettings Opt; TWeakObjectPtr<ADriftCar> Car; TWeakObjectPtr<ADriftGarage> Room; FString RoomLook; static TMap<FString, FString> Words; public: /** Wybrany język to japoński: te same znaki rysuje się wtedy inaczej niż w chińskim. */ static bool bKana; /** Ostatnie użyte wejście to pad: przełącza podpowiedzi przycisków w HUD i menu. */ static bool bPad; private:
	bool bOn = false, bRace = false, bShown = false, bFull = false, bPaused = false, bReady = false, bBooted = false, bScene = false, bTrial = false, bPadSent = false, bMenuFailed = false; double TravelIn = -1, StickAt = 0, FpsT = 0, BootAt = 0, OpenAt = 0, RightX = 0; int32 FpsN = 0, MenuRetries = 0; FIntPoint Seen = FIntPoint(0, 0); FVector2D Held = FVector2D::ZeroVector; TArray<FString> Late; FString MenuUrl;
	/** Próba menu bez rąk (na osobnym zapisie proba.json, -DriftKeep go nie czyści): -DriftMenu="0.5:kod|2:kod" wykonuje kod strony po tylu sekundach, a „zdjecie nazwa” zapisuje obraz. Zegar stoi, gdy scena się wczytuje, chyba że polecenie zaczyna się od wykrzyknika. */ struct FCue { double At; FString Code; }; TArray<FCue> Cues; TMap<FName, float> PadSim; double CueT = 0; TArray<float> Frames; /** „fps nazwa” podaje średnią i najgorszy 1% od poprzedniego takiego polecenia, „bot 1” oddaje kierownicę automatowi. */ void Cue(const FString& Q);
};
