#pragma once
#include "Components/SceneComponent.h"
#include "Drift/Drive.h"
#include "DriftApex.h"
#include "DriftModel.generated.h"
class FJsonObject; class UMaterialInstanceDynamic; class UStaticMeshComponent; class UTexture2D;
/** Wygląd auta z tuningu: lakier (sRGB zamieniony na liniowy), felgi, wysokość i spojler; pusty spojler to fabryczny. */
struct FDriftLook { FString Car = TEXT("s13x"), Wing; FLinearColor Paint = FLinearColor(.807f, .848f, .863f); int32 Rim = -1, RimColour = 0; double Height = 0; };
/** Przejazd zamówiony w menu albo z parametrów uruchomienia. */
struct FDriftRace { FString Track = TEXT("akiyama"), Mode = TEXT("attack"), Event; FDriftLook Look; drift::Tune Tune; int32 Level = 1, Assist = -1, Damage = 2, Rivals = 0, Diff = 1, Seed = 0; double RecScore = 0, RecTime = 0; TArray<double> RecSplits; };
/** Ustawienia, które działają od razu, także w trakcie jazdy. */
struct FDriftSettings { FString Quality = TEXT("ULTRA"), Up = TEXT("quality"); int32 Cam = 4, Level = 1, Assist = 1, Fg = 0; double Cap = 0, Sharp = .5, Blur = .35, Engine = .8, Fx = .8, Music = .45; bool bDof = true, bLens = true, bRt = true, bPt = false, bShake = true, bAuto = true, bFps = false; };
/** Widoczne auto: gracz, rywal albo podgląd w garażu. Siatki i liczby z Tools/car.py, ruch nadwozia i kół z src/cars/model.js, wgnioty i odpadające części z src/game/race.js. */
UCLASS()
class DRIFTAPEX_API UDriftModel : public USceneComponent
{
	GENERATED_BODY()
public:
	UDriftModel();
	void RenderMode();
	/** Ubiera auto; to samo auto zmienia tylko to, co się różni, więc podgląd w tuningu działa od razu. */
	bool Dress(const FDriftLook& L); const FDriftLook& Worn() const { return Look; }
	/** Poza ze stanu fizyki; Head: światła przednie 0..1. */ void Pose(const drift::Pose& V, const drift::Car& C, const drift::Damage* D, double Dt, double Time, double Head = 1);
	/** Auto stojące w garażu. */ void Stand(double Yaw, double Steer, double Turn, double Head);
	/** Zasoby auta do wczytania z wyprzedzeniem. */ static void Assets(const FString& Car, TArray<FSoftObjectPath>& Out);
	/** Nowe ślady uderzeń; Refresh wysyła je na kartę razem ze stanem lamp, szyby i części. */ void Mend(); bool Dented() const { return DentW.Num() > 0; } void Dent(const drift::Dent& D, double Seed); void Scuff(double X, double Y, double Z, double K); void Refresh(const drift::Damage& D);
	/** Nadwozie bez kół: do niego przyczepia się kamera kabinowa i dźwięk. */ UPROPERTY() TObjectPtr<USceneComponent> Shell;
	/** Miejsca w układzie auta [m], układ gry. */ FVector Eye = FVector(.34, 1.09, -.2), Hood = FVector(0, 1.08, 1.05); TArray<FVector> Pipes; double Zf = 2.12, Zr = -2.08, Zo = 0, Brake = 0; /** Lakier po korekcie z gry; alfa to metaliczność. */ FLinearColor Coat; FString Id;
	/** Widok z kabiny chowa uproszczone wnętrze i kierowcę. */ void Inside(bool bOn); /** Wycieraczki rusza DriftCabin, więc nieruchome znikają. */ void OwnWipers() { bWipers = true; Inside(bInside); }
	/** Części, które mogą odpaść: wing, mirrorL, mirrorR. */ TArray<UStaticMeshComponent*> Loose(const FString& Part) const;
	/** Materiał szyb widzianych z zewnątrz. */ UMaterialInstanceDynamic* Glazing() const { return Glass; }
private:
	struct FPart { FString Name, Mat, Part, Wing, Lose; int32 Wheel = 0, Rim = -1; TObjectPtr<UStaticMeshComponent> C; /** Path tracing: kopia podająca sam ruch wgniecionej blachy. */ TObjectPtr<UStaticMeshComponent> Twin; }; TArray<FPart> Parts; UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Kept; UPROPERTY() TArray<TObjectPtr<USceneComponent>> Hubs; UPROPERTY() TArray<TObjectPtr<USceneComponent>> Spins; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Rims; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Skins; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glass; UPROPERTY() TObjectPtr<UTexture2D> DentMap;
	FDriftLook Look; TArray<FVector> HubAt; TArray<FVector4f> Dents; TArray<float> DentW; FLinearColor CarV[3], LiveWas = FLinearColor(-1, 0, 0, 0); FVector2D Crack = FVector2D(1.02, .76); double RimR = .23; TSet<FString> Lost;
	void Rays(FPart& P); bool Load(const FString& Car); bool Make(FPart& P); bool Wants(const FPart& P) const; bool Seen(const FPart& P) const; bool bInside = false, bWipers = false; void Colour(); void Row(const FVector4f (&V)[6], float Weight); void Lamps(double Head, double Reverse); USceneComponent* Node(USceneComponent* To);
};
