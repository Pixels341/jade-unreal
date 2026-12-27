// Shooting hoops against the clock: small balls, a rim, a board. Pure maths. X to the player's left, Y up from the floor, Z from the player towards the board. Metres.
#pragma once
#include "CoreMinimal.h"

namespace JadeHoop
{
	inline constexpr double Ball = .088, RimY = 2.06, RimZ = 2.20, RimR = .195, BoardZ = 2.46, Time = 45., Hot = 15., Home = .75, Arc = 1.0, Slow = 3.4, Fast = 6.2, Step = 1. / 240.;
	inline constexpr int32 Balls = 4;
	inline constexpr double Off = -.30;            // the player's feet in front of the machine

	enum class ENoise : uint8 { Rim, Board, Swish, Bounce, Cold };
	struct FNoise { ENoise What; double Power; };
	struct FToss { FVector P, V; double T = 0.; int32 Touched = 0; bool bIn = false, bDone = false; };
	/** A ball that rolls back to the front. */
	struct FHome { double T, X, Z; };
	FToss Toss(double Side, double Power);
	/** The power that drops straight through the ring. */
	double Perfect();

	/** One round on one machine. */
	struct FRound
	{
		int32 Score = 0, Ready = Balls, Streak = 0;
		double Left = Time, Rest = 0.;
		TArray<FToss> Air;
		TArray<FHome> Back;
		TArray<FNoise> Noise;
		bool bMade = false, bClean = false;
		bool IsHot() const { return Left <= Hot; }
		bool Over() const { return Left <= 0. && Air.IsEmpty(); }
		bool Throw(double Side, double Power);
		/** bCounts: a hit counts here; otherwise the other computer says how many points there are. */
		void Go(double Dt, bool bCounts);
	private:
		bool Fly(FToss& B);
	};
	/** Where a ball on its way home is. */
	FVector Slope(const FHome& B);
}
