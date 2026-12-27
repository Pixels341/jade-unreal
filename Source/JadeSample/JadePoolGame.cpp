// Eight-ball pool as it is played in the arcade: aiming, the shot, whose turn it is, what the camera sees, and what the other players hear of it.
#include "JadeArcade.h"
#include "JadeAnim.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

using namespace JadePool;

namespace
{
	constexpr double Gap = .125, OX = 1.31 + .24, OY = .75 + .24, CLOTH = AJadeArcade::Cloth;       // how close anybody gets to the middle of a table
	const FVector2D Mouths[6] = { { -HX, -HY }, { 0., -HY - .02 }, { HX, -HY }, { -HX, HY }, { 0., HY + .02 }, { HX, HY } };
	const FLinearColor Good(.49f, 1.f, .60f), Bad(1.f, .42f, .35f), Gold(1.f, .82f, .24f), Lilac(.56f, .55f, 1.f);
	double Soft7(double X) { X = FMath::Clamp(X, 0., 1.); return X * X * (3. - 2. * X); }
	double Near7(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
	double Mix7(double A, double B, double K) { return A + (B - A) * K; }
	double Num7(const TArray<float>& N, int32 I, double A1, double B1) { return N.IsValidIndex(I) ? FMath::Clamp(static_cast<double>(N[I]), A1, B1) : 0.; }
	/** Along the cue: how far behind the ball somebody stands, so that the table is not in the way. */
	double Behind(const FVector2D& C, double Angle)
	{
		const FVector2D D(FMath::Cos(Angle), FMath::Sin(Angle));
		double S = .80;
		for (; S < 3.2; S += .03) { const FVector2D P = C - D * S; if (FMath::Abs(P.X) > OX || FMath::Abs(P.Y) > OY) break; }
		return S;
	}
}

void FJadePoolTable::Prepare()
{
	for (int32 K = 0; K < 16; ++K)
	{
		UStaticMeshComponent* C = Hall->Thing(TEXT("arc_ball"));
		if (C) C->SetCustomPrimitiveDataFloat(0, static_cast<float>(K));
		Balls.Add(C);
		Turn[K] = FQuat(FRotator(FMath::FRandRange(0., 360.), FMath::FRandRange(0., 360.), FMath::FRandRange(0., 360.)));
	}
	for (const TCHAR* Name : { TEXT("arc_cue0"), TEXT("arc_cue1") }) { UStaticMeshComponent* C = Hall->Thing(Name); if (C) C->SetVisibility(false); Cues.Add(C); }
	UStaticMesh* Flat = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Line.M_Line"));
	for (int32 I = 0; I < 3; ++I)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Hall);
		C->SetupAttachment(Hall->GetRootComponent()); C->SetStaticMesh(Flat); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetVisibility(false);
		C->bAffectDistanceFieldLighting = false;
		C->RegisterComponent();
		Hall->AddInstanceComponent(C);
		if (Look) C->SetMaterial(0, UMaterialInstanceDynamic::Create(Look, Hall));
		Rays.Add(C);
	}
	Ring = Hall->Circle(R, .003);
	if (Ring) Ring->SetVisibility(false);
}

void FJadePoolTable::Idle()
{
	T.All = Rack(Number + 3); T.bStill = true; S = FState(); bRoll = bOver = false; Tray.Reset(); Charge = -1.; StrokeT = -1.; bAfter = false;
	for (int32 K = 0; K < 16; ++K) { bWas[K] = false; Fall[K] = 0.f; }
	Cue(0, false, FVector2D::ZeroVector, 0., 0., 0., 0.); Cue(1, false, FVector2D::ZeroVector, 0., 0., 0., 0.); Lines(nullptr, true);
	Show(0.);
	Note.Empty();
}

void FJadePoolTable::Open()
{
	Idle();
	T.All = Rack(Round); S = FState(); S.Turn = First; S.Phase = EPhase::Break;
	Angle = Side1 = High = 0.; Rise = 1.; Pull = 0.; Wait = .6; bEnd = false; Focus = FVector2D::ZeroVector; bFresh = true; Time = 0.; Rolled = 9.; Bit = 0.; bThinks = bShot = false; Seen = -9.; PlaceYaw = 1e9; Late = 0.; bTop = false; bOwn = false;
	Note = TEXT("Break!");
	if (Mine >= 0) Sound(TEXT("Rackset"), .8, .56, 0.);
	Show(0.);
}

// ---------------------------------------------------------------- the hands
FVector2D FJadePoolTable::Across(double Right, double Ahead) const
{
	const double Y = PlaceYaw < 1e8 ? PlaceYaw : Angle;
	return FVector2D(FMath::Cos(Y) * Ahead - FMath::Sin(Y) * Right, FMath::Sin(Y) * Ahead + FMath::Cos(Y) * Right);
}

void FJadePoolTable::Lay(double X, double Y)
{
	FBall& C = T.All.B[0];
	C.X = FMath::Clamp(C.X + X, -HX + R + .002, HX - R - .002); C.Y = FMath::Clamp(C.Y + Y, -HY + R + .002, HY - R - .002);
	bChanged = true;
}

void FJadePoolTable::Turned(double Right, double Up)
{
	if (!My()) return;
	if (S.Phase == EPhase::Place) { const FVector2D D = Across(Right * .0016, Up * .0016); Lay(D.X, D.Y); return; }
	if (Charge < 0.) { Angle = Near7(Angle + Right * .0021); bChanged = true; }
}

void FJadePoolTable::Keys(double Right, double Up, double Spin, double High2, bool bFine, double Dt)
{
	if (!My()) return;
	const double F = bFine ? .3 : 1.;
	if (S.Phase == EPhase::Place) { if (Right != 0. || Up != 0.) { const FVector2D D = Across(Right * Dt * .55 * F, Up * Dt * .55 * F); Lay(D.X, D.Y); } }
	else
	{
		if (Right != 0. && Charge < 0.) { Angle = Near7(Angle + Right * Dt * .30 * F); bChanged = true; }
		if (Spin != 0. || High2 != 0.)
		{
			Side1 = FMath::Clamp(Side1 - Spin * Dt * 1.2, -1., 1.); High = FMath::Clamp(High + High2 * Dt * 1.2, -1., 1.);
			if (const double L = FMath::Sqrt(Side1 * Side1 + High * High); L > 1.) { Side1 /= L; High /= L; }
			bChanged = true;
		}
	}
}

/** Points the cue at the nearest ball that may be hit. */
void FJadePoolTable::Toward()
{
	const FBall& C = T.All.B[0];
	double Best = 1e9;
	for (const int32 N : Targets(S, T.All)) { const FBall& O = T.All.B[N]; if (const double D = FMath::Sqrt(FMath::Square(O.X - C.X) + FMath::Square(O.Y - C.Y)); D < Best) { Best = D; Angle = FMath::Atan2(O.Y - C.Y, O.X - C.X); } }
	Side1 = High = 0.;
}

void FJadePoolTable::Press()
{
	if (!My()) return;
	if (S.Phase == EPhase::Place)
	{
		FBall& C = T.All.B[0];
		if (!Free(T.All, C.X, C.Y)) { const FVector2D P = NearestFree(T.All, C.X, C.Y); C.X = P.X; C.Y = P.Y; }
		S.Phase = EPhase::Aim; PlaceYaw = 1e9; Wait = .25;
		Sound(TEXT("Poolclick"), .3, C.X, C.Y);
		Toward(); bChanged = true;
		return;
	}
	if (Wait <= 0.) { Charge = 0.; Rise = 1.; }
}

void FJadePoolTable::Release()
{
	if (Charge < 0.) return;
	const double P = Charge;
	Charge = -1.;
	if (P < .02 || !My()) return;
	FShot O; O.Angle = Angle; O.Power = P; O.Side = Side1; O.High = High;
	Shoot(O, true);
}

// ---------------------------------------------------------------- a shot
TArray<float> FJadePoolTable::Lie(const FBalls& Of) const
{
	TArray<float> Out;
	for (const FBall& O : Of.B) { Out.Add(static_cast<float>(O.X)); Out.Add(static_cast<float>(O.Y)); Out.Add(O.bIn ? 1.f : 0.f); }
	return Out;
}

bool FJadePoolTable::Read(const TArray<float>& N, int32 From, FBalls& Out)
{
	if (N.Num() < From + 48) return false;
	for (int32 K = 0; K < 16; ++K) { FBall O; O.X = Num7(N, From + K * 3, -1.3, 1.3); O.Y = Num7(N, From + K * 3 + 1, -.75, .75); O.bIn = N[From + K * 3 + 2] > .5f; Out.B[K] = O; }
	return true;
}

TArray<float> FJadePoolTable::StateOf(const FState& Of) const
{
	return { static_cast<float>(Of.Turn), static_cast<float>(Of.Winner), static_cast<float>(Of.Group[0]), static_cast<float>(Of.Group[1]), static_cast<float>(Of.Phase), static_cast<float>(Of.Note) };
}

FState FJadePoolTable::ReadState(const TArray<float>& N, int32 From)
{
	FState O;
	O.Turn = Num7(N, From, 0., 1.) > .5 ? 1 : 0; O.Winner = FMath::RoundToInt32(Num7(N, From + 1, -1., 1.));
	for (int32 K = 0; K < 2; ++K) O.Group[K] = static_cast<EKind>(FMath::RoundToInt32(Num7(N, From + 2 + K, 0., 2.)));
	O.Phase = static_cast<EPhase>(FMath::RoundToInt32(Num7(N, From + 4, 0., 3.))); O.Note = static_cast<ENote>(FMath::RoundToInt32(Num7(N, From + 5, 0., 10.)));
	return O;
}

/** First the cue moves, then the balls. */
void FJadePoolTable::Shoot(const FShot& O, bool bTell)
{
	Stroke = O; StrokeT = 0.; Angle = ShotAngle = O.Angle; bRoll = true; bOwn = Mine >= 0 && S.Turn == Mine; Rolled = 0.; bAfter = false;
	Focus = FVector2D(T.All.B[0].X, T.All.B[0].Y); Before = T.All; bEnd = false; Seen = -9.; Late = 0.; Bit = 0.;
	if (bTell) { TArray<float> N = { static_cast<float>(O.Angle), static_cast<float>(O.Power), static_cast<float>(O.Side), static_cast<float>(O.High) }; N.Append(Lie(T.All)); Send(TEXT("arc_shot"), MoveTemp(N)); }
}

void FJadePoolTable::Settled()
{
	const int32 By = S.Turn;
	if (Rules(By))
	{
		S = Judge(S, Before, T);
		TArray<float> N = StateOf(S); N.Append(Lie(T.All));
		Send(TEXT("arc_end"), MoveTemp(N));
	}
	else if (bEnd) { S = EndState; T.All = EndBalls; }
	else return;                                                                       // the one who shot says how it ends; the next snapshot helps if that gets lost
	bEnd = false; T.Clear(); T.bStill = true; bRoll = false; Wait = .9; Rolled = 9.; bThinks = bShot = false; PlaceYaw = 1e9;
	const bool bMe = Mine >= 0;
	if (S.Phase == EPhase::Over)
	{
		bOver = true;
		Say(FString::Printf(TEXT("%s won. %s."), *Name(S.Winner), ::Words(S.Note)));
		if (bMe)
		{
			Sound(S.Winner == Mine ? TEXT("Ten_win") : TEXT("Ten_lose"), .6, 0., 0.);
			if (S.Winner == Mine || bTwo) Sound(TEXT("Cheer"), .6, 0., 0.);
			Hall->Pop(S.Winner == Mine ? FString(TEXT("YOU WIN!")) : Name(S.Winner) + TEXT(" wins"), S.Winner == Mine ? Gold : Lilac);
		}
		return;
	}
	int32 Got = 0;
	for (int32 K = 1; K < 16; ++K) Got += T.All.B[K].bIn && !Before.B[K].bIn ? 1 : 0;
	if (bMe && S.Phase == EPhase::Place) Hall->Pop(TEXT("Foul"), Bad, true);
	else if (bMe && Got > 1) Hall->Pop(FString::Printf(TEXT("%d balls!"), Got), Good, true);
	if (bMe && S.Turn == Mine && S.Phase != EPhase::Place) Sound(TEXT("Chalk"), .5, 0., 0.);
	Say(::Words(S.Note));
	if (S.Phase != EPhase::Place) Toward();
	bChanged = true;
}

void FJadePoolTable::Tell()
{
	if (bRoll) return;
	TArray<float> N = { static_cast<float>(First) };
	N.Append(StateOf(S)); N.Append(Lie(T.All));
	Send(TEXT("arc_now"), MoveTemp(N));
}

void FJadePoolTable::Hear(const FString& What, const TArray<float>& N)
{
	if (What == TEXT("arc_aim") && N.Num() >= 9)
	{
		if (StrokeT >= 0. || bRoll || Rules(S.Turn)) return;
		Angle = Num7(N, 2, -7., 7.); Side1 = Num7(N, 3, -1., 1.); High = Num7(N, 4, -1., 1.); Pull = Num7(N, 5, 0., 1.); Seen = Time;
		FBall& C = T.All.B[0]; C.X = Num7(N, 6, -HX, HX); C.Y = Num7(N, 7, -HY, HY);
		if (S.Phase != EPhase::Break || N[8] > .5f) S.Phase = N[8] > .5f ? EPhase::Place : EPhase::Aim;
	}
	else if (What == TEXT("arc_shot") && N.Num() >= 54)
	{
		if (Rules(S.Turn)) return;
		FBalls Lies;
		if (Read(N, 6, Lies)) { for (int32 K = 0; K < 16; ++K) Lies.B[K].bIn = Lies.B[K].bIn || (K && T.All.B[K].bIn); T.All = Lies; }
		FShot O; O.Angle = Num7(N, 2, -7., 7.); O.Power = Num7(N, 3, 0., 1.); O.Side = Num7(N, 4, -1., 1.); O.High = Num7(N, 5, -1., 1.);
		if (S.Phase == EPhase::Place) S.Phase = EPhase::Aim;
		T.Clear();
		Shoot(O, false);
	}
	else if (What == TEXT("arc_end") && N.Num() >= 56)
	{
		if (!Read(N, 8, EndBalls)) return;
		EndState = ReadState(N, 2); bEnd = true;
		if (!bRoll) { bRoll = true; T.bStill = true; StrokeT = -1.; Before = T.All; }
	}
	else if (What == TEXT("arc_now") && N.Num() >= 57 && !bRoll)
	{
		const FState New = ReadState(N, 3);
		if (Mine >= 0 && New.Turn == Mine && S.Turn == Mine) return;                       // it is my turn, and I know best
		FBalls Lies;
		if (!Read(N, 9, Lies)) return;
		const FBall White = T.All.B[0];
		const bool bSame = New.Turn == S.Turn && New.Phase == S.Phase;
		T.All = Lies; S = New; bOver = S.Phase == EPhase::Over;
		if (bSame && Seen > 0.) T.All.B[0] = White;
	}
}

// ---------------------------------------------------------------- every picture
void FJadePoolTable::Noises()
{
	for (const FNoise& N : T.Noise)
	{
		if (N.What != ENoise::Pocket && Time - HeardAt < .012) continue;
		HeardAt = Time;
		Sound(N.What == ENoise::Click ? TEXT("Poolclick") : N.What == ENoise::Cushion ? TEXT("Poolrail") : TEXT("Poolsink"), N.Power, N.X, N.Y);
		if (N.What == ENoise::Click && bFresh)
		{
			bFresh = false;
			if (N.Power > .30) { Sound(TEXT("Poolbreak"), .4 + .7 * N.Power, N.X, N.Y); if (Mine >= 0) { Hall->Lens.Shake(.25 + .5 * N.Power); Hall->Lens.Kick(2.5); } }
		}
		else if (N.What == ENoise::Pocket && Mine >= 0) { Hall->Lens.Shake(.22); Hall->Lens.Kick(1.2); }
	}
	T.Noise.Reset();
}

/** The computer takes its time, and works it out bit by bit. */
void FJadePoolTable::Think(double Dt)
{
	if (Wait > 0.) return;
	if (S.Phase == EPhase::Place)
	{
		const FVector2D P = PutDown(S, T.All);
		T.All.B[0].X = P.X; T.All.B[0].Y = P.Y; S.Phase = EPhase::Aim; Wait = .7;
		Send(TEXT("arc_aim"), { static_cast<float>(Angle), 0.f, 0.f, 0.f, static_cast<float>(P.X), static_cast<float>(P.Y), 0.f });
		return;
	}
	if (!bThinks) { Mind.Begin(S, T.All, .010); bThinks = true; bShot = false; ThinkT = 0.; ThinkFrom = Angle; }
	ThinkT += Dt;
	if (!bShot)
	{
		const double Until = FPlatformTime::Seconds() + .003;
		do { if (Mind.Go()) { bShot = true; ThinkT = 0.; ThinkFrom = Angle; } } while (!bShot && FPlatformTime::Seconds() < Until);
		return;
	}
	Angle = ThinkFrom + Near7(Mind.Shot.Angle - ThinkFrom) * Soft7(ThinkT / .9); Pull = 0.;
	if (ThinkT > 1.5) { bThinks = bShot = false; Shoot(Mind.Shot, true); }
}

void FJadePoolTable::Step(double Dt)
{
	Wait = FMath::Max(0., Wait - Dt);
	const int32 Who = S.Turn;                                                           // each side has its own cue
	FBall& C = T.All.B[0];
	if (bRoll)
	{
		if (StrokeT >= 0.)
		{
			StrokeT += Dt;
			const double Back = .05 + .24 * Stroke.Power;
			Pull = StrokeT < .22 ? Mix7(FMath::Min(Pull, .3) * .24 + .04, Back, Soft7(StrokeT / .22)) : Mix7(Back, -.012, FMath::Clamp((StrokeT - .22) / .07, 0., 1.));
			Lines(nullptr, true);
			Cue(Who, true, FVector2D(C.X, C.Y), Stroke.Angle, Pull, Stroke.Side, Stroke.High);
			if (StrokeT >= .29)
			{
				Strike(C, Stroke);
				Sound(TEXT("Cuehit"), .25 + .75 * Stroke.Power, C.X, C.Y);
				if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld()))
					for (int32 K = 0; K < 3 + FMath::FloorToInt32(6. * Stroke.Power); ++K)
						Fx->Puff(Hall->Spot(A + C.X - FMath::Cos(Stroke.Angle) * R, B + C.Y - FMath::Sin(Stroke.Angle) * R, CLOTH + R), FVector(FMath::FRandRange(-9., 9.), FMath::FRandRange(-9., 9.), FMath::FRandRange(4., 16.)), FLinearColor(.02f, .06f, .13f), 1.4f, 5.f, .45f, .30f);
				if (Mine >= 0) Hall->Lens.Shake(.10 + .16 * Stroke.Power);
				StrokeT = -1.; Pull = 0.; T.Clear(); Rolled = 0.; After = Stroke; AfterAt = FVector2D(C.X, C.Y); bAfter = true;
			}
			Show(Dt);
			return;
		}
		Rolled += Dt;
		if (bAfter) { if (Rolled < .5) Cue(Who, true, AfterAt, After.Angle, .02 + Rolled * .2, After.Side, After.High); else { Cue(Who, false, AfterAt, 0., 0., 0., 0.); bAfter = false; } }
		double Rest = FMath::Min(Dt, .05) + Bit;
		while (Rest >= JadePool::Step && T.Go()) Rest -= JadePool::Step;
		Bit = FMath::Fmod(Rest, JadePool::Step);
		Noises();
		// what the camera looks at while balls roll, and how loud they are on the cloth
		double X = 0., Y = 0., W = 0., All = 0.; int32 N = 0;
		for (const FBall& O : T.All.B) { if (O.bIn) continue; const double V = FMath::Sqrt(O.VX * O.VX + O.VY * O.VY); if (V < .012) continue; const double Q = FMath::Min(1., V + .15); ++N; X += O.X * Q; Y += O.Y * Q; W += Q; All += V; }
		const double K = 1. - FMath::Exp(-Dt * 5.);
		Many += (N - Many) * K;
		if (W > 0.) { Focus += (FVector2D(X / W, Y / W) - Focus) * K; Hall->Hum(2, FMath::Min(.5, .05 + .07 * All), At(X / W, Y / W, 1.), .8 + .10 * FMath::Min(6., All)); }
		Show(Dt);
		if (T.bStill) { Settled(); if (bRoll && (Late += Dt) > 12. && bEnd == false) { bRoll = false; Late = 0.; } }
		return;
	}
	if (bOver) { Lines(nullptr, true); Cue(0, false, FVector2D::ZeroVector, 0., 0., 0., 0.); Cue(1, false, FVector2D::ZeroVector, 0., 0., 0., 0.); Show(Dt); return; }
	if (Robot(S.Turn)) Think(Dt);
	if (bRoll) return;
	if (My())
	{
		if (Charge >= 0.) { Charge += Rise * Dt * .85; if (Charge >= 1.) { Charge = 1.; Rise = -1.; } else if (Charge <= 0.) { Charge = .001; Rise = 1.; } bChanged = true; }
		if ((Due -= Dt) <= 0. && bChanged) { Due = .06; bChanged = false; Send(TEXT("arc_aim"), { static_cast<float>(Angle), static_cast<float>(Side1), static_cast<float>(High), static_cast<float>(FMath::Max(0., Charge)), static_cast<float>(C.X), static_cast<float>(C.Y), S.Phase == EPhase::Place ? 1.f : 0.f }); }
	}
	const bool bCue = S.Phase != EPhase::Place && Wait <= 0. && !bOver;
	const double Back = .04 + .24 * (Charge >= 0. ? Charge : My() ? 0. : Pull);
	Cue(1 - Who, false, FVector2D::ZeroVector, 0., 0., 0., 0.);
	Cue(Who, bCue, FVector2D(C.X, C.Y), Angle, Back, Side1, High);
	if (My() && S.Phase != EPhase::Place && Wait <= 0.) { const FSight E = Sight(T.All, Angle); Lines(&E, !E.Ball || Targets(S, T.All).Contains(E.Ball)); } else Lines(nullptr, true);
	Show(Dt);
}

// ---------------------------------------------------------------- what is seen
void FJadePoolTable::Show(double Dt)
{
	// the balls that are down lie in the tray in the order in which they fell
	Tray.RemoveAll([this](int32 K) { return !T.All.B[K].bIn; });
	for (int32 K = 0; K < 16; ++K)
	{
		UStaticMeshComponent* C = Balls.IsValidIndex(K) ? Balls[K] : nullptr;
		if (!C) continue;
		const FBall& O = T.All.B[K];
		const FVector2D Is(O.X, O.Y);
		if (!O.bIn)
		{
			if (bWas[K]) if (const FVector2D D = Is - Was[K]; D.SizeSquared() > 1e-12 && D.SizeSquared() < .25) { const double L = D.Size(); Turn[K] = (FQuat(FVector(-D.Y / L, D.X / L, 0.), L / R) * Turn[K]).GetNormalized(); }
			Was[K] = Is; bWas[K] = true; Fall[K] = 0.f;
			C->SetVisibility(true);
			C->SetRelativeLocationAndRotation(At(O.X, O.Y, CLOTH + R) * 100., Turn[K]);
			continue;
		}
		if (K && !Tray.Contains(K)) Tray.Add(K);
		if (bWas[K])                                                                     // it has just gone down
		{
			bWas[K] = false; Fall[K] = .0001f;
			FallTo[K] = Mouths[0];
			for (const FVector2D& M : Mouths) if (FVector2D::DistSquared(M, Was[K]) < FVector2D::DistSquared(FallTo[K], Was[K])) FallTo[K] = M;
		}
		const int32 Slot = Tray.IndexOfByKey(K);
		const FVector End = At(-.80 + FMath::Max(0, Slot) * .0595, .706, CLOTH - .335 + R);
		if (Fall[K] > 0.f)
		{
			Fall[K] += static_cast<float>(Dt);
			const double F = Fall[K];
			if (F < .15) { const double Q = F / .15; const FVector2D P = FMath::Lerp(Was[K], FallTo[K], Soft7(Q * 1.3)); C->SetRelativeLocation(At(P.X, P.Y, CLOTH + R - .13 * Q * Q) * 100.); continue; }
			if (F < .85 || !K) { C->SetVisibility(false); if (!K && F > .85) Fall[K] = 0.f; continue; }
			const double Q = FMath::Min(1., (F - .85) / .8), E = 1. - FMath::Pow(1. - Q, 2.2), From = A - .26, X = From + (End.X - From) * E;
			C->SetVisibility(true);
			C->SetRelativeLocationAndRotation(FVector(X, End.Y, End.Z) * 100., FQuat(FVector::YAxisVector, (X - From) / R) * Turn[K]);
			if (Q >= 1.) Fall[K] = 0.f;
			continue;
		}
		C->SetVisibility(K != 0);
		if (K) C->SetRelativeLocation(End * 100.);
	}
}

/** The cue whose tip is Back behind the white ball. */
void FJadePoolTable::Cue(int32 Which, bool bSeen, const FVector2D& Tip, double Angle1, double Back, double Side2, double High2)
{
	UStaticMeshComponent* C = Cues.IsValidIndex(Which) ? Cues[Which] : nullptr;
	if (!C) return;
	C->SetVisibility(bSeen);
	if (!bSeen) return;
	constexpr double Lift = .075;
	const double DX = FMath::Cos(Angle1), DY = FMath::Sin(Angle1), SideOff = Side2 * R * .5, L = R + .006 + Back;
	const FVector P = At(Tip.X - DX * L * FMath::Cos(Lift) - DY * SideOff, Tip.Y - DY * L * FMath::Cos(Lift) + DX * SideOff, CLOTH + R + High2 * R * .5 + L * FMath::Sin(Lift));
	const FVector Along(-DX * FMath::Cos(Lift), -DY * FMath::Cos(Lift), FMath::Sin(Lift));
	C->SetRelativeLocationAndRotation(P * 100., FRotationMatrix::MakeFromYZ(Along, FVector::UpVector).ToQuat());
}

/** Lines that help to aim: to the first contact, a ring where the white ball will be, and where the two go from there. */
void FJadePoolTable::Lines(const FSight* E, bool bGood)
{
	for (int32 I = 0; I < Rays.Num(); ++I) if (Rays[I]) Rays[I]->SetVisibility(E && (I == 0 || E->Ball));
	if (Ring) Ring->SetVisibility(E != nullptr);
	if (!E || Rays.Num() < 3) return;
	const auto Put = [this](int32 I, double X, double Y, double A1, double Long1)
	{
		const FVector2D D(FMath::Cos(A1), FMath::Sin(A1));
		Rays[I]->SetRelativeLocationAndRotation(At(X + D.X * Long1 * .5, Y + D.Y * Long1 * .5, CLOTH + .0025) * 100., FRotator(0., FMath::RadiansToDegrees(A1), 0.));
		Rays[I]->SetRelativeScale3D(FVector(FMath::Max(.001, Long1), .0035, 1.));
	};
	const FBall& C = T.All.B[0];
	const double A1 = FMath::Atan2(E->Y - C.Y, E->X - C.X);
	Put(0, C.X + FMath::Cos(A1) * R, C.Y + FMath::Sin(A1) * R, A1, FMath::Max(0., E->Far - R * 2.));
	if (Ring) Ring->SetRelativeLocation(At(E->X, E->Y, CLOTH + .0025) * 100.);
	if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Rays[0]->GetMaterial(0))) M->SetVectorParameterValue(TEXT("Color"), bGood ? FLinearColor::White : FLinearColor(1.f, .14f, .10f));
	if (!E->Ball) return;
	const FBall& O = T.All.B[E->Ball];
	const double Apart = Near7(A1 - E->To);
	Put(1, O.X + FMath::Cos(E->To) * R, O.Y + FMath::Sin(E->To) * R, E->To, .22);
	Put(2, E->X, E->Y, E->To + (Apart > 0. ? 1. : -1.) * PI / 2., .16 * FMath::Abs(FMath::Sin(Apart)));
}

// ---------------------------------------------------------------- the body
void FJadePoolTable::Stand(int32 Side, const FVector2D& Is, FVector2D& At1, FVector2D& Way1) const
{
	if (Shoots(Side))
	{
		// as soon as the balls roll, the place is where the shot was made
		const double Turn1 = bRoll ? ShotAngle : Angle;
		const FVector2D C = bRoll && StrokeT < 0. ? AfterAt : FVector2D(T.All.B[0].X, T.All.B[0].Y), D(FMath::Cos(Turn1), FMath::Sin(Turn1));
		const double Far = Behind(C, Turn1);
		At1 = C - D * Far + FVector2D(D.Y, -D.X) * Gap; Way1 = D;
		return;
	}
	At1 = FVector2D(Side ? 1.80 : -1.80, Side ? -.55 : .55); Way1 = -At1;
}

/** Round the table: the next corner to walk to, when the table is in between. */
FVector2D FJadePoolTable::Way(int32 Side, const FVector2D& Is, const FVector2D& To) const { return Round2(Is, To); }

FVector2D FJadePoolTable::Round2(const FVector2D& P, const FVector2D& Q) const
{
	const auto Cut = [](const FVector2D& P1, const FVector2D& Q1)
	{
		double T0 = 0., T1 = 1.;
		for (int32 I = 0; I < 2; ++I)
		{
			const double O = P1[I], D = Q1[I] - P1[I], H = (I ? OY : OX) - .05;
			if (FMath::Abs(D) < 1e-9) { if (FMath::Abs(O) >= H) return false; continue; }
			const double A1 = (-H - O) / D, B1 = (H - O) / D;
			T0 = FMath::Max(T0, FMath::Min(A1, B1)); T1 = FMath::Min(T1, FMath::Max(A1, B1));
		}
		return T0 < T1;
	};
	if (!Cut(P, Q)) return Q;
	const FVector2D Corners[4] = { { OX * 1.02, OY * 1.02 }, { OX * 1.02, -OY * 1.02 }, { -OX * 1.02, -OY * 1.02 }, { -OX * 1.02, OY * 1.02 } };
	FVector2D Best = Q;
	double Least = 1e9;
	for (const FVector2D& C : Corners)
	{
		if (Cut(P, C)) continue;
		double F = FVector2D::Distance(P, C);
		if (!Cut(C, Q)) F += FVector2D::Distance(C, Q);
		else { double More = 9.; for (const FVector2D& E : Corners) if (E != C && !Cut(C, E) && !Cut(E, Q)) More = FMath::Min(More, FVector2D::Distance(C, E) + FVector2D::Distance(E, Q)); F += More; }
		if (F < Least && F > .06) { Least = F; Best = C; }
	}
	return Best;
}

/** Bent over the table. The movement that was recorded runs from the right hand far back to far in front. */
void FJadePoolTable::Pose(const AJadeCharacter& Who, int32 Side, FJadePose& P) const
{
	const UAnimSequence* Clip = Who.Clip(TEXT("pool_lean"));
	if (!Clip || Who.Sits.Lean < .002f) return;
	const FVector2D C = bRoll && StrokeT < 0. ? AfterAt : FVector2D(T.All.B[0].X, T.All.B[0].Y);
	const double Grip = bRoll ? (StrokeT >= 0. ? Pull : .02 + Rolled * .2) : .04 + .24 * (Charge >= 0. ? Charge : Side == Mine ? 0. : Pull);
	const double Hand = FMath::Clamp(Behind(C, bRoll ? ShotAngle : Angle) - R - Grip - 1.22, -.46, .26);
	P.Whole.Add({ Clip, Who.Sits.Lean, static_cast<float>(FMath::Clamp((Hand + .46) / .72 * 60. + 1., 0., 61.) / 60.) });
}

FString FJadePoolTable::Words() const { int32 Gone = 0; for (int32 I = 1; I < 16; ++I) Gone += T.All.B[I].bIn ? 1 : 0; return FString::Printf(TEXT(", turn %d, rolling %d, down %d, white %.3f %.3f, winner %d"), S.Turn, bRoll ? 1 : 0, Gone, T.All.B[0].X, T.All.B[0].Y, S.Winner); }

// ---------------------------------------------------------------- the camera
FJadeLens::FShot FJadePoolTable::View(double Dt)
{
	const FBall& C = T.All.B[0];
	const bool bMine = Mine >= 0 && S.Turn == Mine;
	const double Now = Time;
	FJadeLens::FShot V;
	const auto Make = [&V](int32 What, const FVector& P, const FVector& To, double Fov, double Quick, double Soft, bool bBody, double Blend = 1.1) { V.What = What; V.P = P; V.T = To; V.Fov = Fov; V.Quick = Quick; V.Soft = Soft; V.bBody = bBody; V.Blend = Blend; return V; };
	if (bOver) { const double Y = Now * .17; return Make(6, At(FMath::Cos(Y) * 2.05, FMath::Sin(Y) * 1.9, 2.02), At(0., 0., CLOTH), 50., 3., 1.8, true); }
	// once round the table before the first shot
	if (bFresh && Now < 2.4 && Charge < 0. && !bTop && !bRoll && !bChanged) { const double K = Soft7(Now / 2.4), Y = Angle + PI + (1. - K) * 1.5, Rad = Mix7(2.35, 1.75, K); return Make(1, At(FMath::Cos(Y) * Rad, FMath::Sin(Y) * Rad * .92, Mix7(2.1, 1.75, K)), At(.25 * K, 0., CLOTH), 50., 4., 2.6, false); }
	if (bMine && !bTop && S.Phase == EPhase::Place && !bRoll)
	{
		if (PlaceYaw > 1e8) PlaceYaw = C.X > .3 ? PI : 0.;
		const double F = FMath::Cos(PlaceYaw);
		return Make(2, At(-F * 1.75 + C.X * .12, C.Y * .12, 2.0), At(F * .1 + C.X * .25, C.Y * .25, CLOTH), 50., 6., 3.6, false);
	}
	if (bMine && !bTop && (My() ? Wait <= 0. : StrokeT >= 0. || Rolled < .20))
	{
		const double Y = bRoll ? ShotAngle : Angle, Q = FMath::Max(0., Charge), Back = 1.15 + .13 * Q;
		const FVector2D F = bRoll && bAfter ? AfterAt : FVector2D(C.X, C.Y);
		return Make(3, At(F.X - FMath::Cos(Y) * Back, F.Y - FMath::Sin(Y) * Back, CLOTH + .56 - .06 * Q), At(F.X + FMath::Cos(Y) * .55, F.Y + FMath::Sin(Y) * .55, CLOTH - .02), 48. - 4. * Q, 18., 3.4, false, 1.0);
	}
	// after my own shot the camera goes with the balls, low enough to look under the lamp
	if (bMine && !bTop && bOwn)
	{
		const double Y = ShotAngle, W = Soft7((Many - 1.) / 6.);
		return Make(4, At(Focus.X * .42 - FMath::Cos(Y) * 1.72, Focus.Y * .42 - FMath::Sin(Y) * 1.62, CLOTH + Mix7(.56, .63, W)), At(Focus.X * .85, Focus.Y * .85, CLOTH - .06), Mix7(42., 54., W), 2.6, 2.4, false, .8);
	}
	Watch = Mine == 1 ? -1. : 1.;
	const FVector2D F = bRoll ? Focus : FVector2D(C.X * .5, C.Y * .3);
	return Make(5, At(F.X * .30 + .10 * FMath::Sin(Now * .31), Watch * 1.95, 2.30 + .03 * FMath::Sin(Now * .47)), At(F.X * .55, F.Y * .45 - Watch * .06, CLOTH - .08), bRoll ? 47. : 50., 2.4, 2.4, true);
}
