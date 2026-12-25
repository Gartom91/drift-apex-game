#pragma once
#include "CoreMinimal.h"
#include "Drift/Simulation.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialParameterCollection.h"
/**
 * Mapa ugniecenia wokół auta, zawijana, więc jadąca razem z nim bez kopiowania (src/world/trample.js). R i G to kierunek, w którym położyły się rośliny,
 * B jak mocno leżą (powoli wstają), A profil koleiny: 1 w osi opony, 0 na końcu wypchniętego wału. Materiały gruntu wgłębiają według niej siatkę, a rośliny się kładą.
 */
class FDriftTrample
{
public:
	/** Bok mapy w pikselach, bok kafla wysyłanego do karty i rozpiętość w metrach: piksel to 5 cm. */
	static constexpr int32 N = 2048, Tile = 64, Tiles = N / Tile; static constexpr double Span = 102.4, Texel = Span / N;
	/** Głębokości i zachowanie z klimatu trasy; w mieście nie ma w czym robić śladów. */
	bool Setup(UWorld* W, const std::string& Theme);
	/** Koła i nadwozie jednego auta. bAll: miękka jest też sama jezdnia. */
	void Car(int32 Id, const drift::Simulation& S);
	/** O ile auto siadło w koleinie [m], wygładzone. */
	double Sink(int32 Id, const drift::Simulation& S, double Dt);
	/** Przesuwa okno za autem i wysyła zmienione kafle. */
	void Flush(double X, double Z, double Dt);
	/** Nowy przejazd na tej samej trasie: ślady zostają. */ void Clear(); /** Tabela lodu i twardych miejsc dla materiału drogi; bez niej droga jest miękka na całej długości. */ void Firm(const drift::Firm* F);
	/** Świat przesunął się razem z autem: ślady wokół niego zostają. X, Z: nowe miejsce auta. */ void Move(const drift::V3& D, double X, double Z);
	/** Liczba wspólna dla materiałów (MPC_Drift). */ void Put(const TCHAR* Name, const FLinearColor& V);
	/** Głębokość koleiny pod kołami na jezdni i poza nią [m]; auto siada o tyle samo. */
	double Road = 0, Off = .075; bool bOn = false;
private:
	TMap<int32, double> Low;	struct FAt { double X = 0, Z = 0, Yaw = 0; bool bOn = false; int32 N = 0; /** Koło stało na lodzie albo twardym. */ bool bFirm = false; }; TMap<int32, TStaticArray<FAt, 5>> Last; TArray<FColor> Px; TBitArray<> Dirty, Live; TWeakObjectPtr<UWorld> World; TStrongObjectPtr<UTexture2D> Map; TStrongObjectPtr<UTexture2D> Table; TArray<FColor> Rows; bool bRows = false; TStrongObjectPtr<UMaterialParameterCollection> Nums; int32 Cx = MAX_int32, Cz = 0, Turn = 0; bool bKeep = false;
	void Track(double X0, double Z0, double X1, double Z1, double K, bool bOpen = false); /** Śnieg albo błoto zostawione przez oponę na twardym miejscu; K: ile, 0–1. */ void Print(double X0, double Z0, double X1, double Z1, double K); void Body(const drift::Car& C, double Dir); void Wipe(int32 Tx, int32 Tz);
	/** Kafle, które wyszły z okna, skompresowane; wracają, gdy auto przyjedzie tu drugi raz. Najstarsze znikają po przekroczeniu Most. */
	struct FKept { TArray<uint8> D; double T = 0; }; static constexpr int32 Most = 16000; TMap<FIntPoint, FKept> Kept; TArray<FIntPoint> Order; int32 First = 0; double Clock = 0; void Store(int32 Ax, int32 Az); void Fetch(int32 Ax, int32 Az);
	bool Inside(double X, double Z) const; template <class F> void Box(double X0, double Z0, double X1, double Z1, F&& Do);
};
