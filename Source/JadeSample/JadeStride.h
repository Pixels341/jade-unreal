// What running does to the picture: every step is felt, the start pulls away, the stop is caught, a landing goes into the knees.
// The same numbers as in the browser game (src/stride.js), in centimetres and degrees where Unreal wants them.
#pragma once
#include "CoreMinimal.h"

struct FJadeStride
{
	struct FOut { float Up = 0, Side = 0, Roll = 0, Pitch = 0, Yaw = 0, Fov = 0, Back = 0, Low = 0; };
	struct FIn { float Phase = 0, Weight = 0, Run = 0, Push = 0, LandingSpeed = 0; bool bAir = false, bOwn = false; float Calm = 0, Crouch = 0; };

	float Much = 1.f;
	FOut Out;

	const FOut& Step(float Dt, const FIn& In)
	{
		auto Smooth = [](float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); };
		auto Ease = [Dt](float A, float B, float K) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); };
		const float Quick = Smooth(In.Weight) * Smooth(In.Run);
		Run = Ease(Run, In.bAir ? Quick * .15f : Quick, In.bAir ? 14.f : 11.f);
		Walk = Ease(Walk, In.bAir ? 0.f : In.Weight * (1.f - Smooth(In.Run)) * (1.f - .4f * In.Crouch), 9.f);
		Wide = Ease(Wide, Quick, Quick > Wide ? 6.5f : 9.f);
		if (bWasAir && !In.bAir) Sinking += FMath::Clamp(.40f * In.LandingSpeed, .4f, 1.6f);   // a spring that is pushed down and comes back
		bWasAir = In.bAir;
		const float Small = FMath::Min(Dt, 1.f / 60.f);
		for (float Left = Dt; Left > 1e-5f; Left -= Small) { const float H = FMath::Min(Left, Small); Sinking += (-210.f * Sink - 21.f * Sinking) * H; Sink = FMath::Clamp(Sink + Sinking * H, -.02f, .12f); }
		Lag = Ease(Lag, FMath::Clamp(In.Push, -.25f, .28f), 9.f);

		const float AUp = In.bOwn ? .026f : .017f, ASide = In.bOwn ? .020f : .024f, ARoll = In.bOwn ? .0125f : .0058f, APitch = In.bOwn ? .0055f : .0026f, AYaw = In.bOwn ? .0045f : .0026f, AFov = In.bOwn ? 8.f : 7.f;
		const float Quiet = (1.f - .86f * In.Calm) * Much, K = (Run + Walk * (In.bOwn ? .30f : .10f)) * Quiet, A = 2.f * PI * In.Phase;
		const float Side = FMath::Cos(A - .88f), Drop = (FMath::Cos(2.f * A - 1.80f) + .24f * FMath::Cos(4.f * A - 2.9f)) / 1.18f, Deg = 180.f / PI;
		Out.Up = 100.f * (-AUp * Drop * K - Sink * Quiet * (In.bOwn ? 1.f : .7f));
		Out.Side = 100.f * ASide * Side * K;
		Out.Roll = Deg * ARoll * Side * K;
		Out.Pitch = Deg * (-APitch * Drop * K - Sink * Quiet * .35f - Lag * (In.bOwn ? .05f : .03f) * Quiet);
		Out.Yaw = Deg * AYaw * Side * K;
		const float W = Wide * (1.f - In.Calm);
		Out.Fov = AFov * W * (.4f + .6f * Much);
		Out.Back = In.bOwn ? 0.f : 100.f * (.26f * W + Lag * .85f) * (.3f + .7f * Much);
		Out.Low = In.bOwn ? 0.f : 7.f * W;
		return Out;
	}

private:
	float Run = 0, Walk = 0, Wide = 0, Sink = 0, Sinking = 0, Lag = 0;
	bool bWasAir = false;
};
