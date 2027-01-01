// Krzewy, młode drzewka i korony drzew, które reagują na auto. Roślina kładzie się przed zderzakiem, zostaje pod podwoziem, a potem sprężyście wstaje.
// Obraz gnie materiał (DaxBend w Shaders/Trees.ush) z ośmiu liczb zapisanych przy instancji; tu powstają te liczby.
#pragma once
#include "CoreMinimal.h"
#include "Drift/Car.h"
class UInstancedStaticMeshComponent;
class FDriftPlants
{
public:
	/** Tyle liczb ma instancja: 3 barwy, wychylenie (2), spłaszczenie, drżenie, to samo z poprzedniej klatki (3) i długość giętkiego odcinka pędu. */
	static constexpr int32 Floats = 11;
	/** Dry: uschnięte drzewko, które łamie się u nasady i zostaje na ziemi. */ enum EKind : uint8 { Bush, Young, Tree, Dry };
	/** Dotknięta roślina: miejsce (metry gry), wysokość, siła 0–1, numer auta. */
	struct FBrush { double X, Y, Z, H, K; int32 Car; bool bDry = false; };
	TArray<FBrush> Brushes; /** Path tracing: promienie nie widzą ugięć z materiału, więc ugiętą roślinę przechyla się w całości (FDriftBreeze). */ bool bRays = false; struct FPose { double X, Z; FQuat Q; double Tall; }; TMap<int32, FPose> Poses;
	void Add(UInstancedStaticMeshComponent* C, int32 I, const FTransform& T, double Height, double Radius, EKind Kind);
	/** Przełączenie w trakcie jazdy: ugięcia z materiału zamienia na pochylenie całych roślin albo odwrotnie. */ void RenderMode(bool bPathTracing);
	void Step(double Dt, const TArray<drift::Car*>& Cars);
	/** Drżenie liści i gałęzi po uderzeniu w pień; k 0–1. */
	void Shiver(double X, double Z, double K);
	/** Czy w promieniu R rośnie krzew albo drzewko: zwierzę nie staje w środku rośliny. */ bool Busy(double X, double Z, double R) const { const FIntPoint C = Cell(X, Z); for (int32 I = -1; I <= 1; I++) for (int32 J = -1; J <= 1; J++) if (const TArray<int32>* L = Grid.Find(C + FIntPoint(I, J))) for (const int32 N : *L) { const FPlant& P = All[N]; if (FMath::Square(P.X - X) + FMath::Square(P.Z - Z) < FMath::Square(R + (P.Kind == Tree ? .4 : P.R))) return true; } return false; }
	/** Do prób: miejsca roślin danego rodzaju. */ void Each(TFunctionRef<void(double X, double Z, double H, double R, EKind Kind)> F) const { for (const FPlant& P : All) F(P.X, P.Z, P.H, P.R, P.Kind); }
	void Reset(); int32 Num() const { return All.Num(); } int32 Awake() const { return Live.Num(); }
private:
	struct FPlant { UInstancedStaticMeshComponent* C; int32 I; FTransform T; float X, Y, Z, H, R; EKind Kind; };
	struct FState { FVector2d B = FVector2d::ZeroVector, V = FVector2d::ZeroVector, Rest = FVector2d::ZeroVector, Was = FVector2d::ZeroVector; double Sq = 0, SqWas = 0, Sh = 0; int32 Under = -1; bool bFlip = false, bNew = true; };
	TArray<FPlant> All; TMap<FIntPoint, TArray<int32>> Grid; TMap<int32, FState> Live; TSet<int32> Bent;
	static FIntPoint Cell(double X, double Z) { return FIntPoint(FMath::FloorToInt32(X / 6), FMath::FloorToInt32(Z / 6)); }
	void Write(int32 K, FState& S); void Lean(int32 K, const FVector2d& B, double Sq);
};
