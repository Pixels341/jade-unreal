// Bowling: a heavy ball with spin on an oiled lane, ten pins that knock each other over, and the score sheet. Pure maths, the same on every computer.
// X across the lane (0 in the middle, + is the bowler's left), Y up, Z down the lane from the foul line. Metres, kilograms, seconds.
#pragma once
#include "CoreMinimal.h"

namespace JadeBowl
{
	inline constexpr double HALF = .527;
	inline constexpr double GUTTER = .235;
	inline constexpr double HEAD = 18.288;
	inline constexpr double DECK = 19.16;
	inline constexpr double BACK = 19.72;
	inline constexpr double BALL = .1085;
	inline constexpr double Step = 1. / 480.;
	inline constexpr double COM = .147;           // how high the middle of a standing pin is
	inline constexpr int32 AllPins = 1023;

	/** Where the pins stand: number 1 in front, then row by row. */
	const TArray<FVector2D>& Spots();

	enum class ENoise : uint8 { Ball, Pin, Deck, Drop, Side, Back, Gutter, Pit, Bumper };
	struct FNoise { ENoise What; double Speed, X, Z; };

	struct FPin
	{
		FVector P, V = FVector::ZeroVector, W = FVector::ZeroVector, Up = FVector(0., 1., 0.);
		FVector4 Q = FVector4(0., 0., 0., 1.);
		FVector Dots[6];
		double Still = 0., Rang = -1.;
		bool bAsleep = true, bGone = false;
		void See();
		double Give(const FVector& R, const FVector& N) const;
		void Push(const FVector& R, const FVector& N, double J);
		FVector At(const FVector& R) const { return V + FVector::CrossProduct(W, R); }
		void Wake() { bAsleep = false; Still = 0.; }
		bool Standing() const;
	};

	struct FThrow { double X = 0., Angle = 0., Speed = 7.8, Spin = 0.; bool bBumpers = false; };
	struct FBall { FVector P = FVector::ZeroVector, V = FVector::ZeroVector, W = FVector::ZeroVector; FVector4 Q = FVector4(0., 0., 0., 1.); int32 Gutter = 0; bool bGone = true, bBumpers = false; };

	struct FLane
	{
		FLane() { Set(AllPins); }
		FPin Pins[10];
		FBall Ball;
		double Time = 0., Hit = 0., Calm = 0.;
		bool bDone = true;
		TArray<FNoise> Noise;
		void Set(int32 Standing);
		void Roll(const FThrow& O);
		int32 Standing() const;
		/** One 480th of a second. False: everything lies still. */
		bool Go();
	private:
		void RollBall();
		void BallPin(FPin& P);
		void PinPin(FPin& P, FPin& Q);
		void Floor(FPin& P);
		void Rub(FPin& P, const FVector& R, const FVector& U, const FVector& N, double VN, double Most, FPin* Q = nullptr, const FVector& RQ = FVector::ZeroVector);
	};

	int32 Count(int32 Mask);
	/** One of the ten boxes: what stands in it, and the sum so far, -1 while it is open. */
	struct FBox { TArray<FString> Marks; int32 Total = -1; bool bFull = false; };
	struct FSheet { FBox Box[10]; int32 Frame = 0, Total = 0; bool bOver = false; };
	FSheet Sheet(const TArray<int32>& Rolls);
	/** Which pins stand for the next ball, after these were left. */
	int32 Next(const TArray<int32>& Rolls, int32 Standing);
	/** A computer's throw. */
	FThrow Robot(int32 Standing, double Skill = .6);
}
