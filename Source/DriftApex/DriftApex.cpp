#include "DriftApex.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
DEFINE_LOG_CATEGORY(LogDrift);
class FDriftApexModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override
	{
#if !WITH_EDITOR && DO_ENSURE
		// Błąd kontrolny silnika niczego nie psuje, ale jego raport zatrzymywał obraz nawet na 7 s. U gracza jest wyłączony, a w próbach przywraca go -DriftEnsure.
		if (GConfig && !FParse::Param(FCommandLine::Get(), TEXT("DriftEnsure"))) { GConfig->SetFloat(TEXT("Core.System"), TEXT("HandleEnsurePercent"), 0, GEngineIni); FPlatformMisc::UpdateHotfixableEnsureSettings(); GConfig->RemoveKey(TEXT("Core.System"), TEXT("HandleEnsurePercent"), GEngineIni); }
#endif
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FDriftApexModule, DriftApex, "DriftApex");
