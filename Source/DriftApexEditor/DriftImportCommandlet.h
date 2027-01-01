#pragma once
#include "Commandlets/Commandlet.h"
#include "DriftImportCommandlet.generated.h"
class FJsonObject; class UMaterialInterface; class UTexture2D;
/**
 * Buduje zasoby silnika z plików Tools/*: UnrealEditor-Cmd DriftApex.uproject -run=DriftImport -Game=<folder gry> [-Only=tex,mat,sky,check,world,car] [-Part=0 -Of=4: jedna z równoległych części siatek]
 * Każda część jest niezależna i zapisuje się od razu, więc można powtórzyć tylko jedną.
 */
UCLASS()
class UDriftImportCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	UDriftImportCommandlet(); virtual int32 Main(const FString& Params) override;
private:
	bool Check(); bool Sizes(); bool Textures(); bool Materials(); bool CarMaterials(); bool ApexMaterials(); TArray<FString> Cars() const; bool WheelMaterials(); bool RockMaterial(); bool LifeMaterials(), Folk(), SkanMaterial(); bool CactusMaterial(); bool FxMaterials(); bool GarageMaterials(); bool FinalMaterial(); bool CabinMaterials(); bool TreeMaterials(); /** Kopie materiałów otoczenia, które w widoku z góry zanikają nad autem (Shaders/Cut.ush). */ bool Cuts(); bool Trees(bool bTop = false, bool bRays = false); bool Sky(); bool Meshes(const FString& File, const FString& Folder);
	UMaterialInterface* Material(const FString& Name); static bool Save(UObject* A);
	/** Trasa i jej klimat (pusty: Akiyama, wspólne materiały). Materiał klimatu leży w podfolderze i zasłania wspólny. */ FString Track, Theme; FString MatPath(const FString& Name) const { return TEXT("/Game/Drift/Materials/") + (Theme.Len() ? Theme + TEXT("/M_") : FString(TEXT("M_"))) + Name; }
	FString Game, Export, Hd; TSharedPtr<FJsonObject> Shaders; UPROPERTY() TMap<FString, TObjectPtr<UMaterialInterface>> Cache; int32 Errors = 0, Part0 = 0, PartOf = 1;
};
