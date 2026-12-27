// The tennis player's body: the recorded strokes, mixed by the height of the ball, and the last centimetres of the arm to where the ball really is.
#include "JadeCharacter.h"
#include "JadeAnim.h"
#include "JadeStrokes.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	constexpr float After = .76f;                          // seconds that a stroke goes on after the ball is hit
	float Nearer(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
	/** Which recorded strokes belong to a kind at a height, and how much of each. */
	int32 Split(int32 Who, EJadeStroke Kind, float High, int32 (&Which)[2], float (&Much)[2])
	{
		if (Kind == EJadeStroke::ForeSlice || Kind == EJadeStroke::BackSlice || Kind == EJadeStroke::Over) { Which[0] = Kind == EJadeStroke::ForeSlice ? 6 : Kind == EJadeStroke::BackSlice ? 7 : 8; Much[0] = 1.f; return 1; }
		const FVector* H = JadeStrokes::Bodies[Who].Hits + (Kind == EJadeStroke::Back ? 3 : 0);
		const int32 First = Kind == EJadeStroke::Back ? 3 : 0, Low = High < H[1].Z ? 0 : 1;
		const float K = FMath::Clamp(static_cast<float>((High - H[Low].Z) / FMath::Max(1., H[Low + 1].Z - H[Low].Z)), 0.f, 1.f);
		Which[0] = First + Low; Which[1] = First + Low + 1; Much[0] = 1.f - K; Much[1] = K;
		return 2;
	}
	int32 Known(int32 Who) { return FMath::Clamp(Who, 0, static_cast<int32>(UE_ARRAY_COUNT(JadeStrokes::Bodies)) - 1); }
}

/** Onto the court with a racket in the hand, or off it again (0). */
void AJadeCharacter::PlayTennis(uint8 Racket, bool bLed)
{
	const bool bWas = Play.Racket > 0;
	Play = FJadePlay();
	Play.Racket = Racket; Play.bLed = bLed && Racket > 0;
	if (Racket)
	{
		if (Car) GetOut();
		OffGround();
		if (Ducked() && !bGuest) UnCrouch();
		if (!bWas && !bGuest) Kept = Later();
		Dash = Aim = Air = 0.f; Reload = 0.f; Act = EJadeAct::None; FistUp = Guard = 0.f;
		Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f;
		if (!bGuest) { GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement(); }
	}
	else if (bWas)
	{
		Hold(EJadeGun::None); Want = bGuest ? EJadeGun::None : Kept; Drawn = 0.f;
		Rifle->SetVisibility(false);
		if (!bGuest) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	Eye = FVector::ZeroVector;
}

/** Where the match wants them. Feet and speed in the world. */
void AJadeCharacter::Stand(const FVector& Ground, float Yaw, const FVector& Speed)
{
	Play.Yaw = Yaw; Play.Speed = Speed;
	SetActorLocation(Ground + FVector(0., 0., GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
}

/** The middle of the left hand, where a ball lies in it. */
FVector AJadeCharacter::Palm() const
{
	const USkeletalMeshComponent* M = GetMesh();
	const FVector Middle = M->GetSocketLocation(TEXT("LeftHandMiddle1")), Thumb = M->GetSocketLocation(TEXT("LeftHandThumb3"));
	return FMath::Lerp(FMath::Lerp(M->GetSocketLocation(TEXT("LeftHand")), Middle, .95), Thumb, .30) + FVector(0., 0., 2.);
}

/** The middle of the strings when a ball of that height is hit: to the left, forward and up from the feet, centimetres. */
FVector AJadeCharacter::Sweet(EJadeStroke Kind, float Tall1) const
{
	int32 Which[2] = {}; float Much[2] = {};
	const int32 N = Split(Known(Who), Kind, Tall1, Which, Much);
	FVector Out = FVector::ZeroVector;
	for (int32 I = 0; I < N; ++I) Out += JadeStrokes::Bodies[Known(Who)].Hits[Which[I]] * Much[I];
	return Out;
}

/** Everything that takes a moment: taking the racket back, going into the stroke and out of it, turning the head. */
void AJadeCharacter::Racketing(float Dt)
{
	FJadePlay& S = Play;
	if (S.Shown != S.Racket || !Rifle->GetStaticMesh())
	{
		S.Shown = S.Racket;
		const TCHAR* Name = S.Racket == 2 ? TEXT("/Game/Jade/Gun/Racket_1.Racket_1") : TEXT("/Game/Jade/Gun/Racket_0.Racket_0");
		Rifle->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Name));
	}
	Rifle->SetVisibility(true); Slide->SetVisibility(false); Magazine->SetVisibility(false); Carried->SetVisibility(false); Flash->SetVisibility(false);
	const float Was = S.Until;
	S.Until = FMath::Max(-9.f, S.Until - Dt);
	if (S.Until > -After + .22f) S.Stroke = FMath::Min(1.f, S.Stroke + Dt / FMath::Clamp(Was * .6f, .035f, .10f));
	else S.Stroke = FMath::Max(0.f, S.Stroke - Dt / .22f);
	S.Load = Nearer(S.Load, S.bLoad && S.Until < -.45f ? 1.f : 0.f, S.bLoad ? 11.f : 9.f, Dt);
	S.Held = Nearer(S.Held, S.bServes ? 1.f : 0.f, 9.f, Dt);
	S.Run = Nearer(S.Run, FMath::Clamp((static_cast<float>(Speeding().Size2D()) - 160.f) / 320.f * 1.4f, 0.f, 1.f), 10.f, Dt);
	S.TossShown = S.Toss >= 0.f ? S.Toss : FMath::Max(0.f, S.TossShown - Dt * 3.f);
	S.LookNow += (S.Look - S.LookNow) * (1. - FMath::Exp(-Dt * 12.));
}

/** The upper half of somebody who plays. */
void AJadeCharacter::Racketed(FJadePose& P) const
{
	const FJadePlay& S = Play;
	const auto Add = [&](const TCHAR* Name, float W, float At, bool bLoop) { const UAnimSequence* A = Clip(Name); if (!A || W < .002f) return; const float Long = FMath::Max(.01f, A->GetPlayLength()); P.Upper.Add({ A, W, bLoop ? FMath::Fmod(At, Long) : FMath::Clamp(At, 0.f, Long - .001f) }); };
	const float Stroke = FMath::SmoothStep(0.f, 1.f, S.Stroke), Back = FMath::SmoothStep(0.f, 1.f, S.Load) * (1.f - Stroke), Rest = 1.f - Stroke - Back, Own = Rest * S.Held, Free = Rest - Own;
	P.UpperWeight = 1.f;
	Add(TEXT("ten_ready"), Free * (1.f - S.Run), Clock, true);
	Add(TEXT("ten_run"), Free * S.Run, Clock, true);
	Add(TEXT("ten_toss"), Own, S.TossShown, false);
	int32 Which[2] = {}; float Much[2] = {};
	if (Back > .002f) { const int32 N = Split(Known(Who), S.Taken, S.TakenHigh, Which, Much); for (int32 I = 0; I < N; ++I) Add(JadeStrokes::Names[Which[I]], Back * Much[I], 0.f, false); }
	if (Stroke > .002f)
	{
		const FVector Here = S.bBall ? GetMesh()->GetComponentTransform().InverseTransformPosition(S.Ball) : FVector(0., 0., 95.);
		const float Tall1 = static_cast<float>(Here.Z);
		const int32 N = Split(Known(Who), S.Kind, Tall1, Which, Much);
		for (int32 I = 0; I < N; ++I) Add(JadeStrokes::Names[Which[I]], Stroke * Much[I], JadeStrokes::Lead - S.Until, false);
		// around the hit the hand goes to where the ball is
		const float T = -S.Until, Near1 = T < 0.f ? FMath::SmoothStep(-.17f, 0.f, T) : 1.f - FMath::SmoothStep(0.f, .13f, T);
		if (S.bBall && Near1 > .002f) { P.Reach = (Here - Sweet(S.Kind, Tall1)).GetClampedToMaxSize(42.) * Near1 * Stroke; P.bBoth = S.Kind == EJadeStroke::Back; }
	}
	P.Look = S.LookNow;
}
