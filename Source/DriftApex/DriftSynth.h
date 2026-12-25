#pragma once
#include "Components/SynthComponent.h"
#include "Drift/Sound.h"
#include "DriftApex.h"
#include "DriftSynth.generated.h"
/** Głośnik gry: cały dźwięk liczy drift::Sound w wątku dźwięku. -DriftWav=plik zapisuje go także do pliku, -DriftSilent wycisza głośniki (próby w tle). */
UCLASS()
class DRIFTAPEX_API UDriftSynth : public USynthComponent
{
	GENERATED_BODY()
public:
	drift::Sound* Get() const { return Sound.Get(); } virtual void EndPlay(const EEndPlayReason::Type Why) override;
protected:
	virtual bool Init(int32& Rate) override; virtual int32 OnGenerateAudio(float* Out, int32 Num) override;
private:
	TSharedPtr<drift::Sound> Sound; int32 Hz = 48000; bool bSilent = false; FString Wav; TArray<float> Tape; FCriticalSection Lock;
};
