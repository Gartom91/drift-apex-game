#include "DriftGameMode.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "DriftGrade.h"
#include "DriftGarage.h"
#include "DriftQuality.h"
#include "DriftHud.h"
#include "DriftMenu.h"
#include "UnrealEngine.h"
#include "Engine/GameViewportClient.h"
#include "RenderTimer.h"
#include "RenderCore.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "DriftCar.h"
#include "DriftTrackActor.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "ContentStreaming.h"
#include "PipelineStateCache.h"
#include "Rendering/NaniteStreamingManager.h"
#include "ShaderCompiler.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInterface.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RHIStats.h"
#include "UnrealClient.h"
ADriftGameMode::ADriftGameMode() { PrimaryActorTick.bCanEverTick = true; DefaultPawnClass = nullptr; HUDClass = ADriftHud::StaticClass(); }
void ADriftGameMode::StartPlay()
{
	Super::StartPlay(); const TCHAR* Cmd = FCommandLine::Get(); UDriftMenu* Menu = UDriftMenu::Get(this); bMenu = Menu != nullptr; if (Menu && !Menu->Racing()) { OpenGarage(); return; }
	// bez menu przejazd opisują parametry: -DriftTrack= -DriftMode=attack|time|free|race|endless -DriftCar= -DriftPaint=c0392b -DriftWing= -DriftRim= -DriftLevel= -DriftRivals= -DriftDiff= -DriftSeed=
	FDriftRace Race; if (Menu) Race = Menu->Race(); else { FParse::Value(Cmd, TEXT("DriftTrack="), Race.Track); FParse::Value(Cmd, TEXT("DriftMode="), Race.Mode); FParse::Value(Cmd, TEXT("DriftCar="), Race.Look.Car); FParse::Value(Cmd, TEXT("DriftWing="), Race.Look.Wing); FParse::Value(Cmd, TEXT("DriftRim="), Race.Look.Rim); FParse::Value(Cmd, TEXT("DriftRimColour="), Race.Look.RimColour); FParse::Value(Cmd, TEXT("DriftLevel="), Race.Level); FParse::Value(Cmd, TEXT("DriftRivals="), Race.Rivals); FParse::Value(Cmd, TEXT("DriftDiff="), Race.Diff); FParse::Value(Cmd, TEXT("DriftSeed="), Race.Seed); if (FString P; FParse::Value(Cmd, TEXT("DriftPaint="), P)) Race.Look.Paint = FLinearColor::FromSRGBColor(FColor::FromHex(P)); if (FParse::Param(Cmd, TEXT("DriftNoDamage"))) Race.Damage = 0; } const FString Id = Race.Track;
	 FParse::Value(Cmd, TEXT("DriftBench="), BenchFor); FParse::Value(Cmd, TEXT("DriftWarm="), Warm); FParse::Value(Cmd, TEXT("DriftSay="), Say); bShots = FParse::Param(Cmd, TEXT("DriftShots")); FParse::Value(Cmd, TEXT("DriftEvery="), ShotEvery); { FString T; if (FParse::Value(Cmd, TEXT("DriftTry="), T, false)) T.ParseIntoArray(Tries, TEXT("|"), false); FParse::Value(Cmd, TEXT("DriftAt="), At); FParse::Value(Cmd, TEXT("DriftTour="), TourStep); if (FString P; FParse::Value(Cmd, TEXT("DriftPlaces="), P, false)) { TArray<FString> L; P.ParseIntoArray(L, TEXT(",")); for (const FString& Q : L) Places.Add(FCString::Atod(*Q)); TourStep = 1; } FParse::Value(Cmd, TEXT("DriftRec="), RecN); FParse::Value(Cmd, TEXT("DriftRecFps="), RecFps); FParse::Value(Cmd, TEXT("DriftRecSkip="), RecSkip); bCheck = FParse::Param(Cmd, TEXT("DriftCheck")); bLog = FParse::Param(Cmd, TEXT("DriftLog")); if (FString C; FParse::Value(Cmd, TEXT("DriftCrash="), C, false)) C.ParseIntoArray(Crashes, TEXT("|")); if (FString C; FParse::Value(Cmd, TEXT("DriftWhen="), C, false)) { When.Reset(); TArray<FString> L; C.ParseIntoArray(L, TEXT(",")); for (const FString& Q : L) When.Add(FCString::Atoi(*Q)); } }
	UWorld* W = GetWorld(); FDriftQuality::Scene(true); Track = W->SpawnActor<ADriftTrackActor>(); std::shared_ptr<drift::Route> Way;
	if (Id.StartsWith(TEXT("endless"))) // przy każdym starcie inna droga; -DriftRoad= powtarza wybraną
	{
		uint32 Seed = FParse::Param(Cmd, TEXT("unattended")) && !bMenu ? 1 : uint32(FPlatformTime::Cycles64() ^ (uint64(FDateTime::Now().GetTicks()) >> 7)); FParse::Value(Cmd, TEXT("DriftRoad="), Seed); TArray<uint8> B; const std::string N(TCHAR_TO_UTF8(*Id)); if (FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Drift") / Id + TEXT(".odc")))) Way = drift::Route::Make(N, B.GetData(), size_t(B.Num()), Seed);
		if (Way) { UE_LOG(LogDrift, Display, TEXT("Droga bez końca %s, ziarno %u, %d m: %s"), *Id, Seed, Way->track->Length(), UTF8_TO_TCHAR(Way->Order().c_str())); } else UE_LOG(LogDrift, Error, TEXT("Brak odcinków trasy %s"), *Id);
	}
	const bool bTrack = Track->Build(Id, Way.get()); Light(); FDriftQuality::Crowd(Race.Mode == TEXT("race") && Race.Rivals > 2 && Track->Theme.Wet > .4 && !FParse::Param(Cmd, TEXT("DriftNoCrowd"))); Car = W->SpawnActor<ADriftCar>(); Car->Way = Way; bReady = Car->Setup(Race, FParse::Param(Cmd, TEXT("DriftBot"))) && bTrack; if (bReady) { Car->Attach(Track); bReady = Track->Bind(*Car->GetRoad()); Car->Tell(); }
	if (APlayerController* P = W->GetFirstPlayerController()) { P->Possess(Car); if (!Menu) { P->SetInputMode(FInputModeGameOnly()); P->bShowMouseCursor = false; } if (ADriftHud* H = Cast<ADriftHud>(P->GetHUD())) H->Car = Car; }
	if (Menu) Menu->Attach(Car); if (bReady && At >= 0) Car->PlaceAt(At);
	if (FString Z; FParse::Value(Cmd, TEXT("DriftZoo="), Z, false)) Zoo(Z);
	if (!bReady) { UE_LOG(LogDrift, Error, TEXT("Scena niepełna: najpierw uruchom import (Tools/import.cmd)")); if (BenchFor > 0) FPlatformMisc::RequestExitWithStatus(false, 2); if (Menu) Menu->Failed(); }
}
void ADriftGameMode::OpenGarage()
{
	FDriftQuality::Scene(false); FDriftQuality::Keep(false); Room = GetWorld()->SpawnActor<ADriftGarage>(); bReady = Room->Build(); if (APlayerController* P = GetWorld()->GetFirstPlayerController()) P->SetViewTarget(Room); UDriftMenu::Get(this)->Attach(Room);
}
// drift.Light <słońce> <niebo>: mnożniki światła do prób kontrastu cieni
static FAutoConsoleCommandWithWorldAndArgs CmdLight(TEXT("drift.Light"), TEXT("Mnożnik słońca i nieba, np. 1.3 0.9"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (A.Num() < 2) return; static TMap<FString, float> Was; const auto K = [&](const TCHAR* N, float Now) { const FString Q = W->GetName() + N; if (!Was.Contains(Q)) Was.Add(Q, Now); return Was[Q]; }; for (TActorIterator<ADirectionalLight> It(W); It; ++It) It->GetLightComponent()->SetIntensity(K(TEXT("s"), It->GetLightComponent()->Intensity) * FCString::Atof(*A[0])); for (TActorIterator<ASkyLight> It(W); It; ++It) It->GetLightComponent()->SetIntensity(K(TEXT("n"), It->GetLightComponent()->Intensity) * FCString::Atof(*A[1])); }));
/** Postęp wczytywania: ekran menu albo ekran HUD-u, gdy gra ruszyła bez menu. */
void ADriftGameMode::Told(float P, const TCHAR* What) { Loaded = FMath::Max(Loaded, P); if (UDriftMenu* M = UDriftMenu::Get(this)) M->Progress(Loaded, What); if (Car) { Car->Loaded = Loaded; Car->LoadText = What; } }
void ADriftGameMode::Light()
{
	// słońce, niebo i mgła z motywu trasy: kierunek, barwa i ekspozycja jak w src/world/themes.js
	UWorld* W = GetWorld(); ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(); UDirectionalLightComponent* S = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent()); S->SetMobility(EComponentMobility::Movable); Sun->SetActorRotation((-Track->SunDir).Rotation()); S->SetIntensity(Track->SunPower * (Track->SunPower < 2 ? 1 : Track->Id == TEXT("frost") ? 1.25f : 1.5f)); /* słońce mocniejsze niż w oryginale, żeby cienie na drodze i ścianach były wyraźne; noc i ulewa bez zmian */ S->SetLightColor(Track->SunColour); S->SetAtmosphereSunLight(false); S->LightSourceAngle = 0.42f; S->DynamicShadowDistanceMovableLight = 30000; S->MarkRenderStateDirty();
	// niebo: kopuła z obrazem z gry; przy zbieraniu światła otoczenia jej materiał podaje panoramę HDR razem ze światłem półsfery (importer, M_sky)
	AStaticMeshActor* Dome = W->SpawnActor<AStaticMeshActor>(); UStaticMeshComponent* D = Dome->GetStaticMeshComponent(); D->SetMobility(EComponentMobility::Movable); D->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))); D->SetMaterial(0, Track->Theme.Material(TEXT("sky"))); D->SetWorldScale3D(FVector(40000)); D->SetCastShadow(false); D->SetCollisionEnabled(ECollisionEnabled::NoCollision); D->SetVisibleInRayTracing(FDriftQuality::PathTracing()); D->bAffectDynamicIndirectLighting = false; D->MarkRenderStateDirty(); SkyDome = D;
	ASkyLight* Sky = W->SpawnActor<ASkyLight>(); USkyLightComponent* L = Sky->GetLightComponent(); L->SetMobility(EComponentMobility::Movable); L->bRealTimeCapture = false; L->SourceType = SLS_CapturedScene; L->SkyDistanceThreshold = 1000000; L->bLowerHemisphereIsBlack = false; L->CubemapResolution = 256; L->SetIntensity(Track->Theme.bNight ? 1.f : 1.26f); L->MarkRenderStateDirty(); L->RecaptureSky(); SkyLight = L;
	// mgła: gęstość z gry jest w podstawie e na metr, silnik liczy w podstawie 2 na 10 m; kolory zmierzone na horyzoncie
	FString Text; TSharedPtr<FJsonObject> J; FLinearColor Haze = Track->FogColour, Glow = Haze; double Start = 66, Den = 0.0042, Fringe = 0, MistGlow = 0, Streak = 0, Dirt = 0; FVector Vol(4.5, .45, 9000); FColor Alb(225, 230, 240); if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/sky_") + Track->Theme.Id + TEXT(".json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J)) { const auto C = [&J](const TCHAR* N) { const auto& A = J->GetArrayField(N); return FLinearColor(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); }; Haze = C(TEXT("haze")); Glow = C(TEXT("hazeSun")); const auto& A = J->GetArrayField(TEXT("fog")); Start = A[0]->AsNumber(); Den = A[1]->AsNumber(); const TArray<TSharedPtr<FJsonValue>>* V = nullptr; if (J->TryGetArrayField(TEXT("vol"), V)) Vol = FVector((*V)[0]->AsNumber(), (*V)[1]->AsNumber(), (*V)[2]->AsNumber()); if (J->TryGetArrayField(TEXT("volCol"), V)) Alb = FColor((*V)[0]->AsNumber(), (*V)[1]->AsNumber(), (*V)[2]->AsNumber()); J->TryGetNumberField(TEXT("fringe"), Fringe); J->TryGetNumberField(TEXT("streak"), Streak); J->TryGetNumberField(TEXT("dirt"), Dirt); J->TryGetNumberField(TEXT("mist"), MistGlow); if (J->TryGetArrayField(TEXT("moon"), V)) { /* barwa nocnego światła z góry i to, jak mocno rozjaśnia mgłę */ S->SetLightColor(FLinearColor((*V)[0]->AsNumber(), (*V)[1]->AsNumber(), (*V)[2]->AsNumber())); S->SetVolumetricScatteringIntensity((*V)[3]->AsNumber()); } } else UE_LOG(LogDrift, Error, TEXT("Brak danych nieba dla trasy %s"), *Track->Id);
	AExponentialHeightFog* Fog = W->SpawnActor<AExponentialHeightFog>(); UExponentialHeightFogComponent* F = Fog->GetComponent(); F->SetFogDensity(Den / 0.6931472 * 10); F->SetFogHeightFalloff(0.002f); F->SetFogInscatteringColor(Haze); F->SetDirectionalInscatteringColor(Glow - Haze); F->SetDirectionalInscatteringExponent(6); F->SetDirectionalInscatteringStartDistance(Start * 100); F->SetStartDistance(Start * 100); F->SetFogMaxOpacity(1); F->SetFogCutoffDistance(1500000);
	FDriftGrade::Optics(Streak, Dirt); FDriftGrade::Fringe(Fringe); APostProcessVolume* V = FDriftGrade::Of(Track->Id).Make(W); TrackGrade = V; FDriftGrade::Mist(V, Haze, Glow - Haze, Track->SunDir, Den, Start); FDriftQuality::Glow(Track->Theme.bNight); if (!Track->Theme.bNight) return;
	// noc w mieście: ponad 300 lamp i szyldów rzuca prawdziwe cienie w stałym czasie, a w wilgotnym powietrzu widać stożki światła
	FPostProcessSettings& P = V->Settings; P.bOverride_bMegaLights = true; P.bMegaLights = true; F->SetVolumetricFog(true); F->SetVolumetricFogDistance(Vol.Z); F->SetVolumetricFogExtinctionScale(Vol.X); F->SetVolumetricFogScatteringDistribution(Vol.Y); F->SetVolumetricFogAlbedo(Alb); /* wilgotne powietrze rozjaśnione przez miasto: bez tego mgła między lampami jest czarna. Mnożnik zamienia barwę na świecenie, które w głębi dąży do MistGlow·Haze */ if (MistGlow > 0) F->SetVolumetricFogEmissive(Haze * float(MistGlow * 72.1 * Den * Vol.X));
}
/** Nanite nie udostępnia liczby stron czekających na dogranie; jawna konkretyzacja szablonu może wskazać pole prywatne. */
struct FPagesTag { using T = uint32 Nanite::FStreamingManager::*; friend T Peek(FPagesTag); };
template <typename Tag, typename Tag::T M> struct TPeek { friend typename Tag::T Peek(Tag) { return M; } };
template struct TPeek<FPagesTag, &Nanite::FStreamingManager::NumPendingPages>;
int32 ADriftGameMode::Shapes() { return Nanite::GStreamingManager.*Peek(FPagesTag()); }
/** Ekran ładowania znika dopiero, gdy nic już nie czeka: shadery, stany potoku, tekstury i kształty drzew. Potem niebo i cienie liczymy od nowa, bo pierwsze powstały z uproszczonych drzew. */
bool ADriftGameMode::Ready()
{
	const double D = FMath::Min(FApp::GetDeltaTime(), .1); int32 Jobs = PipelineStateCache::NumActivePrecacheRequests();
#if WITH_EDITOR
	if (GShaderCompilingManager) Jobs += GShaderCompilingManager->GetNumRemainingJobs();
#endif
	const int32 Tex = IStreamingManager::Get().GetNumWantingResources(), Pages = Shapes(), Work = Jobs + Tex + Pages; Peak = FMath::Max(Peak, Work); Idle = Work ? 0 : Idle + D; static IConsoleVariable* Redo = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Cache.ForceInvalidateDirectional"));
	if (Work && Clock > LoadSay) { LoadSay = Clock + 1; UE_LOG(LogDrift, Display, TEXT("Ładowanie %.1f s: shadery i potoki %d, tekstury %d, kształty %d"), Clock, Jobs, Tex, Pages); }
	// shadery promieni karta kompiluje przy pierwszym uruchomieniu nawet pół minuty: do startu gra na nie czeka, a dopiero potem dorabia brakujące w tle
	static IConsoleVariable* Rays = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.NonBlockingPipelineCreation")); if (Rays && Stage == 0) Rays->Set(0, ECVF_SetByCode);
	Waited += D; Stuck = Jobs && Jobs < JobsWas ? 0 : Stuck + D; JobsWas = Jobs; const bool bLate = Waited > 60 && (!Jobs || Stuck > 30 || Waited > 900); /* na komputerze bez gotowych shaderów jest ich ok. 4500 do przygotowania: czekamy, dopóki ich ubywa */ if (Stage == 0 && ((Clock > (Room ? .4 : 2) && Idle > (Room ? .3 : .8)) || bLate)) /* garaż jest mały i cały na dysku, więc nie ma na co czekać dłużej */ { Stage = 1; Idle = 0; StageAt = Clock; if (SkyLight) SkyLight->RecaptureSky(); if (Redo) Redo->Set(1, ECVF_SetByCode); }
	if (Stage == 1 && Clock > StageAt + .15) { Stage = 2; if (Redo) Redo->Set(0, ECVF_SetByCode); }
	const float Want = Stage ? .82f + .18f * float(FMath::Min(1., (Clock - StageAt) / 1.2)) : float(.08 * FMath::Min(1., Clock / 2) + .72 * (Work ? (1 - double(Work) / Peak) * FMath::Min(1., Clock / 4) : FMath::Min(1., Clock / 2))); Told(FMath::FInterpTo(Loaded, Want, float(D), 6), Stage ? TEXT("Światło nieba") : Jobs ? (Waited > 8 ? TEXT("Shadery: przy pierwszym uruchomieniu trwa to dłużej") : TEXT("Shadery")) : Tex ? TEXT("Tekstury") : Room ? TEXT("Garaż") : TEXT("Drzewa i otoczenie"));
	if (bLate && Stage == 2 && Clock > LateSay) { LateSay = Clock + 60; UE_LOG(LogDrift, Warning, TEXT("Ładowanie przerwane po %.0f s: shadery i potoki %d, tekstury %d, kształty %d"), Clock, Jobs, Tex, Pages); } if (Stage == 2 && Track && Car && Clock > StageAt + .3) { if (Rays) Rays->Set(1, ECVF_SetByCode); if (!Track->Rehearse(Car, 16)) { Hung = Clock; return false; } /* kilka klatek z kabiny: pierwsze przełączenie w czasie jazdy zatrzymywało obraz */ if (Peeked < 14) { if (!Peeked++) { FDriftQuality::Keep(true); CamWas = Car->GetCam(); Car->SetCam(6); Car->Crumple(true); } if (Peeked == 14) { Car->SetCam(CamWas); Car->Crumple(false); } Hung = Clock; return false; } } if (Stage < 2 || Clock <= FMath::Max(StageAt + 1.2, Hung + .5) || (Idle <= .5 && !bLate)) return false; if (Rays) Rays->Set(1, ECVF_SetByCode); return true;
}
void ADriftGameMode::UpdateTrackRenderMode(bool bPtChanged)
{
	if (!Track) return;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager
		? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bPt = FDriftQuality::PathTracing();
	Track->RenderMode(bPt, FDriftQuality::LeafRays(), Eye);
	if (!bPtChanged) return;
	if (SkyDome) SkyDome->SetVisibleInRayTracing(bPt);
	if (TrackGrade) FDriftGrade::RenderMode(TrackGrade, Car && Car->GetCam() < 4, bPt);
	if (Car) Car->RenderMode(bPt);
}
void ADriftGameMode::Tick(float Dt) {
	// -DriftGpu=12,18: w tych sekundach rozgrzanej gry do dziennika trafia rozpiska pracy karty
	{ static TArray<FString> At; static bool bRead = false; if (!bRead) { bRead = true; FString S; if (FParse::Value(FCommandLine::Get(), TEXT("DriftGpu="), S, false)) S.ParseIntoArray(At, TEXT(",")); } if (At.Num() && GEngine && GetWorld() && GetWorld()->GetTimeSeconds() > FCString::Atod(*At[0])) { At.RemoveAt(0); GEngine->Exec(GetWorld(), TEXT("r.ProfileGPU.ShowUI 0")); GEngine->Exec(GetWorld(), TEXT("profilegpu")); } }
	// przycięcia w zwykłej grze trafiają do dziennika z miejscem i winowajcą, żeby dało się je znaleźć po zgłoszeniu gracza
	if (const double Ms = FApp::GetDeltaTime() * 1000; Ms > 40 && !BenchFor && Car && !Car->bHold && Car->GetRun()) UE_LOG(LogDrift, Display, TEXT("PRZYCIĘCIE %.0f ms w %.1f s: GPU %.1f, gra %.1f, rysowanie %.1f, RHI %.1f, s=%.0f"), Ms, Clock, FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), Car->GetRun()->sim.s);
	Super::Tick(Dt); Clock += FApp::GetDeltaTime(); if (Room) { if (Stage < 9 && Ready()) { Stage = 9; Told(1, TEXT("GOTOWE")); UE_LOG(LogDrift, Display, TEXT("Garaż gotowy po %.1f s"), Clock); UDriftMenu::Get(this)->SceneReady(); Room->Preload(); } return; } if (Car && Car->bHold) { if (!Ready()) return; Car->bHold = false; if (UDriftMenu* M = UDriftMenu::Get(this)) { Told(1, TEXT("GOTOWE")); M->SceneReady(); } Car->bCountdown = !BenchFor && !bCheck && !RecN && TourStep <= 0 && !Tries.Num() && !Crashes.Num() && !FParse::Param(FCommandLine::Get(), TEXT("DriftBot")); Car->Countdown(); UE_LOG(LogDrift, Display, TEXT("Start po %.1f s od wczytania sceny"), Clock); Warm += Clock; } if (bReady && bLog && Clock > LogAt) { LogAt = Clock + 0.5; const drift::Run& R = *Car->GetRun(); const drift::Car& C = R.sim.car; UE_LOG(LogDrift, Display, TEXT("STAN t=%.1f v=%.1f km/h bieg=%d s=%.1f d=%.2f względem drogi=%.1f st. gaz=%.2f hamulec=%.2f kierownica=%.2f powroty=%d"), Clock, C.speed * 3.6, C.gear, R.sim.s, R.sim.proj.d, drift::wrapPi(C.yaw - R.sim.proj.h) / drift::kDeg, C.throttle, C.brake, C.steer, R.returns); }
#if WITH_EDITOR
	if (bReady && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) Warm += FApp::GetDeltaTime(); // pomiary i zdjęcia czekają na prawdziwe materiały: z zastępczymi karta ma o połowę mniej pracy
#endif
	if (bReady && bCheck) { if (Clock > Warm) { if (At != -2) { At = -2; Car->StartReturnTest(); } else if (Car->ReturnTestDone()) FPlatformMisc::RequestExit(false); } } else if (bReady && Crashes.Num()) Crash(); else if (bReady && RecN > 0) Record(); else if (bReady && TourStep > 0) Tour(); else if (bReady && Tries.Num()) Try(); else if (bReady && BenchFor > 0) Bench(Dt);
}
/** Wystawa: modele stają rzędem w poprzek drogi, 16 m przed autem i co 5 m, a dziennik podaje ich rozmiar i materiały. */
void ADriftGameMode::Zoo(const FString& List)
{
	TArray<FString> L; List.ParseIntoArray(L, TEXT(",")); const drift::Simulation& M = Car->GetRun()->sim; float Ahead = 16, Step = 5, Size = 1, Up = 0; FParse::Value(FCommandLine::Get(), TEXT("ZooUp="), Up); FParse::Value(FCommandLine::Get(), TEXT("ZooAhead="), Ahead); FParse::Value(FCommandLine::Get(), TEXT("ZooStep="), Step); FParse::Value(FCommandLine::Get(), TEXT("ZooScale="), Size);
	const FVector At0 = Car->GetActorLocation(), F(FMath::Cos(-M.car.yaw), FMath::Sin(-M.car.yaw), 0), R(-F.Y, F.X, 0);
	for (int32 I = 0; I < L.Num(); I++)
	{
		const FString Path = L[I].Contains(TEXT(".")) ? L[I] : L[I] + TEXT(".") + FPaths::GetBaseFilename(L[I]); UObject* O = StaticLoadObject(UObject::StaticClass(), nullptr, *Path); if (!O) { UE_LOG(LogDrift, Error, TEXT("Wystawa: brak %s"), *Path); continue; }
		AActor* A = GetWorld()->SpawnActor<AActor>(); UMeshComponent* C = nullptr; FBoxSphereBounds B(ForceInit);
		if (UStaticMesh* S = Cast<UStaticMesh>(O)) { UStaticMeshComponent* Q = NewObject<UStaticMeshComponent>(A); Q->SetStaticMesh(S); B = S->GetBounds(); C = Q; } else if (USkeletalMesh* K = Cast<USkeletalMesh>(O)) { USkeletalMeshComponent* Q = NewObject<USkeletalMeshComponent>(A); Q->SetSkeletalMesh(K); B = K->GetBounds(); C = Q; }
		if (!C) { UE_LOG(LogDrift, Error, TEXT("Wystawa: %s to %s, a nie siatka"), *Path, *O->GetClass()->GetName()); continue; }
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision); A->SetRootComponent(C); C->RegisterComponent(); A->SetActorScale3D(FVector(Size)); A->SetActorLocation(At0 + F * Ahead * 100 + R * (I - (L.Num() - 1) * 0.5f) * Step * 100 + FVector(0, 0, Up * 100));
		FString Mats; for (int32 J = 0; J < C->GetNumMaterials(); J++) Mats += (C->GetMaterial(J) ? C->GetMaterial(J)->GetPathName() : TEXT("brak")) + TEXT(" "); UE_LOG(LogDrift, Display, TEXT("Wystawa: %s (%s), rozmiar %.1f x %.1f x %.1f m, materiały: %s"), *O->GetName(), *O->GetClass()->GetName(), B.BoxExtent.X / 50, B.BoxExtent.Y / 50, B.BoxExtent.Z / 50, *Mats);
	}
}
/** Objazd: auto staje co TourStep metrów (-DriftTour=140) albo w podanych miejscach (-DriftPlaces=300,900: wtedy z każdego jest też zdjęcie), 0,5 s na uspokojenie i 0,8 s pomiaru, więc w minutę widać najwolniejsze miejsce całej trasy. */
void ADriftGameMode::Tour()
{
	if (Clock < Warm) return; const double End = Places.Num() ? Places.Last() + 1 : Car->GetRun()->sim.path.finishS; if (TourS < 0) { TourS = Places.Num() ? Places[0] : Car->GetRun()->sim.path.startS; TourT = 0; Car->PlaceAt(TourS); Spots.Add(FVector(TourS, 0, 0)); return; }
	TourT += FApp::GetDeltaTime(); if (TourT > 0.5 && !bTaken) { const float Ms = FApp::GetDeltaTime() * 1000, G = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); Frames.Add(Ms); Gpu.Add(G); Spots.Last().Y += Ms; Spots.Last().Z += 1; }
	if (Places.Num() && TourT > 1.3 && !bTaken) { bTaken = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/%s_%02d.png"), *Say, Spots.Num() - 1), true, false); } if (TourT < (Places.Num() ? 1.6 : 1.3)) return; bTaken = false; TourS = Places.Num() ? (Places.IsValidIndex(Spots.Num()) ? Places[Spots.Num()] : End) : TourS + TourStep; if (TourS < End) { TourT = 0; Car->PlaceAt(TourS); Spots.Add(FVector(TourS, 0, 0)); return; }
	Spots.Sort([](const FVector& A, const FVector& B) { return A.Y / A.Z > B.Y / B.Z; }); FString T; for (int32 I = 0; I < FMath::Min(6, Spots.Num()); I++) T += FString::Printf(TEXT(" s=%.0f: %.1f FPS;"), Spots[I].X, 1000 * Spots[I].Z / Spots[I].Y); UE_LOG(LogDrift, Display, TEXT("Objazd: %d miejsc, najwolniejsze:%s"), Spots.Num(), *T); Report(); TourStep = 0; FPlatformMisc::RequestExit(false);
}
/** Nagranie klatka po klatce ze stałym krokiem czasu: -DriftRec=60 zapisuje 60 zdjęć, co RecSkip klatek. Bez -DriftBot i -DriftPilot auto i kamera stoją, więc widać sam ruch otoczenia. */
void ADriftGameMode::Record()
{
	if (Clock < Warm) return; if (RecI < 0) { if (At >= 0) Car->PlaceAt(At); { FString Q; Car->bFreeze = !FParse::Param(FCommandLine::Get(), TEXT("DriftBot")) && !FParse::Value(FCommandLine::Get(), TEXT("DriftPilot="), Q, false); } GetWorldSettings()->MaxUndilatedFrameTime = float(1 / RecFps); /* zapis zdjęcia trwa dłużej niż klatka, ale czas świata idzie równo */ }
	const int32 I = RecI++ - 90; if (I >= 0 && I % RecSkip == 0) { if (I / RecSkip >= RecN) { RecN = 0; FPlatformMisc::RequestExit(false); return; } FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/rec/%s_%03d.png"), *Say, I / RecSkip), false, false); if (Car->GetFx()) UE_LOG(LogDrift, Display, TEXT("Klatka %d, s=%.0f, %.0f km/h, kąt %.0f st.: %s"), I / RecSkip, Car->GetRun()->sim.s, Car->GetRun()->sim.car.speed * 3.6, Car->GetRun()->score.angle / drift::kDeg, *Car->GetFx()->Tally()); }
}
/** Uderzenia: -DriftCrash="s,d,obrót w st.,km/h[,kamera wzdłuż,w bok,w górę[,1 = kamera jedzie z autem: przód, prawo, góra]] albo z -DriftLook="wzdłuż,w bok,w górę" kamera patrzy stale w jedno miejsce|..." wypuszcza auto bez kierowcy i robi zdjęcia w klatkach z -DriftWhen (60 na sekundę, stały krok). */
void ADriftGameMode::Crash()
{
	if (Clock < Warm) return; if (CrashF < 0) { Car->bStep = true; GetWorldSettings()->MaxUndilatedFrameTime = 1.f / 60; FApp::SetUseFixedTimeStep(true); FApp::SetFixedDeltaTime(1 / 60.); if (CrashN >= Crashes.Num()) { Crashes.Reset(); FPlatformMisc::RequestExit(false); return; } TArray<FString> L; Crashes[CrashN].ParseIntoArray(L, TEXT(",")); const auto V = [&L](int32 I) { return L.IsValidIndex(I) ? FCString::Atod(*L[I]) : 0.; }; Car->Launch(V(0), V(1), FMath::DegreesToRadians(V(2)), V(3) / 3.6, FVector(V(4), V(5), V(6)), V(7) > 0); CrashF = 0; return; }
	CrashF++; TArray<FString> Arg; Crashes[CrashN].ParseIntoArray(Arg, TEXT(",")); const double Go = Arg.IsValidIndex(9) ? FCString::Atod(*Arg[9]) : 0; const int32 At0 = When.Last() - (Go > 0 ? int32(Go * 60) : 30); if (Go > 0 && CrashF > At0 && (CrashF - At0) % 120 == 0) { const drift::Run& R = *Car->GetRun(); UE_LOG(LogDrift, Display, TEXT("Pełny gaz %d, po %d s: %.1f km/h, przejechane %.1f m, z osi %.2f m, moc x%.3f, opór x%.2f, zbieżność %.2f st., przyczepność %.2f %.2f %.2f %.2f, zużycie %.2f"), CrashN, (CrashF - At0) / 60, R.sim.car.speed * 3.6, R.sim.s - FCString::Atod(*Arg[8]), R.sim.proj.d, R.dmg.power, R.dmg.drag, FMath::RadiansToDegrees(R.dmg.toe), R.dmg.grip[0], R.dmg.grip[1], R.dmg.grip[2], R.dmg.grip[3], R.dmg.Worn()); }
	if (CrashF == 1 && Arg.IsValidIndex(11)) Car->Drill = FCString::Atod(*Arg[11]); if (Arg.IsValidIndex(12) && CrashF == FCString::Atoi(*Arg[12])) Car->Backfire(); if (CrashF == 1 && Arg.IsValidIndex(10)) Car->SetLevel(FCString::Atoi(*Arg[10])); if (CrashF == At0 && Car->bRide) { Car->PlaceAt(Arg.IsValidIndex(8) ? FCString::Atod(*Arg[8]) : 2300, 0, 0); Car->bFull = Go > 0; } // ostatnie zdjęcie na czystej drodze, żeby było widać blachę
	{ bool bShot = false; for (int32 I = 0; I < 6; I++) bShot |= When.Contains(CrashF - I); if (!bShot) { const float G = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); CrashGpu = FMath::Max(CrashGpu, G); GpuSum += G; GpuN++; GpuRow += G; if (++GpuK == 20) { GpuText += FString::Printf(TEXT(" %.1f"), GpuRow / 20); GpuRow = 0; GpuK = 0; } } } if (const float Ms = FPlatformTime::ToMilliseconds(GGameThreadTime); !When.Contains(CrashF - 1) && !When.Contains(CrashF - 2)) { CrashMs = FMath::Max(CrashMs, Ms); if (Ms > 25) UE_LOG(LogDrift, Display, TEXT("Długa klatka: uderzenie %d, klatka %d, %.1f ms"), CrashN, CrashF, Ms); } if (When.Contains(CrashF) && Car->GetFx()) UE_LOG(LogDrift, Display, TEXT("Uderzenie %d, klatka %d: %s"), CrashN, CrashF, *Car->GetFx()->Tally()); if (When.Contains(CrashF)) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/%s_%02d%c.png"), *Say, CrashN, TCHAR('a' + When.Find(CrashF))), true, false);
	if (CrashF < When.Last() + 3) return; const drift::Run& R = *Car->GetRun(); const drift::Scenery& Q = *Car->GetRoad(); const drift::Damage& D = R.dmg; int32 Bent = 0; for (const auto& O : Q.rails) Bent += O->touched; UE_LOG(LogDrift, Display, TEXT("Uderzenie %d (%s): prędkość %.1f km/h, poza drogą %d, pogiętych siatek band %d, przebić %d, zabranych przedmiotów %d, brył %d, uszkodzenia przód %.2f tył %.2f lewy %.2f prawy %.2f, najdłuższa praca gry %.1f ms, karta średnio %.1f, najwięcej %.1f ms"), CrashN, *Crashes[CrashN], R.sim.car.speed * 3.6, R.sim.off ? 1 : 0, Bent, Q.broken, Q.knocked, int32(Q.bodies.size()), D.front, D.rear, D.left, D.right, CrashMs, GpuSum / FMath::Max(1, GpuN), CrashGpu); UE_LOG(LogDrift, Display, TEXT("Karta %d, średnio co 20 klatek:%s ms"), CrashN, *GpuText); GpuText.Reset(); GpuRow = 0; GpuK = 0; CrashMs = CrashGpu = GpuSum = 0; GpuN = 0; CrashN++; CrashF = -1;
}
/** Próby obrazu: -DriftTry="polecenie,polecenie|polecenie|..." daje po jednym zdjęciu na zestaw poleceń konsoli, bez ponownego uruchamiania. */
void ADriftGameMode::Try()
{
	static double Sum = 0; static int32 Num = 0; if (Clock < Warm) return; if (TryAt > 0 && !bTaken && Clock - TryAt > ShotEvery * .35) { Sum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); Num++; } if (TryAt == 0) { TryAt = Clock; if (At >= 0 && TryN) Car->PlaceAt(At); // auto bez kierowcy powoli się stacza
		 if (TryN >= Tries.Num()) { Tries.Empty(); FPlatformMisc::RequestExit(false); return; } TArray<FString> C; Tries[TryN].ParseIntoArray(C, TEXT(",")); for (const FString& Q : C) GEngine->Exec(GetWorld(), *Q); return; }
	if (!bTaken && Clock - TryAt > ShotEvery) { bTaken = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/%s_%02d.png"), *Say, TryN), true, false); } else if (bTaken && Clock - TryAt > ShotEvery + 0.4) { UE_LOG(LogDrift, Display, TEXT("Próba %d: %s, GPU %.2f ms"), TryN, *Tries[TryN], Sum / FMath::Max(1, Num)); Sum = Num = 0; bTaken = false; TryAt = 0; TryN++; }
}
void ADriftGameMode::Bench(float Dt)
{
	// rozgrzewka: pierwsze sekundy kompilują stany potoku i wczytują tekstury, więc nie wchodzą do wyniku
	Since += FApp::GetDeltaTime(); if (bShots && Since >= NextShot) { NextShot += ShotEvery; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Bench/%s_%02d.png"), *Say, Shot++), true, false); return; }
	if (Since < Warm) return; Frames.Add(FApp::GetDeltaTime() * 1000); Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); Shown += FDriftQuality::Shown(); if (const float Ms = Frames.Last(); Ms > 1000.f / 60) UE_LOG(LogDrift, Display, TEXT("WOLNA klatka %.1f ms w %.2f s: GPU %.1f, gra %.1f, rysowanie %.1f, RHI %.1f, s=%.0f, powroty %d"), Ms, Clock, Gpu.Last(), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), Car->GetRun()->sim.s, Car->GetRun()->returns); if (Since >= Warm + BenchFor) { Report(); BenchFor = 0; FPlatformMisc::RequestExit(false); }
}
void ADriftGameMode::Report()
{
	const auto Stat = [](TArray<float> A) { A.Sort(); double Sum = 0; for (float V : A) Sum += V; const auto Q = [&A](double P) { return A[FMath::Clamp(int32(P * (A.Num() - 1)), 0, A.Num() - 1)]; }; const int32 N = FMath::Max(1, A.Num() / 100); double Low = 0; for (int32 I = 0; I < N; I++) Low += A[A.Num() - 1 - I]; return FString::Printf(TEXT("{\"avg\":%.3f,\"p50\":%.3f,\"p95\":%.3f,\"p99\":%.3f,\"max\":%.3f,\"worst1pct\":%.3f}"), Sum / A.Num(), Q(.5), Q(.95), Q(.99), A.Last(), Low / N); };
	double Sum = 0; int32 Slow = 0; for (float V : Frames) { Sum += V; Slow += V > 1000.f / 60; } FIntPoint R(0, 0); if (GEngine && GEngine->GameViewport) { FVector2D V; GEngine->GameViewport->GetViewportSize(V); R = FIntPoint(V.X, V.Y); } FTextureMemoryStats M; RHIGetTextureMemoryStats(M); const auto Num = [](const TCHAR* N) { const IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); return C ? C->GetFloat() : -1.f; };
	const FString J = FString::Printf(TEXT("{\"width\":%d,\"height\":%d,\"screenPercentage\":%.1f,\"dlss\":%.0f,\"frames\":%d,\"seconds\":%.1f,\"fps\":%.1f,\"below60pct\":%.2f,\"frameMs\":%s,\"gpuMs\":%s,\"hwrt\":%.0f,\"s\":%.0f,\"steps\":%lld,\"returns\":%d,\"textureMB\":%lld,\"shownFps\":%.1f,\"gpu\":\"%s\"}\n"), R.X, R.Y, Num(TEXT("r.ScreenPercentage")), FModuleManager::Get().IsModuleLoaded(TEXT("DLSS")) ? Num(TEXT("r.NGX.DLSS.Enable")) : 0.f /* samo ustawienie istnieje także wtedy, gdy wtyczka się nie uruchomiła */, Frames.Num(), Sum / 1000, Frames.Num() * 1000.0 / Sum, 100.0 * Slow / Frames.Num(), *Stat(Frames), *Stat(Gpu), Num(TEXT("r.Lumen.HardwareRayTracing")), Car->GetRun()->sim.s, Car->Steps, Car->GetRun()->returns, M.StreamingMemorySize >> 20, Shown * 1000.0 / Sum, *GRHIAdapterName);
	FFileHelper::SaveStringToFile(J, *(FPaths::ProjectSavedDir() / TEXT("Bench") / Say + TEXT(".json"))); UE_LOG(LogDrift, Display, TEXT("POMIAR %s"), *J);
}
/** Podgląd HUD-u ze stałymi wartościami do porównania z wzorcem: idle, drift, count, wrong, load. */
static TAutoConsoleVariable<FString> CVarHud(TEXT("drift.Hud"), TEXT(""), TEXT("Podgląd HUD-u: idle, drift, count, wrong, load"));
void ADriftHud::BeginPlay() { Super::BeginPlay(); GAreScreenMessagesEnabled = false; if (GEngine && GEngine->GameViewport) { SAssignNew(View, SDriftHud); if (UDriftMenu::Get(this)) View->SetVisibility(EVisibility::Collapsed); /* wczytywanie pokazuje strona menu */ GEngine->GameViewport->AddViewportWidgetContent(View.ToSharedRef(), 5); } }
void ADriftHud::EndPlay(const EEndPlayReason::Type Why) { if (View && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(View.ToSharedRef()); View.Reset(); Super::EndPlay(Why); }
void ADriftHud::Tick(float Dt)
{
	Super::Tick(Dt); if (!View || !Car || !Car->GetRun()) return; const UDriftMenu* Menu = UDriftMenu::Get(this); View->SetVisibility(Menu && (Menu->Shown() || Car->bHold) ? EVisibility::Collapsed : EVisibility::HitTestInvisible); if (!bTrack) { bTrack = true; View->SetTrack(Car->GetRun()->sim.path); }
	static FString Demo; if (const FString K = CVarHud.GetValueOnGameThread(); K != Demo) { Demo = K; View->Demo(K); }
	for (const FHudEvent& E : Car->Events) View->Event(E); Car->Events.Reset(); FHudState S = Car->Hud(); if (S.bLoading) { S.Loaded = FMath::Clamp(Car->Loaded, 0.f, 1.f); S.LoadText = Car->LoadText; 
		// opisy tras z src/track/tracks.js, tłumaczy je słownik gry
		static const TCHAR* const Blurbs[][2] = {{TEXT("AKIYAMA"), TEXT("Serpentyny, bariery i złote światło. Najlepsze miejsce, by nauczyć się driftu.")}, {TEXT("NEON"), TEXT("Mokry asfalt, kałuże i odbicia neonów. Przyczepność znika szybciej, niż myślisz.")}, {TEXT("ALPINE"), TEXT("Najdłuższa i najtrudniejsza. Nawroty nad przepaścią, mosty i mgła.")}, {TEXT("RED"), TEXT("Szybkie, długie łuki i suchy asfalt. Dużo miejsca, żeby pojechać bokiem na wysokim biegu.")}, {TEXT("TSUYU"), TEXT("Ulewa w środku dnia. W kałużach przy dużej prędkości opony na chwilę tracą kontakt z drogą.")}, {TEXT("FROSTBITE"), TEXT("Ubity śnieg i lód. Auto płynie, droga hamowania rośnie dwukrotnie, a zaspy łagodnie przyjmują błędy.")}, {TEXT("MUD"), TEXT("Rozjeżdżone błoto i koleiny. Trzymaj gaz, bo grząskie podłoże od razu odbiera prędkość.")}, {TEXT("ENDLESS"), TEXT("Proceduralna trasa z rosnącym poziomem trudności.")}};
		for (const auto& B : Blurbs) if (S.Track.StartsWith(B[0])) S.Blurb = B[1];
 }
	// licznik jak w oryginale: klatki na sekundę, rozdzielczość liczona i wyświetlana, poziom jakości
	static const bool bAsk = FParse::Param(FCommandLine::Get(), TEXT("DriftFps")); static double Ema = 16, Since = 1; static FString Line; Ema += (FApp::GetDeltaTime() * 1000 - Ema) * .06; Since += FApp::GetDeltaTime();
	if (bAsk || (Menu && Menu->Set().bFps))
	{
		if (Since > .4)
		{
			Since = 0; const auto Num = [](const TCHAR* N) { const IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); return C ? C->GetFloat() : 0.f; }; FVector2D V(1920, 1200); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(V); const double K = FMath::Max(1.f, Num(TEXT("r.ScreenPercentage"))) / 100;
			const int32 Real = FMath::RoundToInt32(1000 / FMath::Max(1., Ema)), Gen = FDriftQuality::Shown() - 1; Line = FString::Printf(TEXT("%d FPS"), Real * (Gen + 1)); if (Gen) Line += FString::Printf(TEXT(" (%d + Frame Gen)"), Real); Line += FString::Printf(TEXT("  %d×%d"), FMath::RoundToInt32(V.X * K), FMath::RoundToInt32(V.Y * K)); if (K < .995) Line += FString::Printf(TEXT("  (%d×%d)"), int32(V.X), int32(V.Y));
			if (Menu) Line += TEXT("  ") + Menu->Set().Quality; if (GEngine && GEngine->GameViewport && GEngine->GameViewport->EngineShowFlags.PathTracing) Line += TEXT(" + PATH TRACING");
		}
		S.Fps = Line;
	}
	View->Feed(S, Dt);
}
