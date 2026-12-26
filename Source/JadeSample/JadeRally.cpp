#include "JadeRally.h"

using namespace JadeCourt;

double JadeCourt::Net(double X) { const double A = FMath::Abs(X); return A > 6.40 ? 0. : .914 + (1.07 - .914) * A / 6.40; }
void JadeCourt::Keep(FVector& P, int32 Side) { P.X = FMath::Clamp(P.X, .5 - HalfWide, HalfWide - .5); P.Z = FMath::Clamp(P.Z * Side, .55, HalfLong - .45) * Side; }

namespace
{
	constexpr double Drag = .0205, Lift = .20;
	/** Its flight without the net, from a height, for finding the right angle: how far it gets, and how high it is where the net stands. */
	double Reach(double Y0, double S, double A, double Spin, double NetAt, double* Over = nullptr)
	{
		double Y = Y0, D = 0., C = S * FMath::Cos(A), W = S * FMath::Sin(A);
		if (Over) *Over = -1.;
		for (int32 I = 0; I < 1500; ++I)
		{
			const double Q = FMath::Sqrt(C * C + W * W), G = Drag * Q, L = Lift * Q * Spin, K = W / FMath::Max(Q * Q, 1e-9), Was = D, High = Y;
			C += (-G * C + L * C * K) * Step; W += (-G * W - L * (1. - W * K) - Gravity) * Step;
			D += C * Step; Y += W * Step;
			if (Over && *Over < 0. && D >= NetAt) *Over = High + (Y - High) * (NetAt - Was) / FMath::Max(D - Was, 1e-9);
			if (Y <= Ball && W < 0.) return D;
		}
		return D;
	}
	struct FAim { double Pace = 22., Spin = .3, Clear = .25, High = -9.; };
	/** The speed a ball needs at P to come down at To: slower and higher until it clears the net; or as fast as it has to be at one angle, for a lob. */
	FVector Aim(const FVector& P, const FVector& To, const FAim& O)
	{
		const double Dx = To.X - P.X, Dz = To.Z - P.Z, D = FMath::Max(.01, FMath::Sqrt(Dx * Dx + Dz * Dz)), Cross = P.Z * To.Z < 0. ? D * P.Z / (P.Z - To.Z) : 1e9, Need = Cross < 1e8 ? Net(P.X + Dx * Cross / D) + O.Clear : 0.;
		const auto Out = [&](double S, double A) { return FVector(Dx / D * S * FMath::Cos(A), S * FMath::Sin(A), Dz / D * S * FMath::Cos(A)); };
		if (O.High > -5.) { double Lo = 3., Hi = 45.; for (int32 I = 0; I < 26; ++I) { const double M = (Lo + Hi) * .5; if (Reach(P.Y, M, O.High, O.Spin, Cross) < D) Lo = M; else Hi = M; } return Out((Lo + Hi) * .5, O.High); }
		double S = O.Pace;
		FVector Best = FVector::ZeroVector;
		bool bAny = false;
		for (int32 K = 0; K < 30; ++K)
		{
			constexpr double Steep = .80;
			if (Reach(P.Y, S, Steep, O.Spin, Cross) < D) { if (bAny) break; S *= 1.06; continue; }
			double Lo = -1.1, Hi = Steep, Over = 0.;
			for (int32 I = 0; I < 24; ++I) { const double M = (Lo + Hi) * .5; if (Reach(P.Y, S, M, O.Spin, Cross) < D) Lo = M; else Hi = M; }
			const double A = (Lo + Hi) * .5;
			Reach(P.Y, S, A, O.Spin, Cross, &Over);
			Best = Out(S, A); bAny = true;
			if (Over < 0. || Over >= Need) break;
			S *= .95;
		}
		return bAny ? Best : Out(S, .7);
	}
	/** Where a ball is met best, seen from whoever hits it: to the right, forward and up. */
	const FVector& Where(EJadeStroke Kind)
	{
		static const FVector F(.74, .46, .95), B(-.62, .50, .95), O(.16, .42, 2.35);
		return Kind == EJadeStroke::Over ? O : Kind == EJadeStroke::Back || Kind == EJadeStroke::BackSlice ? B : F;
	}
}

EJadeBall FJadeBall::Step()
{
	if (bStill) return EJadeBall::None;
	constexpr double H = JadeCourt::Step, R = Ball;
	const double S = V.Size(), Was = P.Z;
	if (S > 1e-6)
	{
		const double D = Drag * S, L = Lift * S * Spin, K = V.Y / (S * S);   // the lift stands upright on the flight
		V.X += (-D * V.X + L * V.X * K) * H; V.Z += (-D * V.Z + L * V.Z * K) * H; V.Y += (-D * V.Y - L * (1. - V.Y * K)) * H;
	}
	V.Y -= Gravity * H;
	P += V * H;
	EJadeBall Out = EJadeBall::None;
	if (Was * P.Z < 0. || (P.Z == 0. && Was != 0.))
	{
		const double T = Was / (Was - P.Z), X = P.X - V.X * H * (1. - T), Y = P.Y - V.Y * H * (1. - T), High = Net(X);
		if (High > 0. && Y - R < High)
		{
			if (Y + R * .4 > High) { V.X *= .7; V.Z *= .42; V.Y = FMath::Max(V.Y, 0.) * .5 + 1.25; Out = EJadeBall::Tape; }
			else { P.Z = Was > 0. ? R : -R; V.Z *= -.10; V.X *= .3; V.Y *= .35; Out = EJadeBall::Net; }
		}
	}
	if (P.Y <= R && V.Y < 0.)
	{
		P.Y = R;
		const double Up = -V.Y;
		if (Up < .42)
		{
			V.Y = 0.;
			const double Roll = FMath::Sqrt(V.X * V.X + V.Z * V.Z), F = FMath::Max(0., 1. - 1.6 * H / FMath::Max(Roll, 1e-6));
			V.X *= F; V.Z *= F;
			if (Roll < .03) bStill = true;
		}
		else
		{
			V.Y = Up * (.745 + .05 * Spin);
			const double Kept = .70 + .10 * Spin;
			V.X *= Kept; V.Z *= Kept; Spin = Spin * .3 + .22;
			if (Out == EJadeBall::None) Out = EJadeBall::Bounce;
		}
	}
	if (P.Y < Fence)                                             // the fence takes nearly all of its speed
	{
		const auto Wall = [&](double& At, double& Fast, double& Other, double Edge)
		{
			if (FMath::Abs(At) <= Edge - R || FMath::Abs(At) >= Edge + .4 || At * Fast <= 0.) return;
			At = (Edge - R) * FMath::Sign(At); Fast *= -.22; Other *= .6; Spin = 0.;
			if (Out == EJadeBall::None) Out = EJadeBall::Fence;
		};
		Wall(P.X, V.X, V.Z, HalfWide); Wall(P.Z, V.Z, V.X, HalfLong);
	}
	return Out;
}

// ---------------------------------------------------------------- shots
double JadeShots::Luck() { return FMath::Clamp(FMath::Sqrt(-2. * FMath::Loge(1. - FMath::FRand() * .9999)) * FMath::Cos(UE_DOUBLE_TWO_PI * FMath::FRand()), -2.4, 2.4); }
EJadeStroke JadeShots::For(const FVector2D& S, double High) { return High > 1.82 && FMath::Abs(S.X) < 1.1 ? EJadeStroke::Over : S.X >= .06 ? EJadeStroke::Fore : EJadeStroke::Back; }
double JadeShots::Strain(const FVector2D& S, double High, EJadeStroke Kind)
{
	const FVector& M = Where(Kind);
	return FVector((S.X - M.X) * (FMath::Abs(S.X) > FMath::Abs(M.X) ? 1. : .55), (S.Y - M.Y) * .9, FMath::Max(0., FMath::Abs(High - M.Z) - .28) * .55).Size();
}
bool JadeShots::Within(const FVector2D& S, double High) { return FMath::Abs(S.X) < 1.55 && S.Y > -.55 && S.Y < 1.35 && High > .10 && High < 2.85 && FVector(S.X, FMath::Max(0., S.Y), FMath::Max(0., High - 1.3)).Size() < 1.95; }

TArray<FJadeWayPoint> JadeShots::Way(const FJadeBall& From, double Seconds, int32 Every, int32 Hops)
{
	FJadeBall B = From;
	TArray<FJadeWayPoint> Out;
	Out.Reserve(FMath::CeilToInt(Seconds / Step / Every) + 1);
	for (int32 I = 0; I < Seconds / Step; ++I)
	{
		if (I % Every == 0) Out.Add({ B.P, I * Step, Hops });
		const EJadeBall E = B.Step();
		if (E == EJadeBall::Net || (E == EJadeBall::Bounce && ++Hops > 1) || B.bStill) break;
	}
	return Out;
}

FJadeMeet JadeShots::Meet(const TArray<FJadeWayPoint>& Way, const FVector& From, int32 Side, double Speed, double Wait)
{
	FJadeMeet Nearest;
	double Least = 1e9;
	for (const FJadeWayPoint& Q : Way)
	{
		if (Q.P.Z * Side < .35 || Q.Hops > 1 || Q.P.Y < .25 || Q.P.Y > 2.7) continue;
		if (!Q.Hops && Q.P.Y < 1.9 && FMath::Abs(Q.P.Z) > 5.4) continue;             // let it bounce, unless near the net or for a smash
		const bool bHigh = Q.P.Y > 1.95;
		for (const EJadeStroke Kind : { bHigh ? EJadeStroke::Over : EJadeStroke::Fore, EJadeStroke::Back })
		{
			if (bHigh && Kind == EJadeStroke::Back) break;
			const FVector& M = Where(Kind);
			FVector Spot(Q.P.X - M.X * Side, 0., Q.P.Z + M.Y * Side);
			Keep(Spot, Side);
			const double D = FVector::Dist2D(FVector(Spot.X, Spot.Z, 0.), FVector(From.X, From.Z, 0.)), Late1 = Wait + D / Speed - Q.T;
			const double Cost = (Late1 > 0. ? 3. + 12. * Late1 : 0.) + FMath::Abs(Q.P.Y - M.Z) * 1.25 + D * .16 + (Kind == EJadeStroke::Back ? .16 : Kind == EJadeStroke::Over ? .25 : 0.) + (Q.Hops ? 0. : .35) + Q.T * .12 + Strain(Seen(Q.P, Spot, Side), Q.P.Y, Kind);
			if (Cost < Least) { Least = Cost; Nearest.Spot = Spot; Nearest.At = Q.P; Nearest.T = Q.T; Nearest.Kind = Kind; Nearest.bAny = true; }
		}
	}
	return Nearest;
}

FJadeShot JadeShots::Shot(const FVector& P, int32 Side, const FPlan& Plan)
{
	const double Aside = FMath::Clamp(Plan.Side, -1.5, 1.5), Deep = FMath::Clamp(Plan.Deep, -1., 1.), Power = Plan.Power;
	const bool bSmash = Plan.Stroke == EJadeStroke::Over && Plan.How == EJadeHow::Drive;
	double X = Aside * Side * (Single - .62), Z = 0.;
	FAim O; O.Pace = 0.;
	if (Plan.How == EJadeHow::Lob) { Z = Long - 1.5 + .4 * Deep; X *= .75; O.High = .92 + .10 * Power; O.Spin = .15; }
	else if (Plan.How == EJadeHow::Slice) { if (Deep < -.4) { Z = 2.5; O.Pace = 11.5; O.Spin = -.75; O.Clear = .22; } else { Z = 8.6 + 1.5 * Deep; O.Pace = 15.5 + 6. * Power; O.Spin = -.55; O.Clear = .18; } }
	else if (bSmash) { Z = 8.2 + 1.8 * Deep; O.Pace = 29. + 13. * Power; O.Spin = .15; O.Clear = .10; }
	else if (Plan.bVolley) { Z = 8.0 + 2.2 * Deep; O.Pace = 16. + 9. * Power; O.Spin = -.15; O.Clear = .16; }
	else { Z = Deep < -.4 ? 6.2 : 9. + 1.55 * FMath::Max(0., Deep); O.Pace = (19. + 16. * Power) * (Deep < -.4 ? .84 : 1.); O.Spin = .34 + .50 * Power; O.Clear = .22 + .25 * (1. - Power); }
	const double Off = FMath::Pow(FMath::Max(0., 1. - Plan.Good), 1.4);
	X += Luck() * (.20 + 1.9 * Off) * .62; Z += Luck() * (.30 + 2.5 * Off) * .62;
	O.Pace *= 1. - .22 * Off;
	if (Plan.bLow || (Off > .3 && FMath::FRand() < Off * .42)) { O.Clear = -.34; O.High = -9.; if (O.Pace <= 0.) O.Pace = 14.; }   // badly hit balls also end in the net
	FJadeShot S;
	S.V = Aim(P, FVector(X, 0., -FMath::Max(1., Z) * Side), O); S.Spin = O.Spin;
	S.How = bSmash ? EJadeHow::Smash : Plan.bVolley && Plan.How == EJadeHow::Drive ? EJadeHow::Volley : Plan.How;
	return S;
}

FJadeTimed JadeShots::Timed(double Off, EJadeStroke Kind, double Force)
{
	const double Q = FMath::Max(0., 1. - FMath::Abs(Off) / .24), Hand = Kind == EJadeStroke::Back || Kind == EJadeStroke::BackSlice ? -1. : 1., A = FMath::Abs(Off);
	FJadeTimed T;
	T.Side = FMath::Clamp(Off / .12, -1.5, 1.5) * Hand; T.Power = FMath::Clamp(.28 + .46 * Q + .30 * Force, .15, 1.); T.Good = .80 + .20 * Q; T.Deep = .2 + .6 * Q;
	T.Word = A < .035 ? TEXT("Perfect") : A > .14 ? (Off < 0. ? TEXT("Much too early") : TEXT("Much too late")) : Off < -.07 ? TEXT("Early") : Off > .07 ? TEXT("Late") : TEXT("Good");
	return T;
}

FJadeBox JadeShots::Box(int32 Side, bool bEven) { const double A = (bEven ? -Side : Side) * Single, Z = -Side * Service; return { FMath::Min(0., A), FMath::Max(0., A), FMath::Min(0., Z), FMath::Max(0., Z) }; }
FVector JadeShots::ServePlace(int32 Side, bool bEven) { return FVector((bEven ? Side : -Side) * 1.05, 0., Side * (Long + .32)); }
FVector JadeShots::WaitPlace(int32 Side, bool bEven) { return FVector((bEven ? Side : -Side) * 3.25, 0., Side * (Long + .75)); }
FJadeShot JadeShots::Serve(const FVector& P, int32 Side, bool bEven, double To, double Power, double Good, bool bSecond)
{
	const double S = bEven ? -Side : Side, Mid = Single * .5, Off = FMath::Pow(FMath::Max(0., 1. - Good), 1.3);
	const double X = S * Mid + To * Side * (Mid - .55) + Luck() * (.13 + 1.15 * Off), Z = (Service - .78 - (bSecond ? .5 : 0.) + Luck() * (.24 + 1.35 * Off)) * -Side;
	FAim O;
	O.Pace = (bSecond ? 27. : 33.) + (bSecond ? 9. : 20.) * Power * (.55 + .45 * Good); O.Spin = bSecond ? .62 : .16; O.Clear = Off > .35 && FMath::FRand() < Off * .6 ? -.3 : bSecond ? .22 : .09;
	FJadeShot Out;
	Out.V = Aim(P, FVector(X, 0., Z), O); Out.Spin = O.Spin; Out.How = EJadeHow::Serve;
	return Out;
}

// ---------------------------------------------------------------- points
const FJadePoints::FLength FJadePoints::Lengths[3] = { { TEXT("One game"), TEXT("about 2 minutes"), 1, 1, -1 }, { TEXT("Short set"), TEXT("first to 3 games"), 3, 1, 2 }, { TEXT("Full set"), TEXT("first to 6 games, tiebreak at 6 all"), 6, 2, 6 } };

FJadePoints::EWon FJadePoints::Win(int32 Who)
{
	if (Winner >= 0) return EWon::Match;
	const int32 O = 1 - Who, Need = bTie ? 7 : 4;
	++Points[Who];
	if (Points[Who] >= Need && Points[Who] - Points[O] >= 2)
	{
		++Games[Who];
		const FLength& L = Lengths[Length];
		Points[0] = Points[1] = 0;
		if (bTie || (Games[Who] >= L.Games && Games[Who] - Games[O] >= L.Lead)) { Winner = Who; bTie = false; return EWon::Match; }
		if (L.Tie >= 0 && Games[0] == L.Tie && Games[1] == L.Tie) bTie = true;
		Server = (First + Games[0] + Games[1]) % 2;
		return EWon::Game;
	}
	if (bTie) Server = ((First + Games[0] + Games[1]) % 2 + (Points[0] + Points[1] + 1) / 2) % 2;
	return EWon::Point;
}

FString FJadePoints::Shown(int32 Who) const
{
	const int32 A = Points[Who], B = Points[1 - Who];
	if (bTie) return FString::FromInt(A);
	const TCHAR* Four[] = { TEXT("0"), TEXT("15"), TEXT("30"), TEXT("40") };
	return A >= 3 && B >= 3 ? (A > B ? TEXT("Ad") : TEXT("40")) : Four[FMath::Clamp(A, 0, 3)];
}

FString FJadePoints::Call(const FString (&Names)[2]) const
{
	const TCHAR* Four[] = { TEXT("Love"), TEXT("15"), TEXT("30"), TEXT("40") };
	const int32 A = Points[Server], B = Points[1 - Server], Ahead = A > B ? Server : 1 - Server;
	if (bTie) return A == B ? FString::Printf(TEXT("%d all"), A) : FString::Printf(TEXT("%d - %d, %s"), FMath::Max(A, B), FMath::Min(A, B), *Names[Ahead]);
	if (A >= 3 && B >= 3) return A == B ? FString(TEXT("Deuce")) : TEXT("Advantage ") + Names[Ahead];
	if (A == B) return FString(Four[FMath::Clamp(A, 0, 3)]) + TEXT(" all");
	return FString(Four[FMath::Clamp(A, 0, 3)]) + TEXT(" - ") + FString(Four[FMath::Clamp(B, 0, 3)]).ToLower();
}

const TCHAR* FJadePoints::Chance() const
{
	for (int32 W = 0; W < 2; ++W)
	{
		FJadePoints C = *this;
		const EWon R = C.Win(W);
		if (R == EWon::Match) return TEXT("Match point");
		if (R == EWon::Game && W != Server) return TEXT("Break point");
	}
	return TEXT("");
}

TArray<float> FJadePoints::Pack() const { TArray<float> N; for (const int32 I : { Length, Points[0], Points[1], Games[0], Games[1], First, Server, bTie ? 1 : 0, Winner }) N.Add(static_cast<float>(I)); return N; }
bool FJadePoints::Read(const TArray<float>& N, int32 From)
{
	if (N.Num() < From + 9) return false;
	const auto At = [&](int32 I, int32 Least, int32 Most) { return FMath::Clamp(FMath::RoundToInt(N[From + I]), Least, Most); };
	Length = At(0, 0, 2); Points[0] = At(1, 0, 999); Points[1] = At(2, 0, 999); Games[0] = At(3, 0, 99); Games[1] = At(4, 0, 99); First = At(5, 0, 1); Server = At(6, 0, 1); bTie = At(7, 0, 1) > 0; Winner = At(8, -1, 1);
	return true;
}

void FJadeRally::Hit(int32 Who, int32 InSide, bool bInServe, bool bEven)
{
	By = Who; Side = InSide; bServe = bInServe; Hops = 0; bTape = false; bOver = false;
	Shots = bServe ? 1 : Shots + 1;
	if (bServe) Box = JadeShots::Box(Side, bEven);
}

bool FJadeRally::Event(EJadeBall What, const FVector& P, int32& To, EWhy& Why)
{
	if (bOver || By < 0) return false;
	const auto End = [&](int32 Who, EWhy Reason) { bOver = true; To = Who; Why = Reason; return true; };
	if (What == EJadeBall::Tape) { bTape = true; return false; }
	if (What == EJadeBall::Fence && !Hops) return End(1 - By, bServe ? EWhy::Fault : EWhy::Out);
	if (What != EJadeBall::Bounce) return false;
	if (++Hops > 1) return End(By, Shots == 1 ? EWhy::Ace : EWhy::Winner);
	constexpr double W = Ball + .02;
	const bool bMine = P.Z * Side > 0.;
	if (bServe)
	{
		if (bMine || P.X < Box.X0 - W || P.X > Box.X1 + W || P.Z < Box.Z0 - W || P.Z > Box.Z1 + W) return End(1 - By, EWhy::Fault);
		return bTape ? End(-1, EWhy::Let) : false;
	}
	if (bMine) return End(1 - By, EWhy::Net);
	return FMath::Abs(P.X) > Single + W || FMath::Abs(P.Z) > Long + W ? End(1 - By, EWhy::Out) : false;
}

const TCHAR* FJadeRally::Word(EWhy Why) { const TCHAR* const Words[] = { TEXT("Out"), TEXT("Net"), TEXT("Winner!"), TEXT("Ace!"), TEXT("Double fault"), TEXT("Fault"), TEXT("Let") }; return Words[static_cast<int32>(Why)]; }
