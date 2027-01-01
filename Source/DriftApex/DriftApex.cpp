#include "DriftApex.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
DEFINE_LOG_CATEGORY(LogDrift);
class FDriftApexModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override
	{
#if PLATFORM_WINDOWS
		// Gdy na wierzchu jest okno innego programu, Windows przenosi resztę na słabe rdzenie. Gra na drugim monitorze albo wczytywana po Alt+Tab wtedy się zacina. -DriftEco przywraca to zachowanie do prób.
		PROCESS_POWER_THROTTLING_STATE Full = {}; Full.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION; Full.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
		if (!FParse::Param(FCommandLine::Get(), TEXT("DriftEco")) && !SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &Full, sizeof(Full))) UE_LOG(LogDrift, Display, TEXT("Mocne rdzenie: Windows odmówił, błąd %u"), GetLastError());
#endif
#if !WITH_EDITOR && DO_ENSURE
		// Błąd kontrolny silnika niczego nie psuje, ale jego raport zatrzymywał obraz nawet na 7 s. U gracza jest wyłączony, a w próbach przywraca go -DriftEnsure.
		if (GConfig && !FParse::Param(FCommandLine::Get(), TEXT("DriftEnsure"))) { GConfig->SetFloat(TEXT("Core.System"), TEXT("HandleEnsurePercent"), 0, GEngineIni); FPlatformMisc::UpdateHotfixableEnsureSettings(); GConfig->RemoveKey(TEXT("Core.System"), TEXT("HandleEnsurePercent"), GEngineIni); }
#endif
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FDriftApexModule, DriftApex, "DriftApex");
