// A tennis match at the lake: you against the computer or against one other player. You run by yourself and only swing; when you swing says where the ball goes.
// The ball flies by itself on both computers (JadeRally). Whoever hits it tells the other one where and how, and the side it flies to says whether it was in and who gets the point.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeLink.h"
#include "JadeRally.h"
#include "JadeTennis.generated.h"

class AJadeCharacter;
class APlayerController;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;
struct FMinimalViewInfo;

/** Who against whom, for how long. Seat: the other player's, -1: the computer. Mine: 0 for whoever asked, they stand at the north end. */
struct FJadeMatch
{
	int32 Seat = -1, Length = 1, Level = 1, Mine = 0, First = 0;
	void Read();
	void Write() const;
};

/** How strong the computer is: how fast it runs and reacts, how far its swings are off in time, how near the lines it aims, how hard it hits, how cleverly it picks the open side, how well it sees a ball going out. */
struct FJadeForce { const TCHAR* Name; const TCHAR* About; double Run, Wait, Error, Aim, Power, Wit, Eye, Serve; };

UCLASS()
class JADESAMPLE_API AJadeTennis : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Set, Ready, Toss, Rally, Dead, Over };
	enum class EKind : uint8 { Me, Them, Computer };
	static const FJadeForce Forces[3];

	AJadeTennis();
	static AJadeTennis* Of(const UWorld* World);
	static AJadeTennis* Open(UWorld& World, const FJadeMatch& Match);
	void Leave(bool bTell = true);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	/** The camera behind the own end; the fence there is left out of the picture. */
	void Shoot(float Dt, FMinimalViewInfo& Out);

	// two players: one asks, the other one says yes or no
	struct FAsk { int32 Seat = -1, Length = 1; float Left = 0.f; };
	static FAsk Asked;
	static FAsk Asking;
	static void Ask(UWorld& World, int32 Seat, int32 Length);
	static void Answer(UWorld& World, bool bYes);
	static void Cancel(UWorld& World);
	static void Hear(UWorld& World, int32 From, const FString& What, const TArray<float>& N);
	static void Wait(UWorld& World, float Dt);

	// for the screen
	struct FWord { FString Text; FLinearColor Color; bool bSmall = false; float Age = 0.f; };
	TArray<FWord> Words;
	const FString& NameOf(int32 I) const { return All[I].Name; }
	int32 Mine() const { return Is.Mine; }
	FJadePoints Score;
	EPhase Phase() const { return Now; }
	FString Line() const;
	bool Serving() const { return Score.Server == Is.Mine; }
	/** The bar while the ball is in the air: how far it is, and where it is best to swing. False: there is none. */
	bool Meter(float& At, float& Good) const;
	/** For tests: the computer plays this side too; and how things stand. */
	bool bAuto = false;
	FString Note() const;
	FJadeMatch Is;

private:
	struct FHit { double In = 0., Side = 0., Deep = .3, Power = .5, Good = 1.; EJadeHow How = EJadeHow::Drive; EJadeStroke Stroke = EJadeStroke::Fore; bool bServe = false, bLow = false; };
	struct FSomebody
	{
		int32 Index = 0, Side = -1;
		EKind Kind = EKind::Me;
		FString Name;
		TWeakObjectPtr<AJadeCharacter> Body;
		FVector P = FVector::ZeroVector, V = FVector::ZeroVector, At = FVector::ZeroVector;
		double Face = 0.;
		FJadeMeet Plan;
		FHit Hit;
		bool bPlan = false, bLeave = false, bHit = false, bAt = false, bToss = false, bFree = false;
		double PlanAt = 0., Due = 0., Again = 0., Miss = 0., Ran = 0., TossT = 0., TossF = 0., Best = 1., Off = 0.;
		const TCHAR* Word = TEXT("");
		void Clear() { bPlan = bLeave = bHit = bAt = bToss = bFree = false; Due = Again = 0.; }
	};
	struct FLater { double At; FString Text; FLinearColor Color; bool bSmall = false; int32 Sound = 0; };
	FSomebody All[2];
	TArray<FLater> Later;
	FJadeBall Ball;
	FJadeRally Rally;
	TArray<FJadeWayPoint> Coming;
	EPhase Now = EPhase::Set;
	double Clock = 0., Hold = 0., Debt = 0., Ended = 0.;
	int32 Faults = 0, Speed = 0, View = 0;
	FString Shown;
	bool bLeaving = false, bCalm = true, bSeenOnce = false;
	double Flicked = -9., AskedOut = -9.;
	struct FMouse { double T; FVector2D D; };
	TArray<FMouse> Moves;
	FVector Slip = FVector::ZeroVector, From = FVector::ZeroVector, Onto = FVector::ZeroVector, Trail = FVector::ZeroVector, Home = FVector::ZeroVector;
	double Wide = 75.;
	float HomeYaw = 0.f;
	TWeakObjectPtr<AJadeCharacter> Player;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Felt;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Marks[4];      // shadow, closing ring, inner ring, where it comes down
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paints[4];
	UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Texts;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Plates;

	FSomebody& Me() { return All[Is.Mine]; }
	const FSomebody& Me() const { return All[Is.Mine]; }
	FSomebody& Server() { return All[Score.Server]; }
	const FJadeForce& Force() const { return Forces[Is.Level]; }
	bool Thinks(const FSomebody& P) const { return P.Kind == EKind::Computer || (P.Kind == EKind::Me && bAuto); }
	bool Two() const { return Is.Seat >= 0; }
	double Runs(const FSomebody& P) const { return P.Kind == EKind::Computer ? Force().Run : 3.7; }
	double Waits(const FSomebody& P) const { return P.Kind == EKind::Computer ? Force().Wait : .22; }
	FVector Place(const FSomebody& P) const;
	void Next();
	void Fresh(int32 First);
	void Rematch();
	void Keys(APlayerController& PC, float Dt);
	void Press(EJadeHow How, double Force1 = .6, bool bFlick = false);
	void Swing(FSomebody& P, EJadeHow How, double Force1);
	void MeetServe(FSomebody& P, double Side, double Power, double Good);
	void Release(FSomebody& P);
	void Flow(double Dt);
	void Fly();
	void Strike(FSomebody& P);
	void Gone(FSomebody& P, EJadeHow How, double Power);
	void Decide(int32 To, FJadeRally::EWhy Why);
	void Settle(int32 To, FJadeRally::EWhy Why, int32 Won);
	void Arrange(FSomebody& P);
	void Move(FSomebody& P, float Dt);
	void Pose(FSomebody& P);
	void Draw(float Dt);
	void Board();
	void Call(const FString& Text, const FLinearColor& Color, bool bSmall = false, double After = 0., int32 Sound = 0);
	void Play(const TCHAR* Name, double Power, const FVector& At) const;
	void Tell(const TCHAR* What, const TArray<float>& N = {}) const;
	void Listen(const FString& What, const TArray<float>& N);
	/** What stands on the server's side now: a toss, a ball in the hand. */
	bool Held() const { const FSomebody& S = All[Score.Server]; return Now == EPhase::Set || Now == EPhase::Ready || (Now == EPhase::Toss && !S.bFree); }
};
