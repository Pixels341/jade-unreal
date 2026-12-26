#pragma once
#include "CoreMinimal.h"

/** What sticks to a person: mud and water, in sixteen parts of the body. The surfaces read it from the body's own numbers (dirt.hlsl), the walking gets heavier by it. */
struct FJadeDirt
{
	enum EPart : int32 { FootL, FootR, ShinL, ShinR, ThighL, ThighR, HipsFront, HipsBack, ChestFront, ChestBack, ArmL, ArmR, ShoulderL, ShoulderR, Face, Nape, Count };
	static constexpr int32 First = 2;                                       // where the sixteen begin among the body's own numbers; after them come how its places are counted

	float Mud[Count] = {}, Wet[Count] = {}, Sent[Count];
	bool bDown[Count] = {};
	FVector Was[Count];
	float Load = 0.f;                                                      // 0 to 1: how much heavier it makes
	float Wade = 0.f;                                                      // 0 to 1: how much the ground holds her back
	float Wait = 0.f, Rings = 0.f, Told = 0.f;
	float Ankle = 9.f;                                                     // how high the ankle stands over the sole
	bool bNew = true;

	FJadeDirt() { for (float& S : Sent) S = -1.f; for (FVector& W : Was) W = FVector::ZeroVector; }
	void Clean() { for (int32 I = 0; I < Count; ++I) Mud[I] = Wet[I] = 0.f; Load = 0.f; }
	float Muddy() const { float S = 0.f; for (const float M : Mud) S += M; return S / static_cast<float>(Count); }
	float Soaked() const { float S = 0.f; for (const float W : Wet) S += W; return S / static_cast<float>(Count); }
	/** Both in one number: the whole part is the mud in 255 steps, what is left over the water. */
	static float Packed(float M, float W) { return FMath::RoundToFloat(FMath::Clamp(M, 0.f, 1.f) * 255.f) + FMath::Clamp(W, 0.f, .98f); }
};
