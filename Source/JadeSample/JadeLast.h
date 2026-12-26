// Last Stop: waves of the dead in the underground station Harbor Street, for one to four. Everybody keeps their own points; the computer of whoever hosts thinks for
// the dead and says when a wave begins and ends. The place is JadeStation, the numbers and the horde are JadeHorde, what stands on the screen is JadeLastHud.cpp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeHorde.h"
#include "JadeLink.h"
#include "JadeLast.generated.h"

class AJadeCharacter;
class AJadeStation;
class UAnimSequence;
class UAudioComponent;
class UJadeAnim;
class UPointLightComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class USoundBase;
class USpotLightComponent;
class UStaticMeshComponent;

/** One of the three who come, with everything they can do. */
USTRUCT()
struct FJadeFace
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<USkeletalMesh> Shape;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clips;
};

/** A body that is lent to whoever of the dead is there. */
USTRUCT()
struct FJadeBody
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Mesh;
	int32 Face = 0, By = -1;
};

UCLASS()
class JADESAMPLE_API AJadeLast : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Wait, Wave, Pick, Done };
	struct FWord { FVector At = FVector::ZeroVector; FString Points, Words; float T = 9.f; bool bBig = false, bHead = false; };
	struct FLine { FString Text, More; float Left = 0.f; int32 Mood = 0; };      // Mood: 1 good, -1 bad

	AJadeLast();
	/** The game that is being played, if there is one. */
	static AJadeLast* Of(const UWorld* World);
	/** Goes down into the station. bTold: the host has said so. */
	static AJadeLast* Open(UWorld& World, int32 Level, bool bTold = false);
	/** Back up to the car park. */
	void Leave(bool bTold = false);

	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	/** The player's own rifle. True when one of the dead stood in the way, nearer than Reach. */
	bool Shot(const FVector& From, const FVector& Way, double Reach, bool bLastRound);
	/** The player's own person went down. */
	void Fell();
	/** What the upgrades make of a blow. */
	float Softer(float Harm) const { return Harm * (1.f - .15f * Score.Rank[JadeDead::Coat]); }
	void Hear(int32 From, const FString& What, const TArray<float>& N);
	void HearHorde(FArchive& Ar);
	void TellHorde(FArchive& Ar);
	bool Hosts() const;
	void Stand();
	/** For tests: how things stand, and the head of the nearest of the dead that can be seen. */
	FString Tale() const;
	bool Target(FVector& Head) const;

	// for the screen
	EPhase Phase() const { return Now; }
	FJadeScore Score;
	TArray<int32> Cards;
	int32 Wave = 0, Left = 0, FlareCount = 2, Zone = -1, Chosen = -1, Level = 1;
	int64 Best = 0;
	float Clock = 0.f, Over = 0.f, OverAll = 8.f, Rest = 0.f, ZoneLeft = 0.f, Bleed = 0.f;
	bool bOut = false, bLit = true, bRecord = false;
	FLine Big, Note, Streak, Wheel;
	FWord Words[16];
	TArray<FVector2f> Arcs;                              // where blows came from: degrees to the right of the eyes, and for how long already
	FString Offer;                                       // what E does here
	float Held = 0.f;                                    // how much of the 3.6 seconds a friend has been held up
	bool WheelReady() const { return Now == EPhase::Wave && !bSpin && Clock >= WheelAt && Score.Safe >= JadeDead::Stake; }
	FString ZoneName() const;
	/** Metres to the edge of the ring, and where it is: degrees to the right of the eyes. */
	bool ZoneWay(float& Far, float& Turned) const;
	/** What the others say about themselves, by seat. */
	struct FMate { int64 Points = 0; int32 Kills = 0; bool bOut = false, bHere = false, bPicked = false; };
	FMate Mates[UJadeLink::Seats];
	/** Somebody else who plays along. */
	AJadeCharacter* Mate(int32 Seat) const;

private:
	/** What is seen of one of the dead. */
	struct FShown
	{
		uint8 Id = 0, Kind = 0, Face = 0, Look = 0, State = 0;
		FVector2D At = FVector2D::ZeroVector, To = FVector2D::ZeroVector;
		double Yaw = 0., ToYaw = 0.;
		float T = 0.f, Speed = 0.f, Hp = 1.f, Size = 1.f, Hurt = 0.f, Phase = 0.f, Ease = 1.f, FromTime = 0.f, Age = 0.f;
		int32 Clip = -1, FromClip = -1, Body = -1;
		bool bSeen = true, bNew = true;
	};
	struct FDealt { uint8 Part = JadeDead::Body; float Far = 8.f; bool bLast = false; FVector At = FVector::ZeroVector; };
	struct FStick { FVector At, Speed; float T = 0.f, Burn = 10.f; int32 By = 0; bool bLies = false; };

	UPROPERTY() TObjectPtr<AJadeStation> Station;
	UPROPERTY() TArray<FJadeFace> Faces;
	UPROPERTY() TArray<FJadeBody> Bodies;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Glows;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Sticks;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USpotLightComponent> Beam;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USpotLightComponent> Wide;
	UPROPERTY() TObjectPtr<UAudioComponent> Hum;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	TWeakObjectPtr<AJadeCharacter> Player;

	FJadeHorde Horde;
	TMap<uint8, FShown> Shown;
	TMap<uint8, FDealt> Dealt;
	TArray<FStick> Flares;
	TSet<int32> Used;
	EPhase Now = EPhase::Wait;
	float Dim = 1.f, WheelAt = 0.f, SpinTime = 0.f, SpinNext = 0.f, Ending = 0.f, Opened = 0.f, ToldSum = 0.f, Beat = 0.f, Safe = 0.f, CardsGone = 0.f, GetReady = 0.f, Results = 0.f;
	int32 SpinAt = 0, SpinEnd = 0, NextWord = 0, Me = 0;
	bool bSpin = false, bSpinDone = false, bCharged = false, bReady = false, bLeaving = false, bSunOff = false;
	struct FMist { float Thick, Fall, Far; bool bVolume; FLinearColor Color; };
	TArray<FMist> Mist;                                  // the air up there, as it was

	AJadeCharacter* Own() const;
	bool Alive() const;
	bool Alive(int32 Seat) const;
	/** How many of the others play along. */
	int32 Along() const;
	void Everybody();
	void Dark(bool bOn);
	void Start();
	void Equip();
	void Spec();
	void Lead(float Dt);
	void Go(int32 N);
	void WaveOn(int32 N, int32 Total);
	void NextZone();
	void ClearWave();
	void CalmDown();
	void Pick(int32 Which);
	void Finish();
	void Save();
	void Down(uint8 Id, const FJadeHorde::FOut& How);
	void Ouch(float Harm, const FVector2D& Way);
	void Rise(float Health);
	void Keys(float Dt);
	void Bank();
	void Surge();
	void Turn();
	void Spinning(float Dt);
	void Throw();
	void Flare(const FVector& At, const FVector& Speed, int32 By);
	void Burn(float Dt);
	void Fill(bool bAll);
	bool Short() const;
	void Use(float Dt);
	void Take(uint8 Id, uint8 Kind, uint8 Face, uint8 Look, uint8 State, const FVector2D& At, double Yaw, float T, float Speed, float Hp, bool bExact);
	void Show(float Dt);
	void Pose(FShown& V, float Dt);
	void Dye(const FShown& V, USkeletalMeshComponent& M) const;
	void Lend(FShown& V);
	void Torch(float Dt);
	void Around(float Dt);
	void Pop(const FVector& At, const FJadeScore::FTaken& T, bool bBig, bool bHead);
	void Play(const TCHAR* Name, float Loud = 1.f, const FVector* At = nullptr, float Reach = 2600.f);
	void Send(const TCHAR* What, const TArray<float>& N = {}, int32 To = UJadeLink::All) const;
	FVector2D Here(const AJadeCharacter* Who) const;
};
