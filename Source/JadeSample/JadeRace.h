// A race at the circuit: grid, lights, laps, places and times, for one to four players and up to seven computer drivers. The computer of whoever hosts thinks for those.
// The place is JadeTrack, the road and the drivers are JadeCourse, what stands on the screen is JadeRaceHud.cpp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeCourse.h"
#include "JadeLink.h"
#include "JadeRace.generated.h"

class AJadeCar;
class AJadeCharacter;
class AJadeTrack;
class USoundBase;

struct FJadeRules
{
	int32 Laps = 3, Crew = 5, Level = 1, Seed = 1;
	bool bNight = false;
	static constexpr int32 LapChoice[] = { 1, 2, 3, 5, 10 }, CrewChoice[] = { 0, 1, 3, 5, 7 };
	/** Only what a race may be: it can come from another computer. */
	void Clean();
	void Read();
	void Write() const;
};

UCLASS()
class JADESAMPLE_API AJadeRace : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Wait, Lights, Run, Done };
	struct FRacer
	{
		FString Name;
		int32 Seat = -1, Crew = -1;                      // one of the players, or one of the computer's
		TWeakObjectPtr<AJadeCar> Car;
		TWeakObjectPtr<AJadeCharacter> Body;
		FJadeLap Lap;
		FJadePilot Pilot;
		float Talent = .5f, Done = -1.f, Age = 0.f;
		TArray<float> Times;
		FJadeState Net;
		bool bHere = false;
		float Best() const { float B = 0.f; for (const float T : Times) if (B <= 0.f || T < B) B = T; return B; }
	};

	AJadeRace();
	static AJadeRace* Of(const UWorld* World);
	static AJadeRace* Open(UWorld& World, const FJadeRules& Rules, const TArray<float>& Told = {});
	void Leave(bool bTold = false);
	/** The same once more: everybody back to the grid. */
	void Again();
	/** Back onto the track, facing the right way. */
	void Rescue();

	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	void Hear(int32 From, const FString& What, const TArray<float>& N);
	void HearCars(FArchive& Ar);
	void TellCars(FArchive& Ar);
	/** What a player who comes in later has to know. */
	TArray<float> Tale() const;
	/** Nobody may drive yet. */
	bool Held() const { return Now == EPhase::Wait || Now == EPhase::Lights; }
	/** This computer thinks for the computer drivers. */
	bool Thinks() const;

	// for the screen
	EPhase Phase() const { return Now; }
	FJadeRules Rules;
	const FJadeCourse& Course() const;
	TArray<FRacer> All;
	const FRacer* Mine() const;
	/** The racers as they are placed right now. */
	TArray<const FRacer*> Order() const;
	float Clock = 0.f, After = 0.f, WordLeft = 0.f, Time = 0.f;
	FString Word;
	int32 Mood = 0;                                        // of the word: 1 good, -1 bad
	bool bFresh = false;                                   // the best lap in this car so far
	static FString Watch(float Seconds);
	/** The kinds of cars that can race, and which one this player drives. */
	static TArray<int32> Cars();
	static int32 Chosen();
	static void Choose(int32 Kind);
	static float Record(int32 Kind);

	/** For tests: a computer driver takes the player's wheel, and how things stand. */
	bool bAuto = false;
	FString Note() const;

private:
	struct FCrew { int32 Name = 0, Person = 0, Outfit = 0, Kind = 0, Colour = 0; float Talent = .5f; bool operator==(const FCrew& O) const { return Name == O.Name && Kind == O.Kind && Colour == O.Colour && Person == O.Person; } };
	UPROPERTY() TObjectPtr<AJadeTrack> Track;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	TWeakObjectPtr<AJadeCharacter> Player;
	TArray<FCrew> Crew;
	TArray<TWeakObjectPtr<AActor>> Lent;                 // the cars and drivers that belong to this race
	EPhase Now = EPhase::Wait;
	FVector Home = FVector::ZeroVector;
	float HomeYaw = 0.f, Starts = 0.f, Hold = 1.f, Patience = 0.f, NextThud = 0.f;
	int32 Lit = 0, Me = 0;
	bool bReady[UJadeLink::Seats] = {}, bLeaving = false, bThought = true;

	AJadeCharacter* Own() const { return Player.Get(); }
	FRacer* My();
	void Lineup();
	void Take(const TArray<float>& N);
	void Build();
	void Grid();
	void Friends();
	void Go();
	void Lights(float Dt);
	void Count(FRacer& R);
	void Finished();
	void Say(const FString& Text, float Seconds = 1.6f, int32 Kind = 0) { Word = Text; WordLeft = Seconds; Mood = Kind; }
	void Play(const TCHAR* Name, float Loud = 1.f);
	void Tell(const TCHAR* What, const TArray<float>& N = {}, int32 To = UJadeLink::All) const;
};
