// Jade in the air: waiting in the plane, falling, hanging under the parachute, and touching down. The numbers are those of the browser game.
#include "JadeCharacter.h"
#include "JadeAnim.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeSail.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float Half2 = 86.f, FallMost = 4400.f, DiveMost = 6200.f, Pull = 5200.f;
	float Ease2(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
	float Soft2(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

/** Into the plane: somebody else says where she is until she jumps. */
void AJadeCharacter::Board(AActor* Carrier)
{
	if (Car) GetOut();
	OffGround();
	if (Ducked()) UnCrouch();
	Air2 = FJadeSky(); Air2.Is = EJadeSky::Plane; Air2.Carrier = Carrier;
	Dash = Aim = Move = Air = 0.f; Reload = 0.f; Act = EJadeAct::None;
	Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f;
	if (!bGuest) { GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement(); }
	SetActorEnableCollision(false);
	Eye = FVector::ZeroVector;
}

/** Out of it. At: where the feet are. */
void AJadeCharacter::Jump2(const FVector& At, const FVector& Speed, float Yaw)
{
	const FJadeSky Was = Air2;
	Air2 = FJadeSky(); Air2.Is = EJadeSky::Fall; Air2.Speed = Speed;
	SetActorLocationAndRotation(At + FVector(0., 0., Half2), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorEnableCollision(true);
	if (bGuest) return;
	GetCharacterMovement()->DisableMovement();
	if (APlayerController* PC = Cast<APlayerController>(GetController())) if (Was.Is != EJadeSky::Plane) PC->SetControlRotation(FRotator(-24.f, Yaw, 0.f));
	AJadeFx::Say2D(this, TEXT("Air_jump"), .7f);
}

void AJadeCharacter::Unfold()
{
	if (Air2.Is != EJadeSky::Fall) return;
	Air2.Is = EJadeSky::Hang; Air2.Since = 0.f; Air2.Open = .02f; Air2.Turn = 0.f; Air2.Go = Air2.Slow = 0.f;
	if (!bGuest) AJadeFx::Say2D(this, TEXT("Air_open"), .85f); else AJadeFx::Say(this, TEXT("Air_open"), GetActorLocation(), .6f, 6000.f);
}

/** Feet on the ground again. */
void AJadeCharacter::Touch()
{
	if (Air2.Is == EJadeSky::None) return;
	const FVector Was = Air2.Speed;
	Air2 = FJadeSky();
	if (Sail) Sail->Drop();
	if (Wind) { Wind->FadeOut(.4f, 0.f); Wind = nullptr; }
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half2), FRotator(0.f, -90.f, 0.f));
	SetActorEnableCollision(true);
	Eye = FVector::ZeroVector;
	if (bGuest) return;
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->Velocity = FVector(Was.X, Was.Y, 0.) * .5;
	Push = 1.f; Fall = 300.f;
	AJadeFx::Say2D(this, TEXT("Air_touch"), .8f);
}

void AJadeCharacter::Flight(float Dt)
{
	FJadeSky& S = Air2;
	S.Since += Dt;
	APlayerController* PC = Cast<APlayerController>(GetController());
	const AJadeHUD* Hud = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	const bool bKeys = PC && !(Hud && Hud->Menu());
	if (bShowing)
	{
		S.Is = EJadeSky::Hang; S.Open = 1.f; S.Turn = .30f * FMath::Sin(S.Since * .55f); S.Go = .3f + .3f * FMath::Sin(S.Since * .37f);
		SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + (9.f + 16.f * S.Turn) * Dt, 0.f));
		S.Speed = GetActorForwardVector() * -650. + FVector(0., 0., 160.);
		Sails(Dt);
		return;
	}
	if (bKeys)
	{
		float MX = 0.f, MY = 0.f;
		PC->GetInputMouseDelta(MX, MY);
		FRotator L = PC->GetControlRotation();
		L.Yaw += MX * 2.1f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX) * 150.f * Dt;
		L.Pitch = FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(L.Pitch)) + MY * 2.1f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY) * 110.f * Dt, -80.f, 50.f);
		L.Roll = 0.f;
		PC->SetControlRotation(L);
	}
	const auto On = [&](const FKey& A, const FKey& B) { return bKeys && (PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B)) ? 1.f : 0.f; };
	const float Ahead1 = FMath::Clamp(On(EKeys::W, EKeys::Up) - On(EKeys::S, EKeys::Down) + (bKeys ? PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY) : 0.f), -1.f, 1.f);
	const float Side1 = FMath::Clamp(On(EKeys::D, EKeys::Right) - On(EKeys::A, EKeys::Left) + (bKeys ? PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX) : 0.f), -1.f, 1.f);
	const bool bPress = bKeys && S.Since > .35f && (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom));
	if (S.Is == EJadeSky::Plane) { S.bAsks |= bPress; return; }

	Dt = FMath::Min(Dt, .05f);
	const FVector Feet = GetActorLocation() - FVector(0., 0., Half2);
	FHitResult Under;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeFlight), false, this);
	const bool bUnder = GetWorld()->LineTraceSingleByChannel(Under, Feet + FVector(0., 0., 40.), Feet - FVector(0., 0., 60000.), ECC_Pawn, Query);
	const float High1 = bUnder ? static_cast<float>(Feet.Z - Under.ImpactPoint.Z) : 60000.f;
	S.High = High1;
	float Yaw = GetActorRotation().Yaw;
	FVector& V = S.Speed;
	if (S.Is == EJadeSky::Fall)
	{
		S.Dive = Ease2(S.Dive, FMath::Max(0.f, Ahead1), 3.f, Dt); S.Slow = Ease2(S.Slow, FMath::Max(0.f, -Ahead1), 3.f, Dt); S.Turn = Ease2(S.Turn, Side1, 3.5f, Dt);
		const float Most = FallMost + (DiveMost - FallMost) * S.Dive - 600.f * S.Slow;
		V.Z -= 981. * (1. - FMath::Square(FMath::Min(0., V.Z) / Most)) * Dt;
		Yaw += FMath::FindDeltaAngleDegrees(Yaw, Look().Yaw) * (1.f - FMath::Exp(-Dt * 2.4f));
		const FRotationMatrix Axes(FRotator(0.f, Yaw, 0.f));
		const FVector Goal = Axes.GetUnitAxis(EAxis::X) * (400. + 1500. * S.Dive - 300. * S.Slow) + Axes.GetUnitAxis(EAxis::Y) * 1100. * S.Turn;
		const float K = 1.f - FMath::Exp(-Dt * .75f);
		V.X += (Goal.X - V.X) * K; V.Y += (Goal.Y - V.Y) * K;
		if (bPress || High1 < Pull + FMath::Max(0., -V.Z - 4400.) * .8) Unfold();
	}
	else
	{
		S.Open = FMath::Min(1.f, S.Open + Dt / 1.25f);
		S.Turn = Ease2(S.Turn, Side1, 2.6f, Dt); S.Go = Ease2(S.Go, FMath::Max(0.f, Ahead1), 2.4f, Dt); S.Slow = Ease2(S.Slow, FMath::Max(0.f, -Ahead1), 3.f, Dt);
		S.Flare = Soft2((550.f - High1) / 450.f);
		const float Turned = FMath::RadiansToDegrees(S.Turn * 1.02f * (1.f - .25f * S.Go)) * S.Open * Dt;
		Yaw += Turned;
		if (APlayerController* Mine = Cast<APlayerController>(GetController())) { FRotator L = Mine->GetControlRotation(); L.Yaw += Turned; Mine->SetControlRotation(L); }      // the view turns along
		FVector Goal = FRotator(0.f, Yaw, 0.f).Vector() * (840. + 520. * S.Go - 520. * S.Slow) * (1. - .5 * S.Flare);
		if (bUnder && Under.ImpactPoint.Z < -140. && High1 < 5000.f) Goal += (Dry - Feet).GetSafeNormal2D() * 700.;                          // not into the water
		const double Sink = (530. + 440. * S.Go - 190. * S.Slow + 260. * FMath::Abs(S.Turn)) * (1. - .62 * S.Flare);
		const float K = 1.f - FMath::Exp(-Dt * (1.1f + 1.6f * S.Open)), KZ = 1.f - FMath::Exp(-Dt * (.4f + 2.6f * S.Open));
		V.X += (Goal.X - V.X) * K; V.Y += (Goal.Y - V.Y) * K; V.Z += (-Sink - V.Z) * KZ;
	}
	FHitResult Hit;
	SetActorLocationAndRotation(GetActorLocation() + V * Dt, FRotator(0.f, Yaw, 0.f), true, &Hit);
	if (Hit.bBlockingHit)
	{
		if (Hit.ImpactNormal.Z > .55f || (Hit.bStartPenetrating && High1 < 60.f)) { if (Hit.bStartPenetrating) SetActorLocation(GetActorLocation() + FVector(0., 0., 30.), false, nullptr, ETeleportType::TeleportPhysics); Sails(Dt); Touch(); return; }
		if (S.Is == EJadeSky::Fall) Unfold();                                    // against a tree or a tower
		V = FVector::VectorPlaneProject(V, Hit.Normal) + Hit.Normal * 60.;
		const FVector Rest = FVector::VectorPlaneProject(V * Dt * (1.f - Hit.Time), Hit.Normal);
		SetActorLocation(GetActorLocation() + Rest + Hit.Normal, true);
	}
	else if (S.Is == EJadeSky::Hang && High1 < 14.f) { Sails(Dt); Touch(); return; }
	Sails(Dt);
}

/** Somebody else in the air, between two messages. */
void AJadeCharacter::Aloft(float Dt)
{
	const EJadeSky Goal = Car ? EJadeSky::None : static_cast<EJadeSky>(FMath::Min<uint8>(Theirs.Sky, 3));
	if (Goal != Air2.Is)
	{
		if (Goal == EJadeSky::None) Touch();
		else if (Goal == EJadeSky::Plane) Board(nullptr);
		else if (Goal == EJadeSky::Fall) { Air2 = FJadeSky(); Air2.Is = Goal; SetActorEnableCollision(false); }
		else { if (Air2.Is != EJadeSky::Fall) { Air2 = FJadeSky(); SetActorEnableCollision(false); } Air2.Is = EJadeSky::Fall; Unfold(); }
		SetActorHiddenInGame(Goal == EJadeSky::Plane);
	}
	FJadeSky& S = Air2;
	if (S.Is == EJadeSky::None) return;
	S.Since += Dt; S.Speed = FVector(Theirs.Speed);
	const float K = 1.f - FMath::Exp(-Dt * 12.f), B1 = Theirs.Bend[1] * .01f;
	S.Turn += (Theirs.Bend[0] * .01f - S.Turn) * K; S.Flare += (Theirs.Bend[2] * .01f - S.Flare) * K;
	S.Dive += (FMath::Max(0.f, B1) - S.Dive) * K; S.Go += (FMath::Max(0.f, B1) - S.Go) * K; S.Slow += (FMath::Max(0.f, -B1) - S.Slow) * K;
	if (S.Is == EJadeSky::Hang) S.Open = FMath::Min(1.f, S.Open + Dt / 1.25f);
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Theirs.Yaw) * K, 0.f));
	if (S.Is != EJadeSky::Plane) Sails(Dt);
}

void AJadeCharacter::ShowSail(bool bOn)
{
	if (bOn == bShowing) return;
	if (bOn)
	{
		ShowFrom = GetActorLocation(); Kept = Later();
		Board(nullptr);
		bShowing = true;
		Air2.Is = EJadeSky::Hang; Air2.Open = 1.f;
		SetActorLocationAndRotation(ShowFrom + FVector(0., 0., 7000.), FRotator(0.f, 200.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	bShowing = false;
	Touch();
	if (Sail) { Sail->Destroy(); Sail = nullptr; }
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocation(ShowFrom, false, nullptr, ETeleportType::TeleportPhysics);
	Push = Fall = 0.f; Want = Kept; Eye = FVector::ZeroVector;
}

/** The parachute over her, how her body leans under it, the smoke and the wind. For everybody in the air. */
void AJadeCharacter::Sails(float Dt)
{
	FJadeSky& S = Air2;
	const bool bHang = S.Is == EJadeSky::Hang;
	S.Roll = Ease2(S.Roll, bHang ? 31.5f * S.Turn * S.Open : 14.f * S.Turn, 3.f, Dt);
	S.Pitch = Ease2(S.Pitch, bHang ? FMath::RadiansToDegrees(-.16f * S.Go + .20f * S.Slow + .16f * S.Flare) : 0.f, 3.f, Dt);
	const FVector Pivot(0., 0., 58.);
	const FQuat Tilt = FRotator(S.Pitch, 0.f, S.Roll).Quaternion();
	GetMesh()->SetRelativeLocationAndRotation(Pivot + Tilt.RotateVector(FVector(0., 0., -Half2) - Pivot), Tilt * FRotator(0.f, -90.f, 0.f).Quaternion());
	if (bHang && !Sail) { Sail = GetWorld()->SpawnActor<AJadeSail>(); if (Sail) Sail->Be(Design); }
	if (Sail && bHang) { Sail->Be(Design); Sail->Place(GetActorTransform().TransformPosition(Pivot), GetActorRotation().Yaw, S.Roll, S.Pitch, S.Open); }
	if (bHang && Design.Smoke > 0 && (S.NextSmoke -= Dt) <= 0.f)
	{
		const bool bNear = [&] { const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector At; FRotator R; if (!PC) return false; PC->GetPlayerViewPoint(At, R); return FVector::DistSquared(At, GetActorLocation()) < FMath::Square(9000.); }();
		S.NextSmoke = bGuest ? (bNear ? .10f : .3f) : .045f;
		// from both ends of the parachute, so that it hides neither her nor where she is going
		const FTransform Hung(FRotator(S.Pitch, GetActorRotation().Yaw, S.Roll), GetActorTransform().TransformPosition(Pivot));
		const FVector End = Design.Shape == 2 ? FVector(-100., 362., 350.) : Design.Shape == 1 ? FVector(-60., 508., 424.) : FVector(-80., 416., 470.);
		if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) if (S.Open > .8f) for (const double Tip : { -1., 1. }) Fx->Puff(Hung.TransformPosition(FVector(End.X, End.Y * Tip, End.Z)), Speeding() * .08 + FMath::VRand() * 14., FJadeDesign::SmokeColor(Design.Smoke), 13.f, 34.f, bGuest ? 2.2f : 3.f, .34f, 0.f, 0.f, 1.5f);
	}
	if (bGuest) return;
	if (!Wind && S.Is != EJadeSky::Plane) if (USoundBase* W = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Engine_wind.Engine_wind"))) Wind = UGameplayStatics::SpawnSound2D(this, W, .01f, 1.f, 0.f, nullptr, false, false);
	if (Wind) { const float Fast = static_cast<float>(S.Speed.Size()) / 4400.f; Wind->SetVolumeMultiplier(FMath::Clamp(.08f + .6f * Fast * Fast, .05f, .75f)); Wind->SetPitchMultiplier(.7f + .5f * FMath::Min(1.4f, Fast)); }
}

/** What the body does there. */
void AJadeCharacter::Soar(FJadePose& P) const
{
	const FJadeSky& S = Air2;
	const auto Add = [&](const TCHAR* Name, float W) { const UAnimSequence* A = Clip(Name); if (A && W > .002f) P.Whole.Add({ A, W, FMath::Fmod(Clock, FMath::Max(.01f, A->GetPlayLength())) }); };
	if (S.Is == EJadeSky::Plane) { Add(TEXT("idle"), 1.f); return; }
	const float Open = S.Is == EJadeSky::Hang ? Soft2(S.Open * 2.6f) : 0.f, Fell = 1.f - Open;
	Add(TEXT("air_fall"), Fell * (1.f - S.Dive)); Add(TEXT("air_dive"), Fell * S.Dive);
	float Left = Open;
	const auto Part = [&](const TCHAR* Name, float W) { W = FMath::Min(Left, Open * FMath::Clamp(W, 0.f, 1.f)); Add(Name, W); Left -= W; };
	Part(TEXT("air_land"), S.Flare * .9f); Part(TEXT("air_brake"), S.Slow); Part(TEXT("air_hangleft"), -S.Turn); Part(TEXT("air_hangright"), S.Turn); Part(TEXT("air_fast"), S.Go);
	Add(TEXT("air_hang"), Left);
}

/** Knocked out: over the shoulder of somebody who is still in. */
void AJadeCharacter::WatchCamera(const AJadeCharacter& Whom, float Dt, FMinimalViewInfo& Out)
{
	const FVector Mid = Whom.GetActorLocation() + FVector(0., 0., Whom.InSky() ? 160. : 62.);
	const float Far = Whom.InSky() ? 900.f : 330.f, Yaw = Whom.InSky() ? Whom.GetActorRotation().Yaw : Whom.Look().Yaw;
	if (FVector::DistSquared(Eye, Mid) > FMath::Square(1500.)) { WatchYaw = Yaw; Eye = Mid; }
	WatchYaw += FMath::FindDeltaAngleDegrees(WatchYaw, Yaw) * (1.f - FMath::Exp(-Dt * 4.f));
	Eye = Mid + (Eye - Mid) * FMath::Exp(-Dt * 14.);
	Out.Rotation = FRotator(-13.f, WatchYaw, 0.f);
	const FVector Goal = Eye - Out.Rotation.Vector() * Far;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWatch), false, this);
	Query.AddIgnoredActor(&Whom);
	Out.Location = GetWorld()->SweepSingleByChannel(Hit, Eye, Goal, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Query) ? FVector(Hit.Location) : Goal;
	Out.FOV = Fov = 74.f;
}

/** Seen from behind and far enough away for the plane or the parachute. */
void AJadeCharacter::SkyCamera(float Dt, FMinimalViewInfo& Out)
{
	const EJadeSky Is = Air2.Is;
	if (bShowing)
	{
		// from ahead and a little below, with the list to the left of it
		const FRotator From(8.f, 24.f, 0.f);
		const FVector Mid = GetActorLocation() + FVector(0., 0., 260.);
		Out.Rotation = From; Out.FOV = Fov = 50.f;
		Out.Location = Mid - From.Vector() * 1350. - FRotationMatrix(From).GetUnitAxis(EAxis::Y) * 330.;
		return;
	}
	const AActor* On = Air2.Carrier.Get();
	const FRotator L = Look();
	const FVector Mid = Is == EJadeSky::Plane && On ? On->GetActorLocation() + FVector(0., 0., 60.) : GetActorLocation() + FVector(0., 0., Is == EJadeSky::Hang ? 140. * Air2.Open : 0.);
	const float Far = Is == EJadeSky::Plane ? 2100.f : Is == EJadeSky::Hang ? FMath::Lerp(460.f, 920.f, Soft2(Air2.Open)) * (1.f - .45f * Air2.Flare) : 460.f;
	const bool bFirst = Eye.IsNearlyZero();
	Distance = bFirst ? Far : Ease2(Distance, Far, 3.2f, Dt);
	Eye = Mid;                                                             // it moves too fast to come after it
	const FVector Goal = Mid - L.Vector() * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSkyCamera), false, this);
	Out.Location = GetWorld()->SweepSingleByChannel(Hit, Mid, Goal, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(16.f), Query) ? FVector(Hit.Location) : Goal;
	Out.Rotation = L;
	const float Fast = Is == EJadeSky::Fall ? FMath::Clamp(static_cast<float>(-Air2.Speed.Z) / 6200.f, 0.f, 1.f) : 0.f;
	Fov = Ease2(Fov, Is == EJadeSky::Plane ? 80.f : Is == EJadeSky::Hang ? 84.f : 82.f + 12.f * Fast, 4.f, Dt);
	Out.FOV = Fov;
	if (Fast > .4f) { const float T = GetWorld()->GetTimeSeconds() * 31.f, K = (Fast - .4f) * .5f; Out.Rotation += FRotator(K * FMath::Sin(T), K * FMath::Sin(T * 1.3f + 1.f), K * .6f * FMath::Sin(T * .9f)); }
}
