// Up to four players. The computers talk directly to each other (WebRTC, JadeRtc.h): each guest with the host, and the host passes on what is meant for the others.
// A public PeerJS server is used only to introduce them, as in the browser game: the host waits there under a 4-digit code until everybody is there.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "JadeLink.generated.h"

class AJadeCar;
class AJadeCharacter;
class FJadeRtc;
class IWebSocket;

/** What the others see of somebody, thirty times a second. */
struct FJadeState
{
	uint32 Count = 0;
	uint8 Person = 0, Outfit = 0, Flags = 0, Shots = 0, Colour = 0, CarFlags = 0, Gun = 0, Act = 0, Acts = 0, Hair = 0, Shade = 0;
	int8 Car = -1, Gas = 0, Steer = 0, Bend[3] = {};
	int8 Roll = 0;                                                         // on the ground: how far she has rolled, half a turn is 127
	uint8 Skate = 0;                                                       // on a skateboard: 1, 2 in the air, then how many flips so far and which kind the last was; CarTurn is how she stands, Body the parts of it
	int8 Body[9] = {};
	uint8 Rest = 0;                                                        // sitting: which seat, and 128 while the scissors are at work
	uint8 Spray = 0;                                                       // with the water hose: 1 a stream, up to 101 a wide spray; Hit is where to
	uint8 Low = 0, Sky = 0, Racket = 0, Strokes = 0, Moves = 0, Has = 0;            // with a racket: which one, how many strokes so far, which stroke, what else (JadePlay.h)
	float Until = 0.f, Toss = 0.f, High = 0.f;
	FVector3f Hit = FVector3f::ZeroVector;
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
	/** Players in one game. The host has seat 0, the guests 1 to 3. */
	static constexpr int32 Seats = 4;
	static constexpr int32 All = 255;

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
	/** Somebody else can still come in with the code. */
	bool Open() const { return bHost && bLive && Broker && Peers.Num() < Seats - 1; }
	/** One line for the screen: what is going on, or why it ended. */
	const FString& Words() const { return Said; }
	/** To the host, or from the host to the slowest guest. */
	int32 Ping() const;
	int32 Seat() const { return Mine; }
	/** The one on that seat, if somebody else sits there; without a number the first one of the others. */
	AJadeCharacter* Other(int32 Which = -1) const;
	int32 Others() const;
	int32 SeatOf(const AJadeCharacter* Who) const;
	/** The person of the one who plays at this computer, on foot or in a car. */
	AJadeCharacter* Own() const;
	/** How often this player has put somebody down. */
	int32 Score() const { return Points; }

	bool Hosting() const { return bHost; }
	/** How loud something of another player's is from where this player watches: 1 beside it, 0 beyond its reach. */
	static float Loud(const UWorld* World, const FVector& At, float Reach);

	/** Tells the others, or one of them, something that must arrive. */
	void Tell(const FString& What, const TArray<float>& Numbers = {}, int32 To = All);

private:
	/** One of the direct lines: the host has one to every guest, a guest only the one to the host. */
	struct FPeer
	{
		int32 Seat = 0;
		FString Dst, Talk;                                // Talk: the number of this conversation, so that nothing of an earlier one is taken
		TSharedPtr<FJadeRtc> Rtc;
		bool bMet = false, bAnswered = false;
		float Since = 0.f, Quiet = 0.f, Delay = 0.f;
	};

	EPhase Now = EPhase::Alone;
	bool bHost = false, bLive = false;
	FString Digits4, Said, Id;
	int32 Tries = 0, Points = 0, Mine = 0;
	float Away[Seats] = {};                              // until when nothing late of somebody who left is listened to
	float Since = 0.f, NextCars = 0.f, Beat = 0.f, NextState = 0.f, NextHorde = 0.f, NextRace = 0.f, NextFight = 0.f, NextPing = 0.f, Clock = 0.f;
	TSharedPtr<IWebSocket> Broker;
	TArray<TSharedPtr<FPeer>> Peers;
	uint32 Sent = 0, Heard[Seats] = {}, HordeSent = 0, HordeHeard = 0, RaceSent = 0, RaceHeard = 0, FightSent = 0, FightHeard = 0;
	UPROPERTY() TObjectPtr<AJadeCharacter> Them[Seats];

	void Enter(const FString& Name);
	void Signal(const FString& Text);
	void Write(const FPeer& P, const TCHAR* Type, const TSharedRef<class FJsonObject>& What);
	void DropBroker();
	void End(const TCHAR* Why);
	/** Somebody is gone: for the host only that one, for a guest the game for all of them. */
	void Lose(const TSharedPtr<FPeer>& P, const TCHAR* Why);
	void Gone(int32 Which);
	TSharedPtr<FPeer> Line();
	void Hear(const TSharedPtr<FPeer>& P);
	void Quick(FPeer& P, const TArray<uint8>& Data);
	void Sure(const TSharedPtr<FPeer>& P, const TArray<uint8>& Data);
	/** Somebody else is there from now on. */
	void Come(int32 Which);
	void Obey(int32 From, const FString& What, const TArray<float>& Numbers);
	static void Post(const FPeer& P, int32 From, int32 To, const FString& What, const TArray<float>& Numbers);
};
