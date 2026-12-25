#pragma once
#include "Commandlets/Commandlet.h"
#include "DriftCompareCommandlet.generated.h"
/** Fizyka skompilowana w silniku kontra nagranie oryginału: UnrealEditor-Cmd DriftApex.uproject -run=DriftCompare */
UCLASS()
class UDriftCompareCommandlet : public UCommandlet { GENERATED_BODY() public: UDriftCompareCommandlet(); virtual int32 Main(const FString& Params) override; };
