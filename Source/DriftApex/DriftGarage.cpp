#include "DriftGarage.h"
#include "DriftGrade.h"
#include "Components/RectLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DriftSynth.h"
#include "Drift/Maths.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
using drift::damp;
ADriftGarage::ADriftGarage() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); Model = CreateDefaultSubobject<UDriftModel>(TEXT("Model")); Model->SetupAttachment(RootComponent); Cam = CreateDefaultSubobject<UDriftLens>(TEXT("Camera")); Cam->SetupAttachment(RootComponent); Cam->bConstrainAspectRatio = false; }
bool ADriftGarage::Build()
{
	bool bAll = true; for (const TCHAR* N : {TEXT("room"), TEXT("floor"), TEXT("frame"), TEXT("door"), TEXT("lamps"), TEXT("tubes"), TEXT("cabinets"), TEXT("bench"), TEXT("wall"), TEXT("tyres"), TEXT("chests"), TEXT("barrels"), TEXT("sign"), TEXT("signside"), TEXT("strips")})
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/garage/%s.%s"), N, N)); if (!M) { UE_LOG(LogDrift, Error, TEXT("Garaż: brak siatki %s"), N); bAll = false; continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); const FString K(N); if (K == TEXT("tubes") || K == TEXT("sign") || K == TEXT("strips") || K == TEXT("lamps")) C->SetCastShadow(false);
		C->RegisterComponent();
	}
	Lights(); Synth = NewObject<UDriftSynth>(this); Synth->SetupAttachment(RootComponent); Synth->bAllowSpatialization = false; Synth->RegisterComponent(); Synth->Start(); if (drift::Sound* A = Synth->Get()) { A->StopCar(); A->Active(true); A->Music(true); A->Intensity(.5); }
	return bAll;
}
void ADriftGarage::Preload()
{
	TArray<FSoftObjectPath> L; for (const auto& C : drift::Cars()) if (const FString N = UTF8_TO_TCHAR(C.id.c_str()); N != Model->Id) UDriftModel::Assets(N, L); const double T = FPlatformTime::Seconds(); Ahead = UAssetManager::GetStreamableManager().RequestAsyncLoad(L, FStreamableDelegate::CreateLambda([T, N = L.Num()] { UE_LOG(LogDrift, Display, TEXT("Garaż: %d części pozostałych aut wczytane w tle w %.1f s"), N, FPlatformTime::Seconds() - T); }));
}
void ADriftGarage::Lights()
{
	using namespace DriftSpace; const auto Put = [this](ULocalLightComponent* L, const FVector& P, const FVector& To, const TCHAR* Hex, double Candela, double Reach) { L->SetMobility(EComponentMobility::Movable); L->SetupAttachment(RootComponent); L->SetRelativeLocationAndRotation(P, (To - P).Rotation()); L->IntensityUnits = ELightUnits::Candelas; L->Intensity = Candela; L->SetLightFColor(FColor::FromHex(Hex)); L->AttenuationRadius = Reach * 100; L->SetVolumetricScatteringIntensity(0); L->RegisterComponent(); };
	// światło kluczowe i wypełniające z oryginału; kąt w three.js to połowa rozwarcia, a półcień liczy się od środka stożka
	USpotLightComponent* K = NewObject<USpotLightComponent>(this); K->OuterConeAngle = 43; K->InnerConeAngle = 13; K->SourceRadius = 14; K->SpecularScale = .5f; Put(K, Pos(2.6, 5.35, 3.6), Pos(0, 0, 0), TEXT("fff3e2"), 105, 22);
	USpotLightComponent* K2 = NewObject<USpotLightComponent>(this); K2->OuterConeAngle = 46; K2->InnerConeAngle = 10; K2->SourceRadius = 14; K2->SpecularScale = .5f; Put(K2, Pos(-4, 5.3, -2.6), Pos(0, 0, 0), TEXT("ffe9d0"), 56, 20);
	UPointLightComponent* Rim = NewObject<UPointLightComponent>(this); Rim->SourceRadius = 6; Put(Rim, Pos(-3.5, 2.7, -5.2), Pos(0, 0, 0), TEXT("ff7a45"), 7, 12);
	// świetlówki: same rury odbijają się w lakierze jako siatka, więc światła dają tylko oświetlenie rozproszone
	for (int32 I = -2; I <= 2; I++) { URectLightComponent* R = NewObject<URectLightComponent>(this); R->SourceWidth = 55; R->SourceHeight = 900; R->BarnDoorAngle = 88; R->BarnDoorLength = 0; R->SpecularScale = 0; Put(R, Pos(I * 2.6, 4.97, 0), Pos(I * 2.6, 0, 0), TEXT("fff4e6"), 54, 18); }
	// listwy świetlne na ścianach poza kadrem: moc wynika z ich jasności i powierzchni (6,5 cd/m² razy długość razy 0,34 m)
	for (const auto& [P, To, W] : {MakeTuple(Pos(0, 2.9, 8.6), Pos(0, 2.9, 0), 13.), MakeTuple(Pos(10.7, 2.9, 1.5), Pos(0, 2.9, 1.5), 10.4), MakeTuple(Pos(-8.7, 2.9, 5.4), Pos(0, 2.9, 5.4), 6.)}) { URectLightComponent* R = NewObject<URectLightComponent>(this); R->SourceWidth = W * 100; R->SourceHeight = 34; R->BarnDoorAngle = 88; R->BarnDoorLength = 0; R->SpecularScale = 0; R->SetCastShadows(false); Put(R, P, To, TEXT("fff6ea"), 6.5 * W * .34, 20); }
	UPointLightComponent* S = NewObject<UPointLightComponent>(this); S->SpecularScale = 0; S->SetCastShadows(false); S->SourceLength = 380; Put(S, Pos(0, 4.7, -6.9), Pos(1, 4.7, -6.9), TEXT("ffe2d0"), 1.4, 5); // poświata szyldu na cegłach
	Post = FDriftGrade::Of(TEXT("garage")).Make(GetWorld()); FPostProcessSettings& P = Post->Settings;
	P.bOverride_LumenReflectionQuality = true; P.LumenReflectionQuality = 2; P.bOverride_LumenFinalGatherQuality = true; P.LumenFinalGatherQuality = 2; P.bOverride_LumenMaxReflectionBounces = true; P.LumenMaxReflectionBounces = 2; P.bOverride_bMegaLights = true; P.bMegaLights = true; /* 11 świateł z cieniami w stałym czasie: 93 zamiast 74 FPS */ P.bOverride_LumenRayLightingMode = true; P.LumenRayLightingMode = ELumenRayLightingModeOverride::HitLightingForReflections; // lakier i posadzka odbijają panele oraz auto z pełnym światłem
}
void ADriftGarage::Blur(double K) { if (Post) Post->Settings.MotionBlurAmount = K; }
void ADriftGarage::Set(const FDriftLook& L, const FString& Shot) { Focus = Shot; const double T = FPlatformTime::Seconds(); const FString Was = Model->Id; if (!Model->Dress(L)) UE_LOG(LogDrift, Error, TEXT("Garaż: nie udało się pokazać auta %s"), *L.Car); if (Was != Model->Id) UE_LOG(LogDrift, Display, TEXT("Garaż: auto %s, wczytane w %.0f ms"), *Model->Id, (FPlatformTime::Seconds() - T) * 1000); Model->Stand(Yaw, .42, .3, 1); }
double ADriftGarage::Aspect() const { if (const APlayerController* P = GetWorld()->GetFirstPlayerController()) { int32 X = 0, Y = 0; P->GetViewportSize(X, Y); if (X > 0 && Y > 0) return double(X) / Y; } return 1.6; }
void ADriftGarage::Aim(double Dt, bool bSnap)
{
	const double As = Aspect(), Wide = FMath::Min(1., As / 1.6), K = 1 / Wide, S = std::sin(Clock * .13); const bool bMenu = Focus == TEXT("menu"), bRims = Focus == TEXT("rims"); const double P[4] = {bMenu ? 4.4 + S * .5 : bRims ? 3.4 : 4.6 + S * .2, bMenu ? 1.15 + std::sin(Clock * .09) * .25 : bRims ? .75 : 1.75, bMenu ? 7.6 : bRims ? 4.2 : 7.4, bMenu || !bRims ? .55 : .45};
	const auto D = [&](double& V, double To, double R) { V = bSnap ? To : damp(V, To, R, Dt); }; D(At.X, P[0] * K, 2.2); D(At.Y, P[1] * FMath::Lerp(1., K, .5), 2.2); D(At.Z, P[2] * K, 2.2); D(LookY, P[3], 3);
	const FVector E = DriftSpace::Pos(At.X, At.Y, At.Z), To = DriftSpace::Pos(0, LookY, 0); Cam->SetWorldLocationAndRotation(E, (To - E).Rotation()); Cam->SetFieldOfView(2 * std::atan(std::tan(15 * drift::kDeg) * As) / drift::kDeg); const double Off = (bMenu ? -.17 : bRims ? -.12 : -.14) * Wide; Cam->Shift.X = 2 * Off; Cam->Shift.Y = -.08; if (Post) FDriftGrade::Focus(Post->Settings, (To - E).Size() - (bRims ? 95 : 130), bRims ? 1.2 : 1.6); if (bSnap) Cam->NotifyCameraCut();
}
void ADriftGarage::Tick(float Dt) { Super::Tick(Dt); const double D = FMath::Min(Dt, .1f); Clock += D; Idle += D; Yaw += Spin * D * 9; Spin *= std::exp(-D * 6); if (Idle > 2.5) Yaw += D * (Focus == TEXT("menu") ? .035 : .14); Model->Stand(Yaw, .42, .3, 1); Aim(D, bFirst); bFirst = false; }
