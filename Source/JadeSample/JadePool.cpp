#include "JadePool.h"

namespace JadePool
{
namespace
{
	constexpr double G = 9.81, Slide = .20, Roll = .0115, Spin = 9., Corner = .090, SideGap = .067;
	struct FPocket { double X, Y, R; };
	const FPocket Pockets[6] = { { -HX - .022, -HY - .022, .062 }, { 0., -HY - .040, .058 }, { HX + .022, -HY - .022, .062 }, { -HX - .022, HY + .022, .062 }, { 0., HY + .040, .058 }, { HX + .022, HY + .022, .062 } };
	struct FRail { FVector2D A, B; };
	/** The cushions as lines, with the slanted ends beside the pockets. */
	const TArray<FRail>& Rails()
	{
		static const TArray<FRail> L = []
		{
			TArray<FRail> O;
			for (const double S : { -1., 1. }) for (const double E : { -1., 1. })
			{
				const FVector2D A(E * SideGap, S * HY), B(E * (HX - Corner), S * HY);
				O.Add({ A, B }); O.Add({ A, FVector2D(E * (SideGap - .012), S * (HY + .05)) }); O.Add({ B, FVector2D(E * (HX - Corner + .046), S * (HY + .05)) });
			}
			for (const double E : { -1., 1. })
			{
				const FVector2D A(E * HX, -HY + Corner), B(E * HX, HY - Corner);
				O.Add({ A, B }); O.Add({ A, FVector2D(E * (HX + .05), -HY + Corner - .046) }); O.Add({ B, FVector2D(E * (HX + .05), HY - Corner + .046) });
			}
			return O;
		}();
		return L;
	}
	/** Nothing of these balls lies in the way. Not: the ones that do not count. */
	bool Clear(const FBalls& L, double X0, double Y0, double X1, double Y1, int32 Not0, int32 Not1)
	{
		const double LX = X1 - X0, LY = Y1 - Y0, Q = FMath::Max(1e-9, LX * LX + LY * LY);
		for (int32 I = 0; I < 16; ++I)
		{
			const FBall& B = L.B[I];
			if (B.bIn || I == Not0 || I == Not1) continue;
			const double T = FMath::Clamp(((B.X - X0) * LX + (B.Y - Y0) * LY) / Q, 0., 1.);
			if (FMath::Sqrt(FMath::Square(B.X - X0 - LX * T) + FMath::Square(B.Y - Y0 - LY * T)) <= 2. * R - .001) return false;
		}
		return true;
	}
	double Hyp(double A, double B) { return FMath::Sqrt(A * A + B * B); }
}

FBalls Rack(int32 Seed)
{
	int64 S = int64(Seed) * 9301 + 49297;
	const auto Next = [&S] { S = (S * 1103515245 + 12345) % 2147483648LL; return double(S) / 2147483648.; };
	TArray<int32> Rest = { 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15 };
	for (int32 I = Rest.Num() - 1; I > 0; --I) Rest.Swap(I, FMath::Min(I, int32(Next() * (I + 1))));
	// the black ball in the middle, one of each kind in the back corners
	int32 Place[15] = {};
	Place[4] = 8;
	const auto Pull = [&Rest](bool bSolid) { const int32 I = Rest.IndexOfByPredicate([bSolid](int32 N) { return (N < 8) == bSolid; }), N = Rest[I]; Rest.RemoveAt(I); return N; };
	const bool bC = Next() < .5;
	Place[10] = Pull(bC); Place[14] = Pull(!bC);
	for (int32& P : Place) if (!P) P = Rest.Pop();
	FBalls O;
	O.B[0].X = Spot;
	const double D = R * 2. + .0004;
	int32 I = 0;
	for (int32 Row = 0; Row < 5; ++Row) for (int32 K = 0; K <= Row; ++K) { FBall& B = O.B[Place[I++]]; B.X = Long / 4. + Row * D * .8661; B.Y = (K - Row / 2.) * D; }
	return O;
}

void Strike(FBall& B, const FShot& S)
{
	const double V = .25 + (Fastest - .25) * FMath::Pow(FMath::Clamp(S.Power, 0., 1.), 1.45), C = FMath::Cos(S.Angle), N = FMath::Sin(S.Angle), H = S.High * .52, W = 2.5 * V / R;
	B.VX = V * C; B.VY = V * N; B.WX = -N * H * W; B.WY = C * H * W; B.WZ = -S.Side * .42 * W;
}

bool FTable::Go()
{
	bool bAny = false;
	Time += Step;
	for (FBall& B : All.B)
	{
		if (B.bIn) continue;
		const double V = Hyp(B.VX, B.VY), UX = B.VX - R * B.WY, UY = B.VY + R * B.WX, U = Hyp(UX, UY);
		if (V < .003 && U < .006 && FMath::Abs(B.WZ) < .3) { B.VX = B.VY = B.WX = B.WY = B.WZ = 0.; continue; }
		bAny = true;
		if (U > .008) { const double A = FMath::Min(Slide * G * Step, U / 3.5), X = UX / U, Y = UY / U; B.VX -= A * X; B.VY -= A * Y; B.WX -= 2.5 * A * Y / R; B.WY += 2.5 * A * X / R; }
		else { const double K = FMath::Max(0., 1. - Roll * G * Step / FMath::Max(V, 1e-6)); B.VX *= K; B.VY *= K; B.WX = -B.VY / R; B.WY = B.VX / R; }
		B.WZ -= FMath::Clamp(B.WZ, -Spin * Step, Spin * Step);
		B.X += B.VX * Step; B.Y += B.VY * Step;
	}
	if (!bAny) { bStill = true; return false; }
	for (int32 I = 0; I < 16; ++I)
	{
		FBall& P = All.B[I];
		if (P.bIn) continue;
		for (int32 J = I + 1; J < 16; ++J)
		{
			FBall& Q = All.B[J];
			const double DX = Q.X - P.X, DY = Q.Y - P.Y;
			if (Q.bIn || FMath::Abs(DX) > 2. * R || FMath::Abs(DY) > 2. * R) continue;
			const double D = Hyp(DX, DY);
			if (D < 2. * R && D >= 1e-9) Meet(P, Q, DX / D, DY / D, D, I, J);
		}
	}
	for (int32 I = 0; I < 16; ++I)
	{
		FBall& B = All.B[I];
		if (B.bIn || (FMath::Abs(B.X) < HX - R - .002 && FMath::Abs(B.Y) < HY - R - .002)) continue;
		for (const FPocket& K : Pockets) if (Hyp(B.X - K.X, B.Y - K.Y) < K.R || FMath::Abs(B.X) > HX + .055 || FMath::Abs(B.Y) > HY + .062)
		{
			B.bIn = true; Sunk.Add(I);
			if (!bQuiet) Noise.Add({ ENoise::Pocket, FMath::Clamp(Hyp(B.VX, B.VY) / 3., .25, 1.), K.X, K.Y });
			B.VX = B.VY = B.WX = B.WY = B.WZ = 0.;
			break;
		}
		if (!B.bIn) for (const FRail& L : Rails()) Bounce(B, L.A, L.B);
	}
	return true;
}

void FTable::Meet(FBall& P, FBall& Q, double X, double Y, double D, int32 I, int32 J)
{
	const double Gap = (2. * R - D) / 2.;
	P.X -= X * Gap; P.Y -= Y * Gap; Q.X += X * Gap; Q.Y += Y * Gap;
	const double VN = (P.VX - Q.VX) * X + (P.VY - Q.VY) * Y;
	if (VN <= 0.) return;
	// the balls rub a little: a turning ball pulls the other one along
	const double JN = VN * .97, TX = -Y, TY = X, Slip = (P.VX - Q.VX) * TX + (P.VY - Q.VY) * TY + R * (P.WZ + Q.WZ), JT = FMath::Clamp(Slip / 7., -.05 * JN, .05 * JN);
	P.VX -= JN * X + JT * TX; P.VY -= JN * Y + JT * TY; Q.VX += JN * X + JT * TX; Q.VY += JN * Y + JT * TY; P.WZ -= 2.5 * JT / R; Q.WZ -= 2.5 * JT / R;
	if (I == 0 && !First) First = J;
	if (VN > .03 && !bQuiet) Noise.Add({ ENoise::Click, FMath::Clamp(VN / 4., .05, 1.), P.X, P.Y });
}

void FTable::Bounce(FBall& B, const FVector2D& A, const FVector2D& C)
{
	const double LX = C.X - A.X, LY = C.Y - A.Y, T = FMath::Clamp(((B.X - A.X) * LX + (B.Y - A.Y) * LY) / (LX * LX + LY * LY), 0., 1.), DX = B.X - A.X - LX * T, DY = B.Y - A.Y - LY * T, D = Hyp(DX, DY);
	if (D >= R || D < 1e-9) return;
	const double X = DX / D, Y = DY / D;
	B.X += X * (R - D); B.Y += Y * (R - D);
	const double VN = B.VX * X + B.VY * Y;
	if (VN >= 0.) return;
	const double E = .86 - .05 * FMath::Min(3., -VN), JN = -(1. + E) * VN, TX = -Y, TY = X, Slip = B.VX * TX + B.VY * TY - R * B.WZ, JT = FMath::Clamp(-Slip * 2. / 7., -.16 * JN, .16 * JN);
	B.VX += JN * X + JT * TX; B.VY += JN * Y + JT * TY; B.WZ -= 2.5 * JT / R; B.WX = B.WX * .35 - B.VY / R * .65; B.WY = B.WY * .35 + B.VX / R * .65;
	if (First) bRail = true;
	if (VN < -.05 && !bQuiet) Noise.Add({ ENoise::Cushion, FMath::Clamp(-VN / 4., .05, 1.), B.X, B.Y });
}

FSight Sight(const FBalls& L, double Angle)
{
	const FBall& C = L.B[0];
	const double DX = FMath::Cos(Angle), DY = FMath::Sin(Angle);
	FSight S;
	for (int32 I = 1; I < 16; ++I)
	{
		const FBall& B = L.B[I];
		if (B.bIn) continue;
		const double PX = B.X - C.X, PY = B.Y - C.Y, M = PX * DX + PY * DY, Q = PX * PX + PY * PY - M * M;
		if (M <= 0. || Q >= 4. * R * R) continue;
		if (const double T = M - FMath::Sqrt(4. * R * R - Q); T < S.Far) { S.Far = T; S.Ball = I; }
	}
	const auto Wall = [&S](double P, double D, double E) { if (FMath::Abs(D) > 1e-6) { const double T = ((D > 0. ? E - R : -E + R) - P) / D; if (T > 0. && T < S.Far) { S.Far = T; S.Ball = 0; } } };
	Wall(C.X, DX, HX); Wall(C.Y, DY, HY);
	S.X = C.X + DX * S.Far; S.Y = C.Y + DY * S.Far;
	S.To = S.Ball ? FMath::Atan2(L.B[S.Ball].Y - S.Y, L.B[S.Ball].X - S.X) : 0.;
	return S;
}

bool Free(const FBalls& L, double X, double Y)
{
	if (FMath::Abs(X) >= HX - R || FMath::Abs(Y) >= HY - R) return false;
	for (int32 I = 1; I < 16; ++I) if (!L.B[I].bIn && Hyp(L.B[I].X - X, L.B[I].Y - Y) <= 2. * R + .001) return false;
	return true;
}

FVector2D NearestFree(const FBalls& L, double X, double Y)
{
	X = FMath::Clamp(X, -HX + R + .002, HX - R - .002); Y = FMath::Clamp(Y, -HY + R + .002, HY - R - .002);
	if (Free(L, X, Y)) return FVector2D(X, Y);
	for (double Q = .01; Q < 1.; Q += .01) for (int32 K = 0; K < 24; ++K) { const double A = K / 24. * 2. * PI, P = X + Q * FMath::Cos(A), O = Y + Q * FMath::Sin(A); if (Free(L, P, O)) return FVector2D(P, O); }
	return FVector2D(X, Y);
}

const TCHAR* Words(ENote N)
{
	switch (N)
	{
	case ENote::Scratch: return TEXT("Scratch");
	case ENote::Nothing: return TEXT("No ball was hit");
	case ENote::EightFirst: return TEXT("The eight was hit first");
	case ENote::Wrong: return TEXT("Wrong ball first");
	case ENote::NoCushion: return TEXT("No ball reached a cushion");
	case ENote::Solids: return TEXT("Solids");
	case ENote::Stripes: return TEXT("Stripes");
	case ENote::EightIn: return TEXT("The eight is in");
	case ENote::EightFoul: return TEXT("A foul on the eight");
	case ENote::EightEarly: return TEXT("The eight went in too early");
	default: return TEXT("");
	}
}

int32 Left(const FBalls& L, EKind Group)
{
	int32 N = 0;
	for (int32 I = 1; I < 16; ++I) N += I != 8 && !L.B[I].bIn && Kind(I) == Group;
	return N;
}

TArray<int32, TInlineAllocator<16>> Targets(const FState& S, const FBalls& L)
{
	TArray<int32, TInlineAllocator<16>> O;
	const EKind Own = S.Group[S.Turn];
	for (int32 I = 1; I < 16; ++I) if (!L.B[I].bIn && (Own != EKind::None ? Kind(I) == Own : I != 8)) O.Add(I);
	if (O.IsEmpty() && !L.B[8].bIn) O.Add(8);
	return O;
}

FState Judge(const FState& Was, const FBalls& Before, FTable& T)
{
	FBalls& L = T.All;
	FState S = Was;
	S.Note = ENote::None;
	const int32 Me = Was.Turn, You = 1 - Me;
	TArray<int32, TInlineAllocator<16>> Sunk;
	for (const int32 N : T.Sunk) if (N) Sunk.Add(N);
	const bool bWhite = T.Sunk.Contains(0), bBreak = Was.Phase == EPhase::Break;
	ENote Foul = ENote::None;
	if (bWhite) Foul = ENote::Scratch;
	else if (!T.First) Foul = ENote::Nothing;
	else if (!bBreak && !Targets(Was, Before).Contains(T.First)) Foul = T.First == 8 ? ENote::EightFirst : ENote::Wrong;
	else if (!T.bRail && Sunk.IsEmpty() && !bBreak) Foul = ENote::NoCushion;
	const auto Back = [&L](int32 N, double X) { L.B[N] = FBall(); const FVector2D P = NearestFree(L, X, 0.); L.B[N].X = P.X; L.B[N].Y = P.Y; };
	if (bWhite) Back(0, Spot);
	if (Sunk.Contains(8))
	{
		if (bBreak) { L.B[8].bIn = true; Back(8, Long / 4.); }
		else
		{
			const bool bFair = Foul == ENote::None && Was.Group[Me] != EKind::None && Left(Before, Was.Group[Me]) == 0;
			S.Phase = EPhase::Over; S.Winner = bFair ? Me : You;
			S.Note = bFair ? ENote::EightIn : Foul != ENote::None ? ENote::EightFoul : ENote::EightEarly;
			return S;
		}
	}
	Sunk.Remove(8);
	if (S.Group[0] == EKind::None && Sunk.Num() && Foul == ENote::None && !bBreak)
	{
		const EKind K = Kind(Sunk[0]);
		S.Group[Me] = K; S.Group[You] = K == EKind::Solid ? EKind::Stripe : EKind::Solid;
		S.Note = K == EKind::Solid ? ENote::Solids : ENote::Stripes;
	}
	const bool bAgain = Foul == ENote::None && (bBreak || S.Group[Me] == EKind::None ? Sunk.Num() > 0 : Sunk.ContainsByPredicate([&](int32 N) { return Kind(N) == S.Group[Me]; }));
	if (!bAgain) S.Turn = You;
	S.Phase = Foul != ENote::None ? EPhase::Place : EPhase::Aim;
	if (Foul != ENote::None) S.Note = Foul;
	return S;
}

// ---------------------------------------------------------------- a computer that plays
void FThink::Begin(const FState& S, const FBalls& B, double Shake)
{
	*this = FThink();
	Is = S; Lie = B; Off = Shake;
	const FBall& C = B.B[0];
	if (S.Phase == EPhase::Break) { Shot = { FMath::Atan2(-C.Y, Long / 4. - C.X) + Hand() * .6, .92 + FMath::FRand() * .08, 0., .1 }; bDone = true; return; }
	for (const int32 N : Targets(S, B)) for (const FPocket& K : Pockets)
	{
		const FBall& O = B.B[N];
		const double A = FMath::Atan2(K.Y - O.Y, K.X - O.X), GX = O.X - FMath::Cos(A) * 2. * R, GY = O.Y - FMath::Sin(A) * 2. * R, To = FMath::Atan2(GY - C.Y, GX - C.X), Cut = FMath::Abs(FMath::FindDeltaAngleRadians(To, A));
		if (Cut > 1.25 || !Clear(B, C.X, C.Y, GX, GY, 0, N) || !Clear(B, O.X, O.Y, K.X, K.Y, 0, N)) continue;
		const double D1 = Hyp(GX - C.X, GY - C.Y), D2 = Hyp(K.X - O.X, K.Y - O.Y);
		Ideas.Add({ { To, FMath::Clamp(.30 + .15 * (D1 * .5 + D2) / FMath::Cos(Cut), .3, .85), 0., 0. }, FMath::Cos(Cut) * 1.4 - D1 * .16 - D2 * .3 });
	}
	Ideas.Sort([](const FIdea& A, const FIdea& C1) { return A.Worth > C1.Worth; });
	if (Ideas.Num() > 5) Ideas.SetNum(5);
}

bool FThink::Go()
{
	if (bDone) return true;
	FTable T;
	T.All = Lie; T.bQuiet = true; T.Clear();
	if (At < Ideas.Num())
	{
		const FShot& Q = Ideas[At++].S;
		Strike(T.All.B[0], Q); T.Settle(16.);
		const FState N = Judge(Is, Lie, T);
		if (N.Phase != EPhase::Place && !(N.Phase == EPhase::Over && N.Winner != Is.Turn) && (N.Turn == Is.Turn || N.Phase == EPhase::Over)) { Shot = { Q.Angle + Hand(), Q.Power * (1. + Hand() * 3.), 0., 0. }; bDone = true; }
		return bDone;
	}
	// nothing to sink: at least hit something of its own
	const TArray<int32, TInlineAllocator<16>> May = Targets(Is, Lie);
	while (Round < 72)
	{
		const double A = Round++ / 72. * 2. * PI + FMath::FRand() * .05;
		if (!May.Contains(Sight(Lie, A).Ball)) continue;
		Strike(T.All.B[0], { A, .42, 0., 0. }); T.Settle(8.);
		const FState N = Judge(Is, Lie, T);
		const double W = (N.Phase == EPhase::Aim ? 1. : 0.) + (N.Phase == EPhase::Over ? (N.Winner == Is.Turn ? 3. : -5.) : 0.) + FMath::FRand() * .2;
		if (W > Best) { Best = W; BestAngle = A; }
		if (W > 1.) Round = 72;
		return false;
	}
	bDone = true;
	if (Best > -1e8) Shot = { BestAngle + Hand(), .42, 0., 0. };
	else { const FBall& O = Lie.B[May.Num() ? May[0] : 8]; Shot = { FMath::Atan2(O.Y - Lie.B[0].Y, O.X - Lie.B[0].X) + Hand(), .5, 0., 0. }; }
	return true;
}

FVector2D PutDown(const FState& S, const FBalls& L)
{
	FVector2D Best(Spot, 0.);
	double Worth = -9.;
	for (const int32 N : Targets(S, L)) for (const FPocket& K : Pockets)
	{
		const FBall& B = L.B[N];
		const double A = FMath::Atan2(K.Y - B.Y, K.X - B.X);
		for (const double D : { .18, .32, .5 })
		{
			const double X = B.X - FMath::Cos(A) * D, Y = B.Y - FMath::Sin(A) * D;
			if (!Free(L, X, Y) || !Clear(L, X, Y, B.X, B.Y, 0, N) || !Clear(L, B.X, B.Y, K.X, K.Y, 0, N)) continue;
			if (const double W = -Hyp(K.X - B.X, K.Y - B.Y) - FMath::Abs(D - .32) * .5; W > Worth) { Worth = W; Best = FVector2D(X, Y); }
		}
	}
	return Worth > -9. ? Best : NearestFree(L, Spot, 0.);
}
}
