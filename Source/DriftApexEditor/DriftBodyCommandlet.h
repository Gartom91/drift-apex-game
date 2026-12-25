#pragma once
#include "Commandlets/Commandlet.h"
#include "DriftBodyCommandlet.generated.h"
/** Wyjmuje ciało i głowę człowieka dostarczone z silnikiem (szablon MetaHuman) do pliku, z którego Tools/ludzie.py szyje przechodniów: -run=DriftBody -Lod=1 */
UCLASS()
class UDriftBodyCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	UDriftBodyCommandlet() { IsClient = IsServer = false; IsEditor = true; LogToConsole = true; } virtual int32 Main(const FString& Params) override;
};
