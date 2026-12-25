#include "DriftDraw.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "FXRenderingUtils.h"
#include "GlobalShader.h"
#include "Modules/ModuleManager.h"
#include "PipelineStateCache.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RayTracingDefinitions.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneRenderTargetParameters.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include <atomic>
#include "ScreenPass.h"
#include "ShaderCompilerCore.h"
#include "ShaderParameterStruct.h"
#include "ShaderParameterUtils.h"
#include "SystemTextures.h"
#include "PathTracingResources.h"
#include "SceneRendering.h"
FString DriftFrameGenFile() { FString Q; return FPaths::ProjectSavedDir() / (FParse::Value(FCommandLine::Get(), TEXT("DriftMenu="), Q, false) ? TEXT("klatki_proba.txt") : TEXT("klatki.txt")); }
/** Moduł NVIDII do generowania klatek startuje zaraz po tym module i tylko raz, dlatego wybór z menu trzeba mu podać już tutaj. */
class FDriftDrawModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override { FString S; if (FFileHelper::LoadFileToString(S, *DriftFrameGenFile()) && S.StartsWith(TEXT("1"))) UE::ConfigUtilities::OnSetCVarFromIniEntry(*GEngineIni, TEXT("r.Streamline.InitializePlugin"), TEXT("1"), ECVF_SetByConsoleVariablesIni);
		// liczniki potrzebują gładkiego krycia, a ekran z 10 bitami na barwę ma na krycie tylko 2 bity
		if (const IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.InitializePlugin")); S.StartsWith(TEXT("1")) || (C && C->GetBool())) UE::ConfigUtilities::OnSetCVarFromIniEntry(*GEngineIni, TEXT("r.DefaultBackBufferPixelFormat"), TEXT("0"), ECVF_SetByConsoleVariablesIni); }
};
IMPLEMENT_MODULE(FDriftDrawModule, DriftDraw)
constexpr int32 MaxLamps = 8;
BEGIN_SHADER_PARAMETER_STRUCT(FDriftDrawParameters, )
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	SHADER_PARAMETER_STRUCT_INCLUDE(FSceneTextureShaderParameters, SceneTextures)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FCorner>, Corners)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, Seen)
	SHADER_PARAMETER_TEXTURE(Texture2D, NoiseT)
	SHADER_PARAMETER_SAMPLER(SamplerState, NoiseTSampler)
	SHADER_PARAMETER(float, Late)
	SHADER_PARAMETER(FVector3f, Shift)
	SHADER_PARAMETER(FVector4f, Size)
	SHADER_PARAMETER(FVector3f, Sun)
	SHADER_PARAMETER(FVector3f, SunC)
	SHADER_PARAMETER(FVector4f, Brake)
	SHADER_PARAMETER(FVector4f, Head)
	SHADER_PARAMETER(FVector3f, HeadD)
	SHADER_PARAMETER(uint32, Total)
	SHADER_PARAMETER(uint32, LampN)
	SHADER_PARAMETER_ARRAY(FVector4f, LampP, [MaxLamps])
	SHADER_PARAMETER_ARRAY(FVector4f, LampC, [MaxLamps])
	SHADER_PARAMETER_ARRAY(FVector4f, LampD, [MaxLamps])
END_SHADER_PARAMETER_STRUCT()
BEGIN_SHADER_PARAMETER_STRUCT(FDriftDrawPassParameters, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FDriftDrawParameters, D)
	RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()
/** Co rysuje shader: 0 dym, 1 smugi (iskry, krople, śnieg), 2 płomienie. */
class FDriftKind : SHADER_PERMUTATION_INT("KIND", 3);
class FDriftDrawVS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftDrawVS); SHADER_USE_PARAMETER_STRUCT(FDriftDrawVS, FGlobalShader); using FParameters = FDriftDrawParameters; using FPermutationDomain = TShaderPermutationDomain<FDriftKind>;
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
class FDriftDrawPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftDrawPS); SHADER_USE_PARAMETER_STRUCT(FDriftDrawPS, FGlobalShader); using FParameters = FDriftDrawParameters; using FPermutationDomain = TShaderPermutationDomain<FDriftKind>;
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftDrawVS, "/DriftApex/Particles.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FDriftDrawPS, "/DriftApex/Particles.usf", "MainPS", SF_Pixel);
/** Czy do rogu kłębu dochodzi słońce i ile widać z niego nieba: po kilka promieni na róg. */
class FDriftSeenCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftSeenCS); SHADER_USE_PARAMETER_STRUCT(FDriftSeenCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
		SHADER_PARAMETER_RDG_BUFFER_SRV(RaytracingAccelerationStructure, TLAS)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FCorner>, Corners)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, OutSeen)
		SHADER_PARAMETER(FVector3f, Shift)
		SHADER_PARAMETER(FVector3f, Sun)
		SHADER_PARAMETER(uint32, Total)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsRayTracingEnabledForProject(P.Platform) && RHISupportsRayTracing(P.Platform) && RHISupportsInlineRayTracing(P.Platform); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& P, FShaderCompilerEnvironment& E) { FGlobalShader::ModifyCompilationEnvironment(P, E); E.CompilerFlags.Add(CFLAG_Wave32); E.CompilerFlags.Add(CFLAG_InlineRayTracing); E.SetDefine(TEXT("DRIFT_SEEN"), 1); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftSeenCS, "/DriftApex/Particles.usf", "SeenCS", SF_Compute);
/** Przepisuje barwę, połysk i kierunek powierzchni ze śledzenia ścieżek do GBuffera, skąd czyta je DLSS Ray Reconstruction. */
class FDriftGuidesPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftGuidesPS); SHADER_USE_PARAMETER_STRUCT(FDriftGuidesPS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DiffuseT)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SpecularT)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, NormalT)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, RoughT)
		SHADER_PARAMETER(FIntPoint, Corner)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftGuidesPS, "/DriftApex/Guides.usf", "MainPS", SF_Pixel);
/** Mówi rozmyciu ruchu i DLSS, że krople na szybie jadą razem z kamerą w kabinie. */
class FDriftPanePS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftPanePS); SHADER_USE_PARAMETER_STRUCT(FDriftPanePS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, DepthT)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, MoveT)
		SHADER_PARAMETER(float, Near)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftPanePS, "/DriftApex/Pane.usf", "MainPS", SF_Pixel);
static std::atomic<float> PaneNear{0}; void FDriftDraw::Pane(float Cm) { PaneNear = Cm; }
/** Wygładza stałe kropki, które zostawia rozmycie ruchu silnika. */
class FDriftCalmPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftCalmPS); SHADER_USE_PARAMETER_STRUCT(FDriftCalmPS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
		SHADER_PARAMETER_STRUCT_INCLUDE(FSceneTextureShaderParameters, SceneTextures)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Image)
		SHADER_PARAMETER(FIntVector4, Rect)
		SHADER_PARAMETER(float, Strength)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftCalmPS, "/DriftApex/Calm.usf", "MainPS", SF_Pixel);
/** Krycie liczników wyjęte z obrazu na ekranie. */
class FDriftUiCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftUiCS); SHADER_USE_PARAMETER_STRUCT(FDriftUiCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, Back)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, Out)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftUiCS, "/DriftApex/Ui.usf", "MainCS", SF_Compute);
/** Krople na obiektywie, gdy działa generowanie klatek. */
class FDriftLensPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FDriftLensPS); SHADER_USE_PARAMETER_STRUCT(FDriftLensPS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, World)
		SHADER_PARAMETER_SAMPLER(SamplerState, WorldSampler)
		SHADER_PARAMETER(FVector4f, Lens)
		SHADER_PARAMETER(FVector4f, Size)
		SHADER_PARAMETER(float, Time)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM6); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& P, FShaderCompilerEnvironment& E) { FGlobalShader::ModifyCompilationEnvironment(P, E); E.SetDefine(TEXT("DRIFT_LENS"), 1); }
};
IMPLEMENT_GLOBAL_SHADER(FDriftLensPS, "/DriftApex/Ui.usf", "LensPS", SF_Pixel);
void DriftLens(FRDGBuilder& G, FRDGTextureRef World, FRDGTextureRef Screen, const FVector4f& Lens, float Time)
{
	auto* P = G.AllocParameters<FDriftLensPS::FParameters>(); const FIntPoint S = Screen->Desc.Extent; P->World = World; P->WorldSampler = TStaticSamplerState<SF_Bilinear>::GetRHI(); P->Lens = Lens; P->Size = FVector4f(S.X, S.Y, 1.f / S.X, 1.f / S.Y); P->Time = Time; P->RenderTargets[0] = FRenderTargetBinding(Screen, ERenderTargetLoadAction::ELoad);
	FGlobalShaderMap* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel); FPixelShaderUtils::AddFullscreenPass(G, Map, RDG_EVENT_NAME("Krople na obiektywie"), TShaderMapRef<FDriftLensPS>(Map), P, FIntRect(FIntPoint::ZeroValue, S));
}
FRDGTextureRef DriftUi(FRDGBuilder& G, FRHITexture* Screen, bool bPicture)
{
	FRDGTextureRef B = G.RegisterExternalTexture(CreateRenderTarget(Screen, TEXT("Drift.Ekran"))), O = G.CreateTexture(FRDGTextureDesc::Create2D(B->Desc.Extent, bPicture ? PF_B8G8R8A8 : PF_R8, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV), TEXT("Drift.Krycie"));
	auto* P = G.AllocParameters<FDriftUiCS::FParameters>(); P->Back = B; P->Out = G.CreateUAV(O); FComputeShaderUtils::AddPass(G, RDG_EVENT_NAME("Krycie liczników"), TShaderMapRef<FDriftUiCS>(GetGlobalShaderMap(GMaxRHIFeatureLevel)), P, FComputeShaderUtils::GetGroupCount(B->Desc.Extent, 8)); return O;
}
static TAutoConsoleVariable<int32> CVarCalm(TEXT("drift.Calm"), 1, TEXT("Wygładzanie kropek po rozmyciu ruchu: 1 tak, 0 nie"), ECVF_RenderThreadSafe);
extern RENDERER_API FPathTracingRealtimeDenoiserResources GPathTracingRealtimeDenoiserResources;
static TAutoConsoleVariable<int32> CVarGuides(TEXT("drift.Guides"), 1, TEXT("Dane o powierzchniach dla DLSS Ray Reconstruction: 1 przekazuj, 0 nie"), ECVF_RenderThreadSafe);
class FDriftDrawPass : public FWorldSceneViewExtension
{
public:
	FDriftDrawPass(const FAutoRegister& R, UWorld* W) : FWorldSceneViewExtension(R, W) {} FDriftCloud Now;
	virtual void SetupViewFamily(FSceneViewFamily&) override {} virtual void SetupView(FSceneViewFamily&, FSceneView&) override {} virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass P, const FSceneView& V, FPostProcessingPassDelegateArray& L, bool) override { if (P == EPostProcessingPass::MotionBlur && !V.bIsSceneCapture && (Blurred(V) || Marks())) L.Add(FPostProcessingPassDelegate::CreateRaw(this, &FDriftDrawPass::Draw)); }
	virtual void PrePostProcessPass_RenderThread(FRDGBuilder& G, const FSceneView& V, const FPostProcessingInputs&) override
	{
		if (!V.Family->EngineShowFlags.PathTracing || V.bIsSceneCapture || !V.bIsViewInfo) return; const FViewInfo& View = static_cast<const FViewInfo&>(V); const FSceneTextures& T = View.GetSceneTextures();
		// dym wchodzi do obrazu przed skalowaniem: jego brzegi przy aucie wygładza wtedy DLSS, a po skalowaniu zostawałyby schodki
		if (Now.Smoke.Num() && Now.Noise) Layer(G, V, CreateSceneTextureShaderParameters(G, V, ESceneTextureSetupMode::SceneDepth), T.Color.Target, View.ViewRect, true);
		if (const float Near = PaneNear; Near > 0 && T.Velocity && HasBeenProduced(T.Velocity))
		{
			FRDGTextureDesc D = T.Velocity->Desc; D.Flags = TexCreate_ShaderResource; FRDGTextureRef Old = G.CreateTexture(D, TEXT("Drift.Ruch")); AddCopyTexturePass(G, T.Velocity, Old);
			auto* Q = G.AllocParameters<FDriftPanePS::FParameters>(); Q->View = View.ViewUniformBuffer; Q->DepthT = T.Depth.Resolve; Q->MoveT = Old; Q->Near = Near; Q->RenderTargets[0] = FRenderTargetBinding(T.Velocity, ERenderTargetLoadAction::ELoad);
			FPixelShaderUtils::AddFullscreenPass(G, View.ShaderMap, RDG_EVENT_NAME("Ruch kropel na szybie"), TShaderMapRef<FDriftPanePS>(View.ShaderMap), Q, View.ViewRect);
		}
		const FPathTracingRealtimeDenoiserResources& R = GPathTracingRealtimeDenoiserResources; if (!CVarGuides.GetValueOnRenderThread() || !R.DiffuseColor || !T.GBufferA || !T.GBufferB || !T.GBufferC || HasBeenProduced(T.GBufferA)) return;
		auto* P = G.AllocParameters<FDriftGuidesPS::FParameters>(); P->DiffuseT = R.DiffuseColor; P->SpecularT = R.SpecularColor; P->NormalT = R.Normal; P->RoughT = R.Roughness; P->Corner = View.ViewRect.Min; int32 N = 0; for (FRDGTextureRef B : {T.GBufferA, T.GBufferB, T.GBufferC}) P->RenderTargets[N++] = FRenderTargetBinding(B, ERenderTargetLoadAction::ENoAction);
		FPixelShaderUtils::AddFullscreenPass(G, View.ShaderMap, RDG_EVENT_NAME("Powierzchnie dla DLSS"), TShaderMapRef<FDriftGuidesPS>(View.ShaderMap), P, View.ViewRect);
	}
	/* Obraz lusterka zgłasza się jako widok ze śledzeniem promieni, dzięki temu trafia do jednej grupy z głównym obrazem. Silnik trzyma jedną listę materiałów dla promieni i przy każdej zmianie rodzaju widoku budowałby ją od nowa, dwa razy na klatkę. Gdy grupa jest już ułożona, a rysowanie jeszcze nie ruszyło, lusterko wraca tutaj do zwykłego trybu. */
	TArray<FSceneRenderer*> Mirrors;
	virtual void PostCreateSceneRenderer(const FSceneViewFamily& F, ISceneRenderer* R) override
	{
		FSceneRenderer* S = static_cast<FSceneRenderer*>(R); if (F.Views.Num() && F.Views[0] && F.Views[0]->bIsSceneCapture) { if (F.EngineShowFlags.PathTracing) Mirrors.Add(S); return; }
		for (FSceneRenderer* M : Mirrors) M->ViewFamily.EngineShowFlags.SetPathTracing(false); Mirrors.Reset();
	}
	bool Marks() const { return (Now.Streaks.Num() || Now.Flames.Num()) && Now.Noise; }
	static bool Blurred(const FSceneView& V) { static const auto* Q = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.MotionBlurQuality")); return CVarCalm.GetValueOnRenderThread() && Q->GetValueOnRenderThread() > 0 && V.Family->EngineShowFlags.MotionBlur && V.FinalPostProcessSettings.MotionBlurAmount > .01f; }
	FScreenPassTexture Draw(FRDGBuilder& G, const FSceneView& View, const FPostProcessMaterialInputs& In)
	{
		RDG_EVENT_SCOPE(G, "DriftCząstki"); FScreenPassTexture Colour = FScreenPassTexture::CopyFromSlice(G, In.GetInput(EPostProcessMaterialInput::SceneColor));
		// obraz po skalowaniu bywa teksturą, po której nie da się rysować; wtedy powstaje kopia
		const bool bCalm = Blurred(View);
		if (bCalm || !EnumHasAnyFlags(Colour.Texture->Desc.Flags, TexCreate_RenderTargetable) || In.OverrideOutput.IsValid())
		{
			FScreenPassRenderTarget To = In.OverrideOutput; if (!To.IsValid()) { FRDGTextureDesc D = Colour.Texture->Desc; D.Flags = TexCreate_ShaderResource | TexCreate_RenderTargetable | TexCreate_UAV; To = FScreenPassRenderTarget(G.CreateTexture(D, TEXT("Drift.Obraz")), Colour.ViewRect, ERenderTargetLoadAction::ENoAction); }
			if (bCalm && To.ViewRect == Colour.ViewRect)
			{
				auto* P = G.AllocParameters<FDriftCalmPS::FParameters>(); const FIntRect& R = Colour.ViewRect; P->View = View.ViewUniformBuffer; P->SceneTextures = In.SceneTextures; P->Image = Colour.Texture; P->Rect = FIntVector4(R.Min.X, R.Min.Y, R.Max.X, R.Max.Y); P->Strength = View.FinalPostProcessSettings.MotionBlurAmount; P->RenderTargets[0] = To.GetRenderTargetBinding();
				FGlobalShaderMap* Map = GetGlobalShaderMap(View.GetFeatureLevel()); FPixelShaderUtils::AddFullscreenPass(G, Map, RDG_EVENT_NAME("Wygładzenie rozmycia"), TShaderMapRef<FDriftCalmPS>(Map), P, R);
			}
			else AddDrawTexturePass(G, FScreenPassViewInfo(View), Colour, To);
			Colour = FScreenPassTexture(To.Texture, To.ViewRect);
		}
		if (Marks()) Layer(G, View, In.SceneTextures, Colour.Texture, Colour.ViewRect, false); return Colour;
	}
	void Layer(FRDGBuilder& G, const FSceneView& View, const FSceneTextureShaderParameters& Scene, FRDGTextureRef Colour, FIntRect Rect, bool bSmoke)
	{
		RDG_EVENT_SCOPE(G, "DriftObraz"); FGlobalShaderMap* Map = GetGlobalShaderMap(View.GetFeatureLevel()); const FVector3f Shift(Now.Origin + View.ViewMatrices.GetPreViewTranslation());
		// dym; ostatni wpis to oko kamery, z niego smugi biorą jasność otoczenia
		TArray<FDriftCorner> Q; if (bSmoke) Q = Now.Smoke; const FVector3f Eye(View.ViewMatrices.GetViewOrigin() - Now.Origin); for (int32 I = 0; I < 4; I++) { FDriftCorner& C = Q.AddZeroed_GetRef(); C.P = Eye; } FRDGBufferRef Corners = CreateStructuredBuffer(G, TEXT("Drift.Dym"), sizeof(FDriftCorner), Q.Num(), Q.GetData(), Q.Num() * sizeof(FDriftCorner)), Seen = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector2f), Q.Num()), TEXT("Drift.Widok"));
		FRDGBufferSRVRef Tlas = View.Family->Scene && UE::FXRenderingUtils::RayTracing::HasRayTracingScene(*View.Family->Scene) ? UE::FXRenderingUtils::RayTracing::GetRayTracingSceneViewRDG(*View.Family->Scene, View) : nullptr;
		if (Tlas)
		{
			auto* P = G.AllocParameters<FDriftSeenCS::FParameters>(); P->View = View.ViewUniformBuffer; P->TLAS = Tlas; P->Corners = G.CreateSRV(Corners); P->OutSeen = G.CreateUAV(Seen); P->Shift = Shift; P->Sun = Now.Sun; P->Total = Q.Num();
			FComputeShaderUtils::AddPass(G, RDG_EVENT_NAME("Widok słońca %d", Q.Num()), TShaderMapRef<FDriftSeenCS>(Map), P, FComputeShaderUtils::GetGroupCount(Q.Num(), 32));
		}
		else AddClearUAVFloatPass(G, G.CreateUAV(Seen), 1.f);
		const auto Fill = [&](FDriftDrawParameters& P, FRDGBufferRef B)
		{
			P.View = View.ViewUniformBuffer; P.SceneTextures = Scene; P.Late = bSmoke ? 0 : 1; P.Corners = G.CreateSRV(B); P.Seen = G.CreateSRV(Seen); P.NoiseT = Now.Noise; P.NoiseTSampler = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
			P.Shift = Shift; P.Size = FVector4f(Rect.Min.X, Rect.Min.Y, 1.f / Rect.Width(), 1.f / Rect.Height()); P.Sun = Now.Sun; P.SunC = Now.SunC; P.Brake = FVector4f(Now.Brake, Now.BrakeI); P.Head = FVector4f(Now.Head, Now.HeadI); P.HeadD = Now.HeadD; P.Total = Q.Num(); P.LampN = FMath::Min(Now.Lamps.Num(), MaxLamps);
			for (uint32 I = 0; I < P.LampN; I++) { const FDriftLamp& L = Now.Lamps[I]; P.LampP[I] = FVector4f(L.P, L.Reach); P.LampC[I] = FVector4f(L.C, L.In); P.LampD[I] = FVector4f(L.D, L.Out); }
		};
		const auto Pass = [&](const TCHAR* Name, int32 Kind, FRDGBufferRef B, int32 Num)
		{
			if (!Num) return; auto* P = G.AllocParameters<FDriftDrawPassParameters>(); Fill(P->D, B); P->RenderTargets[0] = FRenderTargetBinding(Colour, ERenderTargetLoadAction::ELoad); FDriftDrawVS::FPermutationDomain Pv; Pv.Set<FDriftKind>(Kind); TShaderMapRef<FDriftDrawVS> Vs(Map, Pv); TShaderMapRef<FDriftDrawPS> Ps(Map, Pv);
			G.AddPass(RDG_EVENT_NAME("%s %d", Name, Num), P, ERDGPassFlags::Raster, [P, R = Rect, Vs, Ps, Num](FRHICommandList& C)
			{
				C.SetViewport(R.Min.X, R.Min.Y, 0, R.Max.X, R.Max.Y, 1); FGraphicsPipelineStateInitializer S; C.ApplyCachedRenderTargets(S); S.BlendState = TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI(); S.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI(); S.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				S.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI; S.BoundShaderState.VertexShaderRHI = Vs.GetVertexShader(); S.BoundShaderState.PixelShaderRHI = Ps.GetPixelShader(); S.PrimitiveType = PT_TriangleList; SetGraphicsPipelineState(C, S, 0); SetShaderParameters(C, Vs, Vs.GetVertexShader(), P->D); SetShaderParameters(C, Ps, Ps.GetPixelShader(), P->D); C.DrawPrimitive(0, Num * 2, 1);
			});
		};
		const auto Buffer = [&](const TCHAR* Name, const TArray<FDriftCorner>& L) { return L.Num() ? CreateStructuredBuffer(G, Name, sizeof(FDriftCorner), L.Num(), L.GetData(), L.Num() * sizeof(FDriftCorner)) : nullptr; };
		if (bSmoke) { Pass(TEXT("Dym"), 0, Corners, Now.Smoke.Num() / 4); return; }
		Pass(TEXT("Smugi"), 1, Buffer(TEXT("Drift.Smugi"), Now.Streaks), Now.Streaks.Num() / 4); Pass(TEXT("Płomienie"), 2, Buffer(TEXT("Drift.Plomienie"), Now.Flames), Now.Flames.Num() / 4);
	}
};
FDriftDraw::FDriftDraw(UWorld* W) { Pass = FSceneViewExtensions::NewExtension<FDriftDrawPass>(W); }
void FDriftDraw::Take(FDriftCloud&& C) { ENQUEUE_RENDER_COMMAND(DriftCloud)([P = Pass, C = MoveTemp(C)](FRHICommandListBase&) mutable { P->Now = MoveTemp(C); }); }
