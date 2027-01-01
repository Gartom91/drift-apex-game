#include "DriftLife.h"
#include "DriftQuality.h"
#include "DriftTrackActor.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
using namespace drift;
static double Damp(double A, double B, double K, double Dt) { return B + (A - B) * std::exp(-K * Dt); }
static double Turn(double A, double B) { double D = std::fmod(B - A, 2 * PI); return D > PI ? D - 2 * PI : D < -PI ? D + 2 * PI : D; }
struct FBreed { const TCHAR* Mesh; int32 Pool; float Root, Wrist, Lift; bool bShadow; };
static const FBreed Breeds[] = {{TEXT("crow"), 34, 2.6f, 31.1f, 2.f, true}, {TEXT("crow_sit"), 30, 0, 1, 0, true}, {TEXT("finch"), 60, 1.25f, 9.f, .8f, true}, {TEXT("finch_sit"), 48, 0, 1, 0, true}, {TEXT("hawk"), 3, 3.3f, 41.1f, 1.2f, false}, {TEXT("butterfly"), 40, 0, 1, 0, false}, {TEXT("weed"), 14, 0, 0, 0, true}, {TEXT("deer"), 10, 0, 0, 0, true}, {TEXT("fox"), 4, 0, 0, 0, true}, {TEXT("czlek_plaszcz"), 14, 0, 0, 0, true}, {TEXT("czlek_trencz"), 14, 0, 0, 0, true}, {TEXT("czlek_kurtka"), 14, 0, 0, 0, true}, {TEXT("czlek_puchowka"), 14, 0, 0, 0, true}, {TEXT("czlek_garnitur"), 14, 0, 0, 0, true}, {TEXT("czlek_bluza"), 14, 0, 0, 0, true}, {TEXT("czlek_szalik"), 14, 0, 0, 0, true}, {TEXT("czlek_deszcz"), 14, 0, 0, 0, true}};
void FDriftLife::Setup(AActor& Owner, const drift::Track& P, World& W, const FDriftTheme& T, uint32 Seed, const FDriftPlants* Green)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("DriftNoLife"))) return; Path = &P; Ground = &W; Plants = Green; Id = T.Id; Salt = Seed; bSnow = T.Snow(); Die = Rng(Seed + 11); FParse::Value(FCommandLine::Get(), TEXT("DriftLife="), Dense);
	for (int32 K = 0; K < Meshes; K++)
	{
		const FBreed& B = Breeds[K]; if (K >= Man0 && Id != TEXT("neon")) continue; UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Drift/life/%s.%s"), B.Mesh, B.Mesh)); if (!M) continue; UDriftFauna* C = NewObject<UDriftFauna>(&Owner); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(Owner.GetRootComponent()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bAffectDistanceFieldLighting = false; C->SetVisibleInRayTracing(FDriftQuality::PathTracing()); C->bEvaluateWorldPositionOffsetInRayTracing = FDriftQuality::PathTracing(); /* skrzydła i nogi rusza materiał */ C->SetStaticMesh(M); C->SetCastShadow(B.bShadow); C->bUseGpuLodSelection = K >= Man0;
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
bool FDriftLife::Take(FBeast& B, int32 M) { Drop(B); FPool& P = Pools[M]; if (!P.C || !P.Free.Num()) return false; B.Mesh = M; B.Slot = P.Free.Pop(); B.Was[0] = float(B.Ph); B.Was[1] = float(B.Am); B.Was[2] = float(B.Hd); return true; }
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
	UDriftFauna* C = Pools[B.Mesh].C; const FBreed& K = Breeds[B.Mesh]; const float A[3] = {float(B.Ph), float(B.Am), float(B.Hd)}; const float D[12] = {B.Tint.R, B.Tint.G, B.Tint.B, A[0], A[1], A[2], B.Was[0], B.Was[1], B.Was[2], B.Mesh >= Deer && B.Mesh < Man0 ? float(B.bDoe) : K.Root, K.Wrist, K.Lift}; C->SetCustomData(B.Slot, MakeArrayView(D, 12), false); for (int32 I = 0; I < 3; I++) B.Was[I] = A[I];
	FTransform T(B.Q, DriftSpace::Pos(B.X, B.Y, B.Z), FVector(B.Size)); C->Move(B.Slot, T, B.Seen == 0); B.Seen = 1;
}
/** Obrót z kierunku biegu lub lotu: kąt w poziomie, pochylenie dziobu w górę i przechył w bok (radiany). */
static FQuat Face(double Yaw, double Pitch, double Bank) { const FVector F = DriftSpace::Dir(std::sin(Yaw) * std::cos(Pitch), std::sin(Pitch), std::cos(Yaw) * std::cos(Pitch)); return FQuat(F, Bank) * FRotationMatrix::MakeFromXZ(F, FVector::UpVector).ToQuat(); }
// ── ROZSTAWIENIE ── gatunki i ich liczba zależą od klimatu trasy
void FDriftLife::Populate(int32 Cell)
{
	Rng R(double(hash2(Cell, int32(Salt & 0xffff), 77) * 4e9)); const double S0 = Cell * 100; const auto Side = [&R] { return R() < .5 ? -1. : 1.; }; const auto Has = [&](double P) { return R() < P * Dense; }; const bool bForest = Id == TEXT("akiyama") || Id == TEXT("alpine") || Id == TEXT("frost") || Id == TEXT("mud"), bSunny = Id == TEXT("akiyama") || Id == TEXT("alpine") || Id == TEXT("mud"), bDry = Id == TEXT("canyon"), bCity = Id == TEXT("neon"), bStorm = Id == TEXT("storm");
	const auto Add = [this, Cell](FBeast& B, int32 Mesh) { B.Cell = Cell; if (!Take(B, Mesh)) return; B.Seen = 0; All.Add(B); };
	// stadko na poboczu albo na skraju jezdni
	const auto Ground_ = [&](int32 Kind, int32 N, double Out, double Sz, FLinearColor Tint, bool bPigeon)
	{
		const double S = S0 + R.range(8, 92), Sg = Side(); if (S < 0 || S > Path->Length() - 40) return; const double Hw = Path->At(S).hw, D = Sg * (R() < .3 && !bCity ? Hw - R.range(.2, 1.4) : Hw + R.range(.7, Out)); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; for (int32 I = 0; I < N; I++) { FBeast B; const double A = G.range(0, 6.28), Q = std::sqrt(G()) * (.5 + .32 * N); if (!Spot(S + std::cos(A) * Q, D + std::sin(A) * Q * .7, .15, .55, B.X, B.Y, B.Z)) continue; B.S = S; B.State = Sit; B.Yaw = G.range(0, 6.28); B.Size = Sz * G.range(.9, 1.1); B.T = G.range(0, 3); B.Wait = G.range(0, .4); B.Ph = G.range(0, 6.28); B.Side = Sg; B.bPigeon = bPigeon; B.Tint = Tint * float(G.range(.85, 1.15)); B.Q = Face(B.Yaw, 0, 0); Add(B, Kind); } });
	};
	const auto Small = [&] { static const FLinearColor Coat[] = {{1, 1, 1}, {.75f, .95f, 1.5f}, {1.35f, 1.15f, .5f}, {1.7f, .72f, .6f}}; return Coat[bSnow ? (R() < .5 ? 3 : 1) : std::min(3, int32(R() * 4))]; };
	if (!bCity && Has(bStorm ? .30 : bDry ? .28 : .62)) Ground_(FinchSit, 3 + int32(R() * 8), 4, 1.1, Small(), false); if (!bCity && Has(bStorm ? .30 : .40)) Ground_(CrowSit, 2 + int32(R() * 4), 6, 1, FLinearColor(1, 1, 1), false); if (bCity && Has(.75)) Ground_(FinchSit, 5 + int32(R() * 9), 2.4, 2.05, FLinearColor(1.05f, 1.9f, 3.9f), true);
	if (bCity) Crowd(Cell, R);
	// klucz lub stado nad lasem
	if (!bCity && Has(bStorm ? .12 : .30))
	{
		const bool bCrow = bDry || bSnow || R() < .5; const int32 N = bCrow ? 3 + int32(R() * 6) : 9 + int32(R() * 14); const double S = S0 + R.range(0, 100), Yaw = R.range(0, 6.28), Hg = R.range(13, 30), V = bCrow ? 8.5 : 11; const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { if (S > Path->Length() - 20 || World::InRange(Path->def.tunnels, S, 60)) return; Rng G{double(Seed)}; const Proj P = Path->At(S); for (int32 I = 0; I < N; I++) { FBeast B; const double E = G.range(.5, 1) * (bCrow ? 9 : 6); B.Ox = G.range(-1, 1) * E; B.Oy = G.range(-.35, .35) * E; B.Oz = G.range(-1, 1) * E; B.State = Pass; B.S = S; B.Yaw = Yaw; B.X = P.cx - std::sin(Yaw) * 35 + B.Ox; B.Y = P.cy + Hg + B.Oy; B.Z = P.cz - std::cos(Yaw) * 35 + B.Oz; B.R = V; B.Ph = G.range(0, 6.28); B.T = G.range(0, 9); B.Size = bCrow ? 1 : 1.15; Add(B, bCrow ? Crow : Finch); } });
	}
	if ((bDry || Id == TEXT("alpine")) && Has(.22)) { const double S = S0 + 50, D = Side() * R.range(14, 40), Hg = R.range(18, 34), Rr = R.range(13, 22), A = R.range(0, 6.28); Queue.Add([=, this] { if (S > Path->Length() - 20) return; FBeast B; const Proj P = Path->At(S); B.State = Circle; B.Ox = P.cx + P.lx * D; B.Oz = P.cz + P.lz * D; B.Oy = P.cy + Hg; B.R = Rr; B.T = A; B.X = B.Ox; B.Y = B.Oy; B.Z = B.Oz; B.S = S; Add(B, Hawk); }); }
	if (bSunny && Has(Id == TEXT("mud") ? .35 : .60))
	{
		const double S = S0 + R.range(0, 100), Sg = Side(); const int32 N = 3 + int32(R() * 6); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; static const FLinearColor Wing[] = {{.80f, .30f, .03f}, {.85f, .80f, .62f}, {.10f, .25f, .75f}, {.85f, .62f, .06f}}; const FLinearColor Col = Wing[std::min(3, int32(G() * 4))]; for (int32 I = 0; I < N; I++) { FBeast B; if (!Spot(std::max(35., S) + G.range(-5, 5), Sg * (Path->At(S).hw + G.range(1.2, 6)), .1, 1.2, B.Ox, B.Oy, B.Oz)) continue; B.State = Flit; B.X = B.Ox; B.Y = B.Oy + 1; B.Z = B.Oz; B.S = S; B.T = G.range(0, 60); B.R = G.range(1, 2.4); B.Size = G.range(1.0, 1.35); B.Tint = Col * float(G.range(.8, 1.2)); Add(B, Fly); } });
	}
	const auto Four = [&](int32 Kind, int32 N, double Lo, double Hi, double Sz, FLinearColor Tint)
	{
		const double S = S0 + R.range(10, 90), Sg = Side(), D = R.range(Lo, Hi); const uint32 Seed = uint32(R() * 4e9);
		Queue.Add([=, this] { Rng G{double(Seed)}; for (int32 I = 0, Got = 0; I < N * 4 && Got < N; I++) { FBeast B; const int32 E = I % 2 ? -1 : 1; if (!Spot(S + G.range(-7, 7), Sg * E * (D + G.range(-4, 4)), .9, .42, B.X, B.Y, B.Z)) continue; bool bBeside = false; for (const FBeast& O : All) bBeside |= O.Mesh >= Deer && hyp(O.X - B.X, O.Z - B.Z) < 2.4; if (bBeside) continue; Got++; B.S = S; B.State = Kind == Fox ? Walk : Graze; B.Hd = Kind == Fox ? .12 : 1; B.Yaw = G.range(0, 6.28); B.Size = Sz * G.range(.88, 1.06); B.T = G.range(2, 9); B.Side = Sg * E; B.bDoe = Got > 1 || G() < .4; B.Tint = Tint * float(G.range(.9, 1.1)); B.Ph = G.range(0, 6.28); B.Q = Face(B.Yaw, 0, 0); Add(B, Kind); } });
	};
	if (bForest && Has(.30)) Four(Deer, 1 + int32(R() * 3), 13, 26, 1, bSnow ? FLinearColor(.62f, .72f, .95f) : FLinearColor(1, 1, 1)); if ((bForest || bDry) && Has(.12)) Four(Fox, 1, 9, 18, bDry ? .52 : .42, bDry ? FLinearColor(.72f, 1.35f, 3.0f) : FLinearColor(1, 1, 1));
	if (bDry) for (int32 I = 0; I < 2; I++) if (Has(.65)) { const double S = S0 + R.range(0, 100), D = Side() * R.range(3, 24), Sz = R.range(.7, 1.35); Queue.Add([=, this] { FBeast B; const double Hw = Path->At(std::min(S, Path->Length() - 40.)).hw; if (!Spot(S, D + (D < 0 ? -Hw : Hw), .5, .8, B.X, B.Y, B.Z)) return; B.State = Roll; B.S = S; B.Size = Sz; B.R = .34 * Sz; B.Y += B.R; Add(B, Weed); }); }
}
// ── RUCH ──
void FDriftLife::Step(double Time, double S, const Breeze* Air, TConstArrayView<FCar> Cars, bool bSoil)
{
	Cues.Reset(); if (!Path) return; const bool bFirst = Last < 0; const double Dt = bFirst ? 0 : clampd(Time - Last, 0, .1), T0 = FPlatformTime::Seconds(); Last = Time; if (!bYard && Id == TEXT("neon")) Fence(); const int32 A = FMath::FloorToInt32((S - 70) / 100), B = FMath::FloorToInt32((S + 330) / 100);
	for (int32 K = std::max(0, A); K <= B; K++) if (!Cells.Contains(K)) { Cells.Add(K); Populate(K); } for (auto I = Cells.CreateIterator(); I; ++I) if (*I < A - 1 || *I > B + 1) I.RemoveCurrent();
	for (int32 N = bFirst ? 1000 : bSoil ? 1 : 0; N > 0 && Queue.Num(); N--) { const TFunction<void()> F = Queue[0]; Queue.RemoveAt(0); F(); }
	const double Px = Cars.Num() ? Cars[0].X : 0, Pz = Cars.Num() ? Cars[0].Z : 0;
	for (int32 I = All.Num() - 1; I >= 0; I--)
	{
		FBeast& Q = All[I]; if (Q.Mesh >= Man0) { if (!Person(Q, Dt, Cars) || hyp(Q.X - Px, Q.Z - Pz) > 330) { Drop(Q); All.RemoveAtSwap(I); } else Draw(Q); continue; } if (Q.State <= Flit) Bird(Q, Dt, Air, Cars); else if (Q.State == Roll) Tumble(Q, Dt, Air, Cars); else Beast(Q, Dt, Cars);
		const double D = hyp(Q.X - Px, Q.Z - Pz); if (Q.Slot < 0 || D > (Q.State == Pass || Q.State == Circle ? 460 : 390) || (Q.State == Leave && (D > 190 || Q.T > 22))) { Drop(Q); All.RemoveAtSwap(I); continue; } Draw(Q);
	}
	// śpiew w lesie: rzadko i z różnych stron
	if ((Song -= Dt) < 0) { Song = Die.range(1.4, 6); const bool bQuiet = Id == TEXT("storm") || Id == TEXT("neon"); if (!bQuiet && Dt > 0) { const double W = Die.range(0, 6.28), E = Die.range(12, 45); const bool bCaw = bSnow || Id == TEXT("canyon") ? Die() < .7 : Die() < .15; Cues.Add({bCaw ? Caw : Chirp, Px + std::cos(W) * E, Pz + std::sin(W) * E, .7}); } }
	if (!bFirst) Worst = std::max(Worst, (FPlatformTime::Seconds() - T0) * 1000);
}
void FDriftLife::Bird(FBeast& B, double Dt, const Breeze* Air, TConstArrayView<FCar> Cars)
{
	B.T += Dt; const bool bCrow = B.Mesh == Crow || B.Mesh == CrowSit; const double Hz = bCrow ? 4.3 : B.bPigeon ? 7 : 11.5;
	if (B.State == Sit)
	{
		// ucieka, zanim auto dojedzie: odległość rośnie z prędkością
		for (const FCar& C : Cars) { const double Dx = B.X - C.X, Dz = B.Z - C.Z, D = hyp(Dx, Dz), V = hyp(C.Vx, C.Vz), Near_ = V < 1.5 ? 3.2 : 13 + 1.05 * V + (V > 1 && Dx * C.Vx + Dz * C.Vz < 0 ? -.8 * V : 0); if (D > Near_ + 4 * B.Wait) continue; const int32 M = B.Mesh == CrowSit ? Crow : Finch; if (!Take(B, M)) { B.Slot = -1; return; }
			B.Seen = 0; B.State = Leave; B.T = 0; const Proj P = Path->Project(B.X, B.Z, B.S); B.Side = P.d < 0 ? -1 : 1; const double Away = std::atan2(P.lx * B.Side, P.lz * B.Side), Along = V > 2 ? std::atan2(C.Vx, C.Vz) : Away; B.Yaw = Away + Turn(Away, Along) * Die.range(.05, .45) + Die.range(-.3, .3); B.R = (bCrow ? 9.5 : B.bPigeon ? 13 : 11) * Die.range(.9, 1.1); B.Vx = std::sin(B.Yaw) * 2; B.Vz = std::cos(B.Yaw) * 2; B.Vy = 2.6; B.Am = 1; Cues.Add({Wings, B.X, B.Z, bCrow || B.bPigeon ? 1. : .5}); if (bCrow && Die() < .5) Cues.Add({Caw, B.X, B.Z, 1}); return; }
		if (B.T > 0) { const double Q = std::fmod(B.T, 5.3 + B.Wait * 4), Pk = Q < 1.5 ? .5 - .5 * std::cos(Q * 2 * PI / .5) : 0; if (Q + Dt >= 5.3 + B.Wait * 4) { B.Yaw += Die.range(-1.3, 1.3); if (Die() < .5) { double X = B.X + std::sin(B.Yaw) * .16 * B.Size, Z = B.Z + std::cos(B.Yaw) * .16 * B.Size; B.Y = Floor(X, Z, B.S); B.X = X; B.Z = Z; } } const double Up = bCrow || B.bPigeon ? .55 : .75; B.Q = Face(B.Yaw, -Up * Pk * (B.Wait > .12 ? 1 : 0), 0); }
		return;
	}
	if (B.State == Leave)
	{
		const double Sp = B.R * smooth(-.3, 1.6, B.T), Up = B.T < 2.2 ? (bCrow ? 3.4 : 4.6) : B.T < 6 ? 1.6 : .4 * std::sin(B.T); double Vx = std::sin(B.Yaw) * Sp, Vz = std::cos(B.Yaw) * Sp; if (Air) { Vx += Air->dx * Air->Speed(B.X, B.Z) * .18; Vz += Air->dz * Air->Speed(B.X, B.Z) * .18; } B.Yaw += std::sin(B.T * 1.3 + B.Wait * 20) * .5 * Dt; const double Ox = B.Vx, Oz = B.Vz; B.Vx = Damp(B.Vx, Vx, 3, Dt); B.Vz = Damp(B.Vz, Vz, 3, Dt); B.Vy = Damp(B.Vy, Up, 3, Dt);
		B.X += B.Vx * Dt; B.Y += B.Vy * Dt; B.Z += B.Vz * Dt; const double G = Ground->GroundAt(B.X, B.Z); if (B.Y < G + 1) { B.Y = G + 1; B.Vy = std::max(B.Vy, 2.5); } const double Glide = B.T > 3 && !bCrow && !B.bPigeon ? smooth(-.2, .2, std::sin(B.T * 7)) : 1; B.Am = Damp(B.Am, .18 + .82 * Glide, 14, Dt); B.Ph += 2 * PI * Hz * (B.T < 1.2 ? 1.25 : .9) * Dt; const double Y = std::atan2(B.Vx, B.Vz), W = Dt > 0 ? (B.Vx * Oz - B.Vz * Ox) / std::max(1., Sp * Sp) / Dt : 0; B.Bank = Damp(B.Bank, clampd(W * 1.4, -.9, .9), 5, Dt); B.Q = Face(Y, clampd(std::atan2(B.Vy, std::max(1.5, Sp)), -.5, .9), B.Bank); return;
	}
	if (B.State == Pass)
	{
		const double W = .55 * std::sin(B.T * .21 + B.S * .1) * .25; B.Yaw += W * Dt; double Vx = std::sin(B.Yaw) * B.R, Vz = std::cos(B.Yaw) * B.R; const double Bx = .9 * std::cos(B.T * 1.1 + B.Ox), Bz = .9 * std::sin(B.T * .9 + B.Oz); B.X += (Vx + Bx) * Dt; B.Z += (Vz + Bz) * Dt; B.Y += .55 * std::sin(B.T * .8 + B.Oy * 2) * Dt; const double G = Ground->GroundAt(B.X, B.Z) + 11; if (B.Y < G) B.Y = Damp(B.Y, G, 1.2, Dt);
		const double On = bCrow ? smooth(-.75, -.35, std::sin(B.T * .8 + B.Ox)) : smooth(-.25, .1, std::sin(B.T * 6 + B.Ox)); B.Am = Damp(B.Am, .08 + .80 * On, 9, Dt); B.Ph += 2 * PI * Hz * .82 * Dt; B.Q = Face(std::atan2(Vx + Bx, Vz + Bz), .06 * std::sin(B.T * .8 + B.Oy * 2), -W * 2.5 - Bx * .12); return;
	}
	if (B.State == Circle) { const double V = 8.5, W = V / B.R; B.T += W * Dt - Dt; B.X = B.Ox + std::sin(B.T) * B.R; B.Z = B.Oz + std::cos(B.T) * B.R; B.Y = B.Oy + 1.6 * std::sin(B.T * .7); B.Wait += Dt; B.Am = Damp(B.Am, std::fmod(B.Wait, 11.) < 1.6 ? .7 : 0, 3, Dt); B.Ph += 2 * PI * 2.6 * Dt; B.Q = Face(B.T + PI / 2, .03, -std::atan(V * V / B.R / 9.81) * .8); return; }
	// motyl krąży nad kwiatami, a podmuch i przejeżdżające auto go odrzucają
	for (const FCar& C : Cars) { const double Dx = B.X - C.X, Dz = B.Z - C.Z, D = hyp(Dx, Dz), V = hyp(C.Vx, C.Vz); if (D < 5 && V > 4) { const double K = (1 - D / 5) * std::min(V, 35.) * Dt; B.Vx += (Dx / std::max(.3, D) * 1.6 + C.Vx / V) * K; B.Vz += (Dz / std::max(.3, D) * 1.6 + C.Vz / V) * K; B.Vy += 1.3 * K; } }
	const double T = B.T, Hx = B.Ox + B.R * (std::sin(T * .43) + .55 * std::sin(T * 1.13 + 1)) + .22 * std::sin(T * 5.1), Hz_ = B.Oz + B.R * (std::cos(T * .37 + .5) + .55 * std::sin(T * .97)) + .22 * std::cos(T * 4.3), Hy = B.Oy + 1.0 + .45 * std::sin(T * .71) + .16 * std::sin(T * 3.7), Wd = Air ? Air->Speed(B.X, B.Z) * .11 : 0; const double Ox = B.X, Oz = B.Z; B.Vx = Damp(B.Vx, (Hx - B.X) * 1.6 + (Air ? Air->dx * Wd : 0), 3.5, Dt); B.Vz = Damp(B.Vz, (Hz_ - B.Z) * 1.6 + (Air ? Air->dz * Wd : 0), 3.5, Dt); B.Vy = Damp(B.Vy, (Hy - B.Y) * 1.8, 3.5, Dt); B.X += B.Vx * Dt; B.Y = std::max(B.Y + B.Vy * Dt, B.Oy + .15); B.Z += B.Vz * Dt;
	if (hyp(B.X - Ox, B.Z - Oz) > 1e-5) B.Yaw += Turn(B.Yaw, std::atan2(B.X - Ox, B.Z - Oz)) * std::min(1., Dt * 7); B.Am = .55 + .45 * smooth(-.6, 0, std::sin(T * 2.1 + B.R * 9)); B.Ph += 2 * PI * 8.5 * Dt; B.Q = Face(B.Yaw, .25, .15 * std::sin(T * 3));
}
void FDriftLife::Beast(FBeast& B, double Dt, TConstArrayView<FCar> Cars)
{
	const bool bFox = B.Mesh == Fox; B.T -= Dt; double Best = 1e9, Fx = 0, Fz = 1, Fv = 0; for (const FCar& C : Cars) if (const double D = hyp(B.X - C.X, B.Z - C.Z); D < Best) { Best = D; Fx = C.Vx; Fz = C.Vz; Fv = hyp(C.Vx, C.Vz); }
	const Proj P = Path->Project(B.X, B.Z, B.S); B.S = P.s; const double Sg = P.d < 0 ? -1 : 1, Away = std::atan2(P.lx * Sg, P.lz * Sg); double Want = B.Yaw, Sp = 0, Head = 0;
	if (B.State != Run && Best < 27 + .42 * Fv && Fv > 1.5) { B.State = Run; B.T = bFox ? 6 : 8; B.Ox = Fv > 3 ? Turn(Away, std::atan2(Fx, Fz)) * Die.range(.15, .5) : 0; B.Wait = 0; }
	if (B.State == Run)
	{
		// zawsze od drogi; po oddaleniu biegnie wzdłuż niej i zwalnia
		const double Far = smooth(38, 62, std::fabs(P.d)); Want = Away + clampd(B.Ox, -1.1, 1.1) * (1 - Far) + Far * (B.Ox < 0 ? -1.5 : 1.5); if (std::fabs(P.d) > 78) Want = Away + PI * .5; Sp = (bFox ? 8.5 : 10.5) * smooth(-.2, 1.5, B.T); if (B.T <= 0 && Best > 60) { B.State = Graze; B.T = Die.range(3, 6); B.Hd = 0; B.Bank = 1; } else B.T = std::max(B.T, .6);
		if ((B.Wait -= Dt) < 0) { B.Wait = .12; double Push = 0; Near.clear(); Ground->Wide(B.X, B.Z, 9, Near); const double Sx = std::sin(B.Yaw), Cz = std::cos(B.Yaw); for (const Solid* O : Near) { const double Dx = O->x - B.X, Dz = O->z - B.Z, F = Dx * Sx + Dz * Cz, L = Dx * Cz - Dz * Sx, Rr = (O->r > 0 ? O->r : std::max(O->hx, O->hz)) + .8; if (F > -.3 && F < 8 + Rr && std::fabs(L) < Rr) Push += (L > 0 ? -1 : 1) * (1.5 - std::fabs(L) / Rr) * (1.2 - std::min(1., F / 9)); } B.Oy = clampd(Push, -1.5, 1.5); } Want += B.Oy;
	}
	else
	{
		const bool bWary = Best < 75 && Fv > 1.5; if (B.State == Walk) { Sp = bFox ? 1.9 : .75; Head = bFox ? .12 : .45; Want = B.Oz; if (std::fabs(P.d) < P.hw + 7) Want = B.Oz = Away; if ((B.Wait -= Dt) < 0) { B.Wait = .5; Near.clear(); Ground->Wide(B.X + std::sin(B.Yaw) * 1.6, B.Z + std::cos(B.Yaw) * 1.6, .9, Near); if (Near.size()) B.Oz += 1.4; } } else Head = B.Bank > .5 ? 0 : 1;
		if (bWary && !bFox) { Head = 0; Sp = 0; B.Bank = 1; B.T = std::max(B.T, 1.5); } if (B.T <= 0) { const double Q = Die(); if (bFox) { B.State = Q < .3 ? Graze : Walk; B.Bank = 1; } else { B.State = Q < .3 ? Walk : Graze; B.Bank = Q > .72 ? 1 : 0; } B.T = B.State == Walk ? Die.range(2, 4) * (bFox ? 3 : 1) : B.Bank > .5 ? Die.range(1.5, 4) : Die.range(5, 12); B.Oz = B.Yaw + Die.range(-.9, .9); }
	}
	B.R = Damp(B.R, Sp, Sp > B.R ? 1.6 : 2.2, Dt); if (B.R < .05 && Sp == 0) B.R = 0; const double W = clampd(Turn(B.Yaw, Want) * 3.2, -2.6, 2.6) * clampd(B.R * .9, 0, 1); B.Yaw += W * Dt; const double Sx = std::sin(B.Yaw), Cz = std::cos(B.Yaw); B.X += Sx * B.R * Dt; B.Z += Cz * B.R * Dt;
	const double L = .42 * B.Size, Yf = Ground->GroundAt(B.X + Sx * L, B.Z + Cz * L), Yb = Ground->GroundAt(B.X - Sx * L, B.Z - Cz * L), G = std::min((Yf + Yb) / 2, Ground->GroundAt(B.X, B.Z) + .1); B.Y = Dt > 0 ? Damp(B.Y, G, 16, Dt) : G; const double Mm = bFox ? .42 : 1, Gait = clampd(B.R / (6 * std::sqrt(Mm)), 0, 1); B.Am = B.R <= 0 ? Damp(B.Am, 0, 6, Dt) : Damp(B.Am, B.R < 2.4 ? .35 : Gait, 6, Dt); B.Ph += 2 * PI * B.R / ((B.R < 2.4 ? 1.35 : 1.5 + 1.9 * Gait) * std::sqrt(Mm) * (bFox ? .8 : 1)) * Dt; B.Hd = Damp(B.Hd, Head, Head > B.Hd ? 1.6 : 6, Dt); B.Vx = Damp(B.Vx, std::atan2(Yf - Yb, 2 * L), 8, Dt); B.Q = Face(B.Yaw, clampd(B.Vx, -.6, .6), 0);
}
void FDriftLife::Tumble(FBeast& B, double Dt, const Breeze* Air, TConstArrayView<FCar> Cars)
{
	if (Dt <= 0) return; const double V = Air ? Air->Speed(B.X, B.Z) : 4, Wx = Air ? Air->dx : 1, Wz = Air ? Air->dz : 0, G = Floor(B.X, B.Z, B.S) + B.R * .92; const bool bDown = B.Y <= G + .02; const double K = (V > 5.5 ? .16 : .03) * V / 6; B.Vx += (Wx * V * .75 - B.Vx) * K * Dt * 4; B.Vz += (Wz * V * .75 - B.Vz) * K * Dt * 4; B.Vy -= 6.5 * Dt; if (bDown) { B.Vx *= std::exp(-.5 * Dt); B.Vz *= std::exp(-.5 * Dt); }
	const double Sp = hyp(B.Vx, B.Vz); B.X += B.Vx * Dt; B.Y += B.Vy * Dt; B.Z += B.Vz * Dt; double S = B.S; const double Y = Floor(B.X, B.Z, S) + B.R * .92; if (B.Y < Y) { if (Y - B.Y > .9) { B.X -= B.Vx * Dt; B.Z -= B.Vz * Dt; B.Vx *= -.3; B.Vz *= -.3; } else { B.Y = Y; B.Vy = Sp > 1.5 && Die() < .35 ? Die.range(.6, 1.9) * std::min(1.6, Sp / 4) : std::max(0., -B.Vy * .35); } }
	Near.clear(); Ground->Near(B.X, B.Z, Near); for (const Solid* O : Near) { const double Dx = B.X - O->x, Dz = B.Z - O->z, D = hyp(Dx, Dz), E = (O->r > 0 ? O->r : std::max(O->hx, O->hz)) + B.R * .8; if (D < E && D > .01) { const double Nx = Dx / D, Nz = Dz / D, Vn = B.Vx * Nx + B.Vz * Nz; B.X = O->x + Nx * E; B.Z = O->z + Nz * E; if (Vn < 0) { B.Vx -= 1.4 * Vn * Nx; B.Vz -= 1.4 * Vn * Nz; } B.Vx += -Nz * .8 * Dt * V; B.Vz += Nx * .8 * Dt * V; } }
	for (const FCar& C : Cars) { const double Cv = hyp(C.Vx, C.Vz); if (Cv < 1) continue; const double Ux = C.Vx / Cv, Uz = C.Vz / Cv, Dx = B.X - C.X, Dz = B.Z - C.Z, F = Dx * Ux + Dz * Uz, L = Dx * Uz - Dz * Ux; if (F > -2.2 && F < 2.4 + B.R && std::fabs(L) < 1.05 + B.R && B.Y - G < 1.3) { const double Q = Die.range(.9, 1.25); B.Vx = Ux * Cv * Q + Uz * L * 2.2; B.Vz = Uz * Cv * Q - Ux * L * 2.2; B.Vy = 1.5 + .11 * Cv * Die.range(.8, 1.4); B.X = C.X + Ux * (2.45 + B.R) + Uz * L; B.Z = C.Z + Uz * (2.45 + B.R) - Ux * L; } }
	if (Sp > .02) B.Q = (DriftSpace::Rot(B.Vz / Sp, 0, -B.Vx / Sp, Sp * Dt / B.R) * B.Q).GetNormalized();
}
FString FDriftLife::Tell() const { int32 N[Meshes] = {}; for (const FBeast& B : All) N[B.Mesh]++; FString S; for (int32 K = 0; K < Meshes; K++) if (N[K]) S += FString::Printf(TEXT("%s %d, "), Breeds[K].Mesh, N[K]); if (FParse::Param(FCommandLine::Get(), TEXT("DriftTellLife"))) for (const FBeast& B : All) if (B.State == Graze || B.State == Walk || B.State == Sit) { const Proj P = Path->Project(B.X, B.Z, B.S); S += FString::Printf(TEXT("[%s s %.0f d %.1f] "), Breeds[B.Mesh].Mesh, P.s, P.d); } return S; }
// ── PRZECHODNIE ── chodzą wzdłuż chodnika, omijają to, co na nim stoi, a część patrzy na wyścig. O: odległość od krawędzi chodnika w metrach
bool FDriftLife::Taken(double X, double Z, double R) const
{
	const auto In = [&](double Ox, double Oz, double C, double S, double Hx, double Hz) { const double Dx = X - Ox, Dz = Z - Oz; return std::fabs(C * Dx - S * Dz) < Hx + R && std::fabs(S * Dx + C * Dz) < Hz + R; };
	Near.clear(); Ground->Wide(X, Z, R + 1, Near); for (const Solid* O : Near) if (O->r > 0 ? hyp(O->x - X, O->z - Z) < O->r + R : In(O->x, O->z, O->c, O->s, O->hx, O->hz)) return true;
	if (const TArray<int32>* L = Yard.Find(FIntPoint(FMath::FloorToInt32(X / 8), FMath::FloorToInt32(Z / 8)))) for (int32 I : *L) { const FBlock& B = Things[I]; if (In(B.X, B.Z, B.C, B.S, B.Hx, B.Hz)) return true; } return false;
}
void FDriftLife::Crowd(int32 Cell, Rng& R)
{
	static const FLinearColor Coats[8][4] = {{{.030f, .033f, .042f}, {.055f, .045f, .038f}, {.10f, .10f, .105f}, {.022f, .030f, .055f}}, {{.40f, .29f, .17f}, {.30f, .22f, .15f}, {.12f, .12f, .125f}, {.34f, .30f, .24f}}, {{.075f, .13f, .085f}, {.055f, .065f, .10f}, {.24f, .05f, .035f}, {.03f, .03f, .034f}}, {{.46f, .42f, .38f}, {.05f, .05f, .06f}, {.30f, .06f, .09f}, {.12f, .17f, .25f}}, {{.035f, .038f, .048f}, {.075f, .08f, .09f}, {.028f, .034f, .055f}, {.05f, .045f, .042f}}, {{.19f, .20f, .21f}, {.035f, .036f, .04f}, {.10f, .13f, .20f}, {.33f, .31f, .27f}}, {{.075f, .065f, .10f}, {.28f, .20f, .13f}, {.11f, .035f, .04f}, {.05f, .075f, .07f}}, {{.60f, .40f, .035f}, {.45f, .47f, .50f}, {.07f, .16f, .30f}, {.52f, .12f, .05f}}};
	const auto One = [&](bool bWatch, double S, double Sg, double O)
	{
		const uint32 Seed = uint32(R() * 4e9); Queue.Add([=, this] { Rng G{double(Seed)}; if (S < 25 || S > Path->Length() - 30 || World::InRange(Path->def.tunnels, S, 60)) return; FBeast B; B.S = S; B.Side = Sg; B.Oz = O; B.Oy = G.range(1.12, 1.55); B.Bank = G() < .5 ? -1 : 1; B.Ph = G.range(0, 6.28); B.State = bWatch ? Stand : Walk; B.T = G.range(0, 9);
			const int32 V = std::min(7, int32(G() * 8)); int32 M = -1; for (int32 I = 0; I < 8 && M < 0; I++) if (Pools[Man0 + (V + I * 3) % 8].Free.Num()) M = (V + I * 3) % 8; if (M < 0) return; const bool bHer = M == 1 || M == 3 || M == 6; B.Size = (bHer ? 1.01 : 1.075) * G.range(.965, 1.035); B.Tint = Coats[M][std::min(3, int32(G() * 4))] * float(G.range(.85, 1.15)); if (bWatch && M == 5) B.Hd = 0;
			// kto trafia na kosz albo latarnię, staje parę kroków dalej, a nie znika
			Proj P; bool bPut = false; double Oo = O; for (int32 I = 0; I < 14 && !bPut; I++)
			{
				const double Sq = I ? clampd(S + G.range(-1, 1) * (bWatch ? 3 : 2 + I), 26, Path->Length() - 31) : S; if (I) Oo = bWatch ? G.range(.62, 2.0) : G.range(.7, 4.2); P = Path->At(Sq); const double D = (P.hw + Path->Shoulder(Sq, int32(Sg)) + Oo) * Sg; B.X = P.cx + P.lx * D; B.Z = P.cz + P.lz * D; const Proj Q = Path->Project(B.X, B.Z, Sq); if (std::fabs(Q.d) < Q.hw + .5 || std::fabs(Ground->GroundAt(B.X, B.Z) - P.y) > .6 || Taken(B.X, B.Z, .38)) continue;
				bPut = true; B.S = Sq; for (const FBeast& E : All) if (E.Mesh >= Man0 && hyp(E.X - B.X, E.Z - B.Z) < .85) { bPut = false; break; }
			}
			if (!bPut) return; B.Oz = Oo;
			B.Y = Ground->GroundAt(B.X, B.Z); B.Yaw = bWatch ? std::atan2(-P.lx * Sg, -P.lz * Sg) + G.range(-.5, .5) : P.h + (B.Bank < 0 ? PI : 0); B.R = bWatch ? 0 : B.Oy; B.Am = bWatch ? 0 : 1; B.Ox = Oo; B.Cell = Cell; B.Q = Face(B.Yaw, 0, 0); if (!Take(B, Man0 + M)) return; B.Seen = 0; All.Add(B); });
	};
	const double S0 = Cell * 100; const int32 N = int32((9 + R() * 8) * Dense); for (int32 I = 0; I < N; I++) { const double S = S0 + R.range(0, 100), Sg = R() < .5 ? -1 : 1; One(false, S, Sg, R.range(.9, 3.0)); if (R() < .28) One(false, S + .1, Sg, R.range(.9, 3.0)); }
	for (int32 K = 0; K < 2; K++) if (R() < .8 * Dense) { const double S = S0 + R.range(5, 95), Sg = R() < .5 ? -1 : 1; for (int32 I = 2 + int32(R() * 4); I > 0; I--) One(true, S + R.range(-2.6, 2.6), Sg, R.range(.62, 1.7)); }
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
bool FDriftLife::Person(FBeast& B, double Dt, TConstArrayView<FCar> Cars)
{
	B.T += Dt; const Proj P = Path->At(B.S); const double Sg = B.Side, Lim = P.hw + Path->Shoulder(B.S, int32(Sg)); const auto Spot_ = [&](double S, double O, double& X, double& Z) { const Proj Q = Path->At(S); const double D = (Q.hw + Path->Shoulder(S, int32(Sg)) + O) * Sg; X = Q.cx + Q.lx * D; Z = Q.cz + Q.lz * D; };
	// najbliższe auto: kto stoi blisko barierki, cofa się przed pędzącym, a przed autem na chodniku ucieka
	double Best = 1e9, Cx = 0, Cz = 0, Cv = 0, Ux = 0, Uz = 1; for (const FCar& C : Cars) if (const double D = hyp(B.X - C.X, B.Z - C.Z); D < Best) { Best = D; Cx = C.X; Cz = C.Z; Cv = hyp(C.Vx, C.Vz); if (Cv > .5) { Ux = C.Vx / Cv; Uz = C.Vz / Cv; } }
	const double Fwd = (B.X - Cx) * Ux + (B.Z - Cz) * Uz, Lat = (B.X - Cx) * Uz - (B.Z - Cz) * Ux; const bool bComes = Cv > 4 && Fwd > -2 && Fwd < 14 + 1.1 * Cv; const Proj Cp = Best < 40 ? Path->Project(Cx, Cz, B.S) : P; const bool bLoose = Best < 22 && Cv > 1.5 && Cp.d * Sg > Lim - .4 && Fwd > -2.5;
	if (Best < 1.5 && Cv > 1) return false; if (bLoose && B.State != Scare) { B.State = Scare; B.Wait = 0; B.Vx = Lat >= 0 ? 1 : -1; } if (B.State == Scare && !bLoose && Best > 26) { B.State = Stand; B.T = -Die.range(2, 5); B.Oy = Die.range(1.3, 1.7); }
	double Want = B.Yaw, Sp = 0; const double Ox = B.X, Oz = B.Z;
	if (B.State == Scare)
	{
		Sp = 4.6; Want = std::atan2(Uz * B.Vx, -Ux * B.Vx) + (B.Vx > 0 ? -.45 : .45); double X = B.X + std::sin(Want) * .9, Z = B.Z + std::cos(Want) * .9; if (Taken(X, Z, .3)) { Want = std::atan2(Ux, Uz); X = B.X + Ux * .9; Z = B.Z + Uz * .9; if (Taken(X, Z, .3)) Sp = 0; } B.R = Damp(B.R, Sp, 7, Dt); B.Yaw += Turn(B.Yaw, Want) * std::min(1., Dt * 10); if (Sp > 0) { B.X += std::sin(Want) * B.R * Dt; B.Z += std::cos(Want) * B.R * Dt; } const Proj Q = Path->Project(B.X, B.Z, B.S); B.S = Q.s; B.Ox = B.Oz = std::max(.6, Q.d * Sg - Q.hw - Path->Shoulder(Q.s, int32(Sg)));
	}
	else
	{
		if (B.State == Walk)
		{
			Sp = B.Oy; if ((B.Wait -= Dt) < 0)
			{
				B.Wait = .22 + .1 * Die(); const double Dir = B.Bank; const auto Free = [&](double O) { if (O < .55) return false; for (const double A : {.7, 1.6}) { double X, Z; Spot_(B.S + Dir * A, A < 1 ? (O + B.Ox) / 2 : O, X, Z); if (Taken(X, Z, .34)) return false; for (const FBeast& E : All) if (&E != &B && E.Mesh >= Man0 && hyp(E.X - X, E.Z - Z) < .62) return false; } return true; };
				bool bGot = false; const double Home = B.Hd > 0 ? B.Hd : (B.Hd = B.Oz); for (const double J : {0., .45, -.45, .9, -.9, 1.4, -1.4, 2., -2., 2.7, -2.7}) { const double O = clampd((J == 0 ? Home : B.Ox + J), .6, 5.2); if (!Free(O)) continue; B.Oz = O; bGot = true; break; } if (!bGot) { B.Vy += 1; if (B.Vy > 3) { B.Bank = -B.Bank; B.Vy = 0; } B.Wait = .5; B.Oz = B.Ox; } else B.Vy = 0;
				if (B.S < 30 || B.S > Path->Length() - 35 || World::InRange(Path->def.tunnels, B.S + Dir * 6, 56)) { B.Bank = B.S < 30 ? 1 : B.S > Path->Length() - 35 ? -1 : -B.Bank; }
			}
			if (B.Vy > 0) Sp = 0; if (bComes && B.Ox < 1.6 && Best < 45) Sp *= .55; double X, Z; Spot_(B.S + B.Bank * 1.1, B.Ox + clampd(B.Oz - B.Ox, -.55, .55), X, Z); Want = std::atan2(X - B.X, Z - B.Z);
		}
		else { Want = std::atan2(-P.lx * Sg, -P.lz * Sg) + .3 * std::sin(B.S * 7.3); if (Best < 90 && Cv > 3) { const double A = std::atan2(Cx - B.X, Cz - B.Z), T = Turn(Want, A); Want += clampd(T, -.9, .9); } if (bComes && B.Ox < 1.0 && Best < 30) B.Oz = 1.25; if (B.T < 0 && B.T + Dt >= 0) B.State = Walk; }
		B.R = Damp(B.R, Sp, 4, Dt); if (B.R < .03) B.R = 0; const double Go = B.State == Walk ? B.Bank * B.R * Dt * P.hw / std::max(4., P.hw) : 0, K = 1 - P.k * (Lim + B.Ox) * Sg; B.S += Go / clampd(K, .4, 2.5); const double Dl = clampd(B.Oz - B.Ox, -.8 * Dt, .8 * Dt); B.Ox += Dl; double X, Z; Spot_(B.S, B.Ox, X, Z); B.X = X; B.Z = Z; B.Yaw += clampd(Turn(B.Yaw, Want) * std::min(1., Dt * 6), -4 * Dt, 4 * Dt);
	}
	const double Step_ = std::min(hyp(B.X - Ox, B.Z - Oz), .3), V = Dt > 0 ? Step_ / Dt : B.R; B.Am = Damp(B.Am, V < .12 ? 0 : V < 2.2 ? clampd(V / 1.15, .35, 1) : 1.7, 8, Dt); if (V < .12) B.Ph += 1.6 * Dt; else B.Ph += 2 * PI * Step_ / ((V < 2.2 ? 1.28 * clampd(.55 + .45 * V / 1.3, .7, 1.05) : 2.5) * B.Size);
	const double G = Ground->GroundAt(B.X, B.Z); B.Y = Dt > 0 ? Damp(B.Y, G, 14, Dt) : G; const float Look = B.State == Stand ? 0.f : float(clampd(Best < 60 && Cv > 4 ? Turn(B.Yaw, std::atan2(Cx - B.X, Cz - B.Z)) * .3 : 0, -.4, .4)); B.Hd = B.State == Walk ? B.Hd : 0; B.Q = Face(B.Yaw, 0, 0); (void)Look; return true;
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
