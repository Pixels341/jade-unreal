// Tennis without anything that is drawn: how the ball flies, which shot somebody plays, and how points are counted. Taken over from the browser game (src/tennis: ball.js, court.js, shots.js, score.js).
// Places are the court's own, in metres: X across, Y up from the ground, Z along; the net stands at Z = 0. Side: -1 or 1, the half somebody plays on.
#pragma once
#include "CoreMinimal.h"

namespace JadeCourt
{
	inline constexpr double Long = 11.885, Single = 4.115, Service = 6.40, Fence = 3.0, HalfWide = 8.3, HalfLong = 17., Ball = .0335, Step = 1. / 240., Gravity = 9.81;
	/** Where its middle is on the map, metres, and how high its ground lies. */
	inline constexpr double MidX = 17.3, MidZ = 4.6, Top = .12;
	inline FVector World(const FVector& P) { return FVector(MidX + P.X, MidZ + P.Z, Top + P.Y) * 100.; }
	inline FVector Local(const FVector& W) { return FVector(W.X / 100. - MidX, W.Z / 100. - Top, W.Y / 100. - MidZ); }
	/** How high the net is there; 0 beside the posts. */
	double Net(double X);
	/** Somebody stays on their own half, inside the fence. */
	void Keep(FVector& P, int32 Side);
	inline bool Inside(const FVector& W, double More) { const FVector P = Local(W); return FMath::Abs(P.X) < HalfWide + More && FMath::Abs(P.Z) < HalfLong + More && P.Y > -2. && P.Y < 4.; }
}

enum class EJadeBall : uint8 { None, Bounce, Net, Tape, Fence };

/** Flies in fixed steps, so that both computers work it out alike. Spin: 1 much topspin, -1 much slice. */
struct FJadeBall
{
	FVector P = FVector(0., 1., 0.), V = FVector::ZeroVector;
	double Spin = 0.;
	bool bStill = false;
	void Set(const FVector& InP, const FVector& InV, double InSpin = 0.) { P = InP; V = InV; Spin = InSpin; bStill = false; }
	EJadeBall Step();
};

/** One point of the way the ball will take. Hops: how often it has touched the ground by then. */
struct FJadeWayPoint { FVector P; double T; int32 Hops; };

/** The strokes; the first five are also what somebody can take back for. */
enum class EJadeStroke : uint8 { Fore, Back, ForeSlice, BackSlice, Over };
enum class EJadeHow : uint8 { Drive, Slice, Lob, Smash, Volley, Serve };

/** The best place to meet a ball. */
struct FJadeMeet { FVector Spot = FVector::ZeroVector, At = FVector::ZeroVector; double T = 9.; EJadeStroke Kind = EJadeStroke::Fore; bool bAny = false; };
struct FJadeShot { FVector V = FVector::ZeroVector; double Spin = 0.; EJadeHow How = EJadeHow::Drive; };
struct FJadeTimed { double Side = 0., Power = .5, Good = 1., Deep = .3; const TCHAR* Word = TEXT(""); };
struct FJadeBox { double X0 = 0., X1 = 0., Z0 = 0., Z1 = 0.; };

namespace JadeShots
{
	/** You run by yourself and only swing: the best moment to start is this many seconds before the ball is there; so much earlier or later it is still hit. */
	inline constexpr double Best = .20, Early = .24, Late = .20;
	double Luck();
	/** From the court to somebody who looks at the net: X to the right, Y forward. */
	inline FVector2D Seen(const FVector& P, const FVector& Me, int32 Side) { return FVector2D((P.X - Me.X) * Side, (Me.Z - P.Z) * Side); }
	EJadeStroke For(const FVector2D& S, double High);
	double Strain(const FVector2D& S, double High, EJadeStroke Kind);
	bool Within(const FVector2D& S, double High);
	TArray<FJadeWayPoint> Way(const FJadeBall& Ball, double Seconds, int32 Every, int32 Hops);
	FJadeMeet Meet(const TArray<FJadeWayPoint>& Way, const FVector& From, int32 Side, double Speed, double Wait);
	struct FPlan { EJadeHow How = EJadeHow::Drive; double Side = 0., Deep = .3, Power = .5, Good = 1.; EJadeStroke Stroke = EJadeStroke::Fore; bool bVolley = false, bLow = false; };
	FJadeShot Shot(const FVector& P, int32 Side, const FPlan& Plan);
	/** What the moment does: hit early a forehand goes left, late right; a backhand the other way round. Far off it goes wide. */
	FJadeTimed Timed(double Off, EJadeStroke Kind, double Force);
	FJadeBox Box(int32 Side, bool bEven);
	FVector ServePlace(int32 Side, bool bEven);
	FVector WaitPlace(int32 Side, bool bEven);
	FJadeShot Serve(const FVector& P, int32 Side, bool bEven, double To, double Power, double Good, bool bSecond);
}

/** Points, games and the match. */
struct FJadePoints
{
	enum class EWon : uint8 { Point, Game, Match };
	struct FLength { const TCHAR* Name; const TCHAR* About; int32 Games, Lead, Tie; };
	static const FLength Lengths[3];
	int32 Length = 1, Points[2] = {}, Games[2] = {}, First = 0, Server = 0, Winner = -1;
	bool bTie = false;
	void Start(int32 InLength, int32 InFirst) { *this = FJadePoints(); Length = FMath::Clamp(InLength, 0, 2); First = Server = InFirst ? 1 : 0; }
	/** Whether the next serve comes from the right-hand side. */
	bool Even() const { return (Points[0] + Points[1]) % 2 == 0; }
	EWon Win(int32 Who);
	FString Shown(int32 Who) const;
	/** What the umpire says, the server's points first. */
	FString Call(const FString (&Names)[2]) const;
	/** One point more and something is won. */
	const TCHAR* Chance() const;
	TArray<float> Pack() const;
	bool Read(const TArray<float>& N, int32 From);
};

/** One rally: is told about every hit and everything that happens to the ball, and says when it is over. */
struct FJadeRally
{
	enum class EWhy : uint8 { Out, Net, Winner, Ace, Double, Fault, Let };
	int32 By = -1, Side = 0, Hops = 0, Shots = 0;
	bool bOver = true, bServe = false, bTape = false;
	FJadeBox Box;
	void Hit(int32 Who, int32 InSide, bool bInServe = false, bool bEven = false);
	/** True when it is over. To: who gets the point, -1: once more. */
	bool Event(EJadeBall What, const FVector& P, int32& To, EWhy& Why);
	static const TCHAR* Word(EWhy Why);
};
