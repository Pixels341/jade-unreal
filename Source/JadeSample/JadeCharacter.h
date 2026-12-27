// Jade on foot: walking, sprinting, crouching, jumping, the rifle, and the camera over her shoulder or through her eyes.
#pragma once
#include "CoreMinimal.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "JadeArms.h"
#include "JadeBoard.h"
#include "JadeLink.h"
#include "JadeMoves.h"
#include "JadeDirt.h"
#include "JadeDown.h"
#include "JadePlay.h"
#include "JadeSit.h"
#include "JadeSail.h"
#include "JadeStride.h"
#include "JadeCharacter.generated.h"

class AJadeCar;
class UAudioComponent;
class UJadeSkirt;
class UJadeHair;
class USkeletalMeshComponent;
class UAnimSequence;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** In the air (JadeFlight.cpp): waiting in the plane, falling, hanging under the parachute. */
enum class EJadeSky : uint8 { None, Plane, Fall, Hang };
struct FJadeSky
{
	EJadeSky Is = EJadeSky::None;
	FVector Speed = FVector::ZeroVector;
	float Since = 0.f, Open = 0.f, Turn = 0.f, Go = 0.f, Slow = 0.f, Dive = 0.f, Flare = 0.f, Roll = 0.f, Pitch = 0.f, High = 60000.f, NextSmoke = 0.f;
	bool bAsks = false;                                   // the player wants out
	TWeakObjectPtr<AActor> Carrier;
};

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
	/** By: the seat of whoever did it, -1 nobody. Shove: how hard it pushes, centimetres per second. */
	void Hurt(float Much, int32 By = -1, const FVector& Shove = FVector::ZeroVector);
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
	/** A hairstyle and its color: the numbers of JadeHairs::Styles and JadeHairs::Shades, 0 is their own. Everybody can wear every one. */
	void Comb(int32 Style, int32 Shade);
	int32 Hairstyle() const { return Cut; }
	int32 Shade() const { return Tint; }
	/** The same, but a moment later, and read in the background. */
	void WishHair(int32 Style, int32 Shade, float Wait);
	int32 NextStyle() const { return Wish.Style >= 0 ? Wish.Style : Cut; }
	int32 NextShade() const { return Wish.Style >= 0 ? Wish.Shade : Tint; }
	/** Standing in front of the wardrobe: the keys belong to it, and the camera looks at her from the front, from this side. */
	void Dress(bool bOn);
	bool Dressing() const { return bDressing; }
	float DressTurn = 25.f;

	AJadeCar* Near() const { return NearCar; }
	/** The car this person sits in, if any. */
	AJadeCar* Riding() const { return Car; }
	/** Somebody whom the computer plays sits down at the wheel. */
	void Ride(AJadeCar* Which) { SitIn(Which, false); }
	/** Something is in the hand. */
	bool HasRifle() const { return Gun != EJadeGun::None; }
	EJadeGun Holds() const { return Gun; }
	const FJadeGun& Spec() const { return JadeArms::Of(Gun); }
	int32 RoundsLeft() const { return Rounds[static_cast<int32>(Gun)]; }
	void Choose(EJadeGun Which);
	/** Looking through the scope of the sniper rifle, and how many times larger it shows things. */
	bool Scoped() const;
	float ScopePower() const { return Power; }
	/** Whoever is hit by this one here. Way: where to, Shove: metres per second. */
	void Strike(AJadeCharacter& Whom, float Much, const FVector& Way1, float Shove, bool bStrong, int32 How = 0, const FVector& At = FVector::ZeroVector);
	void Load(EJadeGun Which, int32 Many) { Rounds[static_cast<int32>(Which)] = Many; }
	const UAnimSequence* Clip(const TCHAR* Name) const;
	FVector Feet() const { return GetActorLocation() - FVector(0., 0., GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
	FVector Moving() const { return Speeding(); }
	uint8 ShotsSeen() const { return bGuest ? Theirs.Shots : Fired; }

	// in the air
	void Board(AActor* Carrier);
	void Jump2(const FVector& At, const FVector& Speed, float Yaw);
	void Unfold();
	void Touch();
	/** The parachute as it will look, high above everything, while its owner designs it. */
	void ShowSail(bool bOn);
	bool InSky() const { return Air2.Is != EJadeSky::None; }
	FJadeSky Air2;
	FJadeDesign Design;
	FVector Dry = FVector::ZeroVector;                    // where the wind blows to over the water
	float Shield = 0.f;
	bool bWasUp = false;
	// with a racket (JadeSwing.cpp)
	void PlayTennis(uint8 Racket, bool bLed = false);
	void Stand(const FVector& Ground, float Yaw, const FVector& Speed);
	FVector Palm() const;
	FVector Sweet(EJadeStroke Kind, float High) const;
	FJadePlay Play;
	// with the water hose (JadeHose.cpp)
	bool bSpray = false;
	float Wide = 0.f;                                     // 0 a stream, 1 a wide spray
	FVector SprayTo = FVector::ZeroVector;
	FTransform GunPlace() const;
	void Rinsed(const FVector& P, float Reach, float Dt);
	// on the skateboard (JadeSkate.cpp)
	void OnBoard();
	void OffBoard();
	bool Skates() const { return Deck.bOn; }
	FString SkateNote() const;
	/** For tests: rolls from somewhere, at so many metres per second. */
	void RollFrom(const FVector& At, float Yaw, float Fast);
	FJadeSkate Deck;
	// sitting (JadeSit.cpp)
	void TakeSeat(uint8 Where, const FVector& Foot, float Yaw, const TCHAR* Clip1);
	void StandUp(const FVector& Foot, float Yaw);
	FJadeSit Sits;
	bool bIndoors = false;                                // in front of mirrors nobody goes without a head
	// down on the ground (JadeDown.cpp)
	void GoDown(bool bShift = false);
	void ComeUp();
	void OffGround();
	FJadeDown Prone;
	// mud and water on her (JadeDirt.cpp)
	FJadeDirt Grime;
	void Splashed(float Much);
	FString MudNote() const;
	/** One of the claymores went off. */
	void MineGone();
	void Tell(const TCHAR* What, float Seconds = 1.6f);
	/** For tests: what the hands are doing. */
	FString HandsNote() const;
	/** For the screen: a hit just now (0 to 1) and whether it was a good one, and a word. */
	float MarkLeft() const { return FMath::Clamp(Mark / .22f, 0.f, 1.f); }
	bool MarkStrong() const { return bMarkStrong; }
	const TCHAR* Words() const { return WordLeft > 0.f ? *Word : TEXT(""); }
	/** How far shots stray now, for the crosshair: 0 not at all. */
	float Stray() const { return FMath::Lerp(Spec().Loose, Spec().Sure, Aim) * (1.f + .8f * Move + Bloom); }
	bool Ducked() const;
	bool Loading() const { return Reload > 0.f; }
	float Aimed() const { return Aim; }
	bool Sprinting() const { return Dash > .5f; }

private:
	/** The recorded movements by name, and what is known about them. */
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Rifle;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Slide;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Magazine;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UStaticMeshComponent> Carried;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USkeletalMeshComponent> Clothes;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UJadeSkirt> Skirt;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UJadeHair> Hair;
	/** Lying down she is as long as she is tall: this is what shots find then. */
	UPROPERTY() TObjectPtr<UCapsuleComponent> LowBody;
	UPROPERTY() TObjectPtr<AJadeCar> NearCar;
	UPROPERTY() TObjectPtr<AJadeCar> Car;
	UPROPERTY() TObjectPtr<UMaterialInterface> Hole;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Steps;
	UPROPERTY() TObjectPtr<USoundBase> Rattle;

	FJadeStride Stride;
	int32 View = 0;                 // 0 over the shoulder, 1 further back, 2 through her eyes
	float Shoulder = 1.f, ShoulderNow = 1.f, Phase = .23f, Dash = 0.f, Trot = 0.f, Aim = 0.f, Low = 0.f, Move = 0.f, Air = 0.f, AirTime = 0.f, Push = 0.f, Fall = 0.f, Clock = 0.f, Kick = 0.f, Cool = 0.f, Reload = 0.f, LastSpeed = 0.f, Seat = 0.f, Hot = 0.f, Between = 0.f;
	int32 Rounds[JadeArms::Count] = { 0, 30, 12, 0, 5, 0 }, Who = -1, Worn = 0;
	// what the hands are doing (JadeHands.cpp)
	EJadeGun Later() const { return Want == EJadeGun::Hose ? EJadeGun::None : Want; }   // what comes back into the hands afterwards; nobody takes the hose along
	EJadeGun Gun = EJadeGun::Rifle, Want = EJadeGun::Rifle, Before = EJadeGun::Rifle, Kept = EJadeGun::Rifle;
	EJadeAct Act = EJadeAct::None;
	float ActTime = 0.f, Drawn = 1.f, Slid = 9.f, Bloom = 0.f, Queued = 0.f, FistUp = 0.f, Guard = 0.f, MineBack = 0.f, FlashLeft = 0.f, Mark = 0.f, WordLeft = 0.f, Power = 6.f, Breath = 4.f, Unrest = 0.f;
	bool bLanded = false, bOpened = false, bShut = false, bPulled = false, bMarkStrong = false, bWasScoped = false;
	uint8 Acts = 0;
	float CtrlHeld = 0.f;
	bool bCtrlDone = true, bStayLow = false;               // Ctrl: a tap crouches and stays there, held down it goes onto the ground
	int32 Blow = 0, MineCount = 0;
	FString Word;
	float Flow = 0.f, FlowShown = -1.f, DressNear = 0.f;
	bool bDressing = false, bBagOff = false;
	bool bLeap = false, bHeadOff = false;
	int32 Cut = 0, Tint = 0;
	FJadeWish Wish;
	void Wishing(float Dt);
	void Resting(float Dt);
	bool Gaming(float Dt);
	void Unseen(bool bNow);
	void Rested(struct FJadePose& P) const;
	void SitCamera(FMinimalViewInfo& Out);
	void Groom();                                          // their own hair away and the new on, over whatever they wear
	FVector2D Way = FVector2D(1., 0.), Sway = FVector2D::ZeroVector, SwayRate = FVector2D::ZeroVector;
	FVector SeatFrom = FVector::ZeroVector, WasSpeed = FVector::ZeroVector, Eye = FVector::ZeroVector;
	FQuat SeatTurn = FQuat::Identity;
	float Fov = 74.f, Distance = 155.f, Side = 40.f, High = 5.f;

	UPROPERTY() TObjectPtr<AJadeSail> Sail;
	UPROPERTY() TObjectPtr<UAudioComponent> Wind;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Plank;
	UPROPERTY() TObjectPtr<UAudioComponent> Rolls;
	UPROPERTY() TObjectPtr<UAudioComponent> Grinds;
	TWeakObjectPtr<AActor> Park;
	TWeakObjectPtr<class AJadeMeadow> Lawn;
	bool bShowing = false;
	FVector ShowFrom = FVector::ZeroVector;
	float WatchYaw = 0.f;
	FJadeState Theirs;
	float Age = 0.f, Life = 100.f, Calm = 0.f, Down = 0.f, Sting = 0.f, Lie = 0.f;
	uint8 Fired = 0;
	bool bMate = false;

	FRotator Look() const;
	FVector Speeding() const { return Play.bLed ? Play.Speed : bGuest ? FVector(Theirs.Speed) : Deck.bOn ? Deck.Ride.V * 100. : Air2.Is != EJadeSky::None ? Air2.Speed : GetVelocity(); }
	bool Flying() const;
	void Follow(float Dt);
	void Flare();
	void SitIn(AJadeCar* Which, bool bAsMate);
	void Wounds(float Dt);
	const JadeMoves::FBody& Me() const { return JadeMoves::Bodies[FMath::Max(Who, 0)]; }
	bool Eyes() const { return View == 2 && !Lying() && Prone.Shown < .3f && Air2.Is == EJadeSky::None && !Play.Racket && !Deck.bOn && !bIndoors; }            // lying on the ground there is nothing to see through them
	void HeadOff(bool bOff);
	void Swing(float Dt);
	void Pieces(USkinnedMeshComponent* Of, const FString& Which, bool bShow) const;
	void Hands(float Dt);
	void Legs(float Dt);
	void Fire();
	void Weapons(APlayerController& PC, bool bTrigger, float Dt);
	void Hold(EJadeGun Which);
	void Do(EJadeAct What);
	void Land();
	void Acting(float Dt);
	void Clicks();
	void Eject();
	void Parts();
	void Marked(bool bStrong);
	float LoadTime() const;
	AJadeCharacter* InFront(float Reach) const;
	void Animate(float Dt);
	void Flight(float Dt);
	void Aloft(float Dt);
	void Sails(float Dt);
	void Soar(struct FJadePose& P) const;
	void Skate(float Dt);
	void SkateNews();
	void SkateWalls(const FVector& From);
	void SkateStand(float Dt);
	void SkateShown(float Dt);
	void SkateTell(FJadeState& S) const;
	void SkateCamera(float Dt, FMinimalViewInfo& Out);
	void Skated(struct FJadePose& P) const;
	void Bail(FJadeRide::EWhy Why);
	void Boards(float Dt);
	FJadeRide::FGround Paving(double X, double Y, double Z) const;
	void Crawl(float Dt, const FVector& Stick, bool bFast, bool bAim, float LookYaw);
	void CrawlShown(float Dt);
	void Pulling(float Dt, float Pace, float Across, float Swivel);
	void Lay(float Dt);
	void Flatten(float Dt);
	void Grovel(struct FJadePose& P) const;
	void Dust(int32 Many, float Strong) const;
	void Soil(float Dt);
	void Counted();
	TWeakObjectPtr<class AJadeMud> Mud;
	void Shrink(float HalfHeight);
	bool CanStand() const;
	void Racketing(float Dt);
	void Racketed(struct FJadePose& P) const;
	void SkyCamera(float Dt, FMinimalViewInfo& Out);
	void WatchCamera(const AJadeCharacter& Whom, float Dt, FMinimalViewInfo& Out);
	void Step(bool bLeft);
};
