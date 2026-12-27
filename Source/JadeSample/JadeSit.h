// Sitting somewhere that is not a vehicle, and hair that is wished for and comes a moment later.
#pragma once
#include "CoreMinimal.h"

struct FStreamableHandle;

struct FJadeSit
{
	uint8 Where = 0;                             // 0 nowhere, 1 to 3 the barber's chairs, from 10 the tables of the arcade, two sides each
	const TCHAR* Clip = TEXT("chair_sit");
	float In = 0.f;                              // 0 to 1: down into the seat
	float Yaw = 0.f, Turn = 0.f, Want = 0.f;     // where the seat faces, and how far it is turned, degrees
	float LookYaw = 0.f, LookPitch = 0.f, WantYaw = 0.f, WantPitch = 0.f;
	float Cutting = 0.f;                         // so long the scissors are heard
	float Glide = 0.f, FromFov = 74.f;           // the camera on its way
	FVector FromAt = FVector::ZeroVector;
	FRotator FromTurn = FRotator::ZeroRotator;
	// at a table of the arcade
	float Step = 0.f, Go = 0.f, Lean = 0.f;      // steps so far, how much of walking is seen, how far bent over the table
	FVector WasAt = FVector::ZeroVector;
	bool bHeadless = false;                      // the camera looks through the player's own eyes
	bool bUnseen = false;                        // the camera is where the body would be in the way
};

struct FJadeWish
{
	int32 Style = -1, Shade = 0;
	float Left = 0.f;
	TSharedPtr<FStreamableHandle> Load;          // read beforehand, so that the picture does not stop for it
};
