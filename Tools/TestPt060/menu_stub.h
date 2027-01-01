// Deklaracja UDriftMenu z polami, których dotykają wycięte funkcje. Gdy kod zacznie używać nowego pola, kompilacja ma pęknąć.
#pragma once
#include "stubs.h"
#include "DriftQuality.h"

class UDriftMenu;
/** Menu widziane przez FDriftKeys (w grze TWeakObjectPtr). */
struct TWeakRef { UDriftMenu* p = nullptr; TWeakRef& operator=(UDriftMenu* q) { p = q; return *this; } bool IsValid() const { return p != nullptr; } UDriftMenu* operator->() const { return p; } };

class UDriftMenu
{
public:
	// zaślepki otoczenia
	std::vector<std::string>& js = GDelivered; int fullscreen = 0; bool bSaveOk = true, bDialogAnswer = false; std::vector<std::string> dialogs; int saves = 0;
	FString Disk, ProfileWarningPath; bool bProfileWarning = false, bProfileBlocked = false; double BootAt = 0; FIntPoint Seen; TArray<FString> Late;
	FIntPoint Size() const { return {}; } static int Hz() { return 165; }
	/** Zaślepka zapisu na dysk (prawdziwy SaveProfile sprawdzają testy profilu). */
	bool SaveProfile(const FString& j) { saves++; if (bSaveOk) Disk = j; return bSaveOk; }
	FString LoadProfile() { return Disk; }
	void Show(bool b) { bShown = b; if (!b) { bFull = false; RightX = 0; Held = FVector2D::ZeroVector; } }
	void Fullscreen() { fullscreen++; }
	static FString T(const FString& s) { return s; }
	static FString Quote(const FString& s) { return FString(("\"" + s.s + "\"").c_str()); }
	UWorld* GetWorld() { return &GWorld; }
	bool ConfirmLeaveWithoutSave(const char* m) { bLeaveDialog = true; dialogs.push_back(m); bLeaveDialog = false; return bDialogAnswer; }
	bool Shown() const { return bShown; }
	void SetPad(bool b) { bPad = b; }
	static inline bool bPad = false;

	// prawdziwe (wycięte z DriftMenu.cpp)
	void Js(const FString& Code); void PageLoading(); void Ready(); bool Save(const FString& Json); void Settings(const FString& Json); FString ProfileWithPathTracingFallback(const FString& Json, bool* bConfirmedOff = nullptr) const;
	void Apply(); void TickRenderChange(); void FinishRenderChange(); void AbortRenderChange(const TCHAR* Stage); void EndRenderChange(); void ApplySettingsNow();
	void Travel(); void Restart(); void Resume(); void Pause(); void SceneReady(); void Screen(const FString& Name, bool bF);
	void Leave(bool bExit); void ResetLeave(bool bResumeCar); void CancelLeave(const FString& Request); bool CheckLeaveTimeout(float Dt); bool LeaveSaved(const FString& Request, const FString& Json); void CompleteLeave();
	bool Key(const FKey& K, bool bRepeat, bool bAlt); void Stick(double X, double Y); void Turn(double X);

	// pola jak w DriftMenu.h
	TSharedPtr<FDriftRenderChange, ESPMode::ThreadSafe> RenderChange;
	TSharedPtr<SBorder> RenderCover;
	int RenderPresent = 0;
	TOptional<int32> PreviousNonBlocking;
	TOptional<FString> PtFallbackUp;
	bool bPtFallbackRestartNotice = false;
#include "warm.gen.h" // stałe rozgrzewki wycięte z DriftMenu.h
	int32 RenderWarm = 0, RenderSettled = 0;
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
	bool bLeaving = false, bExitAfterSave = false, bLeaveDialog = false;
	TWeakObjectPtr<ADriftCar> CarPausedForLeave;
	FString LeaveRequest;
	double LeaveTickAt = 0, LeaveWaited = 0;
	FTSTicker::FDelegateHandle LeaveTick;
	TSharedPtr<SWebBrowser> Web; TSharedPtr<SDriftSplash> Splash; FDriftRace Order; FDriftSettings Opt; TWeakObjectPtr<ADriftCar> Car; TWeakObjectPtr<ADriftGarage> Room; TSharedPtr<drift::Sound> Audio;
	bool bOn = true, bRace = false, bShown = false, bFull = false, bPaused = false, bReady = true, bBooted = true, bScene = false, bMenuFailed = false;
	double TravelIn = -1, StickAt = 0, OpenAt = 0, RightX = 0; FVector2D Held = FVector2D::ZeroVector; FString MenuUrl;
};
