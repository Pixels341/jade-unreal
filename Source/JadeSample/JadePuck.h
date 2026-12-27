// Air hockey: the puck, the two mallets, goals, and a computer that plays. Only numbers, the same ones as in the browser game (venue/arcade/hockey.js).
// x along the table, y across, metres, from the middle. Side 0 defends x < 0, side 1 x > 0.
#pragma once
#include "CoreMinimal.h"

namespace JadePuck
{
	constexpr double HX = 1.12, HY = .555, Puck = .0413, Mallet = .0508, Goal = .175, Top = 6.4, Step = 1. / 480.;
	constexpr int32 Win = 7;
	struct FThing { double X = 0., Y = 0., VX = 0., VY = 0.; };
	struct FNoise { bool bPuck; double Power, X, Y; };
	struct FMind { double T = 0., Off = 0., Goal = 0., Hit = 0.; };

	struct FRink
	{
		FThing P, M[2];
		FVector2D Want[2];
		int32 Score[2] = { 0, 0 }, Owner = 0;
		bool bOut = false;
		double Idle = 0.;
		TArray<FNoise> Noise;
		FRink();
		/** The puck lies in front of this side. */
		void Serve(int32 Side);
		/** Where a mallet wants to go; it stays in its own half. */
		void Aim(int32 Side, double X, double Y);
		/** Moves everything on. Goals: the sides (1 and 2 added up) that count goals against themselves here. The side that let one in, or -1. */
		int32 Go(double Dt, int32 Goals = 3);
		/** After a goal: true when the game is over. */
		bool Point(int32 Against) { return ++Score[1 - Against] >= Win; }
	private:
		double Rest = 0.;
		int32 Slide(int32 Goals);
	};
	/** Moves the mallet of a side the way a decent player would. Skill 0-1. */
	void Play(FRink& R, int32 Side, double Dt, FMind& Mind, double Skill);
}
