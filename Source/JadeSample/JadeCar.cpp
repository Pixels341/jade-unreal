#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeBorder.h"
#include "JadeCharacter.h"
#include "JadeCourse.h"
#include "JadeGame.h"
#include "JadeLink.h"
#include "JadeRace.h"
#include "JadeTour.h"
#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "CollisionQueryParams.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float Lift = 62.f;                                // the middle of the hull above the ground
	constexpr float Travel = 13.f, Rest = 26.f;                 // how far a spring gives, and how long its line is above the wheel's middle
	const TCHAR* Names[] = { TEXT("wheel_FL"), TEXT("wheel_FR"), TEXT("wheel_RL"), TEXT("wheel_RR") };
	/** After the car's own color come these. */
	const FLinearColor Colours[] = { FLinearColor(.939f, .565f, .0040f), FLinearColor(.55f, .012f, .018f), FLinearColor(.012f, .085f, .42f), FLinearColor(.012f, .20f, .09f), FLinearColor(.72f, .72f, .70f), FLinearColor(.012f, .012f, .014f), FLinearColor(.80f, .10f, .32f) };

	float Soft(float T) { T = FMath::Clamp(T, 0.f, 1.f); return T * T * (3.f - 2.f * T); }
	FQuat Around(const FVector& Axis, float Angle) { return FQuat(Axis, Angle); }

	/** How far a bike leans over at most (radians) at these speeds (m/s). */
	float LeanMost(float V)
	{
		constexpr float At[] = { 3.f, 6.f, 10.f, 16.f }, Most[] = { .34f, .60f, .78f, .87f };
		if (V <= At[0]) return Most[0];
		for (int32 I = 1; I < 4; ++I) if (V < At[I]) return FMath::Lerp(Most[I - 1], Most[I], (V - At[I - 1]) / (At[I] - At[I - 1]));
		return Most[3];
	}
	/** Unreal's own easing, with the order of the browser game: from, to, value. */
	float Between(float From, float To, float V) { return FMath::SmoothStep(From, To, V); }
	constexpr float LeanAll = .85f;                              // the recorded riders lean this far to either side
}

AJadeCar::ESort AJadeCar::Sort() const { return static_cast<ESort>(Is->Sort); }

/** Which recorded movement somebody on this seat makes. Along: 0 leaning or steering all the way to the left, 1 to the right, below 0: the movement just goes on. Still: how much of a foot is on the ground. */
const TCHAR* AJadeCar::Pose(bool bAsMate, float& Along, float& Still) const
{
	Still = 0.f; Along = -1.f;
	switch (Sort())
	{
	case ESort::Bike:
		Along = FMath::Clamp(.5f + .5f * Lean / LeanAll, 0.f, 1.f);
		if (!bAsMate) Still = Soft(1.f - (GetVelocity().Size2D() / 100.f - .5f) / 1.7f);
		return bAsMate ? TEXT("bike_back") : TEXT("bike_ride");
	case ESort::Quad: if (!bAsMate) Along = FMath::Clamp(.5f + .5f * Steer, 0.f, 1.f); return bAsMate ? TEXT("quad_back") : TEXT("quad_ride");
	case ESort::Copter: return bAsMate ? TEXT("copter_mate") : TEXT("copter_fly");
	case ESort::Pod: return bAsMate ? TEXT("pod_mate") : TEXT("pod_sit");
	default: return bAsMate ? TEXT("car_mate") : TEXT("sit");
	}
}

AJadeCar::AJadeCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->SetBoxExtent(FVector(248.f, 92.f, 34.f));       // BeginPlay gives it the size of the car
	Hull->SetCollisionProfileName(TEXT("PhysicsActor"));
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Hull->SetSimulatePhysics(true);
	Hull->SetLinearDamping(.02f);
	Hull->SetAngularDamping(.6f);
	RootComponent = Hull;

	Rig = CreateDefaultSubobject<USceneComponent>(TEXT("Rig"));
	Rig->SetupAttachment(Hull);
	Rig->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Lift), FRotator(0.f, -90.f, 0.f));

	Is = &JadeCars::All()[0];
	for (int32 I = 0; I < 2; ++I)
	{
		USpotLightComponent* Lamp = CreateDefaultSubobject<USpotLightComponent>(I ? TEXT("LampRight") : TEXT("LampLeft"));
		Lamp->SetupAttachment(Hull);
		Lamp->SetRelativeRotation(FRotator(-3.5f, 0.f, 0.f));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(400.f);
		Lamp->SetInnerConeAngle(9.f);
		Lamp->SetOuterConeAngle(31.f);
		Lamp->SetAttenuationRadius(6500.f);
		Lamp->SetLightColor(FLinearColor(1.f, .95f, .86f));
		Lamp->SetVisibility(false);
		Lamps.Add(Lamp);
	}
	Engine = CreateDefaultSubobject<UAudioComponent>(TEXT("Engine"));
	Engine->SetupAttachment(Hull);
	Engine->bAutoActivate = false;
}

void AJadeCar::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

/** Puts the car together from its parts. */
void AJadeCar::Build()
{
	Is = &JadeCars::Get(Kind);
	KindNo = static_cast<int32>(Is - JadeCars::All().GetData());
	Hull->SetBoxExtent(FVector(Is->HalfLong - 7.f, Is->HalfWide - 6.f, 34.f));
	Hull->SetMassOverrideInKg(NAME_None, Is->Mass, true);
	const bool bBike = Sort() == ESort::Bike;
	Hull->SetCenterOfMass(bBike ? FVector(0.f, 0.f, -40.f) : Sort() == ESort::Quad ? FVector(0.f, 0.f, -34.f) : Sort() == ESort::Copter ? FVector(0.f, 0.f, -20.f) : FVector(8.f, 0.f, -16.f));
	for (int32 I = 0; I < 4; ++I)
	{
		Wheels[I].bFront = I < 2;
		Wheels[I].At = FVector(I < 2 ? Is->HalfBase : -Is->HalfBase, (I % 2 ? 1.f : -1.f) * (bBike ? 22.f : Is->HalfTrack), Is->Radius - Lift);   // a bike stands on four invisible points; that it leans is only drawn
	}
	for (int32 I = 0; I < 2; ++I) Lamps[I]->SetRelativeLocation(FVector(Is->Lamp.Y + 1.f, I ? Is->Lamp.X : -Is->Lamp.X, Is->Lamp.Z - Lift));
	for (const FCarPart& P : Is->Parts)
	{
		UStaticMeshComponent* First = nullptr;
		for (const bool bGlass : { false, true })
		{
			if (!(bGlass ? P.bGlass : P.bBody)) continue;
			const FString File = FString(P.Name) + (bGlass ? TEXT("_glass") : TEXT(""));
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(First ? static_cast<USceneComponent*>(First) : Rig.Get());
			if (!First) C->SetRelativeLocation(P.At);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(!bGlass);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Car/%s/%s.%s"), Is->Id, *File, *File)));
			C->RegisterComponent();
			const TArray<FName> Slots = C->GetMaterialSlotNames();
			for (int32 I = 0; I < Slots.Num(); ++I) if (Slots[I].ToString().Contains(TEXT("car_paint"))) Paints.Add(C->CreateDynamicMaterialInstance(I));
			Placed(C, P);
			Shapes.Add(C);
			if (!First) First = C;
		}
		if (First) Joints.Add(P.Name, First);
	}
	if (UStaticMeshComponent* Cover = Joint(TEXT("softtop"))) Cover->SetVisibility(false, true);
	if (USoundBase* Hum = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Is->Sound, Is->Sound))) Engine->SetSound(Hum);
}

FVector AJadeCar::SeatShift(bool bMate) const { if (Sort() != ESort::Car) return FVector::ZeroVector; FVector Off = Is->Hip - JadeCars::All()[0].Hip; if (bMate) Off.X = -Off.X; return Off; }   // the others were recorded each in its own
FVector AJadeCar::DoorPlace(bool bMate) const { return GetActorTransform().TransformPosition(FVector(Is->Hip.Y - 2.f, (bMate ? 1.f : -1.f) * (Is->HalfWide + 52.f), 0.f)); }
AJadeCharacter* AJadeCar::Own() const { return Driver && !Driver->bGuest ? Driver : Mate && !Mate->bGuest ? Mate : nullptr; }
bool AJadeCar::Led() const { return Run == ERun::Follows || (Run == ERun::Driver && Driver && Driver->bGuest); }
bool AJadeCar::Reaches(const FVector& From) const { const FVector P = GetActorTransform().InverseTransformPosition(From); return FVector2D(FMath::Max(0., FMath::Abs(P.X) - Is->HalfLong), FMath::Max(0., FMath::Abs(P.Y) - Is->HalfWide)).Size() < 130. && FMath::Abs(P.Z) < 220.; }

/** Doors nobody gets in by: two at the back that swing to the sides, and a second one on each side of a car with four doors. */
int32 AJadeCar::At(const FVector& From) const
{
	const FVector P = GetActorTransform().InverseTransformPosition(From);
	if (FMath::Abs(P.Z) > 220.) return 0;
	if (Joints.Contains(TEXT("gate_L")) && P.X < -Is->HalfLong + 30. && P.X > -Is->HalfLong - 170. && FMath::Abs(P.Y) < Is->HalfWide + 40.) return 1;
	if (Joints.Contains(TEXT("hind_L")) && P.X < -35. && P.X > -Is->HalfLong + 30. && FMath::Abs(P.Y) < Is->HalfWide + 120.) return P.Y < 0. ? 2 : 3;
	return 0;
}
FString AJadeCar::Offers(const FVector& From) const
{
	const int32 What = At(From);
	return What == 1 ? (bBack ? TEXT("Close the back doors") : TEXT("Open the back doors")) : What ? (bHind[What - 2] ? TEXT("Close the rear door") : TEXT("Open the rear door")) : TEXT("");
}
void AJadeCar::Use(const FVector& From)
{
	const int32 What = At(From);
	if (What == 1) bBack = !bBack; else if (What) bHind[What - 2] = !bHind[What - 2];
	if (UJadeLink* Link = What ? GetWorld()->GetSubsystem<UJadeLink>() : nullptr) Link->Tell(TEXT("car"), Tale());
}
float AJadeCar::MilesPerHour() const { return FMath::Abs(FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), GetActorForwardVector())) * .0223694f; }
/** The paint shop stands where it does in the browser game: 15 m to the side, 34.2 m along. */
bool AJadeCar::InShop() const { const FVector P = GetActorLocation(); return FMath::Abs(P.X + 1500.f) < 560.f && FMath::Abs(P.Y - 3420.f) < 640.f; }

void AJadeCar::TakeSeat(AJadeCharacter* Who, bool bAsMate)
{
	FTimerHandle Shut;
	if (!Who->bGuest) { LookYaw = 0.f; LookPitch = -8.f; Away = 1.f; Eye = FVector::ZeroVector; }
	if (bAsMate)
	{
		Mate = Who;
		MateWant = 1.f;
		GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { MateWant = 0.f; }), .5f, false);
		return;
	}
	Driver = Who;
	Hull->SetEnableGravity(!Led());                           // the other player's computer moves it
	DoorWant = Extra ? 0.f : 1.f;
	bBack = bHind[0] = bHind[1] = false;
	GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { DoorWant = 0.f; }), .5f, false);
	if (Engine->Sound && !Engine->IsPlaying()) Engine->Play();
}

void AJadeCar::MoveOver(AJadeCharacter* Who)
{
	if (Driver != Who) return;
	Driver = nullptr; Mate = Who;
	Gas = Brake = 0.f;
	bFlying = false;
}

void AJadeCar::Leave(AJadeCharacter* Who)
{
	if (Who == Mate)
	{
		Mate = nullptr;
		MateWant = 1.f;
		FTimerHandle Shut;
		GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { MateWant = 0.f; }), 1.1f, false);
		return;
	}
	const bool bWasLed = Led();
	Driver = nullptr;
	bFlying = false; WantRise = WantAhead = 0.f;
	Going.Stop();
	Hull->SetEnableGravity(true);
	if (UJadeLink* Link = bWasLed || Extra ? nullptr : GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("car"), Tale());
	Gas = Brake = 0.f;
	bHand = true;
	DoorWant = 1.f;
	Engine->FadeOut(.6f, 0.f);
	FTimerHandle Shut;
	GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { DoorWant = 0.f; }), 1.1f, false);
}

// ---------------------------------------------------------------- two players
AJadeCar* AJadeCar::Find(const UWorld* World, int32 Number)
{
	for (TActorIterator<AJadeCar> It(World); It; ++It) if (It->Number() == Number) return *It;
	return nullptr;
}
int32 AJadeCar::Number() const { return Extra * 16 + KindNo; }

TArray<float> AJadeCar::Tale() const
{
	const FVector P = GetActorLocation();
	const FQuat Q = GetActorQuat();
	ToldAt = P;
	const auto F = [](double V) { return static_cast<float>(V); };
	return { F(Number()), F(P.X), F(P.Y), F(P.Z), F(Q.X), F(Q.Y), F(Q.Z), F(Q.W), bLampsOn ? 1.f : 0.f, bTop ? 1.f : 0.f, F(Colour), bBack ? 1.f : 0.f, bHind[0] ? 1.f : 0.f, bHind[1] ? 1.f : 0.f };
}

void AJadeCar::Hear(const TArray<float>& N)
{
	const FVector P(N[1], N[2], N[3]);
	const FQuat Q = FQuat(N[4], N[5], N[6], N[7]).GetNormalized();
	if (P.GetAbsMax() > 1e6) return;
	if (!Driver && (FVector::DistSquared(P, GetActorLocation()) > 25. || Q.AngularDistance(GetActorQuat()) > .02))
	{
		SetActorLocationAndRotation(P, Q, false, nullptr, ETeleportType::TeleportPhysics);
		Hull->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Hull->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	}
	if (!Driver || Led()) { Light(N[8] > .5f); bTop = N[9] > .5f; if (const int32 C = FMath::Clamp(FMath::RoundToInt(N[10]), 0, 20); C != Colour) Recolour(C); }
	bBack = N[11] > .5f; bHind[0] = N[12] > .5f; bHind[1] = N[13] > .5f;
	ToldAt = GetActorLocation();
}
bool AJadeCar::Moved() const { return !Extra && !Driver && GetVelocity().Size() < 25. && FVector::DistSquared(ToldAt, GetActorLocation()) > 150.; }

void AJadeCar::Shown(FJadeState& S, bool bAsMate) const
{
	S.Car = static_cast<int8>(Number());
	S.CarFlags = (bLampsOn ? FJadeState::Lamps : 0) | (bTop ? FJadeState::Top : 0) | (bAsMate ? FJadeState::Mate : 0) | (bHand ? FJadeState::Hand : 0);
	S.Colour = static_cast<uint8>(Colour);
	S.Gas = static_cast<int8>(FMath::RoundToInt(FMath::Clamp(Gas, -1.f, 1.f) * 127.f));
	S.Steer = static_cast<int8>(FMath::RoundToInt(FMath::Clamp(Steer, -1.f, 1.f) * 127.f));
	S.CarAt = FVector3f(GetActorLocation());
	S.CarSpeed = FVector3f(Hull->GetPhysicsLinearVelocity());
	S.CarTurn = FQuat4f(GetActorQuat());
}

/** The body is led after the other player's: with speeds, not by putting it there, so that it still pushes what is in its way. */
void AJadeCar::Follow(const FJadeState& S, float Age, float Dt)
{
	const FVector Goal = FVector(S.CarAt) + FVector(S.CarSpeed) * FMath::Min(Age, .25f), Off = Goal - GetActorLocation();
	const FQuat Turn = FQuat(S.CarTurn).GetNormalized();
	if (Off.SizeSquared() > FMath::Square(500.)) SetActorLocationAndRotation(Goal, Turn, false, nullptr, ETeleportType::TeleportPhysics);
	Hull->SetPhysicsLinearVelocity(FVector(S.CarSpeed) + (Off.SizeSquared() > FMath::Square(500.) ? FVector::ZeroVector : Off * 7.));
	FQuat Rest1 = Turn * GetActorQuat().Inverse();
	Rest1.EnforceShortestArcWith(FQuat::Identity);
	Hull->SetPhysicsAngularVelocityInRadians(Rest1.ToRotationVector() * 9.);
	Gas = FMath::FInterpTo(Gas, S.Gas / 127.f, Dt, 12.f);
	Steer = FMath::FInterpTo(Steer, S.Steer / 127.f, Dt, 14.f);
	bHand = (S.CarFlags & FJadeState::Hand) != 0;
	bTop = (S.CarFlags & FJadeState::Top) != 0;
	if (((S.CarFlags & FJadeState::Lamps) != 0) != bLampsOn) Light(!bLampsOn);
	if (S.Colour != Colour && S.Colour < 20) Recolour(S.Colour);
}

void AJadeCar::Light(bool bOn) { bLampsOn = bOn; for (USpotLightComponent* Lamp : Lamps) Lamp->SetVisibility(bOn); }

void AJadeCar::Recolour(int32 Which)
{
	constexpr int32 Count = static_cast<int32>(UE_ARRAY_COUNT(Colours)) + 1;
	Colour = (Which + Count) % Count;
	for (UMaterialInstanceDynamic* M : Paints) if (M) M->SetVectorParameterValue(TEXT("Color"), Colour ? Colours[Colour - 1] : Is->Paint);
}

/** What both people in the car can do: look around, and get out. */
void AJadeCar::Look(const APlayerController& PC, float Along, float Dt)
{
	if (PC.WasInputKeyJustPressed(EKeys::V)) bInside = !bInside;
	float MX = 0.f, MY = 0.f;
	PC.GetInputMouseDelta(MX, MY);
	if (FMath::Abs(MX) + FMath::Abs(MY) > .01f) { LookYaw = FMath::Clamp(LookYaw + MX * 1.6f, -170.f, 170.f); LookPitch = FMath::Clamp(LookPitch + MY * 1.6f, -50.f, 25.f); LookIdle = 0.f; } else LookIdle += Dt;
	if (LookIdle > 1.6f && FMath::Abs(Along) > 300.f) { LookYaw = FMath::FInterpTo(LookYaw, 0.f, Dt, 2.2f); LookPitch = FMath::FInterpTo(LookPitch, -8.f, Dt, 2.2f); }
}

void AJadeCar::Hands(float Dt)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	float WantGas = 0.f, WantBrake = 0.f, WantSteer = 0.f;
	const float Along = FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), GetActorForwardVector());
	const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	const bool bBusy = Screen && Screen->Menu();
	Away = FMath::Max(0.f, Away - Dt);
	if (PC && !bBusy && Own())
	{
		Look(*PC, Along, Dt);
		if ((PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) && FMath::Abs(Along) < 250.f && Away <= 0.f && !Flying() && !Extra) { Own()->GetOut(); return; }
	}
	if (Led()) return;                                         // Follow() has set gas and wheel
	const AJadeRace* Race = Extra ? AJadeRace::Of(GetWorld()) : nullptr;
	const bool bStill = Race && Race->Held();                  // on the grid, until the lights go out
	if (Run == ERun::Thinks)
	{
		const float Go = bStill ? 0.f : WantGo;
		Gas = FMath::FInterpTo(Gas, Go > 0.f ? Go : Along < 60.f ? .55f * Go : 0.f, Dt, 7.f);
		Brake = FMath::FInterpTo(Brake, bStill ? 1.f : Go < 0.f && Along >= 60.f ? -Go : 0.f, Dt, 10.f);
		Steer = FMath::FInterpConstantTo(Steer, bStill ? 0.f : WantTurn, Dt, 2.9f * FMath::Max(1.f, Is->Quick));
		bHand = bStill;
		return;
	}
	if (Sort() == ESort::Pod) { Drive(Dt); return; }
	if (PC && Driver && !bBusy)
	{
		const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		const float Go = FMath::Max(PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)), Stop = FMath::Max(PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
		WantSteer = FMath::Clamp((PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + (FMath::Abs(Stick) > .12f ? Stick : 0.f), -1.f, 1.f);
		// S brakes first and goes backwards once the car stands
		WantAhead = Go - Stop;
		WantRise = (PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::C) || PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder) ? 1.f : 0.f);
		if (Go > 0.f) { if (Along < -60.f) WantBrake = Go; else WantGas = Go; }
		if (Stop > 0.f) { if (Along > 60.f) WantBrake = Stop; else WantGas = -.55f * Stop; }
		bHand = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		if (PC->WasInputKeyJustPressed(EKeys::L)) Light(!bLampsOn);
		if (Extra) { if (PC->WasInputKeyJustPressed(EKeys::R)) if (AJadeRace* Mine = AJadeRace::Of(GetWorld())) Mine->Rescue(); }
		else if (PC->WasInputKeyJustPressed(EKeys::R) && !bFlying) { const FRotator Flat(0.f, GetActorRotation().Yaw, 0.f); SetActorLocationAndRotation(GetActorLocation() + FVector(0.f, 0.f, 80.f), Flat, false, nullptr, ETeleportType::TeleportPhysics); Hull->SetPhysicsLinearVelocity(FVector::ZeroVector); Hull->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector); }
		if (PC->WasInputKeyJustPressed(EKeys::T)) bTop = !bTop;
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::E)) Recolour(Colour + 1);
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::Q)) Recolour(Colour - 1);
	}
	else WantAhead = WantRise = 0.f;
	if (bStill) { WantGas = 0.f; WantBrake = 1.f; bHand = true; }
	if (Sort() == ESort::Copter)                              // nothing rolls: the stick turns it, and on the ground it stands still
	{
		Gas = FMath::FInterpTo(Gas, WantAhead, Dt, 6.f);
		Steer = FMath::FInterpConstantTo(Steer, WantSteer, Dt, 3.2f);
		Brake = bFlying ? 0.f : 1.f; bHand = !bFlying;
		return;
	}
	Gas = FMath::FInterpTo(Gas, WantGas, Dt, 7.f);
	Brake = FMath::FInterpTo(Brake, WantBrake, Dt, 10.f);
	if (Sort() == ESort::Bike) { Tip(WantSteer, Dt); return; }
	const float Calm = 1.f / (1.f + FMath::Square(FMath::Abs(Along) / 2100.f));   // the faster, the smaller the turn of the wheels
	Steer = FMath::FInterpConstantTo(Steer, WantSteer * FMath::Lerp(.16f, 1.f, Calm), Dt, (WantSteer == 0.f ? 3.6f : 2.6f) * Is->Quick);
}

/** A bike turns because it leans. At walking pace the handlebars do the turning, faster than that the lean does. */
void AJadeCar::Tip(float Want, float Dt)
{
	Dt = FMath::Min(Dt, 1.f / 25.f);
	const float Base = Is->HalfBase * .02f, Ahead = FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), GetActorForwardVector()) / 100.f, V = FMath::Abs(Ahead);
	Bars = FMath::FInterpTo(Bars, Want, Dt, 1.f + 5.f * Is->Quick);                                              // the hands are quick, but not at once
	const float Soft1 = FMath::Lerp(1.f, FMath::Abs(Bars), .35f * FMath::Clamp((V - 5.f) / 12.f, 0.f, 1.f)), Most = FMath::Min(Is->Lock, FMath::Atan(Base * Is->Grip * 1.3f * 9.81f * .92f / FMath::Max(1.f, V * V)));
	const float To = Bars * Soft1 * Most, K = Ahead > 0.f ? Between(2.f, 6.f, V) : 0.f, Over = LeanMost(V);
	const float Goal = FMath::Clamp(FMath::Atan(V * V * FMath::Tan(To) / Base / 9.81f), -Over, Over), Q = 11.f * FMath::Lerp(1.f, .76f, FMath::Clamp((V - 9.f) / 20.f, 0.f, 1.f));
	LeanRate = FMath::Clamp(LeanRate + ((Goal - Lean) * Q * Q - 2.f * Q * LeanRate) * Dt, -3.6f, 3.6f);
	Lean += LeanRate * Dt;
	const float Turn = FMath::Lerp(Ahead * FMath::Tan(To) / Base, 9.81f * FMath::Tan(Lean) / FMath::Max(V, 2.f), K);   // radians a second
	Steer = FMath::Clamp((FMath::Lerp(To, FMath::Atan(Turn * Base / FMath::Max(V, 2.f)), K) - .020f * LeanRate * K) / Is->Lock, -1.f, 1.f);
}

/** The car that drives itself: you say where to, it does the rest. */
void AJadeCar::Drive(float Dt)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	const FVector Forward = GetActorForwardVector(), Here = GetActorLocation();
	const FVector2D At(Here), Looks = FVector2D(Forward).GetSafeNormal();
	const float Along = FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), Forward);
	if (PC && Driver && !(Screen && Screen->Menu()))
	{
		const int32 N = FJadeRoads::Get().Places.Num();
		const auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& Key : Keys) if (PC->WasInputKeyJustPressed(Key)) return true; return false; };
		if (Going.Moving()) { if (Hit({ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) Going.Stop(); }
		else if (N > 0)
		{
			Pick = (Pick + (Hit({ EKeys::S, EKeys::Down, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down }) ? 1 : 0) - (Hit({ EKeys::W, EKeys::Up, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up }) ? 1 : 0) + N) % N;
			if (Hit({ EKeys::Enter, EKeys::E, EKeys::Gamepad_FaceButton_Bottom })) Going.Go(Pick, At, Looks);
		}
		if (PC->WasInputKeyJustPressed(EKeys::L)) Light(!bLampsOn);
	}
	// what stands or walks in the way, seen a little around the bend
	float Room = 1e5f;
	if (Going.Moving())
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSees), false, this);
		if (Driver) Query.AddIgnoredActor(Driver);
		if (Mate) Query.AddIgnoredActor(Mate);
		FCollisionObjectQueryParams What;
		What.AddObjectTypesToQuery(ECC_Pawn); What.AddObjectTypesToQuery(ECC_PhysicsBody);
		const FVector Front = Here + Forward * (Is->HalfLong - 40.f), Way1 = Forward.RotateAngleAxis(FMath::RadiansToDegrees(Steer * Is->Lock) * .5f, FVector::UpVector);
		const float Far = Along * Along / 480.f + 900.f;
		FHitResult Seen;
		if (GetWorld()->SweepSingleByObjectType(Seen, Front, Front + Way1 * Far, FQuat::Identity, What, FCollisionShape::MakeSphere(85.f), Query)) Room = Seen.Distance;
	}
	const FJadeWay::FOrder Do = Going.Think(Dt, At, Looks, Along, Room, Is->HalfBase * 2.f, Is->Lock * 1.03f);
	Gas = FMath::FInterpTo(Gas, Do.Gas, Dt, 7.f);
	Brake = FMath::FInterpTo(Brake, Do.Brake, Dt, 10.f);
	Steer = FMath::FInterpConstantTo(Steer, Do.Steer, Dt, 2.4f);
	bHand = Do.bHand;
}

/** The helicopter: it holds its height and slows to a hover by itself when nothing is pressed. */
void AJadeCar::Fly(float Dt)
{
	if (!Hull->IsSimulatingPhysics() || Dt <= 0.f) return;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeFly), true, this);
	if (Driver) Query.AddIgnoredActor(Driver);
	if (Mate) Query.AddIgnoredActor(Mate);
	const FVector P = GetActorLocation();
	const auto Ground = [&](const FVector& At, double Up) { FHitResult Hit; return GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0., 0., Up), FVector(At.X, At.Y, -8000.), ECC_WorldDynamic, Query) ? Hit.ImpactPoint.Z : -8000.; };
	const double Under = Ground(P, 0.), Floor = FMath::Max(Under, JadeBorder::Water + 90.);
	Above = static_cast<float>(P.Z - Lift - Under);
	Rotor = FMath::Clamp(Rotor + (Driver ? Dt / 1.7f : -Dt / 6.f), 0.f, 1.f);
	Revs = Rotor * FMath::Clamp((880.f + 50.f * FMath::Abs(Gas) + 30.f * FMath::Max(0.f, WantRise)) / Is->Redline, 0.f, 1.f);
	if (Led()) return;
	if (!bFlying && Driver && Rotor >= .8f && WantRise > .1f) { bFlying = true; Hull->SetEnableGravity(false); Rise = 0.f; }
	if (!bFlying) return;

	const FVector V = Hull->GetPhysicsLinearVelocity();
	const float Yaw = GetActorRotation().Yaw;
	const FVector Ahead = FRotator(0.f, Yaw, 0.f).Vector(), Side(-Ahead.Y, Ahead.X, 0.);
	float F = static_cast<float>(FVector::DotProduct(V, Ahead)), L = static_cast<float>(FVector::DotProduct(V, Side));
	const float Was = F, Fast = FMath::Sqrt(F * F + L * L), High = static_cast<float>(P.Z - Lift - Floor), Low = FMath::Clamp(Above / 200.f, 0.f, 1.f);
	const float Pull = WantAhead > 0.f ? (F < 0.f ? 1200.f : 1100.f * (1.f - FMath::Square(F / 6200.f))) * WantAhead : WantAhead < 0.f ? (F > 50.f ? 1200.f : 600.f * FMath::Clamp((F + 1300.f) / 400.f, 0.f, 1.f)) * WantAhead : -FMath::Clamp(F * .5f, -600.f, 600.f);
	F += Pull * FMath::Lerp(.25f, 1.f, Low) * Dt;
	L *= FMath::Exp(-Dt * 3.2f);
	const float Turn = Steer * 1.2f * FMath::Lerp(1.f, .58f, FMath::Clamp(Fast / 5500.f, 0.f, 1.f)) * FMath::Lerp(.35f, 1.f, Low);
	{
		const FVector Next = P + V * (Dt + .2f);                 // not out of the country
		if (Next.X < JadeBorder::X0 || Next.X > JadeBorder::X1 || Next.Y < JadeBorder::Y0 || Next.Y > JadeBorder::Y1) { F *= -.2f; L *= -.2f; }
	}

	// up and down: the keys, a hillside ahead, the ceiling, and the ground when it wants to land
	float Want = WantRise > 0.f ? 1300.f * WantRise : WantRise < 0.f ? FMath::Max(950.f * WantRise, -(65.f + FMath::Max(0.f, High) * .8f)) : 0.f, Need = 0.f;
	double Crest = Floor;
	for (const float T : { .4f, .8f, 1.3f, 2.f, 2.8f, 3.6f })
	{
		const double Top1 = FMath::Max(Ground(P + FVector(V.X, V.Y, 0.) * T, 6000.), static_cast<double>(JadeBorder::Water));
		Crest = FMath::Max(Crest, Top1);
		if (Fast > 700.f) Need = FMath::Max(Need, static_cast<float>(Top1 + 500. + Lift - P.Z) / T);
	}
	if (Need > 0.f) Want = FMath::Max(Want, FMath::Min(Need * 1.3f, 2400.f));
	const float Ceiling = static_cast<float>(Crest + 28000. - P.Z);
	if (Ceiling < 600.f) Want = FMath::Min(Want, Ceiling * 1.2f);
	bool bLand = false;
	if (Want < 0.f && High < 320.f)
	{
		double Lowest = 1e9, Highest = -1e9;
		for (const FWheel& W : Wheels) { const double Z = Ground(GetActorTransform().TransformPosition(W.At), 60.); Lowest = FMath::Min(Lowest, Z); Highest = FMath::Max(Highest, Z); }
		bLand = Fast < 600.f && Lowest > JadeBorder::Water + 10. && Highest - Lowest < 70.;
		if (!bLand) Want = FMath::Max(Want, (180.f - High) * 1.6f);
	}
	else if (WantRise <= 0.f && High < 110.f) Want = FMath::Max(Want, (110.f - High) * 2.f);
	if (FMath::Abs(V.Z - Rise) > 300.) Rise = static_cast<float>(V.Z);                                               // something is in its way
	Rise += (Want - Rise) * (1.f - FMath::Exp(-Dt * (WantRise < 0.f && High < 700.f ? 13.f : 2.8f)));
	if (bLand && High < 6.f)
	{
		bFlying = false; Nose = Bank = Rise = 0.f;
		Hull->SetEnableGravity(true);
		Hull->SetPhysicsLinearVelocity(V * .3);
		return;
	}
	// the nose goes down to pull away and comes up to brake; it leans into its turns
	const float Pulled = FMath::Clamp((F - Was) / Dt / 100.f, -12.f, 12.f), Free = Between(20.f, 240.f, Above);
	Nose = FMath::FInterpTo(Nose, FMath::Clamp(.026f * Pulled + .00003f * F, -.34f, .36f) * Free, Dt, 2.6f);
	Bank = FMath::FInterpTo(Bank, (.62f * Steer * FMath::Clamp(Fast / 2400.f, .10f, 1.f) + FMath::Clamp(L * .00012f, -.12f, .12f)) * Free, Dt, 2.6f);
	FQuat Rest1 = FRotator(FMath::RadiansToDegrees(-Nose), Yaw, FMath::RadiansToDegrees(Bank)).Quaternion() * GetActorQuat().Inverse();
	Rest1.EnforceShortestArcWith(FQuat::Identity);
	Hull->SetPhysicsAngularVelocityInRadians(Rest1.ToRotationVector() * 6. + FVector(0., 0., Turn));
	Hull->SetPhysicsLinearVelocity(Ahead * F + Side * L + FVector(0., 0., Rise));
}

void AJadeCar::Ride(float Dt)
{
	if (!Hull->IsSimulatingPhysics() || Dt <= 0.f) return;
	const FTransform T = GetActorTransform();
	const FVector Forward = T.GetUnitAxis(EAxis::X), Right = T.GetUnitAxis(EAxis::Y), Up = T.GetUnitAxis(EAxis::Z), Speed = Hull->GetPhysicsLinearVelocity();
	const float Mass = Is->Mass, Radius = Is->Radius, Grip = Is->Grip * 1.217f, Lock = FMath::RadiansToDegrees(Is->Lock) * 1.03f, Stopping = 113.f / Is->StopFeet;
	const int32 Driven = Is->Drive == 2 ? 4 : 2;
	const float Along = FVector::DotProduct(Speed, Forward), Mph = FMath::Abs(Along) * .0223694f, Weight = Mass * 980.f / 4.f;
	const float Stiff = Mass / 4.f * FMath::Square(2.f * PI * 1.75f) * FMath::Clamp(Is->Firm, .5f, 1.4f), Damp = 2.f * .52f * FMath::Sqrt(Stiff * Mass / 4.f), G = Weight / Stiff;   // each wheel carries a quarter
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWheel), true, this);
	if (Driver) Query.AddIgnoredActor(Driver);
	if (Mate) Query.AddIgnoredActor(Mate);
	const bool bLed = Led();

	int32 Grounded = 0;
	FVector Flat = FVector::ZeroVector;
	for (FWheel& W : Wheels)
	{
		const FVector Head = T.TransformPosition(W.At + FVector(0.f, 0.f, Rest)), End = Head - Up * (Rest + Travel + Radius);
		FHitResult Hit;
		W.bOnGround = GetWorld()->LineTraceSingleByChannel(Hit, Head, End, ECC_WorldDynamic, Query);
		const float Dip = W.bOnGround ? Mired(W, Hit.ImpactPoint) : 0.f, Free = Rest + Travel, Long = W.bOnGround ? FMath::Clamp(Hit.Distance + Dip - Radius, 0.f, Free) : Free;
		const float Was = W.Drop;
		W.Drop = Rest - Long;                                    // how far the wheel sits above its middle place
		if (!W.bOnGround) { W.Press = 0.f; W.Spin += Along / Radius * Dt; continue; }
		++Grounded;
		Flat += Hit.ImpactNormal;
		const float In = G + W.Drop, Rate = FMath::Clamp((W.Drop - Was) / Dt, -260.f, 260.f);
		W.Press = FMath::Clamp(Stiff * In + Damp * Rate, 0.f, Weight * 3.4f);
		if (bLed) { W.Spin += (bHand && !W.bFront ? 0.f : Along / Radius) * Dt; continue; }
		Hull->AddForceAtLocation(Hit.ImpactNormal * W.Press, Head);

		const float Angle = W.bFront ? Steer * Lock : 0.f;
		const FVector Ahead = FVector::VectorPlaneProject(Forward.RotateAngleAxis(Angle, Up), Hit.ImpactNormal).GetSafeNormal(), Side = FVector::CrossProduct(Hit.ImpactNormal, Ahead);
		const FVector Point = Hull->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
		const float Slide = FVector::DotProduct(Point, Side), Roll = FVector::DotProduct(Point, Ahead), Share = Mass / 4.f, Most = W.Press * Grip * (bHand && !W.bFront ? .42f : 1.f) * (1.f - (Sort() == ESort::Car ? .56f : .40f) * W.Mud);

		float Sideways = -Slide * Share / FMath::Max(Dt, 1.f / 120.f) * .34f, Push = 0.f;
		if (Is->Drive == 2 || W.bFront == (Is->Drive == 1))      // the wheels that the engine is on
		{
			const float Watts = Is->Power * FMath::Abs(Gas) / Driven, Metres = FMath::Max(FMath::Abs(Along) / 100.f, 7.5f);
			Push = FMath::Clamp(FMath::Sign(Gas) * Watts / Metres * 100.f * (Gas < 0.f && Along < -900.f ? 0.f : 1.f) * FMath::Clamp((Is->Top - FMath::Abs(Along)) / 400.f, 0.f, 1.f), -.84f * Most, .84f * Most);   // a little is kept for holding the lane
		}
		float Hold = Brake * Weight * Stopping * (W.bFront ? 1.30f : .75f) + (bHand && !W.bFront ? Weight * .9f : 0.f) + (FMath::Abs(Gas) < .05f ? Weight * .035f : 0.f) + Weight * .11f * W.Mud;
		Hold = FMath::Min(Hold, FMath::Abs(Roll) * Share / FMath::Max(Dt, 1.f / 120.f));
		Push -= FMath::Sign(Roll) * Hold;
		FVector2D F(Push, Sideways);
		if (F.Size() > Most) F *= Most / F.Size();               // a tyre can only do so much at once
		// a bike is held by whoever rides it, so its tyres do not tip it over
		Hull->AddForceAtLocation(Ahead * F.X + Side * F.Y, Sort() == ESort::Bike ? Hit.ImpactPoint + Up * 21.f : Hit.ImpactPoint + Up * 14.f);
		W.Spin += (bHand && !W.bFront ? 0.f : Roll / Radius) * Dt;
	}
	if (!bLed) Hull->AddForce(-Speed * Speed.Size() * .0042f * Mass / 1000.f);                                   // air
	if (Grounded > 1 && !bLed) Hull->AddForce(-Up * FMath::Min(Along * Along * .00055f, 900.f) * Mass / 4.f);  // pressed down by it

	if (!bLed && (Sort() == ESort::Bike || Sort() == ESort::Quad))                            // back upright, on the ground and in the air
	{
		const FVector N = Grounded ? Flat.GetSafeNormal() : FVector::UpVector, Off = FVector::CrossProduct(Up, N), Spin = Hull->GetPhysicsAngularVelocityInRadians();
		const float K = Sort() == ESort::Bike ? 90.f : 26.f, D = Sort() == ESort::Bike ? 14.f : 5.f;
		Hull->AddTorqueInRadians(Forward * (FVector::DotProduct(Off, Forward) * K - FVector::DotProduct(Spin, Forward) * D), NAME_None, true);
		if (!Grounded) Hull->AddTorqueInRadians(Right * (FVector::DotProduct(Off, Right) * 10.f - FVector::DotProduct(Spin, Right) * 4.f), NAME_None, true);
	}

	// not into deep water and not out of the country
	if (!bLed && Speed.SizeSquared2D() > 400.)
	{
		const FVector Here = T.GetLocation();
		const double Now = JadeBorder::Beyond(*GetWorld(), Here, Query, 55.);
		bool bShut = Now > 0.;
		for (const float End : { Is->HalfLong - 20.f, 20.f - Is->HalfLong }) if (End * Along > 0.f) if (const double To = JadeBorder::Beyond(*GetWorld(), Here + Forward * End, Query, 55.); To > 0. && To >= Now) bShut = true;
		if (!bShut) Dry = Here;
		else if (!Dry.IsZero() && FVector::DistSquared(Dry, Here) < 250000.) { Hull->SetPhysicsLinearVelocity(FVector((Dry - Here) * 2. - Speed * .25) * FVector(1., 1., 0.) + FVector(0., 0., FMath::Min(Speed.Z, 0.))); }
		else if (!Dry.IsZero()) { SetActorLocation(Dry + FVector(0., 0., 40.), false, nullptr, ETeleportType::TeleportPhysics); Hull->SetPhysicsLinearVelocity(FVector::ZeroVector); }
	}

	if (Sort() == ESort::Copter) return;
	int32 Want = 1;
	while (Want < Is->GearCount && Mph > Is->Gears[Want - 1] * .97f) ++Want;
	if (Want < GearNow && Mph > Is->Gears[Want - 1] * .80f) Want = GearNow;
	GearNow = Want;
	Revs = FMath::FInterpTo(Revs, Driver ? FMath::Clamp(FMath::Max(Is->Idle / Is->Redline + .16f * FMath::Abs(Gas), Mph / Is->Gears[GearNow - 1]), 0.f, 1.f) : 0.f, Dt, 7.f);
}

/** How a bike and a four-wheeler are drawn: the bars with the fork and the front wheel turn about their column, the bike leans about the line where its tyres touch the ground. */
void AJadeCar::Saddle(float Dt)
{
	const bool bBike = Sort() == ESort::Bike;
	const float T = FMath::DegreesToRadians(Is->Tilt);
	const FQuat Bar = Around(FVector(0.f, -FMath::Cos(T), FMath::Sin(T)), Steer * Is->Lock);
	if (UStaticMeshComponent* Rim = Joint(TEXT("steering"))) Rim->SetRelativeRotation(Bar);
	if (!bBike) return;
	if (UStaticMeshComponent* Front = Joint(TEXT("wheel_FL")))
	{
		const FVector Home(0.f, Is->HalfBase, Is->Radius + Wheels[0].Bob), Hub = Is->Wheel;
		Front->SetRelativeLocationAndRotation(Hub + Bar.RotateVector(Home - Hub), Bar * Around(FVector::XAxisVector, -FMath::Fmod(Wheels[0].Spin, 2.f * PI)));
	}
	if (Led())                                                 // the other player's bike leans as fast as it turns
	{
		const FVector V = Hull->GetPhysicsLinearVelocity();
		Lean = FMath::FInterpTo(Lean, FMath::Clamp(FMath::Atan(static_cast<float>(FVector::DotProduct(V, GetActorForwardVector()) / 100. * Hull->GetPhysicsAngularVelocityInRadians().Z) / 9.81f), -.87f, .87f), Dt, 8.f);
	}
	else if (!Driver) { Lean = FMath::FInterpTo(Lean, 0.f, Dt, 6.f); LeanRate = Bars = 0.f; Steer = FMath::FInterpTo(Steer, 0.f, Dt, 5.f); }
	// standing, it rests on its stand or on the rider's left foot
	const float Rest1 = Soft(1.f - static_cast<float>(GetVelocity().Size2D()) / 180.f);
	Rig->SetRelativeRotation(Around(FVector::XAxisVector, .11f * Rest1 - Lean) * FRotator(0.f, -90.f, 0.f).Quaternion());
	Prop = FMath::FInterpTo(Prop, Driver ? 0.f : Rest1, Dt, 7.f);
	if (UStaticMeshComponent* Leg = Joint(TEXT("stand"))) Leg->SetRelativeRotation(FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector(.055, -.250, -.050).GetSafeNormal(), FVector(.128, .055, -.262).GetSafeNormal()), Prop));
}

void AJadeCar::Tick(float Dt)
{
	Super::Tick(Dt);
	Hands(Dt);
	const float Step = FMath::Min(Dt, 1.f / 25.f);
	if (Sort() == ESort::Copter) Fly(Step);
	if (!bFlying) { Ride(Step); Muddy(Step); }
	if (Engine->IsPlaying())
	{
		// the loops were made at 3,000 revolutions, the helicopter's blades at 880
		const float Turns = Revs * Is->Redline, G = FMath::Abs(Gas);
		const float Loud = Sort() == ESort::Copter ? FMath::Pow(FMath::Clamp((Turns - 60.f) / 620.f, 0.f, 1.f), 1.5f) * (.62f + .16f * G + .10f * FMath::Abs(WantRise)) : Sort() == ESort::Pod ? FMath::Clamp(MilesPerHour() / 36.f, 0.f, 1.f) * (.10f + .30f * G) : .35f + .55f * G;
		Engine->SetPitchMultiplier(FMath::Max(.05f, Turns / (Sort() == ESort::Copter ? 880.f : 3000.f)));
		Engine->SetVolumeMultiplier(Loud * (Own() ? 1.f : UJadeLink::Loud(GetWorld(), GetActorLocation(), 9000.f))); }

	// what is seen
	for (int32 I = 0; I < 4; ++I)
	{
		FWheel& W = Wheels[I];
		UStaticMeshComponent* C = Joint(Names[I]);
		if (!C) continue;
		W.Bob = FMath::FInterpTo(W.Bob, W.Drop, Dt, 28.f);
		const FQuat Aside = Around(FVector::ZAxisVector, W.bFront ? Steer * Is->Lock * 1.03f : 0.f);
		C->SetRelativeLocation(FVector(C->GetRelativeLocation().X, C->GetRelativeLocation().Y, Is->Radius + W.Bob));
		C->SetRelativeRotation(Aside * Around(FVector::XAxisVector, -FMath::Fmod(W.Spin, 2.f * PI)));
		if (UStaticMeshComponent* Clamp = I < 2 ? Joint(I ? TEXT("caliper_FR") : TEXT("caliper_FL")) : nullptr) { Clamp->SetRelativeLocation(C->GetRelativeLocation()); Clamp->SetRelativeRotation(Aside); }
	}
	if (Sort() == ESort::Bike || Sort() == ESort::Quad) Saddle(Dt);
	else if (Sort() == ESort::Copter)
	{
		// the stick and the lever move with what is wanted, the blades turn
		if (UStaticMeshComponent* Stick = Joint(TEXT("steering"))) Stick->SetRelativeRotation(Around(FVector::XAxisVector, -.17f * Gas) * Around(FVector::YAxisVector, -.15f * Steer));
		Held = FMath::FInterpTo(Held, WantRise, Dt, 5.f);
		if (UStaticMeshComponent* Lever = Joint(TEXT("lever"))) Lever->SetRelativeRotation(Around(FVector::XAxisVector, .10f + .13f * Held));
		Blade = FMath::Fmod(Blade + Rotor * Rotor * 38.f * Dt, 2.f * PI);
		if (UStaticMeshComponent* Blades = Joint(TEXT("rotor"))) Blades->SetRelativeRotation(Around(FVector::ZAxisVector, Blade));
		if (UStaticMeshComponent* Fan = Joint(TEXT("fan"))) Fan->SetRelativeRotation(Around(FVector::XAxisVector, FMath::Fmod(Blade * 5.f, 2.f * PI)));
	}
	else if (UStaticMeshComponent* Rim = Joint(TEXT("steering")))
	{
		const FQuat Column = Around(FVector::XAxisVector, FMath::DegreesToRadians(-Is->Tilt));
		Rim->SetRelativeRotation(Column * Around(FVector::YAxisVector, -Steer * .5f * 1.75f) * Column.Inverse());
	}
	for (const FCarPart& P : Is->Parts)
	{
		const bool bRevs = !FCString::Strcmp(P.Name, TEXT("needle_rpm")), bSpeed = !FCString::Strcmp(P.Name, TEXT("needle_speed")), bPop = !FCString::Strcmp(P.Name, TEXT("popup"));
		if (bPop) { Risen = FMath::FInterpConstantTo(Risen, bLampsOn ? 1.f : 0.f, Dt, 1.6f); Joint(P.Name)->SetRelativeRotation(Around(FVector::XAxisVector, P.Amount * Soft(Risen))); }
		if (bRevs || bSpeed) Joint(P.Name)->SetRelativeRotation(Around(FVector::YAxisVector, -FMath::Lerp(P.From, P.To, FMath::Clamp(bRevs ? Revs * Is->Redline / Is->DialRevs : MilesPerHour() / Is->DialMph, 0.f, 1.f))));
	}
	DoorOpen = FMath::FInterpConstantTo(DoorOpen, DoorWant, Dt, DoorWant > DoorOpen ? 3.6f : 2.2f);
	if (UStaticMeshComponent* Door = Joint(TEXT("door_L"))) Door->SetRelativeRotation(!Is->Fly.IsZero() ? Around(Is->Fly.GetSafeNormal(), -Soft(DoorOpen) * Is->Open) : Is->bGull ? Around(FVector::YAxisVector, -Soft(DoorOpen) * Is->Open) : Around(FVector::ZAxisVector, Soft(DoorOpen) * Is->Open));
	MateOpen = FMath::FInterpConstantTo(MateOpen, MateWant, Dt, MateWant > MateOpen ? 3.6f : 2.2f);
	if (UStaticMeshComponent* Door = Joint(TEXT("door_R"))) Door->SetRelativeRotation(!Is->Fly.IsZero() ? Around(FVector(Is->Fly.X, Is->Fly.Y, -Is->Fly.Z).GetSafeNormal(), -Soft(MateOpen) * Is->Open) : Is->bGull ? Around(FVector::YAxisVector, Soft(MateOpen) * Is->Open) : Around(FVector::ZAxisVector, -Soft(MateOpen) * Is->Open));
	if (UStaticMeshComponent* Left = Joint(TEXT("gate_L")))
	{
		Back = FMath::FInterpConstantTo(Back, bBack ? 1.f : 0.f, Dt, 1.f / 1.35f);
		Left->SetRelativeRotation(Around(FVector::ZAxisVector, 1.80f * Soft(Back * 1.5f - .5f)));    // the right one starts and ends the movement, because the left one lies behind it
		if (UStaticMeshComponent* Right = Joint(TEXT("gate_R"))) Right->SetRelativeRotation(Around(FVector::ZAxisVector, -1.80f * Soft(Back * 1.5f)));
	}
	for (int32 I = 0; I < 2; ++I) if (UStaticMeshComponent* Door = Joint(I ? TEXT("hind_R") : TEXT("hind_L")))
	{
		Hind[I] = FMath::FInterpConstantTo(Hind[I], bHind[I] ? 1.f : 0.f, Dt, 1.f / .95f);
		Door->SetRelativeRotation(Around(FVector::ZAxisVector, (I ? -1.13f : 1.13f) * Soft(Hind[I])));
	}
	if (UStaticMeshComponent* Cover = Joint(TEXT("softtop")))
	{
		Top = FMath::FInterpConstantTo(Top, bTop ? 1.f : 0.f, Dt, 1.f / 4.2f);
		const float K = Soft(Top);
		if (Cover->IsVisible() != Top > .015f) Cover->SetVisibility(Top > .015f, true);
		Cover->SetRelativeScale3D(FVector(1.f, FMath::Lerp(.06f, 1.f, K), FMath::Lerp(.12f, 1.f, FMath::Min(1.f, K * 1.7f))));
	}
}

void AJadeCar::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	if (FJadeOrbit::Apply(*this, Out)) return;
	const FTransform T = GetActorTransform();
	const FRotator Flat(0.f, T.Rotator().Yaw + LookYaw, 0.f);
	const float Fast = FMath::Clamp(MilesPerHour() / 110.f, 0.f, 1.f);
	const bool bAsMate = Mate && Mate == Own();
	if (bInside && (Sort() == ESort::Bike || Sort() == ESort::Quad))
	{
		Out.Location = Rig->GetComponentTransform().TransformPosition(bAsMate ? Is->MateEye : Is->Eye);
		Out.Rotation = (T.GetRotation() * FRotator(LookPitch + 2.f, LookYaw, FMath::RadiansToDegrees(Lean) * .55f).Quaternion()).Rotator();
		Out.FOV = 78.f + 10.f * Fast;
		return;
	}
	if (bInside)
	{
		Out.Location = T.TransformPosition(FVector(Is->Eye.Y, bAsMate ? Is->Eye.X : -Is->Eye.X, Is->Eye.Z - Lift));
		Out.Rotation = (T.GetRotation() * FRotator(LookPitch + 6.f, LookYaw, 0.f).Quaternion()).Rotator();
		Out.FOV = 72.f + 8.f * Fast;
		return;
	}
	const bool bCopter = Sort() == ESort::Copter;
	const FVector Mid = T.GetLocation() + FVector(0.f, 0.f, bCopter ? 150.f : 78.f);
	const FRotator Look(LookPitch, Flat.Yaw, 0.f);
	FVector Want = Mid - Look.Vector() * (bCopter ? 1180.f + 260.f * Fast : 560.f * FMath::Max(Is->HalfLong, 160.f) / 255.f + 90.f * Fast);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeCarCamera), false, this);
	if (Driver) Query.AddIgnoredActor(Driver);
	if (Mate) Query.AddIgnoredActor(Mate);
	if (GetWorld()->SweepSingleByChannel(Hit, Mid, Want, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(16.f), Query)) Want = Hit.Location;
	Eye = Eye.IsNearlyZero() || FVector::DistSquared(Eye, Want) > FMath::Square(1500.f) ? Want : FMath::VInterpTo(Eye, Want, Dt, 13.f);
	Out.Location = Eye;
	Out.Rotation = (Mid + FVector(0.f, 0.f, 12.f) - Eye).Rotation();
	Out.FOV = 70.f + 14.f * Fast;
}

// ---------------------------------------------------------------- in a race
AJadeCar* AJadeCar::Lend(UWorld& World, int32 Number, const FVector& At, float Yaw)
{
	if (Number < 16 || (Number & 15) >= JadeCars::All().Num()) return nullptr;
	AJadeCar* C = World.SpawnActorDeferred<AJadeCar>(StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), At + FVector(0.f, 0.f, Lift + 4.f)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!C) return nullptr;
	C->Kind = JadeCars::All()[Number & 15].Id;
	C->Extra = Number / 16;
	C->FinishSpawning(C->GetActorTransform());
	return C;
}

void AJadeCar::Runs(ERun By)
{
	Run = By; WantGo = WantTurn = 0.f;
	Hull->SetEnableGravity(!Led());
}

void AJadeCar::Put(const FVector& Ground, float Yaw)
{
	SetActorLocationAndRotation(Ground + FVector(0.f, 0.f, Lift + 4.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Hull->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Hull->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	Gas = Steer = WantGo = WantTurn = LookYaw = 0.f;
	Eye = Dry = FVector::ZeroVector;
}

void AJadeCar::Match(const FCarSpec& To, float Much)
{
	Tuned = MakeShared<FCarSpec>(JadeCars::All()[KindNo]);
	FCarSpec& S = *Tuned;
	const auto Blend = [Much](float& Mine, float Theirs) { Mine = FMath::Lerp(Mine, Theirs, Much); };
	const float Light = S.Mass / To.Mass;                       // what counts is how hard it is pushed for its weight
	Blend(S.Power, To.Power * Light); Blend(S.Top, To.Top); Blend(S.Grip, To.Grip); Blend(S.StopFeet, To.StopFeet); Blend(S.Quick, FMath::Max(1.f, To.Quick));
	Is = Tuned.Get();
}

/** The barriers are not bodies: each corner of the car that is over the line is pushed back, and rubs along it. Gives how hard it hit, in cm/s. */
float AJadeCar::Fence(const FJadeCourse& Course, double Near)
{
	if (!Hull->IsSimulatingPhysics() || Led()) return 0.f;
	const FTransform T = GetActorTransform();
	const FVector Mid = Hull->GetCenterOfMass();
	const double M = Hull->GetMass(), Turny = FMath::Max(1., Hull->GetInertiaTensor().Z);
	float Hard = 0.f;
	for (int32 K = 0; K < 4; ++K)
	{
		const FVector P = T.TransformPosition(FVector((K < 2 ? 1.f : -1.f) * (Is->HalfLong - 8.f), (K & 1 ? 1.f : -1.f) * (Is->HalfWide - 4.f), -10.f));
		const FJadeCourse::FSpot W = Course.Where(FJadeCourse::Flat(P), Near);
		const double Over = FMath::Max(W.Left - Course.Wide(W.I, false), -W.Left - Course.Wide(W.I, true));
		if (Over <= 0. || Over > 12.) continue;
		const FVector N = FVector(-W.Way.Y, W.Way.X, 0.) * (W.Left > 0. ? 1. : -1.), V = Hull->GetPhysicsLinearVelocityAtPoint(P), Arm = P - Mid;   // N: back towards the road
		const double In = FVector::DotProduct(V, N), Want = FMath::Min(Over * 700., 260.) + (In < -250. ? -.12 * In : 0.);
		if (In >= Want) continue;
		const double Soft1 = 1. / M + FMath::Square(Arm.X * N.Y - Arm.Y * N.X) / Turny, J = (Want - In) / Soft1 * .55;
		const FVector Rub = FVector(V.X, V.Y, 0.) - N * In;
		const double Fast = Rub.Size();
		FVector Push = N * J;
		if (Fast > 1.) Push -= Rub / Fast * FMath::Min(.16 * J, Fast / Soft1 * .4);
		Hull->AddImpulseAtLocation(Push, P);
		Hard = FMath::Max(Hard, static_cast<float>(-In));
	}
	return Hard;
}
