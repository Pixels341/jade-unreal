// Down on the ground: diving, lying, crawling, rolling, getting up. What the keys do, how fast it goes, and which recorded movement is seen.
#include "JadeDown.h"
#include "JadeCharacter.h"
#include "JadeArcade.h"
#include "JadeHouse.h"
#include "JadeAnim.h"
#include "JadeBorder.h"
#include "JadeFx.h"
#include "JadeLink.h"
#include "JadeSkirt.h"
#include "JadeHair.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	constexpr float Standing = 86.f, Crouching = 62.f, Thick = 11.5f, Wide = 20.5f, Middle = 11.5f;      // half depth and half width of a body that rolls, and how high it lies, centimetres
	float Nearer(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
	float Around(float A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
}

/** Whether there is room above to stand up. */
bool AJadeCharacter::CanStand() const
{
	const FVector Ground = Feet();
	return !GetWorld()->OverlapBlockingTestByChannel(Ground + FVector(0., 0., Standing + 3.), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(24.f, Standing - 2.f), FCollisionQueryParams(SCENE_QUERY_STAT(JadeStand), false, this));
}

/** How tall she is for the world around her. */
void AJadeCharacter::Shrink(float HalfHeight)
{
	UCharacterMovementComponent* C = GetCharacterMovement();
	if (C->IsCrouching()) { C->bWantsToCrouch = false; C->UnCrouch(false); }
	if (HalfHeight >= Standing) { C->SetCrouchedHalfHeight(Crouching); return; }
	C->SetCrouchedHalfHeight(HalfHeight);
	C->bWantsToCrouch = true;
	C->Crouch(false);
}

/** Onto the ground: out of a sprint or a jump a dive, otherwise knees, hands, belly. */
void AJadeCharacter::GoDown(bool bShift)
{
	if (Prone.On() || Car || InSky() || Deck.bOn || Sits.Where || Play.Racket || bDressing || Lying() || Act == EJadeAct::Plant) return;
	const float Fast = static_cast<float>(GetVelocity().Size2D()) / 100.f;
	const bool bDive = bShift || Dash > .5f || Flying();
	const FVector Ahead = Fast > .4f ? GetVelocity().GetSafeNormal2D() : GetActorForwardVector().GetSafeNormal2D();
	Prone = FJadeDown();
	Prone.Is = bDive ? EJadeLow::Dive : EJadeLow::Sink;
	Prone.bStood = bDive && Fast < 1.8f;
	Prone.T = Prone.bStood ? -FJadeDown::Dip : 0.f;
	Prone.Speed = bDive ? FMath::Lerp(2.75f, FMath::Max(3.4f, Fast * 1.02f), FMath::SmoothStep(0.f, 1.f, Fast / 2.8f)) : FMath::Min(1.6f, Fast);
	Prone.Way = Ahead;
	FistUp = Guard = 0.f; Dash = 0.f; Reload = 0.f;
	Shrink(FJadeDown::High);
	AJadeFx::Say(this, bDive ? TEXT("Hop") : TEXT("Cloth"), GetActorLocation(), .5f, 1500.f);
}

void AJadeCharacter::ComeUp()
{
	if (!Prone.Lies()) return;
	if (Prone.OnBack() || Prone.Rolls()) { Prone.bWantUp = true; return; }
	if (!CanStand()) { Tell(TEXT("There is no room to stand up")); return; }
	Prone.Is = EJadeLow::Rise; Prone.T = 0.f;
	AJadeFx::Say(this, TEXT("Cloth"), GetActorLocation(), .4f, 1500.f);
}

/** On her feet at once: into a car, down after a hit, somewhere else. */
void AJadeCharacter::OffGround()
{
	if (Deck.bOn) OffBoard();
	if (AJadeArcade* Hall = AJadeArcade::Here(Sits.Where) && !bGuest ? AJadeArcade::Of(this) : nullptr) Hall->Leave(*this);
	else if (Sits.Where) { if (AJadeSalon* Shop = AJadeSalon::Of(this); Shop && !bGuest) Shop->Leave(*this); else StandUp(Feet(), GetActorRotation().Yaw); }
	if (!Prone.On() && Prone.Shown < .001f) return;
	const bool bWas = Prone.On();
	Prone = FJadeDown();
	if (bWas && !bGuest) Shrink(Standing);
}

/** One picture on the ground. Stick: where the keys point, in the world, up to 1 long. */
void AJadeCharacter::Crawl(float Dt, const FVector& Stick, bool bFast, bool bAim, float LookYaw)
{
	FJadeDown& D = Prone;
	UCharacterMovementComponent* C = GetCharacterMovement();
	const auto Drive = [&](const FVector& Metres) { C->MaxWalkSpeedCrouched = C->MaxWalkSpeed = FMath::Max(1.f, static_cast<float>(Metres.Size2D()) * 100.f); if (Metres.SizeSquared2D() > 1e-5) AddMovementInput(Metres.GetSafeNormal2D()); };
	D.T += Dt;
	float Yaw = GetActorRotation().Yaw;
	if (D.Is == EJadeLow::Dive)
	{
		Yaw += FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(D.Way.Rotation().Yaw)) * (1.f - FMath::Exp(-Dt * 16.f));
		const float V = D.bStood ? D.Speed * (D.T < 0.f ? .15f * FMath::SmoothStep(0.f, 1.f, 1.f + D.T / FJadeDown::Dip) : FMath::Lerp(.15f, 1.f, FMath::SmoothStep(0.f, 1.f, (D.T + .10f) / .16f))) : D.Speed;
		D.Pace = V;
		if (C->IsFalling()) { C->Velocity.X = D.Way.X * V * 100.; C->Velocity.Y = D.Way.Y * V * 100.; } else Drive(D.Way * V);
		if (D.T >= FJadeDown::Air && !C->IsFalling()) { D.Is = EJadeLow::Lie; D.Since = 0.f; D.Go = 1.f; D.Cycle = 0.f; AJadeFx::Say(this, TEXT("Flop"), GetActorLocation(), .7f, 2500.f); Kick += 1.5f; Dust(9, 1.f); }
	}
	else if (D.Is == EJadeLow::Sink)
	{
		Drive(D.Way * FMath::Max(D.Speed, .75f) * FMath::Max(0.f, 1.f - D.T / FJadeDown::SinkLong));
		if (D.T >= FJadeDown::SinkLong) { D.Is = EJadeLow::Lie; D.Since = 9.f; D.Pace = 0.f; AJadeFx::Say(this, TEXT("Flop"), GetActorLocation(), .3f, 1500.f); }
	}
	else if (D.Is == EJadeLow::Rise)
	{
		Drive(FVector::ZeroVector);
		if (D.T >= FJadeDown::RiseLong) { const float Seen = D.Shown; D = FJadeDown(); D.Shown = Seen; D.Part[static_cast<int32>(EJadeLow::Rise)] = 1.f; D.At[static_cast<int32>(EJadeLow::Rise)] = FJadeDown::RiseLong; Shrink(Standing); }
	}
	else
	{
		D.Since += Dt;
		const FVector Goal = D.Since < FJadeDown::Push && Stick.IsNearlyZero() ? D.Way : Stick;
		const float Size = static_cast<float>(Goal.Size2D()), Off = Size > .01f ? FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LookYaw, static_cast<float>(Goal.Rotation().Yaw))) : 0.f;
		const bool bGun = HasRifle();
		// Shift and to the side: rolls, as long as the keys are held
		const float Want1 = bFast && Size > .01f && FMath::Abs(FMath::Sin(Off)) > .72f && D.Since > .35f ? FMath::Sign(FMath::Sin(Off)) : 0.f;
		if (Want1 != 0.f) { D.Spin = Nearer(D.Spin, Want1 * FJadeDown::Turn, 6.f, Dt); D.bWantUp = false; }
		else if (FMath::Abs(D.Spin) > .01f || FMath::Abs(Around(D.Roll)) > .001f)
		{
			// comes to rest on the belly or on the back, whichever is next; to crawl, aim or get up it has to be the belly
			const bool bBelly = Size > .01f || D.bWantUp || bAim;
			const float Unit = bBelly ? 2.f * PI : PI, Next = D.Roll + FMath::Clamp(D.Spin / FJadeDown::Turn, -1.f, 1.f) * (bBelly ? .35f : .55f) * PI, To = FMath::RoundToFloat(Next / Unit) * Unit, Left = To - D.Roll;
			D.Spin = Nearer(D.Spin, FMath::Clamp(Left * 5.5f, -FJadeDown::Turn, FJadeDown::Turn), 12.f, Dt);
			if (FMath::Abs(Left) < .02f && FMath::Abs(D.Spin) < .3f) { D.Roll = To; D.Spin = 0.f; }
		}
		const float Turned = D.Spin * Dt, Before1 = D.Roll;
		D.Roll += Turned;
		if (FMath::Abs(D.Spin) > 1.f && FMath::FloorToInt(D.Roll / PI + .5f) != FMath::FloorToInt(Before1 / PI + .5f)) AJadeFx::Say(this, TEXT("Cloth"), GetActorLocation(), .8f, 1500.f);
		if (FMath::Abs(D.Spin) < .01f) D.Roll = Around(D.Roll);
		if (D.bWantUp && !D.OnBack() && !D.Rolls() && FMath::Abs(Around(D.Roll)) < .1f) { D.bWantUp = false; D.Roll = D.Spin = 0.f; ComeUp(); }
		const bool bMay = Size > .01f && Want1 == 0.f && !D.OnBack() && D.Tuck < .25f;
		float Along = 0.f, To1 = 0.f;
		const float WasYaw = Yaw;
		if (bMay)
		{
			if (bGun || bAim) { Along = FMath::Cos(Off); To1 = FMath::Sin(Off); }                 // with something in the hands she keeps looking ahead
			else { const float A = FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(Goal.Rotation().Yaw)); Yaw += FMath::Clamp(A * (1.f - FMath::Exp(-Dt * 5.f)), -Dt * 120.f, Dt * 120.f); Along = FMath::Square(FMath::Max(0.f, FMath::Cos(FMath::DegreesToRadians(A)))); }
			Along *= Size; To1 *= Size;
		}
		if ((bGun || bAim) && Want1 == 0.f && !D.OnBack() && D.Tuck < .25f) Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, LookYaw) * (1.f - FMath::Exp(-Dt * 7.f)), -Dt * 140.f, Dt * 140.f);
		const float Swivel = FMath::Abs(FMath::FindDeltaAngleDegrees(WasYaw, Yaw)) / FMath::Max(Dt, 1e-4f) * PI / 180.f;
		D.bHurry = bFast && Along > .5f && !bAim;
		D.Pace = Nearer(D.Pace, Along > 0.f ? Along * (bAim ? FJadeDown::Back : bFast ? FJadeDown::Fast : FJadeDown::Slow) : Along * FJadeDown::Back, D.Since < 1.f ? 5.f : 6.f, Dt);
		D.Across = Nearer(D.Across, To1 * FJadeDown::Aside, 6.f, Dt);
		const float Surge = 1.f + .28f * FMath::Cos(D.Cycle * 4.f * PI - .9f) * D.Go * FMath::Clamp(D.Since, 0.f, 1.f);
		Pulling(Dt, D.Pace * Surge, D.Across, Swivel);
		// rolling carries the body along by its own girth
		const float Girth = (Thick + Wide) * .5f * 1.02f / 100.f;
		const FRotator Facing(0.f, Yaw, 0.f);
		Drive(Facing.RotateVector(FVector(D.Pace * Surge, D.Across + Turned * Girth / FMath::Max(Dt, 1e-4f), 0.)));
		// not in water that is too deep to lie in
		FHitResult Hit;
		if (GetActorLocation().Z - FJadeDown::High < JadeBorder::Water - 34.) ComeUp();
	}
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	Lay(Dt);
}

/** The arms and legs keep the pace of the ground: one pull of an arm is about thirty centimetres. */
void AJadeCharacter::Pulling(float Dt, float Pace, float Across, float Swivel)
{
	FJadeDown& D = Prone;
	const float Busy = FMath::Abs(Pace) + FMath::Abs(Across) + Swivel * .16f, Pull = FMath::Lerp(.29f, .37f, FMath::SmoothStep(0.f, 1.f, (FMath::Abs(Pace) - .8f) / .5f)), Was = D.Cycle;
	D.Go = Nearer(D.Go, FMath::SmoothStep(0.f, 1.f, Busy / .32f), 7.f, Dt);
	D.Hurry = Nearer(D.Hurry, FMath::SmoothStep(.85f, 1.2f, FMath::Abs(Pace)), 6.f, Dt);
	D.Cycle += ((FMath::Abs(Pace) >= FMath::Abs(Across) ? FMath::Clamp(Pace, -1.6f, 1.6f) : FMath::Abs(Across)) + Swivel * .16f * (Pace < 0.f ? -1.f : 1.f)) * Dt / (2.f * Pull);
	if (D.Go > .3f && FMath::FloorToInt(Was * 2.f) != FMath::FloorToInt(D.Cycle * 2.f)) { AJadeFx::Say(this, *FString::Printf(TEXT("Crawl%d"), FMath::RandHelper(3)), GetActorLocation(), .45f, 1400.f, FMath::FRandRange(.9f, 1.1f)); Dust(1, .35f); }
	D.Tuck = Nearer(D.Tuck, FMath::Abs(D.Spin) > .7f ? 1.f : 0.f, FMath::Abs(D.Spin) > .7f ? 11.f : 5.f, Dt);
	D.Ready = Nearer(D.Ready, (Aim > .3f || Hot > 0.f || Reload > 0.f) && HasRifle() && !D.Busy() ? 1.f : 0.f, 9.f, Dt);
}

/** Somebody else on the ground, between two messages. */
void AJadeCharacter::CrawlShown(float Dt)
{
	FJadeDown& D = Prone;
	const EJadeLow Now = static_cast<EJadeLow>(FMath::Min<int32>(Theirs.Low & 7, 4));
	if (Now != D.Is)
	{
		if (Now == EJadeLow::Up) { const float Seen = D.Shown; float Keep = D.Part[4], Time = D.At[4]; D = FJadeDown(); D.Shown = Seen; D.Part[4] = FMath::Max(Keep, .01f); D.At[4] = Time; return; }
		if (D.Is == EJadeLow::Dive && Now == EJadeLow::Lie) { D.Since = 0.f; D.Go = 1.f; AJadeFx::Say(this, TEXT("Flop"), GetActorLocation(), .7f * UJadeLink::Loud(GetWorld(), GetActorLocation(), 2500.f), 2500.f); Dust(9, 1.f); }
		D.Is = Now; D.bStood = (Theirs.Low & 8) != 0; D.T = Now == EJadeLow::Dive && D.bStood ? -FJadeDown::Dip : 0.f;
	}
	if (!D.On()) return;
	D.T += Dt; D.Since += Dt;
	const float Goal = Theirs.Roll * PI / 127.f, Off = Around(Goal - D.Roll), Was = D.Roll;
	D.Roll += Off * (1.f - FMath::Exp(-Dt * 16.f));
	D.Spin = Nearer(D.Spin, (D.Roll - Was) / FMath::Max(Dt, 1e-3f), 10.f, Dt);
	const FVector Own1 = GetActorRotation().UnrotateVector(FVector(Theirs.Speed)) / 100.;
	if (D.Lies()) Pulling(Dt, static_cast<float>(Own1.X), FMath::Abs(D.Spin) > .7f ? 0.f : static_cast<float>(Own1.Y), 0.f);
	Lay(Dt);
}

/** How the body lies: along the slope, and turned about its long side while it rolls. */
void AJadeCharacter::Lay(float Dt)
{
	FJadeDown& D = Prone;
	const FVector Foot = Feet(), Ahead = GetActorForwardVector(), Right = GetActorRightVector();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeLay), false, this);
	const auto High1 = [&](const FVector& Off) { FHitResult Hit; return GetWorld()->LineTraceSingleByChannel(Hit, Foot + Off + FVector(0., 0., 60.), Foot + Off - FVector(0., 0., 90.), ECC_WorldStatic, Query) ? FMath::Clamp(Hit.ImpactPoint.Z - Foot.Z, -60., 60.) : 0.; };
	const double Up = FMath::Clamp(FMath::Atan2(High1(Ahead * 70.) - High1(Ahead * -80.), 150.), -.6, .6), Lean = FMath::Clamp(FMath::Atan2(High1(Right * 30.) - High1(Right * -30.), 60.), -.5, .5);
	const FQuat Goal = FRotator(FMath::RadiansToDegrees(Up), 0., FMath::RadiansToDegrees(-Lean)).Quaternion();
	D.Tilt = FQuat::Slerp(D.Tilt, Goal, 1. - FMath::Exp(-Dt * 14.));
}

/** Time for every phase, whoever it is; and the place of the body in its capsule. */
void AJadeCharacter::Flatten(float Dt)
{
	FJadeDown& D = Prone;
	D.Shown = D.On() ? FMath::Min(1.f, D.Shown + Dt / .12f) : FMath::Max(0.f, D.Shown - Dt / .22f);
	if (D.On())
	{
		const int32 Now = static_cast<int32>(D.Is);
		for (int32 I = 1; I < 5; ++I) D.Part[I] = Nearer(D.Part[I], I == Now ? 1.f : 0.f, 20.f, Dt);
		D.At[Now] = D.Is == EJadeLow::Dive && D.bStood ? D.T + FJadeDown::Dip : D.T;
	}
	// lying down she reaches far out of the room a standing body takes up: without more of it her old shadows stay on the ground behind her
	const bool bFlat = D.Shown > .001f || Lie > .002f;
	if (const float Room1 = bFlat ? 6.f : 2.3f; GetMesh()->BoundsScale != Room1) { GetMesh()->SetBoundsScale(Room1); if (Skirt) Skirt->SetBoundsScale(bFlat ? 5.f : 2.5f); if (Hair) Hair->SetBoundsScale(bFlat ? 5.f : 2.5f); }
	if (LowBody) LowBody->SetCollisionEnabled(D.Lies() || D.Is == EJadeLow::Dive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (Lie > .002f || Car || InSky()) return;
	const float Half1 = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), S = FMath::SmoothStep(0.f, 1.f, D.Shown) * (D.Is == EJadeLow::Rise ? 1.f - FMath::SmoothStep(.5f, 1.f, D.T) : D.Is == EJadeLow::Sink ? FMath::SmoothStep(.2f, .6f, D.T) : D.Is == EJadeLow::Dive ? FMath::SmoothStep(.35f, .6f, D.T) : 1.f);
	const FQuat Turned = FQuat(FRotator(0.f, -90.f, 0.f)), Tip = FQuat::Slerp(FQuat::Identity, D.Tilt, S);
	FVector At(0., 0., 0.);
	FQuat Q = Tip;
	if (D.Lies() && FMath::Abs(Around(D.Roll)) > .0005f)
	{
		const float A = D.Roll, H = FMath::Sqrt(FMath::Square(Thick * FMath::Cos(A)) + FMath::Square(Wide * FMath::Sin(A)));
		const FQuat Spun(FVector::XAxisVector, -A);
		Q = Tip * Spun;
		At = Tip.RotateVector(FVector(0., 0., H)) - Q.RotateVector(FVector(0., 0., Middle));
	}
	GetMesh()->SetRelativeLocationAndRotation(At - FVector(0., 0., Half1), Q * Turned);
}

/** The recorded movements of somebody on the ground. */
void AJadeCharacter::Grovel(FJadePose& P) const
{
	const FJadeDown& D = Prone;
	const float Seen = FMath::SmoothStep(0.f, 1.f, D.Shown);
	if (Seen < .002f) return;
	for (FJadeLayer& L : P.Whole) L.Weight *= 1.f - Seen;
	P.UpperWeight *= 1.f - Seen; P.Pitch *= 1.f - Seen;
	// whatever is in the hand stays in it: these movements were recorded without
	P.Grip = Clip(Gun == EJadeGun::Rifle || Gun == EJadeGun::Hose ? TEXT("low_rifle_aim") : Gun == EJadeGun::Pistol ? TEXT("low_pistol_aim") : Gun == EJadeGun::Sniper ? TEXT("low_sniper_aim") : TEXT("knife_idle"));
	P.GripWeight = Seen;
	float Sum = 1e-4f;
	for (int32 I = 1; I < 5; ++I) Sum += D.Part[I];
	const auto Put = [&](const TCHAR* Name, float W, float T, bool bLoop) { const UAnimSequence* A = Clip(Name); if (!A || W * Seen < .002f) return; const float Long = FMath::Max(.01f, A->GetPlayLength()); P.Whole.Add({ A, W * Seen, bLoop ? FMath::Fmod(FMath::Fmod(T, Long) + Long, Long) : FMath::Clamp(T, 0.f, Long - .001f) }); };
	Put(TEXT("low_sink"), D.Part[1] / Sum, D.At[1], false);
	Put(D.bStood ? TEXT("low_drop") : TEXT("low_dive"), D.Part[3] / Sum, D.At[3], false);
	Put(TEXT("low_rise"), D.Part[4] / Sum, D.At[4], false);
	const float Lies = D.Part[2] / Sum;
	if (Lies < .002f) return;
	const float Back = FMath::SmoothStep(0.f, 1.f, (FMath::Abs(Around(D.Roll)) - 2.1f) / .8f) * (1.f - D.Tuck), Tuck = FMath::SmoothStep(0.f, 1.f, D.Tuck), Rest = Lies * FMath::Max(0.f, 1.f - Back - Tuck), Go = D.Go * (1.f - .75f * D.Ready);
	const TCHAR* Ready = Gun == EJadeGun::Rifle || Gun == EJadeGun::Hose ? TEXT("low_rifle_aim") : Gun == EJadeGun::Pistol ? TEXT("low_pistol_aim") : Gun == EJadeGun::Sniper ? TEXT("low_sniper_aim") : nullptr;
	const float Up = Ready ? D.Ready : 0.f;
	const auto Pulls = [&](const TCHAR* Name, float W) { if (const UAnimSequence* A = Clip(Name)) { const float C = D.Cycle - FMath::FloorToFloat(D.Cycle); Put(Name, W, C * A->GetPlayLength(), false); } };
	Put(TEXT("low_idle"), Rest * (1.f - Go) * (1.f - Up), Clock, true);
	Pulls(TEXT("low_walk"), Rest * Go * (1.f - D.Hurry)); Pulls(TEXT("low_sprint"), Rest * Go * D.Hurry);
	if (Ready) Put(Ready, Rest * (1.f - Go) * Up, Clock, true);
	Put(TEXT("low_back"), Lies * Back, Clock, true); Put(TEXT("low_tuck"), Lies * Tuck, Clock, true);
	// the arms stay on what they aim with while the legs push
	if (Ready && Up * Rest > .002f) if (const UAnimSequence* A = Clip(Ready)) { P.Upper.Reset(); P.Upper.Add({ A, 1.f, FMath::Fmod(Clock, FMath::Max(.01f, A->GetPlayLength())) }); P.UpperWeight = Up * Rest * Seen; }
	P.Pitch = Up * Rest * Seen * FRotator::NormalizeAxis(Look().Pitch) * .6f;
}

/** Dust or bits of grass where somebody pulls themselves over the ground. */
void AJadeCharacter::Dust(int32 Many, float Strong) const
{
	AJadeFx* Fx = AJadeFx::Of(GetWorld());
	if (!Fx || UJadeLink::Loud(GetWorld(), GetActorLocation(), 4000.f) <= 0.f) return;
	const FVector At = Feet() + GetActorForwardVector() * 45. + FVector(0., 0., 4.);
	for (int32 I = 0; I < Many; ++I) Fx->Puff(At + FVector(FMath::FRandRange(-40., 40.), FMath::FRandRange(-40., 40.), 0.), Speeding() * .25 + FMath::VRand() * 45. * Strong + FVector(0., 0., 25. * Strong), FLinearColor(.42f, .36f, .28f), 9.f, 38.f * Strong, FMath::FRandRange(.5f, 1.0f), .12f * FMath::Min(1.f, Strong + .3f), 0.f, 12.f, 3.f);
}
