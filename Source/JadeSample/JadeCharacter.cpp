#include "JadeCharacter.h"
#include "JadeBattle.h"
#include "JadeAnim.h"
#include "JadeArcade.h"
#include "JadeCar.h"
#include "JadeHouse.h"
#include "JadeCars.h"
#include "Animation/AnimSequence.h"
#include "JadeTennis.h"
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
#include "GameFramework/PlayerStart.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeHose.h"
#include "JadeLast.h"
#include "InputCoreTypes.h"
#include "CollisionQueryParams.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "JadeMoves.h"
#include "JadeOutfits.h"
#include "JadeSkirt.h"
#include "JadeHair.h"
#include "JadeHairs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "JadeBorder.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	constexpr float WalkSpeed = 285.f, AimSpeed = 165.f, LowSpeed = 150.f, LowRunSpeed = 270.f, SprintSpeed = JadeMoves::SprintSpeed, Half = 86.f;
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

	const auto Part = [this](const TCHAR* Name) { UStaticMeshComponent* C1 = CreateDefaultSubobject<UStaticMeshComponent>(Name); C1->SetupAttachment(Rifle); C1->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C1; };
	Slide = Part(TEXT("Slide"));
	Magazine = Part(TEXT("Magazine"));
	Carried = Part(TEXT("Carried"));
	Carried->SetVisibility(false);

	Clothes = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Clothes"));
	Clothes->SetupAttachment(M);
	Clothes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Clothes->SetLeaderPoseComponent(M);
	Clothes->bUseAttachParentBound = true;
	Skirt = CreateDefaultSubobject<UJadeSkirt>(TEXT("Skirt"));
	Skirt->SetupAttachment(M);
	Skirt->AddTickPrerequisiteComponent(M);
	Hair = CreateDefaultSubobject<UJadeHair>(TEXT("Hair"));
	Hair->SetupAttachment(M);
	Hair->AddTickPrerequisiteComponent(M);

	LowBody = CreateDefaultSubobject<UCapsuleComponent>(TEXT("LowBody"));
	LowBody->SetupAttachment(RootComponent);
	LowBody->InitCapsuleSize(17.f, 84.f);
	LowBody->SetRelativeLocationAndRotation(FVector(-4.f, 0.f, -19.f), FRotator(90.f, 0.f, 0.f));
	LowBody->SetCollisionResponseToAllChannels(ECR_Ignore);
	LowBody->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	LowBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);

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
	FString Last;
	int32 First = 0;
	if (bGuest)
	{
		GetCharacterMovement()->DisableMovement();
		GetCharacterMovement()->SetComponentTickEnabled(false);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // so that shots find them
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else if (GConfig->GetString(TEXT("Jade"), TEXT("Person"), Last, GGameUserSettingsIni))
		for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Bodies)); ++I) if (Last == JadeMoves::Bodies[I].Name) First = I;
	Become(First);
	if (Who < 0) Become(0);
	Hold(EJadeGun::Rifle);
	Hole = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Hole.M_Hole"));
	for (int32 I = 0; I < 4; ++I) if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/Step%d.Step%d"), I, I))) Steps.Add(S);
	Rattle = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Gear.Gear"));
}

void AJadeCharacter::Become(int32 Which)
{
	if (Which == Who || Which < 0 || Which >= static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Bodies))) return;
	const TCHAR* Name = JadeMoves::Bodies[Which].Name;
	USkeletalMesh* Shape = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Character/%s.%s"), Name, Name));
	if (!Shape) { UE_LOG(LogTemp, Warning, TEXT("Jade: %s is not here"), Name); return; }
	const FString Folder = Which ? FString::Printf(TEXT("/Game/Jade/Character/Moves_%s"), Name) : FString(TEXT("/Game/Jade/Character/Moves"));
	TMap<FName, TObjectPtr<UAnimSequence>> Found;
	for (const TCHAR* Move1 : JadeMoves::Names)
		if (UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *Folder, Move1, Move1))) Found.Add(FName(Move1), A);
	if (Found.Num() < static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Names))) UE_LOG(LogTemp, Warning, TEXT("Jade: %s has only %d of %d movements"), Name, Found.Num(), static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Names)));
	const bool bWasOff = bHeadOff;
	HeadOff(false);
	Clips = MoveTemp(Found);
	Who = Which;
	if (UJadeAnim* Anim = Cast<UJadeAnim>(GetMesh()->GetAnimInstance())) Anim->Pose = FJadePose();   // nothing of the old body may be played on the new one
	GetMesh()->SetSkeletalMesh(Shape);
	Rifle->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Rifle"));
	HeadOff(bWasOff);
	Eye = FVector::ZeroVector;
	Animate(0.f);
	FString Last;
	int32 First = 0;
	if (!bGuest && GConfig->GetString(TEXT("Jade"), *(FString(TEXT("Outfit")) + Name), Last, GGameUserSettingsIni))
		for (int32 I = 0; I < JadeOutfits::Of(Who).Num(); ++I) if (Last == JadeOutfits::Of(Who)[I].Id) First = I;
	GetMesh()->TickAnimation(0.f, false);                      // the menu stands still, but nobody may stand there with their arms spread
	GetMesh()->RefreshBoneTransforms();
	Worn = -1; Cut = Tint = 0;
	if (!bGuest)
	{
		FString Style, Shade1;
		if (GConfig->GetString(TEXT("Jade"), *(FString(TEXT("Hair")) + Name), Style, GGameUserSettingsIni)) for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(JadeHairs::Styles)); ++I) if (Style == JadeHairs::Styles[I].Id) Cut = I;
		if (GConfig->GetString(TEXT("Jade"), *(FString(TEXT("HairColor")) + Name), Shade1, GGameUserSettingsIni)) for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(JadeHairs::Shades)); ++I) if (Shade1 == JadeHairs::Shades[I].Name) Tint = I;
	}
	Hair->Put(GetMesh(), FString());
	Wear(First);
	Groom();
	if (bGuest) return;
	GConfig->SetString(TEXT("Jade"), TEXT("Person"), Name, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool AJadeCharacter::Ducked() const { return bGuest ? (Theirs.Flags & FJadeState::Duck) != 0 : !Prone.On() && GetCharacterMovement()->IsCrouching(); }
bool AJadeCharacter::Flying() const { return bGuest ? (Theirs.Flags & FJadeState::Air) != 0 : GetCharacterMovement()->IsFalling(); }
FRotator AJadeCharacter::Look() const { return bGuest ? FRotator(Theirs.LookPitch, Theirs.LookYaw, 0.f) : GetController() ? GetController()->GetControlRotation() : GetActorRotation(); }
const UAnimSequence* AJadeCharacter::Clip(const TCHAR* Name) const { const TObjectPtr<UAnimSequence>* Found = Clips.Find(FName(Name)); return Found ? Found->Get() : nullptr; }

// ---------------------------------------------------------------- what the player presses
void AJadeCharacter::Hands(float Dt)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	const AJadeHUD* Screen = Cast<AJadeHUD>(PC->GetHUD());
	if (Down > 0.f || (Screen && Screen->Menu()))                 // lying on the ground, or reading the menu while the game for two goes on
	{
		Dash = Ease(Dash, 0.f, 12.f, Dt); Aim = Ease(Aim, 0.f, 11.f, Dt);
		Flash->SetVisibility(false);
		return;
	}

	float MX = 0.f, MY = 0.f;
	PC->GetInputMouseDelta(MX, MY);
	const auto Stick = [PC](const FKey& Key) { const float V = PC->GetInputAnalogKeyState(Key); return FMath::Abs(V) > .15f ? V : 0.f; };
	const bool bScope = Scoped();
	const float Slow = bScope ? .62f / Power : FMath::Lerp(1.f, .48f, Aim);
	FRotator Now = PC->GetControlRotation();
	Now.Yaw += (MX * 2.1f + Stick(EKeys::Gamepad_RightX) * 170.f * Dt) * Slow;
	Now.Pitch = FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(Now.Pitch)) + (MY * 2.1f + Stick(EKeys::Gamepad_RightY) * 120.f * Dt) * Slow, -72.f, 72.f);
	Now.Roll = 0.f;
	PC->SetControlRotation(Now);

	const bool bPlantingNow = Act == EJadeAct::Plant;
	FVector2D Stick1((PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f) + Stick(EKeys::Gamepad_LeftY), (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + Stick(EKeys::Gamepad_LeftX));
	if (Stick1.SizeSquared() > 1.) Stick1.Normalize();
	if (bPlantingNow) Stick1 = FVector2D::ZeroVector;
	const FRotator Flat(0.f, Now.Yaw, 0.f);
	FVector Onward = Flat.RotateVector(FVector(Stick1.X, Stick1.Y, 0.));
	AJadeLast* Game = AJadeLast::Of(GetWorld());
	if (!Game && !Onward.IsNearlyZero())                                   // not into deep water and not out of the country, but along its edge
	{
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeBorder), false, this);
		const FVector P = GetActorLocation();
		const double Here = FMath::Max(0., JadeBorder::Beyond(*GetWorld(), P, Query, 108.));
		const auto Shut = [&](const FVector& D) { return JadeBorder::Beyond(*GetWorld(), P + D.GetSafeNormal() * 70., Query, 108.) > Here; };
		if (Shut(Onward)) Onward = FMath::Abs(Onward.X) > .1 && !Shut(FVector(Onward.X, 0., 0.)) ? FVector(Onward.X, 0., 0.) : FMath::Abs(Onward.Y) > .1 && !Shut(FVector(0., Onward.Y, 0.)) ? FVector(0., Onward.Y, 0.) : FVector::ZeroVector;
	}
	if (!Prone.On()) AddMovementInput(Onward);
	// fallen into deep water: it carries, up to the shoulders
	if (const double Under = JadeBorder::Water - 125. - (GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); Under > 0. && Under < 3000.)
	{
		if (GetCharacterMovement()->IsMovingOnGround()) GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		GetCharacterMovement()->Velocity.Z = FMath::FInterpTo(GetCharacterMovement()->Velocity.Z, FMath::Min(Under * 3., 260.), Dt, 6.f);
	}
	if (Game && GetActorLocation().Z < -600.) Game->Stand();
	else if (GetActorLocation().Z < -9000.) SetActorLocation(FVector(-1950., 500., 110.), false, nullptr, ETeleportType::TeleportPhysics);

	const bool bTrigger = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .4f, bPlanting = Act == EJadeAct::Plant;
	const bool bEye = PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .4f, bAim = (Spec().Of > 0 || Gun == EJadeGun::Hose) && Reload <= 0.f && !bPlanting && !Prone.Busy() && bEye;
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick), bLow = Ducked();
	const bool bRun = !bPlanting && !Prone.On() && !bLow && !(FistUp > 0.f && Act != EJadeAct::None) && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick)) && Stick1.X > .5 && !bAim && !(bTrigger && HasRifle());
	// C crouches as long as it is held. Ctrl: a tap goes down into the crouch or up again, held down it is the ground, and out of a sprint a dive
	const auto Any = [PC](bool (APlayerController::*What)(FKey) const) { return (PC->*What)(EKeys::LeftControl) || (PC->*What)(EKeys::RightControl) || (PC->*What)(EKeys::Gamepad_FaceButton_Right); };
	if (Any(&APlayerController::WasInputKeyJustPressed)) { CtrlHeld = 0.f; bCtrlDone = false; }
	if (!bCtrlDone && Any(&APlayerController::IsInputKeyDown) && (CtrlHeld += Dt) > .21f) { bCtrlDone = true; bStayLow = false; if (Prone.On()) ComeUp(); else GoDown(bShift); }
	if (!bCtrlDone && Any(&APlayerController::WasInputKeyJustReleased)) { bCtrlDone = true; if (Prone.On()) ComeUp(); else bStayLow = !bStayLow; }
	if (Prone.On() && PC->WasInputKeyJustPressed(EKeys::C)) ComeUp();
	if (!Prone.On()) { const bool bDuck = bStayLow || PC->IsInputKeyDown(EKeys::C); if (bDuck && !Ducked()) Crouch(); else if (!bDuck && Ducked()) UnCrouch(); }
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) { if (Prone.On()) ComeUp(); else if (Ducked()) bStayLow = false; else { bLeap = Dash > .5f; Jump(); } }
	if (PC->WasInputKeyJustPressed(EKeys::V) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) { View = (View + 1) % 3; Eye = FVector::ZeroVector; }
	if (PC->WasInputKeyJustPressed(EKeys::X)) Shoulder = -Shoulder;
	if (!Game && (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) 
	{
		if (AJadeSalon* Shop = AJadeSalon::Of(this); Shop && Shop->Use(*this)) return;
		if (AJadeArcade* Hall = AJadeArcade::Of(this); Hall && !AJadeBattle::Of(GetWorld()) && Hall->Use(*this)) return;
	}
	if (NearCar && (PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) { GetIn(NearCar); return; }
	if (const AJadeHose* Hose = NearCar && PC->WasInputKeyJustPressed(EKeys::E) ? AJadeHose::Of(this) : nullptr; NearCar && Gun != EJadeGun::Hose && PC->WasInputKeyJustPressed(EKeys::E) && !(Hose && *Hose->Offers(*this))) NearCar->Use(GetActorLocation());

	if (PC->WasInputKeyJustPressed(EKeys::J) || (PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up) && !Game && !AJadeBattle::Of(GetWorld()))) { OnBoard(); if (Deck.bOn) return; }

	const bool bOnFoot = GetCharacterMovement()->IsMovingOnGround();
	Dash = Ease(Dash, bRun && bOnFoot ? 1.f : bRun ? Dash : 0.f, bRun ? 9.f : 12.f, Dt);
	Aim = Ease(Aim, bAim ? 1.f : 0.f, bAim ? 15.f : 11.f, Dt);
	Hot = FMath::Max(0.f, Hot - Dt);
	UCharacterMovementComponent* C = GetCharacterMovement();
	C->MaxWalkSpeedCrouched = bShift && Stick1.X > .5 && !bAim && !(bTrigger && HasRifle()) ? LowRunSpeed : LowSpeed;
	const float Aside = static_cast<float>(FMath::Abs(Stick1.Y)), Behind = Stick1.X < 0. ? 1.f : 0.f;
	C->MaxWalkSpeed = bRun ? SprintSpeed : FMath::Lerp(WalkSpeed * (1.f - .10f * Aside - .18f * Behind), AimSpeed, Aim);

	{ const float Heavy = (1.f - .24f * Grime.Load) * (1.f - Grime.Wade); C->MaxWalkSpeed *= Heavy; C->MaxWalkSpeedCrouched *= Heavy; }   // mud and wet clothes weigh something, and deep mud holds the feet
	if (Prone.On()) Crawl(Dt, Onward, bShift, bAim || ((bEye || bTrigger) && HasRifle()), Now.Yaw);   // the wish to aim is enough: from her back she first turns over

	if (bScope)
	{
		Power = FMath::Clamp(Power + (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f), 6.f, 12.f);
		const bool bStill = PC->IsInputKeyDown(EKeys::LeftShift) && Breath > 0.f;
		Breath = FMath::Clamp(Breath + (bStill ? -Dt : PC->IsInputKeyDown(EKeys::LeftShift) ? 0.f : Dt * .7f), 0.f, 4.f);
		Unrest = FMath::FInterpTo(Unrest, bStill ? .08f : 1.f + Move * 2.f, Dt, 4.f);
	}
	Weapons(*PC, bTrigger && !(Prone.On() && (Prone.Busy() || Gun == EJadeGun::None || Gun == EJadeGun::Knife)), Dt);
	if ((FlashLeft -= Dt) <= 0.f && Flash->IsVisible()) Flash->SetVisibility(false);
}

// ---------------------------------------------------------------- two players
FJadeState AJadeCharacter::Shown() const
{
	FJadeState S;
	S.Person = static_cast<uint8>(FMath::Max(Who, 0)); S.Outfit = static_cast<uint8>(FMath::Max(Worn, 0)); S.Hair = static_cast<uint8>(Cut); S.Shade = static_cast<uint8>(Tint);
	S.Flags = (HasRifle() ? FJadeState::Rifle : 0) | (Aim > .5f ? FJadeState::Aim : 0) | (Ducked() ? FJadeState::Duck : 0) | (Flying() ? FJadeState::Air : 0) | (Dash > .5f ? FJadeState::Run : 0) | (bLeap ? FJadeState::Leap : 0) | (Reload > 0.f ? FJadeState::Reload : 0) | (Down > 0.f ? FJadeState::Down : 0);
	if (bSpray) { S.Spray = static_cast<uint8>(1 + FMath::RoundToInt(Wide * 100.f)); S.Hit = FVector3f(SprayTo); }
	S.Shots = Fired; S.Gun = static_cast<uint8>(Gun); S.Act = static_cast<uint8>(Act); S.Acts = Acts;
	S.Feet = FVector3f(GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	S.Speed = FVector3f(GetVelocity());
	if (Play.Racket)
	{
		S.Speed = FVector3f(Play.Speed);
		S.Racket = Play.Racket; S.Strokes = Play.Count; S.Until = Play.Until; S.Toss = Play.Toss; S.Hit = FVector3f(Play.Ball); S.High = Play.TakenHigh;
		S.Moves = static_cast<uint8>(Play.Kind) | static_cast<uint8>(Play.Taken) << 3; S.Has = (Play.bServes ? 1 : 0) | (Play.bLoad ? 2 : 0) | (Play.bBall ? 4 : 0);
		S.Bend[0] = static_cast<int8>(Play.Look.X); S.Bend[1] = static_cast<int8>(Play.Look.Y);
	}
	S.Low = static_cast<uint8>(Prone.Is) | (Prone.bStood ? 8 : 0); S.Roll = static_cast<int8>(FMath::RoundToInt(FMath::Atan2(FMath::Sin(Prone.Roll), FMath::Cos(Prone.Roll)) * 127.f / PI));
	if (Deck.bOn) SkateTell(S);
	S.Rest = Sits.Where | (Sits.Cutting > 0.f ? 128 : 0);
	S.Yaw = GetActorRotation().Yaw;
	const FRotator L = Look();
	S.LookYaw = L.Yaw; S.LookPitch = FRotator::NormalizeAxis(L.Pitch);
	if (Car) Car->Shown(S, bMate);
	if (InSky())
	{
		const auto Byte = [](float V) { return static_cast<int8>(FMath::RoundToInt(FMath::Clamp(V, -1.f, 1.f) * 100.f)); };
		S.Sky = static_cast<uint8>(Air2.Is); S.Speed = FVector3f(Air2.Speed);
		S.Bend[0] = Byte(Air2.Turn); S.Bend[1] = Byte((Air2.Is == EJadeSky::Fall ? Air2.Dive : Air2.Go) - Air2.Slow); S.Bend[2] = Byte(Air2.Flare);
	}
	return S;
}

void AJadeCharacter::Mirror(const FJadeState& S)
{
	const uint8 New = S.Shots - Theirs.Shots, NewActs = S.Acts - Theirs.Acts;
	const bool bFirst = Theirs.Count == 0;
	Theirs = S; Age = 0.f;
	if (S.Racket != Play.Racket && !Play.bLed) PlayTennis(S.Racket);
	if (S.Racket && !Play.bLed)
	{
		const bool bNew = S.Strokes != Play.Count;
		const auto Which = [](int32 I) { return static_cast<EJadeStroke>(FMath::Min(I & 7, 4)); };
		Play.Kind = Which(S.Moves); Play.Taken = Which(S.Moves >> 3); Play.TakenHigh = S.High; Play.bServes = (S.Has & 1) != 0; Play.bLoad = (S.Has & 2) != 0; Play.bBall = (S.Has & 4) != 0;
		Play.Ball = FVector(S.Hit); Play.Toss = S.Toss; Play.Look = FVector2D(S.Bend[0], S.Bend[1]); Play.Count = S.Strokes;
		if (bNew) { Play.Until = S.Until; Play.Stroke = 0.f; } else Play.Until = FMath::Lerp(Play.Until, S.Until, .3f);
	}
	if (bFirst) SetActorLocation(FVector(S.Feet) + FVector(0.f, 0.f, Half), false, nullptr, ETeleportType::TeleportPhysics);
	else if (New > 0 && New < 40 && !Car) Flare();
	else if (NewActs > 0 && NewActs < 40 && !Car && S.Act > 0 && S.Act < static_cast<uint8>(EJadeAct::Bolt)) { Do(static_cast<EJadeAct>(S.Act)); if (S.Gun == 0) FistUp = 1.8f; }
}

/** The other player, between two messages. */
void AJadeCharacter::Follow(float Dt)
{
	if (Theirs.Count == 0) return;
	Age += Dt;
	if (Theirs.Person != Who) Become(Theirs.Person);
	if (Theirs.Outfit != Worn) Wear(Theirs.Outfit);
	if (Theirs.Hair != Cut || Theirs.Shade != Tint) Comb(Theirs.Hair, Theirs.Shade);
	AJadeCar* Wished = Theirs.Car >= 0 ? AJadeCar::Find(GetWorld(), Theirs.Car) : nullptr;
	if (!Wished && Theirs.Car >= 16) Wished = AJadeCar::Lend(*GetWorld(), Theirs.Car, FVector(Theirs.CarAt), 0.f);   // their car in a race
	const bool bAsMate = (Theirs.CarFlags & FJadeState::Mate) != 0;
	if (Car && (Wished != Car || bAsMate != bMate)) { AJadeCar* Was = Car; GetOut(); if (Was->Extra) Was->Destroy(); }
	if (Wished && !Car)
	{
		if (bAsMate ? !Wished->Room() : Wished->Taken())            // both went for the same seat at once: it belongs to whoever came into the game first
		{
			const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
			AJadeCharacter* Mine = Wished->Own();
			if (!Link || !Mine || Mine->bMate != bAsMate || Link->SeatOf(this) > Link->Seat()) return;
			if (!bAsMate && Wished->Room()) { Mine->bMate = true; Wished->MoveOver(Mine); } else Mine->GetOut();
		}
		SitIn(Wished, bAsMate);
	}
	if (Car) { if (!bMate) Car->Follow(Theirs, Age, Dt); return; }

	const float Tall = (Theirs.Low & 7) != 0 ? FJadeDown::High : Ducked() ? 62.f : Half;
	if (!FMath::IsNearlyEqual(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), Tall)) { GetCapsuleComponent()->SetCapsuleHalfHeight(Tall); GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -Tall)); }
	const FVector Goal = FVector(Theirs.Feet) + FVector(0.f, 0.f, Tall) + FVector(Theirs.Speed) * FMath::Min(Age, .25f), Is = GetActorLocation();
	SetActorLocation(FVector::DistSquared(Is, Goal) > FMath::Square(500.) ? Goal : FMath::VInterpTo(Is, Goal, Dt, 20.f), false, nullptr, ETeleportType::TeleportPhysics);
	if ((Theirs.Skate != 0) != Deck.bOn)
	{
		if (Theirs.Skate) { Deck = FJadeSkate(); Deck.bOn = true; Deck.bLip = (Theirs.Skate & 2) != 0; Deck.Flips = Theirs.Skate >> 2; Deck.Frame = FQuat(Theirs.CarTurn).GetNormalized(); }
		else
		{
			OffBoard();
			if ((Theirs.Low & 7) == static_cast<uint8>(EJadeLow::Dive))      // fell off: the board rolls on alone
			{
				const FVector V = FVector(Theirs.Speed) * .01;
				Deck.Alone = FJadeRide(); Deck.Loose = 0.f;
				Deck.Alone.Start(Feet() * .01, FMath::Atan2(V.X, V.Y) + FMath::FRandRange(-.8, .8), FMath::Clamp(V.Size2D() * .8, 2.2, 4.5), [this](double X, double Y, double Z) { return Paving(X, Y, Z); });
			}
		}
	}
	if (const uint8 Place = Theirs.Rest & 127; Place != Sits.Where)
	{
		StandUp(FVector(Theirs.Feet), Theirs.Yaw);
		if (AJadeArcade::Here(Place))
		{
			TakeSeat(Place, FVector(Theirs.Feet), Theirs.Yaw, TEXT("idle"));
			const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
			// both went for the same side at once: whoever came into the game later takes the other one, if it is free
			if (AJadeCharacter* Own = Link ? Link->Own() : nullptr; Own && Own->Sits.Where == Place && Link->SeatOf(this) < Link->Seat())
			{
				const int32 At = Place - AJadeArcade::First;
				if (AJadeArcade* Hall = AJadeArcade::Of(this)) { if (Hall->At(At / 2, 1 - (At & 1))) { Hall->Leave(*Own); Own->Tell(TEXT("Somebody else was faster")); } else Own->Sits.Where = static_cast<uint8>(AJadeArcade::First + (At ^ 1)); }
			}
		}
		if (Place && Place <= AJadeSalon::Chairs)
		{
			TakeSeat(Place, FVector(Theirs.Feet), Theirs.Yaw, TEXT("chair_sit"));
			const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
			AJadeCharacter* Mine = Link ? Link->Own() : nullptr;
			if (AJadeSalon* Shop = AJadeSalon::Of(this); Shop && Mine && Mine->Sits.Where == Place && Link->SeatOf(this) < Link->Seat()) { Shop->Leave(*Mine); Mine->Tell(TEXT("Somebody else was faster")); }
		}
	}
	if (Sits.Where && (Theirs.Rest & 128)) Sits.Cutting = .1f;
	if (const EJadeGun G = static_cast<EJadeGun>(FMath::Min<int32>(Theirs.Gun, JadeArms::Count - 1)); G != Want) Want = G;
	bSpray = Gun == EJadeGun::Hose && Theirs.Spray > 0;
	if (bSpray) { Wide = FMath::Clamp((Theirs.Spray - 1) * .01f, 0.f, 1.f); SprayTo = SprayTo.IsZero() ? FVector(Theirs.Hit) : FMath::VInterpTo(SprayTo, FVector(Theirs.Hit), Dt, 18.f); } else SprayTo = FVector::ZeroVector;
	bLeap = (Theirs.Flags & FJadeState::Leap) != 0;
	const bool bRun = (Theirs.Flags & FJadeState::Run) != 0, bAim = (Theirs.Flags & FJadeState::Aim) != 0;
	Dash = Ease(Dash, bRun ? 1.f : 0.f, bRun ? 9.f : 12.f, Dt);
	Aim = Ease(Aim, bAim ? 1.f : 0.f, bAim ? 15.f : 11.f, Dt);
	Reload = (Theirs.Flags & FJadeState::Reload) != 0 ? (Reload > 0.f ? FMath::Max(.05f, Reload - Dt) : LoadTime()) : 0.f;
	Down = (Theirs.Flags & FJadeState::Down) != 0 ? 1.f : 0.f;
	Hot = FMath::Max(0.f, Hot - Dt); Cool -= Dt;
	if ((FlashLeft -= Dt) <= 0.f && Flash->IsVisible()) Flash->SetVisibility(false);
}

void AJadeCharacter::Vanish() { if (AJadeCar* Was = Car) { GetOut(); if (Was->Extra) Was->Destroy(); } Destroy(); }

void AJadeCharacter::Hurt(float Much, int32 By, const FVector& Shove)
{
	if (Down > 0.f || Much <= 0.f || (!bGuest && Play.Racket)) return;          // nobody shoots at the tennis court
	AJadeBattle* Battle = bGuest ? nullptr : AJadeBattle::Of(GetWorld());
	if (Battle)
	{
		if ((Battle->Safe > 0.f && By >= 0) || Battle->Phase() != AJadeBattle::EPhase::Run) return;
		if (By >= 0) { const float Held = FMath::Min(Shield, Much * .7f); Shield -= Held; Much -= Held; }
		Battle->Felt(Much);
	}
	Life -= Much; Calm = 5.f; Sting = 1.f; Bloom = FMath::Min(1.6f, Bloom + .4f);
	if (!bGuest && !Car && !Shove.IsNearlyZero()) LaunchCharacter(Shove.GetClampedToMaxSize(700.) + FVector(0., 0., 60.), true, false);
	if (!bGuest) AJadeFx::Say2D(this, TEXT("Hurt"), .7f);
	if (Life > 0.f) return;
	Life = 0.f; Down = 3.2f;
	if (Prone.On()) { Prone.Is = EJadeLow::Lie; Prone.Since = 9.f; Prone.Spin = 0.f; Prone.Pace = Prone.Across = 0.f; }
	if (Car) GetOut();
	if (Battle) { Down = 1e9f; Reload = 0.f; Battle->Fell(By); return; }
	if (AJadeLast* Game = AJadeLast::Of(GetWorld())) { Down = 1e9f; Reload = 0.f; Game->Fell(); return; }   // there somebody has to help
	if (UJadeLink* Link = By >= 0 ? GetWorld()->GetSubsystem<UJadeLink>() : nullptr) Link->Tell(TEXT("down"), {}, By);
}

void AJadeCharacter::Rise(float Health, bool bLoaded)
{
	Down = 0.f; Life = Health; Sting = 0.f; Reload = 0.f;
	OffGround();
	if (bLoaded) for (int32 I = 0; I < JadeArms::Count; ++I) Rounds[I] = JadeArms::Guns[I].Of;
	Eye = FVector::ZeroVector;
}

/** Wounds close after a while; who went down stands up again at the start. */
void AJadeCharacter::Wounds(float Dt)
{
	Sting = FMath::Max(0.f, Sting - Dt * 2.2f);
	Calm = FMath::Max(0.f, Calm - Dt);
	const bool bGame = AJadeLast::Of(GetWorld()) || AJadeBattle::Of(GetWorld());
	if (bGame) {}                                                  // there it takes first aid
	else if (!bGuest && Down > 0.f && (Down -= Dt) <= 0.f)
	{
		Down = 0.f; Rise(100.f, true);
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) { SetActorLocation(It->GetActorLocation() + FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 0.f), false, nullptr, ETeleportType::TeleportPhysics); break; }
		Eye = FVector::ZeroVector;
	}
	else if (Down <= 0.f && Calm <= 0.f) Life = FMath::Min(100.f, Life + 30.f * Dt);
	Lie = Ease(Lie, Down > 0.f && !Prone.On() ? 1.f : 0.f, Down > 0.f ? 7.f : 14.f, Dt);
	if (!Car && !InSky() && !Deck.bOn && !Sits.Where && Prone.Shown <= 0.f) GetMesh()->SetRelativeRotation(FQuat(FRotator(0.f, -90.f, 0.f)) * FQuat(FVector::XAxisVector, -Lie * 1.5f));
}

// ---------------------------------------------------------------- how she moves
void AJadeCharacter::Step(bool bLeft)
{
	const float Near1 = bGuest ? UJadeLink::Loud(GetWorld(), GetActorLocation(), 2600.f) : 1.f, Loud = FMath::Lerp(.22f, .85f, Dash) * (Ducked() ? .35f : 1.f) * Near1;
	if (Steps.Num()) UGameplayStatics::PlaySoundAtLocation(this, Steps[FMath::RandHelper(Steps.Num())], GetActorLocation() - FVector(0.f, 0.f, Half) + GetActorRightVector() * (bLeft ? -12.f : 12.f), Loud, FMath::FRandRange(.93f, 1.07f));
	if (Rattle && Dash > .5f) UGameplayStatics::PlaySoundAtLocation(this, Rattle, GetActorLocation(), (HasRifle() ? .32f : .14f) * Near1, FMath::FRandRange(.9f, 1.1f));
}

void AJadeCharacter::Legs(float Dt)
{
	const FVector V = Speeding();
	const float Speed = V.Size2D();
	const bool bFlying = Flying();

	// With the rifle she looks where you look; without it she faces where she goes.
	float Yaw = GetActorRotation().Yaw;
	const float LookYaw = Look().Yaw;
	if (Play.bLed) Yaw += FMath::FindDeltaAngleDegrees(Yaw, Play.Yaw) * (1.f - FMath::Exp(-Dt * 12.f));
	else if (bGuest) Yaw += FMath::FindDeltaAngleDegrees(Yaw, Theirs.Yaw) * (1.f - FMath::Exp(-Dt * 20.f));
	else if (Down > 0.f || Prone.On()) {}
	else if (Eyes()) Yaw = LookYaw;
	else if ((HasRifle() || FistUp > 0.f) && Dash < .5f) Yaw += FMath::FindDeltaAngleDegrees(Yaw, LookYaw) * (1.f - FMath::Exp(-Dt * (Speed > 20.f || Aim > .1f || Hot > 0.f ? 16.f : 7.f)));
	else if (Speed > 25.f) Yaw += FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(V.Rotation().Yaw)) * (1.f - FMath::Exp(-Dt * 12.f));
	SetActorRotation(FRotator(0.f, Yaw, 0.f));

	const FVector Own = GetActorRotation().UnrotateVector(V);
	if (Speed > 15.f) { FVector2D Now(Own.X, Own.Y); Now.Normalize(); Way += (Now - Way) * (1. - FMath::Exp(-Dt * 14.)); }
	Move = Ease(Move, Prone.On() ? 0.f : FMath::Clamp(Speed / 95.f, 0.f, 1.f), 15.f, Dt);
	Low = Ease(Low, Ducked() ? 1.f : 0.f, 11.f, Dt);
	Air = Ease(Air, bFlying ? 1.f : 0.f, bFlying ? 18.f : 11.f, Dt);
	AirTime = bFlying ? AirTime + Dt : 0.f;
	if (bFlying) Fall = FMath::Max(0.f, -static_cast<float>(V.Z) / 100.f);
	Push = Ease(Push, FMath::Clamp((Speed - LastSpeed) / FMath::Max(Dt, .001f) / 9000.f, -.25f, .28f), 10.f, Dt);
	LastSpeed = Speed;

	// The legs keep the pace of the ground, so feet do not slide.
	const FVector2D Going = Way.GetSafeNormal();
	const float Straight = FMath::Clamp(static_cast<float>(Going.X), 0.f, 1.f), Quick = FMath::Clamp((Speed - Me().WalkSpeed) / (SprintSpeed - Me().WalkSpeed), 0.f, 1.f) * (1.f - Low);
	Trot = Ease(Trot, FMath::Max(Dash, Quick), 12.f, Dt);
	const float Aside = FMath::Lerp(static_cast<float>(FMath::Abs(Going.Y)), 0.f, Straight), Slow = FMath::Lerp(Me().JogBackMetres, Me().JogSideMetres, Aside), Ahead = FMath::Lerp(Me().WalkMetres, Me().SprintMetres, Trot);
	const float Cycle = FMath::Max(40.f, 100.f * FMath::Lerp(FMath::Lerp(Slow, Ahead, HasRifle() || FistUp > 0.f || Eyes() || Play.Racket ? Straight : 1.f), Me().LowMetres * 1.35f, Low));
	const float Was = Phase;
	if (!bFlying && Speed > 12.f && !Prone.On())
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
	if (InSky()) { Soar(P); P.Sway = Sway; Anim->Pose = P; return; }
	if (Deck.bOn) { Skated(P); P.Sway = Sway; Anim->Pose = P; return; }
	if (Sits.Where) { Rested(P); P.Sway = Sway; Anim->Pose = P; return; }
	const auto Loop = [this](const TCHAR* Name, float Weight, FJadeLayers& To, bool bCycle) { const UAnimSequence* A = Clip(Name); if (!A || Weight < .002f) return; const float Long = FMath::Max(.01f, A->GetPlayLength()); To.Add({ A, Weight, bCycle ? Phase * Long : FMath::Fmod(Clock, Long) }); };

	if (Car)
	{
		float Along = 0.f, Still = 0.f;
		const TCHAR* Name = Car->Pose(bMate, Along, Still);
		const bool bCar = Car->Sort() == AJadeCar::ESort::Car && !bMate;
		const auto There = [this](const UAnimSequence* A) { const float Long = FMath::Max(.01f, A->GetPlayLength()); return Long - FMath::Abs(FMath::Fmod(Clock, 2.f * Long) - Long); };   // to and fro, so that nothing jumps
		const UAnimSequence* A = Clip(Name);
		if (bCar && A) P.Whole.Add({ A, 1.f, FMath::GetMappedRangeValueClamped(FVector2f(Me().SteerFrom, Me().SteerTo), FVector2f(0.f, A->GetPlayLength()), -Car->Turned() * .5f) });
		else if (A)
		{
			const UAnimSequence* Foot = Still > .002f ? Clip(TEXT("bike_still")) : nullptr;
			P.Whole.Add({ A, Foot ? 1.f - Still : 1.f, Along < 0.f ? There(A) : Along * A->GetPlayLength() });
			if (Foot) P.Whole.Add({ Foot, Still, There(Foot) });
		}
		else if (const UAnimSequence* Any = Clip(TEXT("sit"))) P.Whole.Add({ Any, 1.f, Any->GetPlayLength() * .5f });   // sitting is better than standing in the seat
		P.Sway = Sway * .3;
		Anim->Pose = P;
		return;
	}

	const bool bAny = HasRifle(), bRifle = Gun == EJadeGun::Rifle || Gun == EJadeGun::Hose;
	const TCHAR* Front = Eyes() ? TEXT("eyes_") : TEXT("");
	// the rifle was recorded with the legs going in all directions; everything else borrows them from it
	const auto Named = [&](const TCHAR* Name) { return bRifle ? (Eyes() ? FString(TEXT("eyes_")) : FString(TEXT("rifle_"))) + Name : bAny ? FString::Printf(TEXT("%s%s_%s"), Front, Spec().Stem, Name) : FString(Name); };
	const bool bSquare = bAny || FistUp > 0.f || Play.Racket > 0;                      // facing where the look goes, whichever way the feet do
	const float Ground = 1.f - Air, Stand = Ground * (1.f - Move), Go = Ground * Move, Raise = FMath::Max(Aim, Hot > 0.f ? 1.f : 0.f);
	const FVector2D W = Way.GetSafeNormal();
	const float Sum = static_cast<float>(FMath::Abs(W.X) + FMath::Abs(W.Y)) + 1e-4f, Ahead = static_cast<float>(FMath::Max(W.X, 0.)) / Sum, Back = static_cast<float>(FMath::Max(-W.X, 0.)) / Sum, Right = static_cast<float>(FMath::Max(W.Y, 0.)) / Sum, Left = static_cast<float>(FMath::Max(-W.Y, 0.)) / Sum;

	// the legs, and with them the whole body
	Loop(*Named(TEXT("idle")), Stand * (1.f - Low), P.Whole, false);
	Loop(bAny ? TEXT("rifle_crouch") : TEXT("crouch"), Stand * Low, P.Whole, false);
	const float Quick = bSquare ? FMath::Lerp(Trot * Ahead, Dash, Dash) : Trot;
	Loop(*Named(TEXT("sprint")), Go * Quick * (1.f - Low), P.Whole, true);
	Loop(bAny ? TEXT("rifle_crouchwalk") : TEXT("crouchwalk"), Go * Low, P.Whole, true);
	const float Slow = Go * (1.f - Low);
	if (bSquare)
	{
		Loop(!bAny ? TEXT("walk") : Eyes() ? TEXT("eyes_walk") : TEXT("rifle_walk"), Slow * FMath::Max(0.f, Ahead - Quick), P.Whole, true);
		Loop(TEXT("jog_back"), Slow * (1.f - Dash) * Back, P.Whole, true);
		Loop(TEXT("jog_left"), Slow * (1.f - Dash) * Left, P.Whole, true);
		Loop(TEXT("jog_right"), Slow * (1.f - Dash) * Right, P.Whole, true);
	}
	else Loop(TEXT("walk"), Slow * (1.f - Quick), P.Whole, true);
	if (Air > .002f)
		if (const UAnimSequence* A = Clip(bLeap ? TEXT("leap") : TEXT("jump")))
		{
			const float Up = bLeap ? Me().LeapUp : Me().JumpUp, Low1 = bLeap ? Me().LeapDown : Me().JumpDown;
			P.Whole.Add({ A, Air, FMath::Clamp(Up + AirTime / .78f * (Low1 - Up), 0.f, Low1) });
		}

	if (Play.Racket) { Racketed(P); P.Sway = Sway; Anim->Pose = P; return; }

	// the arms stay on what they hold whatever the legs do
	if (bRifle)
	{
		const float Steady = (1.f - Dash) * FMath::Max(Eyes() ? Low : 0.f, Go * FMath::Max3(Back, FMath::Max(Left, Right), Trot));   // whatever the legs do
		P.UpperWeight = FMath::Clamp(FMath::Max3(Raise * (1.f - Dash), Air, Steady), 0.f, 1.f);
		Loop(*Named(TEXT("aim")), Raise, P.Upper, false);
		Loop(*Named(TEXT("idle")), 1.f - Raise, P.Upper, false);
	}
	else if (bAny)
	{
		const float Up = Gun == EJadeGun::Knife ? 0.f : Raise * (1.f - Dash);
		P.UpperWeight = 1.f;
		Loop(*Named(TEXT("aim")), Up, P.Upper, false);
		Loop(*Named(TEXT("idle")), (1.f - Up) * (1.f - Dash), P.Upper, false);
		Loop(*Named(TEXT("sprint")), Dash, P.Upper, true);
	}
	else if (Guard > .01f) { P.UpperWeight = Guard; Loop(*(FString(Front) + TEXT("fist_idle")), 1.f, P.Upper, false); }

	// something short over everything else: loading, a stroke, the bolt, the claymore
	const float Loads = LoadTime(), Goes = Reload > 0.f ? Loads - Reload : ActTime, Long = Reload > 0.f ? Loads : JadeArms::Long(Act);
	const UAnimSequence* Over = Reload > 0.f ? Clip(*FString::Printf(TEXT("%s%s_load"), Front, Spec().Stem)) : Act != EJadeAct::None ? Clip(*(FString(Front) + JadeArms::Move(Act))) : nullptr;
	if (Over)
	{
		const bool bClose = Eyes() && Reload > 0.f && Gun == EJadeGun::Pistol;     // through her eyes the pistol would leave the picture while it is loaded
		const float Broad = FMath::Clamp(FMath::Min(Goes / .07f, (Long - Goes) / .10f), 0.f, 1.f) * (bClose ? .55f : 1.f), Before1 = P.UpperWeight;
		const FJadeLayer Layer{ Over, Broad, FMath::Clamp(Goes / FMath::Max(.01f, Long), 0.f, 1.f) * Over->GetPlayLength() };
		if (Act == EJadeAct::Plant && Reload <= 0.f) { for (FJadeLayer& L : P.Whole) L.Weight *= 1.f - Broad; P.Whole.Add(Layer); P.UpperWeight = Before1 * (1.f - Broad); }
		else { for (FJadeLayer& L : P.Upper) L.Weight *= Before1 * (1.f - Broad); P.Upper.Add(Layer); P.UpperWeight = Before1 * (1.f - Broad) + Broad; }
	}

	const float Pitch = Down > 0.f || Act == EJadeAct::Plant ? 0.f : FRotator::NormalizeAxis(Look().Pitch);
	const float Dip = (Reload > 0.f && !Over ? FMath::Sin(PI * FMath::Clamp(Reload / Loads, 0.f, 1.f)) * -16.f : 0.f) - (bAny ? (1.f - FMath::SmoothStep(0.f, 1.f, Drawn)) * (Eyes() ? 48.f : 10.f) : 0.f);
	// hands that work below the picture come up a little
	const float Raised = !Eyes() ? 0.f : 24.f * Guard * (1.f - Drawn * (bAny ? 1.f : 0.f)) + (Reload > 0.f && Over ? (Gun == EJadeGun::Pistol ? 15.f : 7.f) * FMath::SmoothStep(0.f, 1.f, FMath::Clamp(FMath::Min(Goes, Long - Goes) / .3f, 0.f, 1.f)) : 0.f);
	P.bEyes = Eyes();
	P.Pitch = Eyes() ? Pitch + Dip + Raised : bSquare ? Pitch * (1.f - .7f * Dash) + Dip : 0.f;
	P.Kick = Kick;
	P.Sway = Sway;
	Grovel(P);
	Anim->Pose = P;
}

// ---------------------------------------------------------------- in and out of the car
void AJadeCharacter::GetIn(AJadeCar* Which)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !Which || !Which->Room()) return;
	OffGround(); bStayLow = false;
	if (Ducked()) UnCrouch();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SitIn(Which, Which->Taken());
	PC->Possess(Car);
}

/** Into the car: behind the wheel, or beside the one who drives. */
void AJadeCharacter::SitIn(AJadeCar* Which, bool bAsMate)
{
	Car = Which; bMate = bAsMate; NearCar = nullptr; Seat = 0.f; Aim = Dash = 0.f;
	SetActorEnableCollision(false);
	Kept = Later(); Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f; Act = EJadeAct::None; Reload = 0.f;
	Parts();
	SeatFrom = GetMesh()->GetComponentLocation(); SeatTurn = GetMesh()->GetComponentQuat();
	AttachToComponent(Car->Seat(), FAttachmentTransformRules::KeepWorldTransform);
	Car->TakeSeat(this, bMate);
}

void AJadeCharacter::GetOut()
{
	if (!Car) return;
	AController* PC = bGuest ? nullptr : Car->GetController();
	AJadeCar* Was = Car;
	const bool bWasMate = bMate;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FVector At = Was->DoorPlace(bWasMate) + FVector(0.f, 0.f, 60.f);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeOut), false, this);
	Query.AddIgnoredActor(Was);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 400.f), ECC_WorldStatic, Query)) At = Hit.Location + FVector(0.f, 0.f, Half + 3.f);
	const float Yaw = Was->GetActorRotation().Yaw;
	Car = nullptr; bMate = false;
	Want = Kept;
	SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Half), FRotator(0.f, -90.f, 0.f));
	SetActorEnableCollision(true);
	if (!bGuest) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Was->Leave(this);
	if (PC) { PC->Possess(this); PC->SetControlRotation(FRotator(-6.f, Yaw, 0.f)); }
	Eye = FVector::ZeroVector;
}

// ---------------------------------------------------------------- every picture
/** Seen through her own eyes, her head would be in the way. */
/** Shows or hides those parts of a model that carry one of these surfaces. */
void AJadeCharacter::Pieces(USkinnedMeshComponent* Of, const FString& Which, bool bShow) const
{
	const USkinnedAsset* A = Of->GetSkinnedAsset();
	const FSkeletalMeshRenderData* Data = A ? A->GetResourceForRendering() : nullptr;
	if (!Data) return;
	TArray<FString> Names;
	Which.ParseIntoArrayWS(Names);
	const TArray<FSkeletalMaterial>& All = A->GetMaterials();
	for (int32 L = 0; L < Data->LODRenderData.Num(); ++L) for (int32 S = 0; S < Data->LODRenderData[L].RenderSections.Num(); ++S)
	{
		const int32 M = Data->LODRenderData[L].RenderSections[S].MaterialIndex;
		if (All.IsValidIndex(M) && Names.Contains(All[M].MaterialSlotName.ToString())) Of->ShowMaterialSection(M, S, bShow, L);
	}
}

void AJadeCharacter::Wear(int32 Which)
{
	const TConstArrayView<JadeOutfits::FOutfit> All = JadeOutfits::Of(FMath::Max(Who, 0));
	if (Which == Worn || !All.IsValidIndex(Which)) return;
	const JadeOutfits::FOutfit& O = All[Which];
	const FString Name = FString::Printf(TEXT("%s_%s"), Me().Name, O.Id);
	const auto Load = [&Name](const TCHAR* Tail) { return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Outfit/%s%s.%s%s"), *Name, Tail, *Name, Tail)); };
	const bool bModel = Which > 0 && !O.Dye;
	USkeletalMesh* Shape = bModel ? Load(TEXT("")) : nullptr;
	if (bModel && !Shape) { UE_LOG(LogTemp, Warning, TEXT("Jade: %s is not here"), *Name); if (Worn < 0) Wear(0); return; }
	Worn = Which; bBagOff = false; FlowShown = -1.f;
	for (int32 L = 0; GetMesh()->GetSkeletalMeshAsset() && L < GetMesh()->GetNumLODs(); ++L) GetMesh()->ShowAllMaterialSections(L);
	Pieces(GetMesh(), O.Hide, false);
	GetMesh()->SetCustomPrimitiveDataFloat(1, O.Dye);
	Clothes->SetSkeletalMesh(Shape);
	Clothes->SetVisibility(Shape != nullptr);
	if (Shape) Clothes->SetLeaderPoseComponent(GetMesh(), true);
	USkeletalMesh* Hanging = O.bSkirt ? Load(TEXT("_skirt")) : nullptr;
	Skirt->SetSkinnedAssetAndUpdate(Hanging);
	Skirt->SetVisibility(Hanging && Skirt->Hang(GetMesh(), Name));
	Groom();
	Counted();
	if (bGuest) return;
	GConfig->SetString(TEXT("Jade"), *(FString(TEXT("Outfit")) + Me().Name), O.Id, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AJadeCharacter::Comb(int32 Style, int32 Shade)
{
	Style = FMath::Clamp(Style, 0, static_cast<int32>(UE_ARRAY_COUNT(JadeHairs::Styles)) - 1); Shade = FMath::Clamp(Shade, 0, static_cast<int32>(UE_ARRAY_COUNT(JadeHairs::Shades)) - 1);
	if (Style == Cut && Shade == Tint) return;
	Cut = Style; Tint = Shade;
	Groom();
	if (bGuest) return;
	GConfig->SetString(TEXT("Jade"), *(FString(TEXT("Hair")) + Me().Name), JadeHairs::Styles[Cut].Id, GGameUserSettingsIni);
	GConfig->SetString(TEXT("Jade"), *(FString(TEXT("HairColor")) + Me().Name), JadeHairs::Shades[Tint].Name, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AJadeCharacter::Groom()
{
	if (Who < 0) return;
	const JadeHairs::FHead& H = JadeHairs::Heads[Who];
	const JadeHairs::FStyle& S = JadeHairs::Styles[Cut];
	const JadeHairs::FShade& C = JadeHairs::Shades[Tint];
	const FString Name = Cut ? FString::Printf(TEXT("%s_%s"), Me().Name, S.Id) : FString();
	if (Hair->Name() != Name) Hair->Put(GetMesh(), Name);
	const bool bNew = Hair->Worn();
	Hair->SetVisibility(bNew && !bHeadOff);
	TArray<FString> Old, Gone;
	FString(H.Hide).ParseIntoArrayWS(Old); FString(H.Cut).ParseIntoArrayWS(Gone);
	Pieces(GetMesh(), H.Hide, !bNew);
	// the skin ends below the new hair, also the parts of it that belong to the clothes
	for (USkeletalMeshComponent* On : { GetMesh(), Clothes.Get() })
	{
		On->EmptyOverrideMaterials();
		if (!On->GetSkeletalMeshAsset()) continue;
		const TArray<FName> Slots = On->GetMaterialSlotNames();
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const FString Slot = Slots[I].ToString();
			if (bNew && Gone.Contains(Slot)) { if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Jade/Materials/%s/MI_%s_cut.MI_%s_cut"), Me().Name, *Slot, *Slot))) On->SetMaterial(I, M); }
			else if (!bNew && Tint && Old.Contains(Slot))                    // their own hair in another color
				if (UMaterialInstanceDynamic* M = On->CreateDynamicMaterialInstance(I))
				{
					const auto Deep = [](float V) { return FMath::Pow(V, 1.25f) * .8f; };
					M->SetScalarParameterValue(TEXT("Painted"), 0.f);                // dark strands have no color left that could be changed
					M->SetVectorParameterValue(TEXT("Color"), FLinearColor(Deep(C.Color.R), Deep(C.Color.G), Deep(C.Color.B)));
				}
		}
	}
	if (!bNew) return;
	Hair->Paint(Tint ? C.Color : H.Own, S.Scalp, S.Rough);
	Pieces(Hair, TEXT("hair_lining_d hair_lining_pixels hair_lining_robin"), !Clothes->GetSkeletalMeshAsset());   // nobody looks down into the collar of an outfit
}

void AJadeCharacter::Dress(bool bOn)
{
	if (bOn == bDressing) return;
	bDressing = bOn; DressNear = 0.f; DressTurn = 25.f;
	if (bOn) { OffGround(); bStayLow = false; if (Ducked()) UnCrouch(); Dash = Aim = 0.f; Kept = Later(); Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f; Act = EJadeAct::None; Reload = 0.f; }
	else Want = Kept;
	Eye = FVector::ZeroVector;
}

/** Loose cloth stirs when she moves; and a bag is put down when she sits. */
void AJadeCharacter::Swing(float Dt)
{
	const float Speed = Car ? 0.f : static_cast<float>(Speeding().Size());
	Flow = Ease(Flow, FMath::Clamp(.10f + Speed / 480.f, 0.f, 1.2f), 5.f, Dt);
	if (FMath::Abs(Flow - FlowShown) > .015f) { FlowShown = Flow; Clothes->SetCustomPrimitiveDataFloat(0, Flow); Skirt->SetCustomPrimitiveDataFloat(0, Flow); }
	const TConstArrayView<JadeOutfits::FOutfit> All = JadeOutfits::Of(FMath::Max(Who, 0));
	if (All.IsValidIndex(Worn) && *All[Worn].Bag && bBagOff != (Car != nullptr || Sits.Where != 0)) { bBagOff = Car != nullptr || Sits.Where != 0; Pieces(Clothes, All[Worn].Bag, !bBagOff); Pieces(Skirt, All[Worn].Bag, !bBagOff); }
}

void AJadeCharacter::HeadOff(bool bOff)
{
	if (bOff == bHeadOff) return;
	bHeadOff = bOff;
	if (bOff) GetMesh()->HideBoneByName(TEXT("Head"), PBO_None); else GetMesh()->UnHideBoneByName(TEXT("Head"));
	if (Hair) Hair->SetVisibility(!bOff && Hair->Worn());
}

void AJadeCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bGuest) { Follow(Dt); Aloft(Dt); }
	Wounds(Dt);
	Swing(Dt);
	Wishing(Dt);
	if (Car)
	{
		// into the seat in a third of a second, then she belongs to the car
		Seat = FMath::Min(1.f, Seat + Dt / .34f);
		const FTransform Home = Car->Seat()->GetComponentTransform();
		const float K = FMath::SmoothStep(0.f, 1.f, Seat);
		GetMesh()->SetWorldLocationAndRotation(FMath::Lerp(SeatFrom, Home.TransformPosition(Car->SeatShift(bMate)), K), FQuat::Slerp(SeatTurn, Home.GetRotation(), K));
		const FVector V = Car->GetVelocity(), Pull = Car->GetActorRotation().UnrotateVector((V - WasSpeed) / FMath::Max(Dt, .004f));
		WasSpeed = V;
		SwayRate += ((FVector2D(-Pull.X, -Pull.Y) * .00012 - Sway) * 150. - SwayRate * 11.) * FMath::Min(Dt, 1.f / 30.f);
		Sway += SwayRate * FMath::Min(Dt, 1.f / 30.f);
		HeadOff(!bGuest && Car->Inside() && Seat >= 1.f);
		Animate(Dt);
		return;
	}
	if (InSky())
	{
		if (!bGuest) Flight(Dt);
		if (InSky())
		{
			Clock += Dt; NearCar = nullptr; Move = 0.f;
			const float Fast = FMath::Min(1.f, static_cast<float>(Speeding().Size()) / 4500.f);
			Sway += (FVector2D(-.10 - .34 * Fast + .06 * Fast * FMath::Sin(Clock * 13.), .07 * Fast * FMath::Sin(Clock * 9.3)) - Sway) * (1. - FMath::Exp(-Dt * 9.));
			HeadOff(false);
			Animate(Dt);
			Parts();
			return;
		}
	}
	if (Deck.bOn)
	{
		NearCar = nullptr;
		if (bGuest) SkateShown(Dt); else Skate(Dt);
		if (Deck.bOn) SkateStand(Dt);
		Boards(Dt); Animate(Dt); Parts(); HeadOff(false);
		return;                                               // also when she just got off: the same key would put her on it again
	}
	if (Sits.Where)
	{
		NearCar = nullptr;
		Resting(Dt); Animate(Dt); Parts(); HeadOff(!bGuest && Sits.bHeadless);
		Unseen(Sits.bUnseen);
		return;
	}
	if (Deck.Loose >= 0.f || Deck.SaysLeft > 0.f || Deck.Lying > 0.f || (Plank && Plank->IsVisible())) Boards(Dt);
	if (Play.Racket)
	{
		NearCar = nullptr;
		Legs(Dt); Racketing(Dt); Animate(Dt);
		HeadOff(false);
		return;
	}
	if (!bGuest && !bDressing) Hands(Dt);
	if (Car || Deck.bOn || Sits.Where) return;
	Legs(Dt);
	if (bGuest) CrawlShown(Dt);
	Flatten(Dt);
	Soil(Dt);
	Acting(Dt);
	Animate(Dt);
	Parts();
	Unseen(Scoped());                                           // through the scope there is nothing of oneself in the picture
	HeadOff(Eyes() && !bDressing);
	NearCar = nullptr;
	if (bGuest || bDressing || Down > 0.f || AJadeBattle::Of(GetWorld())) return;
	double Best = 1e12;
	for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (!It->Extra && It->Room() && It->Reaches(GetActorLocation())) { const double Far = FVector::DistSquared(It->GetActorLocation(), GetActorLocation()); if (Far < Best) { Best = Far; NearCar = *It; } }
}

/** Nothing of oneself in one's own picture; the shadow stays. */
void AJadeCharacter::Unseen(bool bNow)
{
	if (bNow == bWasScoped) return;
	bWasScoped = bNow;
	TInlineComponentArray<UPrimitiveComponent*> All(this);
	for (UPrimitiveComponent* P : All) P->SetOwnerNoSee(bNow);
}

void AJadeCharacter::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	if (FJadeOrbit::Apply(*this, Out)) return;
	if (const AJadeBattle* Battle = AJadeBattle::Of(GetWorld())) if (const AJadeCharacter* Whom = Battle->Watching()) { WatchCamera(*Whom, Dt, Out); return; }
	if (InSky()) { SkyCamera(Dt, Out); return; }
	if (Deck.bOn) { SkateCamera(Dt, Out); return; }
	if (Sits.Where) { if (AJadeArcade* Hall = AJadeArcade::Here(Sits.Where) ? AJadeArcade::Of(this) : nullptr) { Hall->Shoot(*this, Dt, Out); Fov = Out.FOV; } else SitCamera(Out); return; }
	if (Play.bLed) if (AJadeTennis* Match = AJadeTennis::Of(GetWorld())) { Match->Shoot(Dt, Out); return; }
	if (bDressing)
	{
		// in front of the wardrobe: all of her, a little to the right of the list
		DressNear = Ease(DressNear, 1.f, 5.f, Dt);
		const float Tall = Me().Eyes + 14.f;
		const FRotator From(0.f, GetActorRotation().Yaw + DressTurn, 0.f);
		const FVector Mid = GetActorLocation() + FVector(0.f, 0.f, Tall * .5f - Half + 1.f), Goal = Mid + From.Vector() * FMath::Lerp(420.f, 330.f, DressNear) + FVector(0.f, 0.f, 22.f);
		FHitResult Wall;
		FCollisionQueryParams Skip(SCENE_QUERY_STAT(JadeDress), false, this);
		Out.Location = GetWorld()->SweepSingleByChannel(Wall, Mid, Goal, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(11.f), Skip) ? FVector(Wall.Location) : Goal;
		Out.Rotation = (Mid - Out.Location).Rotation();
		Out.Location += FRotationMatrix(Out.Rotation).GetUnitAxis(EAxis::Y) * -52.f;
		Out.FOV = Fov = 52.f;
		return;
	}
	const FRotator Looking = Look();
	FJadeStride::FIn In;
	In.Phase = Phase; In.Weight = Move; In.Run = Dash; In.Push = Push; In.LandingSpeed = Fall; In.bAir = GetCharacterMovement()->IsFalling(); In.bOwn = Eyes(); In.Calm = Aim; In.Crouch = Low;
	const FJadeStride::FOut& S = Stride.Step(Dt, In);
	if (Scoped())
	{
		const float T = GetWorld()->GetTimeSeconds(), K = Unrest * .16f;
		Out.Location = GetMesh()->GetSocketLocation(TEXT("Eyes")) + Looking.Vector() * 24.;
		Out.Rotation = Looking + FRotator(K * (FMath::Sin(T * 1.13f) + .4f * FMath::Sin(T * 2.7f)) + Kick * .3f, K * (FMath::Sin(T * .83f + 1.f) + .3f * FMath::Sin(T * 3.1f)), 0.f);
		Out.FOV = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(37.f)) / Power));
		Fov = 50.f;
		return;
	}
	const FRotationMatrix Axes(Looking);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X), Right = Axes.GetUnitAxis(EAxis::Y);
	FRotator Turned = Looking + FRotator(S.Pitch + Kick * .25f, S.Yaw, S.Roll);

	if (Eyes())
	{
		// The pose has the place of her eyes in it; the raised rifle brings its sight in front of them.
		const FVector At = GetMesh()->GetSocketLocation(TEXT("Eyes"));
		Out.Location = At + Right * S.Side + FVector(0.f, 0.f, S.Up);
		Fov = Ease(Fov, FMath::Lerp(84.f + S.Fov, Spec().EyesZoom, Aim), 16.f, Dt);
		Out.Rotation = Turned;
		Out.FOV = Fov;
		return;
	}
	ShoulderNow = Ease(ShoulderNow, Shoulder, 9.f, Dt);
	Distance = Ease(Distance, FMath::Lerp(View ? 275.f : 155.f, 92.f, Aim) + S.Back, 11.f, Dt);
	Side = Ease(Side, FMath::Lerp(View ? 58.f : 40.f, 33.f, Aim), 11.f, Dt);
	High = Ease(High, FMath::Lerp(View ? 16.f : 5.f, 3.f, Aim) - S.Low, 11.f, Dt);
	Prone.View = Ease(Prone.View, Prone.On() && Prone.Is != EJadeLow::Rise ? 1.f : 0.f, 7.f, Dt);
	const FVector Head = Prone.On() || Prone.View > .01f ? Feet() + FVector(0.f, 0.f, FMath::Lerp(2.f * Half - 24.f + Me().Eyes - 160.f, 56.f, Prone.View)) : GetActorLocation() + FVector(0.f, 0.f, (Ducked() ? 62.f : Half) - 24.f - (Ducked() ? 6.f : 0.f) + (Me().Eyes - 160.f) * (Ducked() ? .6f : 1.f));
	Eye = Eye.IsNearlyZero() ? Head : FMath::VInterpTo(Eye, Head, Dt, 26.f);
	const FVector Goal = Eye + Right * (Side * ShoulderNow + S.Side) + FVector(0.f, 0.f, High + S.Up) - Ahead * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeCamera), false, this);
	Out.Location = GetWorld()->SweepSingleByChannel(Hit, Eye, Goal, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(11.f), Query) ? FVector(Hit.Location) : Goal;
	Fov = Ease(Fov, FMath::Lerp(74.f + S.Fov, Spec().Zoom, Aim), 14.f, Dt);
	Out.Rotation = Turned;
	Out.FOV = Fov;
}
