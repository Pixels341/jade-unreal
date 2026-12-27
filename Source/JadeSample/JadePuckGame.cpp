// Air hockey as it is played in the arcade: the mallet under the hand, goals, the score board, and the puck that two computers share: it belongs to the side it is on.
#include "JadeArcade.h"
#include "JadeAnim.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

using namespace JadePuck;

namespace
{
	constexpr double ICE = AJadeArcade::Ice;
	const FLinearColor Hues[2][2] = { { FLinearColor(1.f, .03f, .27f), FLinearColor(.014f, .456f, 1.f) }, { FLinearColor(1.f, .356f, .014f), FLinearColor(.254f, .069f, 1.f) } };
	const FLinearColor Lit8[2][2] = { { FLinearColor(1.f, .37f, .66f), FLinearColor(.31f, .77f, 1.f) }, { FLinearColor(1.f, .64f, .12f), FLinearColor(.63f, .42f, 1.f) } };
	double Soft8(double X) { X = FMath::Clamp(X, 0., 1.); return X * X * (3. - 2. * X); }
	double Num8(const TArray<float>& N, int32 I, double A1, double B1) { return N.IsValidIndex(I) ? FMath::Clamp(static_cast<double>(N[I]), A1, B1) : 0.; }
}

void FJadePuckTable::Prepare()
{
	const int32 K = Number - 2;
	for (int32 I = 0; I < 2; ++I) Mallets.Add(Hall->Thing(TEXT("arc_mallet"), &Hues[K][I]));
	const FLinearColor Of = K ? FLinearColor(.205f, 1.f, .069f) : FLinearColor(1.f, .045f, .024f);
	Puck.Add(Hall->Thing(TEXT("arc_puck"), &Of));
}

void FJadePuckTable::Idle()
{
	R = FRink(); bOver = false; Off = Calm = FVector2D::ZeroVector; Note.Empty();
	Written.Empty();
	Hall->Slate(Number - 2, { MakeTuple(FString(TEXT("AIR HOCKEY")), FVector2D(.5, .5), 4.2f, Lit8[Number - 2][1]) });
	Show();
}

void FJadePuckTable::Open()
{
	R = FRink(); R.Serve(First); Mind = FMind(); bOver = false; Wait = 1.6; Off = Calm = FVector2D::ZeroVector; Due = 0.; GoalAt = -9.; Time = 0.; bDropped = false;
	Note = FString::Printf(TEXT("First to %d"), Win); Noted = -9.;
	Board(TEXT(""));
	Show();
}

void FJadePuckTable::Board(const FString& Says)
{
	const FString Key = FString::Printf(TEXT("%d:%d %s %s %s"), R.Score[0], R.Score[1], *Name(0), *Name(1), *Says);
	if (Key == Written) return;
	Written = Key;
	const int32 K = Number - 2;
	if (!Says.IsEmpty()) { Hall->Slate(K, { MakeTuple(Says, FVector2D(.5, .5), Says.Len() > 14 ? 3.2f : 4.2f, FLinearColor(1.f, .76f, .20f)) }); return; }
	Hall->Slate(K, { MakeTuple(FString::FromInt(R.Score[0]), FVector2D(.37, .5), 6.5f, Lit8[K][0]), MakeTuple(FString::FromInt(R.Score[1]), FVector2D(.63, .5), 6.5f, Lit8[K][1]), MakeTuple(FString(TEXT(":")), FVector2D(.5, .48), 5.f, FLinearColor::White),
		MakeTuple(Name(0).Left(9), FVector2D(.155, .5), 3.3f, Lit8[K][0]), MakeTuple(Name(1).Left(9), FVector2D(.845, .5), 3.3f, Lit8[K][1]) });
}

void FJadePuckTable::Turned(double Right, double Up)
{
	if (Mine < 0 || bOver) return;
	const FVector2D W = R.Want[Mine];
	const double S = Sign(Mine);
	R.Aim(Mine, W.X + Up * .00165 * S, W.Y + Right * .00165 * S);
}

void FJadePuckTable::Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt)
{
	if (Mine < 0 || bOver) return;
	Right = FMath::Clamp(Right + Spin, -1., 1.); Up = FMath::Clamp(Up + High, -1., 1.);
	if (Right == 0. && Up == 0.) return;
	const FVector2D W = R.Want[Mine];
	const double S = Sign(Mine);
	R.Aim(Mine, W.X + Up * S * Dt * 1.9, W.Y + Right * S * Dt * 1.9);
}

/** Where my mallet is, and the puck while it is mine. bOverTo: it has just been handed over. */
void FJadePuckTable::Push(bool bOverTo)
{
	const int32 Me = FMath::Max(0, Mine);
	const bool bPuck = !R.bOut && (Own() || bOverTo);
	const auto F = [](double V) { return static_cast<float>(V); };
	// mine, or both while the computer plays: side, x, y, x, y; then whether the puck comes along, the puck, and whose it is
	Send(TEXT("arc_m"), { bTwo ? F(Me) : 2.f, F(R.Want[bTwo ? Me : 0].X), F(R.Want[bTwo ? Me : 0].Y), F(R.Want[1].X), F(R.Want[1].Y), bPuck ? 1.f : 0.f, F(R.P.X), F(R.P.Y), F(R.P.VX), F(R.P.VY), F(R.Owner) });
}

void FJadePuckTable::Goal(int32 Side)
{
	const bool bDone = R.Point(Side);
	R.bOut = true; Next = Side; Wait = 1.7; bDropped = false;
	const int32 By = 1 - Side, K = Number - 2;
	const bool bOwn = By == Mine;
	GoalAt = Time; GoalSide = Side;
	Sound(TEXT("Goalhorn"), .8, 0., 0.);
	const double E = Side ? 1. : -1.;
	if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld()))
		for (int32 I = 0; I < (bDone ? 60 : 34); ++I)
		{
			const FVector Way = Hall->Spot(-E, 0., 0.) - Hall->Spot(0., 0., 0.);
			Fx->Puff(Hall->Spot(A + E * (HX - .02), B + FMath::FRandRange(-.12, .12), ICE + .03), Way.GetSafeNormal() * FMath::FRandRange(40., 190.) + FVector(FMath::FRandRange(-70., 70.), FMath::FRandRange(-70., 70.), FMath::FRandRange(60., 190.)), I % 3 ? Hues[K][By] : FLinearColor(1.f, .75f, .20f), 1.1f, .4f, FMath::FRandRange(.5f, 1.f), .9f, 5.f, -260.f, 1.2f);
		}
	if (Mine >= 0)
	{
		Hall->Lens.Shake(bOwn ? .55 : .75); Hall->Lens.Kick(4.);
		Hall->Pop(bDone ? (bOwn ? FString(TEXT("YOU WIN!")) : Name(By) + TEXT(" wins")) : FString(TEXT("GOAL!")), Lit8[K][By]);
		if (!bDone) Hall->Pop(FString::Printf(TEXT("%d : %d"), R.Score[0], R.Score[1]), Lit8[K][By], true);
		if (bOwn || bDone) Sound(TEXT("Cheer"), bDone ? .9 : .45, 0., 0.);
	}
	if (bDone)
	{
		bOver = true;
		Board(FString::Printf(TEXT("%s wins!"), *Name(By)).ToUpper());
		if (Mine >= 0) Sound(bOwn ? TEXT("Ten_win") : TEXT("Ten_lose"), .6, 0., 0.);
		Say(FString::Printf(TEXT("%s wins %d to %d."), *Name(By), R.Score[By], R.Score[Side]));
		return;
	}
	Board(TEXT(""));
	Say(FString::Printf(TEXT("Goal for %s!"), *Name(By)));
}

void FJadePuckTable::Step(double Dt)
{
	if (!bDropped && !bOver && Time > .5 && !R.bOut) { bDropped = true; if (Mine >= 0) Sound(TEXT("Puckdrop"), .8, 0., 0.); }
	if (bOver) { Show(); return; }
	if (Wait > 0.) { Wait -= Dt; if (Wait <= 0. && R.bOut) { R.Serve(Next); R.Owner = Next; Off = FVector2D::ZeroVector; Sound(TEXT("Puckdrop"), .7, 0., 0.); bDropped = true; } }
	Board(TEXT(""));                                                                     // the names change when somebody comes or goes
	for (int32 I = 0; I < 2; ++I) if (Robot(I)) Play(R, I, Dt, Mind, .5);
	// goals are counted by whoever lets them in; alone I count all of them, looking on none
	const int32 Goals = Mine < 0 ? 0 : !bTwo ? 3 : R.Owner == Mine ? 1 << Mine : 0, Hit = R.Go(Dt, Goals);
	for (const FNoise& N : R.Noise)
	{
		Sound(N.bPuck ? TEXT("Puck") : TEXT("Puckwall"), N.Power, N.X, N.Y);
		if (N.bPuck && N.Power > .35 && Mine >= 0 && N.X * Sign(Mine) < 0.) Hall->Lens.Shake(.10 + .25 * N.Power);
		if (N.Power > .2) if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld()))
			for (int32 I = 0; I < 2 + FMath::FloorToInt32(7. * N.Power); ++I) Fx->Puff(Hall->Spot(A + N.X, B + N.Y, ICE + .012), FVector(FMath::FRandRange(-90., 90.), FMath::FRandRange(-90., 90.), FMath::FRandRange(15., 90.)) * (.4 + N.Power), I % 2 ? FLinearColor(1.f, .32f, .14f) : FLinearColor::White, .7f, .2f, .32f, .9f, 4.f, -300.f, 1.5f);
	}
	R.Noise.Reset();
	if (Hit >= 0) { Goal(Hit); Send(TEXT("arc_goal"), { static_cast<float>(Hit) }); }
	if (bTwo && Mine >= 0 && R.Owner == Mine && !R.bOut && R.P.X * Sign(Mine) > .03) { R.Owner = 1 - Mine; Push(true); }
	if (Own() && !R.bOut && R.Idle > 4.) { R.Serve(R.P.X < 0. ? 0 : 1); Push(true); }
	if ((Due -= Dt) <= 0. && Mine >= 0) { Due = 1. / 30.; Push(false); }
	Off *= FMath::Exp(-Dt * 14.);
	Show();
	Hall->Hum(0, .20, At(0., 0., 1.));
	if (const double V = R.bOut ? 0. : FMath::Sqrt(R.P.VX * R.P.VX + R.P.VY * R.P.VY); V > .15)
	{
		Hall->Hum(1, FMath::Min(.30, V * .055), At(R.P.X, R.P.Y, 1.), .7 + V * .10);
		if (V > 1.1) if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld())) Fx->Puff(Hall->Spot(A + R.P.X + Off.X, B + R.P.Y + Off.Y, ICE + .010), FVector::ZeroVector, Number == 2 ? FLinearColor(1.f, .10f, .03f) : FLinearColor(.2f, 1.f, .07f), 3.4f, -2.f, .16f, .30f * static_cast<float>(FMath::Min(1., (V - 1.1) / 3.)), 3.f);
	}
}

void FJadePuckTable::Hear(const FString& What, const TArray<float>& N)
{
	if (What == TEXT("arc_m") && N.Num() >= 13)
	{
		const int32 Which = FMath::RoundToInt32(Num8(N, 2, 0., 2.));
		if (Which == 2) { if (Mine >= 0) return; R.Aim(0, Num8(N, 3, -2., 2.), Num8(N, 4, -1., 1.)); R.Aim(1, Num8(N, 5, -2., 2.), Num8(N, 6, -1., 1.)); }
		else { if (Which == Mine) return; R.Aim(Which, Num8(N, 3, -2., 2.), Num8(N, 4, -1., 1.)); }
		if (bOver) return;
		const int32 To = N[12] > .5f ? 1 : 0;
		if (N[7] > .5f && (Mine < 0 || R.Owner != Mine || To == Mine))
		{
			const double X = Num8(N, 8, -1.2, 1.2), Y = Num8(N, 9, -.6, .6), VX = Num8(N, 10, -9., 9.), VY = Num8(N, 11, -9., 9.), Late = .03, WX = R.P.X + Off.X, WY = R.P.Y + Off.Y;
			if (R.bOut) { if (Wait > .4) return; R.bOut = false; Wait = 0.; }
			R.P.X = FMath::Clamp(X + VX * Late, -HX + JadePuck::Puck, HX - JadePuck::Puck); R.P.Y = FMath::Clamp(Y + VY * Late, -HY + JadePuck::Puck, HY - JadePuck::Puck); R.P.VX = VX; R.P.VY = VY;
			Off = FVector2D(FMath::Clamp(WX - R.P.X, -.3, .3), FMath::Clamp(WY - R.P.Y, -.3, .3));
			R.Owner = To;
		}
	}
	else if (What == TEXT("arc_goal") && N.Num() >= 3 && !bOver) { const int32 Side = N[2] > .5f ? 1 : 0; Goal(Side); R.Owner = Side; }
	else if (What == TEXT("arc_now") && N.Num() >= 5 && Mine < 0) { R.Score[0] = FMath::RoundToInt32(Num8(N, 3, 0., 7.)); R.Score[1] = FMath::RoundToInt32(Num8(N, 4, 0., 7.)); Board(TEXT("")); }
}

void FJadePuckTable::Tell() { Send(TEXT("arc_now"), { static_cast<float>(First), static_cast<float>(R.Score[0]), static_cast<float>(R.Score[1]) }); }

void FJadePuckTable::Show()
{
	for (int32 I = 0; I < 2; ++I) if (Mallets.IsValidIndex(I) && Mallets[I]) Mallets[I]->SetRelativeLocation(At(R.M[I].X, R.M[I].Y, ICE + .002) * 100.);
	if (Puck.IsEmpty() || !Puck[0]) return;
	Puck[0]->SetVisibility(!R.bOut);
	Puck[0]->SetRelativeLocation(At(R.P.X + Off.X, R.P.Y + Off.Y, ICE + .003) * 100.);
}

void FJadePuckTable::Stand(int32 Side, const FVector2D& Is, FVector2D& At1, FVector2D& Way1) const
{
	const double S = Sign(Side);
	At1 = FVector2D(-S * (HX + .27), R.M[Side].Y * .30 - S * .10);   // the mallet lies a little to the right of the body
	Way1 = FVector2D(S, 0.);
}

/** The recorded movements reach from close by to far out, one each for the right, the middle and the left. */
void FJadePuckTable::Pose(const AJadeCharacter& Who, int32 Side, FJadePose& P) const
{
	const double S = Sign(Side), Far = FMath::Clamp((HX + R.M[Side].X * S - .10) / .72, 0., 1.), Aside = FMath::Clamp(R.M[Side].Y * S / .5, -1., 1.);
	const float Time1 = static_cast<float>((Far * 60. + 1.) / 60.);
	const auto Add = [&](const TCHAR* Name, double W) { if (const UAnimSequence* Clip = Who.Clip(Name); Clip && W > .002) P.Whole.Add({ Clip, static_cast<float>(W) * Who.Sits.Lean, Time1 }); };
	Add(TEXT("ice_right"), FMath::Max(0., Aside)); Add(TEXT("ice_mid"), 1. - FMath::Abs(Aside)); Add(TEXT("ice_left"), FMath::Max(0., -Aside));
}

FString FJadePuckTable::Words() const { return FString::Printf(TEXT(", %d:%d, puck %.2f %.2f, owner %d"), R.Score[0], R.Score[1], R.P.X, R.P.Y, R.Owner); }

FJadeLens::FShot FJadePuckTable::View(double Dt)
{
	const double S = Sign(FMath::Max(0, Mine)), Since = Time - GoalAt;
	FJadeLens::FShot V;
	const auto Make = [&V](int32 What, const FVector& P, const FVector& To, double Fov, double Quick, double Soft, bool bBody, double Blend) { V.What = What; V.P = P; V.T = To; V.Fov = Fov; V.Quick = Quick; V.Soft = Soft; V.bBody = bBody; V.Blend = Blend; return V; };
	if (bOver && Since > 1.4) { const double Y = (S > 0. ? PI : 0.) + (Since - 1.4) * .22; return Make(10, At(FMath::Cos(Y) * 2.0, FMath::Sin(Y) * 1.75, 2.10), At(0., 0., ICE - .05), 52., 3., 1.8, true, 1.1); }
	// a goal: closer to where the puck went in, and back for the next one
	if (Since < 1.05)
	{
		const double E = GoalSide ? 1. : -1.;
		return E == S ? Make(11, At(-S * .30, R.P.Y * .3, 1.62), At(E * (HX - .06), 0., ICE), 46., 4.5, 4.6, false, .5) : Make(12, At(-S * (HX + .30), 0., 1.98), At(E * (HX - .22), 0., ICE), 50., 4.5, 4.6, false, .5);
	}
	const FVector2D Goal1 = R.bOut ? FVector2D::ZeroVector : FVector2D(FMath::Clamp(R.P.X, -HX, HX), FMath::Clamp(R.P.Y, -HY, HY));
	Calm += (Goal1 - Calm) * (1. - FMath::Exp(-Dt * 3.));
	return Make(13, At(-S * (HX + .52), R.M[FMath::Max(0, Mine)].Y * .16 + Calm.Y * .10, 2.12), At(-S * .10 + Calm.X * .10, Calm.Y * .16, ICE), 60., 5., 3.4, false, 1.0);
}
