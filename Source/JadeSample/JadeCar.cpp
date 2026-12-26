#include "JadeCar.h"
#include "JadeCharacter.h"
#include "JadeTour.h"
#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "CollisionQueryParams.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	// The browser game's measures of this car (src/drive/cars.js), in centimetres.
	constexpr float Radius = 36.2f, HalfTrack = 82.3f, HalfBase = 147.5f, Mass = 1919.f, Lift = 62.f;
	constexpr float Travel = 13.f, Rest = 26.f;                 // how far a spring gives, and how long its line is above the wheel's middle
	constexpr float TopSpeed = 7957.f;                          // 178 mph
	constexpr float Grip = 1.12f, Power = 362000.f;             // 485 hp in watts
	const float Gears[] = { 0.f, 24.8f, 37.f, 46.7f, 60.5f, 78.f, 178.f };   // mph at the end of each gear
	const TCHAR* Names[] = { TEXT("Car_wheel_FL"), TEXT("Car_wheel_FR"), TEXT("Car_wheel_RL"), TEXT("Car_wheel_RR") };
	const FLinearColor Colours[] = { FLinearColor(.939f, .565f, .0040f), FLinearColor(.55f, .012f, .018f), FLinearColor(.012f, .085f, .42f), FLinearColor(.012f, .20f, .09f), FLinearColor(.72f, .72f, .70f), FLinearColor(.012f, .012f, .014f), FLinearColor(.80f, .10f, .32f) };

	UStaticMesh* Shape(const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Car/%s.%s"), Name, Name)); }
	FVector InGame(float X, float Y, float Z) { return FVector(X, Z, Y) * 100.f; }   // left, up, forward in metres
}

AJadeCar::AJadeCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->SetBoxExtent(FVector(248.f, 92.f, 34.f));
	Hull->SetCollisionProfileName(TEXT("PhysicsActor"));
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Hull->SetSimulatePhysics(true);
	Hull->SetLinearDamping(.02f);
	Hull->SetAngularDamping(.6f);
	RootComponent = Hull;

	Rig = CreateDefaultSubobject<USceneComponent>(TEXT("Rig"));
	Rig->SetupAttachment(Hull);
	Rig->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Lift), FRotator(0.f, -90.f, 0.f));

	const auto Part = [this](const TCHAR* Name, const FVector& At) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name); C->SetupAttachment(Rig); C->SetRelativeLocation(At); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	Body = Part(TEXT("Body"), FVector::ZeroVector);
	DoorLeft = Part(TEXT("DoorLeft"), InGame(.898f, 0.f, .848f));
	DoorRight = Part(TEXT("DoorRight"), InGame(-.898f, 0.f, .848f));
	SteeringWheel = Part(TEXT("SteeringWheel"), InGame(.385f, .872f, .085f));
	for (int32 I = 0; I < 4; ++I)
	{
		Wheels[I].bFront = I < 2;
		Wheels[I].At = FVector(I < 2 ? HalfBase : -HalfBase, I % 2 ? HalfTrack : -HalfTrack, Radius - Lift);
		WheelShapes.Add(Part(Names[I], InGame(I % 2 ? -.823f : .823f, .362f, I < 2 ? 1.475f : -1.475f)));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		USpotLightComponent* Lamp = CreateDefaultSubobject<USpotLightComponent>(I ? TEXT("LampRight") : TEXT("LampLeft"));
		Lamp->SetupAttachment(Hull);
		Lamp->SetRelativeLocationAndRotation(FVector(246.f, I ? 69.f : -69.f, 6.f), FRotator(-3.5f, 0.f, 0.f));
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
	Body->SetStaticMesh(Shape(TEXT("Car_body")));
	DoorLeft->SetStaticMesh(Shape(TEXT("Car_door_L")));
	DoorRight->SetStaticMesh(Shape(TEXT("Car_door_R")));
	SteeringWheel->SetStaticMesh(Shape(TEXT("Car_steering")));
	for (int32 I = 0; I < 4; ++I) WheelShapes[I]->SetStaticMesh(Shape(Names[I]));
	for (UStaticMeshComponent* C : { Body.Get(), DoorLeft.Get(), DoorRight.Get() })
	{
		const TArray<FName> Slots = C->GetMaterialSlotNames();
		for (int32 I = 0; I < Slots.Num(); ++I) if (Slots[I].ToString().Contains(TEXT("car_paint"))) Paints.Add(C->CreateDynamicMaterialInstance(I));
	}
	Hull->SetMassOverrideInKg(NAME_None, Mass, true);
	Hull->SetCenterOfMass(FVector(8.f, 0.f, -16.f));
	if (USoundBase* Hum = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Engine.Engine"))) Engine->SetSound(Hum);
}

FVector AJadeCar::DoorPlace() const { return GetActorTransform().TransformPosition(FVector(-20.f, -150.f, 0.f)); }
bool AJadeCar::Reaches(const FVector& From) const { const FVector P = GetActorTransform().InverseTransformPosition(From); return FVector2D(FMath::Max(0., FMath::Abs(P.X) - 248.), FMath::Max(0., FMath::Abs(P.Y) - 92.)).Size() < 130. && FMath::Abs(P.Z) < 220.; }
float AJadeCar::MilesPerHour() const { return FMath::Abs(FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), GetActorForwardVector())) * .0223694f; }
/** The paint shop stands where it does in the browser game: 15 m to the side, 34.2 m along. */
bool AJadeCar::InShop() const { const FVector P = GetActorLocation(); return FMath::Abs(P.X + 1500.f) < 560.f && FMath::Abs(P.Y - 3420.f) < 640.f; }

void AJadeCar::TakeSeat(AJadeCharacter* Who)
{
	Driver = Who;
	DoorWant = 0.f;
	LookYaw = 0.f; LookPitch = -8.f; Away = 1.f;
	if (Engine->Sound && !Engine->IsPlaying()) Engine->Play();
}

void AJadeCar::Leave()
{
	Driver = nullptr;
	Gas = Brake = 0.f;
	bHand = true;
	DoorWant = 1.f;
	Engine->FadeOut(.6f, 0.f);
	FTimerHandle Shut;
	GetWorldTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [this] { DoorWant = 0.f; }), 1.1f, false);
}

void AJadeCar::Recolour(int32 Which)
{
	constexpr int32 Count = static_cast<int32>(UE_ARRAY_COUNT(Colours));
	Colour = (Which + Count) % Count;
	for (UMaterialInstanceDynamic* M : Paints) if (M) M->SetVectorParameterValue(TEXT("Color"), Colours[Colour]);
}

void AJadeCar::Hands(float Dt)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	float WantGas = 0.f, WantBrake = 0.f, WantSteer = 0.f;
	const float Along = FVector::DotProduct(Hull->GetPhysicsLinearVelocity(), GetActorForwardVector());
	if (PC && Driver)
	{
		const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		const float Go = FMath::Max(PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)), Stop = FMath::Max(PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
		WantSteer = FMath::Clamp((PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + (FMath::Abs(Stick) > .12f ? Stick : 0.f), -1.f, 1.f);
		// S brakes first and goes backwards once the car stands
		if (Go > 0.f) { if (Along < -60.f) WantBrake = Go; else WantGas = Go; }
		if (Stop > 0.f) { if (Along > 60.f) WantBrake = Stop; else WantGas = -.55f * Stop; }
		bHand = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		if (PC->WasInputKeyJustPressed(EKeys::V)) bInside = !bInside;
		if (PC->WasInputKeyJustPressed(EKeys::L)) { bLampsOn = !bLampsOn; for (USpotLightComponent* Lamp : Lamps) Lamp->SetVisibility(bLampsOn); }
		if (PC->WasInputKeyJustPressed(EKeys::R)) { const FRotator Flat(0.f, GetActorRotation().Yaw, 0.f); SetActorLocationAndRotation(GetActorLocation() + FVector(0.f, 0.f, 80.f), Flat, false, nullptr, ETeleportType::TeleportPhysics); Hull->SetPhysicsLinearVelocity(FVector::ZeroVector); Hull->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector); }
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::E)) Recolour(Colour + 1);
		if (InShop() && PC->WasInputKeyJustPressed(EKeys::Q)) Recolour(Colour - 1);
		if (PC->WasInputKeyJustPressed(EKeys::F) && FMath::Abs(Along) < 250.f && Away <= 0.f) { Driver->GetOut(); return; }
		float MX = 0.f, MY = 0.f;
		PC->GetInputMouseDelta(MX, MY);
		if (FMath::Abs(MX) + FMath::Abs(MY) > .01f) { LookYaw = FMath::Clamp(LookYaw + MX * 1.6f, -170.f, 170.f); LookPitch = FMath::Clamp(LookPitch + MY * 1.6f, -50.f, 25.f); LookIdle = 0.f; } else LookIdle += Dt;
		if (LookIdle > 1.6f && FMath::Abs(Along) > 300.f) { LookYaw = FMath::FInterpTo(LookYaw, 0.f, Dt, 2.2f); LookPitch = FMath::FInterpTo(LookPitch, -8.f, Dt, 2.2f); }
	}
	Away = FMath::Max(0.f, Away - Dt);
	Gas = FMath::FInterpTo(Gas, WantGas, Dt, 7.f);
	Brake = FMath::FInterpTo(Brake, WantBrake, Dt, 10.f);
	const float Calm = 1.f / (1.f + FMath::Square(FMath::Abs(Along) / 2100.f));   // the faster, the smaller the turn of the wheels
	Steer = FMath::FInterpConstantTo(Steer, WantSteer * FMath::Lerp(.16f, 1.f, Calm), Dt, WantSteer == 0.f ? 3.6f : 2.6f);
}

void AJadeCar::Ride(float Dt)
{
	if (!Hull->IsSimulatingPhysics() || Dt <= 0.f) return;
	const FTransform T = GetActorTransform();
	const FVector Forward = T.GetUnitAxis(EAxis::X), Right = T.GetUnitAxis(EAxis::Y), Up = T.GetUnitAxis(EAxis::Z), Speed = Hull->GetPhysicsLinearVelocity();
	const float Along = FVector::DotProduct(Speed, Forward), Mph = FMath::Abs(Along) * .0223694f, Weight = Mass * 980.f / 4.f;
	const float Stiff = Mass / 4.f * FMath::Square(2.f * PI * 1.75f), Damp = 2.f * .52f * FMath::Sqrt(Stiff * Mass / 4.f), G = Weight / Stiff;   // each wheel carries a quarter
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWheel), true, this);
	if (Driver) Query.AddIgnoredActor(Driver);

	int32 Grounded = 0;
	for (FWheel& W : Wheels)
	{
		const FVector Top = T.TransformPosition(W.At + FVector(0.f, 0.f, Rest)), End = Top - Up * (Rest + Travel + Radius);
		FHitResult Hit;
		W.bOnGround = GetWorld()->LineTraceSingleByChannel(Hit, Top, End, ECC_WorldDynamic, Query);
		const float Free = Rest + Travel, Long = W.bOnGround ? FMath::Clamp(Hit.Distance - Radius, 0.f, Free) : Free;
		const float Was = W.Drop;
		W.Drop = Rest - Long;                                    // how far the wheel sits above its middle place
		if (!W.bOnGround) { W.Press = 0.f; W.Spin += Along / Radius * Dt; continue; }
		++Grounded;
		const float In = G + W.Drop, Rate = FMath::Clamp((W.Drop - Was) / Dt, -260.f, 260.f);
		W.Press = FMath::Clamp(Stiff * In + Damp * Rate, 0.f, Weight * 3.4f);
		Hull->AddForceAtLocation(Hit.ImpactNormal * W.Press, Top);

		const float Angle = W.bFront ? Steer * 33.f : 0.f;
		const FVector Ahead = FVector::VectorPlaneProject(Forward.RotateAngleAxis(Angle, Up), Hit.ImpactNormal).GetSafeNormal(), Side = FVector::CrossProduct(Hit.ImpactNormal, Ahead);
		const FVector Point = Hull->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
		const float Slide = FVector::DotProduct(Point, Side), Roll = FVector::DotProduct(Point, Ahead), Share = Mass / 4.f, Most = W.Press * Grip * (bHand && !W.bFront ? .42f : 1.f);

		float Sideways = -Slide * Share / FMath::Max(Dt, 1.f / 120.f) * .34f, Push = 0.f;
		if (!W.bFront)                                           // the engine is on the rear wheels
		{
			const float Watts = Power * FMath::Abs(Gas) * .5f, Metres = FMath::Max(FMath::Abs(Along) / 100.f, 7.5f);
			Push = FMath::Clamp(FMath::Sign(Gas) * Watts / Metres * 100.f * (Gas < 0.f && Along < -900.f ? 0.f : 1.f) * FMath::Clamp((TopSpeed - FMath::Abs(Along)) / 400.f, 0.f, 1.f), -.84f * Most, .84f * Most);   // a little is kept for holding the lane
		}
		float Hold = Brake * Weight * (W.bFront ? 1.30f : .75f) + (bHand && !W.bFront ? Weight * .9f : 0.f) + (FMath::Abs(Gas) < .05f ? Weight * .035f : 0.f);
		Hold = FMath::Min(Hold, FMath::Abs(Roll) * Share / FMath::Max(Dt, 1.f / 120.f));
		Push -= FMath::Sign(Roll) * Hold;
		FVector2D F(Push, Sideways);
		if (F.Size() > Most) F *= Most / F.Size();               // a tyre can only do so much at once
		Hull->AddForceAtLocation(Ahead * F.X + Side * F.Y, Hit.ImpactPoint + Up * 14.f);
		W.Spin += (bHand && !W.bFront ? 0.f : Roll / Radius) * Dt;
	}
	Hull->AddForce(-Speed * Speed.Size() * .0042f * Mass / 1000.f);                                   // air
	if (Grounded > 1) Hull->AddForce(-Up * FMath::Min(Along * Along * .00055f, 900.f) * Mass / 4.f);  // pressed down by it

	int32 Want = 1;
	while (Want < 6 && Mph > Gears[Want] * .97f) ++Want;
	if (Want < GearNow && Mph > Gears[Want] * .80f) Want = GearNow;
	GearNow = Want;
	Revs = FMath::FInterpTo(Revs, FMath::Clamp(FMath::Max(.11f + .22f * FMath::Abs(Gas), Mph / Gears[GearNow]), 0.f, 1.f), Dt, 7.f);
	if (Engine->IsPlaying()) { Engine->SetPitchMultiplier(.55f + 1.75f * Revs); Engine->SetVolumeMultiplier(.35f + .55f * FMath::Abs(Gas)); }
}

void AJadeCar::Tick(float Dt)
{
	Super::Tick(Dt);
	Hands(Dt);
	Ride(FMath::Min(Dt, 1.f / 25.f));

	// what is seen
	for (int32 I = 0; I < 4; ++I)
	{
		const FWheel& W = Wheels[I];
		const FVector Base = InGame(I % 2 ? -.823f : .823f, .362f, I < 2 ? 1.475f : -1.475f);
		WheelShapes[I]->SetRelativeLocation(FMath::VInterpTo(WheelShapes[I]->GetRelativeLocation(), Base + FVector(0.f, 0.f, W.Drop), Dt, 28.f));
		WheelShapes[I]->SetRelativeRotation(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(W.bFront ? Steer * 33.f : 0.f)) * FQuat(FVector::XAxisVector, -FMath::Fmod(W.Spin, 2.f * PI)));
	}
	const FQuat Column(FVector::XAxisVector, FMath::DegreesToRadians(-23.f));
	SteeringWheel->SetRelativeRotation(Column * FQuat(FVector::YAxisVector, -Steer * .5f * 1.75f) * Column.Inverse());
	DoorOpen = FMath::FInterpConstantTo(DoorOpen, DoorWant, Dt, 2.6f);
	DoorLeft->SetRelativeRotation(FQuat(FVector::ZAxisVector, FMath::SmoothStep(0.f, 1.f, DoorOpen) * 1.02f));
}

void AJadeCar::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	if (FJadeOrbit::Apply(*this, Out)) return;
	const FTransform T = GetActorTransform();
	const FRotator Flat(0.f, T.Rotator().Yaw + LookYaw, 0.f);
	const float Fast = FMath::Clamp(MilesPerHour() / 110.f, 0.f, 1.f);
	if (bInside)
	{
		Out.Location = T.TransformPosition(FVector(-29.f, -38.f, 118.7f - Lift));
		Out.Rotation = (T.GetRotation() * FRotator(LookPitch + 6.f, LookYaw, 0.f).Quaternion()).Rotator();
		Out.FOV = 72.f + 8.f * Fast;
		return;
	}
	const FVector Mid = T.GetLocation() + FVector(0.f, 0.f, 78.f);
	const FRotator Look(LookPitch, Flat.Yaw, 0.f);
	FVector Want = Mid - Look.Vector() * (560.f + 90.f * Fast);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeCarCamera), false, this);
	if (Driver) Query.AddIgnoredActor(Driver);
	if (GetWorld()->SweepSingleByChannel(Hit, Mid, Want, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(16.f), Query)) Want = Hit.Location;
	Eye = Eye.IsNearlyZero() || FVector::DistSquared(Eye, Want) > FMath::Square(1500.f) ? Want : FMath::VInterpTo(Eye, Want, Dt, 13.f);
	Out.Location = Eye;
	Out.Rotation = (Mid + FVector(0.f, 0.f, 12.f) - Eye).Rotation();
	Out.FOV = 70.f + 14.f * Fast;
}
