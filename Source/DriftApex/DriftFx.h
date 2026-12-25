#pragma once
#include "Components/PrimitiveComponent.h"
#include "Drift/Drive.h"
#include "Drift/Effects.h"
#include "DriftApex.h"
#include "DriftDraw.h"
#include "GameFramework/Actor.h"
#include "DriftFx.generated.h"
class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UPointLightComponent; class UProceduralMeshComponent;
using FFxCorner = FDriftCorner;
/** Czworokąty układane od nowa w każdej klatce: dym, iskry, płomienie. */
UCLASS()
class UDriftSheet : public UPrimitiveComponent
{
	GENERATED_BODY()
public:
	UDriftSheet(); UPROPERTY() TObjectPtr<UMaterialInterface> Material; TArray<FFxCorner> Quads; FVector Origin = FVector::ZeroVector; double Reach = 9000; bool bEmpty = true;
	/** Wysyła Quads do rysowania; dalsze klatki bez cząstek nic nie kosztują. */ void Push(const FVector& At);
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override; virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override; virtual void SendRenderDynamicData_Concurrent() override; virtual int32 GetNumMaterials() const override { return 1; } virtual UMaterialInterface* GetMaterial(int32) const override { return Material; } virtual void GetUsedMaterials(TArray<UMaterialInterface*>& Out, bool) const override { if (Material) Out.Add(Material); }
};
/** Rysuje efekty z DriftCore/Effects: dym, iskry, płomienie, ślady opon, liście i grudki spod kół. */
UCLASS()
class DRIFTAPEX_API ADriftFx : public AActor
{
	GENERATED_BODY()
public:
	ADriftFx(); bool Setup(drift::World& W, const drift::Theme& T, const drift::FxCar& C, const FVector& Sun); drift::Effects* Get() const { return Fx.Get(); }
	/** Jedna klatka: ruch cząstek i ich obraz widziany z kamery. bWarm rysuje po jednej niewidocznej cząstce każdego rodzaju, żeby pierwsza prawdziwa nie czekała na stany potoku. */
	void Step(double Dt, drift::Run& R, const FTransform& Eye, double Brake, bool bTunnel, bool bWarm);
	FString Tally() const;
private:
	/** Path tracing: cząstki rysuje moduł DriftDraw, a ślady opon, liście i grudki widzą promienie. */ void Cloud(const FVector& E, const FVector& Bp, const FVector& Hp, const FVector& Hd, float Brake); TUniquePtr<FDriftDraw> Late; UPROPERTY() TObjectPtr<UTexture2D> Noise; UPROPERTY() TArray<TObjectPtr<class ULocalLightComponent>> Glows; UPROPERTY() TObjectPtr<class UDirectionalLightComponent> SunL; FVector SunV = FVector::UpVector; bool bPt = false;
	TUniquePtr<drift::Effects> Fx; UPROPERTY() TObjectPtr<UDriftSheet> Smoke; UPROPERTY() TObjectPtr<UDriftSheet> Sparks; UPROPERTY() TObjectPtr<UDriftSheet> Fire; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SmokeM; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkidM; UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Chunks; UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Leaves; UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Lumps; UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Tufts; UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
	int64 Drawn = 0; int32 Cleared = 0; float Fill = 0, Thin = 0; double Zf = 2.12, Zr = -2.08; float HeadI = .2f; TArray<TArray<FTransform>> LeafAt, LeafWas; TArray<bool> LeafMoved; TArray<TArray<int32>> LeafOf; TArray<FTransform> LumpAt, LumpWas, TuftAt, TuftWas; bool bLumps = false, bTufts = false;
	/** Poświata i promienie wokół latarni; miejsca i barwy podaje trasa. */ public: struct FStar { FVector At; FLinearColor C; }; TArray<FStar> Stars; /** Studzienki z parą. */ TArray<FVector> Vents; private:
	/** Deszcz i śnieg wokół kamery oraz rozbryzgi kropel o jezdnię. */ void Fall(double Dt, drift::Run& R, const FTransform& Eye); UPROPERTY() TObjectPtr<UDriftSheet> Sky; TArray<FVector4f> Seeds; struct FDrop { FVector P; float T, M, S; }; TArray<FDrop> Drops; FVector EyeWas = FVector::ZeroVector, Blown = FVector::ZeroVector; double FallT = 0, Splat = 0; /** Dach nad drogą: tunele i galerie co 2 m. Nic nie pada tam, gdzie kropla ma nad sobą strop, bez względu na to, gdzie jest auto i kamera. */ struct FRoof { FVector P; FVector2D F; double R, Top; int8 End; }; TArray<FRoof> Roofs, Lids; bool bRoofs = false; bool Dry(const FVector& P) const; int32 NextDrop = 0; bool bRain = false, bSnow = false;
	UInstancedStaticMeshComponent* Many(const TCHAR* Mesh, const TCHAR* Mat, int32 N); void DrawSkids(); void DrawLeaves(); void DrawClods(std::vector<drift::Clod>& L, UInstancedStaticMeshComponent* C, TArray<FTransform>& At, TArray<FTransform>& Was, bool& bWas, const FVector& Eye);
};
