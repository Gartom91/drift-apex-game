#include "DriftLife.h"
#include "DriftQuality.h"
#include "DriftTrackActor.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "DriftFolk.inl"
using namespace drift;
static double Damp(double A, double B, double K, double Dt) { return B + (A - B) * std::exp(-K * Dt); }
static double Turn(double A, double B) { double D = std::fmod(B - A, 2 * PI); return D > PI ? D - 2 * PI : D < -PI ? D + 2 * PI : D; }
struct FBreed { const TCHAR* Mesh; int32 Pool; const FFolkClip* Clips; bool bShadow; };
static const FBreed Animals[] = {{TEXT("kruk"), 64, Clip_kruk, true}, {TEXT("wrobel"), 108, Clip_wrobel, true}, {TEXT("golab"), 48, Clip_golab, true}, {TEXT("jastrzab"), 3, Clip_jastrzab, false}, {TEXT("butterfly"), 40, nullptr, false}, {TEXT("weed"), 14, nullptr, true}, {TEXT("sarna"), 10, Clip_sarna, true}, {TEXT("lis"), 4, Clip_lis, true}};
static FBreed Breed(int32 K) { constexpr int32 N = UE_ARRAY_COUNT(Animals); return K < N ? Animals[K] : FBreed{FolkMen[K - N].Mesh, 9, FolkMen[K - N].Clips, true}; }
// ── RUCH Z TEKSTUR ──
void FDriftLife::Play(FBeast& B, int32 C, double Fade, double From)
{
	if (B.Ca == C && From < 0) return; if (B.Ca < 0 || Fade <= 0) B.Mix = 0; else if (B.Mix < .5) { B.Cb = B.Ca; B.Pb = B.Pa; B.Mix = 1; } /* w połowie poprzedniej zmiany: dalej znika ten ruch, który widać mocniej */ B.Ca = C; B.Pa = From < 0 ? 0 : From; B.Fade = std::max(.01, Fade);
}
void FDriftLife::Move(FBeast& B, double Dt, double Way)
{
	const FFolkClip* K = Breed(B.Mesh).Clips; if (!K || B.Ca < 0) return; const auto Go = [&](int32 C, double& P) { const FFolkClip& Q = K[C]; P += Q.Way > 0 ? Q.N * Way / (Q.Way * B.Size) * B.Rate : Q.Fps * B.Rate * Dt; P = Q.bLoop ? std::fmod(P, double(Q.N)) : std::min(P, double(Q.N)); }; Go(B.Ca, B.Pa); if (B.Mix > 0) { Go(B.Cb, B.Pb); B.Mix = std::max(0., B.Mix - Dt / B.Fade); }
}
bool FDriftLife::Done(const FBeast& B) { const FFolkClip* K = Breed(B.Mesh).Clips; return !K || B.Ca < 0 || B.Pa >= K[B.Ca].N - .5; }
void FDriftLife::Setup(AActor& Owner, const drift::Track& P, World& W, const FDriftTheme& T, uint32 Seed, const FDriftPlants* Green)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("DriftNoLife"))) return; Path = &P; Ground = &W; Plants = Green; Id = T.Id; Salt = Seed; bSnow = T.Snow(); Die = Rng(Seed + 11); FParse::Value(FCommandLine::Get(), TEXT("DriftLife="), Dense);
	for (int32 K = 0; K < Meshes; K++)
	{
		const FBreed B = Breed(K); if ((K >= Man0 || K == Pigeon) != (Id == TEXT("neon"))) continue; UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/%s/%s.%s"), B.Clips ? TEXT("folk") : TEXT("life"), B.Mesh, B.Mesh)); if (!M) continue; UDriftFauna* C = NewObject<UDriftFauna>(&Owner); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Owner.GetRootComponent()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bAffectDistanceFieldLighting = false; C->SetVisibleInRayTracing(FDriftQuality::PathTracing()); C->bEvaluateWorldPositionOffsetInRayTracing = FDriftQuality::PathTracing(); /* skrzydła i nogi rusza materiał */ C->SetStaticMesh(M); C->SetCastShadow(B.bShadow); C->bUseGpuLodSelection = B.Clips != nullptr;
		C->NumCustomDataFloats = 12; C->PerInstanceSMData.SetNum(B.Pool); C->PerInstanceSMCustomData.SetNumZeroed(B.Pool * 12); for (int32 I = B.Pool - 1; I >= 0; I--) { C->PerInstanceSMData[I].Transform = FTransform(FQuat::Identity, FVector(0, 0, -50000), FVector(.001)).ToMatrixWithScale(); Pools[K].Free.Add(I); } C->SetHasPerInstancePrevTransforms(true); C->RegisterComponent(); Owner.AddInstanceComponent(C); Pools[K].C = C;
	}
}
void FDriftLife::RenderMode(bool bPt)
{
	for (const FPool& Pool : Pools)
	{
		if (!Pool.C) continue;
		Pool.C->SetEvaluateWorldPositionOffsetInRayTracing(bPt);
		Pool.C->SetVisibleInRayTracing(bPt);
	}
}
void FDriftLife::Reset() { for (FBeast& B : All) Drop(B); All.Reset(); Cells.Reset(); Queue.Reset(); Last = -1; Cues.Reset(); /* spis przeszkód zostaje: rzeczy wracają dokładnie tam, gdzie stały */ }
bool FDriftLife::Take(FBeast& B, int32 M) { Drop(B); FPool& P = Pools[M]; if (!P.C || !P.Free.Num()) return false; B.Mesh = M; B.Slot = P.Free.Pop(); B.Seen = 0; return true; }
void FDriftLife::Drop(FBeast& B) { if (B.Slot < 0) return; Pools[B.Mesh].C->Move(B.Slot, FTransform(FQuat::Identity, FVector(0, 0, -50000), FVector(.001)), true); Pools[B.Mesh].Free.Add(B.Slot); B.Slot = -1; }
double FDriftLife::Floor(double X, double Z, double& S) const { const Proj P = Path->Project(X, Z, S); S = P.s; return std::fabs(P.d) < P.hw + .25 ? P.y : Ground->GroundAt(X, Z); }
/** Miejsce obok drogi: równe, wolne od drzew, domów, mostów i tuneli. */
bool FDriftLife::Spot(double S, double D, double R, double Slope, double& X, double& Y, double& Z) const
{
	if (S < 30 || S > Path->Length() - 30 || World::InRange(Path->def.tunnels, S, 12) || World::InRange(Path->def.bridges, S, 8)) return false; const Proj P = Path->At(S); X = P.cx + P.lx * D; Z = P.cz + P.lz * D; double Hint = S; const Proj Q = Path->Project(X, Z, S); if (std::fabs(D) > P.hw + .3 && std::fabs(Q.d) < P.hw + .3) return false; Y = Floor(X, Z, Hint);
	for (int32 I = 0; I < 4; I++) { double H2 = S; const double A = I * PI / 2, E = std::max(.7, R); if (std::fabs(Floor(X + std::cos(A) * E, Z + std::sin(A) * E, H2) - Y) > Slope * E) return false; } if (Plants && std::fabs(D) > P.hw + .3 && Plants->Busy(X, Z, R)) return false; Near.clear(); Ground->Wide(X, Z, R + 1, Near); for (const Solid* O : Near) if (O->r > 0 ? hyp(O->x - X, O->z - Z) < O->r + R : hyp(O->x - X, O->z - Z) < std::max(O->hx, O->hz) + R) return false; return true;
}
void FDriftLife::Draw(FBeast& B)
{
	UDriftFauna* C = Pools[B.Mesh].C; const FFolkClip* K = Breed(B.Mesh).Clips; float A[4] = {float(B.Ph), float(B.Am), float(B.Hd), 0}; if (K && B.Ca >= 0) { A[0] = float(K[B.Ca].Row + B.Pa); A[1] = B.Mix > 0 ? float(K[B.Cb].Row + B.Pb) : A[0]; A[2] = float(B.Mix * B.Mix * (3 - 2 * B.Mix)); A[3] = float(-B.Look); } if (B.Seen == 0) for (int32 I = 0; I < 4; I++) B.Was[I] = A[I];
	const float D[12] = {B.Tint.R, B.Tint.G, B.Tint.B, A[0], A[1], A[2], B.Was[0], B.Was[1], B.Was[2], float(B.Extra), A[3], B.Was[3]}; C->SetCustomData(B.Slot, MakeArrayView(D, 12), false); for (int32 I = 0; I < 4; I++) B.Was[I] = A[I];
	FTransform T(B.Q, DriftSpace::Pos(B.X, B.Y, B.Z), FVector(B.Size)); C->Move(B.Slot, T, B.Seen == 0); B.Seen = 1;
}
/** Obrót z kierunku biegu lub lotu: kąt w poziomie, pochylenie dziobu w górę i przechył w bok (radiany). */
static FQuat Face(double Yaw, double Pitch, double Bank) { const FVector F = DriftSpace::Dir(std::sin(Yaw) * std::cos(Pitch), std::sin(Pitch), std::cos(Yaw) * std::cos(Pitch)); return FQuat(F, Bank) * FRotationMatrix::MakeFromXZ(F, FVector::UpVector).ToQuat(); }
// ── ROZSTAWIENIE ── gatunki i ich liczba zależą od klimatu trasy
void FDriftLife::Populate(int32 Cell)
{
	Rng R(double(hash2(Cell, int32(Salt & 0xffff), 77) * 4e9)); const double S0 = Cell * 100; const auto Side = [&R] { return R() < .5 ? -1. : 1.; }; const auto Has = [&](double P) { return R() < P * Dense; }; const bool bForest = Id == TEXT("akiyama") || Id == TEXT("alpine") || Id == TEXT("frost") || Id == TEXT("mud"), bSunny = Id == TEXT("akiyama") || Id == TEXT("alpine") || Id == TEXT("mud"), bDry = Id == TEXT("canyon"), bCity = Id == TEXT("neon"), bStorm = Id == TEXT("storm");
	const auto Add = [this, Cell](FBeast& B, int32 Mesh) { B.Cell = Cell; if (Take(B, Mesh)) All.Add(B); };
	// stadko na poboczu albo na skraju jezdni
	const auto Ground_ = [&](int32 Kind, int32 N, double Out, FLinearColor Tint)
	{
		const double S = S0 + R.range(8, 92), Sg = Side(); if (S < 0 || S > Path->Length() - 40) return; const double Hw = Path->At(S).hw, D = Sg * (R() < .3 && !bCity ? Hw - R.range(.2, 1.4) : Hw + R.range(.7, Out)); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; for (int32 I = 0; I < N; I++) { FBeast B; const double A = G.range(0, 6.28), Q = std::sqrt(G()) * (.5 + .32 * N); if (!Spot(S + std::cos(A) * Q, D + std::sin(A) * Q * .7, .15, .55, B.X, B.Y, B.Z)) continue; B.S = S; B.State = Sit; B.Yaw = G.range(0, 6.28); B.Size = G.range(.92, 1.1); B.ActT = G.range(0, 4); B.Wait = G.range(0, .4); B.Side = Sg; B.Tint = Tint * float(G.range(.82, 1.15)); if (Kind == Pigeon && G() < .18) B.Tint = B.Tint * float(G() < .5 ? .5 : 1.5); /* ciemne i białe gołębie */ B.Q = Face(B.Yaw, 0, 0); B.Ca = G() < .6 ? 1 : 0; B.Pa = G.range(0, 30); Add(B, Kind); } });
	};
	const FLinearColor Own(1, 1, 1); if (!bCity && Has(bStorm ? .30 : bDry ? .28 : .62)) Ground_(Finch, 3 + int32(R() * 8), 4, bSnow ? FLinearColor(1.12f, 1.1f, 1.08f) : Own); if (!bCity && Has(bStorm ? .30 : .40)) Ground_(Crow, 2 + int32(R() * 4), 6, Own); if (bCity && Has(.75)) Ground_(Pigeon, 5 + int32(R() * 9), 2.4, Own);
	if (bCity) Crowd(Cell, R);
	// klucz lub stado nad lasem
	if (!bCity && Has(bStorm ? .12 : .30))
	{
		const bool bCrow = bDry || bSnow || R() < .5; const int32 N = bCrow ? 3 + int32(R() * 6) : 9 + int32(R() * 14); const double S = S0 + R.range(0, 100), Yaw = R.range(0, 6.28), Hg = R.range(13, 30), V = bCrow ? 8.5 : 11; const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { if (S > Path->Length() - 20 || World::InRange(Path->def.tunnels, S, 60)) return; Rng G{double(Seed)}; const Proj P = Path->At(S); for (int32 I = 0; I < N; I++) { FBeast B; const double E = G.range(.5, 1) * (bCrow ? 9 : 6); B.Ox = G.range(-1, 1) * E; B.Oy = G.range(-.35, .35) * E; B.Oz = G.range(-1, 1) * E; B.State = Pass; B.S = S; B.Yaw = Yaw; B.X = P.cx - std::sin(Yaw) * 35 + B.Ox; B.Y = P.cy + Hg + B.Oy; B.Z = P.cz - std::cos(Yaw) * 35 + B.Oz; B.R = V; B.T = G.range(0, 9); B.Size = G.range(.94, 1.08); B.Ca = bCrow ? int32(Folk_kruk::lot) : int32(Folk_wrobel::lot); B.Pa = G.range(0, 7); Add(B, bCrow ? Crow : Finch); } });
	}
	if ((bDry || Id == TEXT("alpine")) && Has(.22)) { const double S = S0 + 50, D = Side() * R.range(14, 40), Hg = R.range(18, 34), Rr = R.range(13, 22), A = R.range(0, 6.28); Queue.Add([=, this] { if (S > Path->Length() - 20) return; FBeast B; const Proj P = Path->At(S); B.State = Circle; B.Ox = P.cx + P.lx * D; B.Oz = P.cz + P.lz * D; B.Oy = P.cy + Hg; B.R = Rr; B.T = A; B.X = B.Ox; B.Y = B.Oy; B.Z = B.Oz; B.S = S; B.Ca = Folk_jastrzab::szybuje; Add(B, Hawk); }); }
	if (bSunny && Has(Id == TEXT("mud") ? .35 : .60))
	{
		const double S = S0 + R.range(0, 100), Sg = Side(); const int32 N = 3 + int32(R() * 6); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; static const FLinearColor Wing[] = {{.80f, .30f, .03f}, {.85f, .80f, .62f}, {.10f, .25f, .75f}, {.85f, .62f, .06f}}; const FLinearColor Col = Wing[std::min(3, int32(G() * 4))]; for (int32 I = 0; I < N; I++) { FBeast B; if (!Spot(std::max(35., S) + G.range(-5, 5), Sg * (Path->At(S).hw + G.range(1.2, 6)), .1, 1.2, B.Ox, B.Oy, B.Oz)) continue; B.State = Flit; B.X = B.Ox; B.Y = B.Oy + 1; B.Z = B.Oz; B.S = S; B.T = G.range(0, 60); B.R = G.range(1, 2.4); B.Size = G.range(1.0, 1.35); B.Tint = Col * float(G.range(.8, 1.2)); Add(B, Fly); } });
	}
	const auto Four = [&](int32 Kind, int32 N, double Lo, double Hi, FLinearColor Tint)
	{
		const double S = S0 + R.range(10, 90), Sg = Side(), D = R.range(Lo, Hi); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; for (int32 I = 0, Got = 0; I < N * 4 && Got < N; I++) { FBeast B; const int32 E = I % 2 ? -1 : 1; if (!Spot(S + G.range(-7, 7), Sg * E * (D + G.range(-4, 4)), .9, .42, B.X, B.Y, B.Z)) continue; bool bBeside = false; for (const FBeast& O : All) bBeside |= O.Mesh >= Deer && hyp(O.X - B.X, O.Z - B.Z) < 2.4; if (bBeside) continue; Got++; B.S = S; B.State = Graze; B.Yaw = G.range(0, 6.28); B.Size = G.range(.90, 1.06); B.T = G.range(2, 9); B.Side = Sg * E; B.Tint = Tint * float(G.range(.9, 1.1)); B.Act = Kind == Fox ? (G() < .35 ? int32(Folk_lis::lezy) : int32(Folk_lis::weszy)) : int32(Folk_sarna::je); if (B.Act == Folk_lis::lezy && Kind == Fox) B.T = G.range(25, 60); B.Ca = B.Act; B.Pa = G.range(0, 45); B.Q = Face(B.Yaw, 0, 0); Add(B, Kind); } });
	};
	if (bForest && Has(.30)) Four(Deer, 1 + int32(R() * 3), 13, 26, bSnow ? FLinearColor(1.3f, 1.3f, 1.35f) : FLinearColor(1.7f, 1.35f, 1.05f)); if ((bForest || bDry) && Has(.12)) Four(Fox, 1, 9, 18, bDry ? FLinearColor(1.15f, 1.3f, 1.35f) : FLinearColor(1, 1, 1));
	if (bDry) for (int32 I = 0; I < 2; I++) if (Has(.65)) { const double S = S0 + R.range(0, 100), D = Side() * R.range(3, 24), Sz = R.range(.7, 1.35); Queue.Add([=, this] { FBeast B; const double Hw = Path->At(std::min(S, Path->Length() - 40.)).hw; if (!Spot(S, D + (D < 0 ? -Hw : Hw), .5, .8, B.X, B.Y, B.Z)) return; B.State = Roll; B.S = S; B.Size = Sz; B.R = .34 * Sz; B.Y += B.R; Add(B, Weed); }); }
}
// ── RUCH ──
void FDriftLife::Step(double Time, double S, const Breeze* Air, TConstArrayView<FCar> Cars, bool bSoil)
{
	Cues.Reset(); if (!Path) return; const bool bFirst = Last < 0; const double Dt = bFirst ? 0 : clampd(Time - Last, 0, .1), T0 = FPlatformTime::Seconds(); Last = Time; if (!bYard && Id == TEXT("neon")) Fence(); const int32 A = FMath::FloorToInt32((S - 70) / 100), B = FMath::FloorToInt32((S + 330) / 100);
	for (int32 K = std::max(0, A); K <= B; K++) if (!Cells.Contains(K)) { Cells.Add(K); Populate(K); } for (auto I = Cells.CreateIterator(); I; ++I) if (*I < A - 1 || *I > B + 1) I.RemoveCurrent();
	for (int32 N = bFirst ? 1000 : bSoil ? 1 : 0; N > 0 && Queue.Num(); N--) { const TFunction<void()> F = Queue[0]; Queue.RemoveAt(0); F(); }
	// próba -DriftParada=<metr trasy>: wszyscy obok siebie na jezdni, każdy w innym ruchu (co 3 s następny), żeby obejrzeć modele z bliska
	static const double Show = [] { float V = 0; FParse::Value(FCommandLine::Get(), TEXT("DriftParada="), V); return double(V); }(); if (Show > 0) { static double Next_ = 0; static int32 Turn_ = 0; if (bFirst) { Queue.Reset(); for (FBeast& O : All) Drop(O); All.Reset(); const Proj P = Path->At(Show); int32 N = 0; for (int32 K = 0; K < Meshes; K++) if (Pools[K].C && Breed(K).Clips) { FBeast Q; const int32 Row = N / 8, Col = N % 8; const double D = (Col - 3.5) * (K >= Man0 ? 1.15 : 1.5) + Row * .5, Sw = Show + Row * 1.7; const Proj W = Path->At(Sw); Q.X = W.cx + W.lx * D; Q.Z = W.cz + W.lz * D; Q.S = Sw; Q.Yaw = P.h + PI + .5; Q.Act = N++; Q.Extra = (N % 6) + .5; Q.Tint = K == Deer ? FLinearColor(1.7f, 1.35f, 1.05f) : FLinearColor(1, 1, 1); if (Take(Q, K)) All.Add(Q); } } const bool bTurn = Time > Next_; if (bTurn) { Next_ = Time + 3; Turn_++; } for (FBeast& O : All) { const int32 Many = O.Mesh >= Man0 ? 19 : O.Mesh == Crow ? 5 : O.Mesh == Finch ? 3 : O.Mesh == Pigeon ? 4 : O.Mesh == Hawk ? 2 : O.Mesh == Deer ? 7 : 6; if (bTurn) Play(O, (O.Act + Turn_) % Many, .3, 0); const FFolkClip& Q = Breed(O.Mesh).Clips[O.Ca]; Move(O, Dt, Q.Way * Q.Fps / Q.N * Dt); O.Y = Floor(O.X, O.Z, O.S) + (O.Mesh <= Hawk && O.Mesh >= Crow && Breed(O.Mesh).Clips[O.Ca].N < 24 ? .5 : 0); O.Q = Face(O.Yaw, 0, 0); Draw(O); } return; }
	const double Px = Cars.Num() ? Cars[0].X : 0, Pz = Cars.Num() ? Cars[0].Z : 0;
	for (int32 I = All.Num() - 1; I >= 0; I--)
	{
		FBeast& Q = All[I]; if (Q.Mesh >= Man0) { if (!Person(Q, Dt, Cars) || hyp(Q.X - Px, Q.Z - Pz) > 330) { Drop(Q); All.RemoveAtSwap(I); } else Draw(Q); continue; } if (Q.State <= Flit) Bird(Q, Dt, Air, Cars); else if (Q.State == Roll) Tumble(Q, Dt, Air, Cars); else Beast(Q, Dt, Cars);
		const double D = hyp(Q.X - Px, Q.Z - Pz); if (Q.Slot < 0 || D > (Q.State == Pass || Q.State == Circle ? 460 : 390) || (Q.State == Leave && (D > 190 || Q.T > 22))) { Drop(Q); All.RemoveAtSwap(I); continue; } Draw(Q);
	}
	// śpiew w lesie: rzadko i z różnych stron
	if ((Song -= Dt) < 0) { Song = Die.range(1.4, 6); const bool bQuiet = Id == TEXT("storm") || Id == TEXT("neon"); if (!bQuiet && Dt > 0) { const double W = Die.range(0, 6.28), E = Die.range(12, 45); const bool bCaw = bSnow || Id == TEXT("canyon") ? Die() < .7 : Die() < .15; Cues.Add({bCaw ? Caw : Chirp, Px + std::cos(W) * E, Pz + std::sin(W) * E, .7}); } }
	Bangs.Reset(); if (!bFirst) Worst = std::max(Worst, (FPlatformTime::Seconds() - T0) * 1000);
}
void FDriftLife::Bird(FBeast& B, double Dt, const Breeze* Air, TConstArrayView<FCar> Cars)
{
	B.T += Dt; const bool bCrow = B.Mesh == Crow, bPigeon = B.Mesh == Pigeon; const int32 Fly_ = bCrow ? int32(Folk_kruk::lot) : bPigeon ? int32(Folk_golab::lot) : int32(Folk_wrobel::lot); const double Beat = bCrow ? 2.3 : bPigeon ? 1.7 : 3.1; // krotność tempa nagranego machania: 3,5, 6,4 i 11,6 uderzenia na sekundę
	if (B.State == Sit)
	{
		// ucieka, zanim auto dojedzie: odległość rośnie z prędkością; huk zderzenia podrywa całe stado
		const auto Off = [&](double Vx, double Vz) { const double V = hyp(Vx, Vz); B.State = Leave; Told[3]++; B.T = 0; const Proj P = Path->Project(B.X, B.Z, B.S); B.Side = P.d < 0 ? -1 : 1; const double Away = std::atan2(P.lx * B.Side, P.lz * B.Side), Along = V > 2 ? std::atan2(Vx, Vz) : Away; B.Yaw = Away + Turn(Away, Along) * Die.range(.05, .45) + Die.range(-.3, .3); B.R = (bCrow ? 9.5 : bPigeon ? 13 : 11) * Die.range(.9, 1.1); B.Vx = std::sin(B.Yaw) * 2; B.Vz = std::cos(B.Yaw) * 2; B.Vy = 2.6; Play(B, bCrow ? int32(Folk_kruk::start) : bPigeon ? int32(Folk_golab::start) : Fly_, .06); B.Rate = bCrow || bPigeon ? 1.5 : Beat; Cues.Add({Wings, B.X, B.Z, bCrow || bPigeon ? 1. : .5}); if (bCrow && Die() < .5) Cues.Add({Caw, B.X, B.Z, 1}); };
		for (const FCar& C : Cars) { const double Dx = B.X - C.X, Dz = B.Z - C.Z, D = hyp(Dx, Dz), V = hyp(C.Vx, C.Vz), Near_ = V < 1.5 ? 3.2 : 13 + 1.05 * V + (V > 1 && Dx * C.Vx + Dz * C.Vz < 0 ? -.8 * V : 0); if (D > Near_ + 4 * B.Wait) continue; Off(C.Vx, C.Vz); return; } for (const FBang& G : Bangs) if (G.K > 2 && hyp(B.X - G.X, B.Z - G.Z) < 30 + 4 * G.K - 20 * B.Wait) { Off(B.X - G.X, B.Z - G.Z); return; }
		// dziobie, rozgląda się i podskakuje o parę centymetrów
		if (B.Hold > 0) { const double Len = bCrow || bPigeon ? .34 : .20; B.Hold = std::max(0., B.Hold - Dt / Len); const double K = 1 - B.Hold, E = K * K * (3 - 2 * K); B.X = B.Ox + B.Rx * E; B.Z = B.Oz + B.Rz * E; const double G = Floor(B.X, B.Z, B.S); B.Y = B.Oy + (G - B.Oy) * E + (bPigeon ? .008 : bCrow ? .05 : .035) * 4 * K * (1 - K); B.Yaw += Turn(B.Yaw, B.Turn0) * std::min(1., Dt * 14); }
		else if ((B.ActT -= Dt) < 0) { B.ActT = Die.range(1.4, 5.5); Play(B, Die() < .6 ? 1 : 0, .18); if (Die() < .6) { B.Turn0 = B.Yaw + Die.range(-1.2, 1.2); const double E = (bCrow || bPigeon ? .22 : .12) * Die.range(.5, 1.2); B.Ox = B.X; B.Oy = B.Y; B.Oz = B.Z; B.Rx = std::sin(B.Turn0) * E; B.Rz = std::cos(B.Turn0) * E; B.Hold = 1; } }
		B.Rate = 1; Move(B, Dt); B.Q = Face(B.Yaw, 0, 0); return;
	}
	if (B.State == Leave)
	{
		const double Sp = B.R * smooth(-.3, 1.6, B.T), Up = B.T < 2.2 ? (bCrow ? 3.4 : 4.6) : B.T < 6 ? 1.6 : .4 * std::sin(B.T); double Vx = std::sin(B.Yaw) * Sp, Vz = std::cos(B.Yaw) * Sp; if (Air) { Vx += Air->dx * Air->Speed(B.X, B.Z) * .18; Vz += Air->dz * Air->Speed(B.X, B.Z) * .18; } B.Yaw += std::sin(B.T * 1.3 + B.Wait * 20) * .5 * Dt; const double Ox = B.Vx, Oz = B.Vz; B.Vx = Damp(B.Vx, Vx, 3, Dt); B.Vz = Damp(B.Vz, Vz, 3, Dt); B.Vy = Damp(B.Vy, Up, 3, Dt);
		B.X += B.Vx * Dt; B.Y += B.Vy * Dt; B.Z += B.Vz * Dt; const double G = Ground->GroundAt(B.X, B.Z); if (B.Y < G + 1) { B.Y = G + 1; B.Vy = std::max(B.Vy, 2.5); } if (B.Ca != Fly_ && (Done(B) || B.Ca == 0)) Play(B, Fly_, .12); if (B.Ca == Fly_) { B.Rate = Beat * (B.T < 1.4 ? 1.1 : .85); if (B.T > 3 && !bPigeon && std::sin(B.T * (bCrow ? 1.1 : 6.5) + B.Wait * 20) < -.35) Play(B, bCrow ? int32(Folk_kruk::szybuje) : 0, bCrow ? .35 : .07); } else if (bCrow && B.Ca == Folk_kruk::szybuje && std::sin(B.T * 1.1 + B.Wait * 20) > -.35) Play(B, Fly_, .3); Move(B, Dt); const double Y = std::atan2(B.Vx, B.Vz), W = Dt > 0 ? (B.Vx * Oz - B.Vz * Ox) / std::max(1., Sp * Sp) / Dt : 0; B.Bank = Damp(B.Bank, clampd(W * 1.4, -.9, .9), 5, Dt); B.Q = Face(Y, clampd(std::atan2(B.Vy, std::max(1.5, Sp)), -.5, .9), B.Bank); return;
	}
	if (B.State == Pass)
	{
		const double W = .55 * std::sin(B.T * .21 + B.S * .1) * .25; B.Yaw += W * Dt; double Vx = std::sin(B.Yaw) * B.R, Vz = std::cos(B.Yaw) * B.R; const double Bx = .9 * std::cos(B.T * 1.1 + B.Ox), Bz = .9 * std::sin(B.T * .9 + B.Oz); B.X += (Vx + Bx) * Dt; B.Z += (Vz + Bz) * Dt; B.Y += .55 * std::sin(B.T * .8 + B.Oy * 2) * Dt; const double G = Ground->GroundAt(B.X, B.Z) + 11; if (B.Y < G) B.Y = Damp(B.Y, G, 1.2, Dt);
		const double On = bCrow ? smooth(-.75, -.35, std::sin(B.T * .8 + B.Ox)) : smooth(-.25, .1, std::sin(B.T * 6 + B.Ox)); B.Rate = B.Ca == Fly_ ? Beat * .82 : 1; if (B.Mix <= 0) Play(B, On > .5 ? Fly_ : bCrow ? int32(Folk_kruk::szybuje) : 0, bCrow ? .4 : .07); Move(B, Dt); B.Q = Face(std::atan2(Vx + Bx, Vz + Bz), .06 * std::sin(B.T * .8 + B.Oy * 2), -W * 2.5 - Bx * .12); return;
	}
	if (B.State == Circle) { const double V = 8.5, W = V / B.R; B.T += W * Dt - Dt; B.X = B.Ox + std::sin(B.T) * B.R; B.Z = B.Oz + std::cos(B.T) * B.R; B.Y = B.Oy + 1.6 * std::sin(B.T * .7); B.Wait += Dt; { const bool bFlap = std::fmod(B.Wait, 11.) < 1.8; B.Rate = bFlap ? 1.5 : 1; if (B.Mix <= 0) Play(B, bFlap ? int32(Folk_jastrzab::lot) : int32(Folk_jastrzab::szybuje), .5); Move(B, Dt); } B.Q = Face(B.T + PI / 2, .03, -std::atan(V * V / B.R / 9.81) * .8); return; }
	// motyl krąży nad kwiatami, a podmuch i przejeżdżające auto go odrzucają
	for (const FCar& C : Cars) { const double Dx = B.X - C.X, Dz = B.Z - C.Z, D = hyp(Dx, Dz), V = hyp(C.Vx, C.Vz); if (D < 5 && V > 4) { const double K = (1 - D / 5) * std::min(V, 35.) * Dt; B.Vx += (Dx / std::max(.3, D) * 1.6 + C.Vx / V) * K; B.Vz += (Dz / std::max(.3, D) * 1.6 + C.Vz / V) * K; B.Vy += 1.3 * K; } }
	const double T = B.T, Hx = B.Ox + B.R * (std::sin(T * .43) + .55 * std::sin(T * 1.13 + 1)) + .22 * std::sin(T * 5.1), Hz_ = B.Oz + B.R * (std::cos(T * .37 + .5) + .55 * std::sin(T * .97)) + .22 * std::cos(T * 4.3), Hy = B.Oy + 1.0 + .45 * std::sin(T * .71) + .16 * std::sin(T * 3.7), Wd = Air ? Air->Speed(B.X, B.Z) * .11 : 0; const double Ox = B.X, Oz = B.Z; B.Vx = Damp(B.Vx, (Hx - B.X) * 1.6 + (Air ? Air->dx * Wd : 0), 3.5, Dt); B.Vz = Damp(B.Vz, (Hz_ - B.Z) * 1.6 + (Air ? Air->dz * Wd : 0), 3.5, Dt); B.Vy = Damp(B.Vy, (Hy - B.Y) * 1.8, 3.5, Dt); B.X += B.Vx * Dt; B.Y = std::max(B.Y + B.Vy * Dt, B.Oy + .15); B.Z += B.Vz * Dt;
	if (hyp(B.X - Ox, B.Z - Oz) > 1e-5) B.Yaw += Turn(B.Yaw, std::atan2(B.X - Ox, B.Z - Oz)) * std::min(1., Dt * 7); B.Am = .55 + .45 * smooth(-.6, 0, std::sin(T * 2.1 + B.R * 9)); B.Ph += 2 * PI * 8.5 * Dt; B.Q = Face(B.Yaw, .25, .15 * std::sin(T * 3));
}
void FDriftLife::Beast(FBeast& B, double Dt, TConstArrayView<FCar> Cars)
{
	const bool bFox = B.Mesh == Fox; B.T -= Dt; double Best = 1e9, Fx = 0, Fz = 1, Fv = 0; for (const FCar& C : Cars) if (const double D = hyp(B.X - C.X, B.Z - C.Z); D < Best) { Best = D; Fx = C.Vx; Fz = C.Vz; Fv = hyp(C.Vx, C.Vz); }
	const Proj P = Path->Project(B.X, B.Z, B.S); B.S = P.s; const double Sg = P.d < 0 ? -1 : 1, Away = std::atan2(P.lx * Sg, P.lz * Sg); double Want = B.Yaw, Sp = 0; bool bBang = false; for (const FBang& G : Bangs) bBang |= G.K > 2 && hyp(B.X - G.X, B.Z - G.Z) < 50 + 5 * std::min(G.K, 12.);
	// śpiący lis najpierw wstaje, a sarna podrywa głowę i dopiero rusza
	if (B.State != Run && B.State != Rise && ((Best < 27 + .42 * Fv && Fv > 1.5) || bBang)) { Told[3]++; B.Ox = Fv > 3 ? Turn(Away, std::atan2(Fx, Fz)) * Die.range(.15, .5) : Die.range(-.4, .4); B.Wait = 0; const bool bDown = bFox && B.State == Graze && B.Act == Folk_lis::lezy; if (bDown) { B.State = Rise; Play(B, Folk_lis::wstaje, .12); B.Rate = 2; } else if (!bFox && Best > 18 && B.R < .4) { B.State = Rise; Play(B, Folk_sarna::plosz, .1); B.Rate = 1.35; } else B.State = Run; B.T = bFox ? 6 : 8; }
	if (B.State == Rise && B.Pa >= Breed(B.Mesh).Clips[B.Ca].N * (bFox ? .88 : .95)) { B.State = Run; B.R = std::max(B.R, 1.5); if (!bFox && Die() < .4) { Play(B, Folk_sarna::skok, .12); B.R = 4; } }
	if (B.State == Rise) Want = bFox ? B.Yaw : Away;
	else if (B.State == Run)
	{
		// zawsze od drogi; po oddaleniu biegnie wzdłuż niej i zwalnia
		const double Far = smooth(38, 62, std::fabs(P.d)); Want = Away + clampd(B.Ox, -1.1, 1.1) * (1 - Far) + Far * (B.Ox < 0 ? -1.5 : 1.5); if (std::fabs(P.d) > 78) Want = Away + PI * .5; Sp = (bFox ? 7.6 : 9.2) * smooth(-.2, 1.5, B.T); if (B.T <= 0 && Best > 60) { B.State = Graze; B.T = Die.range(3, 6); B.Act = bFox ? int32(Folk_lis::stoi) : int32(Folk_sarna::czuwa); } else B.T = std::max(B.T, .6);
		if ((B.Wait -= Dt) < 0) { B.Wait = .12; double Push = 0; Near.clear(); Ground->Wide(B.X, B.Z, 9, Near); const double Sx = std::sin(B.Yaw), Cz = std::cos(B.Yaw); for (const Solid* O : Near) { const double Dx = O->x - B.X, Dz = O->z - B.Z, F = Dx * Sx + Dz * Cz, L = Dx * Cz - Dz * Sx, Rr = (O->r > 0 ? O->r : std::max(O->hx, O->hz)) + .8; if (F > -.3 && F < 8 + Rr && std::fabs(L) < Rr) Push += (L > 0 ? -1 : 1) * (1.5 - std::fabs(L) / Rr) * (1.2 - std::min(1., F / 9)); } B.Oy = clampd(Push, -1.5, 1.5); } Want += B.Oy;
	}
	else
	{
		const bool bWary = Best < 75 && Fv > 1.5; if (B.State == Walk) { Sp = bFox ? .85 : .95; Want = B.Oz; if (std::fabs(P.d) < P.hw + 7) Want = B.Oz = Away; if ((B.Wait -= Dt) < 0) { B.Wait = .5; Near.clear(); Ground->Wide(B.X + std::sin(B.Yaw) * 1.6, B.Z + std::cos(B.Yaw) * 1.6, .9, Near); if (Near.size()) B.Oz += 1.4; } }
		if (bWary && !bFox) { Sp = 0; B.State = Graze; B.Act = Folk_sarna::czuwa; B.T = std::max(B.T, 1.5); }
		if (B.T <= 0 && (!bFox || B.Act != Folk_lis::lezy || B.State == Walk)) { const double Q = Die(); if (bFox) { B.State = Q < .5 ? Graze : Walk; B.Act = Q < .32 ? int32(Folk_lis::weszy) : int32(Folk_lis::stoi); } else { B.State = Q < .3 ? Walk : Graze; B.Act = Q > .86 ? int32(Folk_sarna::stoi) : Q > .72 ? int32(Folk_sarna::czuwa) : int32(Folk_sarna::je); } B.T = B.State == Walk ? Die.range(2, 4) * (bFox ? 2 : 1) : B.Act == Folk_sarna::je && !bFox ? Die.range(6, 13) : Die.range(2.5, 5); B.Oz = B.Yaw + Die.range(-.9, .9); } else if (B.T <= 0) B.T = Die.range(20, 50);
	}
	B.R = Damp(B.R, Sp, Sp > B.R ? 2 : 2.2, Dt); if (B.R < .06 && Sp == 0) B.R = 0; const double W = clampd(Turn(B.Yaw, Want) * 3.2, -2.6, 2.6) * (B.State == Rise && !bFox ? .7 : clampd(B.R * .9, 0, 1)); B.Yaw += W * Dt; const double Sx = std::sin(B.Yaw), Cz = std::cos(B.Yaw); B.X += Sx * B.R * Dt; B.Z += Cz * B.R * Dt;
	if (B.State != Rise)
	{
		const int32 Go = bFox ? int32(Folk_lis::chod) : int32(Folk_sarna::chod), Fast = bFox ? int32(Folk_lis::bieg) : int32(Folk_sarna::galop); const bool bJump = !bFox && B.Ca == Folk_sarna::skok && !Done(B); if (bJump) B.Rate = 1 / 1.8; else if (B.R > (bFox ? 1.7 : 2.2)) { Play(B, Fast, .16); B.Rate = bFox ? 1 : .8; if (!bFox && B.Pa < 1 && B.R > 7 && Die() < .8 * Dt) Play(B, Folk_sarna::skok, .12); } else if (B.R > .12) { Play(B, Go, .25); B.Rate = 1; } else { Play(B, B.Act, .45); B.Rate = 1; }
	}
	Move(B, Dt, B.R * Dt);
	const double L = .42 * B.Size * (bFox ? .5 : 1), Yf = Ground->GroundAt(B.X + Sx * L, B.Z + Cz * L), Yb = Ground->GroundAt(B.X - Sx * L, B.Z - Cz * L), G = std::min((Yf + Yb) / 2, Ground->GroundAt(B.X, B.Z) + .1); B.Y = Dt > 0 ? Damp(B.Y, G, 16, Dt) : G; B.Vx = Damp(B.Vx, std::atan2(Yf - Yb, 2 * L), 8, Dt); B.Q = Face(B.Yaw, clampd(B.Vx, -.6, .6), 0);
}
void FDriftLife::Tumble(FBeast& B, double Dt, const Breeze* Air, TConstArrayView<FCar> Cars)
{
	if (Dt <= 0) return; const double V = Air ? Air->Speed(B.X, B.Z) : 4, Wx = Air ? Air->dx : 1, Wz = Air ? Air->dz : 0, G = Floor(B.X, B.Z, B.S) + B.R * .92; const bool bDown = B.Y <= G + .02; const double K = (V > 5.5 ? .16 : .03) * V / 6; B.Vx += (Wx * V * .75 - B.Vx) * K * Dt * 4; B.Vz += (Wz * V * .75 - B.Vz) * K * Dt * 4; B.Vy -= 6.5 * Dt; if (bDown) { B.Vx *= std::exp(-.5 * Dt); B.Vz *= std::exp(-.5 * Dt); }
	const double Sp = hyp(B.Vx, B.Vz); B.X += B.Vx * Dt; B.Y += B.Vy * Dt; B.Z += B.Vz * Dt; double S = B.S; const double Y = Floor(B.X, B.Z, S) + B.R * .92; if (B.Y < Y) { if (Y - B.Y > .9) { B.X -= B.Vx * Dt; B.Z -= B.Vz * Dt; B.Vx *= -.3; B.Vz *= -.3; } else { B.Y = Y; B.Vy = Sp > 1.5 && Die() < .35 ? Die.range(.6, 1.9) * std::min(1.6, Sp / 4) : std::max(0., -B.Vy * .35); } }
	Near.clear(); Ground->Near(B.X, B.Z, Near); for (const Solid* O : Near) { const double Dx = B.X - O->x, Dz = B.Z - O->z, D = hyp(Dx, Dz), E = (O->r > 0 ? O->r : std::max(O->hx, O->hz)) + B.R * .8; if (D < E && D > .01) { const double Nx = Dx / D, Nz = Dz / D, Vn = B.Vx * Nx + B.Vz * Nz; B.X = O->x + Nx * E; B.Z = O->z + Nz * E; if (Vn < 0) { B.Vx -= 1.4 * Vn * Nx; B.Vz -= 1.4 * Vn * Nz; } B.Vx += -Nz * .8 * Dt * V; B.Vz += Nx * .8 * Dt * V; } }
	for (const FCar& C : Cars) { const double Cv = hyp(C.Vx, C.Vz); if (Cv < 1) continue; const double Ux = C.Vx / Cv, Uz = C.Vz / Cv, Dx = B.X - C.X, Dz = B.Z - C.Z, F = Dx * Ux + Dz * Uz, L = Dx * Uz - Dz * Ux; if (F > -2.2 && F < 2.4 + B.R && std::fabs(L) < 1.05 + B.R && B.Y - G < 1.3) { const double Q = Die.range(.9, 1.25); B.Vx = Ux * Cv * Q + Uz * L * 2.2; B.Vz = Uz * Cv * Q - Ux * L * 2.2; B.Vy = 1.5 + .11 * Cv * Die.range(.8, 1.4); B.X = C.X + Ux * (2.45 + B.R) + Uz * L; B.Z = C.Z + Uz * (2.45 + B.R) - Ux * L; } }
	if (Sp > .02) B.Q = (DriftSpace::Rot(B.Vz / Sp, 0, -B.Vx / Sp, Sp * Dt / B.R) * B.Q).GetNormalized();
}
FString FDriftLife::Tell() const { int32 N[Meshes] = {}, Men = 0; for (const FBeast& B : All) { N[B.Mesh]++; Men += B.Mesh >= Man0; } FString S = FString::Printf(TEXT("ludzi %d, odskoków %d, kucnięć %d, ucieczek %d, spłoszonych zwierząt %d; "), Men, Told[0], Told[1], Told[2], Told[3]); for (int32 K = 0; K < Meshes; K++) if (N[K]) S += FString::Printf(TEXT("%s %d, "), Breed(K).Mesh, N[K]); if (FParse::Param(FCommandLine::Get(), TEXT("DriftTellLife"))) for (const FBeast& B : All) if (B.State == Graze || B.State == Walk || B.State == Sit || B.State >= Stand) { const Proj P = Path->Project(B.X, B.Z, B.S); S += FString::Printf(TEXT("[%s s %.0f d %.1f r %d%s] "), Breed(B.Mesh).Mesh, P.s, P.d, B.Ca, B.State == Hop ? TEXT(" odskok") : B.State == Duck ? TEXT(" kuca") : B.Flee > 0 ? TEXT(" ucieka") : TEXT("")); } return S; }
// ── PRZECHODNIE ── chodzą wzdłuż chodnika, omijają to, co na nim stoi, a część patrzy na wyścig. O: odległość od krawędzi chodnika w metrach
bool FDriftLife::Taken(double X, double Z, double R) const
{
	const auto In = [&](double Ox, double Oz, double C, double S, double Hx, double Hz) { const double Dx = X - Ox, Dz = Z - Oz; return std::fabs(C * Dx - S * Dz) < Hx + R && std::fabs(S * Dx + C * Dz) < Hz + R; };
	Near.clear(); Ground->Wide(X, Z, R + 1, Near); for (const Solid* O : Near) if (O->r > 0 ? hyp(O->x - X, O->z - Z) < O->r + R : In(O->x, O->z, O->c, O->s, O->hx, O->hz)) return true;
	if (const TArray<int32>* L = Yard.Find(FIntPoint(FMath::FloorToInt32(X / 8), FMath::FloorToInt32(Z / 8)))) for (int32 I : *L) { const FBlock& B = Things[I]; if (In(B.X, B.Z, B.C, B.S, B.Hx, B.Hz)) return true; } return false;
}
void FDriftLife::Crowd(int32 Cell, Rng& R)
{
	static const FLinearColor Coats[] = {{1, 1, 1}, {1, 1, 1}, {.62f, .66f, .76f}, {1.22f, 1.14f, 1.f}, {.84f, .62f, .54f}, {.60f, .76f, .66f}, {.74f, .82f, 1.1f}, {.45f, .45f, .48f}}; constexpr int32 Kinds = UE_ARRAY_COUNT(FolkMen);
	// Mate: wspólne ziarno idących razem albo rozmawiających; Ang: miejsce w kółku rozmowy
	const auto One = [&](ERole Role, double S, double Sg, double O, uint32 Mate = 0, double Ang = 0)
	{
		const uint32 Seed = uint32(R() * 4e9); Queue.Add([=, this] { Rng G{double(Seed)}, H{double(Mate ? Mate : Seed / 2 + 7)}; if (S < 25 || S > Path->Length() - 30 || World::InRange(Path->def.tunnels, S, 60)) return; FBeast B; B.S = S; B.Side = Sg; B.Role = Role; B.Oy = H.range(1.0, 1.5); B.Bank = H() < .5 ? -1 : 1; B.State = Role == Stroll ? Walk : Stand; B.T = 0; const bool bRing = Role == Talk; double Sq = S, Oo = O; if (bRing) { Sq = S + std::cos(Ang) * .52; Oo = O + std::sin(Ang) * .52; }
			int32 M = -1; for (int32 I = 0, V = std::min(Kinds - 1, int32(G() * Kinds)); I < Kinds && M < 0; I++) { const int32 K = (V + I * 5) % Kinds; if (!Pools[Man0 + K].Free.Num() || (FolkMen[K].bBrolly && (Role == Watch || Role == Type) && I < Kinds - 3 && G() < .6)) continue; M = K; } if (M < 0) return; const FFolkMan& Who = FolkMen[M];
			B.Size = G.range(.94, 1.04); B.Tint = Coats[std::min(7, int32(G() * 8))] * float(G.range(.86, 1.14)); { const double Q = G(); B.Extra = (Q < .40 ? 0 : Q < .55 ? 1 : Q < .73 ? 2 : Q < .82 ? 3 : Q < .91 ? 4 : 5) + (Who.bBrolly ? .12 : .92); }
			// kto trafia na kosz albo latarnię, staje parę kroków dalej, a nie znika
			Proj P; bool bPut = false; const double S1 = Sq, O1 = Oo; for (int32 I = 0; I < (bRing ? 6 : 14) && !bPut; I++)
			{
				if (I) { Sq = clampd(S1 + G.range(-1, 1) * (bRing ? .2 : Role == Watch ? 3 : 2 + I), 26, Path->Length() - 31); Oo = bRing ? O1 + G.range(-.2, .2) : Role == Watch ? G.range(.62, 2.0) : G.range(.7, 4.2); } P = Path->At(Sq); const double D = (P.hw + Path->Shoulder(Sq, int32(Sg)) + Oo) * Sg; B.X = P.cx + P.lx * D; B.Z = P.cz + P.lz * D; const Proj Q = Path->Project(B.X, B.Z, Sq); if (std::fabs(Q.d) < Q.hw + .5 || std::fabs(Ground->GroundAt(B.X, B.Z) - P.y) > .6 || Taken(B.X, B.Z, .38)) continue;
				bPut = true; B.S = Sq; for (const FBeast& E : All) if (E.Mesh >= Man0 && hyp(E.X - B.X, E.Z - B.Z) < .8) { bPut = false; break; }
			}
			if (!bPut) return; B.Ox = B.Oz = B.Home = Oo; const double In = std::atan2(-P.lx * Sg, -P.lz * Sg); // In: twarzą do jezdni
			B.Yaw = Role == Stroll ? P.h + (B.Bank < 0 ? PI : 0) : Role == Watch ? In + G.range(-.45, .45) : Role == Talk ? 0 : In + G.range(-2.2, 2.2); if (Role == Talk) { const Proj Q = Path->At(S); const double D = (Q.hw + Path->Shoulder(S, int32(Sg)) + O) * Sg; B.Yaw = std::atan2(Q.cx + Q.lx * D - B.X, Q.cz + Q.lz * D - B.Z); } B.Turn0 = B.Yaw;
			const FFolkClip* K = Who.Clips; const double Sec[] = {K[0].Way * K[0].Fps / K[0].N, K[1].Way * K[1].Fps / K[1].N, K[2].Way * K[2].Fps / K[2].N}; for (int32 I = 1; I < 3; I++) if (std::fabs(Sec[I] - B.Oy) < std::fabs(Sec[B.Gait] - B.Oy)) B.Gait = I; B.Act = Role == Talk ? (Ang < 1 ? int32(Folk_man::mowi) : int32(Folk_man::slucha)) : Role == Type ? int32(Folk_man::pisze) : Role == Call ? int32(Folk_man::dzwoni) : Role == Idle ? int32(Folk_man::czeka) : G() < .5 ? int32(Folk_man::stoi) : int32(Folk_man::stoi2); B.ActT = G.range(2, 9); B.Ca = Role == Stroll ? B.Gait : B.Act; B.Pa = G.range(0, K[B.Ca].N - 1);
			B.R = Role == Stroll ? B.Oy : 0; B.Y = Ground->GroundAt(B.X, B.Z); B.Cell = Cell; B.Q = Face(B.Yaw, 0, 0); if (Take(B, Man0 + M)) All.Add(B); });
	};
	const double S0 = Cell * 100; const int32 N = int32((7 + R() * 7) * Dense); for (int32 I = 0; I < N; I++) { const double S = S0 + R.range(0, 100), Sg = R() < .5 ? -1 : 1, O = R.range(.9, 2.9); const bool bPair = R() < .28; const uint32 Mate = bPair ? uint32(R() * 4e9) | 1u : 0u; One(Stroll, S, Sg, O, Mate); if (bPair) One(Stroll, S + .1, Sg, O + .82, Mate); }
	for (int32 K = 0; K < 2; K++) if (R() < .8 * Dense) { const double S = S0 + R.range(5, 95), Sg = R() < .5 ? -1 : 1; for (int32 I = 2 + int32(R() * 4); I > 0; I--) One(Watch, S + R.range(-2.6, 2.6), Sg, R.range(.62, 1.7)); }
	for (int32 K = 0; K < 2; K++) if (R() < .6 * Dense) { const double S = S0 + R.range(5, 95), Sg = R() < .5 ? -1 : 1, O = R.range(1.5, 3.4), A = R.range(0, .9); const int32 M = R() < .35 ? 3 : 2; for (int32 I = 0; I < M; I++) One(Talk, S, Sg, O, 0, A + I * 2 * PI / M); }
	for (int32 K = 0; K < 3; K++) if (R() < .65 * Dense) { const double S = S0 + R.range(3, 97), Sg = R() < .5 ? -1 : 1, Q = R(); One(Q < .45 ? Type : Q < .72 ? Call : Idle, S, Sg, R.range(1.4, 3.8)); }
}
/** Co stoi na chodnikach. Prostokąt obejmujący latarnię z wysięgnikiem zasłania pół chodnika, choć przeszkodą jest tylko słup, więc wysokie rzeczy liczą się od podstawy, a wiszące wcale. */
void FDriftLife::Fence()
{
	bYard = true; Things.Reset(); Yard.Reset(); if (Blocks) Blocks(Things); for (int32 I = 0; I < Things.Num(); I++)
	{
		FBlock& T = Things[I]; const double G = Ground->GroundAt(T.Bx, T.Bz); if (T.Y > G + 2.05) { T.Hx = T.Hz = -9; continue; } if (T.H > 3 && std::max(T.Hx, T.Hz) > .35) { T.X = T.Bx; T.Z = T.Bz; T.Hx = std::min(T.Hx, .3); T.Hz = std::min(T.Hz, .3); }
		const double E = std::max(T.Hx, T.Hz) + .6; for (int32 X = FMath::FloorToInt32((T.X - E) / 8); X <= FMath::FloorToInt32((T.X + E) / 8); X++) for (int32 Z = FMath::FloorToInt32((T.Z - E) / 8); Z <= FMath::FloorToInt32((T.Z + E) / 8); Z++) Yard.FindOrAdd(FIntPoint(X, Z)).Add(I);
	}
}
/** Jedna klatka człowieka. Zwykłe zajęcia przerywa odruch: odskok przed pędzącym autem, kucnięcie i ucieczka po zderzeniu, bieg przed autem na chodniku. */
bool FDriftLife::Person(FBeast& B, double Dt, TConstArrayView<FCar> Cars)
{
	using namespace Folk_man; const FFolkMan& Who = FolkMen[B.Mesh - Man0]; const FFolkClip* Clips = Who.Clips; const bool bFree = !Who.bBrolly; // z parasolem nie klaszcze i nie robi zdjęć
	B.T += Dt; B.Calm -= Dt; B.Alert -= Dt; B.Flee -= Dt; const Proj P = Path->At(B.S); const double Sg = B.Side, Lim = P.hw + Path->Shoulder(B.S, int32(Sg)); const auto Spot_ = [&](double S, double O, double& X, double& Z) { const Proj Q = Path->At(S); const double D = (Q.hw + Path->Shoulder(S, int32(Sg)) + O) * Sg; X = Q.cx + Q.lx * D; Z = Q.cz + Q.lz * D; }; const auto Settle = [&] { const Proj Q = Path->Project(B.X, B.Z, B.S); B.S = Q.s; B.Ox = B.Oz = std::max(.3, Q.d * Sg - Q.hw - Path->Shoulder(Q.s, int32(Sg))); };
	double Best = 1e9, Cx = 0, Cz = 0, Cv = 0, Ux = 0, Uz = 1, Rush = 0; for (const FCar& C : Cars) { const double Dx = B.X - C.X, Dz = B.Z - C.Z, D = hyp(Dx, Dz), V = hyp(C.Vx, C.Vz); if (D < Best) { Best = D; Cx = C.X; Cz = C.Z; Cv = V; if (V > .5) { Ux = C.Vx / V; Uz = C.Vz / V; } } if (V > 17) { const double F = (Dx * C.Vx + Dz * C.Vz) / V, L = std::fabs(Dx * C.Vz - Dz * C.Vx) / V; const double Lr = 4.5 + .11 * V; /* im szybciej, tym z dalsza robi wrażenie: 6,5 m przy 65 km/h, 9 m przy 150 */ if (F > -1 && F < V * .46 && L < Lr) Rush = std::max(Rush, std::min(1.3, V / 34) * (1.3 - L / Lr)); } }
	const double Fwd = (B.X - Cx) * Ux + (B.Z - Cz) * Uz, Lat = (B.X - Cx) * Uz - (B.Z - Cz) * Ux; const bool bComes = Cv > 4 && Fwd > -2 && Fwd < 14 + 1.1 * Cv; const Proj Cp = Best < 40 ? Path->Project(Cx, Cz, B.S) : P; const bool bLoose = Best < 22 && Cv > 1.5 && Cp.d * Sg > Lim - .4 && Fwd > -2.5, bBusy = B.State == Hop || B.State == Duck || B.State == Scare;
	if (Best < 1.5 && Cv > 1) return false; if (bLoose && B.State != Scare) { B.State = Scare; B.Wait = 0; B.Vx = Lat >= 0 ? 1 : -1; B.Due = -1; Told[2]++; } if (B.State == Scare && !bLoose && Best > 26) { B.State = Stand; B.Alert = Die.range(4, 8); B.Rx = Cx; B.Rz = Cz; B.Act = nerwowo; B.ActT = B.Alert; B.T = -B.Alert; }
	// odruchy: każdy po swoim opóźnieniu, a potem chwila spokoju, żeby jeden przejazd nie płoszył dwa razy
	for (const FBang& G : Bangs)
	{
		const double D = hyp(B.X - G.X, B.Z - G.Z), K = std::min(G.K, 14.); if (G.K < 2.2 || D > 9 + 1.7 * K) continue; if (B.State == Duck) { B.Hold = std::max(B.Hold, Die.range(.4, 1.2)); continue; } if (bBusy || B.Flee > 0 || B.Due >= 0) continue;
		const double Near_ = 1 - D / (9 + 1.7 * K), Q = Die(); B.Rx = G.X; B.Rz = G.Z; B.Calm = 3.5; B.Due = .10 + .012 * D + Die.range(0, .22); B.Next = Near_ > .55 ? (Q < .5 ? Duck : Run) : Near_ > .25 ? (Q < .55 ? Duck : Q < .75 ? Run : Stand) : Stand; B.Hold = Die.range(.1, 1.4) * (.5 + Near_);
	}
	if (Rush > .3 && B.Calm <= 0 && B.Due < 0 && !bBusy && B.Flee <= 0) { B.Calm = Die.range(2.4, 4.5); B.Rx = Cx; B.Rz = Cz; if (Die() < Rush) { B.Due = Die.range(0, .14); B.Next = Hop; } else { B.Alert = Die.range(1.5, 3); if (B.State == Stand) { B.Act = Die() < .5 ? strach : nerwowo; B.ActT = B.Alert; } } }
	if (B.Due >= 0 && (B.Due -= Dt) < 0 && !bBusy)
	{
		const double To = std::atan2(B.Rx - B.X, B.Rz - B.Z); if (B.Next == Hop)
		{
			// skacze tyłem od jezdni; gdy za plecami jest ściana albo kosz, tylko się kuli
			const double In = std::atan2(-P.lx * Sg, -P.lz * Sg); B.Turn0 = In; double X = B.X, Z = B.Z; const float* E = Who.bHer ? FolkHop_k[UE_ARRAY_COUNT(FolkHop_k) - 1] : FolkHop_m[UE_ARRAY_COUNT(FolkHop_m) - 1]; X += std::sin(In) * E[0] - std::cos(In) * E[1]; Z += std::cos(In) * E[0] + std::sin(In) * E[1]; if (Taken(X, Z, .3)) { B.State = Stand; B.Act = strach; B.ActT = B.Alert = Die.range(1.5, 3); B.T = -B.Alert; } else { B.State = Hop; Play(B, odskok, .09, 3); Told[0]++; }
		}
		else if (B.Next == Duck) { B.State = Duck; B.Turn0 = B.Yaw + clampd(Turn(B.Yaw, To + PI), -.9, .9); Play(B, kuli, .14); Told[1]++; }
		else if (B.Next == Run) { B.State = Walk; B.Flee = Die.range(2.6, 5); const double Al = (B.X - B.Rx) * std::sin(P.h) + (B.Z - B.Rz) * std::cos(P.h); B.Bank = Al >= 0 ? 1 : -1; B.Wait = 0; B.Vy = 0; Told[2]++; }
		else { B.State = Stand; B.Alert = Die.range(4, 9); B.Act = bFree && Die() < .35 ? zdjecie : Die() < .5 ? nerwowo : strach; B.ActT = B.Alert; B.T = -B.Alert; }
	}
	double Want = B.Yaw, Sp = 0, Rot = 6; const double Ox = B.X, Oz = B.Z; B.Rate = 1;
	const auto Root = [&](const float (*Q)[2], int32 N, double Was_) { const auto At = [&](double F, int32 C) { const int32 I = FMath::Clamp(int32(F), 0, N - 1); return FMath::Lerp(double(Q[I][C]), double(Q[std::min(I + 1, N - 1)][C]), F - I); }; const double F = (At(B.Pa, 0) - At(Was_, 0)) * B.Size, R = (At(B.Pa, 1) - At(Was_, 1)) * B.Size; B.X += std::sin(B.Yaw) * F - std::cos(B.Yaw) * R; B.Z += std::cos(B.Yaw) * F + std::sin(B.Yaw) * R; };
	if (B.State == Hop)
	{
		const double W = B.Pa; Want = B.Turn0; Rot = 11; B.Rate = 1.25; Move(B, Dt); if (Who.bHer) Root(FolkHop_k, UE_ARRAY_COUNT(FolkHop_k), W); else Root(FolkHop_m, UE_ARRAY_COUNT(FolkHop_m), W); if (Done(B)) { Settle(); B.State = Stand; B.Alert = Die.range(1.8, 4); B.Act = bFree && B.Role == Watch && Die() < .45 ? (Die() < .5 ? kibicuje : klaszcze) : Die() < .5 ? nerwowo : rozglada; B.ActT = B.Alert; B.T = -B.Alert; }
	}
	else if (B.State == Duck)
	{
		const double W = B.Pa; Want = B.Turn0; Rot = 5; if (B.Pa > 42 && B.Pa < 50 && B.Hold > 0) { B.Hold -= Dt; B.Rate = .12; } Move(B, Dt); if (Who.bHer) Root(FolkDuck_k, UE_ARRAY_COUNT(FolkDuck_k), W); else Root(FolkDuck_m, UE_ARRAY_COUNT(FolkDuck_m), W); if (Done(B)) { Settle(); const double D = hyp(B.X - B.Rx, B.Z - B.Rz); if (D < 9 && Die() < .6) { B.Next = Run; B.Due = 0; B.State = Stand; B.Act = strach; } else { B.State = Stand; B.Alert = Die.range(4, 8); B.Act = bFree && Die() < .3 ? zdjecie : Die() < .6 ? strach : nerwowo; B.T = -B.Alert; } B.ActT = std::max(1., B.Alert); }
	}
	else if (B.State == Scare)
	{
		Sp = 5; Want = std::atan2(Uz * B.Vx, -Ux * B.Vx) + (B.Vx > 0 ? -.45 : .45); double X = B.X + std::sin(Want) * .9, Z = B.Z + std::cos(Want) * .9; if (Taken(X, Z, .3)) { Want = std::atan2(Ux, Uz); X = B.X + Ux * .9; Z = B.Z + Uz * .9; if (Taken(X, Z, .3)) Sp = 0; } B.R = Damp(B.R, Sp, 7, Dt); Rot = 10; if (Sp > 0) { B.X += std::sin(Want) * B.R * Dt; B.Z += std::cos(Want) * B.R * Dt; } Settle(); Play(B, B.R > .4 ? bieg : strach, .15);
	}
	else
	{
		const bool bRun = B.Flee > 0; if (B.State == Walk)
		{
			Sp = bRun ? 4.9 + .5 * B.Oy : B.Oy; if ((B.Wait -= Dt) < 0)
			{
				B.Wait = (bRun ? .10 : .22) + .1 * Die(); const double Dir = B.Bank; const auto Free = [&](double O) { if (O < .55) return false; for (const double A : {bRun ? 1.3 : .7, bRun ? 2.8 : 1.6}) { double X, Z; Spot_(B.S + Dir * A, A < 1.4 && A != 1.6 ? (O + B.Ox) / 2 : O, X, Z); if (Taken(X, Z, .34)) return false; for (const FBeast& E : All) if (&E != &B && E.Mesh >= Man0 && hyp(E.X - X, E.Z - Z) < .62) return false; } return true; };
				bool bGot = false; for (const double J : {0., .45, -.45, .9, -.9, 1.4, -1.4, 2., -2., 2.7, -2.7}) { const double O = clampd(J == 0 ? (bRun ? std::max(B.Home, 1.8) : B.Home) : B.Ox + J, .6, 5.2); if (!Free(O)) continue; B.Oz = O; bGot = true; break; } if (!bGot) { B.Vy += 1; if (B.Vy > 3) { B.Bank = bRun ? B.Bank : -B.Bank; B.Vy = 0; if (bRun) B.Flee = 0; } B.Wait = .5; B.Oz = B.Ox; } else B.Vy = 0;
				if (B.S < 30 || B.S > Path->Length() - 35 || World::InRange(Path->def.tunnels, B.S + Dir * 6, 56)) { B.Bank = B.S < 30 ? 1 : B.S > Path->Length() - 35 ? -1 : -B.Bank; B.Flee = 0; }
			}
			if (B.Vy > 0) Sp = 0; if (bComes && !bRun && B.Ox < 1.6 && Best < 45) Sp *= .6; double X, Z; Spot_(B.S + B.Bank * 1.1, B.Ox + clampd(B.Oz - B.Ox, -.55, .55), X, Z); Want = std::atan2(X - B.X, Z - B.Z); if (bRun) { Rot = 9; if (std::fabs(Turn(B.Yaw, Want)) > 1.2) Sp *= .25; }
			if (B.Flee <= 0 && B.Flee + Dt > 0) { B.State = Stand; B.Alert = Die.range(4, 9); B.Act = bFree && Die() < .35 ? zdjecie : nerwowo; B.ActT = B.Alert; B.T = -B.Alert; }
		}
		else
		{
			// stoi: zajęcie zmienia się co kilka sekund; kibice ożywiają się, gdy auta są blisko
			const double In = std::atan2(-P.lx * Sg, -P.lz * Sg); const bool bShow = B.Role == Watch && Best < 55 && Cv > 8; if ((B.ActT -= Dt) < 0 || (bShow && bFree && B.Alert <= 0 && B.ActT > 1.2 && (B.Act == stoi || B.Act == stoi2 || B.Act == rozglada))) { const double Q = Die(); B.ActT = Die.range(4, 9); B.Act = B.Role == Talk ? (B.Act == mowi ? slucha : Q < .7 ? mowi : slucha) : B.Role == Type ? (Q < .8 ? pisze : rozglada) : B.Role == Call ? (Q < .85 ? dzwoni : rozglada) : B.Role == Idle || B.Role == Stroll ? (Q < .5 ? czeka : Q < .75 ? rozglada : stoi) : bShow && bFree ? (Q < .34 ? kibicuje : Q < .62 ? klaszcze : Q < .85 ? zdjecie : stoi2) : Q < .4 ? stoi : Q < .7 ? stoi2 : Q < .85 ? czeka : rozglada; }
			if (B.Alert > 0) { Want = std::atan2(B.Rx - B.X, B.Rz - B.Z); if (std::fabs(Turn(B.Yaw, Want)) < .5) Want = B.Yaw; Rot = 3.5; } else if (B.Role == Watch) { Want = B.Turn0 = In + .3 * std::sin(B.S * 7.3); if (Best < 60 && Cv > 3) Want += clampd(Turn(Want, std::atan2(Cx - B.X, Cz - B.Z)), -.6, .6); Rot = 2.5; } else if (B.Role != Stroll) { Want = B.Turn0; Rot = 2.5; } if (B.T < 0 && B.T + Dt >= 0 && B.Role == Stroll) { B.State = Walk; B.Wait = 0; }
		}
		B.R = Damp(B.R, Sp, bRun ? 5 : 4, Dt); if (B.R < .04 && Sp == 0) B.R = 0; const double Go = B.State == Walk || B.R > 0 ? B.Bank * B.R * Dt * P.hw / std::max(4., P.hw) : 0, K = 1 - P.k * (Lim + B.Ox) * Sg; B.S += Go / clampd(K, .4, 2.5); if (B.State == Walk) { const double Dl = clampd(B.Oz - B.Ox, -.8 * Dt, .8 * Dt) * (bRun ? 2 : 1) * std::min(1., B.R); B.Ox += Dl; } double X, Z; Spot_(B.S, B.Ox, X, Z); B.X = X; B.Z = Z;
		if (B.R > 2.6) Play(B, bieg, .18, B.Ca == B.Gait ? B.Pa / Clips[B.Gait].N * Clips[bieg].N : -1); else if (B.R > .10) Play(B, B.Gait, .28, B.Ca == bieg ? B.Pa / Clips[bieg].N * Clips[B.Gait].N : -1); else Play(B, B.State == Walk ? (bRun ? strach : stoi) : B.Act, .38);
	}
	if (B.State != Hop && B.State != Duck) Move(B, Dt, std::min(hyp(B.X - Ox, B.Z - Oz), .4));
	B.Yaw += clampd(Turn(B.Yaw, Want) * std::min(1., Dt * Rot), -Rot * .7 * Dt, Rot * .7 * Dt);
	// głowa idzie za autem albo za miejscem zderzenia, ale nie dalej, niż pozwala szyja
	double Look = 0; const double Free_ = B.Ca == kuli || B.Ca == bieg ? 0 : B.Ca == zdjecie ? .3 : B.Ca == odskok ? .6 : 1; if (Free_ > 0 && (B.Alert > 0 || (Best < 55 && Cv > 5))) { const double A = Turn(B.Yaw, B.Alert > 0 && Best > 30 ? std::atan2(B.Rx - B.X, B.Rz - B.Z) : std::atan2(Cx - B.X, Cz - B.Z)); if (std::fabs(A) < 2.3) Look = clampd(A, -1.15, 1.15) * Free_; } B.Look += clampd((Look - B.Look) * std::min(1., 7 * Dt), -5 * Dt, 5 * Dt);
	const double G = Ground->GroundAt(B.X, B.Z); B.Y = Dt > 0 ? Damp(B.Y, G, 14, Dt) : G; B.Q = Face(B.Yaw, 0, 0); return true;
}
// ── RUCH NA WIADUKTACH ──
struct FAutoKind { const TCHAR* Name; double Half; FLinearColor Coat[3]; };
static const FAutoKind Autos[] = {{TEXT("taxi"), 2.34, {{.018f, .16f, .085f}, {.020f, .13f, .10f}, {.025f, .18f, .07f}}}, {TEXT("van"), 2.38, {{.58f, .58f, .56f}, {.44f, .45f, .46f}, {.07f, .075f, .085f}}}, {TEXT("sedan"), 2.34, {{.030f, .032f, .036f}, {.42f, .43f, .44f}, {.20f, .025f, .02f}}}, {TEXT("hatch"), 1.85, {{.36f, .022f, .018f}, {.50f, .50f, .49f}, {.05f, .10f, .20f}}}, {TEXT("kei"), 1.74, {{.50f, .50f, .47f}, {.10f, .24f, .42f}, {.12f, .20f, .13f}}}, {TEXT("van2"), 2.38, {{.44f, .45f, .46f}, {.50f, .49f, .44f}, {.16f, .22f, .30f}}}, {TEXT("taxi2"), 2.34, {{.020f, .13f, .10f}, {.025f, .17f, .07f}, {.02f, .14f, .09f}}}};
void FDriftTraffic::Setup(AActor& Owner, const FString& Folder, TConstArrayView<FTransform> Decks, uint32 Seed)
{
	if (!Decks.Num() || FParse::Param(FCommandLine::Get(), TEXT("DriftNoLife"))) return; At = Decks; const FTransform Off(FQuat::Identity, FVector(0, 0, -50000), FVector(.001));
	const auto Make = [&](const FString& N, int32 Num) -> UDriftFauna* { UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *(Folder + N + TEXT(".") + N), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) return nullptr; UDriftFauna* C = NewObject<UDriftFauna>(&Owner); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Owner.GetRootComponent()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bAffectDistanceFieldLighting = false; C->SetVisibleInRayTracing(FDriftQuality::PathTracing()); C->SetStaticMesh(M); C->NumCustomDataFloats = 3; C->PerInstanceSMData.SetNum(Num); C->PerInstanceSMCustomData.Init(1, Num * 3); for (auto& I : C->PerInstanceSMData) I.Transform = Off.ToMatrixWithScale(); C->SetHasPerInstancePrevTransforms(true); C->RegisterComponent(); Owner.AddInstanceComponent(C); return C; };
	const int32 Lanes = 2, PerLane = 5, Count = 2 * Lanes * PerLane; Rng R{double(Seed % 100000)}; TArray<int32> Src; for (const FAutoKind& K : Autos) { FKind Q; Q.Half = K.Half; Q.Body = Make(FString::Printf(TEXT("ul_%s_bldg"), K.Name), Count / 2); if (!Q.Body) continue; Q.Glass = Make(FString::Printf(TEXT("ul_%s_g_vglass"), K.Name), Count / 2); if (Q.Glass) Q.Glass->SetCastShadow(false); Src.Add(int32(&K - Autos)); Kinds.Add(Q); }
	if (!Kinds.Num()) return; Lamps = Make(TEXT("ul_swiatla_bldg"), Count); if (Lamps) Lamps->SetCastShadow(false);
	for (int32 N = 0; N < 2; N++) for (int32 L = 0; L < Lanes; L++) for (int32 I = 0; I < PerLane; I++) { FRide Q; Q.Near = N; Q.Lane = L ? 1 : -1; Q.Off = (I + R.range(-.24, .24)) * 2 * Long / PerLane + N * 13; Q.Kind = std::min(Kinds.Num() - 1, int32(R() * Kinds.Num())); while (Kinds[Q.Kind].Used >= Count / 2) Q.Kind = (Q.Kind + 1) % Kinds.Num(); Q.Slot = Kinds[Q.Kind].Used++; const FLinearColor C = Autos[Src[Q.Kind]].Coat[std::min(2, int32(R() * 3))]; const float D[3] = {C.R, C.G, C.B}; Kinds[Q.Kind].Body->SetCustomData(Q.Slot, MakeArrayView(D, 3), false); Rides.Add(Q); }
	UE_LOG(LogDrift, Display, TEXT("Ruch na wiaduktach: %d wiaduktów, %d rodzajów aut, %d aut w ruchu"), At.Num(), Kinds.Num(), Rides.Num());
}
void FDriftTraffic::RenderMode(bool bPt)
{
	for (const FKind& Kind : Kinds)
	{
		if (Kind.Body) Kind.Body->SetVisibleInRayTracing(bPt);
		if (Kind.Glass) Kind.Glass->SetVisibleInRayTracing(bPt);
	}
	if (Lamps) Lamps->SetVisibleInRayTracing(bPt);
}
void FDriftTraffic::Step(double Time, const FVector& Eye)
{
	if (!Rides.Num()) return; int32 A = -1, B = -1; double Da = 5.2e4, Db = 5.2e4; for (int32 I = 0; I < At.Num(); I++) { const double D = FVector::Dist2D(At[I].GetLocation(), Eye); if (D < Da) { B = A; Db = Da; A = I; Da = D; } else if (D < Db) { B = I; Db = D; } }
	// wiadukt zachowuje swoje auta, dopóki jest jednym z dwóch najbliższych
	if (Now[0] != A && Now[0] != B) Now[0] = Now[1] == A ? B : A; if (Now[1] != A && Now[1] != B || Now[1] == Now[0]) Now[1] = Now[0] == A ? B : A;
	for (int32 I = 0; I < Rides.Num(); I++)
	{
		FRide& Q = Rides[I]; const int32 D = Now[Q.Near]; FKind& K = Kinds[Q.Kind]; if (D < 0) { if (Q.Deck >= 0) { const FTransform Off(FQuat::Identity, FVector(0, 0, -50000), FVector(.001)); K.Body->Move(Q.Slot, Off, true); if (K.Glass) K.Glass->Move(Q.Slot, Off, true); if (Lamps) Lamps->Move(I, Off, true); } Q.Deck = -1; continue; }
		const double V = Q.Lane > 0 ? 12.4 : 13.6, W = 2 * (Long - 2.6), X = std::fmod(Q.Off + V * Time + 1.1 * std::sin(Time * .17 + Q.Off), W) - W / 2; const bool bJump = Q.Deck != D || X < Q.X; Q.Deck = D; Q.X = X; const double Dir = -Q.Lane; /* lewostronny ruch */
		const FTransform T = FTransform(FQuat(FVector::UpVector, Dir > 0 ? -PI / 2 : PI / 2), FVector(Q.Lane * 235, -X * Dir * 100, 853)) * At[D]; K.Body->Move(Q.Slot, T, bJump); if (K.Glass) K.Glass->Move(Q.Slot, T, bJump); if (Lamps) { FTransform U = T; U.SetScale3D(FVector(K.Half, 1, 1)); Lamps->Move(I, U, bJump); }
	}
}
