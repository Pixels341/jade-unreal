// The skateboard: how it rolls, pushes, carves, goes up the curve of a ramp and into the air, jumps, turns under the feet, slides along rails, and throws one off.
// Pure sums, the same as in the browser game: metres, X and Y along the ground, Z up. A heading of 0 looks along +Y and grows towards +X, which is to the left.
#pragma once
#include "CoreMinimal.h"

enum class EJadeFlip : uint8 { None, Kick, Shove, Tre };

/** The skate park beside the first road: only its shape. */
namespace JadePark
{
	inline constexpr double X = 25.5, Y = -74., Top = .88, Deck = 1.7;
	inline const FVector2D Half(12.5, 22.);
	inline bool Inside(double PX, double PY, double More = 0.) { return FMath::Abs(PX - X) < Half.X + More && FMath::Abs(PY - Y) < Half.Y + More; }
	/** Height over its plate, and how it rises along A (south, +Y) and B (east, +X). */
	FVector Shape(double A, double B);
}

struct FJadeRide
{
	enum class EMode : uint8 { Ground, Air, Grind, Down };
	enum class EWhat : uint8 { Push, Pop, Lip, Launch, Flip, Caught, Grind, Ungrind, Land, Bump, Fall };
	enum class EWhy : uint8 { Wall, Flip, Side, Hard };
	struct FGround { double Z = 0.; FVector N = FVector::UpVector; float Soft = 0.f; };        // Soft: 0 smooth, 1 grass, 2 mud
	struct FIn { bool bPush = false, bFast = false, bBrake = false, bCrouch = false, bGrab = false; float Turn = 0.f, Pop = -1.f; EJadeFlip Flip = EJadeFlip::None; };   // Turn: 1 left, -1 right. Pop: 0 to 1 once, below 0 not
	struct FNews { EWhat What; const TCHAR* Name = TEXT(""); EJadeFlip Flip = EJadeFlip::None; EWhy Why = EWhy::Wall; float Air = 0.f, Spun = 0.f, Held = 0.f, Into = 0.f, High = 0.f, Fast = 0.f; };
	struct FRail { FVector A, B, D; double L = 0.; bool bCoping = false; const TCHAR* Name; };
	using FAsk = TFunctionRef<FGround(double, double, double)>;

	FVector P = FVector::ZeroVector, V = FVector::ZeroVector, N = FVector::UpVector, F = FVector::YAxisVector;
	double S = 0.;
	EMode Mode = EMode::Ground;
	float Stance = 1.f, Lead = 1.f, Kick = 0.f, TurnV = 0.f, Grab = 0.f, Soft = 0.f, Air = 0.f, FlipT = 0.f, Rode = 0.f;
	EJadeFlip Flip = EJadeFlip::None;
	bool bKicking = false, bVert = false;
	TArray<FNews> News;

	static const TArray<FRail>& Rails();
	static float FlipLong(EJadeFlip K) { return K == EJadeFlip::Kick ? .46f : K == EJadeFlip::Shove ? .42f : .58f; }
	static const TCHAR* FlipName(EJadeFlip K) { return K == EJadeFlip::Kick ? TEXT("Kickflip") : K == EJadeFlip::Shove ? TEXT("Shove-it") : TEXT("360 flip"); }
	static float FlipPoints(EJadeFlip K) { return K == EJadeFlip::Kick ? 300.f : K == EJadeFlip::Shove ? 200.f : 700.f; }

	void Start(const FVector& At, double Yaw, double Speed, FAsk Ask);
	void Step(float Dt, const FIn& I, FAsk Ask);
	/** Against something: slowly it stops, fast one falls. Out: away from it. */
	void Bump(const FVector& Out, double Fast);
	double Yaw() const { return FMath::Atan2(F.X, F.Y); }
	double Speed() const { return Mode == EMode::Ground ? S : V.Size(); }
	/** How the board stands: forward is +Y, to the left +X. */
	FQuat Frame() const { return FRotationMatrix::MakeFromZY(N, F * Stance).ToQuat(); }

private:
	float Held = 0.f, Since = 9.f;
	double Spun = 0., Top = 0., From = 0., VertTurn = 0., At = 0., Sink = 0., Across = 0., Way = 1.;
	int32 Rail = -1, Left = -1;
	void Flat();
	void Switch();
	void Roll(float Dt, const FIn& I, FAsk Ask);
	void Leap(const FIn& I, bool bFree);
	void Jump(float C);
	void Fly(float Dt, const FIn& I, FAsk Ask);
	void Land(const FGround& G);
	bool Catch();
	void Slide(float Dt, const FIn& I);
	void Fall(EWhy Why, const FVector& Along);
	void Say(EWhat What) { FNews& One = News.AddDefaulted_GetRef(); One.What = What; }
};

/** Points for a row of tricks: they count together until one simply rolls again; every new one makes all of them worth more. */
struct FJadeCombo
{
	TArray<FString> List;
	int32 Points = 0, Best = 0;
	float Idle = 0.f;
	void Clear() { List.Reset(); Points = 0; Idle = 0.f; }
	void Add(const FString& Name, float Much) { List.Add(Name); Points += FMath::RoundToInt(Much); Idle = 0.f; }
	int32 Many() const { return TSet<FString>(List).Num(); }
	int32 Worth() const { return Points * FMath::Max(1, Many()); }
	/** On the ground: after a moment the row is over. Gives what it was worth, or 0. */
	int32 Rest(float Dt) { if (List.IsEmpty() || (Idle += Dt) < .55f) return 0; const int32 W = Worth(); Clear(); return W; }
	/** What a flight was worth. */
	void Flight(const FJadeRide::FNews& E, bool bLip);
};

/** Everything about somebody on a skateboard, besides the sums. */
struct FJadeSkate
{
	bool bOn = false;
	FJadeRide Ride;
	FJadeCombo Combo;
	// how the body stands, all eased
	float Crouch = .3f, Push = 0.f, Kick = 0.f, Lean = 0.f, Air = 0.f, Tuck = 0.f, Slide = 0.f, Grab = 0.f, Up = 0.f, Bump = 0.f, Dir = 1.f;
	FQuat Frame = FQuat::Identity;
	// the keys
	bool bCrouch = false;
	float Charge = 0.f, Pop = -1.f, Q = 0.f, E = 0.f, Late = 0.f, Looked = 9.f;
	bool bLip = false;
	// what is written on the screen
	FString Says, More;
	float SaysLeft = 0.f;
	bool bBad = false;
	// falling off, and the board that rolls on alone
	float Lying = 0.f, Loose = -1.f, JointWait = 0.f, HitWait = 0.f;
	FJadeRide Alone;
	int32 Joint = MIN_int32;
	FVector Watch = FVector::ZeroVector;
	uint8 Flips = 0, Kind = 0;                             // how many so far, and which one the last was
};
