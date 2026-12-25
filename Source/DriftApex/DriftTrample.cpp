#include "DriftTrample.h"
#include "DriftApex.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/Compression.h"
#include "TextureResource.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
using namespace drift;
static constexpr double RutHalf = .42, Cell = FDriftTrample::Span / FDriftTrample::Tiles; // pół szerokości śladu razem z wałem; bok kafla w metrach
static const FColor Bare(128, 128, 0, 0);
bool FDriftTrample::Setup(UWorld* W, const std::string& T)
{
	// głębokości te same co w Tools/shaders.mjs (SOFT) i Shaders/CoverMud.ush, CoverSnow.ush
	Road = T == "mud" ? .078 : T == "frost" ? .056 : 0; Off = T == "mud" ? .120 : T == "frost" ? .165 : T == "storm" ? .090 : T == "canyon" ? .068 : .075; bOn = T != "neon"; World = W; bKeep = T == "frost"; Map.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Drift/Textures/T_trample.T_trample"))); Nums.Reset(LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Drift/Materials/MPC_Drift.MPC_Drift")));
	if (!Map || !Nums) { UE_LOG(LogDrift, Error, TEXT("Koleiny: brak mapy albo liczb materiałów")); return bOn = false; } if (!bOn) { Put(TEXT("Tr"), FLinearColor(0, 0, float(Span), 0)); return true; }
#if WITH_EDITOR
	Map->BlockOnAnyAsyncBuild(); // w edytorze obraz zaraz po imporcie jest jeszcze zastępczy, 32 na 32
#endif
	Px.Init(Bare, N * N); Dirty.Init(true, Tiles * Tiles); Live.Init(false, Tiles * Tiles); Cx = MAX_int32; Kept.Empty(); Order.Empty(); First = 0; return true;
}
void FDriftTrample::Put(const TCHAR* Name, const FLinearColor& V) { if (World.IsValid() && Nums) UKismetMaterialLibrary::SetVectorParameterValue(World.Get(), Nums.Get(), Name, V); }
void FDriftTrample::Clear() { Last.Reset(); Low.Reset(); }
void FDriftTrample::Move(const V3& D, double X, double Z)
{
	Kept.Empty(); Order.Empty(); First = 0; if (!bOn || Cx == MAX_int32) return; const int32 Sx = FMath::RoundToInt32(D.x / Texel) & (N - 1), Sz = FMath::RoundToInt32(D.z / Texel) & (N - 1); TArray<FColor> To; To.SetNumUninitialized(N * N);
	for (int32 J = 0; J < N; J++) { const FColor* A = &Px[J * N]; FColor* B = &To[((J + Sz) & (N - 1)) * N]; FMemory::Memcpy(B + Sx, A, (N - Sx) * 4); FMemory::Memcpy(B, A + N - Sx, Sx * 4); }
	Px = MoveTemp(To); Dirty.Init(true, Tiles * Tiles); Live.Init(true, Tiles * Tiles); Cx = FMath::FloorToInt32(X / Cell); Cz = FMath::FloorToInt32(Z / Cell); for (auto& L : Last) for (FAt& Q : L.Value) { Q.X += D.x; Q.Z += D.z; }
}
double FDriftTrample::Sink(int32 Id, const Simulation& S, double Dt)
{
	if (!bOn) return 0; const bool bNew = !Low.Contains(Id); double& L = Low.FindOrAdd(Id); double To = 0; if (!S.air) for (const Wheel& W : S.car.wheels) To += W.firm && !S.off ? (bKeep ? .034 : .046) / 4 : (S.off || std::fabs(W.d) > S.proj.hw + .25 ? (S.off ? Off : std::max(Road, .045)) : Road) / 4; To = std::max(0.0, To - .008); return L = bNew ? To : L + (To - L) * (1 - std::exp(-7 * Dt));
}
bool FDriftTrample::Inside(double X, double Z) const { return Cx != MAX_int32 && std::fabs(X - (Cx + .5) * Cell) < Span * .5 - Cell * 1.5 && std::fabs(Z - (Cz + .5) * Cell) < Span * .5 - Cell * 1.5; }
void FDriftTrample::Wipe(int32 Tx, int32 Tz) { Tx &= Tiles - 1; Tz &= Tiles - 1; const int32 K = Tz * Tiles + Tx; for (int32 J = 0; J < Tile; J++) for (FColor *P = &Px[(Tz * Tile + J) * N + Tx * Tile], *E = P + Tile; P < E; P++) *P = Bare; Dirty[K] = true; Live[K] = false; }
/** Ax, Az: miejsce kafla w świecie, nie w mapie. */
void FDriftTrample::Store(int32 Ax, int32 Az)
{
	const int32 Tx = Ax & (Tiles - 1), Tz = Az & (Tiles - 1); if (!Live[Tz * Tiles + Tx]) return; FColor B[Tile * Tile]; bool bAny = false; for (int32 J = 0; J < Tile; J++) { FMemory::Memcpy(B + J * Tile, &Px[(Tz * Tile + J) * N + Tx * Tile], Tile * 4); } for (const FColor& P : B) if (P.A > 2 || P.B > 6) { bAny = true; break; }
	if (!bAny) return; const FIntPoint K(Ax, Az); FKept V; V.T = Clock; int32 Sz = FCompression::CompressMemoryBound(NAME_LZ4, sizeof(B)); V.D.SetNumUninitialized(Sz); if (!FCompression::CompressMemory(NAME_LZ4, V.D.GetData(), Sz, B, sizeof(B))) return; V.D.SetNum(Sz, EAllowShrinking::Yes); if (!Kept.Contains(K)) Order.Add(K); Kept.Add(K, MoveTemp(V));
	while (Order.Num() - First > Most) Kept.Remove(Order[First++]); if (First > Most) { Order.RemoveAt(0, First); First = 0; }
}
void FDriftTrample::Fetch(int32 Ax, int32 Az)
{
	const FKept* V = Kept.Find(FIntPoint(Ax, Az)); if (!V) return; FColor B[Tile * Tile]; if (!FCompression::UncompressMemory(NAME_LZ4, B, sizeof(B), V->D.GetData(), V->D.Num())) return;
	const int32 Tx = Ax & (Tiles - 1), Tz = Az & (Tiles - 1); const double F = bKeep ? 1 : FMath::Pow(246. / 256, (Clock - V->T) / .4); /* rośliny wstawały także poza oknem */ for (FColor& P : B) P.B = uint8(P.B * F); for (int32 J = 0; J < Tile; J++) FMemory::Memcpy(&Px[(Tz * Tile + J) * N + Tx * Tile], B + J * Tile, Tile * 4); Dirty[Tz * Tiles + Tx] = true; Live[Tz * Tiles + Tx] = true;
}
/** Woła Do(piksel, x, z) dla pikseli prostokąta podanego w metrach i zaznacza ruszone kafle. */
template <class F> void FDriftTrample::Box(double X0, double Z0, double X1, double Z1, F&& Do)
{
	const int32 I0 = FMath::FloorToInt32(X0 / Texel), I1 = FMath::FloorToInt32(X1 / Texel), J0 = FMath::FloorToInt32(Z0 / Texel), J1 = FMath::FloorToInt32(Z1 / Texel);
	for (int32 J = J0; J <= J1; J++) { FColor* Row = &Px[(J & (N - 1)) * N]; for (int32 I = I0; I <= I1; I++) Do(Row[I & (N - 1)], (I + .5) * Texel, (J + .5) * Texel); }
	for (int32 J = J0 >> 6; J <= J1 >> 6; J++) for (int32 I = I0 >> 6; I <= I1 >> 6; I++) { const int32 K = (J & (Tiles - 1)) * Tiles + (I & (Tiles - 1)); Dirty[K] = true; Live[K] = true; }
}
/** Rośliny: kierunek i położenie mieszane z tym, co już jest. */
static void Lay(FColor& P, double Dx, double Dz, double B, double W) { const auto Mix = [W](uint8& V, double To) { V = uint8(FMath::RoundToInt32(V + (To - V) * W)); }; Mix(P.R, 127.5 + 127.5 * Dx); Mix(P.G, 127.5 + 127.5 * Dz); if (B * 255 > P.B) Mix(P.B, B * 255); }
/** bOpen: początek ucięty prosto, bo koło właśnie zjechało z twardego i nie wgniotło niczego za sobą. */
void FDriftTrample::Track(double X0, double Z0, double X1, double Z1, double K, bool bOpen)
{
	const double L = hyp(X1 - X0, Z1 - Z0), Ux = (X1 - X0) / L, Uz = (Z1 - Z0) / L;
	Box(std::min(X0, X1) - RutHalf, std::min(Z0, Z1) - RutHalf, std::max(X0, X1) + RutHalf, std::max(Z0, Z1) + RutHalf, [&](FColor& P, double X, double Z)
	{
		const double Al = (X - X0) * Ux + (Z - Z0) * Uz; if (bOpen && Al < 0) return; const double A = clampd(Al, 0, L), Dx = X - X0 - Ux * A, Dz = Z - Z0 - Uz * A, U = hyp(Dx, Dz) / RutHalf; if (U >= 1) return; P.A = std::max<uint8>(P.A, uint8((1 - U) * K * 255));
		if (const double W = smooth(.62, .40, U); W > .01) { const double Vx = Ux + Dx / RutHalf * .7, Vz = Uz + Dz / RutHalf * .7, V = hyp(Vx, Vz); Lay(P, Vx / V, Vz / V, 1, W); }
	});
}
void FDriftTrample::Print(double X0, double Z0, double X1, double Z1, double K)
{
	// długość kierunku mówi materiałowi, ile zostało na oponie; świeży, słabszy ślad nie ściera starego, mocniejszego
	const double L = hyp(X1 - X0, Z1 - Z0), Ux = (X1 - X0) / L, Uz = (Z1 - Z0) / L;
	Box(std::min(X0, X1) - RutHalf, std::min(Z0, Z1) - RutHalf, std::max(X0, X1) + RutHalf, std::max(Z0, Z1) + RutHalf, [&](FColor& P, double X, double Z)
	{
		const double A = clampd((X - X0) * Ux + (Z - Z0) * Uz, 0, L), U = hyp(X - X0 - Ux * A, Z - Z0 - Uz * A) / RutHalf; if (U >= 1) return; const uint8 To = uint8((1 - U) * 255); if (To > P.A) P.A = To;
		if (U < .55 && hyp(P.R - 128., P.G - 128.) < K * 127) { P.R = uint8(FMath::RoundToInt32(128 + 127 * Ux * K)); P.G = uint8(FMath::RoundToInt32(128 + 127 * Uz * K)); }
	});
}
void FDriftTrample::Firm(const drift::Firm* F)
{
	if (!bOn) return; if (!Table) Table.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Drift/Textures/T_firm.T_firm"))); Rows.Init(FColor(128, 0, 0, 255), drift::Firm::W * drift::Firm::H); if (F) { const std::vector<unsigned char> P = F->Pixels(); FMemory::Memcpy(Rows.GetData(), P.data(), P.size()); } bRows = true;
	if (!Table) UE_LOG(LogDrift, Error, TEXT("Brak obrazu T_firm: lodu i twardych miejsc nie będzie widać"));
}
void FDriftTrample::Body(const drift::Car& C, double Dir)
{
	const double Sn = std::sin(C.yaw), Cs = std::cos(C.yaw), F = C.spec->a + 1.0, B = C.spec->b + .95, R = hyp(std::max(F, B), 1.02), Mid = (F - B) / 2, Len = (F + B) / 2;
	const double Ex = std::fabs(Sn) * Len + std::fabs(Cs) * 1.02, Ez = std::fabs(Cs) * Len + std::fabs(Sn) * 1.02, X0 = C.x + Sn * Mid, Z0 = C.z + Cs * Mid; if (R > 9) return;
	Box(X0 - Ex, Z0 - Ez, X0 + Ex, Z0 + Ez, [&](FColor& P, double X, double Z)
	{
		const double V = std::fabs((X - X0) * Sn + (Z - Z0) * Cs) / Len, S = ((X - X0) * Cs - (Z - Z0) * Sn) / 1.02, U = std::fabs(S); if (U >= 1 || V >= 1) return; const double W = smooth(1, .90, U) * smooth(1, .93, V) * (P.B > 235 ? smooth(.10, .24, std::fabs(U - .80)) : 1) * .95; if (W < .01) return; /* ślad koła zostaje taki, jak go zostawiło */
		const double Vx = Sn * Dir + Cs * S * .7, Vz = Cs * Dir - Sn * S * .7, H = hyp(Vx, Vz); Lay(P, Vx / H, Vz / H, .9 * smooth(1, .86, U) + .05, W);
	});
}
void FDriftTrample::Car(int32 Id, const Simulation& S)
{
	if (!bOn) return; const bool bAll = Road > 0; TStaticArray<FAt, 5>& L = Last.FindOrAdd(Id); const drift::Car& C = S.car; const double Hw = S.proj.hw > 0 ? S.proj.hw : 5; bool bNear = S.off || bAll; for (const Wheel& W : C.wheels) bNear |= std::fabs(W.d) > Hw - .6;
	if (S.air || !bNear || !Inside(C.x, C.z)) { for (FAt& Q : L) Q.bOn = false; return; } const double Dir = C.vx * std::sin(C.yaw) + C.vz * std::cos(C.yaw) < -.3 ? -1 : 1;
	if (FAt& Q = L[4]; !Q.bOn || hyp(Q.X - C.x, Q.Z - C.z) + std::fabs(Q.Yaw - C.yaw) * 2 > .12 || ++Q.N > 24) { Q = {C.x, C.z, C.yaw, true}; if (S.off || !bAll) Body(C, Dir); } // pod stojącym autem trawa też nie wstaje
	for (int32 I = 0; I < 4; I++)
	{
		const Wheel& W = C.wheels[I]; FAt& Q = L[I]; if (!Q.bOn) { Q = {W.x, W.z, 0, true}; if (S.off || bAll || std::fabs(W.d) > Hw - .3) { const double Sx = std::sin(C.yaw) * .13, Sz = std::cos(C.yaw) * .13; if (!W.firm) Track(W.x - Sx, W.z - Sz, W.x + Sx, W.z + Sz, 1); } continue; } /* auto stoi w swoim śladzie od początku */ const double D = hyp(W.x - Q.X, W.z - Q.Z); if (D < .06) continue; const FAt Was = Q; Q = {W.x, W.z, 0, true, 0, W.firm};
		if (D > 3.5 || W.load < 60 || (!S.off && !bAll && std::fabs(W.d) < Hw - .3)) continue; if (W.firm && !S.off) { if (W.carry > .04) Print(Was.X, Was.Z, W.x, W.z, std::min(1.0, W.carry * 1.05)); continue; } Track(Was.X, Was.Z, W.x, W.z, std::min(1.0, .62 + W.load / 7000 + std::min(.3, std::max(0.0, W.slideV) * .05)), Was.bFirm);
	}
}
void FDriftTrample::Flush(double X, double Z, double Dt)
{
	Clock += Dt; if (!bOn || !World.IsValid()) return; const int32 Nx = FMath::FloorToInt32(X / Cell), Nz = FMath::FloorToInt32(Z / Cell), H = Tiles / 2;
	if (Cx == MAX_int32 || std::abs(Nx - Cx) >= Tiles || std::abs(Nz - Cz) >= Tiles) { const auto All = [&](auto&& Do) { for (int32 J = Cz + 1 - H; J <= Cz + H; J++) for (int32 I = Cx + 1 - H; I <= Cx + H; I++) Do(I, J); }; const bool bNone = Cx == MAX_int32; if (!bNone) All([&](int32 I, int32 J) { Store(I, J); }); for (int32 I = 0; I < Tiles * Tiles; I++) if (Live[I] || bNone) Wipe(I % Tiles, I / Tiles); Cx = Nx; Cz = Nz; All([&](int32 I, int32 J) { Fetch(I, J); }); }
	// kafle, które właśnie wyszły z okna, idą do schowka i wracają po jego drugiej stronie czyste albo z dawnym śladem
	for (; Cx != Nx; Cx += Nx > Cx ? 1 : -1) { const int32 C = Nx > Cx ? Cx + 1 + H : Cx - H, O = Nx > Cx ? C - Tiles : C + Tiles; for (int32 J = Cz + 1 - H; J <= Cz + H; J++) { if (Live[(J & (Tiles - 1)) * Tiles + (C & (Tiles - 1))]) { Store(O, J); Wipe(C, J); } Fetch(C, J); } }
	for (; Cz != Nz; Cz += Nz > Cz ? 1 : -1) { const int32 C = Nz > Cz ? Cz + 1 + H : Cz - H, O = Nz > Cz ? C - Tiles : C + Tiles; for (int32 I = Cx + 1 - H; I <= Cx + H; I++) { if (Live[(C & (Tiles - 1)) * Tiles + (I & (Tiles - 1))]) { Store(I, O); Wipe(I, C); } Fetch(I, C); } }
	// rośliny powoli wstają: co klatkę kilka kafli, każdy mniej więcej co 0,4 s
	if (!bKeep) for (int32 K = FMath::Clamp(FMath::CeilToInt32(Tiles * Tiles * Dt / .4), 1, 256); K--; Turn = (Turn + 1) % (Tiles * Tiles)) if (Live[Turn]) { uint32 Sum = 0; for (int32 J = 0; J < Tile; J++) for (FColor *P = &Px[(Turn / Tiles * Tile + J) * N + Turn % Tiles * Tile], *E = P + Tile; P < E; P++) { Sum += P->B; P->B = uint8(P->B * 246 >> 8); } if (Sum) Dirty[Turn] = true; }
	if (bRows && Table && Table->GetResource() && Table->GetResource()->GetSizeX() == drift::Firm::W)
	{
		bRows = false; constexpr int32 Wd = drift::Firm::W, Hg = drift::Firm::H; FColor* D = new FColor[Wd * Hg]; FMemory::Memcpy(D, Rows.GetData(), Wd * Hg * 4); auto* R = new FUpdateTextureRegion2D(0, 0, 0, 0, Wd, Hg); Table->UpdateTextureRegions(0, 1, R, Wd * 4, 4, reinterpret_cast<uint8*>(D), [](uint8* A, const FUpdateTextureRegion2D* B) { delete[] reinterpret_cast<FColor*>(A); delete B; });
	}
	TArray<int32> L; for (TConstSetBitIterator<> I(Dirty); I; ++I) L.Add(I.GetIndex());
	if (L.Num() && Map->GetResource() && Map->GetResource()->GetSizeX() == N)
	{
		FColor* D = new FColor[L.Num() * Tile * Tile]; FUpdateTextureRegion2D* R = new FUpdateTextureRegion2D[L.Num()];
		for (int32 I = 0; I < L.Num(); I++) { const int32 U = L[I] % Tiles * Tile, V = L[I] / Tiles * Tile; R[I] = FUpdateTextureRegion2D(U, V, 0, I * Tile, Tile, Tile); for (int32 J = 0; J < Tile; J++) FMemory::Memcpy(D + (I * Tile + J) * Tile, &Px[(V + J) * N + U], Tile * 4); }
		Map->UpdateTextureRegions(0, L.Num(), R, Tile * 4, 4, reinterpret_cast<uint8*>(D), [](uint8* A, const FUpdateTextureRegion2D* B) { delete[] reinterpret_cast<FColor*>(A); delete[] B; }); Dirty.Init(false, Tiles * Tiles);
	}
	UKismetMaterialLibrary::SetVectorParameterValue(World.Get(), Nums.Get(), TEXT("Tr"), FLinearColor(float((Cx + .5) * Cell), float((Cz + .5) * Cell), float(Span), 1));
}
