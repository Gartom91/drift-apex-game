// Przypadki PT-08/09/10/11. menu_under_test.inc = prawdziwe funkcje z DriftMenu.cpp (wycina pt-render.test.mjs).
#include "menu_stub.h"
#include "menu_under_test.inc"
#include <cstring>

static int GFail = 0;
#define CHECK(x) do { if (!(x)) { std::printf("  FAIL wiersz %d: %s\n", __LINE__, #x); GFail++; } } while (0)

static const char* PtCvars[] = {
	"r.PathTracing.MaxBounces", "r.PathTracing.LightGridResolution", "r.PathTracing.ShaderExecutionReordering", "r.PathTracing.EnableEmissive",
	"r.PathTracing.Visualize.SamplesPerPixel", "r.PathTracing.Visualize.IndirectGuiding", "r.PathTracing.MaxPathIntensity", "r.Nanite.MaxPixelsPerEdge",
	"r.Nanite.Tessellation", "r.RayTracing.Nanite.Mode", "r.PathTracing.Visualize", "r.NGX.DLSSRR.Preset", "r.NGX.DLSS.DenoiserMode"};

static const char* const FreshCvar = "r.Shadow.Virtual.Cache.ForceInvalidateDirectional";

struct World
{
	UDriftMenu M; ADriftCar Car;
	std::map<std::string, std::string> Base;
	World()
	{
		auto& V = IConsoleManager::Get().vars;
		const std::pair<const char*, const char*> Init[] = {
			{"r.PathTracing", "1"}, {"r.PathTracing.MaxBounces", "32"}, {"r.PathTracing.LightGridResolution", "256"}, {"r.PathTracing.ShaderExecutionReordering", "1"},
			{"r.PathTracing.EnableEmissive", "1"}, {"r.PathTracing.Visualize.SamplesPerPixel", "3"}, {"r.PathTracing.Visualize.IndirectGuiding", "0"},
			{"r.PathTracing.MaxPathIntensity", "7"}, {"r.Nanite.MaxPixelsPerEdge", "1"}, {"r.Nanite.Tessellation", "1"}, {"r.RayTracing.Nanite.Mode", "1"},
			{"r.PathTracing.Visualize", "None"}, {"r.NGX.DLSSRR.Preset", "0"}, {"r.NGX.DLSS.DenoiserMode", "0"}, {"r.NGX.DLSS.Enable", "1"},
			{"r.ScreenPercentage", "100"}, {"r.Lumen.HardwareRayTracing", "1"}, {"r.RayTracing.NonBlockingPipelineCreation", "1"}, {FreshCvar, "0"}};
		for (auto& [n, v] : Init) V[n] = IConsoleVariable{v};
		M.Opt.Quality = "REALISTIC"; M.Opt.Up = "quality"; M.Opt.bRt = true; M.Opt.bPt = false;
		M.bRace = M.bScene = true; M.Car = &Car; M.Web = TSharedPtr<SWebBrowser>(std::make_shared<SWebBrowser>());
		for (const char* n : PtCvars) Base[n] = Cv(n); // wartości projektu, przed pierwszym Apply: bez PT mają zostać nietknięte
		FDriftQuality::Scene(true);
		M.ApplySettingsNow();
	}
	static std::string Cv(const char* n) { return IConsoleManager::Get().FindConsoleVariable(n)->v; }
	std::string NonBlocking() const { return Cv("r.RayTracing.NonBlockingPipelineCreation"); }
	bool Restored() const { bool ok = true; for (const char* n : PtCvars) if (Cv(n) != Base.at(n)) { std::printf("  cvar %s = %s, przed PT %s\n", n, Cv(n).c_str(), Base.at(n).c_str()); ok = false; } return ok; }
	/** Jedna odpowiadająca klatka gry po dt sekundach. */
	void Step(double dt = 0.25) { GNow += dt; GDelta = dt; M.TickRenderChange(); FTSTicker::GetCoreTicker().Tick(); }
	void Run(double seconds, double dt = 0.25) { for (int i = 0, n = (int)std::llround(seconds / dt); i < n; i++) Step(dt); }
	void Request(bool pt) { M.Opt.bPt = pt; M.Apply(); }
	/** Menu pauzy (ustawienia otwarte w trakcie jazdy). */
	void PauseMenu() { M.bPaused = true; M.bShown = true; Car.bPause = true; }
	/** Klatki rozgrzewki nowego trybu; czas stoi, więc nie wpływają na limity. */
	void WarmUp() { for (int i = 0; i < UDriftMenu::WarmFrames + UDriftMenu::SettleFrames && M.RenderChange && (M.RenderWarm < UDriftMenu::WarmFrames || M.RenderSettled < UDriftMenu::SettleFrames); i++) Step(0); }
	void CoverDone() { GCoverReady = true; Step(); if (!GPrecacheJobs && !GRemainingShaderJobs) WarmUp(); }
	void SceneDone() { WarmUp(); Step(); GSceneSubmitted = GSceneReady = true; Step(); }
	void Complete() { CoverDone(); SceneDone(); }
	bool Said(const char* what) const { for (auto& s : M.js) if (s.find(what) != std::string::npos) return true; return false; }
	bool Clean() const { return !M.RenderChange && !M.RenderCover && GViewport.covers == 0 && FSlateApplication::Get().renderer.bound == 0 && !M.PreviousNonBlocking && Cv(FreshCvar) == "0"; }
	bool Analog(const FKey& k, float v) { static FDriftKeys* Keys = nullptr; if (!Keys) Keys = new FDriftKeys(&M); FSlateApplication A; return Keys->HandleAnalogInputEvent(A, FAnalogInputEvent{k, v}); }
};

static void rt_off()
{
	World W; W.M.Opt.bRt = false; W.Request(true);
	CHECK(!W.M.RenderChange); CHECK(!FDriftQuality::PathTracing()); CHECK(!GViewport.EngineShowFlags.PathTracing);
	CHECK(World::Cv("r.Lumen.HardwareRayTracing") == "0"); CHECK(W.Restored());
}
static void rt_off_engine()
{
	World W; GRayTracingEnabled = false; W.Request(true);
	CHECK(!W.M.RenderChange); CHECK(!FDriftQuality::PathTracing()); CHECK(W.Restored());
}
static void rt_toggle_runtime()
{
	World W; W.PauseMenu(); W.Request(true); W.Complete();
	CHECK(FDriftQuality::PathTracing()); CHECK(GViewport.EngineShowFlags.PathTracing); CHECK(World::Cv("r.NGX.DLSS.DenoiserMode") == "1");
	W.M.Opt.bRt = false; W.M.Apply();
	CHECK(!!W.M.RenderChange); W.Complete();
	CHECK(!FDriftQuality::PathTracing()); CHECK(!GViewport.EngineShowFlags.PathTracing); CHECK(W.Restored()); CHECK(World::Cv("r.Lumen.HardwareRayTracing") == "0"); CHECK(W.NonBlocking() == "1"); CHECK(W.Clean());
	W.M.Opt.bRt = true; W.M.Apply(); CHECK(!!W.M.RenderChange); W.Complete(); CHECK(FDriftQuality::PathTracing()); CHECK(W.Clean());
}
static void cvars_roundtrip()
{
	World W; W.PauseMenu();
	for (int i = 0; i < 3; i++)
	{
		W.Request(true); W.Complete(); CHECK(World::Cv("r.Nanite.Tessellation") == "0"); CHECK(World::Cv("r.PathTracing.MaxBounces") == "2");
		W.Request(false); W.Complete(); CHECK(W.Restored()); CHECK(W.NonBlocking() == "1");
	}
	CHECK(GGameMode.ptChanges == 6); CHECK(W.Clean());
}
static void nonblocking_keeps_zero()
{
	World W; IConsoleManager::Get().vars["r.RayTracing.NonBlockingPipelineCreation"].v = "0"; W.PauseMenu();
	W.Request(true); W.Complete(); CHECK(W.NonBlocking() == "0");
}
static void nonblocking_during()
{
	World W; W.PauseMenu(); W.Request(true); CHECK(W.NonBlocking() == "1"); W.CoverDone(); CHECK(W.NonBlocking() == "0"); W.SceneDone(); CHECK(W.NonBlocking() == "1"); CHECK(W.Clean());
}

/** Rozgrzewka: po założeniu ustawień, przed klatką, na którą czeka plansza; kabina kończy się przed końcem rozgrzewki. */
static void warmup_order()
{
	World W; W.PauseMenu(); W.Request(true); CHECK(W.Car.warmUps == 0); const int applied = W.Car.applied; GCoverReady = true; W.Step(); CHECK(W.Car.applied == applied + 1); CHECK(W.Car.warmUps == 0);
	W.Step(0); CHECK(W.Car.bWarmUp); CHECK(W.Car.appliedAtStart == applied + 1); for (int i = 1; i < UDriftMenu::WarmCabin; i++) { CHECK(W.Car.bWarmUp); W.Step(0); } CHECK(!W.Car.bWarmUp); CHECK(GExpectCalls == 0);
	for (int i = UDriftMenu::WarmCabin; i < UDriftMenu::WarmFrames; i++) W.Step(0); CHECK(GExpectCalls == 0); CHECK(!!W.M.RenderCover); W.Step(0); CHECK(GExpectCalls == 1); CHECK(W.Car.expectAtEnd == 0);
	GSceneSubmitted = GSceneReady = true; W.Step(0); CHECK(W.Clean()); CHECK(W.Car.warmUps == 1);
	W.Request(false); GCoverReady = true; W.Complete(); CHECK(W.Car.warmUps == 2); CHECK(!W.Car.bWarmUp); CHECK(W.Clean());
}
static void warmup_compilation()
{
	World W; W.PauseMenu(); W.Request(true); GCoverReady = true; W.Step(); W.Step(0); W.Step(0); CHECK(W.M.RenderWarm == 2); GPrecacheJobs = 3; W.Run(5); CHECK(W.M.RenderWarm == 2); CHECK(W.Car.bWarmUp);
	GPrecacheJobs = 0; W.SceneDone(); CHECK(W.Clean()); CHECK(!W.Car.bWarmUp); CHECK(FDriftQuality::PathTracing());
}
static void warmup_abort()
{
	World W; W.PauseMenu(); W.Request(true); GCoverReady = true; W.Step(); W.Step(0); CHECK(W.Car.bWarmUp); GPrecacheJobs = 1; W.Run(121); CHECK(!W.Car.bWarmUp); CHECK(W.Clean()); CHECK(!FDriftQuality::PathTracing());
}

/** Po wyłączeniu PT cienie liczą się co klatkę od nowa, dopóki kształty drzew się doczytują; dopiero potem plansza czeka na klatkę sceny. */
static void shadows_wait()
{
	World W; W.PauseMenu(); W.Request(true); GCoverReady = true; W.Step(); for (int i = 0; i < UDriftMenu::WarmFrames; i++) { W.Step(0); CHECK(World::Cv(FreshCvar) == "0"); } W.SceneDone(); CHECK(W.Clean());
	const int asked = GExpectCalls; GShapes = 7; W.Request(false); GCoverReady = true; W.Step(); CHECK(World::Cv(FreshCvar) == "0"); for (int i = 0; i < UDriftMenu::WarmFrames; i++) { W.Step(0); CHECK(World::Cv(FreshCvar) == "1"); }
	W.Step(.1); W.Step(.1); CHECK(W.M.RenderSettled == 0); GShapes = 0; W.Step(0); W.Step(0); CHECK(W.M.RenderSettled == 2); GShapes = 1; W.Step(0); CHECK(W.M.RenderSettled == 0); CHECK(World::Cv(FreshCvar) == "1");
	GShapes = 0; for (int i = 0; i < UDriftMenu::SettleFrames; i++) { CHECK(World::Cv(FreshCvar) == "1"); W.Step(0); } CHECK(World::Cv(FreshCvar) == "0"); CHECK(GExpectCalls == asked); W.Step(0); CHECK(GExpectCalls == asked + 1); CHECK(!!W.M.RenderCover);
	GSceneSubmitted = GSceneReady = true; W.Step(0); CHECK(W.Clean()); CHECK(!FDriftQuality::PathTracing());
}
/** Kształty doczytują się bez końca: plansza znika mimo to i nic nie jest przerwane. */
static void shadows_limit()
{
	World W; W.PauseMenu(); W.Request(true); W.Complete(); CHECK(W.Clean()); GShapes = 9; W.Request(false); GCoverReady = true; W.Step(); for (int i = 0; i < UDriftMenu::WarmFrames; i++) W.Step(0);
	W.Run(UDriftMenu::ShapesLimit - .25); CHECK(World::Cv(FreshCvar) == "1"); W.Step(); CHECK(World::Cv(FreshCvar) == "0"); W.Step(0); GSceneSubmitted = GSceneReady = true; W.Step(0); CHECK(W.Clean()); CHECK(!W.Said("DA.pathTracingFallback(")); CHECK(!FDriftQuality::PathTracing());
}
/** Przerwane przełączanie i wyjazd z trasy pod planszą nie zostawiają cieni liczonych co klatkę. */
static void shadows_restored()
{
	World W; W.PauseMenu(); W.Request(true); W.Complete(); W.Request(false); GCoverReady = true; W.Step(); W.Step(0); CHECK(World::Cv(FreshCvar) == "1"); GPrecacheJobs = 1; W.Run(121); CHECK(W.Clean());
	GPrecacheJobs = 0; GCoverReady = GSceneSubmitted = GSceneReady = false; W.Request(true); W.Complete(); W.Request(false); GCoverReady = true; W.Step(); W.Step(0); CHECK(World::Cv(FreshCvar) == "1"); W.M.Travel(); CHECK(World::Cv(FreshCvar) == "0"); CHECK(!W.M.RenderChange);
}

/** Wspólne oczekiwania po przerwaniu przejścia. */
static void Aborted(World& W)
{
	CHECK(W.Clean()); CHECK(!FDriftQuality::PathTracing()); CHECK(!W.M.Opt.bPt); CHECK(!GViewport.EngineShowFlags.PathTracing);
	CHECK(W.Restored()); CHECK(W.NonBlocking() == "1"); CHECK(W.Said("DA.pathTracingFallback("));
}
static void Aborted_noJs(World& W)
{
	CHECK(W.Clean()); CHECK(!FDriftQuality::PathTracing()); CHECK(W.Restored()); CHECK(W.M.js.empty()); CHECK(!!W.M.PtFallbackUp); CHECK(W.M.PtFallbackUp && *W.M.PtFallbackUp == FString("native"));
}
static void cover_30()
{
	World W; W.Request(true); CHECK(W.Car.bPause); W.Run(29.75); CHECK(!!W.M.RenderChange); W.Step(); Aborted(W); CHECK(!W.Car.bPause);
}
static void scene_render_30()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.Step(); CHECK(GExpectCalls == 1);
	W.Run(29.5); CHECK(!!W.M.RenderChange); W.Run(0.75); Aborted(W); CHECK(W.Car.bPause); CHECK(W.Said("DA.pathTracingFallback(\"quality\",true)"));
}
static void scene_fence_30()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.Step(); GSceneSubmitted = true; W.Step();
	W.Run(29.75); CHECK(!!W.M.RenderChange); W.Step(); Aborted(W);
}
static void compile_120()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); GRemainingShaderJobs = 5; W.Step();
	W.Run(119.75); CHECK(!!W.M.RenderChange); W.Step(); Aborted(W);
}
static void precache_120()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); GPrecacheJobs = 1; W.Step();
	W.Run(119.75); CHECK(!!W.M.RenderChange); W.Step(); Aborted(W);
}
static void compile_progress()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone();
	for (int jobs = 6; jobs > 0; jobs--) { GRemainingShaderJobs = jobs; W.Run(100); CHECK(!!W.M.RenderChange); }
	GRemainingShaderJobs = 0; W.SceneDone(); CHECK(FDriftQuality::PathTracing()); CHECK(W.Clean()); CHECK(!W.Said("Fallback"));
}
static void compile_returns()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.Step(); CHECK(GExpectCalls == 1);
	GRemainingShaderJobs = 2; GSceneSubmitted = GSceneReady = true; W.Step(); CHECK(!!W.M.RenderChange);
	GRemainingShaderJobs = 0; W.Step(); CHECK(GExpectCalls == 2); CHECK(!!W.M.RenderChange); GSceneSubmitted = GSceneReady = true; W.Step(); CHECK(W.Clean()); CHECK(FDriftQuality::PathTracing());
}
static void minimized()
{
	World W; W.Request(true); W.Run(20); GViewport.Window->bMinimized = true; W.Run(100000, 100); CHECK(!!W.M.RenderChange);
	GViewport.Window->bMinimized = false; W.Step(500); CHECK(!!W.M.RenderChange); CHECK(std::fabs(W.M.RenderStalledFor - 20) < 1e-6);
	W.Run(9.75); CHECK(!!W.M.RenderChange); W.Step(); Aborted(W);
}
static void minimized_after_apply()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.Step(); W.Run(20); GViewport.Window->bMinimized = true; W.Run(100000, 100); CHECK(!!W.M.RenderChange);
	GViewport.Window->bMinimized = false; W.Step(500); CHECK(!!W.M.RenderChange); W.Run(5); CHECK(!!W.M.RenderChange); W.Run(5); Aborted(W);
}
static void long_frames()
{
	World W; W.Request(true); for (int i = 0; i < 119; i++) W.Step(60); CHECK(!!W.M.RenderChange); W.Step(60); Aborted(W);
}
static void auto_quality()
{
	World W; W.PauseMenu(); W.M.bPtAutoQuality = true; W.Request(true); W.Run(30.25); CHECK(W.M.Opt.Up == FString("native")); CHECK(World::Cv("r.ScreenPercentage") == "100");
	CHECK(W.Said("DA.pathTracingFallback(\"native\",true)"));
}
static void manual_quality()
{
	World W; W.PauseMenu(); W.M.Opt.Up = "perf"; W.Request(true); W.Run(30.25); CHECK(W.M.Opt.Up == FString("perf")); CHECK(World::Cv("r.ScreenPercentage") == "50");
}
static void driving_pause_released()
{
	World W; W.Request(true); CHECK(W.Car.bPause); W.Complete(); CHECK(!W.Car.bPause); CHECK(!W.M.bReleaseRenderPause); CHECK(W.Clean());
}
static void pause_menu_kept()
{
	World W; W.PauseMenu(); W.Request(true); W.Complete(); CHECK(W.Car.bPause); CHECK(W.M.bPaused); CHECK(W.M.bShown);
}
static void keys_swallowed()
{
	World W; W.Request(true);
	CHECK(W.M.Key(EKeys::Escape, false, false)); CHECK(W.M.Key(EKeys::Enter, false, false)); CHECK(W.M.Key(EKeys::Gamepad_Special_Right, false, false));
	CHECK(!W.M.bPaused); CHECK(W.M.js.empty()); CHECK(W.M.fullscreen == 0);
	W.Complete(); CHECK(W.M.Key(EKeys::Escape, false, false)); CHECK(W.M.bPaused); CHECK(W.Car.bPause); CHECK(W.Said("DA.pause()"));
}
static void pause_from_engine_during_cover()
{
	// utrata fokusu itp.: Pause() w trakcie przejścia nie może zostać zniesione po gotowości
	World W; W.Request(true); W.M.Pause(); CHECK(W.M.bPaused); W.Complete(); CHECK(W.Car.bPause);
}
static void resume_deferred()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Resume(); CHECK(W.Car.bPause); CHECK(W.M.bShown); W.Complete(); CHECK(!W.Car.bPause); CHECK(!W.M.bPaused); CHECK(!W.M.bShown);
}
static void restart_deferred()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.M.Resume(); CHECK(W.Car.again == 0); CHECK(W.Car.bPause);
	W.Complete(); CHECK(W.Car.again == 1); CHECK(!W.Car.bPause); CHECK(!W.M.bShown);
	W.PauseMenu(); W.Request(false); W.Complete(); CHECK(W.Car.again == 1); CHECK(W.Car.bPause);
}
static void resume_cancelled_by_abort()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Resume(); W.Run(30.25); CHECK(W.Car.bPause); CHECK(W.M.bPaused); CHECK(W.Said("DA.pathTracingFallback(\"quality\",true)"));
}
static void restart_survives_abort()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.Run(30.25); CHECK(W.Car.again == 1); CHECK(!W.Car.bPause); CHECK(W.Said("DA.pathTracingFallback(\"quality\",false)")); CHECK(W.Clean());
}
static void queued_settings()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.Request(false); W.M.Resume(); W.SceneDone();
	CHECK(!!W.M.RenderChange); CHECK(W.Car.bPause); W.Complete(); CHECK(!FDriftQuality::PathTracing()); CHECK(W.Restored()); CHECK(W.NonBlocking() == "1"); CHECK(!W.Car.bPause); CHECK(W.Clean());
}
static void queued_before_cover()
{
	World W; W.PauseMenu(); W.Request(true); W.Request(false); CHECK(!W.M.bRenderSettingsQueued); CHECK(GViewport.covers == 1); W.Complete(); CHECK(!FDriftQuality::PathTracing()); CHECK(W.Clean());
}
static void car_lost()
{
	World W; W.Request(true); W.CoverDone(); W.Car.bAlive = false; W.Step(); CHECK(W.Clean()); CHECK(W.NonBlocking() == "1"); CHECK(!FDriftQuality::PathTracing());
}
static void travel_cleans()
{
	World W; W.PauseMenu(); W.Request(true); W.CoverDone(); W.M.Restart(); W.M.Travel(); CHECK(W.Clean()); CHECK(W.NonBlocking() == "1");
	CHECK(W.M.AfterRender == UDriftMenu::EAfterRender::None); CHECK(!W.M.bReleaseRenderPause); CHECK(W.Car.again == 0);
}
static void analog_cover()
{
	World W; W.PauseMenu(); W.Analog(EKeys::Gamepad_RightX, .8f); CHECK(W.M.RightX > .7);
	W.Request(true); CHECK(W.M.RightX == 0); CHECK(W.Analog(EKeys::Gamepad_RightX, .9f)); CHECK(W.Analog(EKeys::Gamepad_LeftX, 1.f)); CHECK(W.M.RightX == 0); CHECK(W.M.js.empty()); CHECK(W.M.Held.IsZero());
	W.Complete(); CHECK(W.Analog(EKeys::Gamepad_RightX, .5f)); CHECK(std::fabs(W.M.RightX - .5) < 1e-6); W.Analog(EKeys::Gamepad_LeftX, 1.f); CHECK(W.Said("DA.action('right')"));
}
static void analog_driving()
{
	World W; CHECK(!W.Analog(EKeys::Gamepad_RightX, .8f)); CHECK(!W.Analog(EKeys::Gamepad_LeftX, .8f)); CHECK(W.M.RightX == 0);
	W.Request(true); CHECK(W.Analog(EKeys::Gamepad_LeftX, 0.f)); W.Complete(); CHECK(!W.Analog(EKeys::Gamepad_LeftX, .1f));
}
static void leave_long_frame()
{
	World W; W.M.Leave(false); CHECK(W.Car.bPause); W.Step(600); CHECK(W.M.bLeaving);
	CHECK(W.M.LeaveSaved(W.M.LeaveRequest, "{}")); CHECK(!W.M.bLeaving); CHECK(W.M.saves == 1);
}
static void leave_cef_timeout()
{
	World W; W.M.Leave(false); const FString Req = W.M.LeaveRequest; W.Run(2.25); CHECK(W.M.bLeaving); CHECK(W.Car.bPause); W.Step();
	CHECK(!W.M.bLeaving); CHECK(!W.Car.bPause); CHECK(W.Said("DA.leaveCancelled(")); CHECK(!W.M.LeaveSaved(Req, "{}")); CHECK(W.M.saves == 0); CHECK(FTSTicker::GetCoreTicker().q.empty()); CHECK(W.M.dialogs.empty());
}
static void leave_cef_timeout_long_frames()
{
	World W; W.M.Leave(false); for (int i = 0; i < 9; i++) W.Step(60); CHECK(W.M.bLeaving); W.Step(60); CHECK(!W.M.bLeaving);
}
static void exit_cef_timeout_no()
{
	World W; W.M.Leave(true); W.Run(2.5); CHECK(W.M.dialogs.size() == 1); CHECK(!GExitRequested); CHECK(!W.M.bLeaving); CHECK(!W.Car.bPause);
}
static void exit_cef_timeout_yes()
{
	World W; W.M.bDialogAnswer = true; W.M.Leave(true); W.Run(2.5); CHECK(W.M.dialogs.size() == 1); CHECK(GExitRequested);
}
static void leave_pause_menu_kept()
{
	World W; W.PauseMenu(); W.M.Leave(false); W.Run(2.5); CHECK(!W.M.bLeaving); CHECK(W.Car.bPause);
}
static void leave_during_cover_cancel()
{
	World W; W.Request(true); W.M.Leave(true); W.Run(2.5); CHECK(!W.M.bLeaving); CHECK(!!W.M.RenderChange); CHECK(W.Car.bPause);
	W.Complete(); CHECK(!W.Car.bPause); CHECK(W.Clean());
}
static void cover_finishes_while_leaving()
{
	World W; W.Request(true); W.M.Leave(true); W.Complete(); CHECK(W.Car.bPause); W.M.CancelLeave(W.M.LeaveRequest); CHECK(!W.Car.bPause);
}
static void leave_escalation_during_cover()
{
	World W; W.Request(true); W.M.Leave(false); W.M.Leave(true); CHECK(W.Car.bPause); CHECK(W.M.bExitAfterSave); W.Complete(); CHECK(W.Car.bPause); W.M.CancelLeave(W.M.LeaveRequest); CHECK(!W.Car.bPause);
}

// ── PT-12..15: utracone Js / martwy renderer, trwałość fallbacku, odroczone Resume i Restart ──
static const char* StalePt = R"({"credits":5,"records":{"akiyama:time":{"time":61.5}},"owned":["s13x"],"settings":{"pt":true,"up":"quality","upWas":"native","quality":"REALISTIC","rt":true}})";
static std::string SettingsOf(const FString& profile)
{
	TSharedPtr<FJsonObject> J; const TSharedPtr<FJsonObject>* S = nullptr; if (!FJsonSerializer::Deserialize(profile, J) || !J->TryGetObjectField("settings", S)) return "?";
	bool pt = true; FString up; (*S)->TryGetBoolField("pt", pt); (*S)->TryGetStringField("up", up); return std::string(pt ? "pt" : "off") + " " + up.s + ((*S)->HasField("upWas") ? " upWas" : "");
}
/** Ustawienia dokładnie tak, jak przysyła je strona. */
static FString Page(bool pt, const char* up, bool upWas = false)
{
	return FString::Printf("{\"quality\":\"REALISTIC\",\"rt\":true,\"pt\":%s,\"up\":\"%s\"%s}", pt ? "true" : "false", up, upWas ? ",\"upWas\":\"native\"" : "");
}
/** Włącza PT z automatycznym DLSS Jakość i doprowadza do przerwania przejścia. */
static void Fail(World& W) { W.PauseMenu(); W.M.Settings(Page(true, "quality", true)); W.Run(30.25); }
static void Boot(World& W) { W.M.js.clear(); W.M.Ready(); }

static void js_delivery_model()
{
	World W; W.M.Js("DA.a()"); CHECK(W.Said("DA.a()"));
	W.M.PageLoading(); W.M.js.clear(); W.M.Js("DA.b()"); CHECK(W.M.js.empty()); CHECK(W.M.Late.empty());
	W.M.bBooted = false; W.M.Js("DA.c()"); CHECK(W.M.Late.size() == 1);
	W.M.bReady = true; W.M.Web->bRendererAlive = false; W.M.Js("DA.d()"); CHECK(W.M.js.empty());
}
static void settings_auto_quality()
{
	World W; W.PauseMenu(); W.M.Settings(Page(true, "quality", true)); CHECK(W.M.bPtAutoQuality); W.Complete();
	W.M.Settings(Page(true, "quality")); CHECK(!W.M.bPtAutoQuality);
}
static void Lost(bool dead)
{
	World W; if (dead) W.M.Web->bRendererAlive = false; else { W.M.PageLoading(); }
	W.M.js.clear(); Fail(W); Aborted_noJs(W);
}
static void fallback_not_ready() { Lost(false); }
static void fallback_dead_renderer() { Lost(true); }
static void stale_save()
{
	World W; W.M.PageLoading(); Fail(W); CHECK(!!W.M.PtFallbackUp);
	for (int i = 0; i < 3; i++) { CHECK(W.M.Save(StalePt)); CHECK(SettingsOf(W.M.Disk) == "off native"); CHECK(!!W.M.PtFallbackUp); }
	CHECK(W.M.Disk.Contains("61.5")); CHECK(W.M.Disk.Contains("\"credits\":5"));
}
static void stale_settings()
{
	World W; W.M.PageLoading(); Fail(W);
	W.M.Settings(Page(true, "quality", true)); CHECK(!W.M.RenderChange); CHECK(!W.M.Opt.bPt); CHECK(W.M.Opt.Up == FString("native")); CHECK(!FDriftQuality::PathTracing()); CHECK(World::Cv("r.ScreenPercentage") == "100");
}
static void confirmed_save_releases()
{
	World W; W.M.PageLoading(); Fail(W);
	CHECK(W.M.Save(R"({"credits":5,"settings":{"pt":false,"up":"perf"}})")); CHECK(!!W.M.PtFallbackUp); CHECK(SettingsOf(W.M.Disk) == "off native");
	CHECK(W.M.Save(R"({"credits":5,"settings":{"pt":false,"up":"native","upWas":"native"}})")); CHECK(!!W.M.PtFallbackUp);
	CHECK(W.M.Save(R"({"credits":5,"settings":{"pt":false,"up":"native"}})")); CHECK(!W.M.PtFallbackUp);
	// po potwierdzeniu gracz znów może świadomie włączyć PT, a zapis go nie poprawia
	CHECK(W.M.Save(StalePt)); CHECK(SettingsOf(W.M.Disk) == "pt quality upWas");
	W.M.Settings(Page(true, "quality")); CHECK(!!W.M.RenderChange);
}
static void failed_save_keeps()
{
	World W; W.M.PageLoading(); Fail(W); W.M.Disk = StalePt; W.M.bSaveOk = false;
	CHECK(!W.M.Save("{\"x\":1}")); CHECK(!W.M.Save("nie json")); CHECK(!!W.M.PtFallbackUp);
	CHECK(!W.M.Save(StalePt)); CHECK(!!W.M.PtFallbackUp); CHECK(SettingsOf(W.M.Disk) == "pt quality upWas"); // stara treść nie zwalnia blokady
	W.M.bSaveOk = true; CHECK(W.M.Save(StalePt)); CHECK(!!W.M.PtFallbackUp); CHECK(SettingsOf(W.M.Disk) == "off native");
}
/** Nieudany zapis nie może zablokować wyboru DLSS do końca sesji. */
static void failed_save_frees_settings()
{
	World W; Fail(W); W.M.Disk = StalePt; W.M.bSaveOk = false; CHECK(!W.M.Save(R"({"credits":5,"settings":{"pt":false,"up":"native"}})")); CHECK(!W.M.PtFallbackUp); CHECK(SettingsOf(W.M.Disk) == "pt quality upWas");
	W.M.Settings(Page(false, "perf")); CHECK(W.M.Opt.Up == FString("perf")); CHECK(W.Cv("r.ScreenPercentage").rfind("50", 0) == 0);
}
static void leave_saved_stale()
{
	World W; W.M.PageLoading(); Fail(W); W.M.bReady = true; W.M.Leave(false); CHECK(W.M.LeaveSaved(W.M.LeaveRequest, StalePt)); CHECK(SettingsOf(W.M.Disk) == "off native"); CHECK(!!W.M.PtFallbackUp);
}
static void ready_replays_fallback()
{
	World W; W.M.PageLoading(); W.M.Disk = StalePt; Fail(W);
	Boot(W); CHECK(W.Said("DA.boot(")); CHECK(W.Said("ptFallbackUp:\"native\"")); CHECK(W.Said("\"pt\":false")); CHECK(!W.Said("\"pt\":true")); CHECK(!W.Said("upWas"));
	CHECK(SettingsOf(W.M.Disk) == "pt quality upWas"); // Ready sam nie zapisuje
	W.M.PageLoading(); Boot(W); CHECK(W.Said("ptFallbackUp:\"native\"")); // kolejne przeładowanie przed zapisem
	CHECK(W.M.Save(R"({"credits":5,"settings":{"pt":false,"up":"native"}})")); W.M.PageLoading(); Boot(W); CHECK(W.Said("ptFallbackUp:null"));
}
static void ready_without_fallback()
{
	World W; W.M.Disk = StalePt; W.M.PageLoading(); Boot(W); CHECK(W.Said("ptFallbackUp:null")); CHECK(W.Said("\"pt\":true"));
}

static void Act(World& W, bool restart) { if (restart) W.M.Restart(); else W.M.Resume(); }
/** Gotowość w trakcie wychodzenia: akcja czeka, niczego nie rusza. */
static void ReadyWhileLeaving(World& W, bool restart, bool exit = false)
{
	W.PauseMenu(); W.Request(true); Act(W, restart); W.M.Leave(exit); W.Complete();
	CHECK(W.Clean()); CHECK(W.Car.bPause); CHECK(W.Car.again == 0); CHECK(W.M.AfterRender != UDriftMenu::EAfterRender::None);
}
static void Applied(World& W, bool restart)
{
	CHECK(!W.Car.bPause); CHECK(!W.M.bPaused); CHECK(!W.M.bShown); CHECK(W.Car.again == (restart ? 1 : 0)); CHECK(W.M.AfterRender == UDriftMenu::EAfterRender::None); CHECK(!W.M.bReleaseRenderPause);
}
static void Cancelled(bool restart) { World W; ReadyWhileLeaving(W, restart); const FString req = W.M.LeaveRequest; W.M.CancelLeave(req); Applied(W, restart); W.M.CancelLeave(req); CHECK(W.Car.again == (restart ? 1 : 0)); }
static void deferred_resume_cancel() { Cancelled(false); }
static void deferred_restart_cancel() { Cancelled(true); }
static void deferred_resume_timeout() { World W; ReadyWhileLeaving(W, false); W.Run(2.5); CHECK(!W.M.bLeaving); Applied(W, false); }
static void deferred_restart_timeout() { World W; ReadyWhileLeaving(W, true, true); W.Run(2.5); CHECK(!GExitRequested); Applied(W, true); }
static void deferred_resume_save_refused() { World W; ReadyWhileLeaving(W, false, true); W.M.bSaveOk = false; CHECK(!W.M.LeaveSaved(W.M.LeaveRequest, StalePt)); Applied(W, false); }
static void deferred_restart_save_refused() { World W; ReadyWhileLeaving(W, true); W.M.bSaveOk = false; CHECK(!W.M.LeaveSaved(W.M.LeaveRequest, StalePt)); Applied(W, true); }
static void Escalated(bool restart)
{
	World W; ReadyWhileLeaving(W, restart); const FString first = W.M.LeaveRequest; W.M.Leave(true); CHECK(W.Car.bPause); CHECK(W.Car.again == 0); CHECK(W.M.bExitAfterSave);
	W.M.CancelLeave(first); CHECK(W.Car.bPause); CHECK(W.Car.again == 0); W.M.CancelLeave(W.M.LeaveRequest); Applied(W, restart);
}
static void deferred_resume_escalation() { Escalated(false); }
static void deferred_restart_escalation() { Escalated(true); }
static void Left(bool restart, bool exit)
{
	World W; ReadyWhileLeaving(W, restart, exit); CHECK(W.M.LeaveSaved(W.M.LeaveRequest, StalePt)); CHECK(W.M.AfterRender == UDriftMenu::EAfterRender::None); CHECK(!W.M.bReleaseRenderPause);
	CHECK(W.Car.again == 0); CHECK(W.Car.bPause); CHECK(GExitRequested == exit); if (!exit) { CHECK(!W.M.bRace); W.M.Travel(); CHECK(W.Car.again == 0); }
}
static void deferred_resume_leave_done() { Left(false, false); }
static void deferred_restart_leave_done() { Left(true, false); }
static void deferred_restart_exit_done() { Left(true, true); }
static void Reloaded(bool restart)
{
	World W; ReadyWhileLeaving(W, restart); W.M.PageLoading(); Boot(W);
	CHECK(W.M.AfterRender == UDriftMenu::EAfterRender::None); CHECK(!W.M.bLeaving); CHECK(W.Car.again == 0); CHECK(W.Car.bPause); CHECK(!W.M.bRace); CHECK(W.M.bShown);
}
static void deferred_resume_reload() { Reloaded(false); }
static void deferred_restart_reload() { Reloaded(true); }
static void reload_during_cover()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.M.PageLoading(); Boot(W); W.Complete(); CHECK(W.Car.again == 0); CHECK(W.Car.bPause); CHECK(W.Clean()); CHECK(W.NonBlocking() == "1");
}
static void actions_while_leaving_without_render()
{
	World W; W.PauseMenu(); W.M.Leave(false); W.M.Resume(); CHECK(W.Car.bPause); W.M.Restart(); W.M.Resume(); CHECK(W.Car.again == 0); W.M.CancelLeave(W.M.LeaveRequest); Applied(W, true);
}
static void cancel_before_ready()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.M.Leave(false); W.M.CancelLeave(W.M.LeaveRequest); CHECK(W.Car.again == 0); CHECK(W.Car.bPause); W.Complete(); Applied(W, true);
}
static void restart_notice()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.Run(30.25); CHECK(W.Car.said.size() == 1); CHECK(W.Car.said.size() && W.Car.said[0].rfind("toast:", 0) == 0); CHECK(W.Said("DA.ptFallbackNotice=false"));
	W.M.Restart(); CHECK(W.Car.said.size() == 1);
}
static void restart_notice_page_gone()
{
	World W; W.M.PageLoading(); W.M.js.clear(); W.PauseMenu(); W.Request(true); W.M.Restart(); W.Run(30.25); CHECK(W.Car.said.size() == 1); CHECK(W.M.js.empty()); CHECK(W.Car.again == 1);
}
static void restart_notice_after_cancel()
{
	World W; W.PauseMenu(); W.Request(true); W.M.Restart(); W.Run(29); W.M.Leave(false); W.Run(1.25); CHECK(!W.M.RenderChange); CHECK(W.M.bLeaving); CHECK(W.Car.said.empty()); CHECK(W.Car.again == 0);
	W.Run(2.5); CHECK(!W.M.bLeaving); CHECK(W.Car.again == 1); CHECK(W.Car.said.size() == 1);
}
static void abort_resume_while_leaving()
{
	World W; W.PauseMenu(); W.Request(true); W.Run(29); W.M.Leave(false); W.M.Resume(); W.Run(1.25); CHECK(!W.M.RenderChange); CHECK(W.M.bLeaving); CHECK(!FDriftQuality::PathTracing()); CHECK(W.Car.bPause);
	W.Run(2.5); CHECK(W.Car.again == 0); CHECK(W.Clean());
}

#define C(n) {#n, n}
int main(int argc, char** argv)
{
	const std::pair<const char*, void (*)()> All[] = {
		C(rt_off), C(rt_off_engine), C(rt_toggle_runtime), C(cvars_roundtrip), C(nonblocking_keeps_zero), C(nonblocking_during), C(warmup_order), C(warmup_compilation), C(warmup_abort),
		C(shadows_wait), C(shadows_limit), C(shadows_restored),
		C(cover_30), C(scene_render_30), C(scene_fence_30), C(compile_120), C(precache_120), C(compile_progress), C(compile_returns),
		C(minimized), C(minimized_after_apply), C(long_frames), C(auto_quality), C(manual_quality),
		C(driving_pause_released), C(pause_menu_kept), C(keys_swallowed), C(pause_from_engine_during_cover), C(resume_deferred), C(restart_deferred),
		C(resume_cancelled_by_abort), C(restart_survives_abort), C(queued_settings), C(queued_before_cover), C(car_lost), C(travel_cleans),
		C(analog_cover), C(analog_driving),
		C(leave_long_frame), C(leave_cef_timeout), C(leave_cef_timeout_long_frames), C(exit_cef_timeout_no), C(exit_cef_timeout_yes),
		C(leave_pause_menu_kept), C(leave_during_cover_cancel), C(cover_finishes_while_leaving), C(leave_escalation_during_cover),
		C(js_delivery_model), C(settings_auto_quality), C(fallback_not_ready), C(fallback_dead_renderer), C(stale_save), C(stale_settings), C(confirmed_save_releases), C(failed_save_keeps), C(failed_save_frees_settings), C(leave_saved_stale), C(ready_replays_fallback), C(ready_without_fallback), C(deferred_resume_cancel), C(deferred_restart_cancel), C(deferred_resume_timeout), C(deferred_restart_timeout), C(deferred_resume_save_refused), C(deferred_restart_save_refused), C(deferred_resume_escalation), C(deferred_restart_escalation), C(deferred_resume_leave_done), C(deferred_restart_leave_done), C(deferred_restart_exit_done), C(deferred_resume_reload), C(deferred_restart_reload), C(reload_during_cover), C(actions_while_leaving_without_render), C(cancel_before_ready), C(restart_notice), C(restart_notice_page_gone), C(restart_notice_after_cancel), C(abort_resume_while_leaving)};
	if (argc < 2) return 2;
	if (!std::strcmp(argv[1], "--list")) { for (auto& c : All) std::printf("%s\n", c.first); return 0; }
	for (auto& c : All) if (!std::strcmp(argv[1], c.first)) { c.second(); return GFail ? 1 : 0; }
	return 2;
}
