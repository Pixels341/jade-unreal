#include "JadePuck.h"

namespace JadePuck
{
namespace { double Hyp(double A, double B) { return FMath::Sqrt(A * A + B * B); } double Way(double V) { return V < 0. ? -1. : V > 0. ? 1. : 0.; } }

FRink::FRink()
{
	M[0].X = -HX * .72; M[1].X = HX * .72;
	for (int32 I = 0; I < 2; ++I) Want[I] = FVector2D(M[I].X, 0.);
	Serve(0);
}
void FRink::Serve(int32 Side) { P = FThing(); P.X = (Side ? 1. : -1.) * .30; Owner = Side; bOut = false; Idle = 0.; }
void FRink::Aim(int32 Side, double X, double Y) { const double S = Side ? 1. : -1.; Want[Side] = FVector2D(S * FMath::Clamp(S * X, .14, HX - Mallet), FMath::Clamp(Y, -HY + Mallet, HY - Mallet)); }

int32 FRink::Go(double Dt, int32 Goals)
{
	Rest = FMath::Min(Rest + Dt, .1);
	int32 Hit = -1;
	while (Rest >= Step)
	{
		Rest -= Step;
		for (int32 I = 0; I < 2; ++I)
		{
			FThing& T = M[I];
			const double DX = Want[I].X - T.X, DY = Want[I].Y - T.Y, D = Hyp(DX, DY), Far = FMath::Min3(D, 7. * Step, D * .22 + .0002);
			const bool bGo = D > 1e-7;
			T.VX += ((bGo ? DX / D * Far / Step : 0.) - T.VX) * .5; T.VY += ((bGo ? DY / D * Far / Step : 0.) - T.VY) * .5;
			if (bGo) { T.X += DX / D * Far; T.Y += DY / D * Far; }
		}
		if (const int32 G = Slide(Goals); G >= 0) Hit = G;
	}
	return Hit;
}

int32 FRink::Slide(int32 Goals)
{
	if (bOut) return -1;
	const double K = 1. - .16 * Step;
	P.VX *= K; P.VY *= K; P.X += P.VX * Step; P.Y += P.VY * Step;
	for (const FThing& T : M)
	{
		const double DX = P.X - T.X, DY = P.Y - T.Y, D = Hyp(DX, DY), Q = Puck + Mallet;
		if (D >= Q) continue;
		const double X = D > 1e-6 ? DX / D : -Way(T.X), Y = D > 1e-6 ? DY / D : 0.;
		P.X = T.X + X * Q; P.Y = T.Y + Y * Q;
		const double VN = (P.VX - T.VX) * X + (P.VY - T.VY) * Y;
		if (VN < 0.) { P.VX -= 1.82 * VN * X; P.VY -= 1.82 * VN * Y; if (VN < -.12) Noise.Add({ true, FMath::Clamp(-VN / 5., .08, 1.), P.X, P.Y }); }
	}
	const double Y = HY - Puck, X = HX - Puck;
	if (FMath::Abs(P.Y) > Y)
	{
		P.Y = Way(P.Y) * Y;
		if (P.VY * P.Y > 0.) { if (FMath::Abs(P.VY) > .15) Noise.Add({ false, FMath::Clamp(FMath::Abs(P.VY) / 5., .06, 1.), P.X, P.Y }); P.VY *= -.90; P.VX *= .985; }
	}
	if (FMath::Abs(P.X) > X)
	{
		const int32 Side = P.X > 0. ? 1 : 0;
		if (FMath::Abs(P.Y) < Goal - Puck * .35 || FMath::Abs(P.X) > HX)
		{
			P.Y = FMath::Clamp(P.Y, -Goal + Puck, Goal - Puck);
			if (FMath::Abs(P.X) > HX + Puck)
			{
				if (Goals & (1 << Side)) { bOut = true; P.VX = P.VY = 0.; return Side; }
				P.X = Way(P.X) * (HX + Puck + .001); P.VX = P.VY = 0.;
			}
		}
		else { P.X = Way(P.X) * X; if (P.VX * P.X > 0.) { if (FMath::Abs(P.VX) > .15) Noise.Add({ false, FMath::Clamp(FMath::Abs(P.VX) / 5., .06, 1.), P.X, P.Y }); P.VX *= -.90; } }
	}
	// squeezed between a mallet and the wall it slips out sideways
	for (const FThing& T : M) if (Hyp(P.X - T.X, P.Y - T.Y) < Puck + Mallet - .004)
	{
		P.VX += (FMath::Abs(P.Y) > Y - .01 ? -Way(T.X) : 0.) * 2.; P.VY += (FMath::Abs(P.X) > X - .01 ? -Way(P.Y == 0. ? 1. : P.Y) : 0.) * 2.;
	}
	const double V = Hyp(P.VX, P.VY);
	if (V > Top) { P.VX *= Top / V; P.VY *= Top / V; }
	Idle = V < .02 && Hyp(P.X - M[0].X, P.Y - M[0].Y) > .4 && Hyp(P.X - M[1].X, P.Y - M[1].Y) > .4 ? Idle + Step : 0.;
	return -1;
}

void Play(FRink& R, int32 Side, double Dt, FMind& Mind, double Skill)
{
	const double S = Side ? 1. : -1., Home = HX * .80;
	const FThing& P = R.P, & M = R.M[Side];
	const double X = S * P.X, VX = S * P.VX;
	if ((Mind.T -= Dt) <= 0.) { Mind.T = .10 + (1. - Skill) * .16 * FMath::FRand(); Mind.Off = (FMath::FRand() - .5) * (.13 - .08 * Skill); Mind.Goal = (FMath::FRand() - .5) * .36; }
	double TX = Home, TY = FMath::Clamp(P.Y * .62, -Goal, Goal), Pace = 1.5 + 1.3 * Skill;
	if (X > .02 && VX > .35)                         // on its way here: into its path
	{
		const double L = HY - Puck;
		double Y = P.Y + P.VY * (Home - X) / VX;
		for (int32 I = 0; I < 4 && FMath::Abs(Y) > L; ++I) Y = Way(Y) * 2. * L - Y;
		TY = FMath::Clamp(Y + Mind.Off, -Goal - .08, Goal + .08); Pace = 2.2 + 1.6 * Skill;
	}
	else if (X > .05 && VX < .9 && X < HX - .03)     // slow in its own half: behind it, then hit
	{
		const double AX = -S * HX - P.X, AY = Mind.Goal - P.Y, D = Hyp(AX, AY), BX = P.X - AX / D * .13, BY = P.Y - AY / D * .13;
		if (S * M.X < X + .03 && Hyp(M.X - P.X, M.Y - P.Y) < .2) { TX = FMath::Min(Home, X + .2); TY = P.Y + (M.Y > P.Y ? .13 : -.13); }
		else if (Hyp(M.X - BX, M.Y - BY) < .05 || Mind.Hit > 0.) { Mind.Hit = (Mind.Hit > 0. ? Mind.Hit : .20) - Dt; TX = S * (P.X + AX / D * .07); TY = P.Y + AY / D * .07 + Mind.Off * .25; Pace = 2.6 + 2.2 * Skill; }
		else { TX = S * BX; TY = BY; Pace = 2.1 + 1.2 * Skill; }
	}
	else Mind.Hit = 0.;
	const FVector2D W = R.Want[Side];
	const double DX = S * TX - W.X, DY = TY - W.Y, D = Hyp(DX, DY), Far = FMath::Min(D, Pace * Dt);
	if (D > 1e-6) R.Aim(Side, W.X + DX / D * Far, W.Y + DY / D * Far);
}
}
