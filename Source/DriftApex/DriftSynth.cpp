#include "DriftSynth.h"
#include "DriftMenu.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
bool UDriftSynth::Init(int32& Rate)
{
	NumChannels = 2; Hz = Rate; const double T = FPlatformTime::Seconds(); if (UDriftMenu* M = UDriftMenu::Get(this)) { if (!M->Audio) M->Audio = MakeShared<drift::Sound>(Rate, FPlatformTime::Cycles()); Sound = M->Audio; } if (!Sound) Sound = MakeShared<drift::Sound>(Rate, FPlatformTime::Cycles()); bSilent = FParse::Param(FCommandLine::Get(), TEXT("DriftSilent")); FParse::Value(FCommandLine::Get(), TEXT("DriftWav="), Wav); if (!Wav.IsEmpty()) Tape.Reserve(Rate * 2 * 120);
	UE_LOG(LogDrift, Display, TEXT("Dźwięk: %d Hz, przygotowany w %.0f ms"), Rate, (FPlatformTime::Seconds() - T) * 1000); return true;
}
int32 UDriftSynth::OnGenerateAudio(float* Out, int32 Num)
{
	if (!Sound) return 0; Sound->Render(Out, Num / 2); if (!Wav.IsEmpty()) { FScopeLock L(&Lock); if (Tape.Num() + Num <= Hz * 2 * 120) Tape.Append(Out, Num); } if (bSilent) FMemory::Memzero(Out, Num * sizeof(float)); return Num;
}
void UDriftSynth::EndPlay(const EEndPlayReason::Type Why)
{
	Stop(); if (!Wav.IsEmpty())
	{
		// 16 bitów, stereo
		FScopeLock L(&Lock); TArray<uint8> B; const uint32 N = Tape.Num() * 2; B.Reserve(N + 44); const auto P = [&B](const void* D, int32 S) { B.Append(static_cast<const uint8*>(D), S); }; const auto U = [&P](uint32 V) { P(&V, 4); }; const auto H = [&P](uint16 V) { P(&V, 2); };
		P("RIFF", 4); U(N + 36); P("WAVEfmt ", 8); U(16); H(1); H(2); U(Hz); U(Hz * 4); H(4); H(16); P("data", 4); U(N); for (float V : Tape) { const int16 S = int16(FMath::Clamp(V, -1.f, 1.f) * 32767); P(&S, 2); } FFileHelper::SaveArrayToFile(B, *(FPaths::ProjectSavedDir() / TEXT("Bench") / Wav)); UE_LOG(LogDrift, Display, TEXT("Zapis dźwięku: %s, %.1f s"), *Wav, Tape.Num() / 2. / Hz); Wav.Reset();
	}
	Super::EndPlay(Why);
}
