// Generowanie klatek DLSS: świat i liczniki idą do NVIDII osobno. Wtyczka sama tego tutaj nie zrobi, bo materiał końcowy gry oddaje obraz bez krycia:
// cały ekran wyglądał wtedy jak jeden wielki licznik, więc w dodatkowych klatkach cyfry się mieszały, a krawędzie falowały.
#include "DriftFrames.h"
#include "DriftApex.h"
#include "DriftDraw.h"
#include "DriftQuality.h"
#include "ClearQuad.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/SlateRenderer.h"
#include "SceneInterface.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Slate/SlateViewportProvider.h"
#include "StreamlineAPI.h"
#include "StreamlineDLSSG.h"
#include "StreamlineRHI.h"
#include "Widgets/SWindow.h"
#include "sl_dlss_g.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "RHIResources.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include "Windows/HideWindowsPlatformTypes.h"
static TAutoConsoleVariable<int32> CVarFgUi(TEXT("drift.FgUi"), 1, TEXT("Generowanie klatek osobno dla liczników i świata: 1 tak, 2 z licznikami przewidywanymi na tle świata, 0 nie"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarFgSync(TEXT("drift.FgSync"), 1, TEXT("Synchronizacja z ekranem przy generowaniu klatek: 1 tak, 0 nie"), ECVF_Default);
static TAutoConsoleVariable<int32> CVarFgPeek(TEXT("drift.FgPeek"), 0, TEXT("Próba: przy tym obrazie zapisuje krycie liczników do Bench/krycie.png"), ECVF_RenderThreadSafe);
BEGIN_SHADER_PARAMETER_STRUCT(FDriftTag, )
	RDG_TEXTURE_ACCESS(T, ERHIAccess::CopySrc)
END_SHADER_PARAMETER_STRUCT()
/** Podaje NVIDII jeden obraz pomocniczy dla bieżącej klatki. */
static void Give(FRDGBuilder& G, FRDGTextureRef T, uint32 View, sl::BufferType Kind)
{
	FDriftTag* P = G.AllocParameters<FDriftTag>(); P->T = T; G.AddPass(RDG_EVENT_NAME("Obraz %u dla generowania klatek", Kind), P, ERDGPassFlags::Copy | ERDGPassFlags::NeverCull, [P, View, Kind](FRHICommandListImmediate& C)
	{
		P->T->MarkResourceAsUsed(); C.EnqueueLambda([R = FRHIStreamlineResource::FromRDGTextureAccess(P->T, Kind), View, N = GFrameCounterRenderThread](FRHICommandListImmediate& L) { if (FStreamlineRHI* S = GetPlatformStreamlineRHI()) if (sl::FrameToken* F = S->GetFrameToken(N)) S->TagTexture(L, View, *F, R); });
	});
}
static FVector4f LensNow(0, 0, 0, 0); static uint32 ViewKey = 0; static uint64 ViewFrame = 0;
class FDriftFramesPass : public FSceneViewExtensionBase
{
public:
	FDriftFramesPass(const FAutoRegister& R) : FSceneViewExtensionBase(R) {}
	virtual void SetupViewFamily(FSceneViewFamily&) override {} virtual void SetupView(FSceneViewFamily&, FSceneView&) override {} virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
	virtual void PostRenderViewFamily_RenderThread(FRDGBuilder& G, FSceneViewFamily& F) override
	{
		static const IConsoleVariable* On = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable")), *Keep = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.RetainResourcesWhenOff"));
		const FSceneView* V = F.Views.Num() ? F.Views[0] : nullptr; if (!CVarFgUi.GetValueOnRenderThread() || !On || On->GetInt() <= 0 || !V || V->bIsSceneCapture || !V->State || !F.RenderTarget || !IsStreamlineDLSSGSupported()) return;
		FRDGTextureRef Screen = F.RenderTarget->GetRenderTargetTexture(G); if (!Screen) return; ViewKey = V->State->GetViewKey(); ViewFrame = GFrameCounterRenderThread;
		// świat bez liczników: dokładna kopia ekranu, zanim Slate cokolwiek na nim narysuje
		FRDGTextureDesc D = Screen->Desc; D.Flags = TexCreate_ShaderResource | TexCreate_UAV; FRDGTextureRef World = G.CreateTexture(D, TEXT("Drift.Swiat")); AddCopyTexturePass(G, Screen, World); Give(G, World, ViewKey, sl::kBufferTypeHUDLessColor);
		// krycie od zera, żeby po narysowaniu liczników było widać, gdzie są
		FRenderTargetParameters* P = G.AllocParameters<FRenderTargetParameters>(); P->RenderTargets[0] = FRenderTargetBinding(Screen, ERenderTargetLoadAction::ELoad); G.AddPass(RDG_EVENT_NAME("Krycie od zera"), P, ERDGPassFlags::Raster, [S = Screen->Desc.Extent](FRHICommandList& C) { C.SetViewport(0, 0, 0, S.X, S.Y, 1); DrawClearQuadAlpha(C, 0); }); if (LensNow.X > .01f) DriftLens(G, World, Screen, LensNow, F.Time.GetRealTimeSeconds());
		// te same ustawienia, które przed chwilą zapisała wtyczka, i dodatkowo osobne liczenie liczników; działają od najbliższego pokazania obrazu
		sl::DLSSGOptions O; O.mode = FApp::HasFocus() && Screen->Desc.Extent.GetMin() >= 540 ? On->GetInt() == 3 ? sl::DLSSGMode::eDynamic : sl::DLSSGMode::eOn : sl::DLSSGMode::eOff; /* tryb zmienny sam dobiera liczbę dodatkowych klatek do odświeżania ekranu, na którym stoi okno */ O.numFramesToGenerate = GetStreamlineDLSSGNumFramesToGenerate(); O.enableUserInterfaceRecomposition = CVarFgUi.GetValueOnRenderThread() == 2 ? sl::Boolean::eFalse : sl::Boolean::eTrue; if (Keep && Keep->GetInt()) O.flags = sl::DLSSGFlags::eRetainResourcesWhenOff;
		G.AddPass(RDG_EVENT_NAME("Liczniki osobno od świata"), ERDGPassFlags::NeverCull, [O, Id = ViewKey](FRHICommandListImmediate& C)
		{
			C.EnqueueLambda([O, Id](FRHICommandListImmediate&) { if (FStreamlineRHI* R = GetPlatformStreamlineRHI()) R->SetPrePresentCommand([O, Id] { CALL_SL_FEATURE_FN(sl::kFeatureDLSS_G, slDLSSGSetOptions, sl::ViewportHandle(Id), O); }); });
		});
	}
};
/** Liczniki są już na ekranie: podaje samo ich krycie. */
static void Shown(SWindow&, ISlateViewportProvider& W)
{
	if (!ViewKey || ViewFrame != GFrameCounterRenderThread) return; FRHITexture* B = W.GetBackBufferResource(); if (!B) return; static int32 N = 0; const int32 Peek = CVarFgPeek.GetValueOnRenderThread(); const bool bPeek = Peek && N++ == Peek;
	FRHICommandListImmediate& C = FRHICommandListExecutor::GetImmediateCommandList(); TRefCountPtr<IPooledRenderTarget> T; { FRDGBuilder G(C); FRDGTextureRef A = DriftUi(G, B, bPeek); if (bPeek) G.QueueTextureExtraction(A, &T); else Give(G, A, ViewKey, sl::kBufferTypeUIAlpha); G.Execute(); } if (!bPeek) return;
	TArray<FColor> Q; const FIntRect R(0, 0, B->GetSizeX(), B->GetSizeY()); C.ReadSurfaceData(T->GetRHI(), R, Q, FReadSurfaceDataFlags()); int32 H[5] = {}; for (FColor& P : Q) { const uint8 V = P.R; P.A = 255; H[V == 0 ? 0 : V < 100 ? 1 : V < 200 ? 2 : V < 255 ? 3 : 4]++; }
	UE_LOG(LogDrift, Display, TEXT("Krycie: format %s, 0: %d, do 100: %d, do 200: %d, do 254: %d, 255: %d"), GetPixelFormatString(B->GetFormat()), H[0], H[1], H[2], H[3], H[4]); TArray64<uint8> Z; FImageUtils::PNGCompressImageArray(R.Width(), R.Height(), Q, Z); FFileHelper::SaveArrayToFile(Z, *(FPaths::ProjectSavedDir() / TEXT("Bench/krycie.png")));
}
bool DriftFrames::Lens(const FLinearColor& L)
{
	static const IConsoleVariable* On = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable")); const bool bOn = FDriftQuality::FrameGen() && On && On->GetInt() > 0 && CVarFgUi.GetValueOnGameThread() && IsStreamlineDLSSGSupported();
	ENQUEUE_RENDER_COMMAND(DriftLens)([V = bOn ? FVector4f(L) : FVector4f(0, 0, 0, 0)](FRHICommandListBase&) { LensNow = V; }); return bOn;
}
bool DriftFrames::Matches() { return IsStreamlineDLSSGSupported() && IsStreamlineDynamicDLSSGAvailable(); }
/** Tryb dobierany (AUTO) nie potrafi ruszyć od zera: moduł NVIDII zakłada sieć dopiero w trybie stałym. Dlatego zaczyna x2, a AUTO przejmuje, gdy klatki naprawdę się dorysowują; gdy mimo to zgaśnie, gra sama dobiera stałą liczbę klatek do ekranu. */
static struct FDriftFgAuto { int32 Step = 0, Tries = 0, Seen = 0; double Good = 0, Bad = 0, Sum = 0, Shown = 0, Worst = 0; int32 N = 0; bool bTick = false; } FgAuto;
static void FgSet(int32 Mode, int32 Extra) { IConsoleManager& M = IConsoleManager::Get(); if (IConsoleVariable* C = M.FindConsoleVariable(TEXT("r.Streamline.DLSSG.FramesToGenerate"))) C->SetWithCurrentPriority(FMath::Clamp(Extra, 1, 3)); if (IConsoleVariable* C = M.FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable"))) C->SetWithCurrentPriority(Mode); }
static bool FgTick(float Dt)
{
	FDriftFgAuto& A = FgAuto; static const IConsoleVariable* On = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable")); if (!On || On->GetInt() <= 0) return true; if (!FApp::HasFocus() || Dt > .2f) { A.Good = A.Bad = 0; return true; }
	const int32 S = FDriftQuality::Shown(); A.Sum += Dt; A.Shown += S; A.Worst = FMath::Max(A.Worst, double(Dt)); A.N++; if (S != A.Seen) { UE_LOG(LogDrift, Display, TEXT("Generowanie klatek: x%d, tryb %d, krok %d"), S, On->GetInt(), A.Step); A.Seen = S; }
	if (A.Sum > 20) { UE_LOG(LogDrift, Display, TEXT("Klatki przez 20 s: gra liczy %.0f, na ekranie %.0f, najdłuższa %.0f ms, tryb %d"), A.N / A.Sum, A.Shown / A.Sum, A.Worst * 1000, On->GetInt()); A.Sum = A.Shown = A.Worst = 0; A.N = 0; }
	if (A.Step == 1) { A.Good = S > 1 ? A.Good + Dt : 0; if (A.Good > .7) { A.Step = 2; A.Good = A.Bad = 0; FgSet(3, 1); } }
	// przy wysokim FPS tryb dobierany słusznie nic nie dorysowuje, więc za zgaśnięcie uchodzi tylko brak klatek poniżej 90 FPS
	else if (A.Step == 2) { A.Bad = S < 2 && Dt > 1.f / 90 ? A.Bad + Dt : FMath::Max(0., A.Bad - Dt); if (A.Bad > 1.5) { A.Bad = 0; if (++A.Tries < 2) { A.Step = 1; FgSet(1, 1); } else { int32 Hz = 60; DEVMODEW V{}; V.dmSize = sizeof V; if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &V)) Hz = V.dmDisplayFrequency; const int32 X = FMath::Clamp(FMath::FloorToInt32(Hz * Dt * 1.05f), 2, 4); A.Step = 3; FgSet(1, X - 1); UE_LOG(LogDrift, Display, TEXT("Generowanie klatek: AUTO nie działa, stałe x%d przy %d Hz"), X, Hz); } } }
	return true;
}
void DriftFrames::Generate(int32 Fg)
{
	FDriftFgAuto& A = FgAuto; const int32 Want = Fg > 3 && Matches() ? 4 : FMath::Clamp(Fg, 0, 3); static int32 Last = -1; if (Want == Last && Want == 4) return; Last = Want; A.Tries = 0; A.Good = A.Bad = 0; A.Step = Want == 4 ? 1 : 0; FgSet(Want > 0 ? 1 : 0, Want == 4 ? 1 : Want);
	if (!A.bTick) { A.bTick = true; FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&FgTick)); }
}
bool DriftFrames::Synced() { return CVarFgSync.GetValueOnGameThread() != 0; }
void DriftFrames::Start()
{
	static TSharedPtr<FDriftFramesPass, ESPMode::ThreadSafe> P; if (P || !FSlateApplication::IsInitialized()) return; P = FSceneViewExtensions::NewExtension<FDriftFramesPass>(); FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddStatic(&Shown);
	// te same dwa obrazy podaję wyżej, więc wtyczka nie musi ich robić drugi raz
	if (CVarFgUi.GetValueOnGameThread()) for (const TCHAR* N : {TEXT("r.Streamline.TagSceneColorWithoutHUD"), TEXT("r.Streamline.TagUIColorAlpha")}) if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(0, ECVF_SetByCode);
}
/** Równość ruchu: przy którym odświeżeniu ekranu pojawiła się każda klatka, także dorysowana. Liczy system, więc widać to, co naprawdę trafia na ekran. */
static FAutoConsoleCommand CmdFgPace(TEXT("drift.FgPace"), TEXT("Pomiar rytmu klatek na ekranie: nazwa;sekundy"), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& A)
{
	TArray<FString> L; if (A.Num()) A[0].ParseIntoArray(L, TEXT(";")); const TSharedPtr<SWindow> W = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr; const FRHIViewport* V = W ? static_cast<const FRHIViewport*>(FSlateApplication::Get().GetRenderer()->GetViewportResource(*W)) : nullptr; if (!V || L.Num() < 2) return;
	// klatki liczone przez grę: rozkład ich czasów i ile obrazów pokazuje NVIDIA na każdą z nich
	struct FTimes { TArray<float> Ms, Gpu; double Shown = 0, Left; }; const TSharedRef<FTimes> F = MakeShared<FTimes>(); F->Left = FCString::Atod(*L[1]); FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([F, Name = L[0]](float D)
	{
		F->Ms.Add(D * 1000); F->Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); F->Shown += FDriftQuality::Shown(); if ((F->Left -= D) > 0) return true; double Sum = 0; for (float M : F->Ms) Sum += M; const int32 N = F->Ms.Num(); F->Ms.Sort(); F->Gpu.Sort(); const auto At = [N](const TArray<float>& A, double P) { return A[FMath::Clamp(int32(N * P), 0, N - 1)]; };
		UE_LOG(LogDrift, Display, TEXT("Rytm %s: gra liczy %.1f klatek/s, na każdą %.2f obrazu, razem %.0f; czas klatki: połowa do %.1f ms, 95%% do %.1f, 99%% do %.1f, najdłuższa %.1f; karta: połowa do %.1f, 95%% do %.1f, 99%% do %.1f"), *Name, N * 1000 / Sum, F->Shown / N, N * 1000 / Sum * F->Shown / N, At(F->Ms, .5), At(F->Ms, .95), At(F->Ms, .99), F->Ms.Last(), At(F->Gpu, .5), At(F->Gpu, .95), At(F->Gpu, .99)); return false;
	}));
	IDXGISwapChain* C = static_cast<IDXGISwapChain*>(V->GetNativeSwapChain()); if (!C) { UE_LOG(LogDrift, Display, TEXT("Rytm %s: brak łańcucha obrazów"), *L[0]); return; } C->AddRef();
	Async(EAsyncExecution::Thread, [C, Name = L[0], Sec = FCString::Atod(*L[1])]
	{
		TArray<DXGI_FRAME_STATISTICS> S; const double T0 = FPlatformTime::Seconds(); HRESULT R = S_OK; while (FPlatformTime::Seconds() - T0 < Sec) { DXGI_FRAME_STATISTICS F{}; R = C->GetFrameStatistics(&F); if (SUCCEEDED(R) && (!S.Num() || F.PresentCount != S.Last().PresentCount || F.PresentRefreshCount != S.Last().PresentRefreshCount)) S.Add(F); FPlatformProcess::SleepNoStats(.0004f); } C->Release();
		if (S.Num() < 20) { UE_LOG(LogDrift, Display, TEXT("Rytm %s: za mało danych (%d, wynik %08x)"), *Name, S.Num(), uint32(R)); return; }
		int32 H[6] = {}, Lost = 0; for (int32 I = 1; I < S.Num(); I++) { const int32 P = int32(S[I].PresentCount - S[I - 1].PresentCount), Q = int32(S[I].PresentRefreshCount - S[I - 1].PresentRefreshCount); if (P > 1) Lost += P - 1; H[FMath::Clamp(Q, 0, 5)]++; }
		const double Turns = double(S.Last().SyncRefreshCount - S[0].SyncRefreshCount), Dt = double(S.Last().SyncQPCTime.QuadPart - S[0].SyncQPCTime.QuadPart) * FPlatformTime::GetSecondsPerCycle64(); const int32 N = S.Num() - 1;
		UE_LOG(LogDrift, Display, TEXT("Rytm %s: ekran %.1f Hz, pokazane %.1f klatek/s, odstępy w odświeżeniach: 0: %.1f%%, 1: %.1f%%, 2: %.1f%%, 3: %.1f%%, 4: %.1f%%, 5+: %.1f%%, pominięte %d z %d"), *Name, Dt > 0 ? Turns / Dt : 0, Dt > 0 ? N / Dt : 0, 100. * H[0] / N, 100. * H[1] / N, 100. * H[2] / N, 100. * H[3] / N, 100. * H[4] / N, 100. * H[5] / N, Lost, N);
	});
}));
