#include "JadeBoard.h"

namespace
{
	constexpr double G9 = 9.4;
	constexpr double PushOn = 5.4, Sprint = 7.6, Cap = 6.6, Most = 9.2, Stop = 5.5, PopUp = 3.1, Charged = 1.75, LeaveAt = 2.1, SpinAt = 6.0, StepUp = .14, TooHard = 9.6;
	double Sgn(double X) { return X > 0. ? 1. : X < 0. ? -1. : 0.; }
	double Or1(double X) { return X != 0. ? X : 1.; }
	double Near1(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
	double Follow1(double K, double Dt) { return 1. - FMath::Exp(-Dt * K); }
	/** Turned about an axis; to the left is above 0. */
	FVector Turn1(const FVector& V, const FVector& Axis, double By) { return FQuat(Axis, -By).RotateVector(V); }

	// the park, as it was drawn: A runs along it (south), B across (east)
	double Run(double H, double R) { return FMath::Sqrt(R * R - FMath::Square(R - H)); }
	/** A quarter of a pipe: T metres before its edge. Height and steepness. */
	FVector2D Bend(double T, double H = 1.7, double R = 2.)
	{
		const double W = Run(H, R), U = W - T;
		if (T <= 0.) return FVector2D(H, 0.);
		if (U <= 0.) return FVector2D::ZeroVector;
		const double K = FMath::Sqrt(R * R - U * U);
		return FVector2D(R - K, U / K);
	}
	/** Metres to the edge of the bowl, below 0 in it, and which way out is. */
	FVector Rim(double A, double B)
	{
		const double L0 = FMath::Max(1e-9, FMath::Sqrt(FMath::Square(A + 14.3) + FMath::Square(B + 3.3))), L1 = FMath::Max(1e-9, FMath::Sqrt(FMath::Square(A + 13.3) + FMath::Square(B - 5.))), D0 = L0 - 6.3, D1 = L1 - 5.2, K = 2.2;
		const double H = FMath::Clamp(.5 + .5 * (D1 - D0) / K, 0., 1.), D = D1 * (1. - H) + D0 * H - K * H * (1. - H);
		return FVector(D, (A + 13.3) / L1 * (1. - H) + (A + 14.3) / L0 * H, (B - 5.) / L1 * (1. - H) + (B + 3.3) / L0 * H);
	}
}

FVector JadePark::Shape(double A, double B)
{
	constexpr double StairsA = -5.5, StairsLong = 8 * .32, BoxA0 = 4., BoxA1 = 6.4, BoxA2 = 9.6, BoxA3 = 12., BoxHigh = .75;
	if (A <= -5.5) { const FVector E = Rim(A, B); if (E.X >= 0.) return FVector(Deck, 0., 0.); const FVector2D H = Bend(-E.X); return FVector(H.X, H.Y * E.Y, H.Y * E.Z); }
	if (A < -1.2 && B < -6.) { const double S = Deck / 4.3; return FVector(Deck - S * (A + 5.5), -S, 0.); }
	if (B >= -6. && B < -1.5 && A < StairsA + StairsLong) { const double S = Deck / StairsLong; return FVector(Deck - S * (A - StairsA), -S, 0.); }
	if (B >= -1.5 && A < -5.5 + Run(Deck, 2.)) { const FVector2D H = Bend(A + 5.5); return FVector(H.X, -H.Y, 0.); }
	if (B >= 10. && A > 16.5) { if (A >= 19.7) return FVector(Deck, 0., 0.); const double S = Deck / 3.2; return FVector(S * (A - 16.5), S, 0.); }
	if (A > 19.7 - Run(Deck, 2.)) { const FVector2D H = Bend(19.7 - A); return FVector(H.X, H.Y, 0.); }
	if (A > 0. && A < 15. && B > 11.3 - Run(1., 1.6)) { const FVector2D H = Bend(11.3 - B, 1., 1.6); return FVector(H.X, 0., H.Y); }
	if (A > BoxA0 && A < BoxA3 && B > -2.6 && B < 3.4) { const double S = BoxHigh / (BoxA1 - BoxA0); return A < BoxA1 ? FVector(S * (A - BoxA0), S, 0.) : A > BoxA2 ? FVector(BoxHigh - S * (A - BoxA2), -S, 0.) : FVector(BoxHigh, 0., 0.); }
	if (A > 3.6 && A < 9.2 && B > 7. && B < 7.7) return FVector(.42, 0., 0.);
	return FVector::ZeroVector;
}

const TArray<FJadeRide::FRail>& FJadeRide::Rails()
{
	static const TArray<FRail> All = []
	{
		TArray<FRail> L;
		const auto Put = [&L](const TCHAR* Name, double A0, double B0, double H0, double A1, double B1, double H1, bool bCoping = false)
		{
			const auto Spot = [](double A, double B, double H) { return FVector(JadePark::X + B, JadePark::Y + A, JadePark::Top + H); };
			FRail R{ Spot(A0, B0, H0), Spot(A1, B1, H1) };
			R.D = R.B - R.A; R.L = R.D.Size(); R.D /= R.L; R.bCoping = bCoping; R.Name = Name;
			L.Add(R);
		};
		constexpr double D = JadePark::Deck, Box = .75;
		Put(TEXT("flat rail"), 3., -7.6, .40, 9.4, -7.6, .40); Put(TEXT("handrail"), -5.9, -3.75, D + .52, -2.5, -3.75, .52); Put(TEXT("box rail"), 5.6, .4, Box + .38, 10.4, .4, Box + .38);
		Put(TEXT("box edge"), 6.4, -2.6, Box, 9.6, -2.6, Box); Put(TEXT("box edge"), 6.4, 3.4, Box, 9.6, 3.4, Box); Put(TEXT("ledge"), 3.6, 7., .42, 9.2, 7., .42); Put(TEXT("ledge"), 3.6, 7.7, .42, 9.2, 7.7, .42);
		Put(TEXT("coping"), -5.5, -1.5, D, -5.5, 12.5, D, true); Put(TEXT("coping"), 19.7, -12.5, D, 19.7, 10., D, true); Put(TEXT("coping"), 0., 11.3, 1., 15., 11.3, 1., true);
		return L;
	}();
	return All;
}

// ---------------------------------------------------------------- the board
void FJadeRide::Start(const FVector& Where, double Heading, double Fast, FAsk Ask)
{
	P = Where;
	const FGround G = Ask(P.X, P.Y, P.Z);
	P.Z = FMath::Max(P.Z, G.Z); N = G.N; F = FVector(FMath::Sin(Heading), FMath::Cos(Heading), 0.); Flat();
	S = Fast; V = F * S; Mode = P.Z > G.Z + .15 ? EMode::Air : EMode::Ground;
	Stance = Lead = 1.f; Kick = TurnV = Grab = Air = FlipT = Rode = Held = 0.f; Since = 9.f; Soft = G.Soft;
	Spun = Across = 0.; Top = From = P.Z; Flip = EJadeFlip::None; bKicking = bVert = false; Rail = Left = -1;
	News.Reset();
}

/** The heading laid onto the surface. */
void FJadeRide::Flat()
{
	F -= N * FVector::DotProduct(F, N);
	if (F.SizeSquared() < 1e-6) F = FVector(-N.Z, 0., N.X);
	F.Normalize();
}

/** Goes on riding the other way: what was the tail is now the nose. */
void FJadeRide::Switch() { F = -F; S = -S; Stance = -Stance; Lead = -Lead; }

void FJadeRide::Step(float Dt, const FIn& I, FAsk Ask)
{
	Since += Dt; Lead += FMath::Clamp(1.f - Lead, -Dt * 5.f, Dt * 5.f);
	if (Mode == EMode::Ground) Roll(Dt, I, Ask); else if (Mode == EMode::Grind) Slide(Dt, I); else if (Mode == EMode::Air) Fly(Dt, I, Ask);
}

void FJadeRide::Roll(float Dt, const FIn& I, FAsk Ask)
{
	const double V0 = FMath::Abs(S), Best = I.bFast ? Most : Cap, Rate = I.Turn * (V0 < .6 ? 2.4 : FMath::Clamp(3. - .13 * V0, 1.7, 3.)) * (bKicking ? .7 : 1.);
	const int32 K = FMath::Max(1, FMath::CeilToInt32(V0 * Dt / .035));
	const double H = Dt / K;
	TurnV += static_cast<float>((Rate - TurnV) * Follow1(10., Dt));
	// the foot pushes in strokes: off the board, along the ground, back up
	const bool bLevel = N.Z > .95;
	if ((I.bPush && bLevel && !I.bCrouch && V0 < Best) || Kick > 0.f)
	{
		const float Was = Kick;
		Kick += Dt / (I.bFast ? .74f : .92f); bKicking = true;
		if (Was < .2f && Kick >= .2f) Say(EWhat::Push);
		if (Kick >= 1.f) Kick = I.bPush && bLevel && V0 < Best * .97 && !I.bCrouch ? .001f : 0.f;
		if (Kick > .2f && Kick < .56f && S >= -.3) S += (I.bFast ? Sprint : PushOn) * FMath::Clamp((Best * (1. - .55 * FMath::Min(1.f, Soft)) - S) * .8, 0., 1.) * Dt;
	}
	else bKicking = false;
	for (int32 Q = 0; Q < K && Mode == EMode::Ground; ++Q)
	{
		F = Turn1(F, N, TurnV * H); Flat();
		S -= G9 * F.Z * H;
		if (I.bPush && F.Z * Sgn(S) < -.18) S += 1.5 * Sgn(S) * H;
		const double Drag = (.20 + .010 * S * S + (1.45 * Soft + 3.2 * FMath::Max(0., Soft - 1.)) * FMath::Min(1., FMath::Abs(S))) * H + (I.bBrake && S > 0. ? Stop * H : 0.);
		S -= Sgn(S) * FMath::Min(FMath::Abs(S), Drag * (FMath::Abs(F.Z) > .1 && !I.bBrake ? .5 : 1.));
		if (FMath::Abs(S) < .05 && FMath::Abs(F.Z) < .02) { S = 0.; continue; }
		if (S < -.45) Switch();
		const FVector To = P + F * S * H;
		const FGround G = Ask(To.X, To.Y, P.Z);
		const double Away = FVector::DotProduct(F, G.N) * Sgn(S), Up = G.Z - To.Z;
		Soft = G.Soft;
		if (Up > StepUp && Up > .6 * FVector::Dist2D(To, P) + .10 && N.Z > .6) { Bump(FVector(P.X - To.X, P.Y - To.Y, 0.).GetSafeNormal(), FMath::Abs(S)); return; }
		const bool bLip = N.Z < .5 && F.Z * S > .12 && !I.bCrouch && G.N.Z > .9, bFree = Away > 0. && (bLip || FMath::Abs(S) * Away > LeaveAt) && Up < .02;
		if (bFree || Up < -.13) { V = F * S; P = To; Leap(I, bFree); return; }
		if (Away < -.5) S *= .75;
		P = FVector(To.X, To.Y, G.Z); N = G.N; Flat();
	}
	V = F * S;
	if (Mode == EMode::Ground && I.Pop >= 0.f) Jump(I.Pop);
}

/** Over an edge: straight up over the curve of a ramp, or just off a step. */
void FJadeRide::Leap(const FIn& I, bool bFree)
{
	const bool bSteep = N.Z < .52 && V.Z > .1;
	if (bSteep) V.Z = FMath::Max(V.Z, 1.5);
	Mode = EMode::Air; Air = 0.f; Spun = 0.; Top = From = P.Z; bVert = false;
	if (bSteep)
	{
		const FVector Out = FVector(-N.X, -N.Y, 0.).GetSafeNormal();
		const double T = 2. * V.Z / G9, Side = FVector::DotProduct(V, FVector(-Out.Y, Out.X, 0.));
		V -= Out * FVector::DotProduct(V, Out);
		V += Out * ((I.bCrouch ? 1.15 : -.42) / T);
		if (I.bCrouch) V.Z = FMath::Max(V.Z, 2.6);
		else { bVert = true; const double W = Sgn(I.Turn); VertTurn = (W != 0. ? W : Or1(Sgn(-Side))) * PI / FMath::Max(.45, T * .92); }
		Say(EWhat::Lip);
	}
	else if (bFree) Say(EWhat::Launch);
}

/** The jump: the tail hits the ground and the board comes along. */
void FJadeRide::Jump(float C)
{
	const FVector Up = (N + FVector(0., 0., N.Z < .8 ? 1.2 : .5)).GetSafeNormal();
	V = F * S + Up * (PopUp + Charged * FMath::Clamp(C, 0.f, 1.f));
	if (N.Z < .75 && V.Z > 0.) { const FVector Out = FVector(-N.X, -N.Y, 0.).GetSafeNormal(); V += Out * (.5 - FMath::Min(.5, FVector::DotProduct(V, Out))); }
	P.Z += .03; Mode = EMode::Air; Air = 0.f; Spun = 0.; Top = From = P.Z; bVert = false; Kick = 0.f; bKicking = false;
	Say(EWhat::Pop);
}

void FJadeRide::Fly(float Dt, const FIn& I, FAsk Ask)
{
	Air += Dt;
	if (I.Flip != EJadeFlip::None && Flip == EJadeFlip::None) { Flip = I.Flip; FlipT = 0.f; Say(EWhat::Flip); News.Last().Flip = Flip; }
	if (Flip != EJadeFlip::None && (FlipT += Dt / FlipLong(Flip)) >= 1.f) { Say(EWhat::Caught); News.Last().Flip = Flip; Flip = EJadeFlip::None; }
	Grab += ((I.bGrab && Flip == EJadeFlip::None ? 1.f : 0.f) - Grab) * static_cast<float>(Follow1(12., Dt));
	if (Grab > .6f) Held += Dt;
	V.Z -= G9 * Dt; P += V * Dt; Top = FMath::Max(Top, P.Z);
	const FGround G = Ask(P.X, P.Y, P.Z);
	const double High = P.Z - G.Z;
	const bool bSoon = V.Z < 0. && High < FMath::Max(.5, -V.Z * .22);
	N = FMath::Lerp(N, bSoon ? G.N : bVert ? N : FVector::UpVector, Follow1(bSoon ? 13. : bVert ? .4 : 3.2, Dt)).GetSafeNormal(); Flat();
	// turns: with the keys; over a ramp half a turn comes by itself, so that one rolls down forwards
	double W = I.Turn * SpinAt;
	const FVector L = FVector::CrossProduct(F, N);
	if (bSoon && (bVert ? High < .7 : High < .35)) W = 0.;
	if (W == 0. && bVert) { const double Rest = PI - FMath::Abs(Spun); W = Rest > .02 ? Sgn(VertTurn) * FMath::Min(FMath::Abs(VertTurn), Rest / Dt) : 0.; }
	if (W == 0. && !bVert && (bSoon || Air > .12f))
	{
		const FVector Flat1(V.X, V.Y, 0.);
		if (Flat1.SizeSquared() > 1.) { const double Side = FVector::DotProduct(Flat1, L), Ahead = FVector::DotProduct(Flat1, F); W = FMath::Clamp(FMath::Atan2(Side * Or1(Sgn(Ahead)), FMath::Abs(Ahead)) * 9., -5., 5.); }
	}
	else if (bVert && V.Z < 0. && High < 1. && (W == 0. || High < .7))
	{
		FVector Down1 = V - N * FVector::DotProduct(V, N);
		if (Down1.SizeSquared() > .05) { Down1.Normalize(); const double A = FVector::DotProduct(Down1, F); W = FMath::Clamp(FMath::Atan2(FVector::DotProduct(Down1, L) * Or1(Sgn(A)), FMath::Abs(A)) * 11., -8., 8.); }
	}
	TurnV = static_cast<float>(W); F = Turn1(F, N, W * Dt); Spun += W * Dt;
	if (Catch()) return;
	if (High <= 0.) Land(G);
}

void FJadeRide::Land(const FGround& G)
{
	const double Into = -FVector::DotProduct(V, G.N), Tilt = FVector::DotProduct(N, G.N);
	const FVector Along = V + G.N * Into;
	const double St = Along.Size();
	P.Z = G.Z; N = G.N; Flat();
	const double C = St > .01 ? FVector::DotProduct(Along, F) / St : 1.;
	const bool bUnfinished = Flip != EJadeFlip::None && FlipT < .78f;
	Flip = EJadeFlip::None; Soft = G.Soft;
	const float Long = Held;
	Held = Grab = 0.f;
	if (Into > TooHard || bUnfinished || Tilt < .5 || (St > 2.6 && FMath::Abs(C) < .30)) { Fall(bUnfinished ? EWhy::Flip : Into > TooHard ? EWhy::Hard : EWhy::Side, Along); return; }
	if (St > .8) F = Along / St * Or1(Sgn(C));
	Mode = EMode::Ground; S = St * Or1(Sgn(C)) * (1. - .04 * FMath::Clamp(Into / 5., 0., 1.)); bVert = false; Since = 0.f;
	Say(EWhat::Land);
	FNews& E = News.Last(); E.Air = Air; E.Spun = static_cast<float>(Spun); E.Held = Long; E.Into = static_cast<float>(Into); E.High = static_cast<float>(Top - From);
	if (S < 0.) Switch();
}

// ---------------------------------------------------------------- along a rail
bool FJadeRide::Catch()
{
	if (V.Z > 1.2 || Air < .10f) return false;
	const TArray<FRail>& All = Rails();
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FRail& R = All[I];
		if (I == Left && Air < .5f) continue;
		const double Level = FMath::Sqrt(R.D.X * R.D.X + R.D.Y * R.D.Y), DX = R.D.X / Level, DY = R.D.Y / Level, QX = P.X - R.A.X, QY = P.Y - R.A.Y, T = (QX * DX + QY * DY) / Level;
		if (T < .02 || T > R.L - .02) continue;
		const double Side = QX * DY - QY * DX, Up = P.Z - (R.A.Z + R.D.Z * T);
		if (FMath::Abs(Side) > (R.bCoping ? .26 : .40) || Up > (V.Z < .3 ? .42 : .20) || Up < -.30) continue;
		const double Fast = V.X * DX + V.Y * DY, All1 = FVector2D(V.X, V.Y).Size();
		if (FMath::Abs(Fast) < 1.3 || FMath::Abs(Fast) < All1 * (R.bCoping ? .72 : .5)) continue;
		if (Flip != EJadeFlip::None && FlipT < .7f) return false;
		Flip = EJadeFlip::None; Rail = I; At = T; Sink = Up; S = FMath::Clamp(Fast / Level, -10., 10.); Mode = EMode::Grind; bVert = false;
		const double C = F.X * DX + F.Y * DY;
		Across = FMath::Abs(C) < .80 ? Or1(Sgn(F.X * DY - F.Y * DX)) : 0.; Way = Or1(Sgn(C)); Rode = 0.f; N = FVector::UpVector; Grab = 0.f;
		Say(EWhat::Grind);
		FNews& E = News.Last(); E.Name = Across != 0. ? TEXT("Boardslide") : TEXT("50-50"); E.Air = Air; E.Spun = static_cast<float>(Spun); E.Held = Held;
		Spun = 0.; Held = 0.f;
		return true;
	}
	return false;
}

void FJadeRide::Slide(float Dt, const FIn& I)
{
	const FRail& R = Rails()[Rail];
	Rode += Dt; S -= G9 * R.D.Z * Dt; S -= Sgn(S) * FMath::Min(FMath::Abs(S), .7 * Dt);
	At += S * Dt; P = R.A + R.D * At; Sink *= FMath::Exp(-Dt * 13.); P.Z += .02 + Sink; V = R.D * S;
	const double To = FMath::Atan2(R.D.X, R.D.Y) + (Way < 0. ? PI : 0.) + Across * PI * .5, A = Yaw() + Near1(To - Yaw()) * Follow1(14., Dt);
	F = FVector(FMath::Sin(A), FMath::Cos(A), 0.); TurnV = 0.f;
	const bool bOut = At < 0. || At > R.L || FMath::Abs(S) < .35, bUp = I.Pop >= 0.f;
	if (!bOut && !bUp) return;
	Left = Rail; Rail = -1; Mode = EMode::Air; Air = 0.f; Spun = 0.; Top = From = P.Z;
	V.Z += bUp ? PopUp + .5 * I.Pop : .5;
	if (FMath::Abs(S) < .35 && !R.bCoping) V += FVector(R.D.Y, -R.D.X, 0.).GetSafeNormal() * .9;
	Across = 0.;
	Say(EWhat::Ungrind);
	News.Last().Air = Rode;
}

// ---------------------------------------------------------------- going wrong
void FJadeRide::Bump(const FVector& Out, double Fast)
{
	const double Head = FMath::Max(0., -FVector::DotProduct(F, Out) * Or1(Sgn(S)));
	if (Fast * Head > 3.4) { Fall(EWhy::Wall, Out * 1.2); return; }
	Say(EWhat::Bump); News.Last().Fast = static_cast<float>(Fast);
	if (Head > .5) S *= -.22;
	else { const FVector T = F - Out * FVector::DotProduct(F, Out); if (T.SizeSquared() > .01) F = T.GetSafeNormal(); S *= .85; }
	Flat();
	if (Mode == EMode::Air) { const double Into = FVector::DotProduct(V, Out); if (Into < 0.) V -= Out * 1.3 * Into; }
	if (S < 0.) Switch();
}

void FJadeRide::Fall(EWhy Why, const FVector& Along) { Mode = EMode::Down; V = Along; Flip = EJadeFlip::None; Say(EWhat::Fall); News.Last().Why = Why; }

void FJadeCombo::Flight(const FJadeRide::FNews& E, bool bLip)
{
	const int32 Halves = FMath::RoundToInt(FMath::Abs(E.Spun) / PI), Turns = bLip ? Halves - 1 : Halves;
	if (E.Held > .25f) Add(TEXT("Grab"), 150.f + 300.f * E.Held);
	if (Turns > 0) Add(FString::FromInt((bLip ? Halves : Turns) * 180), 150.f * Turns * Turns + 50.f);
	if (bLip ? E.High > .5f : E.Air > .45f) Add(bLip ? FString::Printf(TEXT("Air %.0f ft"), E.High * 3.28f) : FString(TEXT("Ollie")), bLip ? 120.f * E.High : 100.f);
}
