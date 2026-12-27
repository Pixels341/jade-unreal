// The weapons and what they can do: the numbers of the browser game. Lengths in centimetres in the weapon's own frame (left, forward, up), measured from the middle of the grip.
#pragma once
#include "CoreMinimal.h"

/** Hose: the spray gun of the wash place, which is no weapon (JadeHose.h). */
enum class EJadeGun : uint8 { None, Rifle, Pistol, Knife, Sniper, Hose };
/** Something short that the whole upper body does. Plant: the claymore goes down; Left to Big: bare hands; Away, Stab: the knife; Bolt: after a shot of the sniper rifle. */
enum class EJadeAct : uint8 { None, Plant, Left, Right, Big, Away, Stab, Bolt };

struct FJadeGun
{
	const TCHAR *Name, *Kind;
	const TCHAR* Stem;              // what its movements are called
	const TCHAR* Model;             // and its models: Model, Model_slide, Model_mag
	const TCHAR* Sound;
	bool bAuto, bLong;
	float Rate;                     // seconds between two shots
	int32 Of;                       // rounds in a full magazine
	float Chest, Head, Legs;        // harm out of 100
	float Sure, Loose;              // how far shots stray: aimed, and from the hip
	float Load;                     // seconds
	float Climb, ClimbAimed;        // degrees that the view goes up with a shot
	float Jolt, JoltAimed;          // degrees of recoil in the arms
	float Back;                     // how far the slide or the bolt goes back
	FVector Muzzle, Port;
	float Zoom, EyesZoom;           // the angle of the picture while aiming
};

namespace JadeArms
{
	inline constexpr int32 Count = 6, Real = 5;           // Real: without the hose
	inline const FJadeGun Guns[Count] =
	{
		{ TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT(""), false, false, .4f, 0, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, FVector::ZeroVector, FVector::ZeroVector, 74.f, 84.f },
		{ TEXT("Goshawk"), TEXT("Rifle"), TEXT("rifle"), TEXT("Goshawk"), TEXT("Shot"), true, true, .095f, 30, 17.f, 46.f, 11.f, .0028f, .021f, 2.15f, .34f, .22f, 1.15f, .62f, 3.f, FVector(0., 47., 8.6), FVector(-1.7, 4.4, 8.7), 54.f, 52.f },
		{ TEXT("Nightjar"), TEXT("Pistol"), TEXT("pistol"), TEXT("Nightjar"), TEXT("Pistol"), false, false, .16f, 12, 24.f, 55.f, 15.f, .0035f, .016f, 1.65f, .75f, .50f, 3.4f, 2.6f, 3.6f, FVector(0., 15.5, 5.2), FVector(-1.4, 3.8, 6.3), 58.f, 60.f },
		{ TEXT("Talon"), TEXT("Knife"), TEXT("knife"), TEXT("Talon"), TEXT("Swish"), false, false, .52f, 0, 55.f, 130.f, 55.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, FVector::ZeroVector, FVector::ZeroVector, 70.f, 80.f },
		{ TEXT("Lanner"), TEXT("Sniper rifle"), TEXT("sniper"), TEXT("Lanner"), TEXT("Sniper"), false, true, 1.42f, 5, 88.f, 135.f, 52.f, .0002f, .060f, 2.7f, 2.4f, 1.5f, 5.f, 3.4f, 7.8f, FVector(0., 78., 8.6), FVector(-1.7, 4.2, 8.9), 50.f, 50.f },
		{ TEXT("Water hose"), TEXT("Hose"), TEXT("rifle"), TEXT("Hosegun"), TEXT("Swish"), false, true, .4f, 0, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, FVector(0., 43.2, 6.6), FVector::ZeroVector, 70.f, 80.f },
	};
	inline const FJadeGun& Of(EJadeGun Which) { return Guns[FMath::Min(static_cast<int32>(Which), Count - 1)]; }

	/** How long each act takes, and what it is called in the recorded movements. */
	inline float Long(EJadeAct A) { switch (A) { case EJadeAct::Plant: return 1.05f; case EJadeAct::Left: return .36f; case EJadeAct::Right: return .38f; case EJadeAct::Big: return .58f; case EJadeAct::Bolt: return 1.22f; case EJadeAct::None: return 0.f; default: return .52f; } }
	inline const TCHAR* Move(EJadeAct A) { switch (A) { case EJadeAct::Plant: return TEXT("plant"); case EJadeAct::Left: return TEXT("fist_left"); case EJadeAct::Right: return TEXT("fist_right"); case EJadeAct::Big: return TEXT("fist_big"); case EJadeAct::Away: return TEXT("knife_away"); case EJadeAct::Stab: return TEXT("knife_stab"); case EJadeAct::Bolt: return TEXT("sniper_bolt"); default: return TEXT(""); } }
	/** The moment, as a share of its time, when it reaches whoever stands there. */
	inline float Lands(EJadeAct A) { switch (A) { case EJadeAct::Plant: return .52f; case EJadeAct::Left: return .36f; case EJadeAct::Right: return .37f; case EJadeAct::Big: return .46f; default: return .42f; } }
}

/** What somebody has with them. Below 0: without end. */
struct FJadeArms
{
	int32 Spare = -1;                                     // rounds for the rifle besides what is in it
	int32 Also[JadeArms::Count] = { 0, -1, -1, -1, -1, 0 };  // rounds for the others
	uint8 Has = 0xFF;                                     // which weapons, one bit each
	int32 Mines = 2;
	float Spread = 1.f, Kick = 1.f, Load = 2.15f, Rate = .095f;   // what a game makes of the rifle
	int32& Rest(EJadeGun G) { return G == EJadeGun::Rifle ? Spare : Also[static_cast<int32>(G)]; }
	int32 Rest(EJadeGun G) const { return G == EJadeGun::Rifle ? Spare : Also[static_cast<int32>(G)]; }
	bool Got(EJadeGun G) const { return G == EJadeGun::None || (Has & (1 << static_cast<int32>(G))) != 0; }
};
