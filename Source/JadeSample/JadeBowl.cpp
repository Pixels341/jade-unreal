#include "JadeBowl.h"

namespace JadeBowl
{
namespace
{
	constexpr double EDGE = HALF + GUTTER, G = 9.81, MASS = 1.53, HEAVY = 6.4, IT = .0140, IA = .0021, FOOT = .0280, DEEP = .09, PIT = -.30, REACH = .245, RAIL = .462;
	/** The shape of a pin as balls along its middle: height over the middle, radius. */
	constexpr double Tall[6] = { .052 - COM, .114 - COM, .176 - COM, .222 - COM, .262 - COM, .345 - COM }, Wide[6] = { .0478, .0605, .0490, .0310, .0232, .0325 };
	double Hyp2(double X, double Y) { return FMath::Sqrt(X * X + Y * Y); }
	double Way(double X) { return X > 0. ? 1. : X < 0. ? -1. : 0.; }
	FVector Turned(const FVector4& Q, const FVector& V) { const FVector A(Q.X, Q.Y, Q.Z), T = 2. * FVector::CrossProduct(A, V); return V + T * Q.W + FVector::CrossProduct(A, T); }
	void Spin(FVector4& Q, const FVector& W)
	{
		const double A = W.X * Step / 2., B = W.Y * Step / 2., C = W.Z * Step / 2., X = Q.X, Y = Q.Y, Z = Q.Z, S = Q.W;
		Q.X += A * S + B * Z - C * Y; Q.Y += B * S + C * X - A * Z; Q.Z += C * S + A * Y - B * X; Q.W += -A * X - B * Y - C * Z;
		const double L = 1. / FMath::Sqrt(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W);
		Q.X *= L; Q.Y *= L; Q.Z *= L; Q.W *= L;
	}
	/** Height of the floor under a point: lane, gutter or pit. */
	double Ground(double X, double Z) { return Z > DECK ? PIT : FMath::Abs(X) > HALF ? -DEEP : 0.; }
}

const TArray<FVector2D>& Spots()
{
	static const TArray<FVector2D> L = [] { TArray<FVector2D> Out; for (int32 R = 0; R < 4; ++R) for (int32 K = 0; K <= R; ++K) Out.Add(FVector2D((R / 2. - K) * .3048, HEAD + R * .26396)); return Out; }();
	return L;
}

// ---------------------------------------------------------------- a pin
void FPin::See() { Up = Turned(Q, FVector(0., 1., 0.)); for (int32 I = 0; I < 6; ++I) Dots[I] = P + Up * Tall[I]; }

/** How much a push at arm R along N changes the speed there. */
double FPin::Give(const FVector& R, const FVector& N) const { const FVector C = FVector::CrossProduct(R, N); const double A = C | Up; return 1. / MASS + ((C | C) - A * A) / IT + A * A / IA; }

void FPin::Push(const FVector& R, const FVector& N, double J) { V += N * (J / MASS); const FVector C = FVector::CrossProduct(R, N) * J; W += C / IT + Up * ((C | Up) * (1. / IA - 1. / IT)); }

bool FPin::Standing() const { return !bGone && Up.Y > .93 && P.Y > COM - .03 && P.Y < COM + .06 && FMath::Abs(P.X) < HALF + .02 && P.Z < DECK + .03 && P.Z > HEAD - .4; }

// ---------------------------------------------------------------- the lane
void FLane::Set(int32 Mask)
{
	for (int32 I = 0; I < 10; ++I) { FPin New; New.P = FVector(Spots()[I].X, COM, Spots()[I].Y); New.bGone = !(Mask >> I & 1); New.See(); Pins[I] = New; }
	Ball = FBall(); Time = Hit = 0.; bDone = true; Noise.Reset();
}

void FLane::Roll(const FThrow& O)
{
	Ball = FBall(); Ball.bGone = false; Ball.bBumpers = O.bBumpers;
	Ball.P = FVector(FMath::Clamp(O.X, -HALF + .05, HALF - .05), BALL, .05);
	Ball.V = FVector(FMath::Sin(O.Angle) * O.Speed, 0., FMath::Cos(O.Angle) * O.Speed);
	Ball.W = FVector(O.Speed / BALL * .42, 0., -O.Spin * 24.);
	Time = Hit = Calm = 0.; bDone = false;
}

int32 FLane::Standing() const { int32 M = 0; for (int32 I = 0; I < 10; ++I) if (Pins[I].Standing()) M |= 1 << I; return M; }

bool FLane::Go()
{
	if (bDone) return false;
	Time += Step;
	if (!Ball.bGone) RollBall();
	for (FPin& P : Pins) if (!P.bGone && !P.bAsleep) { P.V.Y -= G * Step; P.See(); }
	if (!Ball.bGone && Ball.P.Z > HEAD - .4 && !Ball.Gutter) for (FPin& P : Pins) if (!P.bGone) BallPin(P);
	for (int32 I = 0; I < 10; ++I)
	{
		if (Pins[I].bGone) continue;
		for (int32 J = I + 1; J < 10; ++J) if (!Pins[J].bGone && !(Pins[I].bAsleep && Pins[J].bAsleep) && FVector::DistSquared(Pins[I].P, Pins[J].P) < 4. * REACH * REACH) PinPin(Pins[I], Pins[J]);
	}
	bool bBusy = false;
	for (FPin& P : Pins)
	{
		if (P.bGone || P.bAsleep) continue;
		Floor(P);
		if (const double L = P.W.Size(); L > 60.) P.W *= 60. / L;
		P.P += P.V * Step; P.W *= 1. - .25 * Step;
		Spin(P.Q, P.W); P.See();
		if (P.P.Y < PIT - .5 || P.P.Z > BACK + .5) P.bGone = true;
		const double S = P.V | P.V, R = P.W | P.W;
		if (S < .05 && R < 3. && (P.Up.Y > .995 || P.Up.Y < .5)) { const double K = 1. - 5. * Step; P.V *= K; P.W *= K; }
		if (S < .008 && R < .5) { P.Still += Step; if (P.Still > .30) { P.bAsleep = true; P.V = P.W = FVector::ZeroVector; } } else P.Still = 0.;
		if (Hit > 0. && Time > Hit + 1. && P.P.Z > DECK + .10 && P.P.Y < -.10) { P.bGone = true; continue; }
		// a pin that lies and hardly rolls any more changes nothing; one that stands has to be still
		if (!P.bAsleep && P.P.Z < BACK - .3 && !(P.Up.Y < .5 ? S < .30 : S < .010 && R < .5)) bBusy = true;
	}
	Calm = bBusy ? 0. : Calm + Step;
	if ((Ball.bGone && (Calm > .4 || (Hit > 0. && Time > Hit + 5.))) || Time > 24.) bDone = true;
	return !bDone;
}

void FLane::RollBall()
{
	FVector& P = Ball.P; FVector& V = Ball.V; FVector& W = Ball.W;
	if (!Ball.Gutter && P.Z < DECK)
	{
		const double UX = V.X + W.Z * BALL, UZ = V.Z - W.X * BALL, U = Hyp2(UX, UZ), Oil = P.Z < 11.5 ? .022 : P.Z < 13.5 ? .022 + (P.Z - 11.5) * .085 : .19;
		if (U > .02) { const double A = FMath::Min(Oil * G * Step, U / 3.5), X = UX / U, Z = UZ / U; V.X -= A * X; V.Z -= A * Z; W.Z -= 2.5 * A * X / BALL; W.X += 2.5 * A * Z / BALL; }
		else { const double K = 1. - .008 * G * Step / FMath::Max(.3, Hyp2(V.X, V.Z)); V.X *= K; V.Z *= K; W.X = V.Z / BALL; W.Z = -V.X / BALL; }
		if (Ball.bBumpers && FMath::Abs(P.X) > RAIL && P.Z < HEAD + .6)
		{
			const double S = Way(P.X);
			P.X = S * RAIL;
			if (V.X * S > 0.) { if (V.X * S > .05) Noise.Add({ ENoise::Bumper, FMath::Abs(V.X), P.X, P.Z }); V.X *= -.62; W.Z *= -.35; }
		}
		if (FMath::Abs(P.X) > HALF) { Ball.Gutter = P.X > 0. ? 1 : -1; Noise.Add({ ENoise::Gutter, Hyp2(V.X, V.Z), P.X, P.Z }); }
	}
	else if (Ball.Gutter && P.Z < DECK) { const double To = Ball.Gutter * (HALF + GUTTER / 2.); V.X += ((To - P.X) * 60. - V.X * 9.) * Step; V.Y += (-DEEP + BALL + .012 - P.Y) * 400. * Step - V.Y * 24. * Step; V.Z *= 1. - .10 * Step; W.X = V.Z / BALL; W.Z = -V.X / BALL; }
	else
	{
		// the floor of the pit runs down to the back
		V.Y -= G * Step; V.Z += 3.5 * Step;
		if (P.Y < PIT + BALL && V.Y < 0.) { P.Y = PIT + BALL; V.Y *= -.2; }
		if (P.Y < 0. && P.Z < DECK + BALL) { P.Z = DECK + BALL; V.Z = FMath::Max(0., V.Z); }
	}
	if (V.Z < .5 && P.Z < DECK) V.Z += .4 * Step;
	P += V * Step; Spin(Ball.Q, W);
	if (FMath::Abs(P.X) > EDGE - BALL * .6 && P.Z > HEAD - .6) { P.X = Way(P.X) * (EDGE - BALL * .6); V.X *= -.4; }
	if (P.Z > BACK - BALL) { Noise.Add({ ENoise::Pit, Hyp2(V.Y, V.Z), P.X, P.Z }); Ball.bGone = true; }
}

void FLane::BallPin(FPin& P)
{
	double Deep = 0.; int32 K = -1;
	for (int32 I = 0; I < 6; ++I) { const double R = Wide[I] + BALL, S = FVector::DistSquared(P.Dots[I], Ball.P); if (S < R * R && R - FMath::Sqrt(S) > Deep) { Deep = R - FMath::Sqrt(S); K = I; } }
	if (K < 0) return;
	const FVector D = P.Dots[K] - Ball.P; const double L = D.Size(); const FVector N = D / (L > 0. ? L : 1.), RA = P.Dots[K] - N * Wide[K] - P.P, RB = N * BALL;
	P.P += N * (Deep * .9);
	const FVector U = P.At(RA) - (Ball.V + FVector::CrossProduct(Ball.W, RB));
	const double VN = U | N;
	if (VN >= 0.) return;
	P.Wake();
	const double J = -(1. + .62) * VN / (P.Give(RA, N) + 1. / HEAVY);
	P.Push(RA, N, J); Ball.V -= N * (J / HEAVY);
	if (Ball.V.Y > .15) Ball.V.Y = .15;
	if (Ball.P.Y <= BALL + 1e-4 && Ball.P.Z < DECK) Ball.V.Y = 0.;
	Rub(P, RA, U, N, VN, J * .12);
	if (Hit <= 0.) Hit = Time;
	if (-VN > .3) Noise.Add({ ENoise::Ball, -VN, P.P.X, P.P.Z });
}

void FLane::PinPin(FPin& P, FPin& Q)
{
	double Deep = 0.; int32 K = -1, M = -1;
	for (int32 I = 0; I < 6; ++I) for (int32 J = 0; J < 6; ++J)
	{
		const double R = Wide[I] + Wide[J], Y = P.Dots[I].Y - Q.Dots[J].Y;
		if (Y > R || Y < -R) continue;
		if (const double S = FVector::DistSquared(P.Dots[I], Q.Dots[J]); S < R * R) if (const double Gap = R - FMath::Sqrt(S); Gap > Deep) { Deep = Gap; K = I; M = J; }
	}
	if (K < 0) return;
	const FVector D = P.Dots[K] - Q.Dots[M]; const double L = D.Size(); const FVector N = D / (L > 0. ? L : 1.), RA = P.Dots[K] - N * Wide[K] - P.P, RB = Q.Dots[M] + N * Wide[M] - Q.P;
	P.P += N * (Deep * .4); Q.P -= N * (Deep * .4);
	const FVector U = P.At(RA) - Q.At(RB);
	const double VN = U | N;
	if (VN >= -.002) return;
	if (VN < -.03) { P.Wake(); Q.Wake(); }
	const double J = -(1. + (VN < -.3 ? .5 : .1)) * VN / (P.Give(RA, N) + Q.Give(RB, N));
	P.Push(RA, N, J); Q.Push(RB, N, -J);
	Rub(P, RA, U, N, VN, J * .14, &Q, RB);
	if (VN < -.35) Noise.Add({ ENoise::Pin, -VN, P.P.X, P.P.Z });
}

/** Friction where two things touch, at most Most. */
void FLane::Rub(FPin& P, const FVector& R, const FVector& U, const FVector& N, double VN, double Most, FPin* Q, const FVector& RQ)
{
	FVector T = U - N * VN; const double S = T.Size();
	if (S < 1e-5) return;
	T /= S;
	const double J = FMath::Min(Most, S / (P.Give(R, T) + (Q ? Q->Give(RQ, T) : 1. / HEAVY)));
	P.Push(R, T, -J); if (Q) Q->Push(RQ, T, J);
}

/** Lane, gutters, the side walls and the cushion at the back. */
void FLane::Floor(FPin& P)
{
	const auto Touch = [&](double X, double Y, double Z, double Gap, const FVector& N, double Bounce, double Grip, ENoise What)
	{
		const FVector RA = FVector(X, Y, Z) - P.P; const double VN = P.At(RA) | N, Bias = FMath::Min(1.2, FMath::Max(0., Gap - .0012) * .16 / Step);
		if (VN >= Bias) return;
		if (VN < -.45 && Time - P.Rang > .014) { P.Rang = Time; Noise.Add({ What, -VN, P.P.X, P.P.Z }); }
		const double E = VN < -.5 ? Bounce : 0., J = (Bias - VN - E * VN) / P.Give(RA, N);
		if (J <= 0.) return;
		P.Push(RA, N, J);
		const FVector U = P.At(RA);
		Rub(P, RA, U, N, U | N, J * Grip);
	};
	static const TArray<FVector> Ring = [] { TArray<FVector> Out; for (int32 I = 0; I < 8; ++I) Out.Add(FVector(FMath::Cos(I * PI / 4.) * FOOT, -COM, FMath::Sin(I * PI / 4.) * FOOT)); return Out; }();
	const FVector High(0., 1., 0.);
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		const FVector C = P.P; const bool bLow = C.Y < .30;
		if (bLow && P.Up.Y > .4) for (const FVector& O : Ring) { const FVector X = C + Turned(P.Q, O); if (const double Gap = Ground(X.X, X.Z) - X.Y; Gap > -.0004) Touch(X.X, X.Y, X.Z, Gap, High, .25, .34, X.Z > DECK ? ENoise::Drop : ENoise::Deck); }
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector X = P.Dots[I]; const double Rad = Wide[I];
			if (bLow && !(P.Up.Y > .97 && I < 2)) if (const double Gap = Ground(X.X, X.Z) + Rad - X.Y; Gap > -.0004) Touch(X.X, X.Y - Rad, X.Z, Gap, High, .30, .38, X.Z > DECK ? ENoise::Drop : ENoise::Deck);
			if (const double Out = FMath::Abs(X.X) + Rad - EDGE; Out > 0. && X.Z > HEAD - 1.) Touch(X.X + Way(X.X) * Rad, X.Y, X.Z, Out, FVector(-Way(X.X), 0., 0.), .30, .2, ENoise::Side);
			if (X.Z + Rad > BACK) Touch(X.X, X.Y, X.Z + Rad, X.Z + Rad - BACK, FVector(0., 0., -1.), .08, .5, ENoise::Back);
		}
	}
}

// ---------------------------------------------------------------- the score sheet
int32 Count(int32 Mask) { int32 N = 0; for (int32 I = 0; I < 10; ++I) N += Mask >> I & 1; return N; }

FSheet Sheet(const TArray<int32>& Rolls)
{
	FSheet O;
	int32 I = 0, Sum = 0; bool bOpen = true;
	const auto Pin = [&Rolls](int32 K) { return Rolls.IsValidIndex(K) ? Rolls[K] : -1; };
	const auto Put = [](int32 N) { return N == 0 ? FString(TEXT("-")) : FString::FromInt(N); };
	O.Frame = 10;
	for (int32 F = 0; F < 10; ++F)
	{
		const int32 A = Pin(I), B = Pin(I + 1), C = Pin(I + 2);
		int32 Got = -1, Used = 0; FBox& X = O.Box[F];
		if (F < 9)
		{
			if (A == 10) { X.Marks = { FString(), FString(TEXT("X")) }; Used = 1; X.bFull = true; Got = B < 0 || C < 0 ? -1 : 10 + B + C; }
			else
			{
				if (A >= 0) { X.Marks.Add(Put(A)); Used = 1; }
				if (A >= 0 && B >= 0) { X.Marks.Add(A + B == 10 ? FString(TEXT("/")) : Put(B)); Used = 2; X.bFull = true; Got = A + B == 10 ? (C < 0 ? -1 : 10 + C) : A + B; }
			}
		}
		else
		{
			if (A >= 0) { X.Marks.Add(A == 10 ? FString(TEXT("X")) : Put(A)); Used = 1; }
			if (B >= 0) { X.Marks.Add(A != 10 && A + B == 10 ? FString(TEXT("/")) : B == 10 ? FString(TEXT("X")) : Put(B)); Used = 2; }
			if (C >= 0) { X.Marks.Add(C == 10 && (B == 10 || A + B == 10 || A != 10) ? FString(TEXT("X")) : A == 10 && B != 10 && B + C == 10 ? FString(TEXT("/")) : Put(C)); Used = 3; }
			X.bFull = Used == 3 || (Used == 2 && A + B < 10);
			Got = X.bFull ? A + B + FMath::Max(0, C) : -1;
		}
		if (Got < 0) bOpen = false;
		if (bOpen) { Sum += Got; X.Total = Sum; O.Total = Sum; }
		I += Used;
		if (!X.bFull) { O.Frame = F; break; }
	}
	O.bOver = O.Frame == 10;
	return O;
}

int32 Next(const TArray<int32>& Rolls, int32 Standing)
{
	const FSheet S = Sheet(Rolls);
	if (S.bOver) return AllPins;
	int32 M = 0; for (const FString& Q : S.Box[S.Frame].Marks) M += Q.IsEmpty() ? 0 : 1;
	return M == 0 || Standing == 0 ? AllPins : Standing;
}

FThrow Robot(int32 Standing, double Skill)
{
	const auto Off = [Skill] { return (FMath::FRand() + FMath::FRand() + FMath::FRand() - 1.5) * (1.9 - Skill); };
	FThrow O;
	if (Standing == AllPins) { O.X = -.25 + Off() * .08; O.Angle = -.0135 + Off() * .009; O.Speed = 7.8 + Off() * .4; O.Spin = .7 + Off() * .12; return O; }
	double X = 0., Z = 0., N = 0.;
	for (int32 I = 0; I < 10; ++I) if (Standing >> I & 1) { const double W = I < 3 ? 2. : 1.; X += Spots()[I].X * W; Z += Spots()[I].Y * W; N += W; }
	if (N > 0.) { X /= N; Z /= N; } else Z = HEAD;
	O.X = FMath::Clamp(-X * .7, -.4, .4); O.Angle = FMath::Atan2(X - O.X, Z) + Off() * .010; O.Speed = 7.8;
	return O;
}
}
