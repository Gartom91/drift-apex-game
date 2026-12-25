#pragma once
#include "Camera/CameraComponent.h"
#include "DriftApex.h"
#include "DriftModel.h"
#include "GameFramework/Actor.h"
#include "DriftGarage.generated.h"
class UDriftSynth;
/** Kamera z przesuniętym środkiem obrazu: auto stoi obok panelu menu, a perspektywa zostaje bez zmian. */
UCLASS()
class DRIFTAPEX_API UDriftLens : public UCameraComponent { GENERATED_BODY() public: FVector2D Shift = FVector2D::ZeroVector; virtual void GetCameraView(float Dt, FMinimalViewInfo& V) override { Super::GetCameraView(Dt, V); V.OffCenterProjectionOffset = Shift; } };
/** Garaż w tle menu: ujęcia, światła i obracanie auta z src/game/garage.js. */
UCLASS()
class DRIFTAPEX_API ADriftGarage : public AActor
{
	GENERATED_BODY()
public:
	ADriftGarage(); bool Build(); virtual void Tick(float Dt) override; void Set(const FDriftLook& L, const FString& Shot); void Drag(double Dx) { Spin += Dx * .011; Idle = 0; } /** Rozmycie ruchu 0..1. */ void Blur(double K);
	UPROPERTY() TObjectPtr<UDriftModel> Model; UPROPERTY() TObjectPtr<UDriftLens> Cam; UPROPERTY() TObjectPtr<UDriftSynth> Synth;
	/** Pozostałe auta wczytują się w tle, żeby przeglądanie nie zatrzymywało obrazu. */ void Preload();
private:
	TSharedPtr<struct FStreamableHandle> Ahead; void Lights(); void Aim(double Dt, bool bSnap); double Aspect() const; UPROPERTY() TObjectPtr<class APostProcessVolume> Post; FString Focus = TEXT("menu"); double Clock = 0, Yaw = .7, Spin = 0, Idle = 9, LookY = .6; FVector At = FVector(5, 2, 7); bool bFirst = true;
};
