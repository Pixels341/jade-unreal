// The cars: a body on four springs that are lines to the ground, an engine, brakes and tyres with a limit. JadeCars.h has the measures of each one; everything that is seen comes from the browser game's models.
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
struct FCarSpec;
struct FJadeState;
class APlayerController;

UCLASS()
class JADESAMPLE_API AJadeCar : public APawn
{
	GENERATED_BODY()

public:
	AJadeCar();

	/** Which of the cars this is: the names are in JadeCars.h. */
	UPROPERTY(EditAnywhere, Category = "Jade") FName Kind = TEXT("muscle");

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	/** Where the driver gets in, and whether somebody at this place can reach it. */
	FVector DoorPlace(bool bMate = false) const;
	/** From either side, so nobody has to walk around the car. */
	AJadeCharacter* Who() const { return Driver; }
	/** The one of the two inside who plays at this computer. */
	AJadeCharacter* Own() const;
	bool Taken() const { return Driver != nullptr; }
	bool Room() const { return !Driver || !Mate; }
	bool Reaches(const FVector& From) const;

	void TakeSeat(AJadeCharacter* Who, bool bAsMate = false);
	void Leave(AJadeCharacter* Who);
	/** Both sat down behind the wheel at the same moment: this one moves over. */
	void MoveOver(AJadeCharacter* Who);

	// Two players: how this car stands (Tale, Hear), and how it goes while the other player drives it (Shown, Follow).
	static AJadeCar* Find(const UWorld* World, int32 Number);
	int32 Number() const;
	TArray<float> Tale() const;
	void Hear(const TArray<float>& N);
	void Shown(FJadeState& S, bool bAsMate) const;
	void Follow(const FJadeState& S, float Age, float Dt);
	/** Standing somewhere else than the other player was told. */
	bool Moved() const;
	mutable FVector ToldAt = FVector::ZeroVector;

	float MilesPerHour() const;
	float Turned() const { return Steer; }
	int32 Gear() const { return GearNow; }
	bool InShop() const;
	bool Inside() const { return bInside; }
	bool HasTop() const { return Joints.Contains(TEXT("softtop")); }
	USceneComponent* Seat() const { return Rig; }
	/** How far this car's seat is from the one that sitting was recorded in, in the frame of Seat(). */
	FVector SeatShift(bool bMate = false) const;
	const FCarSpec& Spec() const { return *Is; }
	/** What somebody on foot at this place can open or shut with E; empty if nothing. */
	FString Offers(const FVector& From) const;
	void Use(const FVector& From);

private:
	struct FWheel { FVector At = FVector::ZeroVector; bool bFront = false; float Drop = 0.f, Press = 0.f, Spin = 0.f, Bob = 0.f; bool bOnGround = false; };

	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UBoxComponent> Hull;
	/** The game's own frame: forward is +Y in here. */
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USceneComponent> Rig;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TArray<TObjectPtr<USpotLightComponent>> Lamps;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UAudioComponent> Engine;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY() TObjectPtr<AJadeCharacter> Driver;
	UPROPERTY() TObjectPtr<AJadeCharacter> Mate;

	const FCarSpec* Is = nullptr;
	/** The parts that move, by name. Shapes keeps them alive. */
	TMap<FName, UStaticMeshComponent*> Joints;
	UStaticMeshComponent* Joint(const TCHAR* Name) const { UStaticMeshComponent* const* C = Joints.Find(Name); return C ? *C : nullptr; }
	FWheel Wheels[4];
	float Steer = 0.f, Gas = 0.f, Brake = 0.f, Revs = 0.f, DoorOpen = 0.f, DoorWant = 0.f, Away = 0.f, LookYaw = 0.f, LookPitch = -8.f, LookIdle = 0.f, Risen = 0.f, Top = 0.f, MateOpen = 0.f, MateWant = 0.f, Back = 0.f, Hind[2] = { 0.f, 0.f };
	bool bHand = true, bInside = false, bLampsOn = false, bTop = false, bBack = false, bHind[2] = { false, false };
	int32 GearNow = 1, Colour = 0;
	FVector Eye = FVector::ZeroVector;

	bool Led() const;
	void Light(bool bOn);
	void Look(const APlayerController& PC, float Along, float Dt);
	void Build();
	int32 At(const FVector& From) const;   // 1 the doors at the back, 2 the left rear door, 3 the right one, 0 nothing
	void Ride(float Dt);
	void Hands(float Dt);
	void Recolour(int32 Which);
};
