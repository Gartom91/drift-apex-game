// Ruchome otoczenie na ekranie: potrącone przedmioty, przesunięte zapory, pogięte i pęknięte bandy, uginające się drzewa. Obliczenia są w DriftCore/Scenery.
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DriftTrackActor.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
static constexpr int32 ShardKey = -77; // klucz odłamka wśród siatek zapasowych
using namespace drift;
/** Macierz z układu gry na przekształcenie silnika; słupek pochylony w oryginale przez ścięcie dostaje zwykły obrót. */
static FTransform Conv(const M4& A)
{
	const FVector X(A[10], -A[8], A[9]), Y(-A[2], A[0], -A[1]), Z(A[6], -A[4], A[5]), O(A[14] * 100, -A[12] * 100, A[13] * 100); const FVector S(X.Size(), Y.Size(), Z.Size()); if (S.GetMin() < 1e-6) return FTransform(FQuat::Identity, O - FVector(0, 0, 1e5), FVector(1e-3));
	if (FMath::Abs(X | Z) < 1e-3 * S.X * S.Z && FMath::Abs(Y | Z) < 1e-3 * S.Y * S.Z) return FTransform(FMatrix(X, Y, Z, O)); return FTransform(FRotationMatrix::MakeFromZX(Z, X).ToQuat(), O, S);
}
static FVector Up(const V3& P) { return DriftSpace::Pos(P.x, P.y, P.z); }
static FTransform Gone(const FTransform& T) { return FTransform(T.GetRotation(), T.GetLocation() - FVector(0, 0, 1e5), FVector(1e-3)); }
/** Przekształcenie silnika na macierz w układzie gry (odwrotność Conv). */
static M4 Back(const FTransform& T)
{
	M4 A{}; const auto Col = [&A](int32 I, const FVector& V, double K) { A[I] = float(-V.Y * K); A[I + 1] = float(V.Z * K); A[I + 2] = float(V.X * K); }; Col(0, T.TransformVector(FVector(0, -1, 0)), 1); Col(4, T.TransformVector(FVector(0, 0, 1)), 1); Col(8, T.TransformVector(FVector(1, 0, 0)), 1); Col(12, T.GetLocation(), .01); A[15] = 1; return A;
}
bool ADriftTrackActor::Bind(Scenery& S)
{
	for (UInstancedStaticMeshComponent* C : Fallen)
	{
		const FString N = C->GetStaticMesh()->GetName(); ByName.FindOrAdd(N).Add(C); const FBox B = C->GetStaticMesh()->GetBoundingBox(); const double L = (B.Max.Y - B.Min.Y) / 100, R = .21; const V3 Lo{-B.Max.Y / 100, 0, -R}, Hi{-B.Min.Y / 100, 2 * R * .97, R}; // bez sterczących konarów
		for (const FInstancedStaticMeshInstanceData& Q : C->PerInstanceSMData) S.Extra(TCHAR_TO_UTF8(*N), Lo, Hi, 480 * 3.1416 * R * R * L * .82, 1, Back(FTransform(Q.Transform)));
	}
	const double T0 = FPlatformTime::Seconds(); int32 Lost = 0; TSet<UInstancedStaticMeshComponent*> Used; const auto Name = [&S](int I) { return FString(UTF8_TO_TCHAR(S.names[I].n.c_str())); };
	// instancje jednej siatki uporządkowane po położeniu, więc każdy przedmiot trafia na swoją bez przeglądania wszystkich
	struct FAt { double X; UInstancedStaticMeshComponent* C; int32 I; }; TMap<int32, TArray<FAt>> Sorted; const auto Get = [&](int M, const M4& A) { TArray<FAt>* L = Sorted.Find(M); if (!L) { L = &Sorted.Add(M); if (const auto* Q = ByName.Find(Name(M))) for (UInstancedStaticMeshComponent* C : *Q) for (int32 I = 0; I < C->PerInstanceSMData.Num(); I++) L->Add({C->PerInstanceSMData[I].Transform.M[3][0], C, I}); L->Sort([](const FAt& P, const FAt& Q) { return P.X < Q.X; }); }
		const FVector At(A[14] * 100, -A[12] * 100, A[13] * 100); FSlot R; double Best = 4; for (int32 I = Algo::LowerBoundBy(*L, At.X - 2, &FAt::X); I < L->Num() && (*L)[I].X < At.X + 2; I++) { const FAt& Q = (*L)[I]; const FMatrix& W = Q.C->PerInstanceSMData[Q.I].Transform; if (const double D = FVector::DistSquared(W.GetOrigin(), At); D < Best) { Best = D; R.C = Q.C; R.I = Q.I; R.At = FTransform(W); } } if (R.C) Used.Add(R.C); else Lost++; return R; };
	for (const Piece& P : S.pieces) PieceAt.Add(Get(P.mesh, P.m)); for (const Pebble& P : S.pebbles) PebbleAt.Add(Get(P.mesh, P.m)); for (const Post& P : S.posts) PostAt.Add(Get(P.mesh, P.m)); int32 NoRail = 0; for (const auto& R : S.rails) NoRail += !Placed.Contains(UTF8_TO_TCHAR(R->name.c_str()));
	for (UInstancedStaticMeshComponent* C : Used) { C->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Auto; C->SetMobility(EComponentMobility::Movable); }
	// elementy stosów i odmiany tych przedmiotów, które stoją na trasie
	TArray<int32> Need; TSet<int32> Seen; for (const Piece& P : S.pieces) if (!Seen.Contains(P.mesh)) { Seen.Add(P.mesh); Need.Add(P.mesh); } for (int32 I = 0; I < int32(S.names.size()); I++) if (!S.names[I].n.compare(0, 9, "sand_heap")) Need.Add(I); int32 NoPart = 0;
	for (int32 I = 0; I < Need.Num(); I++) { const Scenery::Name& Q = S.names[Need[I]]; const auto More = [&](int M) { if (M >= 0 && !Seen.Contains(M)) { Seen.Add(M); Need.Add(M); } }; for (const auto& E : Q.kit) More(E.mesh); More(Q.hit); More(Q.over); if (I < Need.Num() && (Q.kit.size() || !ByName.Contains(Name(Need[I])))) if (const FString N = Name(Need[I]); !ByName.Contains(N)) { if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/%s/%s.%s"), *Folder, *N, *N))) Spare.Add(Need[I], M); else NoPart++; } }
	if (NoPart) UE_LOG(LogDrift, Error, TEXT("Brak %d siatek elementów i odmian przedmiotów"), NoPart);
	// po jednym niewidocznym kawałku z każdego materiału, żeby pierwsze pęknięcie nie czekało na stany potoku
	TSet<UMaterialInterface*> Mats; for (const auto& R : S.rails) if (UStaticMeshComponent* const* C = Placed.Find(UTF8_TO_TCHAR(R->name.c_str()))) Mats.Add((*C)->GetMaterial(0)); for (UMaterialInterface* M : Mats) { UProceduralMeshComponent* C = MakeSheet(M, FVector(0, 0, -5000)); C->CreateMeshSection(0, {FVector(0, 0, 0), FVector(1, 0, 0), FVector(0, 1, 0)}, {0, 1, 2}, {FVector::UpVector, FVector::UpVector, FVector::UpVector}, {}, {}, {}, {}, TArray<FColor>(), {}, false); C->SetMaterial(0, M); Loose.Add(C); }
	// odłamki: siatka, materiał i stany potoku czekają gotowe, bo pierwszy odłamek wczytywał je w trakcie jazdy (300 ms)
	Chip = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Drift/Materials/M_painted.M_painted")); if (UStaticMesh* Q = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))) { Spare.Add(ShardKey, Q); UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetStaticMesh(Q); C->SetMaterial(0, Chip); C->NumCustomDataFloats = FDriftPlants::Floats; C->bAffectDistanceFieldLighting = false; C->AddInstance(FTransform(FQuat::Identity, FVector(0, 0, -5000), FVector(.01))); C->RegisterComponent(); Loose.Add(C); }
	UE_LOG(LogDrift, Display, TEXT("Ruchome otoczenie: przedmiotów %d, kamieni %d, słupków %d, band i znaków %d, nieodnalezionych %d, w %d grupach, %.2f s"), PieceAt.Num(), PebbleAt.Num(), PostAt.Num(), int32(S.rails.size()), Lost + NoRail, Used.Num(), FPlatformTime::Seconds() - T0); if (Lost + NoRail) UE_LOG(LogDrift, Error, TEXT("Ruchome otoczenie: %d przedmiotów i %d band nie ma na trasie"), Lost, NoRail); return true;
}
void ADriftTrackActor::Spares(AActor* Car)
{
	TSet<FString> Seen; const auto Hang = [&](UStaticMesh* S, UMaterialInterface* M, bool bMany)
	{
		if (!S || !M) return; bool bWas = false; Seen.Add(M->GetPathName() + (S->HasValidNaniteData() ? TEXT("n") : TEXT("s")) + (bMany ? TEXT("i") : TEXT("")), &bWas); if (bWas) return; UStaticMeshComponent* T = bMany ? NewObject<UInstancedStaticMeshComponent>(Car) : NewObject<UStaticMeshComponent>(Car);
		T->SetMobility(EComponentMobility::Movable); T->SetupAttachment(Car->GetRootComponent()); T->SetUsingAbsoluteRotation(true); T->SetCollisionEnabled(ECollisionEnabled::NoCollision); T->SetGenerateOverlapEvents(false); T->SetStaticMesh(S); T->SetMaterial(0, M); const FBoxSphereBounds B = S->GetBounds(); const double K = 60 / FMath::Max(1., B.SphereRadius); T->SetRelativeScale3D(FVector(K)); T->SetRelativeLocation(FVector(0, 0, -4500) - B.Origin * K);
		if (auto* I = Cast<UInstancedStaticMeshComponent>(T)) { I->NumCustomDataFloats = FDriftPlants::Floats; I->bAffectDistanceFieldLighting = false; I->AddInstance(FTransform::Identity); } T->RegisterComponent();
	};
	for (const auto& Q : Spare) if (Q.Key != ShardKey) Hang(Q.Value, Q.Value->GetMaterial(0), true); for (const auto* L : {&PieceAt, &PebbleAt}) for (const FSlot& Q : *L) if (Q.C) Hang(Q.C->GetStaticMesh(), Q.C->GetMaterial(0), true); for (const auto& Q : CarParts) for (const auto& W : Q.Value) if (const UStaticMeshComponent* C = W.Get()) Hang(C->GetStaticMesh(), C->GetMaterial(0), false);
	UE_LOG(LogDrift, Display, TEXT("Próbki odłamków: %d"), Seen.Num());
}
void ADriftTrackActor::Put(const FSlot& S, const FTransform& T) { if (S.C) S.C->UpdateInstanceTransform(S.I, T, false, false, false); }
UProceduralMeshComponent* ADriftTrackActor::MakeSheet(UMaterialInterface* M, const FVector& Origin) { UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->bUseAsyncCooking = false; C->SetRelativeLocation(Origin); C->RegisterComponent(); C->SetMaterial(0, M); return C; }
UPrimitiveComponent* ADriftTrackActor::MakeBody(const Scenery& S, const Body& B)
{
	if (B.shape == Shape::Shred && B.shred)
	{
		const Shred& G = *B.shred; UMaterialInterface* M = nullptr; for (const auto& R : S.rails) if (R->mat == G.mat) if (UStaticMeshComponent* const* C = Placed.Find(UTF8_TO_TCHAR(R->name.c_str()))) { M = (*C)->GetMaterial(0); break; } const int32 N = int32(G.pos.size() / 3); TArray<FVector> P, Nr; TArray<int32> I; TArray<FVector2D> Uv; TArray<FColor> K;
		for (int32 V = 0; V < N; V++) { P.Add(DriftSpace::Pos(G.pos[V * 3], G.pos[V * 3 + 1], G.pos[V * 3 + 2])); Nr.Add(DriftSpace::Dir(G.nor[V * 3], G.nor[V * 3 + 1], G.nor[V * 3 + 2])); Uv.Add(FVector2D(G.uv[V * 2], G.uv[V * 2 + 1])); K.Add(FColor(G.col[V * 4], G.col[V * 4 + 1], G.col[V * 4 + 2], G.col[V * 4 + 3])); I.Add(V); }
		UProceduralMeshComponent* C = MakeSheet(M, FVector::ZeroVector); C->CreateMeshSection(0, P, I, Nr, Uv, K, {}, false); return C;
	}
	UStaticMesh* Mesh = nullptr; UMaterialInterface* M = nullptr; FVector3f Tint(1, 1, 1); if (B.shape == Shape::Mesh) { const FSlot From = B.from == 'k' ? PebbleAt[B.src] : B.from == 'p' ? PieceAt[B.src] : FSlot(); if (From.C) { Mesh = From.C->GetStaticMesh(); M = From.C->GetMaterial(0); for (int32 J = 0; J < 3; J++) Tint[J] = From.C->PerInstanceSMCustomData[From.I * From.C->NumCustomDataFloats + J]; } if (const TObjectPtr<UStaticMesh>* Q = Spare.Find(B.mesh)) { Mesh = *Q; M = Mesh->GetMaterial(0); } }
	else if (B.shape == Shape::Shard) { Mesh = Spare.FindRef(ShardKey); M = Chip; Tint = FVector3f(B.col[0], B.col[1], B.col[2]); }
	else if (B.shape == Shape::Part)
	{
		UStaticMeshComponent* Top = nullptr; if (const auto* L = CarParts.Find(UTF8_TO_TCHAR(B.part.c_str()))) for (const auto& W : *L) if (const UStaticMeshComponent* Q = W.Get()) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Top ? static_cast<USceneComponent*>(Top) : RootComponent.Get()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetStaticMesh(Q->GetStaticMesh()); C->SetMaterial(0, Q->GetMaterial(0)); if (!Top) C->SetRelativeTransform(Conv(B.Matrix())); C->RegisterComponent(); if (!Top) Top = C; } return Top;
	}
	if (!Mesh) return nullptr;
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetStaticMesh(Mesh); C->SetMaterial(0, M); C->NumCustomDataFloats = FDriftPlants::Floats; C->bAffectDistanceFieldLighting = false; C->AddInstance(FTransform::Identity); C->SetCustomData(0, MakeArrayView(&Tint[0], 3)); C->SetRelativeTransform(Conv(B.Matrix())); C->RegisterComponent(); return C;
}
void ADriftTrackActor::Drop(UPrimitiveComponent* C) { if (!C) return; Loose.Remove(C); TArray<USceneComponent*> L; C->GetChildrenComponents(true, L); for (USceneComponent* Q : L) Q->DestroyComponent(); C->DestroyComponent(); }
void ADriftTrackActor::Restore(Scenery& S)
{
	S.restored = false; Plants.Reset(); Struck.Reset(); Forest.Reset(); /* pierwsze ustawienie przypada na koniec odliczania: przechodnie i zwierzęta już tam są i nie mogą zniknąć na oczach */ if (bDriven) Life.Reset(); bDriven = true; for (const int64 K : Moved) { const FSlot& Q = (K >> 32 == 'p' ? PieceAt : K >> 32 == 'k' ? PebbleAt : PostAt)[int32(K & 0xffffffff)]; Put(Q, Q.At); } Moved.Reset(); for (const FSway& Q : Sways) Put(Q.Slot, Q.Slot.At); Sways.Reset();
	for (auto& B : Bodies) Drop(B.Value.C); Bodies.Reset(); for (auto& R : Rails) { if (UStaticMeshComponent* const* C = Placed.Find(UTF8_TO_TCHAR(S.rails[R.Key]->name.c_str()))) (*C)->SetVisibility(true); R.Value->DestroyComponent(); } Rails.Reset(); for (auto& R : S.rails) R->dirty = R->cut = false;
}
void ADriftTrackActor::Sync(Scenery& S)
{
	if (S.restored) Restore(S);
	for (const Scenery::Change& Q : S.changes)
	{
		Moved.Add(int64(Q.what) << 32 | Q.i); if (Q.what == 'k') { if (S.pebbles[Q.i].gone) Put(PebbleAt[Q.i], Gone(PebbleAt[Q.i].At)); } else if (Q.what == 's') Put(PostAt[Q.i], Conv(S.posts[Q.i].m)); else if (S.pieces[Q.i].gone) Put(PieceAt[Q.i], Gone(PieceAt[Q.i].At)); else Put(PieceAt[Q.i], Conv(S.pieces[Q.i].m));
	}
	S.changes.clear();
	// odkształcona banda: nieruchoma siatka znika, a w jej miejsce wchodzi ta sama z bieżącymi wierzchołkami
	for (int32 I = 0; I < int32(S.rails.size()); I++)
	{
		Rail& R = *S.rails[I]; if (!R.dirty) continue; R.dirty = false; UStaticMeshComponent* const* Old = Placed.Find(UTF8_TO_TCHAR(R.name.c_str())); if (!Old) continue; const TObjectPtr<UProceduralMeshComponent>* Have = Rails.Find(I); const FVector O = (*Old)->GetRelativeLocation(); UProceduralMeshComponent* C = Have ? Have->Get() : nullptr; const int32 N = int32(R.pos.size() / 3);
		if (!C) { C = MakeSheet((*Old)->GetMaterial(0), O); C->SetCustomPrimitiveDataFloat(0, (*Old)->GetCustomPrimitiveData().Data.Num() ? (*Old)->GetCustomPrimitiveData().Data[0] : 0); Rails.Add(I, C); (*Old)->SetVisibility(false); }
		TArray<FVector> P, Nr; P.SetNumUninitialized(N); Nr.SetNumUninitialized(N); for (int32 V = 0; V < N; V++) { const float *A = &R.pos[V * 3], *B = &R.nor[V * 3]; P[V] = DriftSpace::Pos(A[0], A[1], A[2]) - O; Nr[V] = DriftSpace::Dir(B[0], B[1], B[2]); }
		if (Have && !R.cut) { C->UpdateMeshSection(0, P, Nr, {}, TArray<FColor>(), {}); continue; }
		// siatka robocza ma krótkie współrzędne tekstury; wzór powtarza się co 100 m, więc odjęcie pełnych setek niczego nie zmienia
		const double Base = N && R.uv[0] > 100 ? FMath::FloorToDouble(R.uv[0] / 100) * 100 : 0; TArray<FVector2D> Uv; TArray<FColor> K; TArray<int32> Ix; Uv.SetNumUninitialized(N); K.SetNumUninitialized(N); for (int32 V = 0; V < N; V++) { Uv[V] = FVector2D(R.uv[V * 2] - Base, R.uv[V * 2 + 1]); K[V] = FColor(R.col[V * 4], R.col[V * 4 + 1], R.col[V * 4 + 2], R.col[V * 4 + 3]); } Ix.Reserve(int32(R.idx.size()));
		for (size_t T = 0; T + 2 < R.idx.size(); T += 3) if (R.idx[T] != R.idx[T + 1] && R.idx[T + 1] != R.idx[T + 2] && R.idx[T] != R.idx[T + 2]) { Ix.Add(int32(R.idx[T])); Ix.Add(int32(R.idx[T + 1])); Ix.Add(int32(R.idx[T + 2])); } R.cut = false; C->CreateMeshSection(0, P, Ix, Nr, Uv, K, {}, false);
	}
	// bryły: nowa dostaje własny komponent, żeby silnik znał jej ruch; leżące nie są ruszane
	TSet<int32> Live; for (const auto& Q : S.bodies)
	{
		const Body& B = *Q; Live.Add(B.id); FBody* F = Bodies.Find(B.id); if (F && F->Mesh != B.mesh) { Drop(F->C); F->C = nullptr; } if (!F || F->Mesh != B.mesh) { F = &Bodies.FindOrAdd(B.id); F->Mesh = B.mesh; F->bRest = false; F->C = MakeBody(S, B); if (F->C) Loose.Add(F->C); } if (!F->C || (F->bRest && B.rest)) continue; F->bRest = B.rest; F->C->SetRelativeTransform(Conv(B.Matrix()));
	}
	for (auto It = Bodies.CreateIterator(); It; ++It) if (!Live.Contains(It.Key())) { Drop(It.Value().C); It.RemoveCurrent(); }
	// potrącone drzewo przechyla się od ziemi; oryginał wygina je po długości
	for (int32 I = Sways.Num() - 1; I >= 0; I--) if (!S.swings.size() || std::none_of(S.swings.begin(), S.swings.end(), [&](const Swing& W) { return W.x == Sways[I].X && W.z == Sways[I].Z; })) { Put(Sways[I].Slot, Sways[I].Slot.At); Sways.RemoveAt(I); } Struck.Reset();
	for (const Swing& W : S.swings)
	{
		if (W.kind != 't') continue; FSway* Q = Sways.FindByPredicate([&W](const FSway& V) { return V.X == W.x && V.Z == W.z; }); if (!Q) { Q = &Sways.AddDefaulted_GetRef(); Q->X = W.x; Q->Z = W.z; const FVector At = DriftSpace::Pos(W.x, 0, W.z); double Best = 120 * 120; for (UInstancedStaticMeshComponent* C : Trees) for (int32 I = 0; I < C->PerInstanceSMData.Num(); I++) { const FVector P = C->PerInstanceSMData[I].Transform.GetOrigin(); if (FMath::Abs(P.X - At.X) > 120) continue; if (const double D = FVector::DistSquaredXY(P, At); D < Best) { Best = D; Q->Slot = {C, I, FTransform(C->PerInstanceSMData[I].Transform)}; } } }
		if (!Q->Slot.C) continue; double Ox, Oz; W.At(Ox, Oz); { const double E = .24 * W.A * std::exp(-4.8 * W.t) * std::sin(54 * W.t); Ox += W.dx * E; Oz += W.dz * E; } /* uderzenie w pień: szybkie, krótkie drżenie na tle powolnego kołysania korony */ const FVector At = Q->Slot.At.GetLocation(); Struck.Add({-At.Y / 100, At.X / 100, FQuat::FindBetweenVectors(FVector::UpVector, FVector(Oz, -Ox, 1))}); FTransform T = Q->Slot.At; T.SetRotation((Struck.Last().Q * T.GetRotation()).GetNormalized()); Put(Q->Slot, T); /* na wietrze Forest.Step dołoży do tego kołysanie */ Found++;
	}
}
void ADriftTrackActor::Yard(TArray<FDriftLife::FBlock>& Out) const
{
	for (const FSlot& Q : PieceAt) if (Q.C && Q.C->GetStaticMesh() && Q.C->PerInstanceSMData.IsValidIndex(Q.I)) { const FTransform T(Q.C->PerInstanceSMData[Q.I].Transform); const FBox B = Q.C->GetStaticMesh()->GetBoundingBox(); if (B.GetSize().Z * T.GetScale3D().Z < 25) continue; const FVector C = T.TransformPosition(B.GetCenter()), E = B.GetExtent() * T.GetScale3D().GetAbs(), F = T.GetRotation().GetAxisX().GetSafeNormal2D(); /* X siatki to oś z gry */ const FVector P = T.GetLocation(); Out.Add({-C.Y / 100, C.X / 100, F.X, -F.Y, E.Y / 100, E.X / 100, (C.Z - E.Z) / 100, E.Z / 50, -P.Y / 100, P.X / 100}); }
}
