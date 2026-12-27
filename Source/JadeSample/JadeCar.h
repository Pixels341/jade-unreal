// Everything that can be driven, ridden and flown: a body on four springs that are lines to the ground, an engine, brakes and tyres with a limit. JadeCars.h has the measures of each one; everything that is seen comes from the browser game's models.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "JadeWay.h"
#include "JadeCar.generated.h"

class AJadeCharacter;
class UAudioComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
class UStaticMeshComponent;
struct FCarSpec;
struct FCarPart;
struct FJadeState;
class APlayerController;
struct FJadeCourse;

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

	/** Cars in a race are extra ones: 0 is a car of the country, 1 to 4 belongs to the player on that seat, from 5 on the computer drives. */
	int32 Extra = 0;
	/** Who gives the orders: whoever sits at the wheel, the computer here (Command), or another player's computer (Follow). */
	enum class ERun : uint8 { Driver, Thinks, Follows };
	void Runs(ERun By);
	/** What the computer wants: gas above and brake below 0, the wheel to the right above 0. */
	void Command(float Go, float Turn) { WantGo = Go; WantTurn = Turn; }
	/** Stands it on the ground at this height, facing this way. */
	void Put(const FVector& Ground, float Yaw);
	/** Keeps it between the barriers of the circuit. Near: where on the lap it was before. */
	float Fence(const FJadeCourse& Course, double Near);
	/** Makes it as quick as another car, up to this much. */
	void Match(const FCarSpec& To, float Much);
	void Paint(int32 Which) { Recolour(Which); }
	int32 Painted() const { return Colour; }
	void Lights(bool bOn) { Light(bOn); }
	/** One more car of a kind, by its number: Extra times 16 and the kind. */
	static AJadeCar* Lend(UWorld& World, int32 Number, const FVector& At, float Yaw);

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
	FString MudNote() const;
	// under the water hose (JadeWash.cpp)
	/** How muddy it is, 0 to 1, and how much of that is still on it. */
	float Dirt() const;
	float Unwashed() const;
	void Washed();
	float Hosed(const FVector& P, float Reach, float Dt);
	double Ground() const;
	void Bare(bool bOn);
	bool Met(const FVector& A, const FVector& B, FHitResult& Hit) const;
	bool PushOut(FVector& P, double Margin) const;
	/** For tests: as after a long way through the mud. */
	void Soil(float Much) { Coat = FVector3f(Much, Much, Much); }
	bool HasTop() const { return Joints.Contains(TEXT("softtop")); }
	/** What kind of vehicle this is: Sort in JadeCars.h. */
	enum class ESort : int32 { Car, Bike, Quad, Copter, Pod };
	ESort Sort() const;
	/** In the air with the helicopter, and how high in feet. */
	bool Flying() const { return bFlying || (Sort() == ESort::Copter && Above > 120.f); }
	float Feet() const { return FMath::Max(0.f, Above) / 30.48f; }
	/** The car that drives itself: where it is going, how far in metres, and what it says. */
	const FJadeWay& Way() const { return Going; }
	int32 Picked() const { return Pick; }
	/** The movement that somebody on this seat makes, and how far along it they are (0..1; below 0: it just goes on). */
	const TCHAR* Pose(bool bAsMate, float& Along, float& Still) const;
	USceneComponent* Seat() const { return Rig; }
	/** How far this car's seat is from the one that sitting was recorded in, in the frame of Seat(). */
	FVector SeatShift(bool bMate = false) const;
	/** Leaning over with the whole bike, in radians, to the right. */
	float Leaning() const { return Lean; }
	const FCarSpec& Spec() const { return *Is; }
	/** What somebody on foot at this place can open or shut with E; empty if nothing. */
	FString Offers(const FVector& From) const;
	void Use(const FVector& From);

private:
	struct FWheel { FVector At = FVector::ZeroVector; bool bFront = false; float Drop = 0.f, Press = 0.f, Spin = 0.f, Bob = 0.f; bool bOnGround = false; float Mud = 0.f, Water = 0.f, Whirl = 0.f, Due = 0.f; FVector Was = FVector::ZeroVector; };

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
	TSharedPtr<FCarSpec> Tuned;                                 // its own measures, when it was made as quick as another
	int32 KindNo = 0;
	ERun Run = ERun::Driver;
	float WantGo = 0.f, WantTurn = 0.f;
	/** The parts that move, by name. Shapes keeps them alive. */
	TMap<FName, UStaticMeshComponent*> Joints;
	UStaticMeshComponent* Joint(const TCHAR* Name) const { UStaticMeshComponent* const* C = Joints.Find(Name); return C ? *C : nullptr; }
	FWheel Wheels[4];
	float Steer = 0.f, Gas = 0.f, Brake = 0.f, Revs = 0.f, DoorOpen = 0.f, DoorWant = 0.f, Away = 0.f, LookYaw = 0.f, LookPitch = -8.f, LookIdle = 0.f, Risen = 0.f, Top = 0.f, MateOpen = 0.f, MateWant = 0.f, Back = 0.f, Hind[2] = { 0.f, 0.f };
	bool bHand = true, bInside = false, bLampsOn = false, bTop = false, bBack = false, bHind[2] = { false, false };
	int32 GearNow = 1, Colour = 0;
	float Lean = 0.f, LeanRate = 0.f, Bars = 0.f, Prop = 1.f;                                                   // the bike
	float Rotor = 0.f, Blade = 0.f, Nose = 0.f, Bank = 0.f, Rise = 0.f, WantRise = 0.f, Above = 0.f, WantAhead = 0.f;   // the helicopter
	float Held = 0.f;
	bool bFlying = false;
	FJadeWay Going;
	int32 Pick = 0;
	FVector Eye = FVector::ZeroVector, Dry = FVector::ZeroVector;   // Dry: where it last stood well

	bool Led() const;
	void Light(bool bOn);
	void Look(const APlayerController& PC, float Along, float Dt);
	void Build();
	int32 At(const FVector& From) const;   // 1 the doors at the back, 2 the left rear door, 3 the right one, 0 nothing
	void Ride(float Dt);
	// mud (JadeMire.cpp)
	void Placed(UStaticMeshComponent* C, const FCarPart& P);
	float Mired(FWheel& W, const FVector& Ground);
	void Muddy(float Dt);
	TWeakObjectPtr<class AJadeMud> Mire;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Outside;
	FVector3f Coat = FVector3f::ZeroVector, CoatShown = FVector3f(-1.f, -1.f, -1.f);   // mud on the body, on the wheels, and how wet it is
	float CoatWait = 0.f, RingWait = 0.f, SayWait = 0.f;
	float Clean[24] = {}, Soak[24] = {}, WashWait = 0.f;        // around it: four along, three across, two high
	bool bWashNew = false;
	void Washing(float Dt, float Again);
	void Fly(float Dt);
	void Tip(float Want, float Dt);
	void Drive(float Dt);
	void Saddle(float Dt);
	void Hands(float Dt);
	void Recolour(int32 Which);
};
