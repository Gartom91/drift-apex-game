#pragma once
#include "GameFramework/Actor.h"
#include "DriftApex.h"
#include "Drift/Scenery.h"
#include "DriftBreeze.h"
#include "DriftLife.h"
#include "DriftPlants.h"
#include "DriftTrackActor.generated.h"
class UInstancedStaticMeshComponent; class UProceduralMeshComponent; class UStaticMeshComponent;
/** Pogoda i nawierzchnia klimatu trasy: liczby z src/world/themes.js zapisane w pliku .dat. */
struct FDriftTheme { FString Id = TEXT("akiyama"), Cover; double Wet = 0, Wind = .5, Rain = 0, Snowfall = 0, Leaves = 0, Headlights = 6, LampEvery = 0, Mist = 0; bool bNight = false; bool Snow() const { return Cover == TEXT("snow"); } bool Mud() const { return Cover == TEXT("mud"); } /** Materiał klimatu albo wspólny. */ UMaterialInterface* Material(const TCHAR* Name) const; };
/** Trasa wygenerowana przez oryginalną grę: teren, droga, bariery, las i przedmioty przy drodze, rozstawione z pliku .dat. */
UCLASS()
class DRIFTAPEX_API ADriftTrackActor : public AActor
{
	GENERATED_BODY()
public:
	ADriftTrackActor();
	/** Way: ułożona droga trasy bez końca albo nic. */ bool Build(const FString& Track, const drift::Route* Way = nullptr); /** Katalog siatek trasy. */ FString Folder;
	FString Id; FDriftTheme Theme; FVector SunDir = FVector(0, 0, 1); FLinearColor SunColour = FLinearColor::White, FogColour = FLinearColor::Gray; double SunPower = 6, Exposure = 1; int32 Instances = 0, Missing = 0;
	/** Path tracing: promienie widzą trawę i opadłe liście tylko w pobliżu kamery. */ void Rays(const FVector& Eye); /** Nocne lampy w pobliżu kamery świecą, dalekie gasną stopniowo. */ void Lights(const FVector& Eye); /** Oprawy latarni: wokół nich widać w mgle poświatę i promienie. */ struct FStar { FVector At; FLinearColor C; }; TArray<FStar> Stars; /** Studzienki, z których unosi się para. */ TArray<FVector> Vents;
	/** Odszukuje na trasie przedmioty, słupki i bandy z danych zderzeń i pozwala im się ruszać. */
	bool Bind(drift::Scenery& S);
	/** Przenosi na ekran to, co zmieniło się od ostatniej klatki. */
	void Sync(drift::Scenery& S);
	/** Widok z góry: zakłada otoczeniu materiały i drzewa, które zanikają nad autem (MF_*, *_cut), i z powrotem zwykłe. Pierwsze wywołanie jest na ekranie ładowania i robi wszystko od razu. */ void Cutaway(bool bTop, const FVector& Car); /** Po Few na klatkę (na ekranie ładowania całymi garściami, bo każda dołożona porcja zatrzymuje obraz) wiesza pod ziemią, przy aucie, małe próbki wszystkich materiałów obu widoków. Karta kompiluje dzięki temu ich shadery w tle, zanim ktoś pierwszy raz zmieni kamerę; bez tego budynki byłyby przez chwilę czarne. */ bool Rehearse(AActor* Car, int32 Few = 1);
	/** Części auta, które mogą odpaść: nazwa z uszkodzeń i siatki, z których się składają. */
	TMap<FString, TArray<TWeakObjectPtr<UStaticMeshComponent>>> CarParts; /** Krzewy i drzewa, które uginają się pod autem. */ FDriftPlants Plants; /** Drzewa kołyszące się na wietrze i te, które właśnie dostały od auta. */ FDriftBreeze Forest; /** Zwierzęta, biegacze pustynne i przechodnie. */ FDriftLife Life; /** Czy na tej trasie już jechano. */ bool bDriven = false; /** Auta na wiaduktach. */ FDriftTraffic Traffic; TArray<FTransform> Decks; /** Przedmioty stojące przy drodze tak, jak stoją teraz. */ void Yard(TArray<FDriftLife::FBlock>& Out) const; TArray<FDriftBreeze::FHit> Struck; /** Powalone pnie z Tools/trees.py: ruchome przedmioty, których nie ma w danych oryginału. */ TArray<UInstancedStaticMeshComponent*> Fallen; /** Do prób: ile razy przestawiono kołyszące się drzewo. */ int32 Found = 0;
private:
	UPROPERTY() TArray<TObjectPtr<UObject>> CutKeep; /** Slot -1 to cała siatka. */ struct FPlan { TWeakObjectPtr<UPrimitiveComponent> C; int32 Slot; UObject* Own; UObject* Cut; double Far = 0; UObject* Ray = nullptr; }; TArray<FPlan> Plan; int32 PlanAt = 0, SampleAt = 0; TSet<FString> Sampled; bool bPlan = false, bThin = false, bPlanPt = false, bSpares = false; /** Po jednej próbce każdego odłamka: części auta i elementy stosów powstają dopiero przy zderzeniu, a karta dopiero wtedy kompilowała ich shadery (190 ms). */ void Spares(AActor* Car);
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Parts; struct FTuft { UInstancedStaticMeshComponent* C; FBox Box; bool bOn; }; TArray<FTuft> Tufts; int32 TuftAt = -1; /** Kwadraty lasu przy śledzeniu ścieżek. Rays: 0 wszystkie promienie, 1 tylko kamera i cienie, 2 żadne. */ struct FWood { UInstancedStaticMeshComponent* C; FBox Box; int32 Rays; }; TArray<FWood> Woods; int32 WoodAt = -1, Thrift = 15; /** Nocne lampy: dalekie są wygaszone, bo na ekranie ich plama światła ma ułamek piksela, a każda kosztuje. Power: pełna jasność, On: jaka część świeci. */ struct FLamp { class UPointLightComponent* P; FVector2D At; float Power, Far, On; bool bRasterOnly; }; TArray<FLamp> Lamps; int32 LampAt = -1; FVector2D LampEye = FVector2D::ZeroVector;
	// ruchome otoczenie: DriftRoadside.cpp
	/** Drzewa widoczne albo niewidoczne dla promieni zwykłego światła (FDriftQuality::LeafRays); zmienia się od razu po zmianie jakości. */
public:
	void RenderMode(bool bPt, bool bLeafRays, const FVector& Eye);
private:
	enum class EFoliageRays { Always, LumenOrPathTracing, PathTracingOnly, NearCamera };
	struct FFoliageRender
	{
		UInstancedStaticMeshComponent* Component;
		EFoliageRays Rays;
		bool bFreezeWpo;
		bool bSkipIndirect;
	};
	TArray<FFoliageRender> Foliage;
	bool bRenderPt = false, bLeaves = false;
	static void SetFoliageRender(const FFoliageRender& F, bool bPt, bool bLeafRays);
	struct FSlot { UInstancedStaticMeshComponent* C = nullptr; int32 I = -1; FTransform At; }; TMap<FString, TArray<UInstancedStaticMeshComponent*>> ByName; TMap<FString, UStaticMeshComponent*> Placed; TArray<UInstancedStaticMeshComponent*> Trees; TArray<FSlot> PieceAt, PebbleAt, PostAt; TSet<int64> Moved;
	struct FSway { FSlot Slot; double X = 0, Z = 0; }; TArray<FSway> Sways; struct FBody { UPrimitiveComponent* C = nullptr; bool bRest = false; int32 Mesh = -1; }; /** Elementy stosów oraz zgniecione odmiany, wczytane z góry, żeby zderzenie nie czekało na dysk. */ UPROPERTY() TMap<int32, TObjectPtr<UStaticMesh>> Spare; UPROPERTY() TObjectPtr<UMaterialInterface> Chip; TMap<int32, FBody> Bodies; UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Loose; UPROPERTY() TMap<int32, TObjectPtr<UProceduralMeshComponent>> Rails;
	void Put(const FSlot& S, const FTransform& T); UPrimitiveComponent* MakeBody(const drift::Scenery& S, const drift::Body& B); UProceduralMeshComponent* MakeSheet(UMaterialInterface* M, const FVector& Origin); void Restore(drift::Scenery& S); void Drop(UPrimitiveComponent* C);
};
