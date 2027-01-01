#include "DriftGrade.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "EngineUtils.h"
#include "DriftQuality.h"
#include "DriftFrames.h"
#include "DriftApex.h"
#include "Dom/JsonObject.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
static double SharpNow = .5, FringeNow = 0; static TWeakObjectPtr<UMaterialInstanceDynamic> Live;
static FLinearColor Look() { float Raw = 0; FParse::Value(FCommandLine::Get(), TEXT("DriftRaw="), Raw); return FLinearColor(SharpNow * 1.1, Raw, FringeNow, 0); }
FDriftGrade FDriftGrade::Of(const FString& Key)
{
	FDriftGrade G; FString Text; TSharedPtr<FJsonObject> J; const TSharedPtr<FJsonObject>* O = nullptr; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/grades.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J->TryGetObjectField(Key, O)) { UE_LOG(LogDrift, Error, TEXT("Brak barw obrazu dla %s"), *Key); return G; }
	const auto C = [&](const TCHAR* N) { const auto& A = (*O)->GetArrayField(N); return FLinearColor(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); }; G.Exposure = (*O)->GetNumberField(TEXT("exposure")); G.Sat = (*O)->GetNumberField(TEXT("sat")); G.Contrast = (*O)->GetNumberField(TEXT("contrast")); G.Bloom = (*O)->GetNumberField(TEXT("bloom")); G.Vignette = (*O)->GetNumberField(TEXT("vignette")); G.Lift = C(TEXT("lift")); G.Gain = C(TEXT("gain")); return G;
}
APostProcessVolume* FDriftGrade::Make(UWorld* W) const
{
	APostProcessVolume* V = W->SpawnActor<APostProcessVolume>(); V->bUnbound = true; FPostProcessSettings& P = V->Settings; P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual; P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false; P.bOverride_AutoExposureBias = true; P.AutoExposureBias = FMath::Log2(FMath::Max(.1, Exposure * 1.35));
	P.bOverride_AmbientOcclusionIntensity = true; P.AmbientOcclusionIntensity = 1; P.bOverride_AmbientOcclusionRadius = true; P.AmbientOcclusionRadius = 260; /* działa tylko bez Lumena (LOW) */
	// liście widziane przez promienie są czarne, a prawdziwe przepuszczają trochę światła, dlatego część nieba dochodzi mimo zasłonięcia
	{ float K = .10f; FParse::Value(FCommandLine::Get(), TEXT("DriftLeak="), K); P.bOverride_LumenSkylightLeaking = true; P.LumenSkylightLeaking = K; }
	P.bOverride_BloomIntensity = true; P.BloomIntensity = Bloom * 5.5; P.bOverride_VignetteIntensity = true; P.VignetteIntensity = Vignette; P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = .35f; P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(Sat, Sat, Sat, 1); P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(Contrast, Contrast, Contrast, 1);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Drift/Materials/M_final.M_final"))) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, V); D->SetVectorParameterValue(TEXT("Grade"), FLinearColor(Exposure, Sat, Contrast, Vignette)); D->SetVectorParameterValue(TEXT("Lift"), Lift); D->SetVectorParameterValue(TEXT("Gain"), Gain); D->SetVectorParameterValue(TEXT("Look"), Look()); P.AddBlendable(D, 1); Live = D; }
	else UE_LOG(LogDrift, Error, TEXT("Brak materiału końcowego obrazu")); return V;
}
static TWeakObjectPtr<UMaterialInstanceDynamic> Veil; static FLinearColor VeilIs;
void FDriftGrade::Mist(APostProcessVolume* V, const FLinearColor& Haze, const FLinearColor& Glow, const FVector& Sun, double Density, double Start)
{
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Drift/Materials/M_haze.M_haze"))) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, V); D->SetVectorParameterValue(TEXT("Mist"), FLinearColor(Density, Start, 0, 0)); Veil = D; VeilIs = FLinearColor(Density, Start, 0, 0); D->SetVectorParameterValue(TEXT("MistC"), Haze); D->SetVectorParameterValue(TEXT("MistG"), Glow); D->SetVectorParameterValue(TEXT("MistS"), FLinearColor(Sun.X, Sun.Y, Sun.Z)); V->Settings.AddBlendable(D, FDriftQuality::PathTracing() ? 1 : 0); }
	else UE_LOG(LogDrift, Error, TEXT("Brak materiału mgły"));
}
void FDriftGrade::RenderMode(APostProcessVolume* V, bool bTop, bool bPt)
{
	if (UMaterialInstanceDynamic* Mist = Veil.Get(); Mist && Mist->GetOuter() == V)
		V->Settings.AddBlendable(Mist, bPt ? 1 : 0);
	if (UMaterialInterface* Fade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Drift/Materials/M_fade.M_fade")))
		V->Settings.AddBlendable(Fade, bTop && !bPt ? 1 : 0);
}
void FDriftGrade::Clear(UWorld* W, bool bTop)
{
	const float K = bTop ? .3f : 1 / .3f; for (TActorIterator<AExponentialHeightFog> It(W); It; ++It) { UExponentialHeightFogComponent* F = It->GetComponent(); F->SetFogDensity(F->FogDensity * K); F->SetVolumetricFogExtinctionScale(F->VolumetricFogExtinctionScale * K); F->SetVolumetricFogEmissive(F->VolumetricFogEmissive * K * K); /* siła świecenia mgły liczy się z gęstości i rozpraszania naraz */ }
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Drift/Materials/M_fade.M_fade"))) for (TActorIterator<APostProcessVolume> It(W); It; ++It) It->Settings.AddBlendable(M, bTop && !FDriftQuality::PathTracing() ? 1 : 0);
	if (Veil.IsValid()) Veil->SetVectorParameterValue(TEXT("Mist"), FLinearColor(VeilIs.R * (bTop ? .3f : 1.f), VeilIs.G, 0, 0));
}
void FDriftGrade::Motion(FPostProcessSettings& P, double Speed) { P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = float(Blur * (.25 + 1.45 * Speed)); /* przy wolnej jeździe nawierzchnia ma być ostra: pełne rozmycie zacierało ją już przy 30 km/h */ P.bOverride_MotionBlurMax = true; P.MotionBlurMax = float(4 + 4 * Speed); }
void FDriftGrade::Fringe(double V) { FringeNow = V; }
void FDriftGrade::Sharpen(double V) { SharpNow = V; if (Live.IsValid()) Live->SetVectorParameterValue(TEXT("Look"), Look()); }
void FDriftGrade::Focus(FPostProcessSettings& P, double Cm, double Stop)
{
	const bool bOn = bDepth && Cm > 0 && Stop > 0 && !FDriftQuality::PathTracing(); P.bOverride_DepthOfFieldFocalDistance = P.bOverride_DepthOfFieldFstop = P.bOverride_DepthOfFieldSensorWidth = P.bOverride_DepthOfFieldBladeCount = true; P.DepthOfFieldFocalDistance = bOn ? Cm : 0; P.DepthOfFieldFstop = Stop > 0 ? Stop : 32; P.DepthOfFieldSensorWidth = 36; P.DepthOfFieldBladeCount = 9;
}
static double StreakNow = 0, DirtNow = 0;
void FDriftGrade::Optics(double Streak, double Dirt) { StreakNow = Streak; DirtNow = Dirt; WetNow = 0; }
void FDriftGrade::Lens(double Dt, double Rain, double Speed)
{
	static FVector Test = [] { FVector V(-1, -1, -1); FString T; if (FParse::Value(FCommandLine::Get(), TEXT("DriftLens="), T, false)) { TArray<FString> L; T.ParseIntoArray(L, TEXT(",")); if (L.Num() > 2) V = FVector(FCString::Atod(*L[0]), FCString::Atod(*L[1]), FCString::Atod(*L[2])); } return V; }();
	if (!bLens) Rain = 0; WetNow += (Rain - WetNow) * (1 - FMath::Exp(-Dt * (Rain > WetNow ? .8 : .45))); if (bCab || (WetNow < .01 && Rain <= 0)) WetNow = 0; FLinearColor V = Test.X >= 0 ? FLinearColor(Test.X, Test.Y, Test.Z, FMath::Clamp(Speed, 0., 1.)) : FLinearColor(WetNow, bLens ? StreakNow : 0, bLens ? DirtNow : 0, FMath::Clamp(Speed, 0., 1.)); if (DriftFrames::Lens(V)) V.R = 0; if (Live.IsValid()) Live->SetVectorParameterValue(TEXT("Lens"), V);
}
