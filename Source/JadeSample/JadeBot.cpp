#include "JadeBot.h"
#include "JadeBattle.h"
#include "JadeLoot.h"

namespace
{
	const FJadeAim Skills[] = {
		{ TEXT("Easy"), 1.05f, .075f, 1.9f, 4800.f, 4.5f, 2.f, 5.f, .8f, 1.6f, .42f, .45f },
		{ TEXT("Medium"), .62f, .050f, 1.4f, 6000.f, 7.f, 3.f, 7.f, .5f, 1.1f, .62f, .8f },
		{ TEXT("Hard"), .34f, .030f, .9f, 7800.f, 10.f, 4.f, 10.f, .25f, .65f, .85f, 1.f } };
	float Some(float A, float B) { return FMath::FRandRange(A, B); }
	float Near2(float A) { return FMath::UnwindRadians(A); }
}

const FJadeAim& FJadeAim::Of(int32 Level) { return Skills[FMath::Clamp(Level, 0, 2)]; }

void FJadeBot::Start(int32 InId, int32 Level, const FVector2D& InSpot, float InJumps, float InOpens)
{
	*this = FJadeBot();
	Id = InId; Skill = &FJadeAim::Of(Level); Spot = InSpot; Jumps = InJumps; Opens = InOpens;
	Wob = Some(0.f, 50.f); Side = FMath::RandBool() ? 1.f : -1.f; NextLook = Some(0.f, .2f);
	bGot[static_cast<int32>(EJadeGun::Knife)] = true;
}

// ---------------------------------------------------------------- in the air
void FJadeBot::Fly(float Dt, AJadeBattle& B)
{
	if (Sky == ESky::Plane)
	{
		Pos = B.Hatch(); Vel = B.Flying();
		if (B.Clock < Jumps) return;
		Sky = ESky::Fall; Fell = 0.f; Vel = B.Flying() * .9 + FVector(0., 0., -100.);
		return;
	}
	Fell += Dt;
	const double Floor = B.Ground().High(Spot), High = Pos.Z - Floor;
	const FVector2D To = Spot - FVector2D(Pos);
	const double Far = To.Size();
	const FVector2D Dir = Far > 1. ? To / Far : FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
	if (Sky == ESky::Fall)
	{
		const double Dive = FMath::Clamp((High - Opens) / 6000., 0., 1.) * .7, Most = 4400. + 1800. * Dive;
		Vel.Z -= 981. * (1. - FMath::Square(FMath::Min(0., Vel.Z) / Most)) * Dt;
		const FVector2D Want = Dir * FMath::Min(1500., Far * .5);
		const double K = 1. - FMath::Exp(-Dt * .9);
		Vel.X += (Want.X - Vel.X) * K; Vel.Y += (Want.Y - Vel.Y) * K;
		Bend[1] = static_cast<float>(Dive);
		if (High < Opens) { Sky = ESky::Hang; Fell = 0.f; }
	}
	else
	{
		const float Open = FMath::Min(1.f, Fell / 1.25f);
		const double Left = FMath::Max(.6, High / 560.), Fast = FMath::Clamp(Far / Left, 0., 1250.);
		const FVector2D Want = Dir * Fast;
		const double K = 1. - FMath::Exp(-Dt * (1.1 + 1.6 * Open)), KZ = 1. - FMath::Exp(-Dt * (.4 + 2.6 * Open)), Flare = FMath::Clamp((550. - High) / 450., 0., 1.);
		Vel.X += (Want.X - Vel.X) * K; Vel.Y += (Want.Y - Vel.Y) * K; Vel.Z += (-560. * (1. - .55 * Flare) - Vel.Z) * KZ;
		Bend[1] = static_cast<float>(FMath::Clamp((Fast - 840.) / 520., -.8, 1.)); Bend[2] = static_cast<float>(Flare);
	}
	const float Goal1 = Vel.Size2D() > 60. ? static_cast<float>(FMath::Atan2(Vel.Y, Vel.X)) : Yaw, D = Near2(Goal1 - Yaw);
	const float Rate = FMath::Clamp(D * 2.4f, -1.1f, 1.1f);
	Yaw = Near2(Yaw + Rate * Dt); Face = Yaw;
	Bend[0] = FMath::Lerp(Bend[0], Rate * .8f, 1.f - FMath::Exp(-Dt * 3.f));
	Pos += Vel * Dt;
	if (Pos.Z > Floor + (Sky == ESky::Hang ? 8. : 0.)) return;
	FVector2D At(Pos);
	if (!B.Ground().Free(At)) B.Ground().Nearest(At, At);
	Pos = FVector(At, B.Ground().High(At)); Vel = FVector::ZeroVector; Was = At;
	Sky = ESky::None; Bend[0] = Bend[1] = Bend[2] = 0.f; Plan = Some(.2f, .7f); Drawn = .5f;
}

// ---------------------------------------------------------------- looking around
void FJadeBot::Watch(AJadeBattle& B)
{
	const AJadeBattle::FTarget* Best1 = nullptr;
	double Least = 1e12, Far = 0.;
	const FVector E = Head();
	for (const AJadeBattle::FTarget& T : B.Targets())
	{
		if (T.Id == Id) continue;
		const FVector To = T.Feet - Pos;
		const double D = To.Size2D();
		if (D > Skill->See * (T.Loud > 0.f ? 1.25 : T.Tall < 90.f && T.Id != Foe ? .42 : 1.) || D < 1.) continue;
		const float Off = FMath::Abs(Near2(static_cast<float>(FMath::Atan2(To.Y, To.X)) - Face));
		if (!(Off < 1.15f || D < 400. || T.Id == Foe || T.Id == Struck || (T.Loud > 0.f && D < 6000. && Off < 2.4f))) continue;
		const double V = D * (T.Id == Foe ? .6 : 1.) * (T.Id == Struck ? .6 : 1.);
		if (V >= Least || (!B.Sees(E, T.Feet + FVector(0., 0., T.Tall * .72)) && !B.Sees(E, T.Feet + FVector(0., 0., T.Tall * .94)))) continue;
		Best1 = &T; Least = V; Far = D;
	}
	if (Best1)
	{
		if (Best1->Id != Foe) { const bool bAgain = Best1->Id == Old && Time - Sure < 2.f; Foe = Best1->Id; Since = 0.f; Late = bAgain ? .1f : Skill->React * (.55f + static_cast<float>(Far) / 5500.f) * Some(.75f, 1.3f); Burst = 0; }
		else if (Time - Sure > 1.2f) { Since = 0.f; Late = Skill->React * .5f; }
		Old = Foe; Sure = Time; Last = Best1->Feet;
	}
	else if (Foe >= 0 && (!B.Target(Foe) || Time - Sure > 7.f)) Foe = -1;
}

void FJadeBot::Hear(const FVector& At, AJadeBattle& B)
{
	if (!bAlive || Sky != ESky::None || (Foe >= 0 && Time - Sure < .34f)) return;
	Noise = FVector2D(At); NoiseAt = Time;
	if (FVector::Dist(At, Pos) < 4000. && FMath::FRand() < .6f) { TurnTo = static_cast<float>(FMath::Atan2(At.Y - Pos.Y, At.X - Pos.X)); Turned = Some(.5f, 1.4f); }
}

// ---------------------------------------------------------------- where to
void FJadeBot::Send(const FVector2D& To, EWhy For, float Run, AJadeBattle& B, int32 Thing)
{
	Goal = To; Why = For; Run1 = Run; Item = Thing;
	Plan = For == EWhy::Hunt ? 1.4f : For == EWhy::Charge ? .8f : Some(3.f, 5.f);
	if (!B.Ground().Path(FVector2D(Pos), To, Path)) { Path.Reset(); Why = EWhy::None; Item = -1; Plan = Some(.4f, 1.f); }
}

int32 FJadeBot::Wish(const AJadeBattle& B) const
{
	const AJadeLoot* L = B.Things();
	const bool bHurt = Health < 55.f, bBare = !Ranged(), bLow = Rounds() < 24, bThin = Shield < 20.f && !bGot[static_cast<int32>(EJadeGun::Rifle)];
	if (!L || !(bHurt || bBare || bLow || bThin)) return -1;
	const AJadeBattle::FNow& Z = B.Zone1();
	int32 Best1 = -1;
	double Least = 9000.;
	for (int32 I = 0; I < L->All.Num(); ++I)
	{
		const AJadeLoot::FItem& It = L->All[I];
		if (It.bGone || (It.By >= 0 && It.By != Id)) continue;
		double W = 1.;
		switch (It.Kind)
		{
		case AJadeLoot::Crate: W = .8; break;
		case AJadeLoot::Medkit: if (Health > 70.f) continue; W = bHurt ? .5 : 1.; break;
		case AJadeLoot::Goshawk: if (bGot[1] && !bLow) continue; W = bBare ? .75 : .8; break;
		case AJadeLoot::Nightjar: if (bGot[2] || (bGot[1] && !bLow)) continue; W = .75; break;
		case AJadeLoot::Ammo: if (bBare && !bGot[1] && !bGot[2]) continue; W = .8; break;
		default: continue;
		}
		if (FVector2D::Distance(FVector2D(It.At), Z.NextAt) > Z.NextR + 1200.) continue;
		const double D = FVector::Dist2D(It.At, Pos) * W;
		if (D < Least) { Least = D; Best1 = I; }
	}
	return Best1;
}

void FJadeBot::Decide(AJadeBattle& B)
{
	const FVector2D P(Pos);
	const AJadeBattle::FNow& Z = B.Zone1();
	FRandomStream Dice(FMath::Rand());
	const double D = FVector2D::Distance(P, Z.NextAt);
	if (D > Z.NextR * .92 && (Z.bMoving || Z.Left < (D - Z.NextR) / 460. + 9.))
	{
		if (Why != EWhy::Zone || Path.IsEmpty() || FVector2D::Distance(Goal, Z.NextAt) > Z.NextR)
		{
			FVector2D Q = Z.NextAt;
			if (!B.Ground().Pick(Dice, Z.NextAt, Z.NextR * .7, Q)) B.Ground().Nearest(Z.NextAt, Q);
			Send(Q, EWhy::Zone, 1.f, B);
		}
		return;
	}
	if (const int32 I = Wish(B); I >= 0)
	{
		if (Item != I || Path.IsEmpty()) { B.Things()->All[I].By = Id; FVector2D Q(B.Things()->All[I].At); if (!B.Ground().Free(Q)) B.Ground().Nearest(Q, Q); Send(Q, EWhy::Loot, 1.f, B, I); }
		return;
	}
	if (Foe >= 0 && Time - Sure < 9.f && Health > 38.f && Ranged()) { Send(FVector2D(Last) + FVector2D(Some(-200.f, 200.f), Some(-200.f, 200.f)), EWhy::Hunt, .5f, B); return; }
	if (Time - NoiseAt < 5.f && Health > 55.f && Ranged() && FMath::FRand() < .22f) { NoiseAt = -99.f; Send(Noise + FVector2D(Some(-600.f, 600.f), Some(-600.f, 600.f)), EWhy::Hunt, .8f, B); return; }
	if (Why == EWhy::Wander && !Path.IsEmpty()) return;
	const bool bSoon = Z.Left < 25.f || Z.bMoving;
	if (FVector2D Q; B.Ground().Pick(Dice, bSoon ? Z.NextAt : Z.At, (bSoon ? Z.NextR : Z.R) * .82, Q)) Send(Q, EWhy::Wander, FMath::FRand() < .55f ? .85f : 0.f, B);
}

bool FJadeBot::Way(FVector2D& Out, AJadeBattle& B)
{
	const FVector2D P(Pos);
	while (!Path.IsEmpty())
	{
		const FVector2D D = Path[0] - P;
		const double Far = D.Size();
		if (Far < (Path.Num() > 1 ? 80. : 45.)) { Path.RemoveAt(0); continue; }
		Out = D / Far;
		return true;
	}
	if (Why == EWhy::None) return false;
	const EWhy Had = Why;
	const int32 Thing = Item;
	Why = EWhy::None; Item = -1;
	Plan = FMath::Min(Plan, Had == EWhy::Wander ? Some(.3f, 2.5f) : .1f);
	if (Had == EWhy::Loot && Thing >= 0) B.Took(*this, Thing);
	return false;
}

// ---------------------------------------------------------------- every picture
void FJadeBot::Toward(float ToYaw, float ToPitch, float Dt, float Rate)
{
	const float D = Near2(ToYaw - Face), K = 1.f - FMath::Exp(-Dt * Rate * 1.5f);
	Face = Near2(Face + FMath::Clamp(D * K, -Dt * Rate, Dt * Rate));
	Pitch += (FMath::Clamp(ToPitch, -1.f, .9f) - Pitch) * K;
}

void FJadeBot::Go(float Dt, const FVector2D& Dir, float Speed, AJadeBattle& B)
{
	const FJadeGround& G = B.Ground();
	const FVector2D Want = Dir * Speed;
	const double K = 1. - FMath::Exp(-Dt * 9.);
	Vel.X += (Want.X - Vel.X) * K; Vel.Y += (Want.Y - Vel.Y) * K; Vel.Z = 0.;
	const FVector2D P(Pos);
	FVector2D To = P + FVector2D(Vel) * Dt;
	for (const AJadeBattle::FTarget& T : B.Targets())                       // not through each other
	{
		if (T.Id == Id) continue;
		const FVector2D Off = To - FVector2D(T.Feet);
		const double E = Off.Size();
		if (E < 62. && E > .1 && FMath::Abs(T.Feet.Z - Pos.Z) < 150.) To += Off * ((62. - E) * .5 / E);
	}
	if (!G.Free(To) && G.Free(P))
	{
		if (G.Free(FVector2D(To.X, P.Y))) To.Y = P.Y; else if (G.Free(FVector2D(P.X, To.Y))) To.X = P.X; else To = P;
	}
	const double Z1 = G.High(To);
	Pos = FVector(To, Pos.Z + (Z1 - Pos.Z) * (1. - FMath::Exp(-Dt * 16.)));
	if (Dt > 0.f) Pace += (static_cast<float>((To - P).Size()) / Dt - Pace) * (1.f - FMath::Exp(-Dt * 6.f));
}

void FJadeBot::Unstick(float Dt, AJadeBattle& B)
{
	if ((Stuck += Dt) < 1.1f) return;
	Stuck = 0.f;
	const FVector2D P(Pos);
	const double D = FVector2D::Distance(P, Was);
	Was = P;
	if (D >= 35.) { Blocked = 0; return; }
	++Blocked;
	FRandomStream Dice(FMath::Rand());
	if (FVector2D Q; B.Ground().Pick(Dice, P, 400. + Blocked * 200., Q)) { TArray<FVector2D> New; if (B.Ground().Path(P, Q, New)) Path = MoveTemp(New); }
	Plan = .9f;
}

void FJadeBot::Shoot(AJadeBattle& B)
{
	const FJadeGun& G = Spec();
	const float Wide = (G.Sure + (G.Loose - G.Sure) * .35f * (1.f + Pace * .0025f)) * FMath::Sqrt(FMath::FRand()), A = Some(0.f, 6.283f), Y = Face + FMath::Cos(A) * Wide, P = Pitch + FMath::Sin(A) * Wide;
	--In[static_cast<int32>(Gun)]; ++Shots; Loud = 1.5f; Cool = G.Rate + (G.bAuto ? 0.f : Some(.05f, .22f));
	B.Shoots(*this, Head() + FVector(FMath::Cos(Face), FMath::Sin(Face), 0.) * 30., FVector(FMath::Cos(Y) * FMath::Cos(P), FMath::Sin(Y) * FMath::Cos(P), FMath::Sin(P)));
}

void FJadeBot::Think(float Dt, AJadeBattle& B)
{
	Time += Dt; Loud = FMath::Max(0.f, Loud - Dt);
	if (!bAlive)
	{
		// thrown up and back, and down again
		Fell += Dt;
		if (Fell < 1.2f) { Vel.Z -= 1750. * Dt; Pos += Vel * Dt; Pos.Z = FMath::Max(Pos.Z, B.Ground().High(FVector2D(Pos))); }
		return;
	}
	if (Sky != ESky::None) { Fly(Dt, B); return; }
	if ((NextLook -= Dt) <= 0.f) { NextLook = Some(.14f, .24f); Watch(B); }
	Plan -= Dt; Cool -= Dt; Swung = FMath::Max(0.f, Swung - Dt); Turned = FMath::Max(0.f, Turned - Dt); Drawn = FMath::Max(0.f, Drawn - Dt);
	if (const EJadeGun G1 = Best(); G1 != Gun && Reload <= 0.f) { Gun = G1; Drawn = .5f; }
	const int32 I = static_cast<int32>(Gun);
	if (Reload > 0.f && (Reload -= Dt) <= 0.f) { Reload = 0.f; const int32 More = FMath::Min(Spec().Of - In[I], Rest[I]); In[I] += More; Rest[I] -= More; }
	const auto Load = [&] { if (Reload <= 0.f && Drawn <= 0.f && Rest[I] > 0 && In[I] < Spec().Of) Reload = Spec().Load; };

	const AJadeBattle::FTarget* F = B.Target(Foe);
	const bool bSees = F && Time - Sure < .34f, bShoots = Spec().Of > 0;
	const FVector2D P(Pos);
	FVector2D Dir = FVector2D::ZeroVector;
	float Speed = 0.f;
	bool bPress = false, bFacing = false;
	bAim = false;
	if (bSees)
	{
		Since += Dt;
		const FVector2D To = FVector2D(F->Feet) - P;
		const double D = FMath::Max(1., To.Size());
		const FVector2D T = To / D;
		if (bShoots)
		{
			// the hand wanders, less the longer they have been at it, more when somebody is moving
			const FVector Aim1 = F->Feet + FVector(0., 0., F->Tall * (bHigh ? .93 : .68)) - Head();
			const float Clock1 = Time + Wob, W = Skill->Err * (.42f + 1.15f * FMath::Exp(-Since / Skill->Calm) + .13f * static_cast<float>(F->Speed.Size()) * .01f + .10f * Pace * .01f);
			const float Y = static_cast<float>(FMath::Atan2(Aim1.Y, Aim1.X)) + W * (FMath::Sin(Clock1 * 1.7f) + .6f * FMath::Sin(Clock1 * 3.9f + 1.f)), Q = static_cast<float>(FMath::Atan2(Aim1.Z, Aim1.Size2D())) + W * .55f * (FMath::Sin(Clock1 * 2.1f + 2.f) + .5f * FMath::Sin(Clock1 * 4.7f));
			Toward(Y, Q, Dt, Skill->Turn);
			bAim = bFacing = true;
			const double Keep = Gun == EJadeGun::Rifle ? 2000. : 1000., Off1 = D > Keep * 1.6 ? 1. : D < Keep * .45 ? -1. : 0.;
			if ((Flip -= Dt) <= 0.f) { Flip = Some(.7f, 2.f); Side = FMath::FRand() < .25f ? 0.f : -(Side != 0.f ? Side : FMath::RandBool() ? 1.f : -1.f); }
			const FVector2D Step(-T.Y * Side * Skill->Step + T.X * Off1 * .8, T.X * Side * Skill->Step + T.Y * Off1 * .8);
			if (Step.SizeSquared() > .04)
			{
				const FVector2D S = Step.GetClampedToMaxSize(1.);
				if (B.Ground().Free(P + S * 130.) && B.Inside(P + S * 200.)) { Dir = S; Speed = 330.f; } else Side = -Side;
			}
			if (Why == EWhy::Zone) if (FVector2D S; Way(S, B)) { Dir = S; Speed = 330.f; }
			const float Off = FMath::Abs(Near2(Y - Face)) + FMath::Abs(Q - Pitch);
			if (Since > Late && Off < .16f)
			{
				if (Pause > 0.f) Pause -= Dt;
				else if (Burst <= 0) { Burst = FMath::CeilToInt(Some(Skill->BurstA, Skill->BurstB) * (Spec().bAuto ? 1.f : .6f)); bHigh = FMath::FRand() < .16f; }
				bPress = Burst > 0 && Pause <= 0.f;
			}
			if (In[I] == 0) Load();
		}
		else if (D < 1100. || Path.IsEmpty())
		{
			// with the knife: straight at them
			if (Why != EWhy::Charge) Path.Reset();
			if (B.Ground().Clear(P, FVector2D(F->Feet))) { Dir = T; Path.Reset(); Why = EWhy::None; }
			else { if (Path.IsEmpty() || Plan <= 0.f) Send(FVector2D(F->Feet), EWhy::Charge, 1.f, B); if (FVector2D S; Way(S, B)) Dir = S; }
			Speed = D > 240. ? 520.f : 250.f;
			if (D < 140.) Dir = FVector2D::ZeroVector;
			Toward(static_cast<float>(FMath::Atan2(T.Y, T.X)), 0.f, Dt, Skill->Turn * 1.4f);
			bFacing = D < 230.;
			if (D < 195. && Cool <= 0.f && Drawn <= 0.f && Since > Late * .5f) { ++Acts; Act = static_cast<uint8>(Acts & 1 ? EJadeAct::Away : EJadeAct::Stab); Cool = .52f + .5f / Skill->Step; Swung = .24f; }
		}
		else { if (FVector2D S; Way(S, B)) { Dir = S; Speed = 520.f; } if (Plan <= 0.f) Decide(B); }
	}
	else
	{
		if (Plan <= 0.f) { Plan = Some(.8f, 1.4f); Decide(B); }
		if (FVector2D S; Way(S, B)) { Dir = S; Speed = Run1 > .95f ? 520.f : Run1 > .7f ? 440.f : Run1 > .3f ? 330.f : 165.f; }
		if (bShoots && In[I] < Spec().Of * .45f) Load();
		if (Dir.IsNearlyZero()) { if (Turned > 0.f) Toward(TurnTo, 0.f, Dt, Skill->Turn * .6f); else Toward(Yaw + FMath::Sin(Time * .7f + Wob) * .5f, 0.f, Dt, 1.2f); }
		else { Toward(static_cast<float>(FMath::Atan2(Dir.Y, Dir.X)), 0.f, Dt, 6.f); }
	}
	if (Swung > 0.f && Swung - Dt <= 0.f) if (const AJadeBattle::FTarget* Now1 = B.Target(Foe)) if (FVector::Dist2D(Now1->Feet, Pos) < 205.) B.Stabs(*this, Foe);
	bRun = Speed > 400.f && !bAim;
	Go(Dt, Dir, Speed, B);
	const float Goal1 = bFacing || Pace < 40.f ? Face : static_cast<float>(FMath::Atan2(Vel.Y, Vel.X));
	Yaw = Near2(Yaw + Near2(Goal1 - Yaw) * (1.f - FMath::Exp(-Dt * 13.f)));
	if (!Dir.IsNearlyZero()) Unstick(Dt, B); else { Stuck = 0.f; Was = FVector2D(Pos); }
	for (int32 K = 0; K < 2 && bPress && bAlive && Burst > 0 && In[I] > 0 && Reload <= 0.f && Drawn <= 0.f && Cool <= 0.f; ++K) { Shoot(B); if (--Burst <= 0) Pause = Some(Skill->PauseA, Skill->PauseB); }
}

// ---------------------------------------------------------------- hit, and what it finds
bool FJadeBot::Hit(float Much, int32 By, const FVector& Way1, bool bBlast)
{
	if (!bAlive) return false;
	const float Kept = By < 0 ? 0.f : FMath::Min(Shield, Much * .7f);
	Shield -= Kept; Health -= Much - Kept; Struck = By;
	if (By >= 0 && !(Foe >= 0 && Time - Sure < .34f)) { TurnTo = static_cast<float>(FMath::Atan2(-Way1.Y, -Way1.X)); Turned = 1.2f; Plan = FMath::Min(Plan, .3f); }
	if (Health > 0.f) return false;
	bAlive = false; Health = 0.f; Fell = 0.f; Reload = 0.f; bAim = bRun = false;
	Sky = ESky::None;
	const FVector Flat = Way1.GetSafeNormal2D();
	Vel = Flat * (bBlast ? 650. : 420.) + FVector(0., 0., bBlast ? 900. : 640.);
	return true;
}

void FJadeBot::Give(int32 Kind)
{
	const EJadeGun G = AJadeLoot::Gun(Kind);
	const int32 I = static_cast<int32>(G);
	if (G == EJadeGun::Rifle || G == EJadeGun::Pistol)
	{
		if (bGot[I]) Rest[I] = FMath::Min(240, Rest[I] + AJadeLoot::Rounds(G));
		else { bGot[I] = true; In[I] = JadeArms::Of(G).Of; Rest[I] = AJadeLoot::Rounds(G) - In[I]; }
	}
	else if (Kind == AJadeLoot::Ammo) { for (int32 K = 1; K <= 2; ++K) if (bGot[K]) Rest[K] = FMath::Min(240, Rest[K] + AJadeLoot::Rounds(static_cast<EJadeGun>(K))); }
	else if (Kind == AJadeLoot::Medkit) Health = FMath::Min(100.f, Health + 60.f);
	else if (Kind == AJadeLoot::Armor) Shield = FMath::Min(100.f, Shield + 60.f);
}

void FJadeBot::Shown(FJadeState& S) const
{
	const auto Byte = [](float V) { return static_cast<int8>(FMath::RoundToInt(FMath::Clamp(V, -1.f, 1.f) * 100.f)); };
	S.Feet = FVector3f(Pos); S.Speed = FVector3f(bAlive ? Vel : FVector::ZeroVector);
	S.Yaw = FMath::RadiansToDegrees(Yaw); S.LookYaw = FMath::RadiansToDegrees(Face); S.LookPitch = FMath::RadiansToDegrees(Pitch);
	S.Gun = static_cast<uint8>(Sky == ESky::None ? Gun : EJadeGun::None); S.Shots = Shots; S.Act = Act; S.Acts = Acts;
	S.Sky = static_cast<uint8>(Sky);
	for (int32 I = 0; I < 3; ++I) S.Bend[I] = Byte(Bend[I]);
	S.Flags = (Gun != EJadeGun::None ? FJadeState::Rifle : 0) | (bAim ? FJadeState::Aim : 0) | (bRun && Pace > 300.f ? FJadeState::Run : 0) | (Reload > 0.f ? FJadeState::Reload : 0) | (bAlive ? 0 : FJadeState::Down);
}
