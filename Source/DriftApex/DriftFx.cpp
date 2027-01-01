// Efekty na ekranie. Ruch cząstek liczy DriftCore/Effects, tutaj powstają z nich czworokąty, ślady na jezdni i instancje siatek.
#include "DriftFx.h"
#include "DriftGrade.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "DriftQuality.h"
#include "DriftTrackActor.h"
#include "UObject/UObjectIterator.h"
#include "DynamicMeshBuilder.h"
#include "Async/ParallelFor.h"
#include "Engine/StaticMesh.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShared.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "ProceduralMeshComponent.h"
#include "RenderingThread.h"
#include "SceneManagement.h"
using namespace drift;
class FDriftSheetProxy final : public FPrimitiveSceneProxy
{
public:
	explicit FDriftSheetProxy(const UDriftSheet* C) : FPrimitiveSceneProxy(C), Mat(C->Material->GetRenderProxy()), Rel(C->Material->GetRelevance_Concurrent(GetScene().GetShaderPlatform())), Quads(C->Quads), Origin(C->Origin) { bVerifyUsedMaterials = false; }
	virtual SIZE_T GetTypeHash() const override { static size_t Unique; return reinterpret_cast<SIZE_T>(&Unique); }
	void Take(TArray<FFxCorner>&& Q, const FVector& At) { Quads = MoveTemp(Q); Origin = At; }
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily&, uint32 Map, FMeshElementCollector& Collector) const override
	{
		const int32 N = Quads.Num() / 4; if (!N) return;
		for (int32 V = 0; V < Views.Num(); V++)
		{
			if (!(Map & (1 << V))) continue; FDynamicMeshBuilder B(Views[V]->GetFeatureLevel(), 4); B.ReserveVertices(N * 4); B.ReserveTriangles(N * 2); FDynamicMeshVertex W; W.TangentX = FVector3f(1, 0, 0); W.TangentZ = FVector3f(0, 0, 1); W.TangentZ.Vector.W = 127; W.Color = FColor::White;
			for (const FFxCorner& C : Quads) { W.Position = C.P; for (int32 I = 0; I < 4; I++) W.TextureCoordinate[I] = C.Uv[I]; B.AddVertex(W); } for (int32 I = 0; I < N; I++) { B.AddTriangle(I * 4, I * 4 + 1, I * 4 + 2); B.AddTriangle(I * 4, I * 4 + 2, I * 4 + 3); } B.GetMesh(FTranslationMatrix(Origin), Mat, SDPG_World, true, false, V, Collector);
		}
	}
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override { FPrimitiveViewRelevance R; R.bDrawRelevance = IsShown(View) && Quads.Num(); R.bDynamicRelevance = true; R.bRenderInMainPass = true; R.bShadowRelevance = false; Rel.SetPrimitiveViewRelevance(R); R.bVelocityRelevance = false; return R; }
	virtual bool CanBeOccluded() const override { return false; } virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + Quads.GetAllocatedSize(); }
private:
	const FMaterialRenderProxy* Mat; FMaterialRelevance Rel; TArray<FFxCorner> Quads; FVector Origin;
};
UDriftSheet::UDriftSheet() { SetCollisionEnabled(ECollisionEnabled::NoCollision); CastShadow = false; bAffectDynamicIndirectLighting = false; bAffectDistanceFieldLighting = false; bVisibleInRayTracing = false; SetUsingAbsoluteLocation(true); SetUsingAbsoluteRotation(true); Mobility = EComponentMobility::Movable; SetGenerateOverlapEvents(false); }
FPrimitiveSceneProxy* UDriftSheet::CreateSceneProxy() { return Material ? new FDriftSheetProxy(this) : nullptr; }
FBoxSphereBounds UDriftSheet::CalcBounds(const FTransform&) const { return FBoxSphereBounds(Origin, FVector(Reach), Reach); }
void UDriftSheet::Push(const FVector& At) { if (Quads.IsEmpty() && bEmpty) return; bEmpty = Quads.IsEmpty(); if (!bEmpty) { Origin = At; UpdateBounds(); MarkRenderTransformDirty(); } MarkRenderDynamicDataDirty(); }
void UDriftSheet::SendRenderDynamicData_Concurrent() { Super::SendRenderDynamicData_Concurrent(); if (!SceneProxy) return; ENQUEUE_RENDER_COMMAND(DriftSheet)([P = static_cast<FDriftSheetProxy*>(SceneProxy), Q = Quads, At = Origin](FRHICommandListBase&) mutable { P->Take(MoveTemp(Q), At); }); }
// ── OBRAZ ──
static UMaterialInterface* Mat(const TCHAR* N) { UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Drift/Materials/M_fx_%s.M_fx_%s"), N, N)); if (!M) UE_LOG(LogDrift, Error, TEXT("Efekty: brak materiału M_fx_%s"), N); return M; }
constexpr int32 PerChunk = 250;
ADriftFx::ADriftFx() { PrimaryActorTick.bCanEverTick = false; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable); }
UInstancedStaticMeshComponent* ADriftFx::Many(const TCHAR* Mesh, const TCHAR* M, int32 N)
{
	UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/fx/%s.%s"), Mesh, Mesh)); if (!S || N < 1) { UE_LOG(LogDrift, Error, TEXT("Efekty: brak siatki %s"), Mesh); return nullptr; }
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetStaticMesh(S); C->SetMaterial(0, Mat(M)); C->NumCustomDataFloats = 3; C->SetCastShadow(false); C->bAffectDynamicIndirectLighting = false; C->bAffectDistanceFieldLighting = false; C->SetVisibleInRayTracing(bPt); C->SetHasPerInstancePrevTransforms(true);
	TArray<FTransform> L; L.Init(FTransform(FQuat::Identity, FVector(0, 0, -1e5), FVector(1e-3)), N); C->AddInstances(L, false); C->RegisterComponent(); return C;
}
bool ADriftFx::Setup(drift::World& W, const Theme& T, const FxCar& C, const FVector& Sun)
{
	bPt = FDriftQuality::PathTracing(); SunV = Sun; Late = MakeUnique<FDriftDraw>(GetWorld()); if (bPt) { Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Drift/Textures/T_noise.T_noise")); }
	Fx = MakeUnique<Effects>(W, T, C, FxLevel()); Zf = C.zf; Zr = C.zr; HeadI = float(T.headlights / 60 + .1); UMaterialInterface *A = Mat(TEXT("smoke")), *B = Mat(TEXT("streak")), *F = Mat(TEXT("flame")), *K = Mat(TEXT("skid")); if (!A || !B || !F || !K) return false;
	SmokeM = UMaterialInstanceDynamic::Create(A, this); SmokeM->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Sun.X, Sun.Y, Sun.Z)); SkidM = UMaterialInstanceDynamic::Create(K, this); SkidM->SetScalarParameterValue(TEXT("Wet"), T.wet > .5 ? 1 : 0); { const Rgb Q = Fx->SoilColour(); SkidM->SetVectorParameterValue(TEXT("Soil"), FLinearColor(Q.r, Q.g, Q.b)); }
	const auto Sheet = [this](UMaterialInterface* M, int32 Order) { UDriftSheet* S = NewObject<UDriftSheet>(this); S->Material = M; S->SetupAttachment(RootComponent); S->SetTranslucentSortPriority(Order); if (!bPt) S->RegisterComponent(); return S; }; Smoke = Sheet(SmokeM, 1); Sparks = Sheet(B, 2); Fire = Sheet(F, 3); bRain = T.rain; bSnow = T.snowfall; if (bRain || bSnow) { Sky = Sheet(B, 0); Sky->Reach = 12000; FRandomStream Q(77); Seeds.SetNumUninitialized(bRain ? 4200 : 4600); for (FVector4f& V : Seeds) V = FVector4f(Q.GetFraction(), Q.GetFraction(), Q.GetFraction(), Q.GetFraction()); Drops.Init(FDrop{FVector::ZeroVector, 9, 1, 0}, bRain ? 420 : 0); }
	for (int32 I = 0; I < FMath::DivideAndRoundUp(int32(Fx->skids.size()), PerChunk); I++) { UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this); P->SetMobility(EComponentMobility::Movable); P->SetupAttachment(RootComponent); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); P->SetCastShadow(false); P->SetVisibleInRayTracing(bPt); P->bAffectDynamicIndirectLighting = false; P->SetMaterial(0, SkidM); P->RegisterComponent(); Chunks.Add(P); }
	if (Fx->leaves.size()) { LeafOf.SetNum(3); for (int32 I = 0; I < int32(Fx->leaves.size()); I++) LeafOf[Fx->leaves[I].kind].Add(I); for (int32 V = 0; V < 3; V++) { UInstancedStaticMeshComponent* Q = Many(*FString::Printf(TEXT("leaf_%d"), V), TEXT("leaf"), LeafOf[V].Num()); if (!Q) return false; Leaves.Add(Q); for (int32 I = 0; I < LeafOf[V].Num(); I++) { const Rgb& L = Fx->leaves[LeafOf[V][I]].c; const float X[3] = {L.r, L.g, L.b}; Q->SetCustomData(I, MakeArrayView(X, 3)); } TArray<FTransform>& At = LeafAt.AddDefaulted_GetRef(); At.Init(FTransform(FQuat::Identity, FVector(0, 0, -1e5), FVector(1e-3)), LeafOf[V].Num()); } LeafWas = LeafAt; LeafMoved.Init(false, 3); }
	const FTransform None(FQuat::Identity, FVector(0, 0, -1e5), FVector(1e-3)); Lumps = Many(TEXT("lump"), TEXT("clod"), int32(Fx->lumps.size())); LumpAt.Init(None, int32(Fx->lumps.size())); LumpWas = LumpAt; if (Fx->tufts.size()) Tufts = Many(TEXT("tuft"), TEXT("clod"), int32(Fx->tufts.size())); TuftAt.Init(None, int32(Fx->tufts.size())); TuftWas = TuftAt;
	Flash = NewObject<UPointLightComponent>(this); Flash->SetMobility(EComponentMobility::Movable); Flash->SetupAttachment(RootComponent); Flash->SetIntensityUnits(ELightUnits::Candelas); Flash->SetLightColor(FLinearColor(1, .40f, .10f)); Flash->SetAttenuationRadius(450); Flash->SetCastShadows(false); Flash->SetIntensity(0); Flash->SetVisibility(false); Flash->RegisterComponent(); return Lumps != nullptr;
}
void ADriftFx::RenderMode(bool bPathTracing)
{
	if (bPt == bPathTracing) return;
	bPt = bPathTracing;
	if (bPt && !Noise) Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Drift/Textures/T_noise.T_noise"));
	if (!bPt) Late->Take(FDriftCloud{});
	for (UDriftSheet* Sheet : {Smoke.Get(), Sparks.Get(), Fire.Get(), Sky.Get()})
	{
		if (!Sheet) continue;
		if (bPt) Sheet->UnregisterComponent();
		else Sheet->RegisterComponent();
	}
	for (UProceduralMeshComponent* Mark : Chunks) Mark->SetVisibleInRayTracing(bPt);
	for (UInstancedStaticMeshComponent* Leaf : Leaves) Leaf->SetVisibleInRayTracing(bPt);
	if (Lumps) Lumps->SetVisibleInRayTracing(bPt);
	if (Tufts) Tufts->SetVisibleInRayTracing(bPt);
}
FString ADriftFx::Tally() const { int32 P = 0, S = 0, F = 0, L = 0, A = 0; for (const Puff& Q : Fx->smoke) P += Q.life > 0; for (const Streak& Q : Fx->streaks) S += Q.l > 0; for (const Flame& Q : Fx->flames) F += Q.l > 0; for (const auto* V : {&Fx->lumps, &Fx->tufts}) for (const Clod& Q : *V) L += Q.r > 0; for (const drift::Leaf& Q : Fx->leaves) A += Q.air; return FString::Printf(TEXT("dym %d, iskry i odpryski %d, płomienie %d, ślady %lld, grudki %d, liście w locie %d, zajęte ekrany %.1f, próg %.2f"), P, S, F, Fx->skidN, L, A, Fill, Thin); }
void ADriftFx::Step(double Dt, Run& R, const FTransform& Eye, double Brake, bool bTunnel, bool bWarm)
{
	if (!Fx) return; for (const FVector& V : Vents) { const FVector O = V - Eye.GetLocation(); if (const double F = O | Eye.GetUnitAxis(EAxis::X); F > -1500 && F < 9000 && O.SizeSquared2D() < FMath::Square(9500.) && Dt > 0) Fx->Vent(-V.Y / 100, V.Z / 100, V.X / 100, Dt, R.sim.car); }
	const Car& C = R.sim.car; const FVector E = Eye.GetLocation(), Rt = Eye.GetUnitAxis(EAxis::Y), Up = Eye.GetUnitAxis(EAxis::Z), Fw = Eye.GetUnitAxis(EAxis::X); Fx->Update(Dt, R.sim, R.hurt ? &R.dmg : nullptr, -E.Y / 100, E.Z / 100, E.X / 100, bTunnel); if (Cleared != Fx->cleared) { Cleared = Fx->cleared; Drawn = 0; for (UProceduralMeshComponent* P : Chunks) P->ClearAllMeshSections(); }
	const auto Quad = [](TArray<FFxCorner>& L, const FVector3f (&P)[4], const FVector2f (&Q)[4], const FVector2f& A, const FVector2f& B, const FVector2f& D) { for (int32 I = 0; I < 4; I++) L.Add({P[I], {Q[I], A, B, D}}); };
	// dym od najdalszego, żeby kłęby nakładały się we właściwej kolejności
	struct FAt { float D; int32 I; }; TArray<FAt, TInlineAllocator<256>> Order; for (int32 I = 0; I < int32(Fx->smoke.size()); I++) { const Puff& P = Fx->smoke[I]; if (P.life > 0 && P.a > .002f) Order.Add({float((DriftSpace::Pos(P.x, P.y, P.z) - E) | Fw), I}); } Order.Sort([](const FAt& A, const FAt& B) { return A.D > B.D; }); TArray<FFxCorner>& Sm = Smoke->Quads; Sm.Reset(); static const FVector2f Q0[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, Q1[4] = {{-1, 0}, {1, 0}, {1, 1}, {-1, 1}};
	// od najbliższego: kłąb, którego nie widać spod gęstszych przed nim, nie jest rysowany (chmura na cały ekran nie mnoży kosztu)
	// budżet: gdy kłęby razem zajmują za dużo ekranów, najcieńsze płynnie zanikają; między kamerą a autem dym rzednie, żeby było widać drogę
	Thin = FMath::Clamp(Thin + float(Dt) * (Fill > 70 ? FMath::Min(1.f, (Fill - 70) * .02f) * .30f : -.05f), 0.f, .16f); const auto Thick = [this](float A, float D) { return FMath::Max(0.f, A - Thin) / (1 - Thin) * FMath::SmoothStep(170.f, 620.f, D); }; Fill = 0;
	constexpr int32 GX = 24, GY = 15; float Clear[GX * GY]; for (float& V : Clear) V = 1; TBitArray<TInlineAllocator<16>> Seen(false, Order.Num()); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const float Tan = PC && PC->PlayerCameraManager ? FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * .5f)) : 1;
	for (int32 K = Order.Num() - 1; K >= 0; K--)
	{
		const FAt& A = Order[K]; const Puff& P = Fx->smoke[A.I]; const float Al = Thick(P.a, A.D); if (Al < .004f) continue;
		const FVector O = DriftSpace::Pos(P.x, P.y, P.z) - E; const float Sc = GX * .5f / (A.D * Tan), X = GX * .5f + float(O | Rt) * Sc, Y = GY * .5f - float(O | Up) * Sc, Rd = float(P.s) * 100 * Sc, In = FMath::Square(Rd * .55f); const int32 X0 = FMath::Max(0, FMath::FloorToInt(X - Rd)), X1 = FMath::Min(GX - 1, FMath::FloorToInt(X + Rd)), Y0 = FMath::Max(0, FMath::FloorToInt(Y - Rd)), Y1 = FMath::Min(GY - 1, FMath::FloorToInt(Y + Rd)); bool bSee = false;
		for (int32 J = Y0; J <= Y1 && !bSee; J++) for (int32 I = X0; I <= X1; I++) if (Clear[J * GX + I] > .05f) { bSee = true; break; }
		if (!bSee) continue; Seen[K] = true; Fill += FMath::Max(0.f, FMath::Min(X + Rd, float(GX)) - FMath::Max(X - Rd, 0.f)) * FMath::Max(0.f, FMath::Min(Y + Rd, float(GY)) - FMath::Max(Y - Rd, 0.f)) / (GX * GY); for (int32 J = Y0; J <= Y1; J++) for (int32 I = X0; I <= X1; I++) if (FMath::Square(I + .5f - X) + FMath::Square(J + .5f - Y) < In) Clear[J * GX + I] *= 1 - Al * .7f;
	}
	for (int32 K = 0; K < Order.Num(); K++) { if (!Seen[K]) continue; const FAt& A = Order[K]; const Puff& P = Fx->smoke[A.I]; const FVector3f O(DriftSpace::Pos(P.x, P.y, P.z) - E); FVector3f X(Rt * P.s * 100), Y(Up * P.s * 100); if (P.water) { const FVector V(P.vz, -P.vx, P.vy); const double A1 = V | Rt, B1 = V | Up, L1 = FMath::Sqrt(A1 * A1 + B1 * B1); if (L1 > .3) { const double Ln = 1 + FMath::Min(1.5, L1 * .16); X = FVector3f((Rt * (B1 / L1) - Up * (A1 / L1)) * P.s * 100); Y = FVector3f((Rt * (A1 / L1) + Up * (B1 / L1)) * P.s * 100 * Ln); } } const float Al = Thick(P.a, A.D); if (Al < .004f) continue; const FVector3f V[4] = {O - X - Y, O + X - Y, O + X + Y, O - X + Y}; Quad(Sm, V, Q0, FVector2f(P.t, P.seed + (P.water ? 2.f : 0.f)), FVector2f(Al, P.c.r), FVector2f(P.c.g, P.c.b)); }
	TArray<FFxCorner>& Sp = Sparks->Quads; Sp.Reset(); for (const Streak& O : Fx->streaks)
	{
		if (O.l <= 0) continue; const FVector V = O.rel ? DriftSpace::Dir(C.vx, 0, C.vz) : DriftSpace::Dir(O.vx, O.vy, O.vz), At = DriftSpace::Pos(O.x, O.y, O.z); const double Sd = FMath::Max(V.Size(), 1e-3), L = (O.len < 0 ? -O.len : FMath::Min(O.len * Sd, .9)) * 100; const FVector D = V / Sd, N = (D ^ (E - At)).GetSafeNormal() * O.w * 100 * FMath::Clamp(FVector::Dist(At, E) / 420., .16, 1.) /* tuż przed kamerą iskra zostaje cienką kreską */; const FVector3f H(At - E), T(At - D * L - E), W(N); const FVector3f P[4] = {T - W, T + W, H + W, H - W}; const double F = FMath::Pow(FMath::Clamp(O.l / O.m, 0., 1.), .7);
		for (int32 I = 0; I < 4; I++) { const float K = float(F * (I < 2 ? .15 : 1)); Sp.Add({P[I], {Q1[I], FVector2f(O.c.r * K, O.c.g * K), FVector2f(O.c.b * K, float(O.a * K)), FVector2f(O.a > 0 ? 1 : 0, 0)}}); }
	}
	TArray<FFxCorner>& Fl = Fire->Quads; Fl.Reset(); FVector Glow = FVector::ZeroVector; int32 Jets = 0; for (const Flame& O : Fx->flames)
	{
		Effects::Jet J; if (!Fx->JetOf(O, C, J)) continue; const FVector A = DriftSpace::Pos(J.x, J.y, J.z), D = DriftSpace::Dir(J.dx, J.dy, J.dz), V = (E - A).GetSafeNormal(); const double On = FMath::Abs(V | D); Glow += A + D * 25; Jets++;
		{ const FVector S = (D ^ V).GetSafeNormal() * J.w * 100; const FVector3f B(A - E), T(A + D * J.L * 100 - E), W(S), P[4] = {B - W, B + W, T + W, T - W}; Quad(Fl, P, Q1, FVector2f(0, J.s), FVector2f(float(J.a), float(1 - smooth(.80, .985, On))), FVector2f::ZeroVector); }
		{ const FVector3f B(A + D * J.L * 30 - E), X(Rt * J.w * 125), Y(Up * J.w * 125), P[4] = {B - X - Y, B + X - Y, B + X + Y, B - X + Y}; Quad(Fl, P, Q1, FVector2f(1, J.s), FVector2f(float(J.a), float(smooth(.55, .95, On))), FVector2f::ZeroVector); }
	}
	if (Jets) { Flash->SetWorldLocation(Glow / Jets); Flash->SetIntensity(float(4 * FMath::Min(1., Fx->flash / .05 + .25))); } if (Flash->IsVisible() != Jets > 0) Flash->SetVisibility(Jets > 0);
	if (bWarm) { const FVector3f O(Fw * 300), X(Rt * 2), Y(Up * 2), P[4] = {O - X - Y, O + X - Y, O + X + Y, O - X + Y}; Quad(Sm, P, Q0, FVector2f(.5f, .5f), FVector2f(.004f, .5f), FVector2f(.5f, .5f)); Quad(Sp, P, Q1, FVector2f(.001f, .001f), FVector2f(.001f, .001f), FVector2f(1, 0)); Quad(Fl, P, Q1, FVector2f(0, .5f), FVector2f(.5f, .001f), FVector2f::ZeroVector); }
	Smoke->Push(E); Sparks->Push(E); Fire->Push(E); const double Sn = std::sin(C.yaw), Cs = std::cos(C.yaw); const auto At = [&](double Z, double Y) { return DriftSpace::Pos(C.x + Sn * Z, C.y + Y, C.z + Cs * Z); }; const FVector Bp = At(Zr - .3, .7), Hp = At(Zf, .6), Hd = DriftSpace::Dir(Sn, 0, Cs);
	if (Sm.Num()) { SmokeM->SetVectorParameterValue(TEXT("Brake"), FLinearColor(Bp.X, Bp.Y, Bp.Z)); SmokeM->SetScalarParameterValue(TEXT("BrakeI"), float(Brake)); SmokeM->SetVectorParameterValue(TEXT("Head"), FLinearColor(Hp.X, Hp.Y, Hp.Z)); SmokeM->SetScalarParameterValue(TEXT("HeadI"), HeadI); SmokeM->SetVectorParameterValue(TEXT("HeadD"), FLinearColor(Hd.X, Hd.Y, Hd.Z)); }
	FDriftGrade::Lens(Dt, bRain && !FDriftGrade::bCab && !FDriftGrade::bTop && !Dry(E) ? 1 : 0, C.speed / 55); if (Sky) Fall(Dt, R, Eye); if (bPt) Cloud(E, Bp, Hp, Hd, float(Brake)); DrawSkids(); DrawLeaves(); DrawClods(Fx->lumps, Lumps, LumpAt, LumpWas, bLumps, E); DrawClods(Fx->tufts, Tufts, TuftAt, TuftWas, bTufts, E);
}
void ADriftFx::Cloud(const FVector& E, const FVector& Bp, const FVector& Hp, const FVector& Hd, float Brake)
{
	if (!SunL) for (TObjectIterator<ULightComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered()) { if (UDirectionalLightComponent* S = Cast<UDirectionalLightComponent>(*I)) SunL = S; else if (ULocalLightComponent* L = Cast<ULocalLightComponent>(*I); L && Cast<ADriftTrackActor>(L->GetOwner())) Glows.Add(L); }
	FDriftCloud Q; Q.Smoke = Smoke->Quads; if (Sky) Q.Streaks = Sky->Quads; Q.Streaks.Append(Sparks->Quads); Q.Flames = Fire->Quads; Q.Origin = E; Q.Sun = FVector3f(SunV); Q.Brake = FVector3f(Bp - E); Q.BrakeI = Brake; Q.Head = FVector3f(Hp - E); Q.HeadI = HeadI; Q.HeadD = FVector3f(Hd); Q.Noise = Noise ? Noise->TextureReference.TextureReferenceRHI : nullptr; if (SunL) { const FLinearColor S = SunL->GetLightColor() * SunL->Intensity; Q.SunC = FVector3f(S.R, S.G, S.B); }
	// lampy, które najmocniej świecą na auto
	struct FNear { double K; ULocalLightComponent* L; }; TArray<FNear, TInlineAllocator<32>> Best; for (ULocalLightComponent* L : Glows) if (L && L->IsVisible()) { const double D2 = FVector::DistSquared(L->GetComponentLocation(), Bp), Rd = L->AttenuationRadius + 900; if (D2 < Rd * Rd) Best.Add({L->Intensity / FMath::Max(D2, 1e4), L}); } Best.Sort([](const FNear& A, const FNear& B) { return A.K > B.K; });
	for (int32 I = 0; I < FMath::Min(Best.Num(), 8); I++) { const ULocalLightComponent* L = Best[I].L; const FLinearColor C = L->GetLightColor() * L->Intensity; FDriftLamp& O = Q.Lamps.AddDefaulted_GetRef(); O.P = FVector3f(L->GetComponentLocation() - E); O.Reach = L->AttenuationRadius; O.C = FVector3f(C.R, C.G, C.B); O.D = FVector3f(L->GetForwardVector()); if (const USpotLightComponent* S = Cast<USpotLightComponent>(L)) { O.In = FMath::Cos(FMath::DegreesToRadians(S->InnerConeAngle)); O.Out = FMath::Cos(FMath::DegreesToRadians(S->OuterConeAngle)); } }
	Late->Take(MoveTemp(Q));
}
bool ADriftFx::Dry(const FVector& P) const
{
	for (const FRoof& Q : Lids) { const double X = P.X - Q.P.X, Y = P.Y - Q.P.Y; if (P.Z < Q.Top && X * X + Y * Y < Q.R * Q.R && (!Q.End || (X * Q.F.X + Y * Q.F.Y) * Q.End <= 0)) return true; } return false;
}
void ADriftFx::Fall(double Dt, Run& R, const FTransform& Eye)
{
	if (!bRoofs) { bRoofs = true; const drift::Track& T = R.sim.path; for (const drift::Span& Q : T.def.tunnels) for (double S = Q.s0; S <= Q.s1 + .01; S += FMath::Max(1., FMath::Min(2., Q.s1 - S))) { const drift::Proj A = T.At(S); const int32 I = FMath::Clamp(int32(S), 0, T.Length() - 1); Roofs.Add({DriftSpace::Pos(A.cx, A.cy, A.cz), FVector2D(DriftSpace::Dir(std::sin(A.h), 0, std::cos(A.h))), (A.hw + FMath::Max(T.Shoulder(S, 1), T.Shoulder(S, -1)) + .9) * 100, (T.dip.empty() ? A.cy + 5.1 : T.Street(I) - .5) * 100, int8(S < Q.s0 + .5 ? -1 : S > Q.s1 - .5 ? 1 : 0)}); if (S >= Q.s1 - .01) break; } }
	Lids.Reset(); for (const FRoof& Q : Roofs) if (FVector::DistSquared2D(Q.P, Eye.GetLocation()) < FMath::Square(6500.)) Lids.Add(Q); const bool bLids = Lids.Num() > 0;
	const FVector E = Eye.GetLocation(), Fw = Eye.GetUnitAxis(EAxis::X), Rt = Eye.GetUnitAxis(EAxis::Y), Up = Eye.GetUnitAxis(EAxis::Z); const Car& C = R.sim.car; FallT += Dt; const Breeze* Wd = Fx->breeze; const double Wn = Wd ? Wd->Speed(C.x, C.z) * R.sim.lee * (bRain ? 52 : 38) : 0; const FVector Side = Wd ? FVector(Wd->dz * Wn, -Wd->dx * Wn, 0) : bRain ? FVector(-90, -230, 0) : FVector(-40, -120, 0); Blown += Side * Dt; /* deszcz i śnieg niesie ten sam wiatr, który kołysze drzewami */ const FVector Ve = Dt > 1e-4 && FVector::DistSquared(E, EyeWas) < 1e6 ? (E - EyeWas) / Dt : FVector::ZeroVector; EyeWas = E; TArray<FFxCorner>& L = Sky->Quads; L.Reset();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const double Tan = PC && PC->PlayerCameraManager ? FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * .5)) : .6, Px = Tan / 960; const FVector At = DriftSpace::Pos(C.x, C.y, C.z), Hx = DriftSpace::Dir(std::sin(C.yaw), 0, std::cos(C.yaw)), Hy = DriftSpace::Dir(std::cos(C.yaw), 0, -std::sin(C.yaw)); const double Far = FMath::Clamp(FVector::Dist(E, At), 500., 7000.);
	// dwie warstwy: gęsta tuż przed kamerą i rzadsza dalej; krople nie mają stanu, tylko zawijają się w pudle, które jedzie z kamerą
	const int32 N = Seeds.Num(), Near = N * 2 / 5; L.SetNumUninitialized(N * 4); static const FVector2f Q1[4] = {{-1, 0}, {1, 0}, {1, 1}, {-1, 1}}; TArray<uint8> On; On.SetNumZeroed(N);
	ParallelFor(8, [&](int32 J)
	{
		for (int32 I = N * J / 8; I < N * (J + 1) / 8; I++)
		{
			const FVector4f& S = Seeds[I]; const bool bNear = I < Near; const FVector B = bNear ? FVector(1500, 1500, 900) : FVector(5200, 5200, 2600), Mid = E + Fw * (bNear ? 620 : Far * .5 + 1900) + FVector(0, 0, bNear ? 60 : 300); FVector V, P(S.X * B.X, S.Y * B.Y, S.Z * B.Z); double Hw, Al, Sh;
			if (bRain) { V = Side - FVector(0, 0, 860 + S.W * 420); P += Blown - FVector(0, 0, 860 + S.W * 420) * FallT; Hw = .055 + .05 * S.W; Al = .34 + .30 * S.W; Sh = .030; }
			else { const double F = FallT * (.5 + S.W) + S.X * 40; V = Side + FVector(55 * FMath::Sin(F * 1.7), 60 * FMath::Cos(F * 1.3), -(95 + 85 * S.W)); P += Blown - FVector(0, 0, 95 + 85 * S.W) * FallT + FVector(-32 * FMath::Cos(F * 1.7), 46 * FMath::Sin(F * 1.3), 0) / (.5 + S.W); Hw = .24 + .36 * S.Y * S.Y; Al = .92; Sh = .016; }
			const auto Wrap = [](double A, double M) { A = FMath::Fmod(A, M); return A < 0 ? A + M : A; }; P = FVector(Wrap(P.X - Mid.X + B.X * .5, B.X), Wrap(P.Y - Mid.Y + B.Y * .5, B.Y), Wrap(P.Z - Mid.Z + B.Z * .5, B.Z)) + Mid - B * .5; const FVector D = P - E; const double Z = D | Fw; if (Z < 35) continue;
			{ const FVector O = P - At; if (FMath::Abs(O | Hy) < 98 && FMath::Abs(O | Hx) < 235 && O.Z < 140) continue; } // w środku auta nie pada
			const double Edge = FMath::Min3(FMath::Abs(P.X - Mid.X) / B.X, FMath::Abs(P.Y - Mid.Y) / B.Y, 1.), Fade = FMath::SmoothStep(35., bRain ? 230. : 120., Z) * (1 - FMath::SmoothStep(.42, .5, FMath::Max(Edge, FMath::Max(FMath::Abs(P.X - Mid.X) / B.X, FMath::Abs(P.Y - Mid.Y) / B.Y)))); const double Pix = Z * Px * (bRain ? .62 : .75), W = FMath::Max(Hw, Pix); double A = Al * Fade * FMath::Min(1., Hw * 1.6 / W); if (A < .012 || (bLids && Dry(P))) continue;
			const FVector Rel = V - Ve; const double Sp = FMath::Max(Rel.Size(), 1.); const FVector Dr = Rel / Sp; const double Len = FMath::Clamp(Sp * Sh, bRain ? 14. : W * 2, bRain ? 130. : 40.); FVector Sd = (Dr ^ D).GetSafeNormal(); if (Sd.IsZero()) Sd = Rt; if (!bRain) A *= FMath::Sqrt(FMath::Min(1., W * 3 / Len)); const FVector3f H(D), T(D - Dr * Len), X(Sd * W), Cn[4] = {T - X, T + X, H + X, H - X}; const FVector3f Cl = bRain ? FVector3f(.74f, .80f, .88f) : FVector3f(.93f, .95f, .98f); const float Af = float(A);
			for (int32 Q = 0; Q < 4; Q++) L[I * 4 + Q] = {Cn[Q], {Q1[Q], FVector2f(Cl.X * Af, Cl.Y * Af), FVector2f(Cl.Z * Af, Af), FVector2f(1, bRain ? 0 : 1)}}; On[I] = 1;
		}
	});
	int32 K = 0; for (int32 I = 0; I < N; I++) if (On[I]) { if (K != I) FMemory::Memcpy(&L[K * 4], &L[I * 4], sizeof(FFxCorner) * 4); K++; } L.SetNum(K * 4, EAllowShrinking::No);
	if (Drops.Num())
	{
		// rozbryzgi tam, gdzie patrzy kamera: na jezdni i na poboczu
		for (Splat += Dt * 2600; Splat > 1; Splat--)
		{
			FDrop& O = Drops[NextDrop]; NextDrop = (NextDrop + 1) % Drops.Num(); const double Q = FMath::Sqrt(FMath::FRand()), Dst = Far * .55 + 250 + Q * 2400, Sd = (FMath::FRand() - .5) * 2 * (Dst * Tan * .9 + 150); const FVector F2 = FVector(Fw.X, Fw.Y, 0).GetSafeNormal(), P = E + F2 * Dst + FVector(-F2.Y, F2.X, 0) * Sd; double Y; const double Gx = -P.Y / 100, Gz = P.X / 100; if (!Fx->OnRoad(Gx, Gz, Y)) continue; O.P = FVector(P.X, P.Y, Y * 100 + .4); if (bLids && Dry(O.P)) { O.T = 9; continue; } O.T = 0; O.M = .10f + .09f * FMath::FRand(); O.S = .7f + .8f * FMath::FRand();
		}
		for (FDrop& O : Drops)
		{
			if (O.T >= O.M) continue; O.T += float(Dt); const float U = O.T / O.M; if (U >= 1) continue; const FVector D = O.P - E; const double Z = D | Fw; if (Z < 60) continue; const float W = (1.2f + 3.4f * U) * O.S, H = 5.2f * O.S * FMath::Sin(U * 2.6f + .35f), A = .55f * (1 - U) * float(FMath::Min(1., 5 / (Z * Px * 4 + 1))); const FVector3f B(D), X(Rt * W), Y(0, 0, H), Cn[4] = {B - X, B + X, B + X + Y, B - X + Y}; for (int32 Q = 0; Q < 4; Q++) L.Add({Cn[Q], {Q1[Q], FVector2f(.80f * A, .85f * A), FVector2f(.92f * A, A), FVector2f(1, 2)}});
		}
	}
	// latarnie: miękka poświata w wilgotnym powietrzu i cienkie promienie, jak na zdjęciu zrobionym nocą
	for (const FStar& S : Stars)
	{
		const FVector D = S.At - E; const double Z = D | Fw, Ds = D.Size(); if (Z < 150 || Ds > 24000 || FMath::Abs(D | Rt) > Z * Tan * 2.4 + 600) continue; const float M = float(Ds * .01), W = 105 + M * 1.9f, A = float(FMath::Exp(-M * .0065) * smooth(150, 600, Z) * smooth(24000, 19000, Ds) * smooth(-.45, -.2, D.Z / Ds)) * 1.35f; /* z góry żarówkę zasłania klosz */ const FVector3f C(D * (1 - 45 / Ds)), X(Rt * W), Y(Up * W), Cn[4] = {C - X - Y, C + X - Y, C + X + Y, C - X + Y}; for (int32 Q = 0; Q < 4; Q++) L.Add({Cn[Q], {Q1[Q], FVector2f(S.C.R * A, S.C.G * A), FVector2f(S.C.B * A, 0), FVector2f(0, 3)}});
	}
	Sky->Push(E);
}
void ADriftFx::DrawSkids()
{
	SkidM->SetScalarParameterValue(TEXT("Now"), float(Fx->time)); const int32 Size = int32(Fx->skids.size()); if (Drawn == Fx->skidN) return; TSet<int32> Touched; for (int64 N = FMath::Max(Drawn, Fx->skidN - Size); N < Fx->skidN; N++) Touched.Add(int32(N % Size) / PerChunk); Drawn = Fx->skidN; static const FVector2D Side[4] = {{-1, 0}, {1, 0}, {1, 1}, {-1, 1}};
	for (const int32 K : Touched)
	{
		UProceduralMeshComponent* C = Chunks[K]; const int32 From = K * PerChunk, Have = FMath::Min<int64>(Size, Fx->skidN); const auto P0 = [this, From](const float* P) { return DriftSpace::Pos(P[0], P[1], P[2]); }; const bool bNew = !C->GetNumSections(); if (bNew) C->SetWorldLocation(P0(Fx->skids[From].p)); const FVector O = C->GetComponentLocation(); TArray<FVector> P, N; TArray<FVector2D> U0, U1, U2; TArray<int32> Ix; P.Reserve(PerChunk * 4);
		for (int32 I = 0; I < PerChunk; I++) { const bool bHas = From + I < Have; const Skid& S = Fx->skids[bHas ? From + I : From]; for (int32 J = 0; J < 4; J++) { P.Add(P0(S.p + (bHas ? J : 0) * 3) - O); N.Add(FVector::UpVector); U0.Add(Side[J]); U1.Add(FVector2D(J < 2 ? S.i0 : S.i1, S.t)); U2.Add(FVector2D(S.kind, 0)); } if (bNew) for (const int32 J : {0, 1, 2, 0, 2, 3}) Ix.Add(I * 4 + J); }
		if (bNew) { C->CreateMeshSection(0, P, Ix, N, U0, U1, U2, {}, TArray<FColor>(), {}, false); C->SetMaterial(0, SkidM); } else C->UpdateMeshSection(0, P, N, U0, U1, U2, {}, TArray<FColor>(), {});
	}
}
void ADriftFx::DrawLeaves()
{
	for (int32 V = 0; V < Leaves.Num(); V++)
	{
		bool bAny = false; TArray<FTransform>&At = LeafAt[V], &Was = LeafWas[V]; if (LeafMoved[V]) Was = At; for (int32 I = 0; I < LeafOf[V].Num(); I++) { drift::Leaf& L = Fx->leaves[LeafOf[V][I]]; if (!L.moved) continue; L.moved = L.air; bAny = true; const double Ax = L.air ? std::sin(L.a) * 1.3 : 0.12, Az = L.air ? std::cos(L.a * 0.8) * 1.2 : 0.1; const FTransform T(DriftSpace::Rot(1, 0, 0, Ax) * DriftSpace::Rot(0, 1, 0, L.r + L.a * 0.4) * DriftSpace::Rot(0, 0, 1, Az), DriftSpace::Pos(L.x, L.ok ? L.y : -999, L.z), FVector(L.s)); if (FVector::DistSquared(T.GetLocation(), At[I].GetLocation()) > 1e4) Was[I] = T; At[I] = T; }
		if (bAny || LeafMoved[V]) Leaves[V]->BatchUpdateInstancesTransforms(0, At, Was, true, true, false); LeafMoved[V] = bAny;
	}
}
void ADriftFx::DrawClods(std::vector<Clod>& L, UInstancedStaticMeshComponent* C, TArray<FTransform>& At, TArray<FTransform>& Was, bool& bWas, const FVector& Eye)
{
	if (!C) return; bool bAny = false; if (bWas) Was = At; for (int32 I = 0; I < int32(L.size()); I++)
	{
		Clod& O = L[I]; if (!O.moved && !O.fresh) continue; O.moved = false; bAny = true; if (O.r <= 0) { At[I] = Was[I] = FTransform(FQuat::Identity, FVector(0, 0, -1e5), FVector(1e-3)); continue; } const FVector P = DriftSpace::Pos(O.x, O.y, O.z); const double Near = O.on ? 1 : FMath::Clamp((FVector::Dist(P, Eye) / 100 - 1.4) / 2.2, 0., 1.), S = FMath::Max(1e-3, O.r * FMath::Min(1., O.l) * Near); // bryłka tuż przed obiektywem nie zasłania drogi
		At[I] = FTransform(DriftSpace::Rot(1, 0, 0, O.on ? std::fmod(O.a * 0.12, 0.5) : O.a) * DriftSpace::Rot(0, 1, 0, O.b), P, FVector(S, S, S * O.fl)); if (O.fresh) { O.fresh = false; Was[I] = At[I]; const float G = C == Lumps && O.c.r < .3f ? 1.5f : 1.f, X[3] = {O.c.r * G, O.c.g * G, O.c.b * G}; /* ziemia w świetle silnika wychodzi ciemniej niż pobocze */ C->SetCustomData(I, MakeArrayView(X, 3)); }
	}
	if (bAny || bWas) C->BatchUpdateInstancesTransforms(0, At, Was, true, true, false); bWas = bAny;
}
