// The race circuit as numbers: where the road runs, how it bends, where the barriers stand and the quickest way round. Content/Jade/World/course.txt comes from Tools/from-game/course.mjs.
// Metres and the browser game's own directions in here: x and y on the ground, "left" as the driver sees it.
#pragma once
#include "CoreMinimal.h"

struct FJadeCourse
{
	struct FPoint { FVector2D At, Way; double High = 0., Bend = 0., Wide[2] = {}, Line = 0.; };      // Bend: per metre, to the left above 0. Wide: the barrier on the left and on the right. Line: how far left a good driver is
	struct FSpot { double I = 0., Left = 0.; FVector2D Way; };
	TArray<FPoint> Points;
	double Long = 0., Step = 2., Half = 6.5;

	/** Where it lies in the world. */
	static const FVector Origin;
	static FVector World(const FVector2D& P, double Up) { return Origin + FVector(P.X, P.Y, Up) * 100.; }
	static FVector2D Flat(const FVector& At) { return FVector2D(At - Origin) / 100.; }
	/** Whether a place in the world is at the circuit at all. */
	static bool Holds(const FVector& At) { const FVector D = At - Origin; return FMath::Abs(D.X) < 45000. && FMath::Abs(D.Y) < 45000.; }

	bool Load();
	int32 Num() const { return Points.Num(); }
	int32 Wrap(int32 I) const { const int32 N = Points.Num(); return ((I % N) + N) % N; }
	/** Where a place is along the lap, with fractions, and how far left of the middle. From: only look close to this number; below 0 everywhere. */
	FSpot Where(const FVector2D& P, double From = -1.) const;
	/** A place beside the middle line, and which way the road goes there (radians, Unreal's direction). */
	FVector2D At(double I, double Left = 0., double* Turn = nullptr) const;
	template <typename F> double Value(double I, F Get) const { const double N = Points.Num(), G = FMath::Fmod(FMath::Fmod(I, N) + N, N); const int32 K = FMath::Min(static_cast<int32>(G), Points.Num() - 1); return FMath::Lerp(static_cast<double>(Get(Points[K])), static_cast<double>(Get(Points[(K + 1) % Points.Num()])), G - K); }
	double Line(double I) const { return Value(I, [](const FPoint& P) { return P.Line; }); }
	double High(double I) const { return Value(I, [](const FPoint& P) { return P.High; }); }
	double Wide(double I, bool bRight) const { return Value(I, [bRight](const FPoint& P) { return P.Wide[bRight ? 1 : 0]; }); }
	/** How fast a car can go at each point of the best line, m/s. Side, Stop: how hard it corners and brakes in m/s². */
	TArray<float> Pace(double Side, double Stop, double Top) const;
	/** The boxes on the grid: 0 is in front. */
	double Slot(int32 K, double& Left) const { Left = K % 2 ? -3. : 3.; return Points.Num() - (9. + K * 8.5) / Step; }
};

/** Follows a car round the lap. */
struct FJadeLap
{
	double I = 0., Run = 0., Best = 0., Left = 0.;          // Run: points of the middle line since the start, below 0 on the grid
	float Along = 0.f, Wrong = 0.f;                            // m/s along the road; seconds of driving the wrong way
	void Reset(const FJadeCourse& C, const FVector2D& P);
	void Tick(const FJadeCourse& C, const FVector2D& P, const FVector2D& Speed, const FVector2D& Looks, float Dt);
	int32 Laps(const FJadeCourse& C) const { return FMath::Max(0, FMath::FloorToInt32(Best / C.Num())); }
};

/** How good the computer drivers are. */
struct FJadeSkill { const TCHAR* Name; float Speed, Stop, Push; };
namespace JadeSkills { inline constexpr FJadeSkill All[] = { { TEXT("Easy"), .80f, 5.6f, .84f }, { TEXT("Medium"), .895f, 7.2f, .94f }, { TEXT("Hard"), .97f, 8.6f, 1.f } }; }

/** One computer driver: only gives the same orders a player gives with the keys. */
struct FJadePilot
{
	struct FOther { double Run, Left; float Along, HalfLong; };
	struct FBody { FVector2D At, Looks; float Ahead, HalfLong, Wheelbase, Lock, Grip; };         // metres, m/s, radians, m/s²
	struct FOrder { float Drive = 0.f, Steer = 0.f; };                                           // Steer to the right above 0

	FJadeLap Lap;
	void Begin(const FJadeCourse& C, int32 Level, float InTalent, int32 Seed, float Side, float Stop, float Top);
	/** Ahead: how far the best player is in front of this car, in points of the lap. */
	FOrder Think(const FJadeCourse& C, float Dt, const FBody& B, TConstArrayView<FOther> Others, double Ahead);
	bool Lost() const { return Tries >= 3 || Lap.Wrong > 6.f; }
	void Saved() { Tries = 0; Stuck = Back = 0.f; Lap.Wrong = 0.f; }

private:
	const FJadeSkill* Skill = &JadeSkills::All[1];
	TArray<float> Pace;
	float Talent = .5f, Off = 0.f, Stuck = 0.f, Back = 0.f, Mood = 0.f, Clock = 0.f, Delay = 0.f, Best = 1.f;
	int32 Tries = 0;
};
