// Jade on foot: walking, sprinting, crouching, jumping, the rifle, and the camera over her shoulder or through her eyes.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "JadeLink.h"
#include "JadeMoves.h"
#include "JadeStride.h"
#include "JadeCharacter.generated.h"

class AJadeCar;
class UJadeSkirt;
class USkeletalMeshComponent;
class UAnimSequence;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** What a game makes of the rifle: how much ammunition there is besides what is in it (below 0: without end), and how it behaves. */
struct FJadeArms { int32 Spare = -1; float Spread = 1.f, Kick = 1.f, Load = 2.15f, Rate = .095f; };

UCLASS()
class JADESAMPLE_API AJadeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AJadeCharacter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	void GetIn(AJadeCar* Which);
	void GetOut();

	/** The other player: nobody presses keys for them here, everything comes over the line. Set before they are put into the world. */
	bool bGuest = false;
	void Mirror(const FJadeState& S);
	FJadeState Shown() const;
	/** By: the seat of whoever did it, -1 nobody. */
	void Hurt(float Much, int32 By = -1);
	/** Up again, or simply well again. */
	void Rise(float Health, bool bLoaded = false);
	void Heal(float Much) { if (Down <= 0.f) Life = FMath::Min(100.f, Life + Much); }
	/** Put somewhere else: the camera is there at once. */
	void Settle() { Eye = FVector::ZeroVector; }
	bool ThroughEyes() const { return Eyes(); }
	FJadeArms Arms;
	void Vanish();
	float Health() const { return Life; }
	bool Lying() const { return Down > 0.f; }
	float Struck() const { return Sting; }

	/** Somebody else's body, movements and measures. The numbers are those of JadeMoves::Bodies. */
	void Become(int32 Which);
	int32 Person() const { return Who; }

	/** An outfit out of the wardrobe. The numbers are those of JadeOutfits::Of(Person()). */
	void Wear(int32 Which);
	int32 Outfit() const { return Worn; }
	/** Standing in front of the wardrobe: the keys belong to it, and the camera looks at her from the front, from this side. */
	void Dress(bool bOn);
	bool Dressing() const { return bDressing; }
	float DressTurn = 25.f;

	AJadeCar* Near() const { return NearCar; }
	/** The car this person sits in, if any. */
	AJadeCar* Riding() const { return Car; }
	/** Somebody whom the computer plays sits down at the wheel. */
	void Ride(AJadeCar* Which) { SitIn(Which, false); }
	bool HasRifle() const { return bRifle; }
	int32 RoundsLeft() const { return Rounds; }
	bool Loading() const { return Reload > 0.f; }
	float Aimed() const { return Aim; }
	bool Sprinting() const { return Dash > .5f; }

private:
	/** The recorded movements by name, and what is known about them. */
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Rifle;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USkeletalMeshComponent> Clothes;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UJadeSkirt> Skirt;
	UPROPERTY() TObjectPtr<AJadeCar> NearCar;
	UPROPERTY() TObjectPtr<AJadeCar> Car;
	UPROPERTY() TObjectPtr<UMaterialInterface> Hole;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Steps;
	UPROPERTY() TObjectPtr<USoundBase> Bang;
	UPROPERTY() TObjectPtr<USoundBase> Rattle;

	FJadeStride Stride;
	int32 View = 0;                 // 0 over the shoulder, 1 further back, 2 through her eyes
	float Shoulder = 1.f, ShoulderNow = 1.f, Phase = .23f, Dash = 0.f, Trot = 0.f, Aim = 0.f, Low = 0.f, Move = 0.f, Air = 0.f, AirTime = 0.f, Push = 0.f, Fall = 0.f, Clock = 0.f, Kick = 0.f, Cool = 0.f, Reload = 0.f, LastSpeed = 0.f, Seat = 0.f, Hot = 0.f, Between = 0.f;
	int32 Rounds = 30, Who = -1, Worn = 0;
	float Flow = 0.f, FlowShown = -1.f, DressNear = 0.f;
	bool bDressing = false, bBagOff = false, bHeld = true;
	bool bRifle = true, bLeap = false, bHeadOff = false;
	FVector2D Way = FVector2D(1., 0.), Sway = FVector2D::ZeroVector, SwayRate = FVector2D::ZeroVector;
	FVector SeatFrom = FVector::ZeroVector, WasSpeed = FVector::ZeroVector, Eye = FVector::ZeroVector;
	FQuat SeatTurn = FQuat::Identity;
	float Fov = 74.f, Distance = 155.f, Side = 40.f, High = 5.f;

	FJadeState Theirs;
	float Age = 0.f, Life = 100.f, Calm = 0.f, Down = 0.f, Sting = 0.f, Lie = 0.f;
	uint8 Fired = 0;
	bool bMate = false;

	FRotator Look() const;
	FVector Speeding() const { return bGuest ? FVector(Theirs.Speed) : GetVelocity(); }
	bool Flying() const;
	void Follow(float Dt);
	void Flare();
	void SitIn(AJadeCar* Which, bool bAsMate);
	void Wounds(float Dt);
	const JadeMoves::FBody& Me() const { return JadeMoves::Bodies[FMath::Max(Who, 0)]; }
	bool Eyes() const { return View == 2 && !Lying(); }            // lying on the ground there is nothing to see through them
	bool Ducked() const;
	void HeadOff(bool bOff);
	void Swing(float Dt);
	void Pieces(USkinnedMeshComponent* Of, const FString& Which, bool bShow) const;
	void Hands(float Dt);
	void Legs(float Dt);
	void Fire();
	void Animate(float Dt);
	void Step(bool bLeft);
	const UAnimSequence* Clip(const TCHAR* Name) const;
};
