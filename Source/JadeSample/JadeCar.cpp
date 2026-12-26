#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeGame.h"
#include "JadeLink.h"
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
	Hull->SetBoxExtent(FVector(Is->HalfLong - 7.f, Is->HalfWide - 6.f, 34.f));
	Hull->SetMassOverrideInKg(NAME_None, Is->Mass, true);
	Hull->SetCenterOfMass(FVector(8.f, 0.f, -16.f));
	for (int32 I = 0; I < 4; ++I)
	{
		Wheels[I].bFront = I < 2;
		Wheels[I].At = FVector(I < 2 ? Is->HalfBase : -Is->HalfBase, I % 2 ? Is->HalfTrack : -Is->HalfTrack, Is->Radius - Lift);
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
			Shapes.Add(C);
			if (!First) First = C;
		}
		if (First) Joints.Add(P.Name, First);
	}
	if (UStaticMeshComponent* Cover = Joint(TEXT("softtop"))) Cover->SetVisibility(false, true);
	if (USoundBase* Hum = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Is->Sound, Is->Sound))) Engine->SetSound(Hum);
}

FVector AJadeCar::SeatShift(bool bMate) const { FVector Hip = Is->Hip; if (bMate) Hip.X = -Hip.X; return Hip - JadeCars::All()[0].Hip; }
FVector AJadeCar::DoorPlace(bool bMate) const { return GetActorTransform().TransformPosition(FVector(Is->Hip.Y - 2.f, (bMate ? 1.f : -1.f) * (Is->HalfWide + 52.f), 0.f)); }
AJadeCharacter* AJadeCar::Own() const { return Driver && !Driver->bGuest ? Driver : Mate && !Mate->bGuest ? Mate : nullptr; }
bool AJadeCar::Led() const { return Driver && Driver->bGuest; }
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
	DoorWant = 1.f;
	bBack = bHind[0] = bHind[1] = false;
	GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { DoorWant = 0.f; }), .5f, false);
	if (Engine->Sound && !Engine->IsPlaying()) Engine->Play();
}

void AJadeCar::MoveOver(AJadeCharacter* Who)
{
	if (Driver != Who) return;
	Driver = nullptr; Mate = Who;
	Gas = Brake = 0.f;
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
	Hull->SetEnableGravity(true);
	if (UJadeLink* Link = bWasLed ? nullptr : GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("car"), Tale());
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
int32 AJadeCar::Number() const { return static_cast<int32>(Is - JadeCars::All().GetData()); }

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
bool AJadeCar::Moved() const { return !Driver && GetVelocity().Size() < 25. && FVector::DistSquared(ToldAt, GetActorLocation()) > 150.; }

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
		if ((PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) && FMath::Abs(Along) < 250.f && Away <= 0.f) { Own()->GetOut(); return; }
	}
	if (Led()) return;                                         // Follow() has set gas and wheel
	if (PC && Driver && !bBusy)
	{
		const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		const float Go = FMath::Max(PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)), Stop = FMath::Max(PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
		WantSteer = FMath::Clamp((PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + (FMath::Abs(Stick) > .12f ? Stick : 0.f), -1.f, 1.f);
		// S brakes first and goes backwards once the car stands
		if (Go > 0.f) { if (Along < -60.f) WantBrake = Go; else WantGas = Go; }
		if (Stop > 0.f) { if (Along > 60.f) WantBrake = Stop; else WantGas = -.55f * Stop; }
		bHand = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		if (PC->WasInputKeyJustPressed(EKeys::L)) Light(!bLampsOn);
		if (PC->WasInputKeyJustPressed(EKeys::R)) { const FRotator Flat(0.f, GetActorRotation().Yaw, 0.f); SetActorLocationAndRotation(GetActorLocation() + FVector(0.f, 0.f, 80.f), Flat, false, nullptr, ETeleportType::TeleportPhysics); Hull->SetPhysicsLinearVelocity(FVector::ZeroVector); Hull->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector); }
		if (PC->WasInputKeyJustPressed(EKeys::T)) bTop = !bTop;
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::E)) Recolour(Colour + 1);
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::Q)) Recolour(Colour - 1);
	}
	Gas = FMath::FInterpTo(Gas, WantGas, Dt, 7.f);
	Brake = FMath::FInterpTo(Brake, WantBrake, Dt, 10.f);
	const float Calm = 1.f / (1.f + FMath::Square(FMath::Abs(Along) / 2100.f));   // the faster, the smaller the turn of the wheels
	Steer = FMath::FInterpConstantTo(Steer, WantSteer * FMath::Lerp(.16f, 1.f, Calm), Dt, (WantSteer == 0.f ? 3.6f : 2.6f) * Is->Quick);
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
	for (FWheel& W : Wheels)
	{
		const FVector Head = T.TransformPosition(W.At + FVector(0.f, 0.f, Rest)), End = Head - Up * (Rest + Travel + Radius);
		FHitResult Hit;
		W.bOnGround = GetWorld()->LineTraceSingleByChannel(Hit, Head, End, ECC_WorldDynamic, Query);
		const float Free = Rest + Travel, Long = W.bOnGround ? FMath::Clamp(Hit.Distance - Radius, 0.f, Free) : Free;
		const float Was = W.Drop;
		W.Drop = Rest - Long;                                    // how far the wheel sits above its middle place
		if (!W.bOnGround) { W.Press = 0.f; W.Spin += Along / Radius * Dt; continue; }
		++Grounded;
		const float In = G + W.Drop, Rate = FMath::Clamp((W.Drop - Was) / Dt, -260.f, 260.f);
		W.Press = FMath::Clamp(Stiff * In + Damp * Rate, 0.f, Weight * 3.4f);
		if (bLed) { W.Spin += (bHand && !W.bFront ? 0.f : Along / Radius) * Dt; continue; }
		Hull->AddForceAtLocation(Hit.ImpactNormal * W.Press, Head);

		const float Angle = W.bFront ? Steer * Lock : 0.f;
		const FVector Ahead = FVector::VectorPlaneProject(Forward.RotateAngleAxis(Angle, Up), Hit.ImpactNormal).GetSafeNormal(), Side = FVector::CrossProduct(Hit.ImpactNormal, Ahead);
		const FVector Point = Hull->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
		const float Slide = FVector::DotProduct(Point, Side), Roll = FVector::DotProduct(Point, Ahead), Share = Mass / 4.f, Most = W.Press * Grip * (bHand && !W.bFront ? .42f : 1.f);

		float Sideways = -Slide * Share / FMath::Max(Dt, 1.f / 120.f) * .34f, Push = 0.f;
		if (Is->Drive == 2 || W.bFront == (Is->Drive == 1))      // the wheels that the engine is on
		{
			const float Watts = Is->Power * FMath::Abs(Gas) / Driven, Metres = FMath::Max(FMath::Abs(Along) / 100.f, 7.5f);
			Push = FMath::Clamp(FMath::Sign(Gas) * Watts / Metres * 100.f * (Gas < 0.f && Along < -900.f ? 0.f : 1.f) * FMath::Clamp((Is->Top - FMath::Abs(Along)) / 400.f, 0.f, 1.f), -.84f * Most, .84f * Most);   // a little is kept for holding the lane
		}
		float Hold = Brake * Weight * Stopping * (W.bFront ? 1.30f : .75f) + (bHand && !W.bFront ? Weight * .9f : 0.f) + (FMath::Abs(Gas) < .05f ? Weight * .035f : 0.f);
		Hold = FMath::Min(Hold, FMath::Abs(Roll) * Share / FMath::Max(Dt, 1.f / 120.f));
		Push -= FMath::Sign(Roll) * Hold;
		FVector2D F(Push, Sideways);
		if (F.Size() > Most) F *= Most / F.Size();               // a tyre can only do so much at once
		Hull->AddForceAtLocation(Ahead * F.X + Side * F.Y, Hit.ImpactPoint + Up * 14.f);
		W.Spin += (bHand && !W.bFront ? 0.f : Roll / Radius) * Dt;
	}
	if (!bLed) Hull->AddForce(-Speed * Speed.Size() * .0042f * Mass / 1000.f);                                   // air
	if (Grounded > 1 && !bLed) Hull->AddForce(-Up * FMath::Min(Along * Along * .00055f, 900.f) * Mass / 4.f);  // pressed down by it

	int32 Want = 1;
	while (Want < Is->GearCount && Mph > Is->Gears[Want - 1] * .97f) ++Want;
	if (Want < GearNow && Mph > Is->Gears[Want - 1] * .80f) Want = GearNow;
	GearNow = Want;
	Revs = FMath::FInterpTo(Revs, Driver ? FMath::Clamp(FMath::Max(Is->Idle / Is->Redline + .16f * FMath::Abs(Gas), Mph / Is->Gears[GearNow - 1]), 0.f, 1.f) : 0.f, Dt, 7.f);
	if (Engine->IsPlaying()) { /* the loops were made at 3,000 revolutions */ Engine->SetPitchMultiplier(Revs * Is->Redline / 3000.f); Engine->SetVolumeMultiplier((.35f + .55f * FMath::Abs(Gas)) * (Own() ? 1.f : UJadeLink::Loud(GetWorld(), GetActorLocation(), 9000.f))); }
}

void AJadeCar::Tick(float Dt)
{
	Super::Tick(Dt);
	Hands(Dt);
	Ride(FMath::Min(Dt, 1.f / 25.f));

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
	if (UStaticMeshComponent* Rim = Joint(TEXT("steering")))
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
	if (UStaticMeshComponent* Door = Joint(TEXT("door_L"))) Door->SetRelativeRotation(Is->bGull ? Around(FVector::YAxisVector, -Soft(DoorOpen) * Is->Open) : Around(FVector::ZAxisVector, Soft(DoorOpen) * Is->Open));
	MateOpen = FMath::FInterpConstantTo(MateOpen, MateWant, Dt, MateWant > MateOpen ? 3.6f : 2.2f);
	if (UStaticMeshComponent* Door = Joint(TEXT("door_R"))) Door->SetRelativeRotation(Is->bGull ? Around(FVector::YAxisVector, Soft(MateOpen) * Is->Open) : Around(FVector::ZAxisVector, -Soft(MateOpen) * Is->Open));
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
	if (bInside)
	{
		Out.Location = T.TransformPosition(FVector(Is->Eye.Y, Mate && Mate == Own() ? Is->Eye.X : -Is->Eye.X, Is->Eye.Z - Lift));
		Out.Rotation = (T.GetRotation() * FRotator(LookPitch + 6.f, LookYaw, 0.f).Quaternion()).Rotator();
		Out.FOV = 72.f + 8.f * Fast;
		return;
	}
	const FVector Mid = T.GetLocation() + FVector(0.f, 0.f, 78.f);
	const FRotator Look(LookPitch, Flat.Yaw, 0.f);
	FVector Want = Mid - Look.Vector() * (560.f * Is->HalfLong / 255.f + 90.f * Fast);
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
