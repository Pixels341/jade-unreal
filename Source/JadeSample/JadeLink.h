// Two players. The computers talk directly to each other (WebRTC, JadeRtc.h). A public PeerJS server is used only to introduce them, as in the browser game:
// the host waits there under a 4-digit code, both tell each other how they can be reached, and leave it once they are connected.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "JadeLink.generated.h"

class AJadeCar;
class AJadeCharacter;
class FJadeRtc;
class IWebSocket;

/** What the other player sees of somebody, thirty times a second. */
struct FJadeState
{
	uint32 Count = 0;
	uint8 Person = 0, Outfit = 0, Flags = 0, Shots = 0, Colour = 0, CarFlags = 0;
	int8 Car = -1, Gas = 0, Steer = 0;
	FVector3f Feet = FVector3f::ZeroVector, Speed = FVector3f::ZeroVector, CarAt = FVector3f::ZeroVector, CarSpeed = FVector3f::ZeroVector;
	FQuat4f CarTurn = FQuat4f::Identity;
	float Yaw = 0.f, LookYaw = 0.f, LookPitch = 0.f;
	enum { Rifle = 1, Aim = 2, Duck = 4, Air = 8, Run = 16, Leap = 32, Reload = 64, Down = 128, Lamps = 1, Top = 2, Mate = 4, Hand = 8 };
	void Pass(FArchive& Ar);
};

UCLASS()
class JADESAMPLE_API UJadeLink : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Alone, Asking, Waiting, Joining, Meeting, Together };

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UJadeLink, STATGROUP_Tickables); }

	void Host();
	void Join(const FString& Digits);
	void Leave();

	EPhase Phase() const { return Now; }
	bool Together() const { return Now == EPhase::Together; }
	const FString& Code() const { return Digits4; }
	/** One line for the screen: what is going on, or why it ended. */
	const FString& Words() const { return Said; }
	int32 Ping() const { return FMath::RoundToInt(Delay * 1000.f); }
	AJadeCharacter* Other() const { return Them; }
	/** The person of the one who plays at this computer, on foot or in a car. */
	AJadeCharacter* Own() const;
	/** How often this player has put the other one down. */
	int32 Score() const { return Points; }

	bool Hosting() const { return bHost; }
	/** How loud something of the other player's is from where this player watches: 1 beside it, 0 beyond its reach. */
	static float Loud(const UWorld* World, const FVector& At, float Reach);

	/** Tells the other player something that must arrive. */
	void Tell(const FString& What, const TArray<float>& Numbers = {});

private:
	EPhase Now = EPhase::Alone;
	bool bHost = false, bLive = false, bAnswered = false;
	FString Digits4, Said, Id, Dst, Talk;             // Talk: the number of this conversation, so that nothing of an earlier one is taken
	int32 Tries = 0, Points = 0;
	float Since = 0.f, NextCars = 0.f, Beat = 0.f, NextState = 0.f, Quiet = 0.f, Delay = 0.f, NextPing = 0.f, Clock = 0.f;
	TSharedPtr<IWebSocket> Broker;
	TSharedPtr<FJadeRtc> Rtc;
	uint32 Sent = 0, Heard = 0;
	UPROPERTY() TObjectPtr<AJadeCharacter> Them;

	void Enter(const FString& Name);
	void Signal(const FString& Text);
	void Write(const TCHAR* Type, const TSharedRef<class FJsonObject>& What);
	void DropBroker();
	void End(const TCHAR* Why);
	/** No direct way was found: the host goes on waiting, the guest gives up. */
	void Broken();
	bool Open();
	void Hear();
	void Met();
	void Obey(const FString& What, const TArray<float>& Numbers);
	void Post(const FString& What, const TArray<float>& Numbers);
};
