#pragma once
#include "Components/SceneComponent.h"
#include "Drift/Drive.h"
#include "DriftApex.h"
#include "DriftCabin.generated.h"
class UDriftModel; class UMaterialInstanceDynamic; class USceneCaptureComponent2D; class UStaticMeshComponent; class UTextureRenderTarget2D;
/** Wnętrze auta gracza: src/cars/cockpit.js. Zegary, kierownica z dłońmi, które przekładają się na wieńcu i sięgają do dźwigni, lusterka, wycieraczki i szyba z kroplami. Siatki i położenia z Tools/export-cabin.mjs. */
UCLASS()
class DRIFTAPEX_API UDriftCabin : public USceneComponent
{
	GENERATED_BODY()
public:
	UDriftCabin(); bool Dress(UDriftModel* M, const drift::Theme& T, const FLinearColor& Sky); /** Oczy kierowcy w układzie auta [m]. */ FVector Eye = FVector(.34, 1.09, -.2);
	/** Po ustawieniu nadwozia: bIn, gdy widok jest z kabiny. Wip jak w MPC_Drift. */ void Update(const drift::Car& C, const drift::Damage& D, const FLinearColor& Wip, double Dt, bool bIn, bool bCut);
	/** Lusterko rysuje druga kamera; przy śledzeniu ścieżek odbija naprawdę. */ static void Assets(const FString& Car, TArray<FSoftObjectPath>& Out);
private:
	struct FRest { FVector P = FVector::ZeroVector, At = FVector::ZeroVector; FQuat Q = FQuat::Identity; }; struct FWiper { double A0 = .1, A1 = 1.72; TArray<double> Lift; FVector P, E1, E2; }; struct FHand { double S = 1, U = 0, Loose = 0, Hold = 0, K = 0, T = -1, Len = .2, From = 0, To = 0; bool bBrake = false; FVector F = FVector::ZeroVector; };
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMeshComponent>> Parts; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Dials; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HandM[2]; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Pane; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Glass; UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Back; UPROPERTY() TObjectPtr<UTextureRenderTarget2D> View; UPROPERTY() TObjectPtr<UDriftModel> Model; /** Światło, które wpada przez szybę i odbija się od wnętrza. */ UPROPERTY() TArray<TObjectPtr<class ULocalLightComponent>> Fill;
	TMap<FName, FRest> Rest; FWiper Wipers[2]; FHand Hands[2]; bool bShown = true, bNight = false, bFirst = true; double Zo = 0, RMax = 8000, VMax = 280, Sx = .34, Angle = 0, LastW = 0, Om = 0, Temp = 84, Pods[3] = {0, 0, 0}, Sh[2] = {0, 0}, Hb = 0, ShowWait = 0; FVector Col, ShiftAt, BrakeAt, EyeShell; double ColX = .34; FLinearColor Sky, Shown = FLinearColor(-1, 0, 0, 0); int32 Frame = 0;
	void Turn(const TCHAR* Name, const FQuat& Local, const FVector& Extra = FVector::ZeroVector); void Put(const FString& Name, const FVector& P, const FQuat& Q, const FVector& Scale); void Grip(const drift::Car& C, double Dt); void Mirror(bool bIn, bool bCut);
};
