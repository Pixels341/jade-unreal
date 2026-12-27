// The arcade "Neon Alley": the hall, its pool and air hockey tables, whoever plays there, and the camera that belongs to it.
// Places are written as in the browser game: a to the side, b out through the front, h up, in metres. As a vector: X is a, Y is b, Z is h.
#pragma once
#include "CoreMinimal.h"
#include "JadeHouse.h"
#include "JadePool.h"
#include "JadePuck.h"
#include "JadeArcade.generated.h"

class AJadeArcade;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FJadePose;
struct FMinimalViewInfo;

/** A camera whose moves begin and end softly, and that goes round what it looks at instead of cutting through it. */
struct FJadeLens
{
	/** What a game wishes for. When What changes a slow glide begins that grows into Quick. */
	struct FShot { FVector P = FVector::ZeroVector, T = FVector::ZeroVector; double Fov = 50., Quick = 14., Soft = 3.6, Blend = 1.1; int32 What = 0; bool bBody = true; };
	void Start(const FVector& P, const FVector& Way, double Fov, double Far);
	/** A knock, 0 to 1. */
	void Shake(double K) { Trauma = FMath::Min(1., FMath::Max(Trauma, K)); }
	/** The picture jumps closer by some degrees and comes back. */
	void Kick(double Degrees) { Punch = FMath::Clamp(Punch + Degrees, -9., 9.); }
	FShot Follow(const FShot& Wish, double Dt);
	void Stop() { bOn = false; Trauma = Punch = 0.; What = -1; Age = 0.; }
	double Age = 0.;
	bool bOn = false;
private:
	struct FSpring { double X = 0., V = 0.; void Set(double N) { X = N; V = 0.; } void To(double Goal, double W, double Dt) { const double E = FMath::Exp(-W * Dt), D = X - Goal, Q = (V + W * D) * Dt; V = (V - W * Q) * E; X = Goal + (D + Q) * E; } };
	FSpring X, Y, Z, Yaw, Up, R, Fov;
	double Trauma = 0., Punch = 0., Time = 0., Soft = 3.6, Blend = 1.1;
	int32 What = -1;
	void Put(const FVector& T, const FVector& P, double F);
};

/** What every table has in common: who plays, whose word counts, and the messages. */
class FJadeTable
{
public:
	virtual ~FJadeTable() = default;
	AJadeArcade* Hall = nullptr;
	int32 Number = 0, Mine = -1, Round = 0, First = 0;      // Mine: my side, -1 when I only look on
	double A = 0., B = 0., Time = 0.;
	bool bTwo = false, bUsed = false, bOver = false;
	FString Note;
	double Noted = -9.;

	virtual const TCHAR* Title() const = 0;
	/** What the hint on the screen says. */
	virtual const TCHAR* Asks(bool bJoin) const = 0;
	virtual void Prepare() = 0;
	virtual void Open() = 0;
	virtual void Idle() = 0;
	virtual void Step(double Dt) = 0;
	virtual void Turned(double Right, double Up) {}                                    // the mouse, in counts
	virtual void Press() {}
	virtual void Release() {}
	virtual void Look() {}
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) {}
	virtual void Hear(const FString& What, const TArray<float>& N) {}
	virtual void Tell() {}                                                              // how things stand, for those who came later
	virtual FJadeLens::FShot View(double Dt) = 0;
	/** Where somebody on this side stands, and which way they look (a and b). */
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const = 0;
	virtual FVector2D Way(int32 Side, const FVector2D& Is, const FVector2D& At) const { return At; }
	/** The first place, right after stepping up. */
	virtual FVector2D Place(int32 Side) const = 0;
	virtual void Pose(const class AJadeCharacter& Who, int32 Side, FJadePose& P) const = 0;

	/** I decide what happens on this side: my own, and the computer's while I am alone. */
	bool Rules(int32 Side) const { return Mine >= 0 && (!bTwo || Side == Mine); }
	bool Robot(int32 Side) const { return Mine >= 0 && !bTwo && Side != Mine; }
	FString Name(int32 Side) const;
	void Send(const TCHAR* What, TArray<float> N) const;
	void Fresh(int32 NewFirst, bool bTell);
	FVector At(double X, double Y, double H) const { return FVector(A + X, B + Y, H); }
	void Sound(const TCHAR* Which, double Power, double X, double Y) const;
	void Say(const FString& Text) { Note = Text; Noted = Time; }
};

class FJadePoolTable : public FJadeTable
{
public:
	virtual const TCHAR* Title() const override { return TEXT("Eight-ball pool"); }
	virtual const TCHAR* Asks(bool bJoin) const override { return bJoin ? TEXT("Join the game of pool") : TEXT("Play pool"); }
	virtual void Prepare() override;
	virtual void Open() override;
	virtual void Idle() override;
	virtual void Step(double Dt) override;
	virtual void Turned(double Right, double Up) override;
	virtual void Press() override;
	virtual void Release() override;
	virtual void Look() override { bTop = !bTop; }
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) override;
	virtual void Hear(const FString& What, const TArray<float>& N) override;
	virtual void Tell() override;
	virtual FJadeLens::FShot View(double Dt) override;
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const override;
	virtual FVector2D Way(int32 Side, const FVector2D& Is, const FVector2D& To) const override;
	virtual FVector2D Place(int32 Side) const override { return FVector2D(Side ? 1.80 : -1.80, Side ? -.55 : .55); }
	virtual void Pose(const class AJadeCharacter& Who, int32 Side, FJadePose& P) const override;

	bool My() const { return Mine >= 0 && S.Turn == Mine && !bRoll && S.Phase != JadePool::EPhase::Over; }
	bool Shoots(int32 Side) const { return !bOver && S.Turn == Side && ((!bRoll && S.Phase != JadePool::EPhase::Place) || (bRoll && Rolled < .6)); }

	JadePool::FTable T;
	JadePool::FState S;
	double Angle = 0., Side1 = 0., High = 0., Charge = -1., Wait = 0.;
	bool bRoll = false;

private:
	JadePool::FBalls Before, EndBalls;
	JadePool::FState EndState;
	JadePool::FShot Stroke, After;
	JadePool::FThink Mind;
	FVector2D AfterAt = FVector2D::ZeroVector, Focus = FVector2D::ZeroVector;
	double Rise = 1., Pull = 0., StrokeT = -1., Rolled = 9., Bit = 0., ShotAngle = 0., ThinkT = 0., ThinkFrom = 0., Many = 0., Due = 0., HeardAt = -9., Bright = 0., Late = 0.;
	double PlaceYaw = 1e9, Seen = -9., Watch = 1.;
	bool bTop = false, bFresh = true, bEnd = false, bOwn = false, bChanged = false, bThinks = false, bShot = false, bAfter = false;
	uint8 Greeted = 0;
	// what is seen
	TArray<UStaticMeshComponent*> Balls, Cues, Rays;
	UProceduralMeshComponent* Ring = nullptr;
	FQuat Turn[16];
	FVector2D Was[16];
	bool bWas[16] = {};
	float Fall[16] = {};
	FVector2D FallTo[16];
	TArray<int32> Tray;
	void Shoot(const JadePool::FShot& O, bool bTell);
	void Settled();
	void Toward();
	void Lay(double X, double Y);
	FVector2D Across(double Right, double Ahead) const;
	void Think(double Dt);
	void Noises();
	void Show(double Dt);
	void Cue(int32 Which, bool bSeen, const FVector2D& Tip, double Angle1, double Back, double Side2, double High2);
	void Lines(const JadePool::FSight* E, bool bGood);
	FVector2D Round2(const FVector2D& Is, const FVector2D& To) const;
	TArray<float> Lie(const JadePool::FBalls& Of) const;
	static bool Read(const TArray<float>& N, int32 From, JadePool::FBalls& Out);
	TArray<float> StateOf(const JadePool::FState& Of) const;
	static JadePool::FState ReadState(const TArray<float>& N, int32 From);
};

class FJadePuckTable : public FJadeTable
{
public:
	virtual const TCHAR* Title() const override { return TEXT("Air hockey"); }
	virtual const TCHAR* Asks(bool bJoin) const override { return bJoin ? TEXT("Join the game of air hockey") : TEXT("Play air hockey"); }
	virtual void Prepare() override;
	virtual void Open() override;
	virtual void Idle() override;
	virtual void Step(double Dt) override;
	virtual void Turned(double Right, double Up) override;
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) override;
	virtual void Hear(const FString& What, const TArray<float>& N) override;
	virtual void Tell() override;
	virtual FJadeLens::FShot View(double Dt) override;
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const override;
	virtual FVector2D Place(int32 Side) const override { return FVector2D(-Sign(Side) * (JadePuck::HX + .46), 0.); }
	virtual void Pose(const class AJadeCharacter& Who, int32 Side, FJadePose& P) const override;
	static double Sign(int32 Side) { return Side == 1 ? -1. : 1.; }

	JadePuck::FRink R;

private:
	JadePuck::FMind Mind;
	FVector2D Off = FVector2D::ZeroVector, Calm = FVector2D::ZeroVector;
	double Wait = 0., Due = 0., GoalAt = -9.;
	int32 GoalSide = 0, Next = 0;
	bool bDropped = true;
	FString Written;
	TArray<UStaticMeshComponent*> Mallets, Puck;
	void Goal(int32 Side);
	void Push(bool bOverTo);
	void Board(const FString& Says);
	void Show();
	bool Own() const { return Mine >= 0 && (!bTwo || R.Owner == Mine); }
};

UCLASS()
class JADESAMPLE_API AJadeArcade : public AJadeHouse
{
	GENERATED_BODY()

public:
	/** Sits.Where of the first side of the first table; two for each table. */
	static constexpr int32 First = 10;
	static constexpr int32 Tables = 4;
	static constexpr double Cloth = .94;
	static constexpr double Ice = .95;

	AJadeArcade();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	static AJadeArcade* Of(const UObject* World);
	static bool Here(uint8 Where) { return Where >= First && Where < First + 2 * Tables; }

	FJadeTable* TableOf(uint8 Where) const { return Here(Where) && All2.IsValidIndex((Where - First) / 2) ? All2[(Where - First) / 2].Get() : nullptr; }
	AJadeCharacter* At(int32 Table, int32 Side) const;
	/** The table in reach with a free side, or -1. Side: the free one. */
	int32 Free(const AJadeCharacter& Who, int32& Side) const;
	/** What E would do here, or nothing. */
	const TCHAR* Offers(const AJadeCharacter& Who) const;
	bool Use(AJadeCharacter& Who);
	void Leave(AJadeCharacter& Who);
	/** The next game at the same table, by either of the two. */
	void Again(FJadeTable& T);
	/** One picture of somebody at a table: the keys of the one who plays here, and where the body stands. */
	void Stand(AJadeCharacter& Who, float Dt);
	void Pose(const AJadeCharacter& Who, FJadePose& P) const;
	void Shoot(AJadeCharacter& Who, float Dt, FMinimalViewInfo& Out);
	void Hear(int32 From, const FString& What, const TArray<float>& N);
	FString Note() const;

	// for the tables
	UStaticMeshComponent* Thing(const FString& Model, const FLinearColor* Color = nullptr);
	UProceduralMeshComponent* Circle(double Radius, double Thick);
	void Slate(int32 Which, const TArray<TTuple<FString, FVector2D, float, FLinearColor>>& Words);
	/** Has to be said again in every picture: what nobody asks for fades away. Which: 0 air, 1 sliding, 2 rolling balls. */
	void Hum(int32 Which, double Level, const FVector& At, double Pitch = 1.);
	struct FPop { FString Text; FLinearColor Color; float Age = 0.f; bool bSmall = false; };
	void Pop(const FString& Text, const FLinearColor& Color, bool bSmall = false);
	TArray<FPop> Pops;
	FJadeLens Lens;

private:
	TArray<TUniquePtr<FJadeTable>> All2;
	UPROPERTY() TArray<TObjectPtr<class UTextureRenderTarget2D>> Slates;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Sheets;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Hums;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Mood;       // how the eye sees a dark hall full of neon
	float Wants[3] = {}, Loud[3] = {}, High[3] = { 1.f, 1.f, 1.f }, Far = 3.f, TellIn = 2.f;
};
