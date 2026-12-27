// Bowling as it is played in the arcade: the run-up, the ball on its way, the pins, the machine that sets them up, the score sheet over the lane, and the camera of a film.
// Both computers work the throw out by themselves; which pins stand afterwards is said by whoever threw.
#include "JadeArcade.h"
#include "JadeAnim.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

using namespace JadeBowl;

namespace
{
	constexpr double From = -2.05, Near10 = -.42, Let = 1.0, End10 = 1.9;       // where the bowler starts, stops, when the ball leaves the hand, and when the pose is over
	constexpr double TurnTo = 15.0, SlowFrom = 16.3, Pace10 = .27;               // where the camera turns to the pins, where time holds its breath
	double Soft10(double X) { X = FMath::Clamp(X, 0., 1.); return X * X * (3. - 2. * X); }
	double Mix10(double A, double B, double K) { return A + (B - A) * K; }
	double Num10(const TArray<float>& N, int32 I, double A, double B) { return N.IsValidIndex(I) ? FMath::Clamp(static_cast<double>(N[I]), A, B) : 0.; }
	/** The bowler's body while running up: time, height of the hips, how far they are forward, lean of the hips and of the chest, the angle of the arm from straight down. */
	constexpr double Body[][6] = { { 0., .935, 0., .04, .15, 1.2 }, { .26, .935, 0., .10, .30, 1.0 }, { .46, .92, 0., .15, .42, .05 }, { .68, .90, 0., .35, .75, -1.0 }, { .80, .79, .02, .55, 1.05, -.68 }, { .92, .62, .04, .75, 1.25, -.10 }, { Let, .54, .04, .85, 1.33, .16 }, { 1.22, .54, .04, .80, 1.20, 1.45 }, { 1.5, .64, .03, .50, .85, 2.2 }, { End10, .935, 0., .04, .12, 2.0 } };
	double Along(double T, int32 J)
	{
		constexpr int32 N = UE_ARRAY_COUNT(Body);
		int32 I = 0;
		while (I < N - 2 && T > Body[I + 1][0]) ++I;
		const double* A = Body[I]; const double* B = Body[I + 1]; const double* Z = Body[FMath::Max(0, I - 1)]; const double* Y = Body[FMath::Min(N - 1, I + 2)];
		const double K = FMath::Clamp((T - A[0]) / (B[0] - A[0]), 0., 1.), H = B[0] - A[0], M0 = (B[J] - Z[J]) / FMath::Max(1e-6, B[0] - Z[0]) * H, M1 = (Y[J] - A[J]) / FMath::Max(1e-6, Y[0] - A[0]) * H, K2 = K * K, K3 = K2 * K;
		return (2. * K3 - 3. * K2 + 1.) * A[J] + (K3 - 2. * K2 + K) * M0 + (3. * K2 - 2. * K3) * B[J] + (K3 - K2) * M1;
	}
	/** How fast time goes: it holds its breath just before the pins, and the hit itself comes at full speed. */
	double Pace11(double Z, bool bHit) { return bHit || Z > 19.1 ? 1. : 1. - .60 * Soft10((Z - SlowFrom) / .6); }
	/** How hard a hit was, as one of three takes, and how loud. */
	int32 Hand10(double V, const double (&At)[3], double& Loud) { Loud = FMath::Min(1.25, FMath::Max(.05, FMath::Pow(V / At[2], .8))); return V < At[0] ? 0 : V < At[1] ? 1 : 2; }
	const FLinearColor Pink10(1.f, .31f, .64f), Blue10(.22f, .84f, 1.f), Gold10(1.f, .82f, .24f), Dusk10(.56f, .55f, 1.f);
	FLinearColor Of10(uint8 R, uint8 G, uint8 B, float A = 1.f) { FLinearColor C = FLinearColor(FColor(R, G, B)); C.A = A; return C; }
}

double FJadeBowlTable::AJadeArcadeFloor() { return JadeHall::Floor; }
const TCHAR* FJadeBowlTable::Title() const { static const TCHAR* const Names[] = { TEXT("Bowling, lane 1"), TEXT("Bowling, lane 2"), TEXT("Bowling, lane 3"), TEXT("Bowling, lane 4") }; return Names[FMath::Clamp(Which(), 0, 3)]; }

// ---------------------------------------------------------------- what stands there
void FJadeBowlTable::Prepare()
{
	for (int32 I = 0; I < 10; ++I) Pins.Add(Hall->Thing(TEXT("arc_pin")));
	Ball.Add(Hall->Thing(TEXT("arc_bowl"))); Rest.Add(Hall->Thing(TEXT("arc_bowl"))); Bar.Add(Hall->Thing(TEXT("arc_bar")));
	for (int32 I = 0; I < 16; ++I) Dots.Add(Hall->Circle(.042, .0415));
	for (UProceduralMeshComponent* D : Dots) if (UMaterialInstanceDynamic* M = D ? Cast<UMaterialInstanceDynamic>(D->GetMaterial(0)) : nullptr) M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .87f, .07f));
	for (int32 I = 0; I < 2; ++I) Rails.Add(Hall->Pipe(.036, 18.6));
	// the sheet hangs over the lane and leans towards the bowler
	const double S = FMath::Sin(.16), C = FMath::Cos(.16);
	Slate = Hall->Board(1024, 538, 1.57, .826, { MakeTuple(FVector(A, B - 1.5 + .013, 3.10 + .012 * S), FVector(0., C, -S), FVector(0., S, C)) });
	Skin = Which();
	Dress(Skin);
}

void FJadeBowlTable::Dress(int32 Look1)
{
	UTexture* Map = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Jade/Pictures/A_bowl%d.A_bowl%d"), Look1, Look1));
	for (UStaticMeshComponent* C : { Ball[0], Rest[0] }) if (UMaterialInstanceDynamic* M = C && Map ? C->CreateDynamicMaterialInstance(0) : nullptr) M->SetTextureParameterValue(TEXT("Map"), Map);
}

void FJadeBowlTable::Calmly() { Re.Reset(); bSoon = false; Mood = Did = EDid::None; }

void FJadeBowlTable::Open()
{
	for (TArray<int32>& R : Rolls) R.Reset();
	Turn = bTwo ? First : FMath::Max(0, Mine); Thrower = Turn;
	L.Set(AllPins); Phase = EPhase::Aim; X = -.10; Angle = 0.; Spin1 = .5; Charge = -1.; Rise = 1.; T = Time = ShotAt = 0.; bOver = bEnd = false; Note.Empty(); Wait = .5; End1 = -1; bTop = false; bChanged = bFresh = true; Slow = 0.; bStruck = true; Dry = 1.; LastZ = 14.6; FilmAt = -9.; Machine = Bring = -1.; bTaken = false; Shot = EShot::Aim; NextPins = AllPins; bFacing = bCut = false; Throws = Round % 4;
	if (bTwo) bCpu = false;
	Calmly();
	Written.Empty(); Board();
	if (Mine >= 0) Ring(TEXT("set"), 2, .7, 0., 18.6);
	Show(0.);
}

void FJadeBowlTable::Idle()
{
	L.Set(AllPins); Calmly(); Phase = EPhase::Aim; bOver = bEnd = bCpu = false; Machine = Bring = -1.; bTaken = false; Charge = -1.; Note.Empty(); FilmAt = -9.;
	Written.Empty(); Board();
	for (UProceduralMeshComponent* D : Dots) if (D) D->SetVisibility(false);
	Show(0.);
}

// ---------------------------------------------------------------- the ears
void FJadeBowlTable::Ring(const TCHAR* Kind1, int32 Takes, double Power, double X1, double Z1, double Pitch) const
{
	if (Power > .01) AJadeFx::Say(Hall, *FString::Printf(TEXT("Bowl_%s_%d"), Kind1, FMath::RandRange(0, Takes - 1)), Hall->Spot(A - X1, B - Z1, .6), static_cast<float>(FMath::Min(1.8, Power)), 2600.f, static_cast<float>(Pitch * FMath::FRandRange(.965, 1.035)));
}

/** Whatever the lane reports is heard: every single pin, the loudest of them when there are too many at once. */
void FJadeBowlTable::Noises(FLane& Of, bool bSlow)
{
	Of.Noise.Sort([](const FNoise& P, const FNoise& Q) { return P.Speed > Q.Speed; });
	int32 Many = 0;
	const double Rate = bSlow ? .46 : 1.;
	for (const FNoise& N : Of.Noise)
	{
		if (N.What == ENoise::Ball && !bStruck && !bSlow)
		{
			bStruck = true;
			const double K = FMath::Clamp(Of.Ball.V.Z / 9., .4, 1.);
			if (Mine >= 0) { Hall->Lens.Shake(.30 + .45 * K); Hall->Lens.Kick(3.); }
			Ring(TEXT("side1"), 3, .5 * K, N.X, N.Z);
			if (AJadeFx* Fx = AJadeFx::Of(Hall->GetWorld()))
				for (int32 I = 0; I < 14; ++I) Fx->Puff(Hall->Spot(A - Of.Ball.P.X, B - 18.2, JadeHall::Floor + .12), FVector(FMath::FRandRange(-120., 120.), FMath::FRandRange(-120., 120.), FMath::FRandRange(30., 190.)) * K, I % 2 ? FLinearColor(1.f, .8f, .5f) : FLinearColor::White, 1.f, .3f, .4f, .5f, 4.f, -300.f, 1.5f);
		}
		if (++Many > 9) continue;
		double G = 0.;
		static constexpr double Hard[4][3] = { { 1.6, 3.8, 6.2 }, { .75, 1.9, 3.8 }, { .9, 1.9, 3.6 }, { .8, 1.8, 3.4 } };
		static const TCHAR* const Names[4] = { TEXT("ball"), TEXT("pin"), TEXT("deck"), TEXT("side") };
		static constexpr double Loud1[4] = { 1.7, 1.2, .74, .9 };
		static constexpr int32 Takes[4] = { 4, 6, 4, 3 };
		const int32 K = N.What == ENoise::Ball ? 0 : N.What == ENoise::Pin ? 1 : N.What == ENoise::Deck ? 2 : N.What == ENoise::Side ? 3 : -1;
		if (K >= 0) { const int32 H = Hand10(N.Speed, Hard[K], G); Ring(*FString::Printf(TEXT("%s%d"), Names[K], H), Takes[K], G * Loud1[K], N.X, N.Z, Rate); }
		else if (N.What == ENoise::Drop) Ring(TEXT("drop"), 4, FMath::Min(1., N.Speed / 3.) * .85, N.X, N.Z, Rate);
		else if (N.What == ENoise::Back) Ring(TEXT("back"), 3, FMath::Min(1., N.Speed / 3.), N.X, N.Z, Rate);
		else if (N.What == ENoise::Gutter) Ring(TEXT("gutter"), 2, .45 + .05 * N.Speed, N.X, N.Z, Rate);
		else if (N.What == ENoise::Pit) Ring(TEXT("pit"), 2, .35 + .09 * N.Speed, N.X, N.Z, Rate);
		else if (N.What == ENoise::Bumper) Ring(TEXT("clack"), 3, .3 + .25 * N.Speed, N.X, N.Z, .7);
	}
	Of.Noise.Reset();
}

/** The ball on the wood, or in the hollow of the gutter. */
void FJadeBowlTable::Roar(const FBall& Of, double Go, bool bSlow)
{
	if (Of.bGone || Of.P.Z > 18.9) return;
	const double V = FMath::Sqrt(Of.V.X * Of.V.X + Of.V.Z * Of.V.Z) / 8.;
	Hall->Hum(Of.Gutter ? 4 : 3, (Of.Gutter ? .60 : .46) * FMath::Clamp(V, .3, 1.2) * (bSlow ? .7 : 1.), At(-Of.P.X, -Of.P.Z, .3), FMath::Clamp(V, .4, 1.25) * (bSlow ? .40 : Mix10(.5, 1., Go)));
}

// ---------------------------------------------------------------- the hands
/** While the button is held the aim drifts a little: do not wait too long. */
double FJadeBowlTable::Sway() const { return Angle + (Charge > 0. ? .0055 * FMath::Sin(HeldFor * 3.4) : 0.); }

void FJadeBowlTable::Turned(double Right, double Up)
{
	if (!My() || Charge >= 0.) return;
	Angle = FMath::Clamp(Angle - Right * .00006, -.05, .05);
	bChanged = true;
}

void FJadeBowlTable::Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt)
{
	if (!My()) return;
	const double F = bFine ? .3 : 1.;
	if (Right != 0. && Charge < 0.) { X = FMath::Clamp(X - Right * Dt * .42 * F, -.42, .42); bChanged = true; }
	if (Spin != 0. && Charge < 0.) { Spin1 = FMath::Clamp(Spin1 - Spin * Dt * 1.1, -1., 1.); bChanged = true; }
}

void FJadeBowlTable::Press()
{
	// a click skips the slow picture and the cheering
	if (Phase == EPhase::Clear && (Re || bSoon || Mood != EDid::None)) { if (Mine < 0 || Thrower != Mine) return; if (Re) Re->T = 99.; else { if (Mood != EDid::None && !bSoon) bPast = true; bSoon = false; Mood = EDid::None; } return; }
	if (My() && Wait <= 0.) { Charge = 0.; Rise = 1.; HeldFor = 0.; }
}

void FJadeBowlTable::Release()
{
	if (Charge < 0.) return;
	const double P = Charge, Way1 = Sway();
	Charge = -1.;
	if (P < .04 || !My()) return;
	FThrow Of; Of.X = X; Of.Angle = Way1; Of.Speed = 5.4 + 4. * P; Of.Spin = Spin1; Of.bBumpers = bBumpers;
	Roll(Of, true, Skin);
}

void FJadeBowlTable::Tap(int32 Key)
{
	if (!My() || Charge >= 0.) return;
	if (Key == 0 && !bTwo && Rolls[0].IsEmpty() && Rolls[1].IsEmpty()) { bCpu = !bCpu; Send(TEXT("arc_cpu"), { bCpu ? 1.f : 0.f }); Hall->Pop(bCpu ? TEXT("Against the computer") : TEXT("On your own"), Gold10, true); }
	if (Key == 1) { Skin = (Skin + 1) % 6; Dress(Skin); bChanged = true; Ring(TEXT("clack"), 3, .4, X, From); }
	if (Key == 2) { bBumpers = !bBumpers; bChanged = true; Hall->Pop(bBumpers ? TEXT("Bumpers up") : TEXT("Bumpers down"), Blue10, true); Ring(TEXT("bar"), 2, .4, 0., 1.); }
}

void FJadeBowlTable::Roll(FThrow Of, bool bTell, int32 Look1)
{
	static const FTake Takes[4] = { { EShot::Behind, EShot::Chase, EShot::Low }, { EShot::Arc, EShot::Glide, EShot::Beside }, { EShot::Behind, EShot::Ride, EShot::Inside }, { EShot::Arc, EShot::Lead, EShot::Top } };
	Calmly();
	// what is sent has fewer digits: both computers have to work with the same numbers
	Of.X = static_cast<float>(Of.X); Of.Angle = static_cast<float>(Of.Angle); Of.Speed = static_cast<float>(Of.Speed); Of.Spin = static_cast<float>(Of.Spin);
	O = Of; X = O.X; Angle = O.Angle; Spin1 = O.Spin; Phase = EPhase::Run;
	const bool bMachine = Robot(Turn);
	T = bMachine ? Let : 0.; End1 = -1; Before = L.Standing(); bStruck = bSlid = bPast = bFresh = false; Slow = 0.; FilmAt = -9.; Thrower = Turn; Tripped = 0; Machine = -1.;
	L.Set(Before);
	Take = Takes[++Throws % 4];
	if (Look1 != Skin && !bTell) { Skin = Look1; Dress(Skin); }
	for (UProceduralMeshComponent* D : Dots) if (D) D->SetVisibility(false);
	const auto F = [](double V) { return static_cast<float>(V); };
	if (bTell) Send(TEXT("arc_roll"), { F(O.X), F(O.Angle), F(O.Speed), F(O.Spin), F(Before), F(Look1), O.bBumpers ? 1.f : 0.f });
}

void FJadeBowlTable::Hear(const FString& What, const TArray<float>& N)
{
	if (What == TEXT("arc_aim") && Phase == EPhase::Aim && Turn != Mine && N.Num() >= 7)
	{
		X = Num10(N, 2, -.45, .45); Angle = Num10(N, 3, -.06, .06); Spin1 = Num10(N, 4, -1., 1.); bBumpers = N[6] > .5f;
		if (const int32 K = FMath::RoundToInt32(Num10(N, 5, 0., 5.)); K != Skin) { Skin = K; Dress(K); }
	}
	else if (What == TEXT("arc_roll") && N.Num() >= 9)
	{
		const int32 Were = FMath::RoundToInt32(Num10(N, 6, 0., AllPins));
		if (Phase == EPhase::Roll || Phase == EPhase::Run) Finish(End1 >= 0 ? End1 : L.Standing());
		if (Phase == EPhase::Clear || L.Standing() != Were) L.Set(Were);
		Phase = EPhase::Aim;
		FThrow Of; Of.X = Num10(N, 2, -.5, .5); Of.Angle = Num10(N, 3, -.08, .08); Of.Speed = Num10(N, 4, 4., 9.5); Of.Spin = Num10(N, 5, -1., 1.); Of.bBumpers = N[8] > .5f;
		bBumpers = Of.bBumpers;
		Roll(Of, false, FMath::RoundToInt32(Num10(N, 7, 0., 5.)));
	}
	else if (What == TEXT("arc_end") && N.Num() >= 3) End1 = FMath::RoundToInt32(Num10(N, 2, 0., AllPins));
	else if (What == TEXT("arc_cpu") && N.Num() >= 3) bCpu = N[2] > .5f;
	else if (What == TEXT("arc_now") && N.Num() >= 8 && Mine < 0 && Phase == EPhase::Aim)
	{
		Turn = N[3] > .5f ? 1 : 0; bCpu = N[4] > .5f;
		if (const int32 M = FMath::RoundToInt32(Num10(N, 5, 0., AllPins)); M != L.Standing()) L.Set(M);
		int32 At1 = 6;
		for (TArray<int32>& R : Rolls) { const int32 Many = FMath::RoundToInt32(Num10(N, At1++, 0., 21.)); R.Reset(); for (int32 I = 0; I < Many; ++I) R.Add(FMath::RoundToInt32(Num10(N, At1++, 0., 10.))); }
	}
}

void FJadeBowlTable::Tell()
{
	if (Phase != EPhase::Aim) return;
	TArray<float> N = { static_cast<float>(First), static_cast<float>(Turn), bCpu ? 1.f : 0.f, static_cast<float>(L.Standing()) };
	for (const TArray<int32>& R : Rolls) { N.Add(static_cast<float>(R.Num())); for (const int32 V : R) N.Add(static_cast<float>(V)); }
	Send(TEXT("arc_now"), N);
}

// ---------------------------------------------------------------- what happens
void FJadeBowlTable::Run(FLane& Of, double Dt, double Go, bool bSlow)
{
	double Left = FMath::Min(Dt, .05) * Go + Bit;
	while (Left >= JadeBowl::Step) { if (!Of.Go()) break; Left -= JadeBowl::Step; }
	Bit = FMath::Fmod(Left, JadeBowl::Step);
	Noises(Of, bSlow);
}

/** The same throw once more, from another side and slowly: the lane is worked out again, so it falls exactly the same way. */
void FJadeBowlTable::Replay()
{
	static constexpr EShot List[] = { EShot::Back, EShot::Inside, EShot::Low, EShot::Top };
	bSoon = false;
	Re = MakeUnique<FRe>();
	Re->L.Set(Before); Re->L.Roll(O); Re->Hit = L.Hit;
	while (Re->L.Time < L.Hit - .25 && Re->L.Go()) {}
	Re->L.Noise.Reset();
	TArray<EShot> Others; for (const EShot E : List) if (E != Take.Hit) Others.Add(E);
	Re->Shot = Others[Throws % Others.Num()];
	Bit = 0.; bCut = true;
	Ring(TEXT("whoosh"), 1, .9, 0., 17.);
}

void FJadeBowlTable::Rewatch(double Dt)
{
	const double After = Re->L.Time - Re->Hit, Go = Mix10(Pace10, .55, Soft10((After - .25) / .5));
	Re->T += Dt;
	Roar(Re->L.Ball, Go, true);
	Run(Re->L, Dt, Go, true);
	if (After > .70 || Re->T > 3.6 || Re->L.bDone)
	{
		bCut = true;
		if (Re->T > 90.) { Mood = EDid::None; bPast = true; bCut = false; }
		Re.Reset(); Bit = 0.; T = .7;
	}
}

void FJadeBowlTable::Finish(int32 After)
{
	const int32 Who = Turn;
	TArray<int32>& R = Rolls[Who];
	const int32 F = Sheet(R).Frame, N = FMath::Max(0, Count(Before) - Count(After));
	const bool bFull = Before == AllPins;
	R.Add(N);
	const FSheet S = Sheet(R);
	NextPins = Next(R, After);
	const bool bGutter = L.Ball.Gutter != 0;
	L.Ball.bGone = true;
	for (int32 I = 0; I < 10; ++I) if (!(After >> I & 1) && L.Pins[I].Standing()) L.Pins[I].bGone = true;

	const bool bStrike = bFull && N == 10, bSpare = !bStrike && After == 0;
	Did = bStrike ? EDid::Strike : bSpare ? EDid::Spare : N == 0 && bGutter ? EDid::Gutter : EDid::None;
	const FString Whose = Pair() || Mine < 0 ? Name(Who) + TEXT(": ") : FString();
	Note = Whose + (bStrike ? FString(TEXT("STRIKE!")) : bSpare ? FString(TEXT("SPARE!")) : N == 0 ? FString(bGutter ? TEXT("Gutter ball") : TEXT("No pins")) : FString::Printf(TEXT("%d pin%s"), N, N > 1 ? TEXT("s") : TEXT("")));
	if (Did != EDid::None)
	{
		const int32 In1 = bStrike ? Row(R) : 0;
		FilmText = bStrike ? (In1 > 3 ? FString::Printf(TEXT("%d IN A ROW!"), In1) : In1 == 3 ? FString(TEXT("TURKEY!")) : In1 == 2 ? FString(TEXT("DOUBLE!")) : FString(TEXT("STRIKE!"))) : bSpare ? FString(TEXT("SPARE!")) : FString(TEXT("GUTTER"));
		FilmAt = Time; BoardWhat = Did;
		if (Mine >= 0) Hall->Pop(Did == EDid::Gutter ? FString(TEXT("Gutter ball")) : FilmText, bStrike ? Pink10 : bSpare ? Blue10 : Dusk10, Did == EDid::Gutter);
		if (Did != EDid::Gutter) { Ring(bStrike ? TEXT("cheers") : TEXT("clap"), 1, bStrike ? 1.6 : 1.3, 0., -4.); Sound(TEXT("Ten_win"), bStrike ? .35 : .2, 0., 4.); }
		if (bStrike && Mine >= 0) Hall->Lens.Kick(3.);
	}
	else if (N && Mine >= 0) Hall->Pop(N == 9 ? FString(TEXT("So close! 9 pins")) : FString::Printf(TEXT("%d pin%s"), N, N > 1 ? TEXT("s") : TEXT("")), Gold10, true);

	if (Pair() && S.Box[FMath::Min(F, 9)].bFull && !Sheet(Rolls[1 - Who]).bOver) { Turn = 1 - Who; NextPins = AllPins; }
	const bool bAlone = !Pair();
	if (Sheet(Rolls[Who]).bOver && (bAlone || Sheet(Rolls[1 - Who]).bOver))
	{
		bEnd = true; NextPins = AllPins;
		const int32 A1 = Sheet(Rolls[bAlone ? Who : 0]).Total, B1 = bAlone ? 0 : Sheet(Rolls[1]).Total;
		if (bAlone) { const int32 Best = Mine >= 0 ? AJadeArcade::Record(TEXT("Bowling"), A1) : 0; Note = A1 > Best && Best ? FString::Printf(TEXT("%d points, a new record!"), A1) : FString::Printf(TEXT("%d points%s"), A1, Best ? *FString::Printf(TEXT(". Record %d"), FMath::Max(A1, Best)) : TEXT("")); }
		else { if (Mine >= 0) AJadeArcade::Record(TEXT("Bowling"), Mine ? B1 : A1); Note = A1 == B1 ? FString::Printf(TEXT("A tie, %d each!"), A1) : FString::Printf(TEXT("%s wins %d to %d!"), *Name(A1 > B1 ? 0 : 1), FMath::Max(A1, B1), FMath::Min(A1, B1)); }
		Ring(TEXT("cheers"), 1, 1.7, 0., -4.);
		Hall->Confetti(FVector(A, B + .6, JadeHall::Floor + 2.6), 90, 1.2);
	}
	Phase = EPhase::Clear; T = 0.; Swept = 0; Machine = -1.;
	if (Mine >= 0) { FVector2D Is; bSoon = (bStrike || bSpare) && L.Hit > 0.; Mood = Star(Is) ? Did : EDid::None; }
}

void FJadeBowlTable::Step(double Dt)
{
	Wait = FMath::Max(0., Wait - Dt);
	Hall->Hum(6, .05, At(0., -19.4, 1.), .9);
	if (Phase == EPhase::Aim && !bOver)
	{
		if (My())
		{
			if (Charge >= 0.)
			{
				HeldFor += Dt; Charge += Rise * Dt * .80;
				if (Charge >= 1.) { Charge = 1.; Rise = -1.; } else if (Charge <= 0.) { Charge = .001; Rise = 1.; }
			}
			if ((Due -= Dt) <= 0. && bChanged) { Due = .08; bChanged = false; Send(TEXT("arc_aim"), { static_cast<float>(X), static_cast<float>(Angle), static_cast<float>(Spin1), static_cast<float>(Skin), bBumpers ? 1.f : 0.f }); }
		}
		else if (Robot(Turn) && bCpu && Wait <= 0.) { Roll(JadeBowl::Robot(L.Standing()), true, (Skin + 2) % 6); return; }
	}
	else if (Phase == EPhase::Run)
	{
		const double Was = T;
		T += Dt;
		static constexpr double Steps[] = { .13, .36, .58, .78 };
		for (const double At1 : Steps) if (Was < At1 && T >= At1) Ring(TEXT("step"), 5, .85, X, Feet(At1));
		if (!bSlid && T > .60 && !Robot(Thrower)) { bSlid = true; Ring(TEXT("slide"), 2, 1., X + .1, Near10); }
		if (T >= Let)
		{
			L.Roll(O); Phase = EPhase::Roll; Bit = 0.; Late = 0.;
			Ring(TEXT("land"), 3, .50 + .05 * O.Speed, O.X, .3);
			if (Mine >= 0) Hall->Lens.Shake(.10);
		}
	}
	else if (Phase == EPhase::Roll)
	{
		T += Dt;
		const FBall& Of = L.Ball;
		if (Slow > 0.) Slow += Dt; else if (!Of.bGone && Of.P.Z > TurnTo) { Slow = FMath::Max(Dt, 1e-4); Dry = Of.P.X < 0. ? -1. : 1.; }
		const double Go = Mine >= 0 && !Of.bGone && !Of.Gutter && Before && FMath::Abs(Of.P.X) < .5 ? Pace11(Of.P.Z, L.Hit > 0.) : 1.;
		Roar(Of, Go, false);
		Run(L, Dt, Go, false);
		if (L.bDone || (L.Hit > 0. && !L.Standing() && (Of.bGone || Of.P.Z > DECK) && L.Time > L.Hit + 1.35))
		{
			if (Rules(Thrower)) { const int32 M = L.Standing(); Send(TEXT("arc_end"), { static_cast<float>(M) }); Finish(M); }
			else if (End1 >= 0 || (Late += Dt) > 4.) Finish(End1 >= 0 ? End1 : L.Standing());
		}
	}
	else if (Phase == EPhase::Clear)
	{
		if (!L.bDone) Run(L, Dt, 1., false);
		if (bSoon && T > .95) Replay();
		if (Re) { Rewatch(Dt); Board(); Show(Dt); return; }
		T += Dt;
		if (T < .9) Hall->Hum(5, .30, At((Which() % 2 ? -.95 : .95), -Mix10(15., -2., T / .9), .2));
		if (!bSoon && T > .7 && Machine < 0.) { Machine = 0.; bAll = NextPins == AllPins; }
		if (T > (Mood != EDid::None ? 2.05 : 1.75))
		{
			Phase = EPhase::Aim; T = 0.; Wait = Robot(Turn) ? .9 : Did != EDid::None && Thrower != Turn ? .85 : .35; bChanged = true; Mood = Did = EDid::None;
			if (bEnd) bOver = true;
		}
	}
	// the machine: the bar comes down, sweeps, and the pins are put down again
	if (Machine >= 0.)
	{
		const double Was = Machine;
		Machine += Dt;
		Hall->Hum(6, .55, At(0., -18.8, .8), Machine > 1. ? 1.1 : 1.);
		if (Swept < 1 && Machine > .24)
		{
			Swept = 1; Ring(TEXT("bar"), 2, .9, 0., 17.95);
			for (const FPin& P : L.Pins) if (!P.bGone && !P.Standing()) { Ring(TEXT("tumble"), 2, .8, 0., 19.); break; }
			if (bTaken) { Bring = 0.; Ring(TEXT("lift"), 1, .8, Which() % 2 ? .95 : -.95, -2.4); }
		}
		if (Swept < 2 && Machine > .85) { Swept = 2; L.Set(NextPins); Ring(TEXT("set"), 2, 1., 0., 18.7); }
		if (Was < 1.75 && Machine >= 1.75) Machine = -1.;
	}
	Board();
	Aimed();
	Show(Dt);
}

/** Dots along the way the ball will take. */
void FJadeBowlTable::Aimed()
{
	const bool bSee = My() && Wait <= 0.;
	int32 N = 0;
	if (bSee)
	{
		FLane Ghost; Ghost.Set(0);
		FThrow Of; Of.X = X; Of.Angle = Sway(); Of.Speed = Speed(); Of.Spin = Spin1; Of.bBumpers = bBumpers;
		Ghost.Roll(Of);
		for (double To = .5; N < Dots.Num() && Ghost.Go() && !Ghost.Ball.Gutter;)
			if (Ghost.Ball.P.Z >= To) { if (Dots[N]) { Dots[N]->SetRelativeLocation(On(-Ghost.Ball.P.X, .006, Ghost.Ball.P.Z) * 100.); Dots[N]->SetVisibility(true); } ++N; To += .85; }
	}
	for (; N < Dots.Num(); ++N) if (Dots[N] && Dots[N]->IsVisible()) Dots[N]->SetVisibility(false);
}

/** How far the feet are from the line at a moment of the run-up. */
double FJadeBowlTable::Feet(double At1) { return Mix10(From, Near10, FMath::Max(0., At1 < .2 ? At1 * At1 / .4 / .86 : FMath::Min(1., (At1 - .1) / .86))); }

/** The ball in the bowler's hand: left, up, forward from the feet. It lies on the palm, and the palm hangs from the shoulder. */
FVector FJadeBowlTable::Swing(double At1)
{
	const double H = Along(At1, 1), Z = Along(At1, 2), P = Along(At1, 3), Q = Along(At1, 4), W = Along(At1, 5), Y = H + .46 - .12 * P * P - .05 * Q, F = Z - .07 + .17 * P + .19 * FMath::Sin(Q), K = Soft10(At1 / .24), S = FMath::Sin(W), C = FMath::Cos(W);
	return FVector(Mix10(-.13, -.20, K), Mix10(1.02, Y - .57 * C + .095 * S, K), Mix10(.30, F + .57 * S + .095 * C, K));
}

void FJadeBowlTable::Show(double Dt)
{
	const FLane& Of = Re ? Re->L : L;
	const double M = Re ? -1. : Machine;
	const bool bDown = M >= 0., bPut = M > .85;
	const double BarY = !bDown ? 1.4 : M < .30 ? Mix10(1.4, .16, Soft10(M / .30)) : M > 1.25 ? Mix10(.16, 1.4, Soft10((M - 1.25) / .3)) : .16, BarZ = Mix10(17.95, 19.62, M < .85 ? Soft10((M - .30) / .55) : 1. - Soft10((M - .85) / .4));
	const double Lift = !bDown ? 0. : bPut ? (bAll ? 1. : .5) * (1. - Soft10((M - 1.0) / .7)) : bAll ? 0. : .5 * Soft10(M / .28);
	const FQuat Round1(FVector::ZAxisVector, PI);
	const auto Turned1 = [&Round1](const FVector4& Q) { return Round1 * FQuat(-Q.X, -Q.Z, -Q.Y, Q.W); };
	for (int32 I = 0; I < 10; ++I)
	{
		UStaticMeshComponent* C = Pins.IsValidIndex(I) ? Pins[I] : nullptr;
		if (!C) continue;
		const FPin& P = Of.Pins[I];
		C->SetVisibility(!P.bGone);
		if (P.bGone) continue;
		const bool bUp = P.Standing();
		const double Z = (!bUp || (bAll && !bPut)) && bDown && BarY < .3 ? FMath::Max(P.P.Z, BarZ + .06) : P.P.Z;
		C->SetRelativeLocationAndRotation(On(-P.P.X, P.P.Y + (bUp ? Lift : 0.), Z) * 100., Turned1(P.Q));
	}
	if (Bar[0]) { Bar[0]->SetVisibility(bDown); Bar[0]->SetRelativeLocation(On(0., BarY, BarZ) * 100.); }

	// the ball: in the hand, just let go, or on its way
	const bool bHand = !bOver && !bEnd && ((Phase == EPhase::Aim && Wait <= .3) || Phase == EPhase::Run) && !Robot(Phase == EPhase::Run ? Thrower : Turn);
	bool bSee = false;
	FVector Is = FVector::ZeroVector;
	if (bHand && !Re)
		if (const AJadeCharacter* Who = Hall->At(Number, Phase == EPhase::Run ? Thrower : Turn))
		{
			const FVector Q = Hall->In(Who->GetActorLocation());
			const double FX = A - Q.X, FZ = B - Q.Y;
			if (Phase == EPhase::Run || (FMath::Abs(FX - X - .19) < .25 && FMath::Abs(FZ - From) < .25))
			{
				const double At1 = Phase == EPhase::Run ? T : 0., K = Soft10((At1 - .90) / .10);
				const FVector H = Swing(At1);
				Is = Phase == EPhase::Run ? FVector(Mix10(X + .19 + H.X, X, K), H.Y, Mix10(Feet(At1) + H.Z, .05, K)) : FVector(FX + H.X, H.Y, FZ + H.Z);
				bSee = bTaken = true; Bring = -1.;
			}
		}
	if (!bSee && !Of.Ball.bGone)
	{
		bSee = true; Is = Of.Ball.P;
		if (!Re && Phase == EPhase::Roll && T < Let + .16 && !Robot(Thrower)) { const double K = FMath::Clamp((T - Let) / .16, 0., 1.); Is.Y += (Swing(Let - .001).Y - BALL) * (1. - K * K); }
	}
	if (Ball[0]) { Ball[0]->SetVisibility(bSee); if (bSee) Ball[0]->SetRelativeLocationAndRotation(On(-Is.X, Is.Y, Is.Z) * 100., Turned1(Of.Ball.bGone ? FVector4(.3, .2, 0., .93) : Of.Ball.Q)); }

	// the same ball lies on the return until somebody takes it, and comes back out of the hood
	if (Bring >= 0.) { Bring += Dt; if (Bring > .8) { Bring = -1.; bTaken = false; Ring(TEXT("clack"), 3, .55, Which() % 2 ? .95 : -.95, -2.5); } }
	if (Rest[0])
	{
		const double K = Bring >= 0. ? Soft10(Bring / .8) : 1., Slot = -7.56 + (Which() % 2) * .222, Y1 = Mix10(-8.40, Slot, K);
		Rest[0]->SetVisibility(!bTaken || Bring >= 0.);
		Rest[0]->SetRelativeLocationAndRotation(FVector(Which() < 2 ? -9.60 : -5.80, Y1, JadeHall::Floor + .520 + BALL * .80) * 100., FRotator(FMath::RadiansToDegrees((Slot - Y1) / BALL), 70. * Which(), 57.));
	}
	for (int32 I = 0; I < Rails.Num(); ++I) if (Rails[I]) { Rails[I]->SetVisibility(bBumpers); Rails[I]->SetRelativeLocation(On((I ? 1. : -1.) * (HALF + .072), .035, 9.5) * 100.); }
}

// ---------------------------------------------------------------- the sheet over the lane
void FJadeBowlTable::Board()
{
	const bool bFilm = Time - FilmAt < 3.9 && bUsed;
	const int32 Frame1 = bFilm ? FMath::FloorToInt32((Time - FilmAt) * 14.) : -1;
	const FString Says = bUsed && (bOver || Phase != EPhase::Aim) ? Note : FString();
	FString Key = bUsed ? FString::Printf(TEXT("%d %d %d %s %s %s "), Frame1, Turn, Pair() ? 1 : 0, *Name(0), *Name(1), *Says) : FString(TEXT("open"));
	for (const TArray<int32>& R : Rolls) { for (const int32 V : R) Key += FString::Printf(TEXT("%d,"), V); Key += TEXT("|"); }
	if (Key == Written) return;
	Written = Key;
	Hall->Draw(Slate, [&](UCanvas& C, double W, double H)
	{
		if (bFilm)
		{
			// rays that turn, and the word that jumps at you
			const double At1 = Time - FilmAt, Beat = FMath::Abs(FMath::Sin(At1 * 7.));
			const FLinearColor Dark = BoardWhat == EDid::Strike ? Of10(0x4a, 0x08, 0x3a) : BoardWhat == EDid::Spare ? Of10(0x06, 0x2a, 0x52) : Of10(0x16, 0x14, 0x2e), Light = BoardWhat == EDid::Strike ? Pink10 : BoardWhat == EDid::Spare ? Blue10 : Dusk10;
			AJadeArcade::Box(C, 0., 0., W, H, Dark);
			if (BoardWhat != EDid::Gutter)
			{
				for (int32 I = 0; I < 16; ++I) { const double K = FMath::Fmod(I / 16. + At1 * .35, 1.); AJadeArcade::Box(C, W * K, 0., W / 40., H, FLinearColor(Light.R, Light.G, Light.B, .30f)); AJadeArcade::Box(C, 0., H * FMath::Fmod(I / 8. + At1 * .5, 1.), W, 5., FLinearColor(1.f, .9f, .4f, .20f)); }
				for (int32 I = 0; I < 10; ++I) { const double PX = W * (.05 + .1 * I), Fall = FMath::Clamp(At1 * 1.6 - I * .08, 0., 1.); AJadeArcade::Box(C, PX, H * .80 + 90. * Fall * Fall, 34., 80. * (1. - .6 * Fall), FLinearColor(1.f, 1.f, 1.f, .85f)); AJadeArcade::Box(C, PX, H * .80 + 18. + 90. * Fall * Fall, 34., 8., Of10(0xd3, 0x18, 0x2c)); }
			}
			AJadeArcade::Word(C, FilmText, W * .5 + 5., H * .46 + 5., (FilmText.Len() > 9 ? 130. : 190.) * (1. + .10 * Beat) * FMath::Min(1., .3 + At1 * 4.), FLinearColor(0.f, 0.f, 0.f, .6f));
			AJadeArcade::Word(C, FilmText, W * .5, H * .46, (FilmText.Len() > 9 ? 130. : 190.) * (1. + .10 * Beat) * FMath::Min(1., .3 + At1 * 4.), FLinearColor::White);
			return;
		}
		AJadeArcade::Box(C, 0., 0., W, H * .5, Of10(0x0f, 0x1a, 0x4a)); AJadeArcade::Box(C, 0., H * .5, W, H * .5, Of10(0x1c, 0x12, 0x4c));
		AJadeArcade::Word(C, FString::Printf(TEXT("LANE %d"), Which() + 1), 28., 44., 46., Of10(0x7f, 0xe0, 0xff), -1);
		AJadeArcade::Word(C, TEXT("NEON ALLEY"), W - 28., 44., 40., Of10(0xff, 0x8a, 0xc4), 1);
		if (!bUsed) { AJadeArcade::Word(C, TEXT("OPEN"), W * .5, H * .48, 170., FLinearColor::White); AJadeArcade::Word(C, TEXT("Step up and press E to bowl"), W * .5, H * .76, 48., Of10(0xff, 0xd9, 0x8a)); return; }
		const double X0 = 28., W0 = W - 56., F1 = (W0 - 96.) / 10.6;
		int32 Line = 0;
		for (int32 K = 0; K < 2; ++K)
		{
			if (!Pair() && K != FMath::Max(0, Mine >= 0 ? Mine : Turn)) continue;
			const double Y = 92. + Line++ * 186.;
			const FSheet S = Sheet(Rolls[K]);
			const bool bOn = Turn == K && !S.bOver;
			AJadeArcade::Box(C, X0 - 8., Y - 4., W0 + 16., 170., FLinearColor(1.f, 1.f, 1.f, bOn ? .30f : .16f));
			AJadeArcade::Word(C, Name(K), X0 + 4., Y + 26., 40., bOn ? Gold10 : FLinearColor::White, -1);
			AJadeArcade::Word(C, FString::FromInt(S.Total), W - 36., Y + 26., 44., Gold10, 1);
			for (int32 J = 0; J < 10; ++J)
			{
				const JadeBowl::FBox& Fr = S.Box[J];
				const double X1 = X0 + J * F1, Wide1 = (J == 9 ? F1 * 1.6 : F1) - 6., Thick = S.Frame == J && bOn ? 6. : 4.;
				const FLinearColor Edge = S.Frame == J && bOn ? Gold10 : FLinearColor(1.f, 1.f, 1.f, .62f);
				AJadeArcade::Box(C, X1, Y + 50., Wide1, Thick, Edge); AJadeArcade::Box(C, X1, Y + 156. - Thick, Wide1, Thick, Edge); AJadeArcade::Box(C, X1, Y + 50., Thick, 106., Edge); AJadeArcade::Box(C, X1 + Wide1 - Thick, Y + 50., Thick, 106., Edge);
				AJadeArcade::Word(C, FString::FromInt(J + 1), X1 + 13., Y + 66., 26., FLinearColor(1.f, 1.f, 1.f, .85f));
				const double N2 = J == 9 ? 3. : 2.;
				for (int32 Q = 0; Q < Fr.Marks.Num(); ++Q) if (!Fr.Marks[Q].IsEmpty()) AJadeArcade::Word(C, Fr.Marks[Q], X1 + Wide1 * (Q + .5 + (J == 9 ? 0. : .12)) / N2, Y + 86., 38., Fr.Marks[Q] == TEXT("X") ? Of10(0xff, 0x7a, 0xb8) : Fr.Marks[Q] == TEXT("/") ? Of10(0x7f, 0xe0, 0xff) : FLinearColor::White);
				if (Fr.Total >= 0) AJadeArcade::Word(C, FString::FromInt(Fr.Total), X1 + Wide1 * .5, Y + 130., 42., FLinearColor::White);
			}
		}
		if (!Says.IsEmpty()) { AJadeArcade::Box(C, 0., H - 78., W, 78., Of10(8, 5, 24, .92f)); AJadeArcade::Word(C, Says, W * .5, H - 38., 54., Gold10); }
	});
}

FString FJadeBowlTable::Words() const { return FString::Printf(TEXT(", turn %d, phase %d, computer %d, pins %d, throws %d and %d, points %d and %d"), Turn, static_cast<int32>(Phase), bCpu ? 1 : 0, L.Standing(), Rolls[0].Num(), Rolls[1].Num(), Sheet(Rolls[0]).Total, Sheet(Rolls[1]).Total); }

// ---------------------------------------------------------------- the body
void FJadeBowlTable::Stand(int32 Side, const FVector2D& Is, FVector2D& At1, FVector2D& Way1) const
{
	Way1 = FVector2D(0., -1.);
	if (Phase == EPhase::Clear && Thrower == Side && Mood != EDid::None) { At1 = Is; return; }
	// whoever is next waits until the other one has been filmed, and does not walk through the picture
	const bool bPatient = Phase == EPhase::Clear && Did != EDid::None && Thrower != Side;
	if (Acts(Side) && !bPatient) { At1 = FVector2D(-X - .19, Phase == EPhase::Aim || Phase == EPhase::Clear ? -From : .75); return; }
	// beside the lane, where they are in nobody's picture; the last lane has the counter on its right
	At1 = FVector2D((Side ? 1.95 : 1.45) * Hand(), 3.9);
}

bool FJadeBowlTable::Held(int32 Side, FVector2D& At1) const
{
	if (Thrower != Side || Robot(Side) || !(Phase == EPhase::Run || (Phase == EPhase::Roll && T < End10))) return false;
	At1 = FVector2D(-X - .19, -Feet(T));
	return true;
}

double FJadeBowlTable::Leans(int32 Side, double Left) const
{
	FVector2D Dummy;
	if (Held(Side, Dummy) || (Phase == EPhase::Clear && Thrower == Side && Mood != EDid::None)) return 1.;
	return !bOver && !bEnd && Phase == EPhase::Aim && Turn == Side && Wait <= .3 && Left < .2 ? 1. : 0.;
}

void FJadeBowlTable::Pose(const AJadeCharacter& Who, int32 Side, FJadePose& P) const
{
	const auto Add = [&](const TCHAR* Name1, double At1) { if (const UAnimSequence* Clip = Who.Clip(Name1); Clip && Who.Sits.Lean > .002f) P.Whole.Add({ Clip, Who.Sits.Lean, static_cast<float>(FMath::Clamp(At1, 0., Clip->GetPlayLength() - .001)) }); };
	if (Phase == EPhase::Clear && Thrower == Side && Mood != EDid::None) Add(Did == EDid::Strike ? TEXT("bowl_yes") : Did == EDid::Spare ? TEXT("bowl_fist") : TEXT("bowl_no"), (Re || bSoon ? FMath::Min(T, .9) : T) - .25);
	else if (Thrower == Side && (Phase == EPhase::Run || Phase == EPhase::Roll)) Add(TEXT("bowl_run"), T);
	else Add(TEXT("bowl_run"), 0.);
}

// ---------------------------------------------------------------- the camera
/** Where the person who threw is, for the camera: to the right and forward from the line. The computer is nobody. */
bool FJadeBowlTable::Star(FVector2D& Is) const
{
	const AJadeCharacter* Who = Hall->At(Number, Thrower);
	if (!Who) return false;
	const FVector Q = Hall->In(Who->GetActorLocation());
	Is = FVector2D(Q.X - A, B - Q.Y);
	return FMath::Abs(Is.X) < 1.2 && Is.Y > -4.5 && Is.Y < .8;
}

/** Which shot follows which, seen from the bowler: to the right, height over the lane, down the lane from the foul line. */
FJadeLens::FShot FJadeBowlTable::Film(EShot N)
{
	if (Shot != N) { Shot = N; ShotAt = Time; }
	const FBall& Of = Re ? Re->L.Ball : L.Ball;
	FVector2D Foot(-X - .19, Feet(FMath::Min(T, End10)));
	if (Mood != EDid::None) { FVector2D Is; if (Star(Is)) Foot = Is; }
	const double Side = Which() % 2 ? 1. : -1., S = Dry, BX = Of.bGone ? 0. : -Of.P.X, Z = LastZ, PX = Foot.X, PZ = Foot.Y, Aim = -X, Q = FMath::Max(0., Charge), T1 = Time - ShotAt;
	const bool bRoom = Which() == 1 || Which() == 2;
	FJadeLens::FShot V;
	const auto Make = [&](const FVector& P, const FVector& To, double Fov, double Quick, double Soft, double Blend) { V.What = 20 + static_cast<int32>(N); V.P = On(P.X, P.Y, P.Z); V.T = On(To.X, To.Y, To.Z); V.Fov = Fov; V.Quick = Quick; V.Soft = Soft; V.Blend = Blend; V.bCut = bCut; bCut = false; return V; };
	switch (N)
	{
	case EShot::Behind: { const double K = Soft10(T1); return Make(FVector(Aim * .6 + Mix10(.62, .50, K), Mix10(1.52, 1.06, K), -3.65 + (PZ + 2.05) * .80), FVector(Aim * .35 + .06, Mix10(.72, .42, K), Mix10(7.5, 5.2, K)), Mix10(42., 52., K), 5.5, 3.4, .7); }
	case EShot::Arc: { const double K = Soft10(T1 / .95), Far = bRoom ? 1.85 : 1.02; return Make(FVector(Side * Mix10(.90, Far, K), Mix10(1.42, .62, K), Mix10(-3.3, bRoom ? .35 : .75, K)), FVector(PX + .10, Mix10(1.0, .74, K), Mix10(PZ + .2, PZ + .55, K)), Mix10(47., bRoom ? 52. : 60., K), 6., 4.4, .55); }
	case EShot::Chase: { const double K = Soft10((Z - 1.2) / 3.4), F = Soft10((Z - 9.) / 6.); return Make(FVector(FMath::Clamp(BX * .8 + Side * Mix10(.90, .24, K), -1.04, 1.04), Mix10(.74, .38, K), Z - Mix10(1.35, 1.62, K)), FVector(BX * Mix10(.7, .4, F), Mix10(.20, .17, F), Z + 3.), 60., 9., 5., .7); }
	case EShot::Glide: { const double K = Soft10((Z - 8.) / 5.5); return Make(FVector(Side * Mix10(.86, .62, K), Mix10(.25, .46, K), Z + Mix10(1.45, -1.5, K)), FVector(BX * Mix10(1., .5, K), .15, Z + Mix10(0., 3., K)), Mix10(56., 52., K), 9., 5.5, .6); }
	case EShot::Lead: return Make(FVector(Side * .30, .40, Z + 2.7), FVector(BX * .5 + PX * .4, .62, Z - 2.1), 46., 9., 6., .5);
	case EShot::Ride: { const double At1 = FMath::Clamp(Z - 3., -3., 14.4), K = FMath::Clamp(Z / 15., 0., 1.); return Make(FVector(Mix10(.80, -.42, Soft10((At1 - .4) / 8.)), Mix10(1.56, .86, K), At1), FVector(BX * .6 * (1. - K * .6), Mix10(.26, .18, K), FMath::Min(18.7, FMath::Max(Z + 2.6, 4.6))), 46., 5., 3.4, .9); }
	case EShot::Beside: return Make(FVector(S * (.62 - .06 * T1), .84 + .02 * T1, 16.30 + .12 * T1), FVector(0., .20, 18.68), 45., 4., 3.4, .7);
	case EShot::Low: return Make(FVector(S * .64, .16, 16.72 + .10 * T1), FVector(0., .25, 18.66), 46., 5., 3.8, .7);
	case EShot::Inside: return Make(FVector(S * .70, .37 + .03 * T1, 17.94 + .03 * T1), FVector(-S * .12, .16, 18.80), 62., 5., 3.8, .7);
	case EShot::Top: return Make(FVector(0., .925, 18.10 + .03 * T1), FVector(0., .02, 18.74), 80., 5., 3.8, .7);
	case EShot::Back: return Make(FVector(S * Mix10(.30, .12, Soft10(T1 / 3.)), .60, 19.62 - .05 * T1), FVector(0., .24, 14.5), 62., 5., 4., .5);
	case EShot::Intro: { const double K = Soft10(T1 / 2.4); return Make(FVector(Mix10(.92, -.18, K), Mix10(.22, .40, K), Mix10(16.3, 16.0, K)), FVector(Mix10(.14, -.02, K), .22, 18.6), 42., 3., 2.6, 1.1); }
	case EShot::Face: { const double K = Soft10(T1 / 2.2), FX = PX + Side * Mix10(.95, .15, K); return Make(FVector(bRoom ? FX : FMath::Clamp(FX, -1.06, 1.06), Mix10(1.02, 1.30, K), PZ + Mix10(2.25, 2.0, K)), FVector(PX, 1.22, PZ), 45., 5., 3., .6); }
	default: return Make(FVector(Aim * .6 + .62, 1.72 - .20 * Q, -4.15 + .50 * Q), FVector(Aim * .3 + .12, .72, 7.5), 47. - 6. * Q, 4.5, 2.2, 1.4);
	}
}

FJadeLens::FShot FJadeBowlTable::Frame()
{
	const FBall& Of = Re ? Re->L.Ball : L.Ball;
	if (!Of.bGone) LastZ = Of.P.Z; else if (Phase == EPhase::Aim || Phase == EPhase::Run) LastZ = Near10;
	if (Re) return Film(Re->Shot);
	if (Phase == EPhase::Roll) return Film(Slow > 0. ? Take.Hit : Take.Ball);
	if (Phase == EPhase::Clear && Mood != EDid::None && !bSoon && T > (Did == EDid::Gutter ? .45 : .69)) return Film(EShot::Face);
	if (Phase == EPhase::Clear && T < 1.9 && !bPast) return Film(Take.Hit);
	FJadeLens::FShot V;
	if (bOver) { const double Y = Time * .13; V.What = 40; V.P = On(1.1 * FMath::Sin(Y), 1.95, -4.6); V.T = On(0., 2.55, 1.2); V.Fov = 45.; V.Quick = 2.5; V.Soft = 1.8; return V; }
	if (bTop || (!My() && Phase == EPhase::Aim))
	{
		V.What = bTop ? 41 : 42;
		V.P = On(bTop ? 0. : (.9 + .10 * FMath::Sin(Time * .4)) * Hand(), bTop ? 2.25 : 1.75, bTop ? -2.6 : -5.4); V.T = On(0., bTop ? .2 : .55, bTop ? 12. : 6.);
		V.Fov = bTop ? 46. : 48.; V.Quick = 3.; V.Soft = 2.4; V.Blend = 1.3; V.bBody = !bTop;
		return V;
	}
	// a look at the pins before the first throw, then back over the lane to the bowler
	if (bFresh && Phase == EPhase::Aim && Time < 2.6 && Charge < 0. && Rolls[0].IsEmpty() && Rolls[1].IsEmpty()) return Film(EShot::Intro);
	return Film(Phase == EPhase::Run ? Take.Run : EShot::Aim);
}

/** To the face and away from it there is a cut: the camera would have to turn half round the hall. The same from in front of the ball to behind the pins. */
FJadeLens::FShot FJadeBowlTable::View(double Dt)
{
	const EShot Was = Shot;
	FJadeLens::FShot V = Frame();
	const auto Backward = [](EShot E) { return E == EShot::Face || E == EShot::Lead || E == EShot::Back; };
	const bool bNear = V.What < 40 && Backward(Shot);
	if (bNear != bFacing) { bFacing = bNear; V.bCut = Was != Shot || V.What >= 40; }
	return V;
}
