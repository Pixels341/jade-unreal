// Written by Tools/from-game/measures.mjs: the recorded tennis strokes. High: where a serve is met, Eyes: how high somebody looks from (metres); Hits: the middle of the strings when the ball is hit, in the body's own frame (left, forward, up; centimetres).
#pragma once
#include "CoreMinimal.h"

namespace JadeStrokes
{
	/** Seconds from the beginning of a recorded stroke until the ball is hit, and when the ball leaves the hand. */
	inline constexpr float Lead = 0.3500f, Leaves = .36f;
	inline constexpr int32 Many = 9;
	inline const TCHAR* const Names[Many] = { TEXT("ten_fore0"), TEXT("ten_fore1"), TEXT("ten_fore2"), TEXT("ten_back0"), TEXT("ten_back1"), TEXT("ten_back2"), TEXT("ten_fslice"), TEXT("ten_bslice"), TEXT("ten_over") };
	struct FHits { float High, Size, Eyes; FVector Hits[Many]; };
	inline const FHits Bodies[] =
	{
		{ 2.300f, 0.990f, 1.646f, { FVector(-67.8, 30.6, 73.7), FVector(-71.2, 41.7, 96.1), FVector(-65.2, 55.6, 141.4), FVector(42.9, 28.7, 80.4), FVector(51.8, 36.5, 103.0), FVector(55.3, 37.7, 162.5), FVector(-73.3, 36.4, 90.3), FVector(49.2, 32.9, 96.6), FVector(7.8, 30.9, 221.4) } },
		{ 2.347f, 1.016f, 1.680f, { FVector(-69.2, 31.6, 73.5), FVector(-70.0, 45.0, 95.4), FVector(-66.8, 56.5, 138.7), FVector(43.4, 30.1, 81.2), FVector(50.5, 39.2, 103.5), FVector(57.0, 41.6, 162.4), FVector(-69.8, 38.3, 88.5), FVector(51.3, 37.4, 94.5), FVector(9.2, 27.0, 220.6) } },
		{ 2.217f, 0.997f, 1.560f, { FVector(-71.6, 32.4, 63.6), FVector(-71.2, 51.2, 97.5), FVector(-65.0, 56.3, 143.1), FVector(46.5, 36.8, 72.3), FVector(54.1, 43.4, 101.3), FVector(53.9, 40.8, 166.4), FVector(-70.6, 46.1, 81.5), FVector(52.0, 39.7, 91.4), FVector(15.8, 23.2, 202.6) } },
		{ 2.261f, 1.001f, 1.601f, { FVector(-65.0, 34.4, 69.3), FVector(-71.4, 45.6, 94.6), FVector(-71.0, 54.9, 142.4), FVector(48.5, 32.9, 74.8), FVector(59.4, 41.5, 102.0), FVector(52.1, 41.8, 163.7), FVector(-75.0, 40.1, 88.6), FVector(58.0, 39.0, 92.3), FVector(12.4, 24.9, 210.8) } },
	};
}
