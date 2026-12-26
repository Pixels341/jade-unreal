#include "JadeCourse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FVector FJadeCourse::Origin(0., 400000., 3000.);

namespace { double Turned(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); } }

bool FJadeCourse::Load()
{
	TArray<FString> Rows;
	if (!FFileHelper::LoadFileToStringArray(Rows, *(FPaths::ProjectContentDir() / TEXT("Jade/World/course.txt"))) || Rows.Num() < 100) return false;
	const auto Read = [](const FString& Row) { TArray<FString> W; Row.ParseIntoArrayWS(W); TArray<double> N; for (const FString& S : W) N.Add(FCString::Atod(*S)); return N; };
	const TArray<double> Head = Read(Rows[0]);
	if (Head.Num() < 3) return false;
	Long = Head[1]; Half = Head[2];
	Points.Reset();
	for (int32 K = 1; K < Rows.Num(); ++K)
	{
		const TArray<double> N = Read(Rows[K]);
		if (N.Num() < 7) continue;
		FPoint& P = Points.AddDefaulted_GetRef();
		P.At = FVector2D(N[0], N[1]); P.High = N[2]; P.Bend = N[3]; P.Wide[0] = N[4]; P.Wide[1] = N[5]; P.Line = N[6];
	}
	if (Points.Num() != FMath::RoundToInt32(Head[0])) return false;
	Step = Long / Points.Num();
	for (int32 I = 0; I < Points.Num(); ++I) Points[I].Way = (Points[Wrap(I + 1)].At - Points[Wrap(I - 1)].At).GetSafeNormal();
	return true;
}

FJadeCourse::FSpot FJadeCourse::Where(const FVector2D& P, double From) const
{
	const int32 N = Points.Num(), Mid = From < 0. ? N / 2 : FMath::RoundToInt32(From), Reach = From < 0. ? N / 2 : 6;
	double Best = 1e18;
	int32 K0 = 0;
	for (int32 K = -Reach; K <= Reach; ++K) if (const double D = FVector2D::DistSquared(Points[Wrap(Mid + K)].At, P); D < Best) { Best = D; K0 = Wrap(Mid + K); }
	const double F = FVector2D::DotProduct(P - Points[K0].At, Points[K0].Way) / Step;
	const int32 I = F < 0. ? Wrap(K0 - 1) : K0;
	const double T = F < 0. ? 1. + FMath::Max(F, -1.) : FMath::Min(F, 1.);
	const FPoint &A = Points[I], &B = Points[Wrap(I + 1)];
	FSpot S;
	S.Way = FMath::Lerp(A.Way, B.Way, T).GetSafeNormal();
	const FVector2D D = P - FMath::Lerp(A.At, B.At, T);
	S.Left = D.X * S.Way.Y - D.Y * S.Way.X;
	S.I = FMath::Fmod(I + T, static_cast<double>(N));
	return S;
}

FVector2D FJadeCourse::At(double I, double Left, double* Turn) const
{
	const double N = Points.Num(), F = FMath::Fmod(FMath::Fmod(I, N) + N, N);
	const int32 K = FMath::Min(static_cast<int32>(F), Points.Num() - 1);
	const FPoint &A = Points[K], &B = Points[Wrap(K + 1)];
	const FVector2D W = FMath::Lerp(A.Way, B.Way, F - K).GetSafeNormal();
	if (Turn) *Turn = FMath::Atan2(W.Y, W.X);
	return FMath::Lerp(A.At, B.At, F - K) + FVector2D(W.Y, -W.X) * Left;
}

TArray<float> FJadeCourse::Pace(double Side, double Stop, double Top) const
{
	const int32 N = Points.Num();
	TArray<FVector2D> P;
	TArray<float> V;
	for (int32 I = 0; I < N; ++I) P.Add(At(I, Points[I].Line));
	V.SetNum(N);
	for (int32 I = 0; I < N; ++I)
	{
		const FVector2D A = P[Wrap(I - 3)], B = P[I], C = P[Wrap(I + 3)], U = B - A, W = C - B;
		const double Turn = FMath::Abs(Turned(FMath::Atan2(W.X, W.Y) - FMath::Atan2(U.X, U.Y))), L = (U.Size() + W.Size()) / 2.;
		V[I] = FMath::Min(Top, FMath::Sqrt(Side / FMath::Max(1e-4, Turn / L)));
	}
	for (int32 I = 2 * N - 1; I >= 0; --I) V[I % N] = FMath::Min(static_cast<double>(V[I % N]), FMath::Sqrt(FMath::Square(static_cast<double>(V[(I + 1) % N])) + 2. * Stop * Step));
	return V;
}

// ---------------------------------------------------------------- how far everybody has come
void FJadeLap::Reset(const FJadeCourse& C, const FVector2D& P)
{
	const FJadeCourse::FSpot W = C.Where(P);
	I = W.I; Left = W.Left; Run = W.I > C.Num() / 2 ? W.I - C.Num() : W.I; Best = Run; Along = Wrong = 0.f;
}

void FJadeLap::Tick(const FJadeCourse& C, const FVector2D& P, const FVector2D& Speed, const FVector2D& Looks, float Dt)
{
	const double N = C.Num();
	FJadeCourse::FSpot W = C.Where(P, I);
	if (FMath::Abs(W.Left) > 40.) W = C.Where(P);                 // somebody was put somewhere else
	double D = W.I - I;
	if (D > N / 2.) D -= N; else if (D < -N / 2.) D += N;
	Run += D; I = W.I; Left = W.Left;
	Along = static_cast<float>(FVector2D::DotProduct(Speed, W.Way));
	Wrong = Along < -2.f && FVector2D::DotProduct(Looks, W.Way) < -.2 ? Wrong + Dt : 0.f;
	Best = FMath::Max(Best, Run);
}

// ---------------------------------------------------------------- the computer drivers
void FJadePilot::Begin(const FJadeCourse& C, int32 Level, float InTalent, int32 Seed, float Side, float Stop, float Top)
{
	Skill = &JadeSkills::All[FMath::Clamp(Level, 0, 2)]; Talent = InTalent;
	Off = Stuck = Back = Clock = 0.f; Tries = 0;
	Mood = Seed * 1.7f; Delay = .10f + .35f * (1.f - Talent) * FMath::Frac(Seed * .377f);
	Pace = C.Pace(Side, FMath::Min(Skill->Stop, Stop * .82f), FMath::Min(60.f, Top));
	Best = Skill->Speed * FMath::Lerp(.965f, 1.02f, Talent);
}

FJadePilot::FOrder FJadePilot::Think(const FJadeCourse& C, float Dt, const FBody& B, TConstArrayView<FOther> Others, double Ahead)
{
	const float V = FMath::Max(0.f, B.Ahead);
	const double N = C.Num();
	Clock += Dt;
	if (Clock < Delay) return {};
	// a slower car in front: go round it on the side with more room
	double Want = 0.;
	float Hold = 60.f;
	for (const FOther& Q : Others)
	{
		double Gap = FMath::Fmod(Q.Run - Lap.Run, N);
		if (Gap > N / 2.) Gap -= N; else if (Gap < -N / 2.) Gap += N;
		Gap *= C.Step;
		const double Len = B.HalfLong + Q.HalfLong, Side = Q.Left - Lap.Left, Close = V - FMath::Max(0.f, Q.Along);
		if (Gap < -Len || Gap > 10. + V * .9) continue;
		if (FMath::Abs(Gap) < Len + .8) { if (FMath::Abs(Side) < 2.9) Want += Side > 0. ? -1.5 : 1.5; continue; }     // side by side: leave room
		if (Gap > 0. && Close > -1.5)
		{
			const double Room = Q.Left > C.Line(Q.Run) * .3 ? -1. : 1., To = FMath::Clamp(Q.Left + Room * 2.7, -C.Half + 1.2, C.Half - 1.2);
			Want = FMath::Clamp(To - C.Line(Lap.I + 6.), -5., 5.);
			if (FMath::Abs(Side) < 1.9 && Gap < Len + 1.2 + FMath::Max(0., Close) * .55) Hold = FMath::Max(3.f, Q.Along - .6f);
		}
	}
	Off += FMath::Clamp(static_cast<float>(Want) - Off, -Dt * 3.4f, Dt * 3.4f);
	const double Far = 5.5 + V * .42, To = Lap.I + Far / C.Step, Side = FMath::Clamp(C.Line(To) + Off + .25 * FMath::Sin(Clock * .31 + Mood), -C.Half + 1.15, C.Half - 1.15);
	const FVector2D P = C.At(To, Side) - B.At;
	const float A = static_cast<float>(Turned(FMath::Atan2(P.Y, P.X) - FMath::Atan2(B.Looks.Y, B.Looks.X))), D = static_cast<float>(P.Size());
	const float Angle = FMath::Atan(2.f * B.Wheelbase * FMath::Sin(A) / FMath::Max(3.f, D)), Lock = FMath::Min(B.Lock, FMath::Atan(B.Wheelbase * B.Grip * 1.1f / FMath::Max(1.f, V * V)));
	// nobody drives away from you, and nobody is left alone for long
	const float Help = 1.f + FMath::Clamp(static_cast<float>(Ahead / 260.), -.05f, .055f), Wobble = 1.f + .012f * FMath::Sin(Clock * .7f + Mood * 3.f);
	const double Seen = FMath::Fmod(Lap.I + V * .16 / C.Step + N, N);
	const int32 K = FMath::Min(static_cast<int32>(Seen), Pace.Num() - 1);
	const float Goal = FMath::Min(Hold, FMath::Lerp(Pace[K], Pace[(K + 1) % Pace.Num()], static_cast<float>(Seen - K)) * Best * Help * Wobble), E = Goal - V;
	FOrder O;
	O.Drive = E > 0.f ? FMath::Clamp(E * .7f, 0.f, 1.f) * FMath::Min(1.f, Skill->Push * Help * FMath::Lerp(.97f, 1.03f, Talent)) : E < -.6f ? FMath::Clamp(E * .32f, -1.f, 0.f) : 0.f;
	O.Steer = FMath::Clamp(Angle, -Lock, Lock) / B.Lock;
	// nose in the wall: back out of it
	if (FMath::Abs(B.Ahead) < 1.f) Stuck += Dt; else if (Back <= 0.f) Stuck = 0.f;
	if (Stuck > 1.6f) { Back = 1.5f; Stuck = 0.f; ++Tries; }
	if (Back > 0.f) { Back -= Dt; return { -.8f, -O.Steer }; }
	if (FMath::Abs(A) > 1.9f) { O.Drive = .5f; O.Steer = FMath::Sign(A); }
	if (V > 12.f) Tries = 0;
	return O;
}
