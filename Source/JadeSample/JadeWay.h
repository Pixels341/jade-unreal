// The car that drives itself: the paved roads as one net of points, the shortest way through it, and how to follow it. Content/Jade/World/roads.txt comes from Tools/from-game/roads.mjs.
#pragma once
#include "CoreMinimal.h"

/** The roads and the places with a name. Read once. */
struct FJadeRoads
{
	struct FPlace { FString Name; FVector2D At; bool bPaved = false; };
	TArray<FVector2D> Points;                       // centimetres
	TArray<TArray<int32>> Links;
	TArray<FPlace> Places;

	static const FJadeRoads& Get();
	int32 Nearest(const FVector2D& At) const;
	/** The shortest way; turning round at the start costs extra. */
	TArray<FVector2D> Between(int32 From, int32 To, const FVector2D& Looks) const;
};

/** One trip. */
struct FJadeWay
{
	struct FStep { FVector2D At; float Fastest = 0.f, Long = 0.f, Left = 0.f; };
	struct FOrder { float Gas = 0.f, Brake = 0.f, Steer = 0.f; bool bHand = true; };

	bool Go(int32 Place, const FVector2D& At, const FVector2D& Looks);
	void Stop() { Steps.Reset(); To = INDEX_NONE; }
	bool Moving() const { return Steps.Num() > 0; }
	float Metres() const { return Steps.IsValidIndex(On) ? Steps[On].Left / 100.f : 0.f; }
	float Seconds() const;

	/** What the car does now. Room: how far ahead something stands in the way (cm). Along: its speed (cm/s). Wheelbase in cm, Lock in radians. */
	FOrder Think(float Dt, const FVector2D& At, const FVector2D& Looks, float Along, float Room, float Wheelbase, float Lock);

	int32 To = INDEX_NONE;
	/** Just got there: counts down the seconds the screen says so. */
	float Arrived = 0.f;
	int32 Last = INDEX_NONE;

private:
	TArray<FStep> Steps;
	int32 On = 0;
	float Waiting = 0.f, Backing = 0.f, Stuck = 0.f, Turned = 0.f;
	void Speeds();
};
