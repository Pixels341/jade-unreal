// Down on the ground: diving out of a run, lying down, the army crawl, rolling sideways, lying on the back and getting up again (JadeDown.cpp). The movements were recorded from the browser game.
#pragma once
#include "CoreMinimal.h"

enum class EJadeLow : uint8 { Up, Sink, Lie, Dive, Rise };

struct FJadeDown
{
	/** Seconds: in the air, until a dive has become a crawl, the dip before a dive out of standing, the arms pull at least once after landing; getting up, lying down. Radians per second: rolling. */
	static constexpr float Air = .60f, All = 1.08f, Dip = .26f, Push = .75f, RiseLong = 1.10f, SinkLong = .62f, Turn = 4.7f;
	/** Metres per second: crawling, in a hurry, sideways, backwards. */
	static constexpr float Slow = .78f, Fast = 1.35f, Aside = .38f, Back = .50f;
	static constexpr float High = 34.f;                    // half of the capsule while she is down
	EJadeLow Is = EJadeLow::Up;
	bool bStood = false, bWantUp = false, bHurry = false;   // the dive began out of standing; up as soon as she lies on her belly
	float T = 0.f, Since = 9.f, Cycle = 0.f, Go = 0.f, Hurry = 0.f, Pace = 0.f, Across = 0.f, Speed = 0.f, Roll = 0.f, Spin = 0.f, Tuck = 0.f, Shown = 0.f, Ready = 0.f, View = 0.f;
	float Part[5] = {}, At[5] = {};                         // how much of each phase is seen, and where in its movement it is
	FVector Way = FVector::XAxisVector;
	FQuat Tilt = FQuat::Identity;
	bool On() const { return Is != EJadeLow::Up; }
	bool Lies() const { return Is == EJadeLow::Lie; }
	bool OnBack() const { return FMath::Cos(Roll) < 0.f; }
	bool Rolls() const { return Tuck > .3f; }
	/** The arms are needed on the ground: no aiming and no shooting. */
	bool Busy() const { return On() && (!Lies() || Rolls() || OnBack()); }
};
