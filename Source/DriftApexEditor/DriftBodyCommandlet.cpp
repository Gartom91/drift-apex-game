#include "DriftBodyCommandlet.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
int32 UDriftBodyCommandlet::Main(const FString& Params)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::EnginePluginsDir() / TEXT("MetaHuman/MetaHumanCharacter/Content/")); if (!FPackageName::MountPointExists(TEXT("/MetaHumanCharacter/"))) FPackageName::RegisterMountPoint(TEXT("/MetaHumanCharacter/"), Dir);
	int32 Lod = 1; FParse::Value(*Params, TEXT("Lod="), Lod); int32 Bad = 0;
	for (const auto& [Name, Path] : {MakeTuple(TEXT("cialo"), TEXT("/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body.SKM_Body")), MakeTuple(TEXT("glowa"), TEXT("/MetaHumanCharacter/Face/SKM_Face.SKM_Face"))})
	{
		const USkeletalMesh* S = LoadObject<USkeletalMesh>(nullptr, Path); if (!S || !S->GetImportedModel()) { UE_LOG(LogTemp, Error, TEXT("Nie ma %s"), Path); Bad++; continue; } const auto& L = S->GetImportedModel()->LODModels; for (int32 I = 0; I < L.Num(); I++) UE_LOG(LogTemp, Display, TEXT("%s: poziom %d, %d wierzchołków, %d trójkątów, %d części"), Name, I, L[I].NumVertices, L[I].IndexBuffer.Num() / 3, L[I].Sections.Num());
		if (!L.Num()) { Bad++; continue; } const FSkeletalMeshLODModel& M = L[FMath::Clamp(Lod, 0, L.Num() - 1)]; TArray<FSoftSkinVertex> V; M.GetVertices(V); const FReferenceSkeleton& K = S->GetRefSkeleton(); TArray<FTransform> T; T.SetNum(K.GetRawBoneNum()); for (int32 I = 0; I < T.Num(); I++) { T[I] = K.GetRawRefBonePose()[I]; if (const int32 P = K.GetRawParentIndex(I); P >= 0) T[I] *= T[P]; }
		TArray<float> D; for (const FSoftSkinVertex& Q : V) { const FVector3f N(Q.TangentZ); D.Append({Q.Position.X, Q.Position.Y, Q.Position.Z, N.X, N.Y, N.Z, Q.UVs[0].X, Q.UVs[0].Y}); }
		FString J = FString::Printf(TEXT("{\"v\":%d,\"i\":%d,\"bones\":["), V.Num(), M.IndexBuffer.Num()); for (int32 I = 0; I < T.Num(); I++) { const FVector P = T[I].GetLocation(); J += FString::Printf(TEXT("%s[\"%s\",%d,%.4f,%.4f,%.4f]"), I ? TEXT(",") : TEXT(""), *K.GetBoneName(I).ToString(), K.GetRawParentIndex(I), P.X, P.Y, P.Z); } J += TEXT("],\"sections\":[");
		TArray<float> W; W.SetNumZeroed(V.Num() * 8); for (int32 I = 0; I < M.Sections.Num(); I++) { const FSkelMeshSection& C = M.Sections[I]; const auto& Mt = S->GetMaterials(); J += FString::Printf(TEXT("%s[\"%s\",%d,%d,%d,%d]"), I ? TEXT(",") : TEXT(""), Mt.IsValidIndex(C.MaterialIndex) ? *Mt[C.MaterialIndex].MaterialSlotName.ToString() : TEXT("?"), int32(C.BaseIndex), int32(C.NumTriangles), int32(C.BaseVertexIndex), int32(C.NumVertices));
			for (int32 Q = 0; Q < C.SoftVertices.Num(); Q++) { const FSoftSkinVertex& A = C.SoftVertices[Q]; TArray<TPair<float, int32>> O; for (int32 X = 0; X < MAX_TOTAL_INFLUENCES; X++) if (A.InfluenceWeights[X]) O.Add({float(A.InfluenceWeights[X]), int32(C.BoneMap[A.InfluenceBones[X]])}); O.Sort([](const auto& E, const auto& F) { return E.Key > F.Key; }); for (int32 X = 0; X < FMath::Min(4, O.Num()); X++) { W[(C.BaseVertexIndex + Q) * 8 + X] = O[X].Value; W[(C.BaseVertexIndex + Q) * 8 + 4 + X] = O[X].Key; } } }
		J += TEXT("]}"); D.Append(W); for (const uint32 I : M.IndexBuffer) D.Add(float(I)); const FString Out = FPaths::ProjectIntermediateDir() / TEXT("Export") / Name; FFileHelper::SaveStringToFile(J, *(Out + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); FFileHelper::SaveArrayToFile(MakeArrayView(reinterpret_cast<const uint8*>(D.GetData()), D.Num() * 4), *(Out + TEXT(".bin"))); UE_LOG(LogTemp, Display, TEXT("%s: zapisane %d wierzchołków, %d kości"), Name, V.Num(), T.Num());
	}
	return Bad;
}
