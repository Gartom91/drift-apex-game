#include "DriftBreeze.h"
void FDriftBreeze::Add(UDriftForest* C, int32 I, const FTransform& T, double H, bool bLow, bool bPtOnly)
{
	const FVector P = T.GetLocation(); FTree Q{C, I, T, float(-P.Y / 100), float(P.X / 100), float(H), float(2.64 * FMath::Pow(10 / FMath::Max(H, 2.), .7)), 0}; Q.bLow = bLow; Q.bPtOnly = bPtOnly; Q.P = float(FMath::Fmod(FMath::Abs(P.X * .137 + P.Y * .311), 6.283)); Grid.FindOrAdd(Cell(Q.X, Q.Z)).Add(All.Add(Q));
}
void FDriftBreeze::Step(const drift::Breeze& W, const FVector& Eye, const FVector& Look, TConstArrayView<FHit> Hits)
{
	const double Ex = -Eye.Y / 100, Ez = Eye.X / 100, Lx = -Look.Y, Lz = Look.X, Ln = FMath::Max(1e-3, FMath::Sqrt(Lx * Lx + Lz * Lz)), T = W.t; const FIntPoint O = Cell(Ex, Ez); const int32 R = 4; Moving = 0; TSet<int32> Now; Now.Reserve(Out.Num());
	const auto Put = [this](FTree& Q, const FQuat& Rot, double Tall) { FTransform V = Q.T; if (Tall < 1) V.SetScale3D(V.GetScale3D() * FVector(1 + .35 * (1 - Tall), 1 + .35 * (1 - Tall), Tall)); V.SetRotation((Rot * V.GetRotation()).GetNormalized()); Q.C->Move(Q.I, V, false); Q.bLive = true; };
	for (int32 A = -R; A <= R; A++) for (int32 B = -R; B <= R; B++) if (const TArray<int32>* L = Grid.Find(FIntPoint(O.X + A, O.Y + B))) for (int32 K : *L)
	{
		FTree& Q = All[K]; if (Q.bPtOnly && !bPathTracing) continue; const double Dx = Q.X - Ex, Dz = Q.Z - Ez, D = FMath::Sqrt(Dx * Dx + Dz * Dz), Far = Q.bLow ? 46 : 70 + 4.5 * Q.H; const FHit* Hit = nullptr; for (const FHit& V : Hits) if (FMath::Abs(V.X - Q.X) < .6 && FMath::Abs(V.Z - Q.Z) < .6) Hit = &V;
		if (!Hit && (D > Far || (D > 20 && (Dx * Lx + Dz * Lz) < .42 * D * Ln))) continue; // dalej wychylenie jest mniejsze niż piksel, a za plecami nikt go nie widzi
		const double V = W.Speed(Q.X, Q.Z), S = FMath::Min(1.8, FMath::Pow(V / 11, 1.35)) * (1 - FMath::SmoothStep(Far * .72, Far, D)) * (Q.bLow ? FMath::SmoothStep(6.5, 11., D) * 1.5 /* bliżej krzew ugina materiał (DaxTreeWind) */ : 1.), Am = FMath::DegreesToRadians(2.7) * S * FMath::Clamp(1.25 - Q.H * .02, .8, 1.2), F = Q.F, P = Q.P;
		const double Al = Am * (.42 + .42 * FMath::Sin(F * T + P) + .13 * FMath::Sin(2.37 * F * T + P * 1.7)), Ac = Am * .30 * FMath::Sin(.83 * F * T + P * 2.3), Gx = W.dx * Al - W.dz * Ac, Gz = W.dz * Al + W.dx * Ac; // osie gry x, z
		FQuat Rot = FQuat::FindBetweenVectors(FVector::UpVector, FVector(Gz, -Gx, 1)); if (Hit) Rot = Hit->Q * Rot; Put(Q, Rot, Hit ? Hit->Tall : 1); Now.Add(K); Moving++;
	}
	for (int32 K : Out) if (!Now.Contains(K)) { const FTree& Q = All[K]; if (Q.bPtOnly && !bPathTracing) { Q.C->Move(Q.I, Q.T, true); All[K].bLive = false; continue; } const double Dx = Q.X - Ex, Dz = Q.Z - Ez; if (Dx * Dx + Dz * Dz > FMath::Square(60 + 4.5 * Q.H)) { Q.C->Move(Q.I, Q.T, true); All[K].bLive = false; } else { if (Q.bLive) { Q.C->Rest(Q.I); All[K].bLive = false; } Now.Add(K); } }
	Out = MoveTemp(Now);
}
void FDriftBreeze::Reset() { for (int32 K : Out) { All[K].C->Move(All[K].I, All[K].T, true); All[K].bLive = false; } Out.Reset(); }
