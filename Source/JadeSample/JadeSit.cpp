// Taking a seat, sitting, getting up, and the camera meanwhile.
#include "JadeSit.h"
#include "JadeCharacter.h"
#include "JadeAnim.h"
#include "JadeArcade.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeHairs.h"
#include "JadeHouse.h"
#include "JadeMoves.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr float Upright = 86.f;
	float Ease(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
}

void AJadeCharacter::TakeSeat(uint8 Where, const FVector& Foot, float Yaw, const TCHAR* Clip1)
{
	if (Sits.Where || Car) return;
	OffGround();
	Sits = FJadeSit();
	Sits.Where = Where; Sits.Clip = Clip1; Sits.Yaw = Yaw;
	SeatFrom = GetMesh()->GetComponentLocation(); SeatTurn = GetMesh()->GetComponentQuat();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bGuest) return;
	bStayLow = false; if (Ducked()) UnCrouch();
	Shrink(Upright);
	Dash = Aim = Move = Air = 0.f; Reload = 0.f; Act = EJadeAct::None; FistUp = Guard = 0.f;
	Kept = Later(); Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f;
	GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager)
	{
		Sits.FromAt = PC->PlayerCameraManager->GetCameraLocation(); Sits.FromTurn = PC->PlayerCameraManager->GetCameraRotation(); Sits.FromFov = Fov;
	}
	SetActorLocationAndRotation(Foot + FVector(0., 0., Upright), FRotator(0., Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
}

void AJadeCharacter::StandUp(const FVector& Foot, float Yaw)
{
	if (!Sits.Where) return;
	Sits = FJadeSit();
	const float Tall = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Tall), FRotator(0.f, -90.f, 0.f));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Sway = SwayRate = FVector2D::ZeroVector;
	if (bGuest) return;
	SetActorLocationAndRotation(Foot + FVector(0., 0., Tall + 2.4), FRotator(0., Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Want = Kept; Eye = FVector::ZeroVector;
	if (AController* C = GetController()) C->SetControlRotation(FRotator(-6., Yaw, 0.));
}

/** One picture in the seat. */
void AJadeCharacter::Resting(float Dt)
{
	Clock += Dt;
	Sits.In = FMath::Min(1.f, Sits.In + Dt / .45f); Sits.Cutting = FMath::Max(0.f, Sits.Cutting - Dt);
	Dash = Aim = Air = 0.f; Move = Ease(Move, 0.f, 15.f, Dt); Low = Ease(Low, 0.f, 11.f, Dt);
	if (AJadeArcade::Here(Sits.Where)) { if (!Gaming(Dt)) return; }
	else if (bGuest) SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Theirs.Yaw) * (1.f - FMath::Exp(-Dt * 20.f)), 0.f));
	else
	{
		AJadeSalon* Shop = AJadeSalon::Of(this);
		if (Down > 0.f || !Shop) { if (Shop) Shop->Leave(*this); else StandUp(Feet(), Sits.Yaw); return; }
		Sits.Glide = FMath::Min(1.f, Sits.Glide + Dt / 1.15f);
		const APlayerController* PC = Cast<APlayerController>(GetController());
		const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
		if (PC && !(Screen && Screen->Menu()))
		{
			float MX = 0.f, MY = 0.f;
			PC->GetInputMouseDelta(MX, MY);
			const auto Stick = [PC](const FKey& Key) { const float V = PC->GetInputAnalogKeyState(Key); return FMath::Abs(V) > .15f ? V : 0.f; };
			if (Sits.Glide >= 1.f)
			{
				Sits.WantYaw += MX * 1.9f + Stick(EKeys::Gamepad_RightX) * 130.f * Dt;
				Sits.WantPitch = FMath::Clamp(Sits.WantPitch + MY * 1.4f + Stick(EKeys::Gamepad_RightY) * 90.f * Dt, -32.f, 38.f);
			}
			Sits.Want += ((PC->IsInputKeyDown(EKeys::RightMouseButton) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::LeftMouseButton) ? 1.f : 0.f) + Stick(EKeys::Gamepad_RightTriggerAxis) - Stick(EKeys::Gamepad_LeftTriggerAxis)) * 110.f * Dt;
			if (Sits.In >= .25f && (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))) { Shop->Leave(*this); return; }
		}
		Sits.Turn = Ease(Sits.Turn, Sits.Want, 7.f, Dt); Sits.LookYaw = Ease(Sits.LookYaw, Sits.WantYaw, 11.f, Dt); Sits.LookPitch = Ease(Sits.LookPitch, Sits.WantPitch, 11.f, Dt);
		SetActorRotation(FRotator(0.f, Sits.Yaw + Sits.Turn, 0.f));
	}
	const float K = FMath::SmoothStep(0.f, 1.f, Sits.In), Tall = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform Home = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -Tall)) * GetActorTransform();
	GetMesh()->SetWorldLocationAndRotation(FMath::Lerp(SeatFrom, Home.GetLocation(), K), FQuat::Slerp(SeatTurn, Home.GetRotation(), K));
	Sway += (FVector2D::ZeroVector - Sway) * (1. - FMath::Exp(-Dt * 6.));
}

/** At a table of the arcade: the hands of the one who plays here. False: she has left. */
bool AJadeCharacter::Gaming(float Dt)
{
	AJadeArcade* Hall = AJadeArcade::Of(this);
	FJadeTable* Table = Hall ? Hall->TableOf(Sits.Where) : nullptr;
	if (bGuest) SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Theirs.Yaw) * (1.f - FMath::Exp(-Dt * 20.f)), 0.f));
	else
	{
		if (!Table) { StandUp(Feet(), GetActorRotation().Yaw); return false; }
		if (Down > 0.f) { Hall->Leave(*this); return false; }
		const APlayerController* PC = Cast<APlayerController>(GetController());
		const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
		if (PC && !(Screen && Screen->Menu()))
		{
			const auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& Key : Keys) if (PC->WasInputKeyJustPressed(Key)) return true; return false; };
			const auto Held = [PC](const FKey& Key) { return PC->IsInputKeyDown(Key) ? 1. : 0.; };
			const auto Stick = [PC](const FKey& Key) { const float V = PC->GetInputAnalogKeyState(Key); return FMath::Abs(V) > .15f ? static_cast<double>(V) : 0.; };
			if (Sits.In < .25f) return true;                          // the press that brought her here
			if (Hit({ EKeys::E, EKeys::Gamepad_FaceButton_Right })) { Hall->Leave(*this); return false; }
			float MX = 0.f, MY = 0.f;
			PC->GetInputMouseDelta(MX, MY);
			if (MX != 0.f || MY != 0.f) Table->Turned(MX / .07, MY / .07);
			if (Table->bOver) { if (Hit({ EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) Hall->Again(*Table); }
			else
			{
				if (Hit({ EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) Table->Press();
				if (PC->WasInputKeyJustReleased(EKeys::LeftMouseButton) || PC->WasInputKeyJustReleased(EKeys::SpaceBar) || PC->WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom)) Table->Release();
			}
			if (Hit({ EKeys::V, EKeys::Gamepad_Special_Left })) Table->Look();
			if (Hit({ EKeys::C, EKeys::Gamepad_DPad_Left })) Table->Tap(0);
			if (Hit({ EKeys::F, EKeys::Gamepad_DPad_Up })) Table->Tap(1);
			if (Hit({ EKeys::B, EKeys::Gamepad_DPad_Down })) Table->Tap(2);
			Table->Keys(FMath::Clamp(Held(EKeys::D) - Held(EKeys::A) + Stick(EKeys::Gamepad_LeftX), -1., 1.), FMath::Clamp(Held(EKeys::W) - Held(EKeys::S) + Stick(EKeys::Gamepad_LeftY), -1., 1.),
				FMath::Clamp(Held(EKeys::Right) - Held(EKeys::Left) + Stick(EKeys::Gamepad_RightX), -1., 1.), FMath::Clamp(Held(EKeys::Up) - Held(EKeys::Down) + Stick(EKeys::Gamepad_RightY), -1., 1.), PC->IsInputKeyDown(EKeys::LeftShift), Dt);
		}
	}
	if (Hall) Hall->Stand(*this, Dt);
	return true;
}

void AJadeCharacter::Rested(FJadePose& P) const
{
	if (AJadeArcade::Here(Sits.Where)) { if (const AJadeArcade* Hall = AJadeArcade::Of(this)) Hall->Pose(*this, P); return; }
	const float K = FMath::SmoothStep(0.f, 1.f, Sits.In);
	const auto Loop = [this, &P](const TCHAR* Name, float Weight) { if (const UAnimSequence* A = Clip(Name); A && Weight > .002f) P.Whole.Add({ A, Weight, FMath::Fmod(Clock, FMath::Max(.01f, A->GetPlayLength())) }); };
	Loop(Clip(Sits.Clip) ? Sits.Clip : TEXT("sit"), K); Loop(TEXT("idle"), 1.f - K);
	P.Look = FVector2D(2.2f * FMath::Sin(Clock * .41f), .9f * FMath::Sin(Clock * .57f + 1.f));
}

void AJadeCharacter::SitCamera(FMinimalViewInfo& Out)
{
	FVector At = GetActorLocation(), To = At + GetActorForwardVector() * 100.;
	if (const AJadeSalon* Shop = AJadeSalon::Of(this)) Shop->Watch(Sits.Where - 1, Sits.LookYaw, -Sits.LookPitch, At, To);
	const float K = FMath::SmoothStep(0.f, 1.f, Sits.Glide);
	const FRotator Goal = (To - At).Rotation();
	Out.Location = FMath::Lerp(Sits.FromAt.IsZero() ? At : Sits.FromAt, At, K);
	Out.Rotation = FQuat::Slerp(Sits.FromAt.IsZero() ? Goal.Quaternion() : Sits.FromTurn.Quaternion(), Goal.Quaternion(), K).Rotator();
	Out.Rotation.Roll = 0.;
	Out.FOV = Fov = FMath::Lerp(Sits.FromFov, 50.f, K);
}

// ---------------------------------------------------------------- hair that comes in a moment
void AJadeCharacter::WishHair(int32 Style, int32 Shade, float Wait)
{
	const int32 Styles = UE_ARRAY_COUNT(JadeHairs::Styles), Shades = UE_ARRAY_COUNT(JadeHairs::Shades);
	Wish.Style = (Style % Styles + Styles) % Styles; Wish.Shade = (Shade % Shades + Shades) % Shades; Wish.Left = Wait;
	Wish.Load.Reset();
	if (Wish.Style && Wish.Style != Cut)
		Wish.Load = UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(FString::Printf(TEXT("/Game/Jade/Hair/%s_%s.%s_%s"), Me().Name, JadeHairs::Styles[Wish.Style].Id, Me().Name, JadeHairs::Styles[Wish.Style].Id)));
}

void AJadeCharacter::Wishing(float Dt)
{
	if (Wish.Style < 0) return;
	Wish.Left -= Dt;
	if (Wish.Left > 0.f || (Wish.Load && !Wish.Load->HasLoadCompleted())) return;
	const FJadeWish Now = Wish;                    // holds what was read until it is worn
	Wish = FJadeWish();
	Comb(Now.Style, Now.Shade);
}
