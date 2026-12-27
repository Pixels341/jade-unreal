// The two basketball machines: 45 seconds, two points for a basket and three in the last fifteen seconds. Two players throw side by side against each other.
#include "JadeArcade.h"
#include "JadeAnim.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

using namespace JadeHoop;

namespace
{
	double Soft12(double X) { X = FMath::Clamp(X, 0., 1.); return X * X * (3. - 2. * X); }
	double Mix12(double A, double B, double K) { return A + (B - A) * K; }
	double Num12(const TArray<float>& N, int32 I, double A, double B) { return N.IsValidIndex(I) ? FMath::Clamp(static_cast<double>(N[I]), A, B) : 0.; }
	const FLinearColor Fire12(1.f, .42f, .10f), Gold12(1.f, .82f, .24f), Mint12(.49f, 1.f, .60f), Lilac12(.72f, .70f, 1.f), Red12(1.f, .31f, .37f), Dark12(.004f, .003f, .01f);
}

void FJadeHoopTable::Prepare()
{
	for (int32 K = 0; K < 2; ++K)
	{
		for (int32 I = 0; I < 6; ++I) Balls[K].Add(Hall->Thing(TEXT("arc_hoop")));
		Slates1[K] = Hall->Board(512, 180, 1.16, .408, { MakeTuple(FVector(A + 2.304, B + Mid(K), JadeHall::Floor + 3.05), FVector(-1., 0., 0.), FVector(0., 0., 1.)) });
		Nets[K] = Hall->Bare(FLinearColor(.86f, .84f, .92f));
		if (Nets[K]) Nets[K]->SetRelativeLocation(FVector(A + RimZ, B + Mid(K), JadeHall::Floor + RimY - .005) * 100.);
		Rings[K] = Hall->Circle(RimR + .022, .034);
		if (Rings[K]) { Rings[K]->SetRelativeLocation(FVector(A + RimZ, B + Mid(K), JadeHall::Floor + RimY + .014) * 100.); Rings[K]->SetVisibility(false); }
		Net(K, 0.);
	}
}

/** Twelve cords one way and twelve the other. A ball that falls through pulls the net wide and down, and it swings out; a hit on the ring makes it tremble. */
void FJadeHoopTable::Net(int32 K, double Dt)
{
	const bool bStill = NetT[K] > 3. && HitT[K] > 2.;
	NetT[K] += Dt; HitT[K] += Dt;
	const double Was = Glow[K];
	Glow[K] = FMath::Max(0., Glow[K] - Dt * 1.5);
	if (Rings[K] && (Was > 0. || Rings[K]->IsVisible()))
	{
		Rings[K]->SetVisibility(Glow[K] > .02);
		if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Rings[K]->GetMaterial(0))) M->SetVectorParameterValue(TEXT("Color"), GlowOf[K] * static_cast<float>(FMath::Pow(Glow[K], 1.5) * 1.6));
	}
	if (!Nets[K] || (bStill && Dt > 0.)) return;
	const double T1 = NetT[K], H1 = HitT[K], Flick = T1 < 3. ? FMath::Exp(-T1 * 4.2) * FMath::Sin(FMath::Max(0., T1 - .07) * 17.) : 0., Wag = T1 < 3. ? FMath::Exp(-T1 * 2.6) * FMath::Sin(T1 * 9.5) * .055 : 0., Tap1 = H1 < 2. ? FMath::Exp(-H1 * 5.) * FMath::Sin(H1 * 22.) * .018 : 0.;
	const double Wide = T1 < .22 ? .42 * FMath::Sin(PI * T1 / .22) : -.16 * Flick, Long = T1 < .07 ? -.35 * T1 / .07 : Flick, SX = Wag * NetSide[K] + Tap1, SY = Wag * .6 - Tap1 * .7;
	TArray<FVector> V, Out; TArray<int32> F; TArray<FVector2D> UV;
	constexpr int32 Parts = 6, Edges = 4;
	for (int32 J = 0; J < 12; ++J)
		for (const double G : { -1., 1. })
			for (int32 N = 0; N <= Parts; ++N)
			{
				const double Q = N / static_cast<double>(Parts), U = J * PI / 6. + G * Q * .52, Rad = (.193 - .085 * Q) * (1. + Wide * FMath::Sin(PI * FMath::Min(1., Q * 1.15)) - Wide * .25 * Q * Q);
				const FVector P(Rad * FMath::Cos(U) + SY * Q * Q, Rad * FMath::Sin(U) + SX * Q * Q, -.30 * Q + Long * Q * Q * .17);
				for (int32 S = 0; S < Edges; ++S) { const double W = S * 2. * PI / Edges; const FVector D(FMath::Cos(W), FMath::Sin(W), 0.); V.Add((P + D * .0034) * 100.); Out.Add(D); UV.Add(FVector2D(.5, .5)); }
				if (N) { const int32 E = V.Num() - Edges; for (int32 S = 0; S < Edges; ++S) { const int32 A1 = E - Edges + S, B1 = E - Edges + (S + 1) % Edges, C1 = E + S, D1 = E + (S + 1) % Edges; F.Append({ A1, B1, C1, B1, D1, C1, A1, C1, B1, B1, C1, D1 }); } }
			}
	if (Nets[K]->GetNumSections() == 0) Nets[K]->CreateMeshSection_LinearColor(0, V, F, Out, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	else Nets[K]->UpdateMeshSection_LinearColor(0, V, Out, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>());
}

/** Which machines somebody stands at. */
bool FJadeHoopTable::Uses(int32 K) const { return bUsed && Hall->At(Number, K) != nullptr; }

void FJadeHoopTable::Open()
{
	for (FRound& Each : R) Each = FRound();
	Time = 0.; Wait = 3.4; Charge = -1.; Rise = 1.; Aside = 0.; ThrowT[0] = ThrowT[1] = 9.; bOver = false; Note.Empty(); Beat = 99; bRang = bWarm = bTold = false; bFinal[0] = bFinal[1] = false; Late = 0.; Seen[0] = Seen[1] = -1.;
	Written[0].Empty(); Written[1].Empty();
	if (Mine >= 0) Sound(TEXT("Arc_coin"), .6, 1., Mid(Mine));
	Show();
}

void FJadeHoopTable::Idle()
{
	for (FRound& Each : R) Each = FRound();
	bOver = false; Note.Empty(); Charge = -1.; ThrowT[0] = ThrowT[1] = 9.;
	Written[0].Empty(); Written[1].Empty();
	Board(0); Board(1);
	Show();
}

// ---------------------------------------------------------------- the hands
void FJadeHoopTable::Turned(double Right, double Up) { if (!bOver && Mine >= 0) Aside = FMath::Clamp(Aside - Right * .0006, -.24, .24); }
void FJadeHoopTable::Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) { if (!bOver && Mine >= 0) Aside = FMath::Clamp(Aside - FMath::Clamp(Right + Spin, -1., 1.) * Dt * (bFine ? .08 : .22), -.24, .24); }
void FJadeHoopTable::Press() { if (Mine >= 0 && !bOver && Wait <= 0. && R[Mine].Left > 0.) { Charge = 0.; Rise = 1.; } }

void FJadeHoopTable::Release()
{
	if (Charge < 0. || Mine < 0) return;
	const double P = Charge;
	Charge = -1.;
	if (P < .08 || !R[Mine].Throw(static_cast<float>(Aside), static_cast<float>(P))) return;
	ThrowT[Mine] = 0.;
	Sound(TEXT("Hoop_throw"), .5, 0., Mid(Mine));
	Send(TEXT("arc_toss"), { static_cast<float>(Mine), static_cast<float>(Aside), static_cast<float>(P) });
}

void FJadeHoopTable::Hear(const FString& What, const TArray<float>& N)
{
	const int32 K = FMath::RoundToInt32(Num12(N, 2, 0., 1.));
	if (K == Mine) return;
	FRound& Of = R[K];
	if (What == TEXT("arc_toss") && N.Num() >= 5) { Of.Ready = FMath::Max(1, Of.Ready); if (Of.Left <= 0.) Of.Left = .01; if (Of.Throw(Num12(N, 3, -.3, .3), Num12(N, 4, 0., 1.))) ThrowT[K] = 0.; }
	else if (What == TEXT("arc_hits") && N.Num() >= 7)
	{
		const int32 Was = Of.Score;
		Of.Score = FMath::RoundToInt32(Num12(N, 3, 0., 9999.)); Of.Streak = FMath::RoundToInt32(Num12(N, 5, 0., 999.));
		if (Of.Score > Was) Scored(K, Of.Score - Was > 2, false);
		if (Mine < 0) { Of.Left = Num12(N, 4, 0., JadeHoop::Time); Wait = 0.; }
		if (N[6] > .5f) bFinal[K] = true;
	}
}

// ---------------------------------------------------------------- what happens
/** A basket on machine K: the net, the light, and what the player hears for several in a row. */
void FJadeHoopTable::Scored(int32 K, bool bHot, bool bClean)
{
	const int32 Row = R[K].Streak;
	NetT[K] = 0.; NetSide[K] = FMath::RandBool() ? 1. : -1.; Glow[K] = 1.; GlowOf[K] = Row > 2 ? Fire12 : bHot ? Gold12 : Mint12;
	Sound(Row > 1 ? *FString::Printf(TEXT("Hoop_row%d"), FMath::Min(6, Row)) : TEXT("Hoop_score"), Row > 1 ? .45 : .35, 1.5, Mid(K));
	if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld()))
		for (int32 I = 0; I < (Row > 2 ? 26 : 12); ++I) Fx->Puff(Hall->Spot(A + RimZ + FMath::FRandRange(-.15, .15), B + Mid(K) + FMath::FRandRange(-.15, .15), JadeHall::Floor + RimY - .12), FVector(FMath::FRandRange(-60., 60.), FMath::FRandRange(-60., 60.), FMath::FRandRange(-60., 90.)), Row > 2 ? Fire12 : bHot ? Gold12 : FLinearColor::White, 1.1f, .3f, FMath::FRandRange(.3f, .6f), .8f, 4.f, -200.f, 1.4f);
	if (K != Mine) return;
	Hall->Lens.Kick(2.2);
	const FLinearColor C = Row > 2 ? Fire12 : bHot ? Gold12 : Mint12;
	Hall->Pop(FString::Printf(TEXT("+%d"), bHot ? 3 : 2), C, true);
	if (Row == 3) { Hall->Pop(TEXT("ON FIRE!"), Fire12); Sound(TEXT("Cheer"), .5, 0., Mid(K)); }
	else if (Row > 3 && Row % 3 == 0) Hall->Pop(FString::Printf(TEXT("%d IN A ROW!"), Row), Fire12);
	else if (bClean && Row < 3) Hall->Pop(TEXT("SWISH!"), C);
}

void FJadeHoopTable::Step(double Dt)
{
	const int32 Me = Mine;
	for (double& Each : ThrowT) Each += Dt;
	if (Wait > 0.)
	{
		const int32 Was = FMath::CeilToInt32(Wait);
		Wait -= Dt;
		if (const int32 Now1 = FMath::CeilToInt32(Wait); Now1 != Was && Now1 < 3 && Me >= 0) Sound(Now1 > 0 ? TEXT("Hoop_beep") : TEXT("Hoop_go"), .5, 1.5, Mid(Me));
	}
	if (Charge >= 0.) { Charge += Rise * Dt * 1.05; if (Charge >= 1.) { Charge = 1.; Rise = -1.; } else if (Charge <= 0.) { Charge = .001; Rise = 1.; } }
	Turning = FMath::Fmod(Turning + Dt * 9., 2. * PI);
	for (int32 K = 0; K < 2; ++K)
	{
		Net(K, Dt);
		if (!Uses(K)) { Board(K); continue; }
		FRound& Of = R[K];
		const bool bOwn = K == Me;
		if (Wait <= 0.) Of.Go(Dt, bOwn);
		for (const FNoise& N : Of.Noise)
		{
			static const TCHAR* const Names[] = { TEXT("Hoop_rim"), TEXT("Hoop_board"), TEXT("Hoop_swish"), TEXT("Hoop_bounce"), TEXT("Hoop_cold") };
			Sound(Names[static_cast<int32>(N.What)], N.Power * .9, 2.0, Mid(K));
			if (N.What == ENoise::Rim) { HitT[K] = 0.; if (Glow[K] < .5) { Glow[K] = FMath::Max(Glow[K], .18 + .35 * N.Power); GlowOf[K] = Fire12; } }
			if (bOwn && (N.What == ENoise::Rim || N.What == ENoise::Board)) Hall->Lens.Shake(.08 + .16 * N.Power);
		}
		Of.Noise.Reset();
		if (bOwn)
		{
			if (Of.Left <= 0. && !bRang) { bRang = true; Charge = -1.; Sound(TEXT("Hoop_buzz"), .7, 1.5, Mid(K)); }
			if (!bWarm && Of.IsHot() && Of.Left > 0. && Wait <= 0.) { bWarm = true; Sound(TEXT("Hoop_hot"), .7, 1.5, Mid(K)); Hall->Pop(TEXT("TRIPLE TIME!"), Gold12); }
			if (Of.Left > 0. && Of.Left < 5.02) if (const int32 N = FMath::CeilToInt32(Of.Left); N != Beat) { Beat = N; Sound(TEXT("Hoop_beep"), .30, 1.5, Mid(K)); }
		}
		const auto Tells = [&](bool bLast) { Send(TEXT("arc_hits"), { static_cast<float>(K), static_cast<float>(Of.Score), static_cast<float>(Of.Left), static_cast<float>(Of.Streak), bLast ? 1.f : 0.f }); };
		if (Of.bMade) { Of.bMade = false; Scored(K, Of.IsHot(), Of.bClean); Tells(false); }
		if (Of.Streak > 2) if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld())) for (const FToss& Each : Of.Air) if (!Each.bIn && Each.T > .04) Fx->Puff(Hall->Spot(Is1(K, Each.P).X, Is1(K, Each.P).Y, Is1(K, Each.P).Z), FVector(0., 0., 45.), FMath::RandBool() ? Fire12 : Gold12, 7.f, -9.f, .30f, .75f, 4.f);
		if (bOwn && Of.Over() && !bTold) { bTold = bFinal[K] = true; Tells(true); }
		Board(K);
	}
	if (Me >= 0 && !bOver && R[Me].Over())
	{
		const FRound& Other = R[1 - Me];
		if (!bTwo || bFinal[1 - Me] || (Other.Over() && (Late += Dt) > 3.))
		{
			bOver = true; Ended = Time;
			const int32 P = R[Me].Score, Q = Other.Score, Was = AJadeArcade::Record(TEXT("Hoops"), P);
			const bool bWon = !bTwo || P >= Q, bBest = P > Was && Was;
			Note = bTwo ? (P == Q ? FString::Printf(TEXT("A tie, %d each!"), P) : P > Q ? FString::Printf(TEXT("You win %d to %d!"), P, Q) : FString::Printf(TEXT("%s wins %d to %d."), *Name(1 - Me), Q, P)) : bBest ? FString::Printf(TEXT("%d points, a new record!"), P) : FString::Printf(TEXT("%d points%s"), P, Was ? *FString::Printf(TEXT(". Record %d"), FMath::Max(P, Was)) : TEXT(""));
			Sound(bWon ? TEXT("Ten_win") : TEXT("Ten_lose"), .6, 0., Mid(Me));
			if (bWon) { Sound(TEXT("Cheer"), .7, 0., Mid(Me)); Hall->Confetti(FVector(A + .9, B + Mid(Me), JadeHall::Floor + 2.6), 60, .8); }
			Hall->Pop(bTwo ? (P == Q ? FString(TEXT("A TIE!")) : P > Q ? FString(TEXT("YOU WIN!")) : Name(1 - Me) + TEXT(" wins")) : bBest ? FString(TEXT("NEW RECORD!")) : FString::Printf(TEXT("%d POINTS"), P), Gold12);
		}
	}
	else if (Me < 0 && (!Uses(0) || R[0].Over()) && (!Uses(1) || R[1].Over())) bOver = true;
	Show();
}

/** A place on machine K, in the frame of the hall. */
FVector FJadeHoopTable::Is1(int32 K, const FVector& P) const { return FVector(A + P.Z, B + Mid(K) - P.X, JadeHall::Floor + P.Y); }

/** How high the ball is held, 0 before the chest to 1 over the head. */
double FJadeHoopTable::Hold(int32 K) const { return K == Mine && Charge >= 0. ? Soft12(.35 + Charge * 2.) : Soft12((ThrowT[K] - .30) * 4.) * .35; }

void FJadeHoopTable::Show()
{
	for (int32 K = 0; K < 2; ++K)
	{
		const FRound& Of = R[K];
		const bool bHand = Uses(K) && !bOver && Of.Ready >= 1 && ThrowT[K] > .30 && (K == Mine ? Of.Left > 0. : true);
		int32 N = 0;
		const auto Put = [&](const FVector& P, double Turn1) { if (!Balls[K].IsValidIndex(N) || !Balls[K][N]) { ++N; return; } Balls[K][N]->SetVisibility(true); Balls[K][N]->SetRelativeLocationAndRotation(Is1(K, P) * 100., FRotator(FMath::RadiansToDegrees(Turn1), 90., 0.)); ++N; };
		for (const FToss& Each : Of.Air) Put(Each.P, Turning + N);
		for (const FHome& Each : Of.Back) Put(Slope(Each), -Turning + N);
		if (bHand) { const double H = Hold(K); Put(FVector(0., Mix12(1.28, 1.60, H), JadeHoop::Off + Mix12(.34, .27, H)), 1.); }
		const int32 Lie = FMath::Min(3, Of.Ready - (bHand ? 1 : 0));
		for (int32 I = 0; I < Lie && N < 6; ++I) Put(FVector((I - 1) * .21, .90 + JadeHoop::Ball + .03, .50), I * 1.3);
		for (; N < Balls[K].Num(); ++N) if (Balls[K][N]) Balls[K][N]->SetVisibility(false);
	}
}

void FJadeHoopTable::Board(int32 K)
{
	const FRound& Of = R[K];
	const bool bOn = Uses(K), bBlink = bOn && Of.IsHot() && Of.Left > 0. && Wait <= 0. && FMath::Fmod(Of.Left * 2., 2.) < 1.;
	const FString Says = !bOn ? FString() : Wait > 0. ? (Wait > 3. ? FString(TEXT("READY")) : FString::FromInt(FMath::CeilToInt32(Wait))) : Of.Over() ? FString::Printf(TEXT("%d POINTS"), Of.Score) : FString();
	const int32 Left1 = FMath::CeilToInt32(Of.Left);
	const FString Key = bOn ? FString::Printf(TEXT("%s %d %d %d %d %s"), *Name(K), Of.Score, Left1, bBlink ? 1 : 0, Of.Streak, *Says) : FString(TEXT("free"));
	if (Key == Written[K]) return;
	Written[K] = Key;
	Hall->Draw(Slates1[K], [&](UCanvas& C, double W, double H)
	{
		if (!bOn) { AJadeArcade::Word(C, TEXT("HOOPS"), W * .5, 66., 96., Fire12); AJadeArcade::Word(C, TEXT("PRESS E TO PLAY"), W * .5, 138., 40., FLinearColor(.21f, .75f, 1.f)); return; }
		AJadeArcade::Word(C, Name(K), W * .5, 26., 34., Lilac12);
		if (!Says.IsEmpty()) { AJadeArcade::Word(C, Says, W * .5, 108., Says.Len() > 7 ? 70. : 104., Gold12); return; }
		AJadeArcade::Word(C, TEXT("SCORE"), W * .25, 60., 28., Lilac12); AJadeArcade::Word(C, TEXT("TIME"), W * .75, 60., 28., Lilac12);
		if (bBlink) { AJadeArcade::Box(C, 0., 0., W, 8., Red12); AJadeArcade::Box(C, 0., H - 8., W, 8., Red12); AJadeArcade::Box(C, 0., 0., 8., H, Red12); AJadeArcade::Box(C, W - 8., 0., 8., H, Red12); }
		if (Of.IsHot()) AJadeArcade::Word(C, TEXT("x3"), W * .5, 116., 60., Gold12);
		AJadeArcade::Word(C, FString::FromInt(Of.Score), W * .25, 124., 104., Of.Streak > 2 ? Fire12 : FLinearColor(1.f, .60f, .29f));
		AJadeArcade::Word(C, FString::FromInt(Left1), W * .75, 124., 104., Of.IsHot() ? Red12 : Mint12);
	});
}

FString FJadeHoopTable::Words() const { return FString::Printf(TEXT(", points %d and %d, time left %.1f and %.1f, waits %.1f"), R[0].Score, R[1].Score, R[0].Left, R[1].Left, FMath::Max(0., Wait)); }

// ---------------------------------------------------------------- the body and the camera
void FJadeHoopTable::Stand(int32 Side, const FVector2D& Is, FVector2D& At1, FVector2D& Way1) const { At1 = FVector2D(JadeHoop::Off, Mid(Side)); Way1 = FVector2D(1., 0.); }

void FJadeHoopTable::Pose(const AJadeCharacter& Who, int32 Side, FJadePose& P) const
{
	const auto Add = [&](const TCHAR* Name1, double At1, double W) { if (const UAnimSequence* Clip = Who.Clip(Name1); Clip && W * Who.Sits.Lean > .002) P.Whole.Add({ Clip, static_cast<float>(W) * Who.Sits.Lean, static_cast<float>(FMath::Clamp(At1, 0., Clip->GetPlayLength() - .001)) }); };
	const double T1 = ThrowT[Side], Back = Soft12((T1 - .42) / .2);
	if (T1 < .62) Add(TEXT("hoop_throw"), T1, 1. - Back);
	Add(TEXT("hoop_aim"), Side == Mine && Charge > 0. ? Charge * .5 : 0., T1 < .62 ? Back : 1.);
}

FJadeLens::FShot FJadeHoopTable::View(double Dt)
{
	const int32 K = FMath::Max(0, Mine);
	const double Q = FMath::Max(0., Charge), BM = B + Mid(K), Z0 = JadeHall::Floor;
	FJadeLens::FShot V;
	if (bOver && Time - Ended > .9) { V.What = 60; V.P = FVector(A - 1.75, BM + .55 + .25 * FMath::Sin(Time * .3), Z0 + 1.95); V.T = FVector(A + 2.0, BM, Z0 + 2.35); V.Fov = 52.; V.Quick = 3.; V.Soft = 2.; return V; }
	V.bHead = false;
	if (Wait > 1.5) { V.What = 61; V.P = FVector(A + .55, BM + .10, Z0 + 1.72); V.T = FVector(A + 2.25, BM, Z0 + 2.35); V.Fov = 52.; V.Quick = 4.; V.Soft = 2.8; return V; }
	// the eyes go up with the ball and come down again
	double Up = 0.;
	for (const FToss& Each : R[K].Air) if (!Each.bIn && Each.T > .06 && Each.P.Z < RimZ) Up = FMath::Max(Up, FMath::Clamp((Each.P.Y - 1.75) * .22, 0., .24));
	V.What = 62; V.P = FVector(A + JadeHoop::Off - .16 - .05 * Q, BM, Z0 + 1.93 - .03 * Q); V.T = FVector(A + 2.2, BM - Aside * .8, Z0 + 1.90 + Up); V.Fov = 57. - 4. * Q; V.Quick = 9.; V.Soft = 3.4; V.Blend = .9;
	return V;
}
