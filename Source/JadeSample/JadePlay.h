// Somebody with a racket in the hand: what the tennis match says about them, and what comes of it for arms, chest and head (JadeSwing.cpp).
#pragma once
#include "CoreMinimal.h"
#include "JadeRally.h"

struct FJadePlay
{
	// said by the match, and shown to the others
	uint8 Racket = 0;                                     // 0: not playing, 1 or 2: which one
	bool bLed = false;                                    // the match on this computer moves them
	bool bServes = false, bLoad = false, bBall = false;   // the ball lies in the left hand or is in the air above it; taking the racket back; there is a ball to hit
	EJadeStroke Kind = EJadeStroke::Fore, Taken = EJadeStroke::Fore;
	uint8 Count = 0;                                      // strokes so far
	float Until = -9.f, Toss = -1.f, TakenHigh = 95.f;    // seconds until the ball is hit; since the hand went up, -1: it does not; centimetres
	FVector Ball = FVector::ZeroVector;                   // where the ball is hit, in the world
	FVector2D Look = FVector2D::ZeroVector;               // degrees to the left and up
	FVector Speed = FVector::ZeroVector;
	float Yaw = 0.f;
	// what is seen of it, softly
	float Load = 0.f, Stroke = 0.f, Held = 0.f, Run = 0.f, TossShown = 0.f;
	FVector2D LookNow = FVector2D::ZeroVector;
	uint8 Shown = 0;                                      // the racket that the hand holds now
	void Go(EJadeStroke Which, float Seconds, const FVector* At = nullptr) { Kind = Which; Until = Seconds; bBall = At != nullptr; if (At) Ball = *At; ++Count; Stroke = 0.f; }
	bool Busy() const { return Until > -.60f; }
};
