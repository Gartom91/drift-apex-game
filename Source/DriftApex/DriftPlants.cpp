#include "DriftPlants.h"
#include "Components/InstancedStaticMeshComponent.h"
using namespace drift;
void FDriftPlants::Add(UInstancedStaticMeshComponent* C, int32 I, const FTransform& T, double H, double R, EKind Kind)
{
	const FVector P = T.GetLocation() / 100; const int32 N = All.Add({C, I, T, float(-P.Y), float(P.Z), float(P.X), float(H), float(R), Kind}); Grid.FindOrAdd(Cell(-P.Y, P.X)).Add(N);
}
void FDriftPlants::Write(int32 K, FState& S)
{
	static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("DriftPlants")); if (bTell) UE_LOG(LogTemp, Display, TEXT("Ugięcie %s nr %d, rodzaj %d, H %.1f: %.2f %.2f, płasko %.2f, drży %.2f, pod %d"), *All[K].C->GetStaticMesh()->GetName(), All[K].I, int32(All[K].Kind), All[K].H, S.B.X, S.B.Y, S.Sq, S.Sh, S.Under);
	const FPlant& P = All[K]; const float L = float(P.H * (P.Kind == Bush ? .32 : P.Kind == Young ? .5 : P.Kind == Dry ? .07 : 1)); const auto F = [](double V) { return float(V); };
	// układ gry: x w lewo, z do przodu; silnik: X = z, Y = -x
	const float D[] = {F(S.B.Y), F(-S.B.X), F(S.Sq), F(S.Sh), F(S.Was.Y), F(-S.Was.X), F(S.SqWas), L}; for (int32 J = 0; J < 8; J++) P.C->SetCustomDataValue(P.I, 3 + J, D[J], J == 7 && P.Kind == Tree);
	if (bRays) Lean(K, S.B, S.Sq);
	else if (P.Kind != Tree) { FTransform T = P.T; S.bFlip = !S.bFlip; if (S.bFlip) T.SetScale3D(T.GetScale3D() * 1.0002); P.C->UpdateInstanceTransform(P.I, T, false, true, false); } // drobna zmiana skali odświeża zapamiętany cień
	S.Was = S.B; S.SqWas = S.Sq;
}
void FDriftPlants::Lean(int32 K, const FVector2d& B, double Sq)
{
	const FPlant& P = All[K]; const double A = B.Size(); if (A + Sq < .01) { Poses.Remove(K); return; }
	Poses.Add(K, {P.X, P.Z, A < .001 ? FQuat::Identity : FQuat(FVector(B.X, B.Y, 0).GetSafeNormal(), A * (P.Kind == Dry ? 1 : .8)), FMath::Lerp(1., .22 / (.22 + P.H * FMath::Max(.15, FMath::Cos(A))), Sq)});
}
void FDriftPlants::RenderMode(bool bPathTracing)
{
	bRays = bPathTracing; Poses.Reset(); if (!bRays) return;
	// rośliny, które już leżą, same się nie zgłoszą: ich wychylenie stoi w liczbach zapisanych przy instancji (x = Y, -X układu gry)
	for (const int32 K : Bent) { const FPlant& P = All[K]; const int32 At = P.I * P.C->NumCustomDataFloats + 3; if (P.C->PerInstanceSMCustomData.IsValidIndex(At + 2)) Lean(K, FVector2d(-P.C->PerInstanceSMCustomData[At + 1], P.C->PerInstanceSMCustomData[At]), P.C->PerInstanceSMCustomData[At + 2]); }
}
void FDriftPlants::Shiver(double X, double Z, double K)
{
	const FIntPoint C = Cell(X, Z); int32 Best = -1; double D = 1.4; for (int32 I = -1; I <= 1; I++) for (int32 J = -1; J <= 1; J++) if (const TArray<int32>* L = Grid.Find(C + FIntPoint(I, J))) for (const int32 N : *L) if (const double Q = hyp(All[N].X - X, All[N].Z - Z); Q < D && All[N].Kind != Bush) { D = Q; Best = N; }
	if (Best >= 0) { FState& S = Live.FindOrAdd(Best); S.Sh = FMath::Max(S.Sh, K); Bent.Add(Best); }
}
void FDriftPlants::Step(double Dt, const TArray<Car*>& Cars)
{
	Brushes.Reset(); if (Dt <= 0) return; TMap<int32, TPair<FVector2d, bool>> Press;
	for (int32 Q = 0; Q < Cars.Num(); Q++)
	{
		Car& C = *Cars[Q]; const double Sn = std::sin(C.yaw), Cs = std::cos(C.yaw), F = C.spec->a + .95, B = C.spec->b + .92; const FIntPoint At = Cell(C.x, C.z);
		for (int32 I = -1; I <= 1; I++) for (int32 J = -1; J <= 1; J++) if (const TArray<int32>* L = Grid.Find(At + FIntPoint(I, J))) for (const int32 N : *L)
		{
			const FPlant& P = All[N]; if (P.Kind == Tree) continue; const double Dx = P.X - C.x, Dz = P.Z - C.z; if (Dx * Dx + Dz * Dz > 26 || std::fabs(P.Y - C.y) > 1.5) continue;
			const double Lx = Dx * Cs - Dz * Sn, Lz = Dx * Sn + Dz * Cs, Ox = std::fabs(Lx) - .9, Oz = Lz > 0 ? Lz - F : -Lz - B, Sep = Ox > 0 && Oz > 0 ? hyp(Ox, Oz) : FMath::Max(Ox, Oz); if (Sep > P.R) continue;
			// prędkość nadwozia w tym miejscu i kierunek na zewnątrz auta
			const double Vx = C.vx + C.r * Dz, Vz = C.vz - C.r * Dx, V = hyp(Vx, Vz); FVector2d Out = Ox > Oz ? FVector2d(Cs, -Sn) * (Lx < 0 ? -1 : 1) : FVector2d(Sn, Cs) * (Lz < 0 ? -1 : 1); const double Near = Vx * Out.X + Vz * Out.Y; FState* S = Live.Find(N);
			if (Sep > 0) { if (Near < .15 && !(S && S->Under == Q)) continue; if (Near < 0) continue; const double K = 1 - Sep / P.R; Press.Add(N, {Out * (.62 * K * K), false}); if (!S) S = &Live.Add(N); S->Sh = FMath::Max(S->Sh, FMath::Min(1., V * .05 * K)); if (V > 2.5 && S->bNew) { S->bNew = false; Brushes.Add({P.X, P.Y, P.Z, P.H, FMath::Min(1., V / 22), Q}); } continue; }
			// pęd jest już za zderzakiem: leży w kierunku jazdy i lekko na bok, przygnieciony podwoziem
			if (!S) S = &Live.Add(N); const bool bFirst = S->Under != Q; const double Go = V > .4 ? 1 : 0; FVector2d D = Go > 0 ? FVector2d(Vx, Vz) / V : S->B.Size() > .1 ? S->B.GetSafeNormal() : Out; D += FVector2d(Cs, -Sn) * (Lx / .9 * .55); D.Normalize(); const double In = -Sep, Th = FMath::Min(1.42, FMath::Max(.5, std::atan2(In, .26 + .05 * P.H))); const bool bSnap = P.Kind == Dry && S->Rest.Size() < 1;
			Press.Add(N, {D * Th, true}); S->Sh = FMath::Max(S->Sh, FMath::Min(1., .25 + V * .05)); if (bFirst) { S->Under = Q; S->bNew = false; if (V > 1) Brushes.Add({P.X, P.Y, P.Z, P.H, FMath::Min(1., .3 + V / 18), Q, bSnap}); if (P.Kind == Bush) { const double Keep = 1 - FMath::Min(.03, .012 * P.H); C.vx *= Keep; C.vz *= Keep; } if (P.Kind == Dry) S->Rest = D * 1.44; else S->Rest = D * (P.Kind == Bush ? .10 + .10 * FMath::Min(1., V / 15) : .28 + .30 * FMath::Min(1., V / 15)); }
		}
	}
	for (auto It = Live.CreateIterator(); It; ++It)
	{
		const FPlant& P = All[It.Key()]; FState& S = It.Value(); const TPair<FVector2d, bool>* T = Press.Find(It.Key()); S.Sh *= std::exp(-Dt * (T ? 1.2 : 2.1)); if (S.Sh < .01) S.Sh = 0;
		if (T) { const FVector2d Old = S.B; S.B += (T->Key - S.B) * (1 - std::exp(-Dt * (T->Value ? 42 : 18))); S.V = (S.B - Old) / Dt; if (const double V = S.V.Size(); V > 9) S.V *= 9 / V; S.Sq += ((T->Value ? 1 : 0) - S.Sq) * (1 - std::exp(-Dt * 34)); }
		else
		{
			S.Under = -1; S.Sq *= std::exp(-Dt * 7); if (S.Sq < .004) S.Sq = 0; const double W = 6.283 * (P.Kind == Bush ? 1.75 / std::sqrt(FMath::Max(.5f, P.H)) : 2.1 / std::sqrt(FMath::Max(1.f, P.H))), Z = P.Kind == Bush ? .30 : P.Kind == Dry ? .75 : .20; const int32 N = FMath::Max(1, FMath::CeilToInt32(Dt / .004)); const double H = Dt / N;
			for (int32 I = 0; I < N; I++) { S.V += (S.Rest - S.B) * (W * W * H) - S.V * (2 * Z * W * H); S.B += S.V * H; } if (const double A = S.B.Size(); A > 1.45) S.B *= 1.45 / A;
		}
		const bool bRest = !T && (S.B - S.Rest).Size() < .004 && S.V.Size() < .02 && S.Sh == 0 && S.Sq == 0; if (bRest) { S.B = S.Was = S.Rest; S.SqWas = 0; } Write(It.Key(), S); Bent.Add(It.Key()); if (bRest) It.RemoveCurrent();
	}
}
void FDriftPlants::Reset() { for (const int32 K : Bent) { FState S; Write(K, S); } Bent.Reset(); Poses.Reset(); Live.Reset(); Brushes.Reset(); }
