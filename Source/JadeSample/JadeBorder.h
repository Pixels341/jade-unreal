// Where the country ends, and where the water is too deep to walk or drive in. The measures are the browser game's (wide.js), in centimetres.
#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "JadeCourse.h"

namespace JadeBorder
{
	constexpr double X0 = -156500., X1 = 143500., Y0 = -135000., Y1 = 135000., Inside = 2200., Water = -150.;
	/** How far beyond what is allowed a place is; nothing up to 0. Deep: how much water there may be above the ground. A pier over deep water is ground. */
	inline double Beyond(const UWorld& World, const FVector& At, const FCollisionQueryParams& Query, double Deep)
	{
		if (FJadeCourse::Holds(At)) return -1000.;             // the circuit has its own barriers
		const double Edge = FMath::Max(FMath::Max(X0 - At.X, At.X - X1), FMath::Max(Y0 - At.Y, At.Y - Y1)) + Inside;
		if (Edge > 0.) return Edge;
		FHitResult Hit;
		const bool bGround = World.LineTraceSingleByChannel(Hit, At + FVector(0., 0., 60.), FVector(At.X, At.Y, -8000.), ECC_WorldStatic, Query);
		return (bGround ? Water - Hit.ImpactPoint.Z : 4000.) - Deep;
	}
}
