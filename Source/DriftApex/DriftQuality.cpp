#include "DriftQuality.h"
#include "DriftGameMode.h"
#include "Engine/World.h"
#include "DriftDraw.h"
#include "Misc/FileHelper.h"
#include "DriftApex.h"
#include "DriftModel.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "DriftFrames.h"
#include "StreamlineLibraryDLSSG.h"
#include "RenderUtils.h"

namespace
{
	constexpr float Same = -999; // zostaje wartość z plików projektu
	constexpr float PathTracingBalancedScale = 55.f;
	struct FRow { const TCHAR* Name; float V[5]; };
	/** Kolumny: LOW, MEDIUM, HIGH, ULTRA, REALISTIC. */
	const FRow Rows[] = {
		{TEXT("r.Nanite.MaxPixelsPerEdge"), {3.f, 1.6f, 1.25f, Same, Same}},
		{TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), {1.f, .3f, -.3f, Same, -1.f}},
		{TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), {1.5f, .8f, .3f, Same, Same}},
		{TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"), {2, 4, 6, 12, 16}}, // więcej promieni: cień spod drzew na lakierze nie jest ziarnisty
		{TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"), {Same, Same, Same, Same, 8}},
		// LOW jest dla słabych kart: światło odbite z samego nieba, a odbicia tylko z tego, co widać na ekranie
		{TEXT("r.Lumen.DiffuseIndirect.Allow"), {0, Same, Same, Same, Same}},
		{TEXT("r.Lumen.Reflections.Allow"), {0, Same, Same, Same, Same}},
		{TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), {32, 32, 24, Same, Same}},
		{TEXT("r.Lumen.ScreenProbeGather.TracingOctahedronResolution"), {6, 6, 8, Same, Same}},
		{TEXT("r.Lumen.Reflections.DownsampleFactor"), {2, 2, Same, Same, Same}},
		{TEXT("r.MegaLights.NumSamplesPerPixel"), {2, 2, Same, Same, Same}},
		{TEXT("r.MaxAnisotropy"), {4, 8, Same, Same, Same}},
		{TEXT("r.Streaming.MipBias"), {1, Same, Same, Same, Same}}, // skany nawierzchni mają do 8K; na LOW wystarcza połowa, a słabsze karty mają mniej pamięci
		{TEXT("r.ViewDistanceScale"), {.55f, .75f, .9f, Same, 1.25f}},
		{TEXT("r.SeparateTranslucencyScreenPercentage"), {33, 50, 50, Same, 75}},
		{TEXT("r.VolumetricFog.GridPixelSize"), {16, 12, Same, Same, Same}},
	};
	const float Grass[5] = {.45f, .7f, .9f, 1.f, 1.f};
	TMap<FString, float> Base; int32 Now = 3; bool bTrackScene = false, bPt = false; FDriftSettings Last; bool bLast = false;
	void Set(const TCHAR* N, float V)
	{
		IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); if (!C) return; if (!Base.Contains(N)) Base.Add(N, C->GetFloat());
		if (V == Same) V = Base[N]; if (C->GetFloat() != V) C->SetWithCurrentPriority(V);
	}
	void Text(const TCHAR* N, const TCHAR* V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) if (C->GetString() != V) C->SetWithCurrentPriority(V); }
}
int32 FDriftQuality::Level(const FString& Name)
{
	static const TCHAR* N[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("ULTRA"), TEXT("REALISTIC")};
	for (int32 I = 0; I < 5; I++) if (Name == N[I]) return I; return 3;
}
bool FDriftQuality::PathTracing() { return bPt; }
bool FDriftQuality::SupportsPathTracing()
{
	const IConsoleVariable* Enabled = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PathTracing"));
	return GRHISupportsRayTracing &&
		GRHISupportsRayTracingShaders && Enabled && Enabled->GetBool();
}
bool FDriftQuality::WantsPathTracing(const FDriftSettings& Settings)
{
	return Settings.bRt && Settings.bPt && Level(Settings.Quality) == 4 &&
		SupportsPathTracing() && IsRayTracingEnabled();
}
float FDriftQuality::Plants() { return Grass[Now]; }
bool FDriftQuality::LeafRays() { return !bPt && Now > 0 && (!bLast || Last.bRt) && GRHISupportsRayTracing; }
bool FDriftQuality::FrameGen() { const IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.InitializePlugin")); return C && C->GetBool() && !FParse::Param(FCommandLine::Get(), TEXT("slno")); }
int32 FDriftQuality::Shown() { if (!FrameGen()) return 1; float Hz = 0; int32 N = 1; UStreamlineLibraryDLSSG::GetDLSSGFrameTiming(Hz, N); return FMath::Clamp(N, 1, 6); }
void FDriftQuality::Above(bool bTop, bool bForce, bool bCab)
{
	if (!bForce && bTop == bHigh && bCab == bIn) return;
	bHigh = bTop;
	bIn = bCab;
	if (PathTracing() && Last.Up == TEXT("balanced"))
	{
		const float Reduction = (bCity && bTop) || bCab ? 6.f : bCrowd ? 3.f : 0.f;
		Set(TEXT("r.ScreenPercentage"), PathTracingBalancedScale - Reduction);
	}
}
/** W trybie Zrównoważonym z path tracingiem przełączenie kamery może zmienić rozdzielczość. Zachowujemy utworzone instancje DLSS przez cały wyścig. */
void FDriftQuality::Keep(bool bRace) { Set(TEXT("r.NGX.FramesUntilFeatureDestruction"), bRace ? 900000 : 3); /* większą liczbę silnik zapisuje jako 1e+07 i odczytuje jako 1 */ }
void FDriftQuality::Crowd(bool bMany) { if (bCrowd == bMany) return; bCrowd = bMany; Above(bHigh, true, bIn); }
void FDriftQuality::Glow(bool bNight) { bCity = bNight; Above(bHigh, true, bIn); Set(TEXT("r.PathTracing.EnableEmissive"), bPt && !bNight ? 0 : Same); }
void FDriftQuality::Scene(bool bTrack)
{
	bTrackScene = bTrack;
	bCity = bCrowd = bHigh = bIn = false;
	// bez menu (próby z wiersza poleceń) ustawienia podaje się parametrami
	const TCHAR* Cmd = FCommandLine::Get(); FString Q, U; const bool bQ = FParse::Value(Cmd, TEXT("DriftQuality="), Q), bU = FParse::Value(Cmd, TEXT("DriftUp="), U);
	if (!bLast && (bQ || bU)) { FDriftSettings S; S.Quality = bQ ? Q : TEXT("ULTRA"); S.Up = bU ? U : TEXT("native"); S.bPt = FParse::Param(Cmd, TEXT("DriftPt")); FParse::Value(Cmd, TEXT("DriftFg="), S.Fg); Apply(S); return; }
	if (bLast) Apply(Last);
}
void FDriftQuality::Apply(const FDriftSettings& S, UWorld* World)
{
	const bool bWasPt = bPt;
	Last = S;
	bLast = true;
	Now = Level(S.Quality);
	bPt = bTrackScene && WantsPathTracing(S);
	for (const FRow& R : Rows) Set(R.Name, R.V[Now]);
	const bool bDlss = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable")) != nullptr;
	// Wtyczka DLSS wybiera tryb według skali. Jakość używa skali MaxQuality również z path tracingiem.
	const float Scale = S.Up == TEXT("quality") ? 66.7f : S.Up == TEXT("balanced") ? (bPt ? PathTracingBalancedScale : 58.f) : S.Up == TEXT("perf") ? 50.f : S.Up == TEXT("ultra") ? 33.3f : 100.f;
	if (bDlss) Set(TEXT("r.NGX.DLSS.Enable"), 1); Set(TEXT("r.ScreenPercentage"), Scale); Above(bHigh, true, bIn); Set(TEXT("r.Lumen.HardwareRayTracing"), S.bRt ? 1 : 0);
	// śledzenie ścieżek: tryb silnika liczący każdą klatkę od nowa (bez zbierania próbek), więc działa w ruchu
	Set(TEXT("r.PathTracing.MaxBounces"), bPt ? 2 : Same);
	Set(TEXT("r.PathTracing.LightGridResolution"), bPt ? 128 : Same);
	Set(TEXT("r.PathTracing.ShaderExecutionReordering"), bPt ? 0 : Same);
	Set(TEXT("r.PathTracing.EnableEmissive"), bPt && !bCity ? 0 : Same);
	Set(TEXT("r.PathTracing.Visualize.SamplesPerPixel"), bPt ? 1 : Same);
	Set(TEXT("r.PathTracing.Visualize.IndirectGuiding"), bPt ? 1 : Same);
	Set(TEXT("r.PathTracing.MaxPathIntensity"), bPt ? 12 : Same);
	if (bPt) Set(TEXT("r.Nanite.MaxPixelsPerEdge"), 4);
	Set(TEXT("r.Nanite.Tessellation"), bPt ? 0 : Same); // Raster daje tylko wektory ruchu.
	Set(TEXT("r.RayTracing.Nanite.Mode"), bPt ? 0 : Same); // Pełna geometria zawieszała kartę na drzewach.
	Set(TEXT("r.RayTracing.Geometry.InstancedStaticMeshes.CullAngle"), bPt ? 1 : Same); // Przy domyślnych 2 st. ludzie znikali w promieniach od ok. 100 m, a wróble od 26 m. Koszt: 0,1 ms karty.
	Set(TEXT("r.RayTracing.ResidentGeometryMemoryPoolSizeInMB"), bPt ? 900 : Same); // Drzewa *_pt nie mieszczą się w domyślnych 400 MB, a z tego, co się nie zmieści, zostaje sam pień.
	Text(TEXT("r.PathTracing.Visualize"), bPt ? TEXT("PrimaryRays") : TEXT("None"));
	if (bDlss)
	{
		Set(TEXT("r.NGX.DLSSRR.Preset"), bPt ? 5 : Same); // Model E zachowuje szczegóły koron.
		Set(TEXT("r.NGX.DLSS.DenoiserMode"), bPt ? 1 : 0);
	}
	if (bTrackScene && World)
	{
		if (ADriftGameMode* Game = World->GetAuthGameMode<ADriftGameMode>())
			Game->UpdateTrackRenderMode(bWasPt != bPt);
	}
	UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport : nullptr;
	if (Viewport) Viewport->EngineShowFlags.SetPathTracing(bPt);
	// generowanie klatek: moduł NVIDII wczytuje się razem z grą tylko wtedy, gdy ktoś go używa, bo nawet bezczynny kosztuje ok. 1–3 ms
	if (FrameGen()) { DriftFrames::Start(); DriftFrames::Generate(S.Fg); Set(TEXT("r.VSync"), S.Fg > 0 && DriftFrames::Synced() ? 1 : 0); /* bez synchronizacji 106 klatek na ekranie 165 Hz świeci na przemian 6 i 12 ms, a to widać jako szarpanie */ }
	{ const FString F = DriftFrameGenFile(); FString Q, H; if (!FParse::Value(FCommandLine::Get(), TEXT("DriftQuality="), Q) && (FFileHelper::LoadFileToString(H, *F) ? H.StartsWith(TEXT("1")) : false) != (S.Fg > 0)) FFileHelper::SaveStringToFile(S.Fg > 0 ? TEXT("1") : TEXT("0"), *F); }
	const IConsoleVariable* Resolution = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
	const IConsoleVariable* Denoiser = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.DenoiserMode"));
	UE_LOG(LogDrift, Display, TEXT("Obraz: %s, śledzenie ścieżek %d, showflag %d, RR %d, skala %.1f%%, generowanie klatek %d (gotowe %d)"),
		*S.Quality, bPt, Viewport && Viewport->EngineShowFlags.PathTracing,
		Denoiser ? Denoiser->GetInt() : 0, Resolution ? Resolution->GetFloat() : Scale, S.Fg, FrameGen());
}
