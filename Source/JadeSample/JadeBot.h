// The head of one of the computer's opponents in the battle royale: looking, wandering, looting, running from the zone, aiming and shooting. The numbers are those of the browser game.
#pragma once
#include "CoreMinimal.h"
#include "JadeArms.h"
#include "JadeLink.h"

class AJadeBattle;

struct FJadeAim
{
	const TCHAR* Name;
	float React, Err, Calm, See, Turn, BurstA, BurstB, PauseA, PauseB, Harm, Step;
	static const FJadeAim& Of(int32 Level);
};

class FJadeBot
{
public:
	enum class ESky : uint8 { None, Plane, Fall, Hang };
	enum class EWhy : uint8 { None, Wander, Loot, Zone, Hunt, Charge };

	int32 Id = 10;
	const FJadeAim* Skill = nullptr;
	bool bAlive = true;
	ESky Sky = ESky::Plane;
	FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector;   // the feet
	float Health = 100.f, Shield = 0.f, Loud = 0.f;
	EJadeGun Gun = EJadeGun::Knife;

	void Start(int32 InId, int32 Level, const FVector2D& InSpot, float InJumps, float InOpens);
	void Think(float Dt, AJadeBattle& B);
	void Shown(FJadeState& S) const;
	/** Somebody has hit it. True when that was the end. */
	bool Hit(float Much, int32 By, const FVector& Way, bool bBlast);
	void Hear(const FVector& At, AJadeBattle& B);
	void Give(int32 Kind);
	bool Ranged() const { return Has(EJadeGun::Rifle) || Has(EJadeGun::Pistol); }
	const FJadeGun& Spec() const { return JadeArms::Of(Gun); }
	float Bias() const { return Skill->Harm; }

private:
	bool bGot[JadeArms::Count] = {};
	int32 In[JadeArms::Count] = {}, Rest[JadeArms::Count] = {};
	uint8 Shots = 0, Acts = 0, Act = 0;
	float Time = 0.f, NextLook = 0.f, Face = 0.f, Pitch = 0.f, Yaw = 0.f, Wob = 0.f, Since = 0.f, Late = 0.f, Flip = 1.f, Pause = 0.f, Plan = 0.f, Reload = 0.f, Cool = 0.f, Drawn = 0.f, Sure = -9.f, Turned = 0.f, Stuck = 0.f, Swung = 0.f, Jumps = 0.f, Opens = 5200.f, Fell = 0.f, NoiseAt = -99.f, Pace = 0.f;
	float Bend[3] = {};
	int32 Foe = -1, Old = -1, Struck = -1, Item = -1, Burst = 0, Blocked = 0;
	float Side = 1.f, TurnTo = 0.f;
	bool bHigh = false, bAim = false, bRun = false;
	EWhy Why = EWhy::None;
	FVector2D Goal = FVector2D::ZeroVector, Spot = FVector2D::ZeroVector, Was = FVector2D::ZeroVector, Noise = FVector2D::ZeroVector;
	FVector Last = FVector::ZeroVector;
	TArray<FVector2D> Path;

	bool Has(EJadeGun G) const { const int32 I = static_cast<int32>(G); return bGot[I] && (G == EJadeGun::Knife || In[I] + Rest[I] > 0); }
	EJadeGun Best() const { return Has(EJadeGun::Rifle) ? EJadeGun::Rifle : Has(EJadeGun::Pistol) ? EJadeGun::Pistol : EJadeGun::Knife; }
	int32 Rounds() const { return (bGot[1] ? In[1] + Rest[1] : 0) + (bGot[2] ? In[2] + Rest[2] : 0); }
	FVector Head() const { return Pos + FVector(0., 0., 158.); }
	void Fly(float Dt, AJadeBattle& B);
	void Watch(AJadeBattle& B);
	void Send(const FVector2D& To, EWhy For, float Run, AJadeBattle& B, int32 Thing = -1);
	void Decide(AJadeBattle& B);
	int32 Wish(const AJadeBattle& B) const;
	bool Way(FVector2D& Out, AJadeBattle& B);
	void Toward(float ToYaw, float ToPitch, float Dt, float Rate);
	void Go(float Dt, const FVector2D& Dir, float Speed, AJadeBattle& B);
	void Unstick(float Dt, AJadeBattle& B);
	void Shoot(AJadeBattle& B);
	float Run1 = 0.f;
};
