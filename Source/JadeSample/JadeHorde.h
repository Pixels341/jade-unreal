// The numbers and the thinking of the game Last Stop, as in the browser game (squad/rules.js and squad/horde.js): waves, points, upgrades, and how the dead find somebody,
// strike and fall. No pictures and no sound in here. Metres, in the frame of the station's plan; angles in radians, 0 along X.
#pragma once
#include "CoreMinimal.h"
#include "JadeStation.h"

namespace JadeDead
{
	enum EState : uint8 { Come, Swipe, Reel, Back, Front, Howl };
	enum EKind : uint8 { Walker, Runner, Heavy };
	enum EPart : uint8 { Head, Body, Arm, Leg };
	enum EHow : uint8 { Shot, Blade, Burn };

	/** Hp: what it takes, Slow to Quick: metres in a second, Harm: one blow, Worth: points for getting one. */
	struct FKind { const TCHAR* Word; float Hp, Slow, Quick, Harm, Size; int32 Worth; };
	inline constexpr FKind Kinds[] = { { TEXT(""), 100.f, .95f, 1.7f, 10.f, 1.f, 200 }, { TEXT("RUNNER"), 72.f, 3.5f, 4.3f, 8.f, .97f, 280 }, { TEXT("HEAVY"), 420.f, 1.25f, 1.6f, 24.f, 1.15f, 650 } };
	struct FLevel { const TCHAR* Name; float Harm, Many, Tough; };
	inline constexpr FLevel Levels[] = { { TEXT("Easy"), .6f, .8f, .85f }, { TEXT("Medium"), 1.f, 1.f, 1.f }, { TEXT("Hard"), 1.4f, 1.25f, 1.2f } };
	struct FWave { int32 N = 0, Total = 0, Most = 0; float Gap = 1.f, Runner = 0.f, Heavy = 0.f, Tough = 1.f, Harm = 1.f; const TCHAR* Name = TEXT(""); };
	/** What a wave is made of. N: from 1. */
	FWave Wave(int32 N, int32 Players, int32 Level);

	constexpr float Land = .45f, SwipeTime = 1.15f, Reach = 1.55f, Gone = 9.f, Overdrive = 8.f;
	constexpr int32 Stake = 1500;

	/** What can be chosen after a wave. Most: how often; 0: it works at once and is gone. */
	enum ECard : uint8 { Steady, Loads, Quick, Pockets, Fuse, Clean, Roller, Coat, Wind, Over, Signal, Patch, Crates, Cash, Cards };
	struct FCard { const TCHAR* Group; const TCHAR* Name; const TCHAR* Text; int32 Most; };
	const FCard& Card(int32 Which);
	/** Three different ones out of three different groups. */
	TArray<int32> Draw(const uint8 (&Rank)[Cards], float Health, float Ammo);

	/** The wheel: what it can stop at, and how often. */
	struct FStop { const TCHAR* Text; int32 Often; };
	enum EStop : uint8 { FullAmmo, FirstAid, Double, Charge, TwoFlares, Jackpot, Nothing, Runners, Stops };
	const FStop& Stop(int32 Which);
	int32 Spin();
}

/** One player's points. Everything earned goes into a pot first. B puts it away safely, but shortens the chain; if the chain runs out by itself half of the pot is gone, and all of it for whoever goes down. */
struct FJadeScore
{
	int64 Safe = 0, Pot = 0;
	int32 Chain = 0, Longest = 0, Kills = 0, Heads = 0, Run = 0;
	float Left = 0.f, Last = -9.f, Charge = 0.f, Time = 0.f, Double = 0.f;
	bool bZone = false;
	uint8 Rank[JadeDead::Cards] = {};

	struct FTaken { int64 Points = 0; FString Words, Streak; };
	struct FKill { uint8 Part = JadeDead::Body, Kind = JadeDead::Walker; float Far = 8.f; bool bCounter = false, bSaved = false, bLast = false, bFire = false; };

	float Long() const { return 6.5f + 1.4f * Rank[JadeDead::Fuse]; }
	int32 Times() const { return FMath::Min(8, 1 + Chain / 3); }
	int32 Next() const { return Times() >= 8 ? 0 : 3 - Chain % 3; }
	int64 All() const { return Safe + Pot; }
	bool Two() const { return bZone || Double > 0.f; }
	/** A hit that did not finish it. */
	FTaken Hit(uint8 Part);
	FTaken Kill(const FKill& How);
	int64 Bank(bool bAll = false);
	void Hurt() { Chain = FMath::Max(0, Chain - 3); }
	int64 Down() { const int64 N = Pot; Pot = 0; Chain = 0; Left = 0.f; return N; }
	/** Gives what was lost when the chain ran out. bHold: between two waves time stands still. */
	int64 Tick(float Dt, bool bHold);

private:
	FTaken Take(int32 N, const TArray<FString>& Words);
};

struct FJadeZombie
{
	uint8 Id = 0, Kind = 0, State = 0, Face = 0, Look = 0;
	int8 Prey = -1;
	bool bStruck = false;
	FVector2D At = FVector2D::ZeroVector;
	double Yaw = 0.;
	float Hp = 1.f, Full = 1.f, Pace = 1.f, Harm = 1.f, Speed = 0.f, T = 0.f, Cool = 0.f, From = 0.f, Side = 1.f, Bend = 0.f;
};

/** Runs on the computer of whoever hosts. */
class FJadeHorde
{
public:
	struct FPlayer { int32 Id = 0; FVector2D At = FVector2D::ZeroVector; bool bAlive = false; };
	struct FFlare { FVector2D At; float Left; int32 By; };
	struct FOut { int32 By = 0; uint8 How = 0; bool bCounter = false, bSaved = false; };

	TArray<FPlayer> Players;
	TArray<FFlare> Flares;
	TArray<FJadeZombie> All;
	int32 Level = 1;
	TFunction<void(int32, float, const FVector2D&)> OnHurt;
	TFunction<void(const FJadeZombie&, const FOut&)> OnOut;
	TFunction<void()> OnClear;

	void Make(const FJadePlan& InPlan);
	const JadeDead::FWave& Begin(int32 N);
	void Clear() { All.Reset(); Flares.Reset(); Left = 0; bOn = false; }
	int32 Alive() const { int32 N = 0; for (const FJadeZombie& Z : All) N += Z.Hp > 0.f; return N; }
	int32 Remain() const { return Left + Alive(); }
	bool Spawn(int32 Kind = -1);
	void Step(float Dt);
	/** Way: where the shot went. */
	bool Hit(int32 Id, float N, uint8 Part, int32 By, uint8 How, const FVector2D& Way);
	/** Everybody near is thrown back, when somebody gets up again. */
	void Shove(const FVector2D& At, double Far = 4.5);

private:
	const FJadePlan* Plan = nullptr;
	FJadeField Field, Lure;
	JadeDead::FWave Now;
	TArray<double> Busy;
	bool bOn = false;
	int32 Left = 0, Count = 0;
	float Wait = 0.f, Think = 0.f;
	double Time = 0.;

	int32 Den() const;
	void Put(FJadeZombie& Z, uint8 State) { Z.State = State; Z.T = 0.f; Z.bStruck = false; }
	void Move(FJadeZombie& Z, float Dt);
	bool Struck(FJadeZombie& Z, float N, uint8 Part, int32 By, uint8 How, const FVector2D& Way);
	bool Straight(const FVector2D& A, const FVector2D& B) const;
};
