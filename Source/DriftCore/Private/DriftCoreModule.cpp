// Moduł silnika. Poza silnikiem ten plik się nie kompiluje.
#include "CoreMinimal.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"
#include "Shader.h"
#include "Misc/DelayedAutoRegister.h"
#if DRIFT_RAYS
// Śledzenie ścieżek bierze shader z folderu projektu (Tools/promienie.mjs), a instalacja silnika zostaje nietknięta. Silnik nie ma na to ustawienia, stąd dostęp do prywatnych pól.
template <auto A, auto B> struct TPeek { friend void Swap(FShaderType& T, const TCHAR* F) { T.*A = F; T.*B = FHashedName(F); } };
void Swap(FShaderType& T, const TCHAR* F);
template struct TPeek<&FShaderType::SourceFilename, &FShaderType::HashedSourceFilename>;
static FDelayedAutoRegisterHelper GRays(EDelayedRegisterRunPhase::PreRHIInit, [] { if (FShaderType* T = FShaderType::GetShaderTypeByName(TEXT("FPathTracingDebugRG"))) Swap(*T, TEXT("/DriftApex/Gen/Promienie.usf")); });
#endif
class FDriftCoreModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Materiały dołączają pliki z folderu Shaders jako /DriftApex/...; w gotowej grze shadery są już skompilowane i folderu nie ma
		const FString Dir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders"));
		if (FPaths::DirectoryExists(Dir)) AddShaderSourceDirectoryMapping(TEXT("/DriftApex"), Dir);
	}
};
IMPLEMENT_MODULE(FDriftCoreModule, DriftCore)
