#include "JadeCharacter.h"
#include "JadeAnim.h"
#include "JadeCar.h"
#include "Animation/AnimSequence.h"
#include "JadeTour.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "CollisionQueryParams.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "JadeMoves.h"

namespace
{
	constexpr float WalkSpeed = 285.f, AimSpeed = 165.f, LowSpeed = 150.f, SprintSpeed = JadeMoves::SprintSpeed, Half = 86.f;
	float Ease(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
	/** Whether the place in the cycle went past a moment. */
	bool Passed(float From, float To, float At) { const float A = FMath::Frac(At - From), B = FMath::Frac(To - From); return A > 0.f && A <= B && B < .5f; }
}

AJadeCharacter::AJadeCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(28.f, Half);

	USkeletalMeshComponent* M = GetMesh();
	M->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half), FRotator(0.f, -90.f, 0.f));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	M->SetAnimInstanceClass(UJadeAnim::StaticClass());
	M->SetBoundsScale(2.3f);                                   // her shape is stored around her feet: without this she counts as unseen as soon as only her upper half is in view

	Rifle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rifle"));
	Rifle->SetupAttachment(M, TEXT("Rifle"));
	Rifle->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Rifle);
	Flash->SetRelativeLocation(FVector(0.f, 47.f, 8.6f));     // the end of the barrel
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(160.f);
	Flash->SetAttenuationRadius(700.f);
	Flash->SetLightColor(FLinearColor(1.f, .72f, .38f));
	Flash->SetVisibility(false);

	UCharacterMovementComponent* C = GetCharacterMovement();
	C->bOrientRotationToMovement = false;
	C->MaxWalkSpeed = WalkSpeed;
	C->MaxWalkSpeedCrouched = LowSpeed;
	C->MaxAcceleration = 2600.f;                                // quick to get going ...
	C->BrakingDecelerationWalking = 1700.f;                    // ... and quick to stand
	C->GroundFriction = 9.f;
	C->bUseSeparateBrakingFriction = true;
	C->BrakingFriction = 5.f;
	C->JumpZVelocity = 430.f;
	C->GravityScale = 1.18f;
	C->AirControl = .32f;
	C->MaxStepHeight = 38.f;
	C->SetCrouchedHalfHeight(62.f);
	C->GetNavAgentPropertiesRef().bCanCrouch = true;
}

void AJadeCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (USkeletalMesh* Shape = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Jade/Character/Jade.Jade"))) GetMesh()->SetSkeletalMesh(Shape);
	for (const TCHAR* Name : JadeMoves::Names)
		if (UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Jade/Character/Moves/%s.%s"), Name, Name))) Clips.Add(FName(Name), A);
	if (Clips.Num() < static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Names))) UE_LOG(LogTemp, Warning, TEXT("Jade: only %d of %d movements were found"), Clips.Num(), static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Names)));
	Rifle->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Goshawk.Goshawk")));
	Hole = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Hole.M_Hole"));
	for (int32 I = 0; I < 4; ++I) if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/Step%d.Step%d"), I, I))) Steps.Add(S);
	Bang = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Shot.Shot"));
	Rattle = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Gear.Gear"));
}

bool AJadeCharacter::Ducked() const { return GetCharacterMovement()->IsCrouching(); }
const UAnimSequence* AJadeCharacter::Clip(const TCHAR* Name) const { const TObjectPtr<UAnimSequence>* Found = Clips.Find(FName(Name)); return Found ? Found->Get() : nullptr; }

// ---------------------------------------------------------------- what the player presses
void AJadeCharacter::Hands(float Dt)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;

	float MX = 0.f, MY = 0.f;
	PC->GetInputMouseDelta(MX, MY);
	const auto Stick = [PC](const FKey& Key) { const float V = PC->GetInputAnalogKeyState(Key); return FMath::Abs(V) > .15f ? V : 0.f; };
	const float Slow = FMath::Lerp(1.f, .48f, Aim);
	FRotator Look = PC->GetControlRotation();
	Look.Yaw += (MX * 2.1f + Stick(EKeys::Gamepad_RightX) * 170.f * Dt) * Slow;
	Look.Pitch = FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(Look.Pitch)) + (MY * 2.1f + Stick(EKeys::Gamepad_RightY) * 120.f * Dt) * Slow, -72.f, 72.f);
	Look.Roll = 0.f;
	PC->SetControlRotation(Look);

	FVector2D Want((PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f) + Stick(EKeys::Gamepad_LeftY), (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + Stick(EKeys::Gamepad_LeftX));
	if (Want.SizeSquared() > 1.) Want.Normalize();
	const FRotator Flat(0.f, Look.Yaw, 0.f);
	AddMovementInput(Flat.RotateVector(FVector(Want.X, Want.Y, 0.)));

	const bool bFire = bRifle && (PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .4f);
	const bool bAim = bRifle && Reload <= 0.f && (PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .4f);
	const bool bRun = (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick)) && Want.X > .5 && !bAim && !bFire;
	if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::LeftControl) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) { if (Ducked()) UnCrouch(); else Crouch(); }
	if (bRun && Ducked()) UnCrouch();
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) { if (Ducked()) UnCrouch(); else { bLeap = Dash > .5f; Jump(); } }
	if (PC->WasInputKeyJustPressed(EKeys::V) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) { View = (View + 1) % 3; Eye = FVector::ZeroVector; }
	if (PC->WasInputKeyJustPressed(EKeys::X)) Shoulder = -Shoulder;
	if (PC->WasInputKeyJustPressed(EKeys::One) || PC->WasInputKeyJustPressed(EKeys::H) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) bRifle = !bRifle;
	if (bRifle && Reload <= 0.f && Rounds < 30 && (PC->WasInputKeyJustPressed(EKeys::R) || (bFire && Rounds == 0))) Reload = 2.15f;
	if (NearCar && (PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) { GetIn(NearCar); return; }

	const bool bOnFoot = GetCharacterMovement()->IsMovingOnGround();
	Dash = Ease(Dash, bRun && bOnFoot ? 1.f : bRun ? Dash : 0.f, bRun ? 9.f : 12.f, Dt);
	Aim = Ease(Aim, bAim ? 1.f : 0.f, bAim ? 15.f : 11.f, Dt);
	Hot = FMath::Max(0.f, Hot - Dt);
	UCharacterMovementComponent* C = GetCharacterMovement();
	const float Aside = static_cast<float>(FMath::Abs(Want.Y)), Behind = Want.X < 0. ? 1.f : 0.f;
	C->MaxWalkSpeed = bRun ? SprintSpeed : FMath::Lerp(WalkSpeed * (1.f - .10f * Aside - .18f * Behind), AimSpeed, Aim);

	Cool -= Dt;
	if (Reload > 0.f) { Reload -= Dt; if (Reload <= 0.f) { Reload = 0.f; Rounds = 30; } }
	else if (bFire && Rounds > 0 && Cool <= 0.f && Dash < .35f) Fire();
	if (Cool < .045f && Flash->IsVisible()) Flash->SetVisibility(false);
}

void AJadeCharacter::Fire()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	--Rounds; Cool = .095f; Hot = 1.6f;
	Kick += FMath::Lerp(1.15f, .62f, Aim);
	FRotator Look = PC->GetControlRotation();
	Look.Pitch += FMath::Lerp(.34f, .22f, Aim);
	Look.Yaw += FMath::FRandRange(-.16f, .16f);
	PC->SetControlRotation(Look);
	Flash->SetVisibility(true);
	if (Bang) UGameplayStatics::PlaySoundAtLocation(this, Bang, Rifle->GetComponentLocation(), .8f, FMath::FRandRange(.96f, 1.04f));

	FVector From; FRotator Turned;
	PC->GetPlayerViewPoint(From, Turned);
	const FVector Way3 = FMath::VRandCone(Turned.Vector(), FMath::Lerp(.021f, .0028f, Aim));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeShot), true, this);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way3 * 40000.f, ECC_Visibility, Query)) return;
	if (UPrimitiveComponent* Thing = Hit.GetComponent()) if (Thing->IsSimulatingPhysics()) Thing->AddImpulseAtLocation(Way3 * 9000.f, Hit.ImpactPoint);
	if (Hole && Hit.GetComponent()) UGameplayStatics::SpawnDecalAttached(Hole, FVector(5.f, 2.2f, 2.2f), Hit.GetComponent(), NAME_None, Hit.ImpactPoint, (-Hit.ImpactNormal).Rotation(), EAttachLocation::KeepWorldPosition, 25.f);
}

// ---------------------------------------------------------------- how she moves
void AJadeCharacter::Step(bool bLeft)
{
	const float Loud = FMath::Lerp(.22f, .85f, Dash) * (Ducked() ? .35f : 1.f);
	if (Steps.Num()) UGameplayStatics::PlaySoundAtLocation(this, Steps[FMath::RandHelper(Steps.Num())], GetActorLocation() - FVector(0.f, 0.f, Half) + GetActorRightVector() * (bLeft ? -12.f : 12.f), Loud, FMath::FRandRange(.93f, 1.07f));
	if (Rattle && Dash > .5f) UGameplayStatics::PlaySoundAtLocation(this, Rattle, GetActorLocation(), bRifle ? .32f : .14f, FMath::FRandRange(.9f, 1.1f));
}

void AJadeCharacter::Legs(float Dt)
{
	const UCharacterMovementComponent* C = GetCharacterMovement();
	const FVector V = GetVelocity();
	const float Speed = V.Size2D();
	const bool bFlying = C->IsFalling();
	APlayerController* PC = Cast<APlayerController>(GetController());

	// With the rifle she looks where you look; without it she faces where she goes.
	float Yaw = GetActorRotation().Yaw;
	const float LookYaw = PC ? PC->GetControlRotation().Yaw : Yaw;
	if (Eyes()) Yaw = LookYaw;
	else if (bRifle && Dash < .5f) Yaw += FMath::FindDeltaAngleDegrees(Yaw, LookYaw) * (1.f - FMath::Exp(-Dt * (Speed > 20.f || Aim > .1f || Hot > 0.f ? 16.f : 7.f)));
	else if (Speed > 25.f) Yaw += FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(V.Rotation().Yaw)) * (1.f - FMath::Exp(-Dt * 12.f));
	SetActorRotation(FRotator(0.f, Yaw, 0.f));

	const FVector Own = GetActorRotation().UnrotateVector(V);
	if (Speed > 15.f) { FVector2D Now(Own.X, Own.Y); Now.Normalize(); Way += (Now - Way) * (1. - FMath::Exp(-Dt * 14.)); }
	Move = Ease(Move, FMath::Clamp(Speed / 95.f, 0.f, 1.f), 15.f, Dt);
	Low = Ease(Low, Ducked() ? 1.f : 0.f, 11.f, Dt);
	Air = Ease(Air, bFlying ? 1.f : 0.f, bFlying ? 18.f : 11.f, Dt);
	AirTime = bFlying ? AirTime + Dt : 0.f;
	if (bFlying) Fall = FMath::Max(0.f, -static_cast<float>(V.Z) / 100.f);
	Push = Ease(Push, FMath::Clamp((Speed - LastSpeed) / FMath::Max(Dt, .001f) / 9000.f, -.25f, .28f), 10.f, Dt);
	LastSpeed = Speed;

	// The legs keep the pace of the ground, so feet do not slide.
	const FVector2D Going = Way.GetSafeNormal();
	const float Straight = FMath::Clamp(static_cast<float>(Going.X), 0.f, 1.f), Quick = FMath::Clamp((Speed - JadeMoves::WalkSpeed) / (SprintSpeed - JadeMoves::WalkSpeed), 0.f, 1.f) * (1.f - Low);
	Trot = Ease(Trot, FMath::Max(Dash, Quick), 12.f, Dt);
	const float Aside = FMath::Lerp(static_cast<float>(FMath::Abs(Going.Y)), 0.f, Straight), Slow = FMath::Lerp(JadeMoves::JogBackMetres, JadeMoves::JogSideMetres, Aside), Ahead = FMath::Lerp(JadeMoves::WalkMetres, JadeMoves::SprintMetres, Trot);
	const float Cycle = FMath::Max(40.f, 100.f * FMath::Lerp(FMath::Lerp(Slow, Ahead, bRifle || Eyes() ? Straight : 1.f), JadeMoves::LowMetres * 1.35f, Low));
	const float Was = Phase;
	if (!bFlying && Speed > 12.f)
	{
		Phase = FMath::Frac(Phase + Speed * Dt / Cycle);
		if (Passed(Was, Phase, .02f)) Step(true);
		if (Passed(Was, Phase, .52f)) Step(false);
	}
	Clock += Dt;
	Kick = Ease(Kick, 0.f, 12.f, Dt);

	// The hair is a pendulum: it stays behind when she moves off and comes after.
	const FVector Pull = GetActorRotation().UnrotateVector((V - WasSpeed) / FMath::Max(Dt, .004f));
	WasSpeed = V;
	const float Beat = FMath::Cos(4.f * PI * Phase) * Move * (bFlying ? 0.f : 1.f);
	FVector2D Goal(-Own.X * .00042 - Pull.X * .000055 + Beat * .05 * Dash, -Own.Y * .00042 - Pull.Y * .000055);
	if (Goal.Size() > .55) Goal *= .55 / Goal.Size();
	const double H = FMath::Min(Dt, 1.f / 30.f);
	SwayRate += ((Goal - Sway) * 150. - SwayRate * 11.) * H;
	Sway += SwayRate * H;
}

void AJadeCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	Phase = 0.f;
	Step(true);
}

void AJadeCharacter::Animate(float Dt)
{
	UJadeAnim* Anim = Cast<UJadeAnim>(GetMesh()->GetAnimInstance());
	if (!Anim) return;
	FJadePose P;
	const auto Loop = [this](const TCHAR* Name, float Weight, FJadeLayers& To, bool bCycle) { const UAnimSequence* A = Clip(Name); if (!A || Weight < .002f) return; const float Long = FMath::Max(.01f, A->GetPlayLength()); To.Add({ A, Weight, bCycle ? Phase * Long : FMath::Fmod(Clock, Long) }); };

	if (Car)
	{
		if (const UAnimSequence* A = Clip(TEXT("sit"))) P.Whole.Add({ A, 1.f, FMath::GetMappedRangeValueClamped(FVector2f(JadeMoves::SteerFrom, JadeMoves::SteerTo), FVector2f(0.f, A->GetPlayLength()), -Car->Turned() * .5f) });
		P.Sway = Sway * .3;
		Anim->Pose = P;
		return;
	}

	const FString Pre = !bRifle ? TEXT("") : Eyes() ? TEXT("eyes_") : TEXT("rifle_");
	const auto Named = [&Pre](const TCHAR* Name) { return Pre + Name; };
	const float Ground = 1.f - Air, Stand = Ground * (1.f - Move), Go = Ground * Move, Raise = FMath::Max(Aim, Hot > 0.f ? 1.f : 0.f);
	const FVector2D W = Way.GetSafeNormal();
	const float Sum = static_cast<float>(FMath::Abs(W.X) + FMath::Abs(W.Y)) + 1e-4f, Ahead = static_cast<float>(FMath::Max(W.X, 0.)) / Sum, Back = static_cast<float>(FMath::Max(-W.X, 0.)) / Sum, Right = static_cast<float>(FMath::Max(W.Y, 0.)) / Sum, Left = static_cast<float>(FMath::Max(-W.Y, 0.)) / Sum;

	// the legs, and with them the whole body
	Loop(*Named(TEXT("idle")), Stand * (1.f - Low), P.Whole, false);
	Loop(bRifle ? TEXT("rifle_crouch") : TEXT("crouch"), Stand * Low, P.Whole, false);
	const float Quick = bRifle ? FMath::Lerp(Trot * Ahead, Dash, Dash) : Trot;
	Loop(*Named(TEXT("sprint")), Go * Quick * (1.f - Low), P.Whole, true);
	Loop(bRifle ? TEXT("rifle_crouchwalk") : TEXT("crouchwalk"), Go * Low, P.Whole, true);
	const float Slow = Go * (1.f - Low);
	if (bRifle)
	{
		Loop(*Named(TEXT("walk")), Slow * FMath::Max(0.f, Ahead - Quick), P.Whole, true);
		Loop(TEXT("jog_back"), Slow * (1.f - Dash) * Back, P.Whole, true);
		Loop(TEXT("jog_left"), Slow * (1.f - Dash) * Left, P.Whole, true);
		Loop(TEXT("jog_right"), Slow * (1.f - Dash) * Right, P.Whole, true);
	}
	else Loop(TEXT("walk"), Slow * (1.f - Quick), P.Whole, true);
	if (Air > .002f)
		if (const UAnimSequence* A = Clip(bLeap ? TEXT("leap") : TEXT("jump")))
		{
			const float Up = bLeap ? JadeMoves::LeapUp : JadeMoves::JumpUp, Down = bLeap ? JadeMoves::LeapDown : JadeMoves::JumpDown;
			P.Whole.Add({ A, Air, FMath::Clamp(Up + AirTime / .78f * (Down - Up), 0.f, Down) });
		}

	// the arms stay on the rifle whatever the legs do
	if (bRifle)
	{
		const float Steady = (1.f - Dash) * FMath::Max(Eyes() ? Low : 0.f, Go * FMath::Max3(Back, FMath::Max(Left, Right), Trot));   // whatever the legs do
		P.UpperWeight = FMath::Clamp(FMath::Max3(Raise * (1.f - Dash), Air, Steady), 0.f, 1.f);
		Loop(*Named(TEXT("aim")), Raise, P.Upper, false);
		Loop(*Named(TEXT("idle")), 1.f - Raise, P.Upper, false);
	}

	const APlayerController* PC = Cast<APlayerController>(GetController());
	const float Pitch = PC ? FRotator::NormalizeAxis(PC->GetControlRotation().Pitch) : 0.f;
	const float Dip = Reload > 0.f ? FMath::Sin(PI * FMath::Clamp(Reload / 2.15f, 0.f, 1.f)) * -16.f : 0.f;
	P.bEyes = Eyes();
	P.Pitch = Eyes() ? Pitch + Dip : bRifle ? Pitch * (1.f - .7f * Dash) + Dip : 0.f;
	P.Kick = Kick;
	P.Sway = Sway;
	Anim->Pose = P;
}

// ---------------------------------------------------------------- in and out of the car
void AJadeCharacter::GetIn(AJadeCar* Which)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !Which) return;
	Car = Which; NearCar = nullptr; Seat = 0.f; Aim = Dash = 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	if (Ducked()) UnCrouch();
	Rifle->SetVisibility(false);
	SeatFrom = GetMesh()->GetComponentLocation(); SeatTurn = GetMesh()->GetComponentQuat();
	AttachToComponent(Car->Seat(), FAttachmentTransformRules::KeepWorldTransform);
	Car->TakeSeat(this);
	PC->Possess(Car);
}

void AJadeCharacter::GetOut()
{
	if (!Car) return;
	AController* PC = Car->GetController();
	AJadeCar* Was = Car;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FVector At = Was->DoorPlace() + FVector(0.f, 0.f, 60.f);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeOut), false, this);
	Query.AddIgnoredActor(Was);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 400.f), ECC_WorldStatic, Query)) At = Hit.Location + FVector(0.f, 0.f, Half + 3.f);
	const float Yaw = Was->GetActorRotation().Yaw;
	Car = nullptr;
	SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half), FRotator(0.f, -90.f, 0.f));
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Was->Leave();
	if (PC) { PC->Possess(this); PC->SetControlRotation(FRotator(-6.f, Yaw, 0.f)); }
	Eye = FVector::ZeroVector;
}

// ---------------------------------------------------------------- every picture
/** Seen through her own eyes, her head would be in the way. */
void AJadeCharacter::HeadOff(bool bOff)
{
	if (bOff == bHeadOff) return;
	bHeadOff = bOff;
	if (bOff) GetMesh()->HideBoneByName(TEXT("Head"), PBO_None); else GetMesh()->UnHideBoneByName(TEXT("Head"));
}

void AJadeCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Car)
	{
		// into the seat in a third of a second, then she belongs to the car
		Seat = FMath::Min(1.f, Seat + Dt / .34f);
		const FTransform Home = Car->Seat()->GetComponentTransform();
		const float K = FMath::SmoothStep(0.f, 1.f, Seat);
		GetMesh()->SetWorldLocationAndRotation(FMath::Lerp(SeatFrom, Home.GetLocation(), K), FQuat::Slerp(SeatTurn, Home.GetRotation(), K));
		const FVector V = Car->GetVelocity(), Pull = Car->GetActorRotation().UnrotateVector((V - WasSpeed) / FMath::Max(Dt, .004f));
		WasSpeed = V;
		SwayRate += ((FVector2D(-Pull.X, -Pull.Y) * .00012 - Sway) * 150. - SwayRate * 11.) * FMath::Min(Dt, 1.f / 30.f);
		Sway += SwayRate * FMath::Min(Dt, 1.f / 30.f);
		HeadOff(Car->Inside() && Seat >= 1.f);
		Animate(Dt);
		return;
	}
	Hands(Dt);
	if (Car) return;
	Legs(Dt);
	Animate(Dt);
	Rifle->SetVisibility(bRifle);
	HeadOff(Eyes());
	NearCar = nullptr;
	for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (It->Reaches(GetActorLocation())) { NearCar = *It; break; }
}

void AJadeCharacter::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	if (FJadeOrbit::Apply(*this, Out)) return;
	const FRotator Look = GetController() ? GetController()->GetControlRotation() : GetActorRotation();
	FJadeStride::FIn In;
	In.Phase = Phase; In.Weight = Move; In.Run = Dash; In.Push = Push; In.LandingSpeed = Fall; In.bAir = GetCharacterMovement()->IsFalling(); In.bOwn = Eyes(); In.Calm = Aim; In.Crouch = Low;
	const FJadeStride::FOut& S = Stride.Step(Dt, In);
	const FRotationMatrix Axes(Look);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X), Right = Axes.GetUnitAxis(EAxis::Y);
	FRotator Turned = Look + FRotator(S.Pitch + Kick * .25f, S.Yaw, S.Roll);

	if (Eyes())
	{
		// The pose has the place of her eyes in it; the raised rifle brings its sight in front of them.
		const FVector At = GetMesh()->GetSocketLocation(TEXT("Eyes"));
		Out.Location = At + Right * S.Side + FVector(0.f, 0.f, S.Up);
		Fov = Ease(Fov, FMath::Lerp(84.f + S.Fov, 52.f, Aim), 16.f, Dt);
		Out.Rotation = Turned;
		Out.FOV = Fov;
		return;
	}
	ShoulderNow = Ease(ShoulderNow, Shoulder, 9.f, Dt);
	Distance = Ease(Distance, FMath::Lerp(View ? 275.f : 155.f, 92.f, Aim) + S.Back, 11.f, Dt);
	Side = Ease(Side, FMath::Lerp(View ? 58.f : 40.f, 33.f, Aim), 11.f, Dt);
	High = Ease(High, FMath::Lerp(View ? 16.f : 5.f, 3.f, Aim) - S.Low, 11.f, Dt);
	const FVector Head = GetActorLocation() + FVector(0.f, 0.f, (Ducked() ? 62.f : Half) - 24.f - (Ducked() ? 6.f : 0.f));
	Eye = Eye.IsNearlyZero() ? Head : FMath::VInterpTo(Eye, Head, Dt, 26.f);
	const FVector Want = Eye + Right * (Side * ShoulderNow + S.Side) + FVector(0.f, 0.f, High + S.Up) - Ahead * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeCamera), false, this);
	Out.Location = GetWorld()->SweepSingleByChannel(Hit, Eye, Want, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(11.f), Query) ? FVector(Hit.Location) : Want;
	Fov = Ease(Fov, FMath::Lerp(74.f + S.Fov, 54.f, Aim), 14.f, Dt);
	Out.Rotation = Turned;
	Out.FOV = Fov;
}
