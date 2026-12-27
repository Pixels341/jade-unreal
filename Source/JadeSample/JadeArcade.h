// The arcade "Neon Alley": the hall, its pool and air hockey tables, the bowling lanes and the hoops, whoever plays there, and the camera that belongs to it.
// Places are written as in the browser game: a to the side, b out through the front, h up, in metres. As a vector: X is a, Y is b, Z is h.
#pragma once
#include "CoreMinimal.h"
#include "JadeBowl.h"
#include "JadeHoop.h"
#include "JadeHouse.h"
#include "JadePool.h"
#include "JadePuck.h"
#include "JadeArcade.generated.h"

/** How high the floor of the hall lies over the ground, metres. */
namespace JadeHall { constexpr double Floor = .15; }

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
	struct FShot { FVector P = FVector::ZeroVector, T = FVector::ZeroVector; double Fov = 50., Quick = 14., Soft = 3.6, Blend = 1.1; int32 What = 0; bool bBody = true, bHead = true, bCut = false; };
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
	/** Keys only some games know: 0 the computer as opponent, 1 another ball, 2 bumpers. */
	virtual void Tap(int32 Which) {}
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) {}
	virtual void Hear(const FString& What, const TArray<float>& N) {}
	virtual void Tell() {}                                                              // how things stand, for those who came later
	virtual FJadeLens::FShot View(double Dt) = 0;
	/** Where somebody on this side stands, and which way they look (a and b). */
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const = 0;
	virtual FVector2D Way(int32 Side, const FVector2D& Is, const FVector2D& At) const { return At; }
	/** The first place, right after stepping up; where one stands afterwards. */
	virtual FVector2D Enter(int32 Side, const FVector2D& Is) const { return Is; }
	virtual FVector2D Out(int32 Side, const FVector2D& Is) const { return Is; }
	/** 0 pool, 1 air hockey, 2 bowling, 3 hoops. */
	virtual int32 Kind() const = 0;
	/** How many metres somebody at this place is away from where one can step up, and which side is nearer. */
	virtual double Off(const FVector2D& Is) const { return FMath::Sqrt(FMath::Square(FMath::Max(0., FMath::Abs(Is.X) - 1.1)) + FMath::Square(FMath::Max(0., FMath::Abs(Is.Y) - .6))); }
	virtual int32 Nearer(const FVector2D& Is) const { return 0; }
	virtual double Pace() const { return 1.7; }
	/** They look where they walk, not always at the game. */
	virtual bool Turns() const { return false; }
	/** How much of the body belongs to the game's own pose. Left: metres to where they should stand. */
	virtual double Leans(int32 Side, double Left) const { return 1.; }
	/** The body moves exactly as the game says, as in a run-up. */
	virtual bool Held(int32 Side, FVector2D& At) const { return false; }
	virtual FString Words() const = 0;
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
	virtual FVector2D Enter(int32 Side, const FVector2D& Is) const override { return FMath::Abs(Is.X) < 1.50 && FMath::Abs(Is.Y) < .95 ? FVector2D(Is.X, Is.Y < 0. ? -.98 : .98) : Is; }
	virtual FVector2D Out(int32 Side, const FVector2D& Is) const override { return FMath::Abs(Is.X) < 1.60 && FMath::Abs(Is.Y) < 1.02 ? FVector2D(Is.X, Is.Y < 0. ? -1.06 : 1.06) : Is; }
	virtual int32 Kind() const override { return 0; }
	virtual double Pace() const override { return 2.6; }
	virtual bool Turns() const override { return true; }
	virtual double Leans(int32 Side, double Left) const override { return Shoots(Side) && Left < .12 && Wait <= 0. ? 1. : 0.; }
	virtual FString Words() const override;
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
	virtual FVector2D Enter(int32 Side, const FVector2D& Is) const override { return FVector2D(-Sign(Side) * (JadePuck::HX + .46), 0.); }
	virtual FVector2D Out(int32 Side, const FVector2D& Is) const override { return FVector2D((Is.X < 0. ? -1. : 1.) * (JadePuck::HX + .75), Is.Y); }
	virtual int32 Kind() const override { return 1; }
	virtual int32 Nearer(const FVector2D& Is) const override { return Is.X > 0. ? 1 : 0; }
	virtual FString Words() const override;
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

/** A bowling lane. Numbers inside are as in JadeBowl.h: x to the bowler's left, z down the lane from the foul line. */
class FJadeBowlTable : public FJadeTable
{
public:
	enum class EPhase : uint8 { Aim, Run, Roll, Clear };
	enum class EDid : uint8 { None, Strike, Spare, Gutter };
	enum class EShot : uint8 { Aim, Behind, Arc, Chase, Glide, Lead, Ride, Beside, Low, Inside, Top, Back, Intro, Face };

	virtual const TCHAR* Title() const override;
	virtual const TCHAR* Asks(bool bJoin) const override { return bJoin ? TEXT("Join the bowling") : TEXT("Bowl"); }
	virtual void Prepare() override;
	virtual void Open() override;
	virtual void Idle() override;
	virtual void Step(double Dt) override;
	virtual void Turned(double Right, double Up) override;
	virtual void Press() override;
	virtual void Release() override;
	virtual void Look() override { bTop = !bTop; }
	virtual void Tap(int32 Which) override;
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) override;
	virtual void Hear(const FString& What, const TArray<float>& N) override;
	virtual void Tell() override;
	virtual FJadeLens::FShot View(double Dt) override;
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const override;
	virtual int32 Kind() const override { return 2; }
	virtual double Off(const FVector2D& Is) const override { return FMath::Sqrt(FMath::Square(FMath::Max(0., FMath::Abs(Is.X) - .8)) + FMath::Square(FMath::Max3(0., .2 - Is.Y, Is.Y - 4.4))); }
	virtual FVector2D Out(int32 Side, const FVector2D& Is) const override { return FVector2D(Is.X, FMath::Max(Is.Y, 1.)); }
	virtual double Pace() const override { return 2.1; }
	virtual bool Turns() const override { return true; }
	virtual double Leans(int32 Side, double Left) const override;
	virtual bool Held(int32 Side, FVector2D& At) const override;
	virtual void Pose(const class AJadeCharacter& Who, int32 Side, FJadePose& P) const override;
	virtual FString Words() const override;

	bool My() const { return Mine >= 0 && Turn == Mine && Phase == EPhase::Aim && !bOver; }
	bool Pair() const { return bTwo || bCpu; }
	bool Again1() const { return Re.IsValid(); }
	int32 Which() const { return Number - 4; }

	TArray<int32> Rolls[2];
	JadeBowl::FLane L;
	JadeBowl::FThrow O;
	EPhase Phase = EPhase::Aim;
	int32 Turn = 0, Thrower = 0, Skin = 0;
	double X = -.10, Angle = 0., Spin1 = .5, Charge = -1., Wait = 0., T = 0.;
	bool bCpu = false, bBumpers = false;

private:
	struct FTake { EShot Run, Ball, Hit; };
	struct FRe { JadeBowl::FLane L; double Hit = 0., T = 0.; EShot Shot = EShot::Back; };
	TUniquePtr<FRe> Re;
	FTake Take = { EShot::Behind, EShot::Chase, EShot::Low };
	EDid Did = EDid::None, Mood = EDid::None, BoardWhat = EDid::None;
	EShot Shot = EShot::Aim;
	int32 Throws = 0, Before = JadeBowl::AllPins, End1 = -1, NextPins = JadeBowl::AllPins, Swept = 0, Tripped = 0;
	double Rise = 1., HeldFor = 0., Bit = 0., Slow = 0., Late = 0., Dry = 1., LastZ = 14.6, ShotAt = 0., Due = 0., FilmAt = -9., Drawn = -1., Machine = -1., Bring = -1.;
	bool bTop = false, bEnd = false, bStruck = true, bSlid = false, bSoon = false, bPast = false, bCut = false, bFacing = false, bChanged = true, bAll = false, bTaken = false, bFresh = true;
	FString FilmText, Written;
	int32 Slate = -1;
	TArray<UStaticMeshComponent*> Pins, Ball, Rest, Bar;
	TArray<UProceduralMeshComponent*> Dots, Rails;
	void Calmly();
	void Roll(JadeBowl::FThrow Of, bool bTell, int32 Look1);
	void Finish(int32 After);
	void Run(JadeBowl::FLane& Of, double Dt, double Go, bool bSlow);
	void Noises(JadeBowl::FLane& Of, bool bSlow);
	void Roar(const JadeBowl::FBall& Of, double Go, bool bSlow);
	void Ring(const TCHAR* Which, int32 Takes, double Power, double X1, double Z1, double Pitch = 1.) const;
	void Replay();
	void Rewatch(double Dt);
	void Board();
	void Show(double Dt);
	void Aimed();
	void Dress(int32 Look1);
	double Sway() const;
	double Speed() const { return 5.4 + 4. * (Charge > 0. ? Charge : .62); }
	static double Feet(double At);
	/** On which side of the lane the others wait. */
	double Hand() const { return Which() == 3 ? -1. : 1.; }
	static FVector Swing(double At);
	bool Star(FVector2D& Is) const;
	bool Acts(int32 Side) const { return (!bOver && !bEnd && Turn == Side) || (Phase != EPhase::Aim && Thrower == Side); }
	FVector On(double Right, double H, double Z) const { return FVector(A + Right, B - Z, AJadeArcadeFloor() + H); }
	static double AJadeArcadeFloor();
	FJadeLens::FShot Film(EShot N);
	FJadeLens::FShot Frame();
	int32 Row(const TArray<int32>& Of) const { int32 N = 0; for (int32 K = Of.Num() - 1; K >= 0 && Of[K] == 10; --K) ++N; return N; }
};

/** The two basketball machines: one for each side. */
class FJadeHoopTable : public FJadeTable
{
public:
	virtual const TCHAR* Title() const override { return TEXT("Hoops"); }
	virtual const TCHAR* Asks(bool bJoin) const override { return bJoin ? TEXT("Shoot hoops against each other") : TEXT("Shoot hoops"); }
	virtual void Prepare() override;
	virtual void Open() override;
	virtual void Idle() override;
	virtual void Step(double Dt) override;
	virtual void Turned(double Right, double Up) override;
	virtual void Press() override;
	virtual void Release() override;
	virtual void Keys(double Right, double Up, double Spin, double High, bool bFine, double Dt) override;
	virtual void Hear(const FString& What, const TArray<float>& N) override;
	virtual FJadeLens::FShot View(double Dt) override;
	virtual void Stand(int32 Side, const FVector2D& Is, FVector2D& At, FVector2D& Way) const override;
	virtual int32 Kind() const override { return 3; }
	virtual int32 Nearer(const FVector2D& Is) const override { return Is.Y < 0. ? 1 : 0; }
	virtual double Off(const FVector2D& Is) const override { return FMath::Sqrt(FMath::Square(FMath::Max3(0., -1.4 - Is.X, Is.X - .3)) + FMath::Square(FMath::Max(0., FMath::Abs(Is.Y) - 1.2))); }
	virtual FVector2D Out(int32 Side, const FVector2D& Is) const override { return FVector2D(-.65, Mid(Side)); }
	virtual void Pose(const class AJadeCharacter& Who, int32 Side, FJadePose& P) const override;
	virtual FString Words() const override;
	static double Mid(int32 K) { return K ? -.675 : .675; }

	JadeHoop::FRound R[2];
	double Charge = -1., Aside = 0., Wait = 0.;

private:
	double Rise = 1., ThrowT[2] = { 9., 9. }, Ended = 0., Late = 0., Turning = 0., Seen[2] = { -1., -1. };
	int32 Beat = 99, Slates1[2] = { -1, -1 };
	bool bRang = false, bWarm = false, bFinal[2] = {}, bTold = false;
	FString Written[2];
	TArray<UStaticMeshComponent*> Balls[2];
	// the nets: how long ago a ball went through or hit the ring, and how much the ring shines
	UProceduralMeshComponent* Nets[2] = {}; UProceduralMeshComponent* Rings[2] = {};
	double NetT[2] = { 9., 9. }, HitT[2] = { 9., 9. }, NetSide[2] = { 1., 1. }, Glow[2] = {};
	FLinearColor GlowOf[2];
	void Net(int32 K, double Dt);
	void Scored(int32 K, bool bHot, bool bClean);
	void Board(int32 K);
	void Show();
	bool Uses(int32 K) const;
	double Hold(int32 K) const;
	FVector Is1(int32 K, const FVector& P) const;
};

UCLASS()
class JADESAMPLE_API AJadeArcade : public AJadeHouse
{
	GENERATED_BODY()

public:
	/** Sits.Where of the first side of the first table; two for each table. */
	static constexpr int32 First = 10;
	static constexpr int32 Tables = 9;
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
	/** A picture the game draws itself. Each place: its middle, the way it faces, which way is up. Returns its number. */
	int32 Board(int32 Wide, int32 High, double W, double H, const TArray<TTuple<FVector, FVector, FVector>>& Places);
	void Slate(int32 Which, const TArray<TTuple<FString, FVector2D, float, FLinearColor>>& Words);
	void Draw(int32 Which, TFunctionRef<void(class UCanvas&, double, double)> How);
	/** Align: -1 begins at X, 0 around X, 1 ends at X. High: the height of the letters in points of the picture. */
	static void Word(class UCanvas& C, const FString& Text, double X, double Y, double High, const FLinearColor& Color, int32 Align = 0);
	/** A color as it has to be given to the canvas so that it arrives as it is meant. */
	static FLinearColor Ink(const FLinearColor& C);
	static void Box(class UCanvas& C, double X, double Y, double W, double H, const FLinearColor& Color);
	/** A smooth pipe along the hall, for the bumpers. */
	UProceduralMeshComponent* Pipe(double Radius, double Long);
	/** An empty shape in one color, for things a game bends by itself. */
	UProceduralMeshComponent* Bare(const FLinearColor& Color);
	/** Paper in all colors. */
	void Confetti(const FVector& At, int32 Many, double Wide);
	/** The best result on this computer so far; the new one is kept when it is better. */
	static int32 Record(const TCHAR* Key, int32 Value);
	/** Has to be said again in every picture: what nobody asks for fades away. Which: 0 air, 1 sliding, 2 rolling balls, 3 the ball on the lane, 4 in the gutter, 5 on its way back, 6 the machine. */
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
	static constexpr int32 Loops = 7;
	float Wants[Loops] = {}, Loud[Loops] = {}, High[Loops] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f }, Far = 3.f, TellIn = 2.f;
};
