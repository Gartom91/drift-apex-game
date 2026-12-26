// Plik DAX1 z Tools/export-world.mjs: opis w JSON i tablice liczb.
#pragma once
#include "DriftApex.h"
class FJsonObject; namespace drift { class Route; }
class DRIFTAPEX_API FDaxFile
{
public:
	bool Load(const FString& File, bool bTrack = false);
	TSharedPtr<FJsonObject> Head;
	/** Trasa bez końca: rozstawia siatki, rośliny i lampy banku odcinków według ułożonej drogi. Nazwa siatki dostaje dopisek „@numer miejsca”, a pole w wskazuje położenia z banku (x, y). */
	void Relay(const drift::Route& R);
	/** Widok na tablicę liczb zapisaną pod podanym adresem. */
	template <class T> const T* At(int64 Offset) const { return reinterpret_cast<const T*>(Bytes.GetData() + Base + Offset); }
	/** Kolor z 4 bajtów: rgb² · a² · 16. */
	static FVector3f Colour(const uint8* C) { const float A = C[3] / 255.f, K = A * A * 16.f; const FVector3f V(C[0] / 255.f, C[1] / 255.f, C[2] / 255.f); return V * V * K; }
private:
	TArray64<uint8> Bytes; int64 Base = 0;
};
