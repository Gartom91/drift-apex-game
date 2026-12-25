#include "DriftCompareCommandlet.h"
#include "Drift/Compare.h"
#include "DriftApex.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
UDriftCompareCommandlet::UDriftCompareCommandlet() { IsClient = IsServer = false; IsEditor = true; LogToConsole = true; }
int32 UDriftCompareCommandlet::Main(const FString& Params)
{
	const FString In = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Tools/reference.bin")), Out = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Compare/raport.md")); const double T0 = FPlatformTime::Seconds(); bool bOk = false;
	const std::string R = drift::CompareWithOriginal(TCHAR_TO_UTF8(*In), bOk); FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(R.c_str())), *Out, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogDrift, Display, TEXT("Porównanie w silniku: %s, %.1f s, raport: %s"), bOk ? TEXT("wszystko zgodne z oryginałem") : TEXT("SĄ RÓŻNICE"), FPlatformTime::Seconds() - T0, *Out); return bOk ? 0 : 1;
}
