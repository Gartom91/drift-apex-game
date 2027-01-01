#include "DriftTrackActor.h"
#include "DriftQuality.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DaxFile.h"
#include "Drift/Route.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
void ADriftTrackActor::SetFoliageRender(const FFoliageRender& F, bool bPt, bool bLeafRays)
{
	if (F.bFreezeWpo) F.Component->SetEvaluateWorldPositionOffset(!bPt);
	if (F.bSkipIndirect) F.Component->SetAffectDynamicIndirectLighting(!bPt);
	const bool bTrace = F.Rays == EFoliageRays::Always
		|| (F.Rays == EFoliageRays::LumenOrPathTracing && (bPt || bLeafRays))
		|| (F.Rays == EFoliageRays::PathTracingOnly && bPt);
	F.Component->SetVisibleInRayTracing(bTrace);
}
void ADriftTrackActor::RenderMode(bool bPt, bool bLeafRays, const FVector& Eye)
{
	if (bPt == bRenderPt)
	{
		if (bLeafRays != bLeaves)
			for (const FFoliageRender& F : Foliage)
				if (F.Rays == EFoliageRays::LumenOrPathTracing) F.Component->SetVisibleInRayTracing(bLeafRays);
		bLeaves = bLeafRays;
		return;
	}
	bRenderPt = bPt;
	bLeaves = bLeafRays;
	Forest.Reset(); // wychylenia z poprzedniego trybu; następny krok wiatru ustawi drzewa od nowa
	Forest.bPathTracing = bPt;
	Plants.RenderMode(bPt);
	for (FWood& Wood : Woods)
	{
		if (Wood.Rays) Wood.C->SetAffectDynamicIndirectLighting(true);
		Wood.Rays = 0;
	}
	for (FTuft& Tuft : Tufts) Tuft.bOn = false;
	for (const FFoliageRender& F : Foliage) SetFoliageRender(F, bPt, bLeafRays);
	WoodAt = TuftAt = LampAt = -1;
	Rays(Eye);
	Lights(Eye);
	Life.RenderMode(bPt);
	Traffic.RenderMode(bPt);
}
// drift.Rays <nazwy po przecinku>: wyjmuje podane siatki z obliczeń promieni (do mierzenia kosztów)
static FAutoConsoleCommandWithWorldAndArgs CmdRays(TEXT("drift.Rays"), TEXT("Siatki niewidoczne dla promieni, np. grass*;fir_*"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (!A.Num()) return; TArray<FString> L; A[0].ParseIntoArray(L, TEXT(";")); int32 N = 0; int64 T = 0; for (TActorIterator<ADriftTrackActor> It(W); It; ++It) { TArray<UStaticMeshComponent*> C; It->GetComponents(C); for (UStaticMeshComponent* K : C) if (K->GetStaticMesh()) for (const FString& Q : L) if (K->GetStaticMesh()->GetName().MatchesWildcard(Q.Replace(TEXT("+"), TEXT("")))) { K->SetVisibleInRayTracing(Q[0] == TEXT('+')); /* „+nazwa” z powrotem pokazuje siatkę promieniom */ const auto* I = Cast<UInstancedStaticMeshComponent>(K); const int32 M = I ? I->GetInstanceCount() : 1; N += M; T += int64(M) * K->GetStaticMesh()->GetNumTriangles(0); break; } } UE_LOG(LogDrift, Display, TEXT("Promienie omijają %s: %d sztuk, %lld tys. trójkątów"), *A[0], N, T / 1000); }));
void ADriftTrackActor::Lights(const FVector& Eye)
{
	const int32 N = Lamps.Num(); if (!N) return; const FVector2D E(Eye); if (LampAt >= 0 && FVector2D::Distance(E, LampEye) > 3000) LampAt = -1; /* nowe miejsce kamery: wszystkie naraz */ LampEye = E; const int32 Look = LampAt < 0 ? N : FMath::Min(N, 220); if (LampAt < 0) LampAt = 0;
	for (int32 I = 0; I < Look; I++) { FLamp& L = Lamps[LampAt]; LampAt = (LampAt + 1) % N; const float K = bRenderPt && L.bRasterOnly ? 0.f : FMath::Clamp(float((L.Far - FVector2D::Distance(E, L.At)) / (L.Far * .3)), 0.f, 1.f), To = FMath::RoundToFloat(K * 12) / 12; if (To == L.On) continue; if ((To > 0) != (L.On > 0)) L.P->SetVisibility(To > 0); if (To > 0) L.P->SetIntensity(L.Power * To); L.On = To; }
}
void ADriftTrackActor::Rays(const FVector& Eye)
{
	if (!bRenderPt) return;
	// odbite promienie nie szukają dalekich drzew: ich światło i tak nie dociera do okolicy auta, a sam obraz i cienie zostają
	if (const int32 M = Woods.Num(); M && (Thrift & 6))
	{
		int32 Left = WoodAt < 0 ? M : 2; const int32 Look = WoodAt < 0 ? M : FMath::Min(M, 160); if (WoodAt < 0) WoodAt = 0;
		for (int32 I = 0; I < Look && Left; I++) { FWood& Q = Woods[WoodAt]; WoodAt = (WoodAt + 1) % M; if (!Q.C) continue; const double D = FVector2D::Distance(FVector2D(Eye), FVector2D(Q.Box.GetClosestPointTo(FVector(Eye.X, Eye.Y, Q.Box.Min.Z)))) / 100, Hy = 12; const auto Over = [&](double At, bool bWas) { return D > At + (bWas ? -Hy : Hy); }; const int32 To = (Thrift & 4) && Over(1300, Q.Rays == 2) ? 2 : (Thrift & 2) && Over(110, Q.Rays >= 1) ? 1 : 0; if (To == Q.Rays) continue; if ((To == 2) != (Q.Rays == 2)) Q.C->SetVisibleInRayTracing(To != 2); Q.C->SetAffectDynamicIndirectLighting(!To); Q.Rays = To; Left--; }
	}
	if (!Tufts.Num()) return; const int32 N = Tufts.Num(), Look = TuftAt < 0 ? N : FMath::Min(N, 240); int32 Left = TuftAt < 0 ? N : 3; if (TuftAt < 0) TuftAt = 0;
	for (int32 I = 0; I < Look && Left; I++) { FTuft& T = Tufts[TuftAt]; TuftAt = (TuftAt + 1) % N; const double D = FVector2D::Distance(FVector2D(Eye), FVector2D(T.Box.GetClosestPointTo(FVector(Eye.X, Eye.Y, T.Box.Min.Z)))); const bool bOn = D < (T.bOn ? 7000 : 5500); if (bOn == T.bOn || !T.C) continue; T.bOn = bOn; T.C->SetVisibleInRayTracing(bOn); Left--; }
}
ADriftTrackActor::ADriftTrackActor() { RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Static); }
static FVector Vec(const TArray<TSharedPtr<FJsonValue>>& A) { return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); }
static FLinearColor Col(const TArray<TSharedPtr<FJsonValue>>& A) { return FLinearColor(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); }
UMaterialInterface* FDriftTheme::Material(const TCHAR* Name) const
{
	const FString Own = FString::Printf(TEXT("/Game/Drift/Materials/%s/M_%s"), *Id, Name); if (Id != TEXT("akiyama") && FPackageName::DoesPackageExist(Own)) return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.M_%s"), *Own, Name)); return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Drift/Materials/M_%s.M_%s"), Name, Name));
}
void ADriftTrackActor::Cutaway(bool bTop, const FVector& Car)
{
	const double T0 = FPlatformTime::Seconds(); const bool bMode = bRenderPt != bPlanPt, bNow = !bPlan; if (!bPlan) // wszystko, co się wczytuje i szuka, dzieje się raz, na ekranie ładowania
	{
		bPlan = true; TMap<FString, UObject*> Seen; TInlineComponentArray<UPrimitiveComponent*> L(this); const auto Pair = [&](UObject* A, const FString& P) -> UObject* { if (UObject** Q = Seen.Find(P)) return *Q; UObject* B = FPackageName::DoesPackageExist(P) ? LoadObject<UObject>(nullptr, *(P + TEXT(".") + FPaths::GetBaseFilename(P))) : nullptr; if (B) CutKeep.Add(B); if (FParse::Param(FCommandLine::Get(), TEXT("DriftCuts"))) UE_LOG(LogDrift, Display, TEXT("Zanikanie: %s -> %s"), *GetNameSafe(A), *GetNameSafe(B)); return Seen.Add(P, B); }; const bool bRays = FDriftQuality::SupportsPathTracing();
		for (UPrimitiveComponent* C : L)
		{
			if (UInstancedStaticMeshComponent* T = Cast<UInstancedStaticMeshComponent>(C)) if (UStaticMesh* S = T->GetStaticMesh()) if (const FString P = S->GetOutermost()->GetName(); P.StartsWith(TEXT("/Game/Drift/trees/"))) if (UObject* B = Pair(S, P + TEXT("_cut"))) Plan.Add({C, -1, S, B, 0, bRays ? Pair(S, P + TEXT("_pt")) : nullptr});
			for (int32 I = 0; I < C->GetNumMaterials(); I++) if (UMaterialInterface* M = C->GetMaterial(I); M && !M->IsA<UMaterialInstanceDynamic>()) if (const FString N = M->GetName(), P = M->GetOutermost()->GetName(); N.StartsWith(TEXT("M_")) && P.StartsWith(TEXT("/Game/Drift/Materials"))) if (UObject* B = Pair(M, FPaths::GetPath(P) / (TEXT("MF_") + N.RightChop(2)))) Plan.Add({C, I, M, B});
		}
		UE_LOG(LogDrift, Display, TEXT("Widok z góry: %d powierzchni może zanikać, przygotowanie %.0f ms"), Plan.Num(), (FPlatformTime::Seconds() - T0) * 1000);
	}
	// promienie nie widzą wokseli, więc przy path tracingu każda kamera dostaje osobny komplet drzew (*_pt) z pełnymi koronami
	if (bTop != bThin || bMode) { bThin = bTop; bPlanPt = bRenderPt; PlanAt = 0; if (SampleAt < Plan.Num() * 2) SampleAt = 0; for (FPlan& Q : Plan) if (const UPrimitiveComponent* C = Q.C.Get()) Q.Far = C->Bounds.GetBox().ComputeSquaredDistanceToPoint(Car); Plan.Sort([](const FPlan& A, const FPlan& B) { return A.Far < B.Far; }); }
	for (; PlanAt < Plan.Num(); PlanAt++) // w czasie jazdy najwyżej milisekunda na klatkę, od najbliższych
	{
		const FPlan& Q = Plan[PlanAt]; const bool bHere = bMode && Q.Far < FMath::Square(80000.); // zmiana trybu: pod planszą tylko drzewa do 800 m, bo trasa bez końca ma ich kilka razy więcej
		if (!bNow && !bHere && PlanAt % 8 == 0 && FPlatformTime::Seconds() - T0 > .001) return; UPrimitiveComponent* C = Q.C.Get(); if (!C) continue; UObject* To = bPlanPt && Q.Ray ? Q.Ray : bThin ? Q.Cut : Q.Own;
		if (Q.Slot >= 0) { C->SetMaterial(Q.Slot, CastChecked<UMaterialInterface>(To)); continue; } UStaticMeshComponent* T = CastChecked<UStaticMeshComponent>(C); TArray<UMaterialInterface*> Was = T->GetMaterials(); T->SetStaticMesh(CastChecked<UStaticMesh>(To)); for (int32 I = 0; I < Was.Num(); I++) if (T->GetMaterial(I) != Was[I]) T->SetMaterial(I, Was[I]);
	}
}
bool ADriftTrackActor::Rehearse(AActor* Car, int32 Few)
{
	if (Car && Few > 1 && !bSpares) { bSpares = true; Spares(Car); } if (!bPlan || !Car) return true; for (; SampleAt < Plan.Num() * 2; SampleAt++)
	{
		const FPlan& Q = Plan[SampleAt / 2]; const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(Q.C.Get()); UObject* What = SampleAt & 1 ? Q.Cut : Q.Own; UStaticMesh* S = Q.Slot < 0 ? Cast<UStaticMesh>(What) : C ? C->GetStaticMesh().Get() : nullptr; if (!C || !S) continue;
		const bool bMany = C->IsA<UInstancedStaticMeshComponent>() && !S->HasValidNaniteData(); bool bWas = false; Sampled.Add(What->GetPathName() + (S->HasValidNaniteData() ? TEXT("n") : bMany ? TEXT("i") : TEXT("")), &bWas); if (bWas) continue;
		UStaticMeshComponent* T = bMany ? NewObject<UInstancedStaticMeshComponent>(Car) : NewObject<UStaticMeshComponent>(Car); T->SetMobility(EComponentMobility::Movable); T->SetupAttachment(Car->GetRootComponent()); T->SetUsingAbsoluteRotation(true); T->SetCollisionEnabled(ECollisionEnabled::NoCollision); T->SetGenerateOverlapEvents(false); T->SetCastShadow(false); T->bAffectDistanceFieldLighting = false; T->SetStaticMesh(S);
		for (int32 I = 0; I < C->GetNumMaterials() && I < T->GetNumMaterials(); I++) if (Q.Slot != I) T->SetMaterial(I, C->GetMaterial(I)); if (Q.Slot >= 0) T->SetMaterial(Q.Slot, CastChecked<UMaterialInterface>(What)); const FBoxSphereBounds B = S->GetBounds(); const double K = 90 / FMath::Max(1., B.SphereRadius); T->SetRelativeScale3D(FVector(K)); T->SetRelativeLocation(FVector(0, 0, -4500) - B.Origin * K); if (bMany) CastChecked<UInstancedStaticMeshComponent>(T)->AddInstance(FTransform::Identity); T->RegisterComponent(); if (--Few > 0) continue; SampleAt++; if (SampleAt >= Plan.Num() * 2) break; return false;
	}
	if (Sampled.Num()) { UE_LOG(LogDrift, Display, TEXT("Próbki materiałów obu widoków: %d"), Sampled.Num()); Sampled.Empty(); } return true;
}
bool ADriftTrackActor::Build(const FString& Track, const drift::Route* Way)
{
	FParse::Value(FCommandLine::Get(), TEXT("DriftThrift="), Thrift); /* do mierzenia: suma 1 drobne rośliny, 2 dalekie drzewa, 4 bardzo dalekie drzewa */ Folder = Track; FDaxFile F; if (!F.Load(FPaths::ProjectContentDir() / TEXT("Drift") / Track + TEXT(".dat"), /*bTrack=*/true)) return false; const double T0 = FPlatformTime::Seconds(); Id = DriftBase(Track); if (Way) { F.Relay(*Way); UE_LOG(LogDrift, Display, TEXT("Rozstawienie odcinków: %.2f s"), FPlatformTime::Seconds() - T0); }
	const TSharedPtr<FJsonObject> H = F.Head, T = H->GetObjectField(TEXT("track")); SunDir = Vec(T->GetArrayField(TEXT("sun"))).GetSafeNormal(); SunColour = Col(T->GetArrayField(TEXT("sunCol"))); FogColour = Col(T->GetArrayField(TEXT("fogCol"))); SunPower = T->GetNumberField(TEXT("sunI")); Exposure = T->GetNumberField(TEXT("exposure"));
	{ const auto N = [&T](const TCHAR* K) { double V = 0; T->TryGetNumberField(K, V); return V; }; T->TryGetStringField(TEXT("theme"), Theme.Id); T->TryGetStringField(TEXT("cover"), Theme.Cover); T->TryGetBoolField(TEXT("night"), Theme.bNight); Theme.Wet = N(TEXT("wet")); Theme.Wind = N(TEXT("wind")); Theme.Rain = N(TEXT("rain")); Theme.Snowfall = N(TEXT("snowfall")); Theme.Leaves = N(TEXT("leaves")); Theme.Headlights = N(TEXT("headlights")); Theme.LampEvery = N(TEXT("lampEvery")); Theme.Mist = N(TEXT("mist")); }
	const FString Dir = FString::Printf(TEXT("/Game/Drift/%s/"), *Track); const auto Mesh = [&](const FString& N) { UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *(Dir + N + TEXT(".") + N)); if (!M && !Missing++) UE_LOG(LogDrift, Error, TEXT("Brak siatki %s%s"), *Dir, *N); return M; };
	const auto Common = [this](UPrimitiveComponent* C) { C->SetMobility(EComponentMobility::Static); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bAffectDistanceFieldLighting = false; Parts.Add(C); };
	// siatki stojące w jednym miejscu: teren, odcinki drogi, daleki plan
	for (const TSharedPtr<FJsonValue>& V : H->GetArrayField(TEXT("place")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); const FString Mat = O->GetStringField(TEXT("mat")); FString Nm = O->GetStringField(TEXT("name")); if (int32 U; Nm.FindChar(TEXT('@'), U)) Nm.LeftInline(U); if (Mat == TEXT("decal") && (Theme.Id == TEXT("winter") || Theme.Id == TEXT("mud"))) continue; /* stare ślady opon na asfalcie: tu przykrywa je śnieg albo błoto, a sterczały ponad koleiny */ UStaticMesh* M = Mesh(Nm); if (!M) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); Common(C); C->SetStaticMesh(M); Placed.Add(O->GetStringField(TEXT("name")), C); C->SetRelativeLocation(Vec(O->GetArrayField(TEXT("at")))); C->SetCustomPrimitiveDataFloat(0, O->GetNumberField(TEXT("s0")));
		if (Mat == TEXT("decal") || Mat == TEXT("glow")) C->SetCastShadow(false); C->RegisterComponent();
	}
	// drzewa z Tools/trees.py zastępują bryły z oryginału w tych samych miejscach: gatunek, wysokość, obrót i barwa bez zmian
	struct FTree { UStaticMesh* Mesh; double Height; TArray<FTransform> At; TArray<FVector3f> Tint; int32 End = 0; bool bOwn = false, bShadow = true; }; TMap<FString, TArray<FTree>> Kinds; if (FString J; !FParse::Param(FCommandLine::Get(), TEXT("DriftOldTrees")) && FFileHelper::LoadFileToString(J, *(FPaths::ProjectContentDir() / TEXT("Drift/trees.json")))) { TSharedPtr<FJsonObject> O; if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) && O) for (const auto& K : O->GetObjectField(TEXT("kinds"))->Values) for (const TSharedPtr<FJsonValue>& V : K.Value->AsArray()) { const FString N = V->AsArray()[0]->AsString(); if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/trees/%s.%s"), *N, *N))) Kinds.FindOrAdd(FString(K.Key)).Add({M, V->AsArray()[1]->AsNumber() * 100}); else Missing++; } }
	// trawy i opadłe liście z Tools/grass.py; „own": roślina ma własne barwy, a z odcienia gry zostaje sama jasność
	if (FString J; !FParse::Param(FCommandLine::Get(), TEXT("DriftOldGrass")) && FFileHelper::LoadFileToString(J, *(FPaths::ProjectContentDir() / TEXT("Drift/grass.json")))) { TSharedPtr<FJsonObject> O; if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) && O) for (const auto& K : O->Values) { const TSharedPtr<FJsonObject> G = K.Value->AsObject(); for (const TSharedPtr<FJsonValue>& V : G->GetArrayField(TEXT("list"))) { const FString N = V->AsString(); if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/grass/%s.%s"), *N, *N))) Kinds.FindOrAdd(FString(K.Key)).Add({M, G->GetNumberField(TEXT("h")) * 100, {}, {}, int32(G->GetNumberField(TEXT("end"))), G->GetNumberField(TEXT("own")) > 0, G->GetNumberField(TEXT("shadow")) > 0}); else Missing++; } } }
	const auto Species = [&](const FString& Mesh) -> TArray<FTree>* { FString K = Mesh; int32 U; if (K.FindLastChar('_', U)) K.LeftInline(U); while (K.Len() && FChar::IsDigit(K[K.Len() - 1])) K.LeftChopInline(1); return Kinds.Find(K); };
	// las, trawa, głazy, słupki: instancje z kolorem w trzech liczbach
	const bool bPt = FDriftQuality::PathTracing(), bCanPt = FDriftQuality::SupportsPathTracing();
	bRenderPt = Forest.bPathTracing = Plants.bRays = bPt;
	bLeaves = FDriftQuality::LeafRays();
	const float Keep = FDriftQuality::Plants();
	for (const TSharedPtr<FJsonValue>& V : H->GetArrayField(TEXT("inst")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); const FString Kind = O->GetStringField(TEXT("kind")); bool bRock = false; UStaticMesh* M = Mesh(O->GetStringField(TEXT("mesh"))); if (!M) continue; const int32 N = O->GetIntegerField(TEXT("n"));
		// oryginał dopiero w grze wypełniał uproszczone poziomy roślin z bliska, w danych stoją wszystkie w jednym punkcie
		if (Kind != TEXT("far") && N > 100 && O->GetStringField(TEXT("mesh")).StartsWith(TEXT("prop_"))) { const float* E = F.At<float>(int64(O->GetNumberField(TEXT("o")))); if (E[9] == E[(N - 1) * 12 + 9] && E[10] == E[(N - 1) * 12 + 10]) continue; }
		if (Kind == TEXT("fern") && Id == TEXT("canyon")) continue; /* paprocie nie rosną na pustyni */ if (Kind == TEXT("plant")) { FString R = O->GetStringField(TEXT("mesh")); R.RemoveFromEnd(TEXT("_plant")); if (UStaticMesh* Q = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/cacti/%s.%s"), *R, *R))) M = Q; } Instances += N; if (Kind == TEXT("rockM") && !FParse::Param(FCommandLine::Get(), TEXT("DriftOldRocks"))) { FString R = O->GetStringField(TEXT("mesh")); R.RemoveFromEnd(TEXT("_rockM")); if (UStaticMesh* Q = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/rocks/%s.%s"), *R, *R))) { M = Q; bRock = true; } }
		if (TArray<FTree>* L = Kind == TEXT("leaf") || Kind == TEXT("fir") || Kind == TEXT("grass") || Kind == TEXT("leafs") ? Species(O->GetStringField(TEXT("mesh"))) : nullptr; L && L->Num())
		{
			const float* A = F.At<float>(int64(O->GetNumberField(TEXT("o")))); const uint8* K = O->HasField(TEXT("c")) ? F.At<uint8>(int64(O->GetNumberField(TEXT("c")))) : nullptr; /* odmianę losuje położenie z banku, bo według niego policzono pnie do zderzeń */ const float* Wb = O->HasField(TEXT("w")) ? F.At<float>(int64(O->GetNumberField(TEXT("w")))) : nullptr; const FBoxSphereBounds Bs = M->GetBounds(); const double Old = Bs.Origin.Z + Bs.BoxExtent.Z;
			for (int32 I = 0; I < N; I++, A += 12)
			{
				// spośród odmian o zbliżonej wysokości losuje jedną, żeby liście miały naturalną wielkość niezależnie od skali drzewa
				const double H = Old * FVector(A[6], A[7], A[8]).Size(); FRandomStream R(int32((Wb ? Wb[I * 2] : A[9]) * 7) ^ int32((Wb ? Wb[I * 2 + 1] : A[10]) * 13)); if (Keep < 1 && (Kind == TEXT("grass") || Kind == TEXT("leafs")) && FRandomStream(int32(A[9] * 3) ^ int32(A[10] * 29)).FRand() > Keep) continue; int32 Best = 0; double Cost = 1e9; for (int32 J = 0; J < L->Num(); J++) { const double Q = FMath::Max(0., FMath::Abs(FMath::Loge(H / (*L)[J].Height)) - .30) + R.FRand() * .05; if (Q < Cost) { Cost = Q; Best = J; } }
				FTree& T = (*L)[Best]; const FMatrix X(FVector(A[0], A[1], A[2]).GetSafeNormal(), FVector(A[3], A[4], A[5]).GetSafeNormal(), FVector(A[6], A[7], A[8]).GetSafeNormal(), FVector::ZeroVector); T.At.Add(FTransform(FQuat(X), FVector(A[9], A[10], A[11]), FVector(H / T.Height))); { FVector3f Q = K ? FDaxFile::Colour(K + I * 4) : FVector3f(1, 1, 1); if (T.bOwn) Q = FVector3f(FMath::Clamp(Q.Y / .24f, .75f, 1.25f)); T.Tint.Add(Q); }
			}
			continue;
		}
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); Common(C); C->SetStaticMesh(M); if (bRock) if (UMaterialInterface* Own = Theme.Material(TEXT("boulder"))) C->SetMaterial(0, Own); ByName.FindOrAdd(O->GetStringField(TEXT("mesh"))).Add(C); C->NumCustomDataFloats = 3; C->PerInstanceSMData.SetNumUninitialized(N); C->PerInstanceSMCustomData.SetNumUninitialized(N * 3);
		const float* A = F.At<float>(int64(O->GetNumberField(TEXT("o")))); const uint8* K = O->HasField(TEXT("c")) ? F.At<uint8>(int64(O->GetNumberField(TEXT("c")))) : nullptr;
		for (int32 I = 0; I < N; I++, A += 12) { C->PerInstanceSMData[I].Transform = FMatrix(FVector(A[0], A[1], A[2]), FVector(A[3], A[4], A[5]), FVector(A[6], A[7], A[8]), FVector(A[9], A[10], A[11])); const FVector3f Q = K ? FDaxFile::Colour(K + I * 4) : FVector3f(1, 1, 1); for (int32 J = 0; J < 3; J++) C->PerInstanceSMCustomData[I * 3 + J] = Q[J]; if (O->GetStringField(TEXT("mesh")).StartsWith(TEXT("ul_wiadukt"))) Decks.Add(FTransform(C->PerInstanceSMData[I].Transform)); }
		const bool Small = Kind == TEXT("grass") || Kind == TEXT("fern") || Kind == TEXT("shrub") || Kind == TEXT("leafs"), Far = Kind == TEXT("far");
		if (Small) { const int32 End = Kind == TEXT("grass") ? 9000 : Kind == TEXT("leafs") ? 6000 : 16000; C->SetCullDistances(End * 3 / 4, End); C->LDMaxDrawDistance = End + 14000; C->SetCastShadow(Kind != TEXT("grass") && Kind != TEXT("leafs")); C->bCastContactShadow = true; }
		if (Far) C->SetCastShadow(false);
		C->WorldPositionOffsetDisableDistance = Small ? 5000 : 9000;
		const bool bFallbackLeaf = Kind == TEXT("leaf") || Kind == TEXT("fir");
		const bool bPtOnly = Small || Far || bFallbackLeaf;
		if (bPtOnly || Kind == TEXT("plant"))
		{
			// Liście bez danych Lumena zostają poza jego sceną promieni.
			const EFoliageRays Rays = bPtOnly ? EFoliageRays::PathTracingOnly : EFoliageRays::Always;
			const FFoliageRender& Render = Foliage.Add_GetRef({C, Rays, !Far, Small && (Thrift & 1)});
			SetFoliageRender(Render, bPt, bLeaves);
		}
		// wiatr nie odświeża cieni: inaczej silnik co klatkę rysuje cień całego lasu od nowa (11 ms zamiast ok. 1 ms)
		C->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static; C->RegisterComponent();
	}
	// las w kwadratach: kołysze się tylko okolica auta, więc silnik odświeża kilka małych grup, a nie wszystkie drzewa trasy naraz
	double Square = 9600; FParse::Value(FCommandLine::Get(), TEXT("DriftSquare="), Square); if (Square > 0) for (auto& K : Kinds) if (K.Key != TEXT("log"))
	{
		TArray<FTree> Cut; for (FTree& Q : K.Value) { if (Q.End && !bCanPt) { Cut.Add(MoveTemp(Q)); continue; } const double Side = Q.End ? 4800 : Square; /* przy śledzeniu ścieżek także trawa: promienie widzą tylko okolicę auta */ TMap<FIntPoint, int32> In; for (int32 I = 0; I < Q.At.Num(); I++) { const FVector P = Q.At[I].GetLocation(); const FIntPoint Key(FMath::FloorToInt32(P.X / Side), FMath::FloorToInt32(P.Y / Side)); int32* At = In.Find(Key); if (!At) { At = &In.Add(Key, Cut.Num()); FTree& N = Cut.AddDefaulted_GetRef(); N.Mesh = Q.Mesh; N.Height = Q.Height; N.End = Q.End; N.bOwn = Q.bOwn; N.bShadow = Q.bShadow; } Cut[*At].At.Add(Q.At[I]); Cut[*At].Tint.Add(Q.Tint[I]); } } K.Value = MoveTemp(Cut);
	}
	for (auto& K : Kinds) for (FTree& Q : K.Value)
	{
		if (!Q.At.Num()) continue; UInstancedStaticMeshComponent* C = Q.End || K.Key == TEXT("log") ? NewObject<UInstancedStaticMeshComponent>(this) : NewObject<UDriftForest>(this); Common(C); if (K.Key == TEXT("log")) Fallen.Add(C); else if (!Q.End) Trees.Add(C); C->SetStaticMesh(Q.Mesh); const int32 Nf = Q.End ? 3 : FDriftPlants::Floats; C->NumCustomDataFloats = Nf; C->PerInstanceSMData.SetNumUninitialized(Q.At.Num()); C->PerInstanceSMCustomData.SetNumZeroed(Q.At.Num() * Nf); for (int32 I = 0; I < Q.At.Num(); I++) { C->PerInstanceSMData[I].Transform = Q.At[I].ToMatrixWithScale(); for (int32 J = 0; J < 3; J++) C->PerInstanceSMCustomData[I * Nf + J] = Q.Tint[I][J]; }
		if (!Q.End && K.Key != TEXT("log")) { const FVector E = Q.Mesh->GetBounds().BoxExtent; const bool bBush = K.Key == TEXT("bush") || K.Key == TEXT("tall") || K.Key == TEXT("low"); for (int32 I = 0; I < Q.At.Num(); I++) { const double Sc = Q.At[I].GetScale3D().X, H = Q.Height * Sc / 100; const bool bPtOnly = H <= 3.2 && !(bBush && H > .45); if (!bPtOnly || bCanPt) Forest.Add(CastChecked<UDriftForest>(C), I, Q.At[I], H, bBush || H <= 3.2, bPtOnly); Plants.Add(C, I, Q.At[I], H, FMath::Min(E.X, E.Y) * Sc / 100 * (bBush || K.Key == TEXT("fir") ? .72 : .4), bBush ? FDriftPlants::Bush : H >= 4.75 ? FDriftPlants::Tree : K.Key == TEXT("dead") ? FDriftPlants::Dry : FDriftPlants::Young); } }
		if (Theme.Id != TEXT("akiyama")) for (int32 I = 0; I < C->GetNumMaterials(); I++) if (UMaterialInterface* M = C->GetMaterial(I)) { FString N = M->GetName(); if (N.RemoveFromStart(TEXT("M_"))) if (UMaterialInterface* Own = Theme.Material(*N); Own && Own != M) C->SetMaterial(I, Own); }
		if (Q.End) { C->SetCullDistances(Q.End * 3 / 4, Q.End); C->SetCastShadow(Q.bShadow); C->bCastContactShadow = true; }
		// Promienie widzą rośliny bez drgań materiału, więc PT potrzebuje też nieskorygowanych wektorów ruchu.
		const EFoliageRays Rays = Q.End ? EFoliageRays::NearCamera : EFoliageRays::LumenOrPathTracing;
		const FFoliageRender& Render = Foliage.Add_GetRef({C, Rays, true, Q.End && (Thrift & 1)});
		SetFoliageRender(Render, bPt, bLeaves);
		if (bCanPt && (Q.End || K.Key != TEXT("log")))
		{
			FBox Bounds(ForceInit);
			for (const FTransform& X : Q.At) Bounds += X.GetLocation();
			if (Q.End) Tufts.Add({C, Bounds, false});
			else Woods.Add({C, Bounds, 0});
		}
		C->WorldPositionOffsetDisableDistance = Q.End ? 4000 : 6000; C->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static; if (C->IsA<UDriftForest>()) { C->SetMobility(EComponentMobility::Movable); C->SetHasPerInstancePrevTransforms(true); } C->RegisterComponent();
	}
	// noc: barwy świateł z sky_<motyw>.json; neonSat to nasycenie szyldów, street to barwa latarni i siła przebarwienia
	double Pure = 1, Shine = 1; FLinearColor Post(1, 1, 1, 0); if (FString J; Theme.bNight && FFileHelper::LoadFileToString(J, *(FPaths::ProjectContentDir() / TEXT("Drift/sky_") + Theme.Id + TEXT(".json")))) { TSharedPtr<FJsonObject> O; if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) && O) { O->TryGetNumberField(TEXT("neonSat"), Pure); O->TryGetNumberField(TEXT("star"), Shine); const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (O->TryGetArrayField(TEXT("street"), A) && A->Num() > 3) Post = FLinearColor((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber(), (*A)[3]->AsNumber()); } }
	for (const TSharedPtr<FJsonValue>& V : T->GetArrayField(TEXT("lamps")))
	{
		const TArray<TSharedPtr<FJsonValue>>& L = V->AsArray(); if (L[6]->AsNumber() < 0) { Vents.Add(Vec(L)); continue; } const bool bRasterOnly = (Thrift & 8) && Theme.bNight && L[6]->AsNumber() < 45; /* promienie same trafiają w świecące szyldy i witryny, więc ich małe lampy zastępcze liczyłyby to światło drugi raz */ const bool bStreet = Theme.bNight && L[6]->AsNumber() > 160; UPointLightComponent* P = bStreet ? NewObject<USpotLightComponent>(this) : NewObject<UPointLightComponent>(this); if (bStreet) { USpotLightComponent* S = CastChecked<USpotLightComponent>(P); S->SetInnerConeAngle(38); S->SetOuterConeAngle(76); S->SetRelativeRotation(FRotator(-90, 0, 0)); } /* latarnia świeci w dół, a nie we wszystkie strony */ P->SetupAttachment(RootComponent); P->SetMobility(Theme.bNight ? EComponentMobility::Movable : EComponentMobility::Stationary); P->SetRelativeLocation(Vec(L)); FLinearColor Lc(L[3]->AsNumber(), L[4]->AsNumber(), L[5]->AsNumber()); if (Theme.bNight) { if (bStreet) Lc = FMath::Lerp(Lc, FLinearColor(Post.R, Post.G, Post.B), Post.A); else { const float G = FMath::Max3(Lc.R, Lc.G, Lc.B) * .80f; Lc = FMath::Lerp(FLinearColor(G, G * .97f, G * .92f), Lc, float(Pure)); } } P->SetLightColor(Lc); if (bStreet && Shine > 0) Stars.Add({Vec(L) + FVector(0, 0, 6), Lc * float(Shine)});
		P->SetIntensityUnits(ELightUnits::Candelas); P->SetIntensity(L[6]->AsNumber() * (bStreet ? 1.3 : 1)); P->SetAttenuationRadius(L[7]->AsNumber() * (bStreet ? 130 : 100)); P->SetSourceRadius(bStreet ? 14 : Theme.bNight ? (L[6]->AsNumber() < 60 ? 5 : 40) : 0); if (Theme.bNight && !bStreet) P->SetSpecularScale(L[6]->AsNumber() < 60 ? .12f : .35f); /* w kałuży odbija się sama oprawa albo neon, a nie biała kula */ P->SetVolumetricScatteringIntensity(bStreet ? 1.f : .35f); P->SetCastShadows(Theme.bNight); const bool bOn = !bPt || !bRasterOnly; P->SetVisibility(bOn); P->RegisterComponent(); if (Theme.bNight) { const FVector Q = P->GetComponentLocation(); Lamps.Add({P, FVector2D(Q), P->Intensity, bStreet ? 60000.f : 30000.f, bOn ? 1.f : 0.f, bRasterOnly}); }
	}
	UE_LOG(LogDrift, Display, TEXT("Trasa %s: %d części, %d instancji, brakujących siatek %d, %.2f s"), *Track, Parts.Num(), Instances, Missing, FPlatformTime::Seconds() - T0); return Missing == 0;
}
