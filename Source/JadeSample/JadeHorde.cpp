#include "JadeHorde.h"

namespace
{
	double Near(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
	FVector2D Dir(double A) { return FVector2D(FMath::Cos(A), FMath::Sin(A)); }
	void Turn(FJadeZombie& Z, double To, double K) { Z.Yaw = Near(Z.Yaw + FMath::Clamp(Near(To - Z.Yaw), -K, K)); }
}

namespace JadeDead
{
	FWave Wave(int32 N, int32 Players, int32 Level)
	{
		static const TCHAR* Names[] = { TEXT("FIRST TRAIN"), TEXT("PLATFORM CHANGE"), TEXT("RUSH HOUR"), TEXT("HEAVY LUGGAGE"), TEXT("NIGHT SHIFT"), TEXT("SIGNAL FAILURE"), TEXT("STANDING ROOM ONLY"), TEXT("NO SERVICE"), TEXT("LAST CALL"), TEXT("END OF THE LINE") };
		const FLevel& L = Levels[FMath::Clamp(Level, 0, 2)];
		const float P = FMath::Clamp(Players, 1, 4);
		FWave W;
		W.N = N;
		W.Total = FMath::RoundToInt((6 + 4 * N + (N > 6 ? (N - 6) * 2 : 0)) * (.55f + .45f * P) * L.Many);
		W.Most = FMath::Min(34, FMath::RoundToInt((7.f + 1.6f * N) * (.65f + .35f * P)));
		W.Gap = FMath::Max(.35f, 2.1f - .16f * N) / (.7f + .3f * P);
		W.Runner = N < 2 ? 0.f : FMath::Min(.5f, .10f + .05f * (N - 2));
		W.Heavy = N < 4 ? 0.f : FMath::Min(.16f, .04f + .015f * (N - 4));
		W.Tough = L.Tough * (1.f + .07f * FMath::Max(0, N - 3));
		W.Harm = L.Harm * (1.f + .03f * FMath::Max(0, N - 4));
		W.Name = Names[(FMath::Max(N, 1) - 1) % UE_ARRAY_COUNT(Names)];
		return W;
	}

	const FCard& Card(int32 Which)
	{
		static const TCHAR *Weapons = TEXT("WEAPONS"), *Score = TEXT("SCORE"), *Survival = TEXT("SURVIVAL"), *Now = TEXT("RIGHT NOW");
		static const FCard All[Cards] = {
			{ Weapons, TEXT("Firm Hands"), TEXT("Shots spread and kick 20 % less."), 3 },
			{ Weapons, TEXT("Hot Loads"), TEXT("Every shot does 12 % more."), 3 },
			{ Weapons, TEXT("Quick Fingers"), TEXT("Reloading takes 18 % less time."), 3 },
			{ Weapons, TEXT("Deep Pockets"), TEXT("Ammo boxes give half as much again."), 2 },
			{ Score, TEXT("Long Fuse"), TEXT("A chain lasts 1.4 seconds longer."), 3 },
			{ Score, TEXT("Clean Shot"), TEXT("Headshots are worth 25 % more."), 3 },
			{ Score, TEXT("High Roller"), TEXT("Each one in a chain adds another 10 % to the pot."), 3 },
			{ Survival, TEXT("Thick Coat"), TEXT("Blows hurt 15 % less."), 3 },
			{ Survival, TEXT("Second Wind"), TEXT("Every one you get gives back 2 health."), 3 },
			{ Survival, TEXT("Overcharge"), TEXT("Overdrive lasts 2 seconds longer."), 3 },
			{ Survival, TEXT("Signal Box"), TEXT("One more flare in every wave."), 2 },
			{ Now, TEXT("Patch Up"), TEXT("Back to full health."), 0 },
			{ Now, TEXT("Full Crates"), TEXT("All your ammo is filled up."), 0 },
			{ Now, TEXT("Found Money"), TEXT("2,500 points, safely put away."), 0 },
		};
		return All[FMath::Clamp(Which, 0, Cards - 1)];
	}

	TArray<int32> Draw(const uint8 (&Rank)[Cards], float Health, float Ammo)
	{
		TArray<int32> Can, Out;
		for (int32 I = 0; I < Cards; ++I) if (Card(I).Most ? Rank[I] < Card(I).Most : !(I == Patch && Health > .85f) && !(I == Crates && Ammo > .8f)) Can.Add(I);
		TArray<FString> Groups = { TEXT("WEAPONS"), TEXT("SCORE"), TEXT("SURVIVAL"), TEXT("RIGHT NOW") };
		for (int32 I = Groups.Num() - 1; I > 0; --I) Groups.Swap(I, FMath::RandRange(0, I));
		if (Health < .4f) { Groups.Remove(TEXT("RIGHT NOW")); Groups.Insert(TEXT("RIGHT NOW"), 0); }
		const auto Pick = [&](TFunctionRef<bool(int32)> Fits) { TArray<int32> L; for (const int32 I : Can) if (Fits(I) && !Out.Contains(I)) L.Add(I); if (L.Num()) Out.Add(L[FMath::RandHelper(L.Num())]); };
		for (const FString& G : Groups) if (Out.Num() < 3) Pick([&](int32 I) { return G == Card(I).Group && !(G == TEXT("RIGHT NOW") && Health < .4f && I != Patch); });
		for (int32 I = 0; I < 3 && Out.Num() < 3; ++I) Pick([](int32) { return true; });
		return Out;
	}

	const FStop& Stop(int32 Which)
	{
		static const FStop All[Stops] = { { TEXT("FULL AMMO"), 3 }, { TEXT("FIRST AID"), 3 }, { TEXT("DOUBLE POINTS, 20 SECONDS"), 3 }, { TEXT("OVERDRIVE READY"), 2 }, { TEXT("TWO FLARES"), 2 }, { TEXT("JACKPOT, 5,000 POINTS"), 1 }, { TEXT("NOTHING"), 2 }, { TEXT("THREE RUNNERS"), 2 } };
		return All[FMath::Clamp(Which, 0, Stops - 1)];
	}
	int32 Spin()
	{
		int32 Sum = 0;
		for (int32 I = 0; I < Stops; ++I) Sum += Stop(I).Often;
		int32 K = FMath::RandHelper(Sum);
		for (int32 I = 0; I < Stops; ++I) if ((K -= Stop(I).Often) < 0) return I;
		return 0;
	}
}

// ---------------------------------------------------------------- the points
FJadeScore::FTaken FJadeScore::Take(int32 N, const TArray<FString>& Words)
{
	FTaken T;
	T.Points = static_cast<int64>(N) * Times() * (Two() ? 2 : 1);
	T.Words = FString::Join(Words, TEXT(" · "));
	Pot += T.Points;
	return T;
}

FJadeScore::FTaken FJadeScore::Hit(uint8 Part)
{
	static const TCHAR* Names[] = { TEXT("HEADSHOT"), TEXT("BODY SHOT"), TEXT("ARM SHOT"), TEXT("LEG SHOT") };
	static const int32 Worth[] = { 70, 30, 20, 40 };
	Part = FMath::Min<uint8>(Part, 3);
	if (Left > 0.f) Left = FMath::Min(Long(), Left + .35f);
	return Take(Worth[Part], { Names[Part] });
}

FJadeScore::FTaken FJadeScore::Kill(const FKill& How)
{
	static const TCHAR* Names[] = { TEXT("HEADSHOT"), TEXT("BODY SHOT"), TEXT("ARM SHOT"), TEXT("LEG SHOT") };
	const JadeDead::FKind& K = JadeDead::Kinds[FMath::Min<uint8>(How.Kind, 2)];
	TArray<FString> Words;
	int32 N = K.Worth;
	const bool bHead = How.Part == JadeDead::Head && !How.bFire;
	if (How.bFire) Words.Add(TEXT("BURNED"));
	else { Words.Add(Names[FMath::Min<uint8>(How.Part, 3)]); if (bHead) { N += FMath::RoundToInt(160.f * (1.f + .25f * Rank[JadeDead::Clean])); ++Heads; } }
	if (How.bCounter) { Words.Add(TEXT("COUNTER")); N += 150; }
	if (How.bSaved) { Words.Add(TEXT("SAVED A FRIEND")); N += 180; }
	if (!How.bFire && How.Far < 2.4f) { Words.Add(TEXT("POINT BLANK")); N += 70; }
	if (!How.bFire && How.Far > 17.f) { Words.Add(TEXT("LONG SHOT")); N += 110; }
	if (Time - Last < 1.1f) { Words.Add(TEXT("RAPID")); N += 60; }
	if (How.bLast) { Words.Add(TEXT("LAST ROUND")); N += 80; }
	if (K.Word[0]) Words.Add(K.Word);
	Run = Time - Last < 3.2f ? Run + 1 : 1; Last = Time; ++Kills; ++Chain; Longest = FMath::Max(Longest, Chain); Left = Long();
	Charge = FMath::Min(1.f, Charge + (bHead ? .13f : .09f));
	FTaken T = Take(N, Words);
	if (Rank[JadeDead::Roller] && Chain > 1) Pot += FMath::RoundToInt64(T.Points * .10 * Rank[JadeDead::Roller]);
	T.Streak = Run == 2 ? TEXT("DOUBLE") : Run == 3 ? TEXT("TRIPLE") : Run == 5 ? TEXT("EXPRESS") : Run == 8 ? TEXT("RUNAWAY TRAIN") : Run == 12 ? TEXT("UNSTOPPABLE") : TEXT("");
	return T;
}

int64 FJadeScore::Bank(bool bAll)
{
	const int64 N = Pot;
	if (!N && !bAll) return 0;
	Safe += N; Pot = 0;
	if (!bAll) Chain /= 2;
	return N;
}

int64 FJadeScore::Tick(float Dt, bool bHold)
{
	Time += Dt; Double = FMath::Max(0.f, Double - Dt);
	if (bHold || !Chain || (Left -= Dt) > 0.f) return 0;
	Left = 0.f; Chain = 0;
	const int64 Half = Pot / 2;
	Safe += Pot - Half; Pot = 0;
	return Half;
}

// ---------------------------------------------------------------- the horde
void FJadeHorde::Make(const FJadePlan& InPlan)
{
	Plan = &InPlan;
	Field.Make(InPlan); Lure.Make(InPlan);
	Busy.Init(0., InPlan.Dens.Num());
	Clear();
}

const JadeDead::FWave& FJadeHorde::Begin(int32 N)
{
	Now = JadeDead::Wave(N, FMath::Max(1, Players.Num()), Level);
	Left = Now.Total; Wait = 1.2f; bOn = true;
	return Now;
}

/** Where the next one comes from: not beside somebody, and rather where nobody looks. */
int32 FJadeHorde::Den() const
{
	int32 Best = -1;
	double Most = -1e9;
	for (int32 I = 0; I < Plan->Dens.Num(); ++I)
	{
		if (Busy[I] > Time) continue;
		const FJadeSpot& D = Plan->Dens[I];
		double Least = 1e9;
		bool bSeen = false;
		for (const FPlayer& P : Players) if (P.bAlive) { const double L = FVector2D::Distance(P.At, D.At); Least = FMath::Min(Least, L); if (L < 13. && Plan->Sees(P.At, D.At)) bSeen = true; }
		if (Least < 5.) continue;
		if (const double V = -FMath::Abs(Least - 15.) * .55 - (bSeen ? 9. : 0.) + FMath::FRand() * 13.; V > Most) { Most = V; Best = I; }
	}
	return Best;
}

bool FJadeHorde::Spawn(int32 Kind)
{
	const int32 D = Den();
	if (D < 0) return false;
	const FJadeSpot& S = Plan->Dens[D];
	FJadeZombie Z;
	if (Kind < 0) Kind = FMath::FRand() < Now.Heavy ? JadeDead::Heavy : FMath::FRand() < Now.Runner / (1.f - Now.Heavy) ? JadeDead::Runner : JadeDead::Walker;
	const JadeDead::FKind& K = JadeDead::Kinds[Kind];
	do Count = Count % 250 + 1; while (All.ContainsByPredicate([this](const FJadeZombie& Q) { return Q.Id == Count; }));
	Busy[D] = Time + .9;
	const double Off = (FMath::FRand() - .5) * 2. * (S.Wide / 2. - .35);
	Z.Id = static_cast<uint8>(Count); Z.Kind = static_cast<uint8>(Kind); Z.Face = static_cast<uint8>(FMath::RandHelper(3)); Z.Look = static_cast<uint8>(FMath::RandHelper(256));
	Z.At = S.At + FVector2D(FMath::Cos(S.Turn), -FMath::Sin(S.Turn)) * Off;
	Z.Yaw = Near(UE_DOUBLE_HALF_PI - S.Turn);                    // the plan counts from the other axis
	Z.Hp = Z.Full = K.Hp * Now.Tough; Z.Pace = FMath::FRandRange(K.Slow, K.Quick); Z.Harm = K.Harm * Now.Harm; Z.From = 1.5f;
	Z.Side = FMath::RandBool() ? 1.f : -1.f; Z.Bend = FMath::FRand() * 6.f;
	All.Add(Z);
	return true;
}

void FJadeHorde::Step(float Dt)
{
	Time += Dt;
	if (bOn)
	{
		Wait -= Dt;
		if (Left > 0 && Wait <= 0.f && Alive() < Now.Most) { if (Spawn()) { --Left; Wait = Now.Gap * FMath::FRandRange(.6f, 1.4f); } else Wait = .3f; }
	}
	for (FFlare& F : Flares) F.Left -= Dt;
	Flares.RemoveAll([](const FFlare& F) { return F.Left <= 0.f; });
	if ((Think -= Dt) <= 0.f)
	{
		Think = .28f;
		TArray<FVector2D, TInlineAllocator<4>> Goals, Lights;
		for (const FPlayer& P : Players) if (P.bAlive) Goals.Add(P.At);
		for (const FFlare& F : Flares) Lights.Add(F.At);
		if (Goals.Num()) Field.Flood(Goals);
		if (Lights.Num()) Lure.Flood(Lights);
	}
	for (FJadeZombie& Z : All) Move(Z, Dt);
	All.RemoveAll([](const FJadeZombie& Z) { return Z.Hp <= 0.f && Z.T >= JadeDead::Gone; });
	if (bOn && !Left && !Alive()) { bOn = false; if (OnClear) OnClear(); }
}

/** Whether it can walk straight there. */
bool FJadeHorde::Straight(const FVector2D& A, const FVector2D& B) const
{
	const FVector2D D = B - A;
	const double L = D.Size();
	for (double T = .3; T < L; T += .3) if (Field.Shut(A + D * T / L)) return false;
	return true;
}

void FJadeHorde::Move(FJadeZombie& Z, float Dt)
{
	Z.T += Dt;
	if (Z.Hp <= 0.f) return;
	Z.Cool -= Dt;
	const FFlare* Light = nullptr;
	const FPlayer* Who = nullptr;
	double Lit = 13., Far = 1e9;
	for (const FFlare& F : Flares) if (const double D = FVector2D::Distance(F.At, Z.At); D < Lit) { Lit = D; Light = &F; }
	for (const FPlayer& P : Players) if (P.bAlive) if (const double D = FVector2D::Distance(P.At, Z.At); D < Far) { Far = D; Who = &P; }
	if (Light)
	{
		if (Lit < .9 && Struck(Z, 46.f * Dt, JadeDead::Body, Light->By, JadeDead::Burn, FVector2D::ZeroVector)) return;
		if (Far > 1.6) { Who = nullptr; Far = Lit; }
	}
	if (Z.State == JadeDead::Swipe)
	{
		const FPlayer* P = Players.FindByPredicate([&Z](const FPlayer& Q) { return Q.Id == Z.Prey; });
		if (P) Turn(Z, FMath::Atan2(P->At.Y - Z.At.Y, P->At.X - Z.At.X), Dt * 5.);
		if (!Z.bStruck && Z.T >= JadeDead::Land * JadeDead::SwipeTime)
		{
			Z.bStruck = true;
			if (P && P->bAlive && FVector2D::Distance(P->At, Z.At) < JadeDead::Reach + .30 && Plan->Sees(Z.At, P->At) && OnHurt) OnHurt(P->Id, Z.Harm, (P->At - Z.At).GetSafeNormal());
		}
		if (Z.T >= JadeDead::SwipeTime) { Put(Z, JadeDead::Come); Z.Cool = Z.Kind == JadeDead::Runner ? .35f : .55f; }
		Z.Speed *= FMath::Exp(-Dt * 8.f);
		return;
	}
	if (Z.State == JadeDead::Reel || Z.State == JadeDead::Howl) { if (Z.T > (Z.State == JadeDead::Reel ? .75f : 1.5f)) Put(Z, JadeDead::Come); Z.Speed = 0.f; return; }
	if (Who && Far < JadeDead::Reach - .25 && Z.Cool <= 0.f && Plan->Sees(Z.At, Who->At)) { Z.Prey = static_cast<int8>(Who->Id); Put(Z, JadeDead::Swipe); return; }

	// the way: straight on when there is nothing between, else along the field
	const bool bLure = Light && !Who;
	const FVector2D* To = bLure ? &Light->At : Who ? &Who->At : nullptr;
	FVector2D Go = FVector2D::ZeroVector;
	bool bWay = false;
	if (To && Far < 7. && Straight(Z.At, *To)) { Go = (*To - Z.At) / FMath::Max(Far, .001); bWay = true; }
	else if (To) bWay = (bLure ? Lure : Field).Way(Z.At, Go);
	if (!bWay && Z.From <= 0.f) { Z.Speed *= FMath::Exp(-Dt * 6.f); return; }
	if (Z.From > 0.f) { Z.From -= Dt; if (!bWay) Go = Dir(Z.Yaw); }
	for (const FJadeZombie& O : All)                               // room for each other
	{
		if (&O == &Z || O.Hp <= 0.f) continue;
		const FVector2D D = Z.At - O.At;
		const double L = D.Size();
		if (L > .82 || L < 1e-4) continue;
		Go += D / L * (.82 - L) * 1.7;
		if (L < .46) Z.At += D / L * (.46 - L) * .5;
	}
	Z.Bend += Dt;
	const bool bRunner = Z.Kind == JadeDead::Runner;
	const double Sway = bRunner ? .10 : .22 * FMath::Sin(Z.Bend * 1.7) * Z.Side, Want = FMath::Atan2(Go.Y, Go.X) + (Far > 3. ? Sway : 0.);
	Turn(Z, Want, Dt * (bRunner ? 7. : 4.2));
	const double Off = FMath::Abs(Near(Want - Z.Yaw)), Pace = Who && Far < JadeDead::Reach - .3 ? 0. : Z.Pace * FMath::Max(.15, FMath::Cos(FMath::Min(Off, 1.5)));
	Z.Speed += static_cast<float>((Pace - Z.Speed) * (1. - FMath::Exp(-Dt * 5.)));
	Z.At += Dir(Z.Yaw) * Z.Speed * Dt;
	Plan->KeepOut(Z.At, .25, 3);
}

bool FJadeHorde::Hit(int32 Id, float N, uint8 Part, int32 By, uint8 How, const FVector2D& Way)
{
	FJadeZombie* Z = All.FindByPredicate([Id](const FJadeZombie& Q) { return Q.Id == Id; });
	return Z && Struck(*Z, N, Part, By, How, Way);
}

bool FJadeHorde::Struck(FJadeZombie& Z, float N, uint8 Part, int32 By, uint8 How, const FVector2D& Way)
{
	if (Z.Hp <= 0.f || !(N > 0.f)) return false;
	const bool bCounter = Z.State == JadeDead::Swipe && !Z.bStruck;
	const int32 Prey = Z.Prey;
	Z.Hp -= N;
	if (Z.Hp <= 0.f)
	{
		Put(Z, FVector2D::DotProduct(Dir(Z.Yaw), Way) > .2 ? JadeDead::Front : JadeDead::Back);
		Z.Speed = 0.f;
		if (OnOut) OnOut(Z, { By, How, bCounter, bCounter && Prey != By });
		return true;
	}
	if (How != JadeDead::Burn && Z.State != JadeDead::Reel && (Part == JadeDead::Head || How == JadeDead::Blade || (Part == JadeDead::Leg && FMath::RandBool()) || N > 60.f || FMath::FRand() < .16f) && !(Z.Kind == JadeDead::Heavy && N < 70.f)) Put(Z, JadeDead::Reel);
	Z.At += Way * .05;
	return false;
}

void FJadeHorde::Shove(const FVector2D& At, double Far)
{
	for (FJadeZombie& Z : All)
	{
		const FVector2D D = Z.At - At;
		const double L = D.Size();
		if (Z.Hp <= 0.f || L > Far) continue;
		Put(Z, JadeDead::Reel);
		Z.At += D / FMath::Max(L, .001) * (Far - L) * .5;
		Plan->KeepOut(Z.At, .25, 4);
	}
}
