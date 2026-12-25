#pragma once
#include "CoreMinimal.h"
DRIFTAPEX_API DECLARE_LOG_CATEGORY_EXTERN(LogDrift, Log, All);
/** Typ mapy, z którego powstała trasa bez końca: „endless_neon” to „neon”, a „endless” to „akiyama”. */ inline FString DriftBase(const FString& Id) { return Id == TEXT("endless") ? FString(TEXT("akiyama")) : Id.StartsWith(TEXT("endless_")) ? Id.Mid(8) : Id; }
/** Układ gry (metry, Y do góry) na układ silnika (cm, X do przodu, Y w prawo, Z do góry). */
namespace DriftSpace
{
	inline FVector Pos(double X, double Y, double Z) { return FVector(Z * 100, -X * 100, Y * 100); }
	inline FVector Dir(double X, double Y, double Z) { return FVector(Z, -X, Y); }
	/** Obrót o kąt wokół osi podanej w układzie gry. Zamiana układów jest odbiciem, więc kąt zmienia znak. */
	inline FQuat Rot(double X, double Y, double Z, double Angle) { return FQuat(Dir(X, Y, Z), -Angle); }
	/** Obrót całej bryły. */ template <class Q> FQuat Turn(const Q& V) { return FQuat(-V.z, V.x, -V.y, V.w); }
}
