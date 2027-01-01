// Kołysanie całych drzew na wietrze. Silnik rysuje dalsze drzewa z wokseli, które nie znają przesunięć z materiału, więc kołysze się tu sama instancja: to działa z każdej odległości.
// Drobny ruch gałęzi i liści z bliska dokłada materiał (DaxTreeWind w Shaders/Wind.ush i Trees.ush) z tego samego pola podmuchów.
#pragma once
#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Drift/Breeze.h"
#include "DriftBreeze.generated.h"
/** Las jednego gatunku. Granice nie są liczone od nowa przy każdym ruchu gałęzi: drzewa nie wychodzą poza zapas. */
UCLASS()
class UDriftForest : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()
public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override { if (!bKnown) { Whole = Super::CalcBounds(T).ExpandBy(300); bKnown = PerInstanceSMData.Num() > 0; } return Whole; }
	/** Nowe miejsce razem z poprzednim: silnik sam nie pamięta, gdzie instancja była klatkę temu, i bez tego ruchome korony się rozmazują. bJump: przeskok bez rozmycia. */
	void Move(int32 I, const FTransform& T, bool bJump) { if (PerInstancePrevTransform.IsValidIndex(I)) PerInstancePrevTransform[I] = bJump ? T.ToMatrixWithScale() : PerInstanceSMData[I].Transform; UpdateInstanceTransform(I, T, false, false, bJump); } /** Kończy ruch: poprzednie miejsce staje się obecnym. */ void Rest(int32 I) { if (!PerInstancePrevTransform.IsValidIndex(I)) return; const FTransform T(PerInstanceSMData[I].Transform); Move(I, T, true); }
private:
	mutable FBoxSphereBounds Whole; mutable bool bKnown = false;
};
class FDriftBreeze
{
public:
	void Add(UDriftForest* C, int32 I, const FTransform& T, double Height, bool bLow, bool bPtOnly);
	bool bPathTracing = false;
	/** Eye i Look: kamera w centymetrach; Hits: dodatkowe wychylenie drzew potrąconych przez auto (oś i kąt), z miejscem pnia w metrach gry. */
	struct FHit { double X, Z; FQuat Q; /** Przygniecenie do ziemi: 1 to pełna wysokość. */ double Tall = 1; }; void Step(const drift::Breeze& W, const FVector& Eye, const FVector& Look, TConstArrayView<FHit> Hits);
	void Reset(); int32 Num() const { return All.Num(); } int32 Moving = 0;
private:
	struct FTree { UDriftForest* C; int32 I; FTransform T; float X, Z, H, F, P; bool bLive = false, bLow = false, bPtOnly = false; }; TArray<FTree> All; TMap<FIntPoint, TArray<int32>> Grid; TSet<int32> Out;
	static constexpr double Side = 32; static FIntPoint Cell(double X, double Z) { return FIntPoint(FMath::FloorToInt32(X / Side), FMath::FloorToInt32(Z / Side)); }
};
