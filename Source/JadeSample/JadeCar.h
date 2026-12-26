// The car: a body on four springs that are lines to the ground, an engine, brakes and tyres with a limit. Everything that is seen comes from the browser game's model.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "JadeCar.generated.h"

class AJadeCharacter;
class UAudioComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
class UStaticMeshComponent;

UCLASS()
class JADESAMPLE_API AJadeCar : public APawn
{
	GENERATED_BODY()

public:
	AJadeCar();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	/** Where the driver gets in, and whether somebody at this place can reach it. */
	FVector DoorPlace() const;
	/** From either side, so nobody has to walk around the car. */
	bool Reaches(const FVector& From) const;

	void TakeSeat(AJadeCharacter* Who);
	void Leave();

	float MilesPerHour() const;
	float Turned() const { return Steer; }
	int32 Gear() const { return GearNow; }
	bool InShop() const;
	bool Inside() const { return bInside; }
	USceneComponent* Seat() const { return Rig; }

private:
	struct FWheel { FVector At = FVector::ZeroVector; bool bFront = false; float Drop = 0.f, Press = 0.f, Spin = 0.f; bool bOnGround = false; };

	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UBoxComponent> Hull;
	/** The game's own frame: forward is +Y in here. */
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USceneComponent> Rig;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> DoorLeft;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> DoorRight;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> SteeringWheel;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TArray<TObjectPtr<UStaticMeshComponent>> WheelShapes;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TArray<TObjectPtr<USpotLightComponent>> Lamps;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UAudioComponent> Engine;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY() TObjectPtr<AJadeCharacter> Driver;

	FWheel Wheels[4];
	float Steer = 0.f, Gas = 0.f, Brake = 0.f, Revs = 0.f, DoorOpen = 0.f, DoorWant = 0.f, Away = 0.f, LookYaw = 0.f, LookPitch = -8.f, LookIdle = 0.f;
	bool bHand = true, bInside = false, bLampsOn = false;
	int32 GearNow = 1, Colour = 0;
	FVector Eye = FVector::ZeroVector;

	void Ride(float Dt);
	void Hands(float Dt);
	void Recolour(int32 Which);
};
