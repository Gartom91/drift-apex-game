#include "DriftModel.h"
#include "DriftQuality.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
using namespace drift;
static constexpr int32 MaxDents = 32;
static const TCHAR* RimColours[] = {TEXT("c9ccd0"), TEXT("1c1d20"), TEXT("a8742c"), TEXT("e9eaec")};
/** Lakier w grze jest nieco ciemniejszy od próbki, a metaliczność zależy od barwy: src/cars/model.js, paintCol i flake. */
static FLinearColor CoatOf(const FLinearColor& C)
{
	const float Mx = FMath::Max3(C.R, C.G, C.B), Mn = FMath::Min3(C.R, C.G, C.B), D = Mx - Mn, L = (Mx + Mn) / 2, S = D <= 0 ? 0 : L <= .5f ? D / (Mx + Mn) : D / (2 - Mx - Mn); float H = 0; if (D > 0) H = (Mx == C.R ? (C.G - C.B) / D + (C.G < C.B ? 6 : 0) : Mx == C.G ? (C.B - C.R) / D + 2 : (C.R - C.G) / D + 4) / 6;
	const float K = L > .75f ? .62f : .9f; return FLinearColor(C.R * K, C.G * K, C.B * K, L > .75f ? .04f : S > .6f && (H < .06f || H > .95f) ? .12f : .5f);
}
UDriftModel::UDriftModel() { PrimaryComponentTick.bCanEverTick = false; }
USceneComponent* UDriftModel::Node(USceneComponent* To) { USceneComponent* N = NewObject<USceneComponent>(GetOwner()); N->SetMobility(EComponentMobility::Movable); N->SetupAttachment(To); N->RegisterComponent(); return N; }
bool UDriftModel::Load(const FString& Car)
{
	FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/auto_") + Car + TEXT(".json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogDrift, Error, TEXT("Brak opisu auta %s: uruchom Tools/cars.sh i Tools/import-cars.sh"), *Car); return false; }
	const auto Nums = [](const TSharedPtr<FJsonValue>& V) { TArray<double> A; for (const auto& Q : V->AsArray()) A.Add(Q->AsNumber()); return A; }; const auto Vec = [&](const TSharedPtr<FJsonValue>& V) { const TArray<double> A = Nums(V); return FVector(A[0], A[1], A[2]); };
	for (UStaticMeshComponent* C : Kept) if (C) C->DestroyComponent(); Kept.Reset(); Parts.Reset(); Paints.Reset(); Rims.Reset(); Skins.Reset(); Glass = nullptr; HubAt.Reset(); Pipes.Reset(); LiveWas.R = -1; Id = Car;
	if (!Shell) { Shell = Node(this); for (int32 I = 0; I < 4; I++) { Hubs.Add(Node(this)); Spins.Add(Node(Hubs[I])); } } for (const auto& V : J->GetArrayField(TEXT("hubs"))) HubAt.Add(Vec(V));
	Zf = J->GetNumberField(TEXT("zf")); Zr = J->GetNumberField(TEXT("zr")); Zo = J->GetNumberField(TEXT("zo")) / 100; Eye = Vec(J->TryGetField(TEXT("eye"))); Hood = Vec(J->TryGetField(TEXT("hood"))); for (const auto& V : J->GetArrayField(TEXT("exhaust"))) Pipes.Add(Vec(V)); { const TArray<double> A = Nums(J->TryGetField(TEXT("crack"))); Crack = FVector2D(A[0], A[1] + Zo); }
	{ const TSharedPtr<FJsonObject> S = J->GetObjectField(TEXT("shader")); const TCHAR* K[] = {TEXT("CarA"), TEXT("CarB"), TEXT("CarC")}; for (int32 I = 0; I < 3; I++) { const TArray<double> A = Nums(S->TryGetField(K[I])); CarV[I] = FLinearColor(A[0], A[1], A[2], A[3]); } }
	if (Look.Wing.IsEmpty()) Look.Wing = J->GetStringField(TEXT("wing")); if (Look.Rim < 0) Look.Rim = J->GetIntegerField(TEXT("rim"));
	for (const auto& V : J->GetArrayField(TEXT("parts"))) { const TSharedPtr<FJsonObject> O = V->AsObject(); FPart P; P.Name = O->GetStringField(TEXT("name")); P.Mat = O->GetStringField(TEXT("mat")); P.Part = O->GetStringField(TEXT("part")); O->TryGetStringField(TEXT("wing"), P.Wing); O->TryGetStringField(TEXT("lose"), P.Lose); O->TryGetNumberField(TEXT("wheel"), P.Wheel); O->TryGetNumberField(TEXT("rim"), P.Rim); Parts.Add(P); }
	Dents.Reset(); DentW.Reset(); Lost.Reset(); return true;
}
void UDriftModel::Assets(const FString& Car, TArray<FSoftObjectPath>& Out)
{
	FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/auto_") + Car + TEXT(".json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return;
	for (const auto& V : J->GetArrayField(TEXT("parts"))) { const FString N = V->AsObject()->GetStringField(TEXT("name")); Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Drift/auto_%s/%s.%s"), *Car, *N, *N))); } for (const TCHAR* F : {TEXT("plate"), TEXT("badge")}) Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Drift/Textures/T_%s_%s.T_%s_%s"), F, *Car, F, *Car)));
}
bool UDriftModel::Wants(const FPart& P) const { return (P.Wing.IsEmpty() || P.Wing == Look.Wing) && (P.Rim < 0 || P.Rim == Look.Rim); }
/** Uproszczone wnętrze z oryginału: m10 deska i kierownica, m12 klatka, m15 do m17 kierowca; m7 to wycieraczki. */
bool UDriftModel::Seen(const FPart& P) const { static const TSet<FString> In = {TEXT("m10"), TEXT("m12"), TEXT("m15"), TEXT("m16"), TEXT("m17")}; return Wants(P) && !Lost.Contains(P.Lose) && !(bInside && P.Part == TEXT("body") && In.Contains(P.Mat)) && !(bWipers && P.Mat == TEXT("m7")); }
void UDriftModel::Inside(bool bOn) { bInside = bOn; for (FPart& P : Parts) if (P.C) { P.C->SetVisibility(Seen(P)); if (P.Part == TEXT("body") && P.C->LightingChannels.bChannel1 != bOn) P.C->SetLightingChannels(true, bOn, false); } }
/** Tworzy część, gdy jest potrzebna po raz pierwszy: z czterech wzorów felg i trzech spojlerów widać zawsze tylko po jednym. */
bool UDriftModel::Make(FPart& P)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/auto_%s/%s.%s"), *Id, *P.Name, *P.Name)); if (!M) { UE_LOG(LogDrift, Error, TEXT("Brak części auta %s/%s"), *Id, *P.Name); return false; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner()); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(P.Part == TEXT("body") ? Shell.Get() : P.Part == TEXT("spin") ? Spins[P.Wheel].Get() : Hubs[P.Wheel].Get()); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); if (P.Mat == TEXT("glass") || P.Mat == TEXT("lens")) C->SetCastShadow(false);
	const auto Own = [C] { return C->CreateDynamicMaterialInstance(0); };
	if (P.Mat == TEXT("shell")) { UMaterialInstanceDynamic* D = Own(); Paints.Add(D); Skins.Add(D); D->SetVectorParameterValue(TEXT("CarA"), CarV[0]); D->SetVectorParameterValue(TEXT("CarB"), CarV[1]); D->SetVectorParameterValue(TEXT("CarC"), CarV[2]); for (const auto& [K, F] : {MakeTuple(TEXT("PlateT"), TEXT("plate")), MakeTuple(TEXT("BadgeT"), TEXT("badge"))}) if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Drift/Textures/T_%s_%s.T_%s_%s"), F, *Id, F, *Id))) D->SetTextureParameterValue(K, T); }
	else if (P.Mat == TEXT("rim")) { Rims.Add(Own()); const FVector E = M->GetBounds().BoxExtent; RimR = E.Z / 100; }
	else if (P.Part == TEXT("body") && (P.Mat == TEXT("lens") || P.Mat == TEXT("glass") || P.Mat == TEXT("m8") || P.Mat == TEXT("m9") || P.Mat == TEXT("m11") || P.Mat == TEXT("m14"))) { UMaterialInstanceDynamic* D = Own(); Skins.Add(D); if (P.Mat == TEXT("glass")) { Glass = D; D->SetVectorParameterValue(TEXT("P0"), FLinearColor(0, -9, 0, CarV[0].R)); } }
	if (Skins.Num() && P.Part == TEXT("body") && P.Mat != TEXT("rim") && DentMap) if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0))) { D->SetTextureParameterValue(TEXT("DentT"), DentMap); D->SetScalarParameterValue(TEXT("DentN"), DentW.Num()); }
	if (FString Hide; FParse::Value(FCommandLine::Get(), TEXT("DriftHide="), Hide, false)) { TArray<FString> L; Hide.ParseIntoArray(L, TEXT(",")); for (const FString& Q : L) if (P.Name.MatchesWildcard(Q)) C->SetHiddenInGame(true); } // do szukania usterek
	P.C = C; Rays(P); C->RegisterComponent(); Kept.Add(C); if (DentW.Num()) Rays(P); return true;
}
bool UDriftModel::Dress(const FDriftLook& L)
{
	const bool bNew = Id != L.Car || !Parts.Num(); const FString Wing = L.Wing.IsEmpty() && !bNew ? Look.Wing : L.Wing; const int32 Rim = L.Rim < 0 && !bNew ? Look.Rim : L.Rim; Look = L; Look.Wing = Wing; Look.Rim = Rim;
	if (!DentMap) { DentMap = UTexture2D::CreateTransient(8, MaxDents, PF_A32B32G32R32F, *FString::Printf(TEXT("Wgniecenia_%s"), *GetNameSafe(GetOwner()))); DentMap->SRGB = false; DentMap->Filter = TF_Nearest; DentMap->CompressionSettings = TC_HDR_F32; DentMap->NeverStream = true; DentMap->UpdateResource(); } if (bNew && !Load(L.Car)) return false;
	bool bAll = true; for (FPart& P : Parts) { const bool bWant = Wants(P); if (bWant && !P.C) bAll &= Make(P); if (P.C) P.C->SetVisibility(Seen(P)); } Colour(); return bAll;
}
void UDriftModel::Colour()
{
	Coat = CoatOf(Look.Paint); for (UMaterialInstanceDynamic* D : Paints) D->SetVectorParameterValue(TEXT("Paint"), Coat); FLinearColor R = FLinearColor::FromSRGBColor(FColor::FromHex(RimColours[FMath::Clamp(Look.RimColour, 0, 3)])); R.A = RimR; for (UMaterialInstanceDynamic* D : Rims) D->SetVectorParameterValue(TEXT("Rim"), R);
}
void UDriftModel::Lamps(double Head, double Reverse) { const FLinearColor V(Brake, Head, Reverse, 0); if (V.Equals(LiveWas, .002f)) return; LiveWas = V; for (UMaterialInstanceDynamic* M : Paints) M->SetVectorParameterValue(TEXT("Live"), V); }
void UDriftModel::Stand(double Yaw, double Steer, double Turn, double Head)
{
	using namespace DriftSpace; if (!Shell) return; SetWorldLocationAndRotation(FVector::ZeroVector, Rot(0, 1, 0, Yaw)); Shell->SetRelativeLocationAndRotation(FVector(0, 0, Look.Height * 100), FQuat::Identity);
	for (int32 I = 0; I < 4; I++) { const bool bFront = I < 2; const double Side = HubAt[I].Y < 0 ? 1 : -1, St = bFront ? Steer * (1 + Side * std::sin(Steer) * .06) : 0; Hubs[I]->SetRelativeLocationAndRotation(HubAt[I], Rot(0, 1, 0, St) * Rot(0, 0, 1, (bFront ? 1 : .6) * Side * (.035 + std::max(0.0, -Look.Height) * .9))); Spins[I]->SetRelativeRotation(Rot(1, 0, 0, Turn)); } Lamps(Head, 0);
}
void UDriftModel::Pose(const drift::Pose& V, const Car& C, const Damage* D, double Dt, double Time, double Head)
{
	using namespace DriftSpace; if (!Shell) return; SetWorldLocationAndRotation(Pos(V.x, V.y, V.z), V.full ? Turn(V.q) : Rot(0, 1, 0, V.yaw) * Rot(1, 0, 0, -V.pitch) * Rot(0, 0, 1, V.roll));
	bool Rough = false; for (const Wheel& W : C.wheels) Rough |= W.surf != 0; const double Jit = C.speed > 1 ? (std::sin(C.x * 7.1) + std::sin(C.z * 9.3)) * 0.0018 * std::min(C.speed / 12, 1.4) * (Rough ? 5 : 1) : std::sin(Time * 60) * 0.0006;
	// nurkowanie, przysiad i przechył na zewnątrz zakrętu
	const double Soft = 10.5 / C.spec->rideHz, K = std::isfinite(Soft) && Soft > 0.3 && Soft < 4 ? Soft * Soft : 1; Shell->SetRelativeLocationAndRotation(FVector(0, 0, (Look.Height + Jit * (V.full ? .4 : 1)) * 100), V.full ? Rot(1, 0, 0, -C.tx * 0.0022 * K) * Rot(0, 0, 1, C.ty * 0.0032 * K) /* bryła przechyla się sama, ale sztywniej niż w oryginale: tu wraca reszta tamtego ruchu nadwozia */ : Rot(1, 0, 0, -C.tx * 0.0058 * K) * Rot(0, 0, 1, C.ty * 0.0088 * K));
	// koła: skręt, pochylenie przy obniżonym zawieszeniu i skrzywiony wahacz po uderzeniu
	for (int32 I = 0; I < 4; I++) { const Wheel& W = C.wheels[I]; const double Side = HubAt[I].Y < 0 ? 1 : -1, Bent = D ? D->arm[I] : 0; double St = W.front ? C.steer * (1 + Side * std::sin(C.steer) * 0.06) : 0; if (Bent > 0) St += (W.front ? D->pull * .06 : 0) + Side * Bent * .05; Hubs[I]->SetRelativeLocationAndRotation(HubAt[I] + FVector(0, 0, V.full ? W.travel * 100 + W.bump * 40 : W.bump * 160), Rot(0, 1, 0, St) * Rot(0, 0, 1, (W.front ? 1 : 0.6) * Side * (0.035 + std::max(0.0, -Look.Height) * .9) + Side * Bent * .13)); Spins[I]->SetRelativeRotation(Rot(1, 0, 0, W.angle)); }
	Brake += ((C.brake > 0.05 || C.handbrake > 0.3 ? 1 : 0) - Brake) * std::min(1.0, Dt * 18); Lamps(Head, C.gear < 0 ? 1 : 0);
}
void UDriftModel::Row(const FVector4f (&V)[6], float Weight)
{
	int32 I = DentW.Num(); if (I < MaxDents) { DentW.Add(Weight); Dents.SetNumZeroed(8 * MaxDents); } else { I = 0; for (int32 K = 1; K < MaxDents; K++) if (DentW[K] < DentW[I]) I = K; DentW[I] = Weight; } for (int32 K = 0; K < 6; K++) Dents[I * 8 + K] = V[K]; // pełna tabela: ustępuje najsłabszy ślad
}
/** Path tracing. Wgniecenia robi materiał, więc promienie muszą dostać przeliczoną siatkę. Dla takich kształtów silnik podaje wektory ruchu dopiero w kroku, który przy śledzeniu ścieżek nie działa, i auto by się smużyło:
	całe auto obywa się bez przesunięć, a pogięte ma kopię o parę milimetrów większą, niewidoczną dla promieni, która podaje sam ruch. */
void UDriftModel::Rays(FPart& P)
{
	if (!FDriftQuality::PathTracing() || !P.C || P.Part != TEXT("body")) return; const bool bBent = DentW.Num() > 0; P.C->SetEvaluateWorldPositionOffset(bBent); P.C->SetEvaluateWorldPositionOffsetInRayTracing(bBent); if (P.Mat == TEXT("glass") || P.Mat == TEXT("lens")) return;
	if (bBent && !P.Twin && P.C->IsRegistered()) { UStaticMeshComponent* T = NewObject<UStaticMeshComponent>(GetOwner()); T->SetMobility(EComponentMobility::Movable); T->SetupAttachment(P.C); T->SetStaticMesh(P.C->GetStaticMesh()); T->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface)); T->SetRelativeScale3D(FVector(1.004)); T->SetCollisionEnabled(ECollisionEnabled::NoCollision); T->SetGenerateOverlapEvents(false); T->SetCastShadow(false); T->SetVisibleInRayTracing(false); T->RegisterComponent(); P.Twin = T; Kept.Add(T); }
	if (P.Twin) P.Twin->SetVisibility(bBent && P.C->GetVisibleFlag());
}
void UDriftModel::Mend() { Dents.Reset(); DentW.Reset(); Lost.Reset(); }
void UDriftModel::Dent(const drift::Dent& D, double Seed)
{
	const auto Inv = [](double V) { return float(1 / std::max(0.05, V)); }; const bool bSide = std::fabs(D.dx) > std::fabs(D.dz); const double K = std::min(1.0, 0.55 + D.depth * 2.4), Rs = std::max(D.up, D.deep) * 1.05, Rl = std::max(D.across, 0.45) * 1.15;
	Row({FVector4f(D.x, D.y, D.z, D.depth), FVector4f(D.dx, D.dy, D.dz, Seed), FVector4f(Inv(bSide ? D.deep : D.across), Inv(D.up), Inv(bSide ? D.across : D.deep), bSide ? 1 : 0), FVector4f(D.x, D.y, D.z, K), FVector4f(Inv(Rs), Inv(Rl), 0, 0), FVector4f(float(drift::smooth(.07, .24, D.depth)), D.across > .35 ? float(.62 * drift::smooth(.1, .28, D.depth)) : 0.f, 0, 0)}, 1 + D.depth);
}
void UDriftModel::Scuff(double X, double Y, double Z, double K) { Row({FVector4f(0, 0, 0, 0), FVector4f(0, 0, 0, 0), FVector4f(1, 1, 1, 0), FVector4f(X, Y, Z, K), FVector4f(1 / .24f, 1 / .5f, 0, 0), FVector4f(0, 0, 0, 0)}, K); }
void UDriftModel::Refresh(const Damage& D)
{
	if (DentW.Num()) { const int32 Bytes = 8 * MaxDents * sizeof(FVector4f); uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Bytes)); FMemory::Memcpy(Copy, Dents.GetData(), Bytes); DentMap->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0, 0, 0, 0, 8, MaxDents), 8 * sizeof(FVector4f), sizeof(FVector4f), Copy, [](uint8* Src, const FUpdateTextureRegion2D* Rg) { FMemory::Free(Src); delete Rg; }); }
	for (UMaterialInstanceDynamic* M : Skins) { M->SetScalarParameterValue(TEXT("DentN"), DentW.Num()); M->SetVectorParameterValue(TEXT("Brk"), FLinearColor(D.lamp[0], D.lamp[1], D.lamp[2], D.lamp[3])); } if (Glass) Glass->SetVectorParameterValue(TEXT("Live"), D.glass ? FLinearColor(float(D.glassX), Crack.X, Crack.Y, float(0.35 + 0.65 * D.glassK)) : FLinearColor(0, 1, 0, 0));
	Lost.Reset(); if (D.wing) Lost.Add(TEXT("wing")); if (D.mirrorL) Lost.Add(TEXT("mirrorL")); if (D.mirrorR) Lost.Add(TEXT("mirrorR")); for (FPart& P : Parts) if (P.C) { if (P.Lose.Len()) P.C->SetVisibility(Seen(P)); Rays(P); }
}
TArray<UStaticMeshComponent*> UDriftModel::Loose(const FString& Part) const { TArray<UStaticMeshComponent*> L; for (const FPart& P : Parts) if (P.C && P.Lose == Part && Wants(P)) L.Add(P.C); return L; }
