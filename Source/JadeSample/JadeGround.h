// The ground of the battle in squares of 1.25 m: where somebody can stand, how high it is there, and the way from one place to another.
#pragma once
#include "CoreMinimal.h"

class UWorld;

class FJadeGround
{
public:
	static constexpr double Cell = 125.;
	/** Walks from one place over everything that can be reached inside the circle. Lengths in centimetres. */
	void Flood(UWorld& World, const FVector2D& InMid, double InRadius, const FVector& From);
	bool Ready() const { return Reached > 0; }
	int32 Many() const { return Reached; }
	bool Free(const FVector2D& P) const { const int32 I = At(P); return I >= 0 && Open[I]; }
	double High(const FVector2D& P) const;
	/** Somewhere free inside this circle. */
	bool Pick(FRandomStream& Dice, const FVector2D& Near, double Radius, FVector2D& Out) const;
	/** The free place nearest to this one. */
	bool Nearest(const FVector2D& P, FVector2D& Out) const;
	/** Somebody can walk straight from one to the other. */
	bool Clear(const FVector2D& A, const FVector2D& B) const;
	bool Path(const FVector2D& From, const FVector2D& To, TArray<FVector2D>& Out) const;

	FVector2D Mid = FVector2D::ZeroVector;
	double Radius = 0.;

private:
	int32 N = 0, Reached = 0;
	TArray<bool> Open;
	TArray<float> Floor;
	int32 At(const FVector2D& P) const { const int32 X = FMath::FloorToInt((P.X - Mid.X + Radius) / Cell), Y = FMath::FloorToInt((P.Y - Mid.Y + Radius) / Cell); return X < 0 || Y < 0 || X >= N || Y >= N ? -1 : Y * N + X; }
	FVector2D Middle(int32 I) const { return FVector2D(Mid.X - Radius + (I % N + .5) * Cell, Mid.Y - Radius + (I / N + .5) * Cell); }
	bool Side(int32 From, int32 DX, int32 DY, int32& To) const { const int32 X = From % N + DX, Y = From / N + DY; To = Y * N + X; return X >= 0 && Y >= 0 && X < N && Y < N && Open[To] && FMath::Abs(Floor[To] - Floor[From]) < 85.f; }
};
