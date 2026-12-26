#include "DaxFile.h"
#include "Dom/JsonObject.h"
#include "Drift/Route.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
bool FDaxFile::Load(const FString& File, bool bTrack)
{
	Head.Reset();
	if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() < 8 || FMemory::Memcmp(Bytes.GetData(), "DAX1", 4) != 0) { UE_LOG(LogDrift, Error, TEXT("Nie da się wczytać %s"), *File); return false; }
	const uint8* Size = Bytes.GetData() + 4;
	const uint32 Len = uint32(Size[0]) | (uint32(Size[1]) << 8) | (uint32(Size[2]) << 16) | (uint32(Size[3]) << 24);
	if (Len >= uint32(MAX_int32) || int64(Len) > Bytes.Num() - 8)
	{
		UE_LOG(LogDrift, Error, TEXT("Nieprawidłowa długość nagłówka DAX1 w %s"), *File);
		return false;
	}
	const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + 8), int32(Len));
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(FString(Text.Length(), Text.Get()));
	TSharedPtr<FJsonObject> Parsed;
	if (!FJsonSerializer::Deserialize(Reader, Parsed) || !Parsed.IsValid()) return false;
	if (bTrack)
	{
		const TArray<TSharedPtr<FJsonValue>>* Places = nullptr;
		if (!Parsed->TryGetArrayField(TEXT("place"), Places))
		{
			UE_LOG(LogDrift, Error, TEXT("Brak tablicy place w %s"), *File);
			return false;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Places)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* At = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(Object) || !Object->IsValid() ||
				!(*Object)->TryGetArrayField(TEXT("at"), At) || At->Num() != 3 ||
				At->ContainsByPredicate([](const TSharedPtr<FJsonValue>& Axis)
				{
					return !Axis.IsValid() || Axis->Type != EJson::Number || !FMath::IsFinite(Axis->AsNumber());
				}))
			{
				UE_LOG(LogDrift, Error, TEXT("Nieprawidłowe położenie place.at w %s"), *File);
				return false;
			}
		}
	}
	Base = 8 + int64(Len);
	Head = MoveTemp(Parsed);
	return true;
}
void FDaxFile::Relay(const drift::Route& R)
{
	using FVal = TSharedPtr<FJsonValue>; const int32 Nk = int32(R.joints.size()), Ns = int32(R.slots.size()); const auto SecOf = [&R](double UeX) { return R.SecAtZ(UeX / 100); }; const auto Num = [](double V) -> FVal { return MakeShared<FJsonValueNumber>(V); };
	{
		TArray<TArray<const TSharedPtr<FJsonObject>*>> By; By.SetNum(Nk); const TArray<FVal> Old = Head->GetArrayField(TEXT("place")); for (const FVal& V : Old) { const TSharedPtr<FJsonObject>& O = V->AsObject(); By[SecOf(O->GetArrayField(TEXT("at"))[0]->AsNumber())].Add(&O); }
		TArray<FVal> New; for (int32 I = 0; I < Ns; I++) { const auto& Q = R.slots[I]; for (const TSharedPtr<FJsonObject>* P : By[Q.sec]) { const FJsonObject& O = **P; const auto& T = O.GetArrayField(TEXT("at")); const double S0 = O.GetNumberField(TEXT("s0")); TSharedRef<FJsonObject> N = MakeShared<FJsonObject>(); N->SetStringField(TEXT("name"), FString::Printf(TEXT("%s@%d"), *O.GetStringField(TEXT("name")), I)); N->SetStringField(TEXT("mat"), O.GetStringField(TEXT("mat"))); N->SetArrayField(TEXT("at"), {Num(T[0]->AsNumber() + Q.dz * 100), Num(T[1]->AsNumber() - Q.dx * 100), Num(T[2]->AsNumber() + Q.dy * 100)}); N->SetNumberField(TEXT("s0"), S0 > 0 ? S0 + Q.ds : S0); New.Add(MakeShared<FJsonValueObject>(N)); } } Head->SetArrayField(TEXT("place"), New);
	}
	TArray64<uint8> Out; Out.Reserve(Bytes.Num()); TArray<FVal> List; const TArray<FVal> Old = Head->GetArrayField(TEXT("inst"));
	for (const FVal& V : Old)
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject(); const FString Kind = O->GetStringField(TEXT("kind")), Mesh = O->GetStringField(TEXT("mesh")); const int32 N = O->GetIntegerField(TEXT("n")); const float* A = At<float>(int64(O->GetNumberField(TEXT("o")))); const uint8* C = O->HasField(TEXT("c")) ? At<uint8>(int64(O->GetNumberField(TEXT("c")))) : nullptr;
		if (Kind != TEXT("far") && N > 100 && Mesh.StartsWith(TEXT("prop_")) && A[9] == A[(N - 1) * 12 + 9] && A[10] == A[(N - 1) * 12 + 10]) continue; // uproszczone poziomy roślin, patrz ADriftTrackActor::Build
		TArray<TArray<int32>> By; By.SetNum(Nk); for (int32 I = 0; I < N; I++) By[SecOf(A[I * 12 + 9])].Add(I);
		// drobna roślinność jest pocięta na kwadraty, żeby dało się ją ukrywać z daleka, więc każde miejsce drogi dostaje własny wpis; reszta idzie razem
		const bool bSmall = Kind == TEXT("grass") || Kind == TEXT("fern") || Kind == TEXT("shrub") || Kind == TEXT("leafs"), bTree = Kind == TEXT("leaf") || Kind == TEXT("fir");
		for (int32 From = 0; From < Ns; From = bSmall ? From + 1 : Ns)
		{
			const int32 To = bSmall ? From + 1 : Ns; int32 M = 0; for (int32 I = From; I < To; I++) M += By[R.slots[I].sec].Num(); if (!M) continue; const int64 Oa = Out.Num(), Oc = Oa + int64(M) * 48, Ow = Oc + (C ? int64(M) * 4 : 0); Out.SetNumUninitialized(Ow + (bTree ? int64(M) * 8 : 0)); float* T = reinterpret_cast<float*>(Out.GetData() + Oa); uint8* K = Out.GetData() + Oc; float* W = reinterpret_cast<float*>(Out.GetData() + Ow);
			for (int32 I = From; I < To; I++) { const auto& Q = R.slots[I]; for (const int32 J : By[Q.sec]) { const float* B = A + int64(J) * 12; FMemory::Memcpy(T, B, 48); T[9] = float(B[9] + Q.dz * 100); T[10] = float(B[10] - Q.dx * 100); T[11] = float(B[11] + Q.dy * 100); T += 12; if (C) { FMemory::Memcpy(K, C + int64(J) * 4, 4); K += 4; } if (bTree) { *W++ = B[9]; *W++ = B[10]; } } }
			TSharedRef<FJsonObject> E = MakeShared<FJsonObject>(); E->SetStringField(TEXT("mesh"), Mesh); E->SetStringField(TEXT("kind"), Kind); E->SetNumberField(TEXT("n"), M); E->SetNumberField(TEXT("o"), double(Oa)); if (C) E->SetNumberField(TEXT("c"), double(Oc)); if (bTree) E->SetNumberField(TEXT("w"), double(Ow)); List.Add(MakeShared<FJsonValueObject>(E));
		}
	}
	Head->SetArrayField(TEXT("inst"), List); Bytes = MoveTemp(Out); Base = 0;
	const TSharedPtr<FJsonObject> T = Head->GetObjectField(TEXT("track")); TArray<TArray<const TArray<FVal>*>> By; By.SetNum(Nk); const TArray<FVal> Lamps = T->GetArrayField(TEXT("lamps")); for (const FVal& V : Lamps) By[SecOf(V->AsArray()[0]->AsNumber())].Add(&V->AsArray());
	TArray<FVal> New; for (const auto& Q : R.slots) for (const TArray<FVal>* L : By[Q.sec]) { TArray<FVal> N = *L; N[0] = Num(N[0]->AsNumber() + Q.dz * 100); N[1] = Num(N[1]->AsNumber() - Q.dx * 100); N[2] = Num(N[2]->AsNumber() + Q.dy * 100); New.Add(MakeShared<FJsonValueArray>(N)); } T->SetArrayField(TEXT("lamps"), New);
}
