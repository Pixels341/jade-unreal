// Pool: how the balls roll, spin, bounce and drop, the rules of eight-ball, and a computer that plays it. Only numbers, the same ones as in the browser game (venue/arcade/pool.js).
// x along the table, y across, metres, from the middle of the cloth. Ball 0 is the cue ball, 1-7 are solid, 8 is black, 9-15 are striped.
#pragma once
#include "CoreMinimal.h"

namespace JadePool
{
	constexpr double Long = 2.24, Wide = 1.12, R = .0286, Step = 1. / 480., Fastest = 7.6, HX = Long / 2., HY = Wide / 2., Spot = -Long / 4.;

	struct FBall { double X = 0., Y = 0., VX = 0., VY = 0., WX = 0., WY = 0., WZ = 0.; bool bIn = false; };
	struct FBalls { FBall B[16]; };
	struct FShot { double Angle = 0., Power = 0., Side = 0., High = 0.; };
	enum class ENoise : uint8 { Click, Cushion, Pocket };
	struct FNoise { ENoise What; double Power, X, Y; };

	FBalls Rack(int32 Seed);
	/** The tip meets the cue ball. */
	void Strike(FBall& B, const FShot& S);

	/** One moving table. */
	struct FTable
	{
		FBalls All;
		TArray<FNoise> Noise;
		TArray<int32, TInlineAllocator<16>> Sunk;
		int32 First = 0;
		bool bRail = false, bStill = true, bQuiet = false;
		double Time = 0.;
		void Clear() { First = 0; Sunk.Reset(); bRail = bStill = false; Time = 0.; }
		/** One four hundred and eightieth of a second. False: everything lies still. */
		bool Go();
		void Settle(double Most = 24.) { while (Time < Most && Go()) {} }
	private:
		void Meet(FBall& P, FBall& Q, double X, double Y, double D, int32 I, int32 J);
		void Bounce(FBall& B, const FVector2D& A, const FVector2D& C);
	};

	/** Where the cue ball would go: its middle at the first contact, which ball (or 0), the way that one leaves in, how far. */
	struct FSight { double X = 0., Y = 0., To = 0., Far = 9.; int32 Ball = 0; };
	FSight Sight(const FBalls& B, double Angle);
	bool Free(const FBalls& B, double X, double Y);
	FVector2D NearestFree(const FBalls& B, double X, double Y);

	enum class EKind : uint8 { None, Solid, Stripe, Eight };
	enum class EPhase : uint8 { Break, Aim, Place, Over };
	enum class ENote : uint8 { None, Scratch, Nothing, EightFirst, Wrong, NoCushion, Solids, Stripes, EightIn, EightFoul, EightEarly };
	/** Turn: whose shot; Group: what each player has to sink. */
	struct FState { int32 Turn = 0, Winner = -1; EKind Group[2] = { EKind::None, EKind::None }; EPhase Phase = EPhase::Break; ENote Note = ENote::None; };
	const TCHAR* Words(ENote N);
	inline EKind Kind(int32 N) { return N == 8 ? EKind::Eight : N < 8 ? EKind::Solid : EKind::Stripe; }
	int32 Left(const FBalls& B, EKind Group);
	/** What the player may hit first. */
	TArray<int32, TInlineAllocator<16>> Targets(const FState& S, const FBalls& B);
	/** After a shot. Was: the state before it, Before: the balls before it. May set balls back. */
	FState Judge(const FState& Was, const FBalls& Before, FTable& T);

	/** The computer at the table: it tries shots in its head, a few in every picture, until one is good. */
	class FThink
	{
	public:
		void Begin(const FState& S, const FBalls& B, double Shake);
		/** True once it knows what to do. */
		bool Go();
		FShot Shot;
	private:
		struct FIdea { FShot S; double Worth; };
		FState Is;
		FBalls Lie;
		TArray<FIdea> Ideas;
		int32 At = 0, Round = 0;
		double Off = .01, Best = -1e9, BestAngle = 0.;
		bool bDone = false;
		double Hand() const { return (FMath::FRand() + FMath::FRand() + FMath::FRand() - 1.5) * Off; }
	};
	/** Where it puts the cue ball when it has it in hand. */
	FVector2D PutDown(const FState& S, const FBalls& B);
}
