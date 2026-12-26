// Battle royale: out of the plane with a parachute and a knife, find weapons, stay inside the zone that gets smaller, and be the last one standing.
// One to four players and up to eleven computer opponents, everybody for themselves. The computer of whoever hosts thinks for the opponents and decides who gets a thing.
// The opponents' heads are JadeBot, what lies about is JadeLoot, plane and parachutes are JadeSail, what stands on the screen is JadeBattleHud.cpp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeArms.h"
#include "JadeGround.h"
#include "JadeLink.h"
#include "JadeSail.h"
#include "JadeBattle.generated.h"

class AJadeCharacter;
class AJadeLoot;
class FJadeBot;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;

struct FJadeFight
{
	int32 Crew = 9, Level = 1, Seed = 1;
	bool bNight = false, bVoice = true;
	static constexpr int32 CrewChoice[] = { 3, 5, 7, 9, 11 };
	/** Only what a battle may be: it can come from another computer. */
	void Clean();
	void Read();
	void Write() const;
	static int32 Wins();
	static int32 Best();
};

UCLASS()
class JADESAMPLE_API AJadeBattle : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Wait, Run, Done };
	/** How somebody was knocked out. */
	enum EHow : int32 { Shot, Knife, Blast, Fists, Zone };
	/** Everybody who takes part. Numbers 0 to 3 are the players' seats, from 10 on the computer's. */
	struct FOne
	{
		int32 Id = 0, Name = 0, Person = 0, Outfit = 0, Kills = 0;
		TWeakObjectPtr<AJadeCharacter> Body;
		TSharedPtr<FJadeBot> Bot;                         // only where somebody thinks for them
		FJadeDesign Sail;
		FVector2D Spot = FVector2D::ZeroVector;           // where they mean to land
		float Jumps = 0.f, Out = -1.f, Age = 0.f, Flown = -1.f;
		bool bAlive = true, bGone = false;
		FJadeState Net;
	};
	/** Somebody whom the computer's can see and shoot at. */
	struct FTarget { int32 Id = 0; FVector Feet = FVector::ZeroVector, Speed = FVector::ZeroVector; float Tall = 168.f, Loud = 0.f; };
	struct FRing { FVector2D At = FVector2D::ZeroVector; float R = 0.f, From = 0.f, To = 0.f; };
	struct FNow { FVector2D At = FVector2D::ZeroVector, NextAt = FVector2D::ZeroVector; float R = 0.f, NextR = 0.f, Left = 0.f; int32 Step = 0; bool bMoving = false, bLast = false; };
	struct FBig { FString Text, Under; FLinearColor Color; float Age = 0.f, Long = 1.6f; };
	struct FNumber { FVector At; FString Text; FLinearColor Color; float Age = 0.f, Size = 1.f; };

	AJadeBattle();
	static AJadeBattle* Of(const UWorld* World);
	static AJadeBattle* Open(UWorld& World, const FJadeFight& Rules, const TArray<float>& Told = {});
	void Leave(bool bTold = false);
	void Again();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	void Hear(int32 From, const FString& What, const TArray<float>& N);
	void HearBots(FArchive& Ar);
	void TellBots(FArchive& Ar);
	bool Thinks() const;

	// ---- what the player does
	/** This player has hit somebody. True if it was one of the computer's: then there is nothing more to do. */
	bool Hit(AJadeCharacter& Whom, float Much, const FVector& Way, int32 How, bool bGood, const FVector& At);
	/** This player has been hit. */
	void Felt(float Much);
	void Fell(int32 By);
	/** What E would take. */
	int32 Reaches() const { return InReach; }
	void Take();
	/** Whom this player watches after being knocked out. */
	AJadeCharacter* Watching() const;
	void Watch(int32 Way);

	// ---- for the computer's
	const FJadeGround& Ground() const { return Floor; }
	const TArray<FTarget>& Targets() const { return Seen; }
	const FTarget* Target(int32 Id) const { return Seen.FindByPredicate([Id](const FTarget& T) { return T.Id == Id; }); }
	bool Sees(const FVector& From, const FVector& To) const;
	bool Inside(const FVector2D& P) const { return FVector2D::DistSquared(P, Ring.At) < FMath::Square(Ring.R); }
	void Shoots(FJadeBot& Bot, const FVector& From, const FVector& Way);
	void Stabs(FJadeBot& Bot, int32 Id);
	void Took(FJadeBot& Bot, int32 Item);
	void Heard(const FVector& At, int32 Who, float Reach = 7500.f);
	/** Somebody of the computer's jumps out of the plane now. */
	FVector Hatch() const;
	FVector Flying() const { return FVector(Along * 2700., 0.); }
	const FNow& Zone1() const { return Ring; }
	AJadeLoot* Things() const { return Loot; }

	// ---- for the screen
	EPhase Phase() const { return Now; }
	FJadeFight Rules;
	TArray<FOne> All;
	const FOne* One(int32 Id) const { return All.FindByPredicate([Id](const FOne& O) { return O.Id == Id; }); }
	FString NameOf(int32 Id) const;
	int32 Left() const;
	const FOne* Mine() const { return One(Me); }
	bool InAir(const FOne& O) const;
	TArray<const FOne*> Order() const;
	float Clock = 0.f, After = 0.f, Combo = 0.f, Outside = 0.f, Tip = 0.f, Safe = 0.f;
	int32 Winner = -1;
	int32 Score = 0, Shown = 0, Row1 = 0, Place = 0, Top = 0;
	TArray<FBig> Big;
	TArray<FNumber> Numbers;
	struct FNews { FString Text; FLinearColor Color; float Age = 0.f; };
	TArray<FNews> News;
	bool Ramp() const { return Clock > OpensAt; }
	FString Note() const;
	/** For tests: a computer opponent's head for the player. */
	void Quick(float To) { Clock = FMath::Max(Clock, To); }

private:
	UPROPERTY() TObjectPtr<AJadePlane> Plane;
	UPROPERTY() TObjectPtr<AJadeLoot> Loot;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Wall;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Bales;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Picture;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Net;
	UPROPERTY() TObjectPtr<UAudioComponent> Voice;
	TWeakObjectPtr<AJadeCharacter> Player;
	FJadeGround Floor;
	TArray<FTarget> Seen;
	TArray<const AActor*> Bodies;
	TArray<FRing> Rings;
	TArray<float> Lying;                                  // what the host has said lies about
	FNow Ring;
	EPhase Now = EPhase::Wait;
	FVector Home = FVector::ZeroVector;
	FVector2D Along = FVector2D(1., 0.), Line = FVector2D::ZeroVector;
	float HomeYaw = 0.f, Height = 20000.f, Burn = 0.f, Patience = 0.f, Sun = 0.f, SunWarm = 6500.f, Above = 1.f, OpensAt = 5.4f, LastAt = 18.9f, NextBeat = 0.f, Time = 0.f, WallR = -1.f;
	int32 LastHow = 0, Me = 0, Mask = 1, InReach = -1, SaidStep = -1, Few = 99, Knocked = 0, Seat = 0, Looks = -1, Record = 0;
	bool bReady[UJadeLink::Seats] = {}, bLeaving = false, bDark = false, bRamp = false, bSaidOut = false, bAllDown = false, bLow = false, bOver = false;
	// the announcer
	struct FCall { int32 Line = -1, Rank = 0; float From = 0.f, Until = 0.f; };
	FCall Next;
	float VoiceEnds = 0.f, SaidAt[24] = {};
	int32 VoiceRank = 0, LastSaid[24] = {};

	AJadeCharacter* Own() const { return Player.Get(); }
	FOne* My(int32 Id) { return All.FindByPredicate([Id](const FOne& O) { return O.Id == Id; }); }
	void Lineup();
	void Draft();
	TArray<float> Tale() const;
	void Read(const TArray<float>& N);
	void Cover();
	void Build();
	void Clear();
	void Start();
	void Dark(bool bOn);
	void Rule(float Dt);
	void Air(float Dt);
	void Bots(float Dt);
	void Near(float Dt);
	void Harm(int32 Id, int32 By, float Much, const FVector& Way, int32 How);
	void Down(int32 Id, int32 By, int32 How, bool bTold);
	void Gain(int32 Points, const FVector* At = nullptr);
	void Got(int32 Item);
	void Check();
	void Won(int32 Id);
	void Close();
	void Draw(float Dt);
	void Call(const TCHAR* What, float Later = 0.f);
	void Speak(int32 Line, int32 Rank);
	void Shout(const FString& Text, const FString& Under, const FLinearColor& Color, float Seconds = 1.6f) { Big.Add({ Text, Under, Color, 0.f, Seconds }); if (Big.Num() > 4) Big.RemoveAt(0); }
	void Report(const FString& Text, const FLinearColor& Color) { News.Insert({ Text, Color }, 0); if (News.Num() > 5) News.SetNum(5); }
	void Tell(const TCHAR* What, const TArray<float>& N = {}, int32 To = UJadeLink::All) const;
	FVector Way1(float T) const { return FVector(Line + Along * (-34500. + 2700. * T), Height); }
};
