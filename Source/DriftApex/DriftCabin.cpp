#include "DriftCabin.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DriftQuality.h"
#include "DriftDraw.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "DriftModel.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
using namespace drift;
// Obliczenia idą w układzie gry (metry, y do góry): wzory iloczynu i obrotu są te same w obu układach, a zamiana następuje dopiero przy ustawianiu części.
static TAutoConsoleVariable<int32> CVarMirror(TEXT("drift.Mirror"), 2, TEXT("Lusterka w kabinie: 0 bez obrazu, 1 w każdej klatce, 2 co drugą"));
static FQuat Spin(double X, double Y, double Z, double A) { return FQuat(FVector(X, Y, Z), A); }
static constexpr double Dial0 = .75, Dial1 = 5.53;
static double Needle(double V) { return -mix(Dial0, Dial1, clampd(V, 0, 1)); }
UDriftCabin::UDriftCabin() { PrimaryComponentTick.bCanEverTick = false; }
static TSharedPtr<FJsonObject> Read(const FString& Car) { FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/kabina_") + Car + TEXT(".json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J)) return nullptr; return J; }
void UDriftCabin::Assets(const FString& Car, TArray<FSoftObjectPath>& Out)
{
	const TSharedPtr<FJsonObject> J = Read(Car); if (!J) return; for (const auto& V : J->GetArrayField(TEXT("parts"))) { const FString N = V->AsObject()->GetStringField(TEXT("name")); Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Drift/cab_%s/%s.%s"), *Car, *N, *N))); } Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Drift/Textures/T_cab_%s.T_cab_%s"), *Car, *Car)));
}
bool UDriftCabin::Dress(UDriftModel* M, const Theme& T, const FLinearColor& InSky)
{
	Model = M; bNight = T.night; Sky = InSky; const FString& Car = M->Id; const TSharedPtr<FJsonObject> J = Read(Car); if (!J) { UE_LOG(LogDrift, Error, TEXT("Brak opisu kabiny %s: uruchom Tools/kabina.sh"), *Car); return false; }
	const auto Vec = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K) { const auto& A = O->GetArrayField(K); return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); }; Zo = J->GetNumberField(TEXT("zo")); RMax = J->GetNumberField(TEXT("rmax")); VMax = J->GetNumberField(TEXT("vmax")); Sx = J->GetNumberField(TEXT("sx")); EyeShell = Vec(J, TEXT("eye")); Eye = EyeShell; ShiftAt = Vec(J, TEXT("shift")); BrakeAt = Vec(J, TEXT("brake")); Col = Vec(J->GetObjectField(TEXT("col")), TEXT("p")); ColX = J->GetObjectField(TEXT("col"))->GetNumberField(TEXT("rx"));
	for (const auto& [K, V] : J->GetObjectField(TEXT("rest"))->Values) { const TSharedPtr<FJsonObject> O = V->AsObject(); FRest R; R.P = Vec(O, TEXT("p")); R.At = Vec(O, TEXT("at")); const auto& Q = O->GetArrayField(TEXT("q")); R.Q = FQuat(Q[0]->AsNumber(), Q[1]->AsNumber(), Q[2]->AsNumber(), Q[3]->AsNumber()); Rest.Add(FName(*FString(K)), R); }
	{ int32 I = 0; for (const auto& V : J->GetArrayField(TEXT("wipers"))) if (I < 2) { const TSharedPtr<FJsonObject> O = V->AsObject(); FWiper& W = Wipers[I++]; W.A0 = O->GetNumberField(TEXT("a0")); W.A1 = O->GetNumberField(TEXT("a1")); W.P = Vec(O, TEXT("P")); W.E1 = Vec(O, TEXT("e1")); W.E2 = Vec(O, TEXT("e2")); for (const auto& Q : O->GetArrayField(TEXT("lift"))) W.Lift.Add(Q->AsNumber()); } }
	const auto Mat = [](const TCHAR* N) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Drift/Materials/M_%s.M_%s"), N, N)); }; UTexture2D* Atlas = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Drift/Textures/T_cab_%s.T_cab_%s"), *Car, *Car)); UMaterialInstanceDynamic* Main = UMaterialInstanceDynamic::Create(Mat(TEXT("cabin")), this); if (Atlas) Main->SetTextureParameterValue(TEXT("AtlasT"), Atlas); Dials = {Main};
	View = NewObject<UTextureRenderTarget2D>(this); View->ClearColor = FLinearColor::Black; View->InitCustomFormat(768, 192, PF_FloatRGBA, true); View->Filter = TF_Bilinear; UMaterialInstanceDynamic* Gl = UMaterialInstanceDynamic::Create(Mat(TEXT("cabmir")), this); Gl->SetTextureParameterValue(TEXT("ViewT"), View); Glass = {Gl}; for (int32 I = 0; I < 2; I++) HandM[I] = UMaterialInstanceDynamic::Create(Mat(TEXT("cabhand")), this);
	const auto Add = [&](const FName& Key, UStaticMesh* S, UMaterialInterface* X, bool bShadow) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner()); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(M->Shell); C->SetStaticMesh(S); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->SetCastShadow(bShadow); C->SetMaterial(0, X); C->SetLightingChannels(true, true, false); C->RegisterComponent(); Parts.Add(Key, C); };
	bool bAll = true; for (const auto& V : J->GetArrayField(TEXT("parts"))) { const TSharedPtr<FJsonObject> O = V->AsObject(); const FString N = O->GetStringField(TEXT("name")), Nd = O->GetStringField(TEXT("node")); const bool bMir = O->GetNumberField(TEXT("mir")) > 0; UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/cab_%s/%s.%s"), *Car, *N, *N)); if (!S) { UE_LOG(LogDrift, Error, TEXT("Brak części kabiny %s/%s"), *Car, *N); bAll = false; continue; } Add(FName(*(bMir && Nd == TEXT("still") ? FString(TEXT("mirror")) : Nd)), S, bMir ? Gl : Nd == TEXT("hand0") ? HandM[0].Get() : Nd == TEXT("hand1") ? HandM[1].Get() : Main, !bMir); }
	if (UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/auto_%s/body_glass.body_glass"), *Car))) { Pane = UMaterialInstanceDynamic::Create(Mat(TEXT("cabpane")), this); for (UMaterialInstanceDynamic* D : {Pane.Get(), Model->Glazing()}) if (D) for (int32 I = 0; I < 2; I++) { const auto L = [](const FVector& V, double W) { return FLinearColor(V.X, V.Y, V.Z, W); }; D->SetVectorParameterValue(I ? TEXT("P1") : TEXT("P0"), L(Wipers[I].P, Zo)); D->SetVectorParameterValue(I ? TEXT("A1") : TEXT("A0"), L(Wipers[I].E1, 0)); D->SetVectorParameterValue(I ? TEXT("B1") : TEXT("B0"), L(Wipers[I].E2, 0)); } Add(TEXT("pane"), S, Pane, false); Parts[TEXT("pane")]->SetTranslucentSortPriority(5); }
	Hands[0] = FHand(); Hands[1] = FHand(); Hands[1].S = -1; for (FHand& H : Hands) H.F = FVector(H.S * .25, -.5, -.83); bShown = true; bFirst = true; M->OwnWipers();
	{
		// odbicia między ciemnymi powierzchniami tuż przy oku są za drobne dla Lumena, więc wnętrze ma własne miękkie światło; kanał 1 mają tylko części kabiny i blacha od środka
		const float L = Sky.GetLuminance(); const FLinearColor Tint = Sky / FMath::Max(L, 1e-4f); const auto Set = [&](ULocalLightComponent* P, const FVector& At, const FVector& To, double I) { P->SetMobility(EComponentMobility::Movable); P->SetupAttachment(M->Shell); P->SetRelativeLocationAndRotation(At, (To - At).Rotation()); P->SetIntensityUnits(ELightUnits::Candelas); P->SetIntensity(float(I)); P->SetLightColor(Tint); P->SetAttenuationRadius(260); P->SetCastShadows(false); P->SetAffectTranslucentLighting(false); P->SetLightingChannels(false, true, false); P->SetSpecularScale(.35f); P->SetVolumetricScatteringIntensity(0); P->bAffectReflection = false; P->bAffectGlobalIllumination = false; P->RegisterComponent(); Fill.Add(P); };
		URectLightComponent* R = NewObject<URectLightComponent>(GetOwner()); R->SetSourceWidth(120); R->SetSourceHeight(42); R->SetBarnDoorLength(0); Set(R, DriftSpace::Pos(0, EyeShell.Y + .05, EyeShell.Z + .95 + Zo), DriftSpace::Pos(0, EyeShell.Y - .25, EyeShell.Z + Zo), L * .50 * 1.9); UPointLightComponent* P = NewObject<UPointLightComponent>(GetOwner()); P->SetSourceRadius(22); Set(P, DriftSpace::Pos(.05, EyeShell.Y - .42, EyeShell.Z + .25 + Zo), DriftSpace::Pos(0, 2, 0), L * .42);
	}
	Back = NewObject<USceneCaptureComponent2D>(GetOwner()); Back->SetupAttachment(M); Back->TextureTarget = View; Back->CaptureSource = SCS_SceneColorHDRNoAlpha; Back->bCaptureEveryFrame = false; Back->bCaptureOnMovement = false; Back->bAlwaysPersistRenderingState = true; Back->FOVAngle = float(2 * std::atan(4 * std::tan(9.5 * kDeg)) / kDeg); Back->MaxViewDistanceOverride = 25000; Back->HiddenActors.Add(GetOwner()); Back->bUseRayTracingIfEnabled = false;
	{ const FVector A = DriftSpace::Pos(0, 1.12, M->Zr - .1), B = DriftSpace::Pos(0, .55, M->Zr - 20.1); Back->SetRelativeLocationAndRotation(A, (B - A).Rotation()); } Back->RegisterComponent();
	{ /* dopiero po rejestracji: silnik przywraca wtedy ustawienia domyślne */ FEngineShowFlags& F = Back->ShowFlags; F.SetLumenGlobalIllumination(false); F.SetLumenReflections(false); F.SetVolumetricFog(false); F.SetMotionBlur(false); F.SetBloom(false); F.SetAmbientOcclusion(false); F.SetScreenSpaceReflections(false); F.SetContactShadows(false); F.SetPathTracing(false); F.SetPostProcessing(false); F.SetAntiAliasing(false); F.SetTemporalAA(false); if (T.rain) F.SetDynamicShadows(false); /* w deszczu nie ma ostrych cieni, a kosztują połowę obrazu lusterka */ if (FString Q; FParse::Value(FCommandLine::Get(), TEXT("DriftMirOff="), Q, false)) { TArray<FString> L; Q.ParseIntoArray(L, TEXT(",")); for (const FString& N : L) { const int32 I = FEngineShowFlags::FindIndexByName(*N); if (I != INDEX_NONE) F.SetSingleFlag(I, false); else UE_LOG(LogDrift, Warning, TEXT("Lusterko: nieznana cecha %s"), *N); } } FParse::Value(FCommandLine::Get(), TEXT("DriftMirFar="), Back->MaxViewDistanceOverride); }
	return bAll;
}
void UDriftCabin::Turn(const TCHAR* Name, const FQuat& Local, const FVector& Extra)
{
	const TObjectPtr<UStaticMeshComponent>* C = Parts.Find(Name); const FRest* R = Rest.Find(Name); if (!C || !R) return; const FVector P = R->P + R->Q.RotateVector(R->At + Extra); const FQuat G = R->Q * Local, Q(-G.Z, G.X, -G.Y, G.W); (*C)->SetRelativeLocationAndRotation(DriftSpace::Pos(P.X, P.Y, P.Z), Q);
}
void UDriftCabin::Put(const FString& Name, const FVector& P, const FQuat& Q, const FVector& Scale) { if (const TObjectPtr<UStaticMeshComponent>* C = Parts.Find(FName(*Name))) (*C)->SetRelativeTransform(FTransform(FQuat(-Q.Z, Q.X, -Q.Y, Q.W), DriftSpace::Pos(P.X, P.Y, P.Z + Zo), FVector(Scale.Z, Scale.X, Scale.Y))); }
void UDriftCabin::Mirror(bool bIn, bool bCut)
{
	if (!Back) return; /* także przy śledzeniu ścieżek: lustro fizyczne pokazywałoby słupek i dach, bo szkła są ustawione pod widok z tyłu, a nie pod oko */ const int32 K = CVarMirror.GetValueOnGameThread(); if (bIn && K > 0 && (bCut || Frame++ % K == 0)) { Back->ShowFlags.SetPathTracing(FDriftQuality::PathTracing()); /* patrz FDriftDrawPass */ Back->CaptureSceneDeferred(); }
}
void UDriftCabin::Update(const Car& C, const Damage& D, const FLinearColor& Wip, double Dt, bool bIn, bool bCut)
{
	if (!Model) return; const auto K = [Dt](double R) { return 1 - std::exp(-Dt * R); };
	// wycieraczki widać z każdej kamery
	{ const double F = .5 - .5 * std::cos(std::min(1.0, double(Wip.R / FMath::Max(.01f, Wip.G))) * 6.28318530718); for (int32 I = 0; I < 2; I++) if (const FWiper& W = Wipers[I]; W.Lift.Num() > 1) { const double T = F * (W.Lift.Num() - 1); const int32 N = std::min(W.Lift.Num() - 2, int32(T)); Turn(I ? TEXT("wip1") : TEXT("wip0"), Spin(0, 0, 1, mix(W.A0, W.A1, F)), FVector(0, 0, mix(W.Lift[N], W.Lift[N + 1], T - N))); } }
	if (bIn != bShown || bFirst) { bShown = bIn; bFirst = false; for (const auto& [N, P] : Parts) if (!N.ToString().StartsWith(TEXT("wip"))) P->SetVisibility(bIn); Model->Inside(bIn); for (ULocalLightComponent* L : Fill) L->SetVisibility(bIn); } if (bIn) { if (const auto* P = Parts.Find(TEXT("mirL"))) (*P)->SetVisibility(!D.mirrorL); if (const auto* P = Parts.Find(TEXT("mirR"))) (*P)->SetVisibility(!D.mirrorR); }
	FDriftDraw::Pane(bIn ? 130 : 0); if (!bIn) { LastW = -Angle; Om = 0; return; }
	const double Kmh = C.speed * 3.6, Rv = clampd(C.rpm / RMax, 0, 1); Angle += (C.steer * 3.8 - Angle) * K(18); Turn(TEXT("wheel"), Spin(0, 0, 1, -Angle)); // dodatni kąt kół to skręt w lewo
	Turn(TEXT("nR"), Spin(0, 0, 1, Needle(C.rpm / RMax))); Turn(TEXT("nV"), Spin(0, 0, 1, Needle(Kmh / VMax))); Temp += (88 + 14 * Rv - Temp) * Dt * .02; Turn(TEXT("nT"), Spin(0, 0, 1, Needle(Temp / 120)));
	{ const double Load = clampd(C.throttle * smooth(2200, 4600, C.rpm), 0, 1), V[3] = {.15 + Load * 1.25, Temp + 8, 1.2 + 4.6 * Rv}, Max[3] = {2, 150, 8}; const TCHAR* N[3] = {TEXT("nP0"), TEXT("nP1"), TEXT("nP2")}; for (int32 I = 0; I < 3; I++) { Pods[I] += (V[I] - Pods[I]) * K(I ? 3 : 7); Turn(N[I], Spin(0, 0, 1, Needle(Pods[I] / Max[I]))); } }
	if ((ShowWait -= Dt) <= 0) { const FLinearColor S(C.gear < 0 ? 10 : C.gear == 0 ? 11 : C.gear, std::round(Kmh), bNight ? .85f : .5f, 0); if (!S.Equals(Shown, .001f)) { Shown = S; ShowWait = .07; for (UMaterialInstanceDynamic* M : Dials) M->SetVectorParameterValue(TEXT("Show"), S); } }
	if (Pane) Pane->SetVectorParameterValue(TEXT("Sky"), FLinearColor(Sky.R, Sky.G, Sky.B, C.speed));
	// lewarek w kulisie H i dźwignia ręcznego
	{ const int32 G = std::max(1, C.gear), Row = (G - 1) >> 1; const bool Up = G % 2 != 0; Sh[0] += ((Up ? 1 : -1) * (C.shiftT > .06 ? 0 : 1) * .13 - Sh[0]) * K(26); Sh[1] += ((1 - Row) * .1 - Sh[1]) * K(20); Turn(TEXT("shift"), Spin(1, 0, 0, Sh[0]) * Spin(0, 0, 1, -Sh[1])); Hb += (C.handbrake - Hb) * K(16); Turn(TEXT("brake"), Spin(1, 0, 0, -.42 * Hb)); }
	Grip(C, Dt); Mirror(bIn, bCut);
}
/**
 * Praca dłoni: przy małym skręcie obie jadą z wieńcem, a gdy ręka dochodzi do końca wygodnego zakresu, puszcza go i chwyta w nowym miejscu, podczas gdy druga trzyma.
 * Gdy koła same się odkręcają, wieniec ślizga się w luźnych dłoniach. Nadgarstek leży w linii z przedramieniem.
 */
void UDriftCabin::Grip(const Car& C, double Dt)
{
	const auto K = [Dt](double R) { return 1 - std::exp(-Dt * R); }; const double W = -Angle, Dw = W - LastW, Now = Dt > 0 ? Dw / Dt : 0; LastW = W; Om += (Now - Om) * K(14); const double Fast = smooth(9, 16, std::fabs(Om)); const FQuat Cq = Spin(1, 0, 0, ColX), Lq[2] = {Spin(1, 0, 0, Sh[0]) * Spin(0, 0, 1, -Sh[1]), Spin(1, 0, 0, -.42 * Hb)};
	for (int32 I = 0; I < 2; I++)
	{
		FHand& H = Hands[I]; const FHand& O = Hands[1 - I]; const double S = H.S; const bool Lever = (S > 0) == (Sx < 0) /* dźwignie są na środku auta, więc sięga do nich ręka bliższa środka */ && (C.handbrake > .25 || C.shiftT > 0); H.Hold = Lever ? .16 : std::max(0.0, H.Hold - Dt); H.K += ((H.Hold > 0 ? 1 : 0) - H.K) * K(13); double Loose = Fast * .3;
		if (H.T >= 0) { H.T += Dt / H.Len; H.U = mix(H.From, H.To, smooth(0, 1, std::min(1.0, H.T))); Loose = std::sin(std::min(1.0, H.T) * kPi); if (H.T >= 1) H.T = -1; }
		else
		{
			H.U += S * Dw * (1 - .8 * Fast); const bool Top = H.U > 1, Low = H.U < -.85, Free = !(O.T >= 0) && O.K < .3; const auto Go = [&H](double To, double T) { H.From = H.U; H.To = To; H.Len = T; H.T = 0; };
			if (H.K > .5) H.U -= H.U * K(8); else if ((Top || Low) && Free) Go(Top ? -.42 : .5, .2); else if (Top || Low) { H.U = clampd(H.U, -.9, 1.05); Loose = std::max(Loose, .3); } else if (Free && std::fabs(W) < .35 && std::fabs(Om) < 1 && std::fabs(H.U - S * W) > .3) Go(S * W, .26);
		}
		H.Loose += (std::max(Loose, std::sin(std::min(1.0, H.K) * kPi) * .9) - H.Loose) * K(24); if (HandM[I]) HandM[I]->SetScalarParameterValue(TEXT("Open"), float(H.Loose));
		const double A = S > 0 ? .1 + H.U : kPi - .1 - H.U, Lift = H.T >= 0 ? std::sin(std::min(1.0, H.T) * kPi) : 0, R = .166 + .02 * Lift; FVector P = Cq.RotateVector(FVector(std::cos(A) * R, std::sin(A) * R, -.034 * Lift)) + Col, T = Cq.RotateVector(FVector(-std::sin(A) * S, std::cos(A) * S, 0));
		if (H.K > .002) { H.bBrake = C.handbrake > .2 || (H.bBrake && H.K > .3); const FQuat& L = Lq[H.bBrake]; const double E = smooth(0, 1, H.K); const FVector To = L.RotateVector(FVector(0, H.bBrake ? .258 : .176, H.bBrake ? -.016 : 0)) + (H.bBrake ? BrakeAt : ShiftAt); P = FMath::Lerp(P, To, E); P.Z -= .05 * std::sin(E * kPi); T = FMath::Lerp(T, L.RotateVector(FVector(H.bBrake ? 0 : .35 * S, 1, H.bBrake ? 0 : -.45).GetSafeNormal()), E).GetSafeNormal(); } else H.bBrake = false;
		const FVector Sh0(Sx + S * .2, EyeShell.Y - .26, EyeShell.Z - .1); const double L1 = .3, L2 = .27; FVector Wr, El; FQuat Q;
		for (int32 N = 0; N < 2; N++) // dłoń → nadgarstek → łokieć; drugi przebieg domyka układ
		{
			const FVector F = (H.F - T * (H.F | T)).GetSafeNormal(), Nn = (T ^ F) * -S; const double B = .453; const FVector X = F * std::sin(B) + Nn * std::cos(B), Z = F * -std::cos(B) + Nn * std::sin(B); Q = FQuat(FMatrix(X * S, T, Z, FVector::ZeroVector));
			const FVector Cr = F * .971 - T * .24; const double Dv = clampd((std::asin(clampd(H.F | T, -1, 1)) + .24) * .62, -.34, .34); Q = FQuat((Cr ^ T).GetSafeNormal(), Dv) * Q; Wr = P + Q.RotateVector(FVector(.0575 * S, -.031, -.112));
			FVector Dir = Wr - Sh0; const double Ds = clampd(Dir.Size(), .2, L1 + L2 - .006); Dir.Normalize(); const double Xx = (Ds * Ds + L1 * L1 - L2 * L2) / (2 * Ds), Yy = std::sqrt(std::max(0.0, L1 * L1 - Xx * Xx)); FVector Nv(S * (.55 + .45 * std::max(0.0, H.U)), -1, -.1); Nv = (Nv - Dir * (Nv | Dir)).GetSafeNormal(); El = Sh0 + Dir * Xx + Nv * Yy; H.F = (El - Wr).GetSafeNormal();
		}
		Put(FString::Printf(TEXT("hand%d"), I), P, Q, FVector(S, 1, 1)); const auto Arm = [&](int32 J, const FVector& From, const FVector& To) { const FVector V = To - From; const double L = V.Size(); Put(FString::Printf(TEXT("arm%d%d"), I, J), From, FQuat::FindBetweenNormals(FVector(0, 1, 0), V / L), FVector(1, L, 1)); }; Arm(0, Wr, El); Arm(1, El, Sh0);
	}
}
