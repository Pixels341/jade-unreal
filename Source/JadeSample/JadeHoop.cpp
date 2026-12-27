#include "JadeHoop.h"

namespace JadeHoop
{
FToss Toss(double Side, double Power)
{
	const double V = Slow + (Fast - Slow) * Power, H = FMath::Cos(Arc) * V;
	FToss O;
	O.P = FVector(0., 1.62, .02); O.V = FVector(FMath::Sin(Side) * H, FMath::Sin(Arc) * V, FMath::Cos(Side) * H);
	return O;
}

double Perfect()
{
	static const double P = [] { const double D = RimZ - .02, U = RimY - 1.62, C = FMath::Cos(Arc), V = FMath::Sqrt(9.81 * D * D / (2. * C * C * (D * FMath::Tan(Arc) - U))); return (V - Slow) / (Fast - Slow); }();
	return P;
}

bool FRound::Throw(double Side, double Power)
{
	if (Ready < 1 || Left <= 0.) return false;
	--Ready; Air.Add(Toss(Side, Power));
	return true;
}

/** One moment of a ball in the air. True in the moment it goes through. */
bool FRound::Fly(FToss& B)
{
	if (B.bDone) return false;
	FVector& P = B.P; FVector& V = B.V;
	const double Was = P.Y;
	B.T += Step; V.Y -= 9.81 * Step; P += V * Step;
	const double DX = P.X, DZ = P.Z - RimZ, D = FMath::Max(1e-6, FMath::Sqrt(DX * DX + DZ * DZ));
	const FVector E(DX - DX / D * RimR, P.Y - RimY, DZ - DZ / D * RimR);
	const double Far = E.Size(), Thick = Ball + .009;
	if (Far < Thick && Far > 1e-6)
	{
		const FVector N = E / Far; const double VN = V | N;
		P += N * (Thick - Far);
		if (VN < 0.) { V -= N * (1.55 * VN); ++B.Touched; if (VN < -.4) Noise.Add({ ENoise::Rim, FMath::Clamp(-VN / 5., .1, 1.) }); }
	}
	if (P.Z > BoardZ - Ball && P.Y > 1.98 - Ball && P.Y < 2.68 + Ball && FMath::Abs(P.X) < .44 + Ball && V.Z > 0.) { P.Z = BoardZ - Ball; if (V.Z > .4) Noise.Add({ ENoise::Board, FMath::Clamp(V.Z / 4., .1, 1.) }); V.Z *= -.62; ++B.Touched; }
	if (P.Z > BoardZ + .1) { P.Z = BoardZ + .1; V.Z *= -.3; }
	if (FMath::Abs(P.X) > .50 - Ball && P.Z > .2) { P.X = (P.X > 0. ? 1. : -1.) * (.50 - Ball); V.X *= -.4; }
	bool bIn = false;
	if (!B.bIn && Was >= RimY - .03 && P.Y < RimY - .03 && D < RimR - .01 && V.Y < 0.) { B.bIn = bIn = true; V.X *= .25; V.Z *= .25; V.Y *= .7; Noise.Add({ ENoise::Swish, B.Touched ? .6 : 1. }); }
	if (P.Y < .98 + .12 * FMath::Clamp(P.Z / 2.5, 0., 1.) || B.T > 4.) B.bDone = true;
	return bIn;
}

void FRound::Go(double Dt, bool bCounts)
{
	if (Left > 0.) Left = FMath::Max(0., Left - Dt);
	for (Rest = FMath::Min(Rest + Dt, .1); Rest >= Step; Rest -= Step)
		for (FToss& B : Air) if (Fly(B) && bCounts) { ++Streak; Score += IsHot() ? 3 : 2; bMade = true; bClean = B.Touched == 0; }
	for (const FToss& B : Air) if (B.bDone) { Back.Add({ Home, B.P.X, B.P.Z }); Noise.Add({ ENoise::Bounce, .6 }); if (!B.bIn && bCounts) { if (Streak > 2) Noise.Add({ ENoise::Cold, .7 }); Streak = 0; } }
	Air.RemoveAll([](const FToss& B) { return B.bDone; });
	for (FHome& B : Back) B.T -= Dt;
	Ready += Back.RemoveAll([](const FHome& B) { return B.T <= 0.; });
}

FVector Slope(const FHome& B)
{
	const double K = 1. - FMath::Max(0., B.T) / Home, Q = B.Z + (.50 - B.Z) * K * K, H = .90 + Ball + .03 + .125 * FMath::Max(0., Q - .5) / 2.1;
	return FVector(B.X * (1. - K * .6), H + .16 * FMath::Abs(FMath::Sin(K * PI * 2.2)) * (1. - K) * (1. - K), Q);
}
}
