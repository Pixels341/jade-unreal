#include "JadeGround.h"
#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"

void FJadeGround::Flood(UWorld& World, const FVector2D& InMid, double InRadius, const FVector& From)
{
	Mid = InMid; Radius = InRadius; Reached = 0;
	N = FMath::CeilToInt(2. * Radius / Cell);
	Open.Init(false, N * N); Floor.Init(0.f, N * N);
	TArray<bool> Seen; Seen.Init(false, N * N);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeGround), false);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(30.f, 78.f);
	const auto Try = [&](int32 I, double Known)
	{
		const FVector2D P = Middle(I);
		if (FVector2D::DistSquared(P, Mid) > Radius * Radius) return false;
		FHitResult Hit;
		if (!World.LineTraceSingleByChannel(Hit, FVector(P, Known + 130.), FVector(P, Known - 190.), ECC_Pawn, Query) || Hit.bStartPenetrating || Hit.ImpactNormal.Z < .68f) return false;
		if (Hit.ImpactPoint.Z < -138. || FMath::Abs(Hit.ImpactPoint.Z - Known) > 85.) return false;          // the water, and what is too high to step on
		if (World.OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0., 0., 78. + 46.), FQuat::Identity, ECC_Pawn, Body, Query)) return false;
		Open[I] = true; Floor[I] = static_cast<float>(Hit.ImpactPoint.Z);
		return true;
	};
	TArray<int32> Queue; Queue.Reserve(N * N);
	int32 First = At(FVector2D(From));
	if (First < 0) return;
	for (int32 Ring = 0; Ring < 6 && Queue.IsEmpty(); ++Ring) for (int32 Y = -Ring; Y <= Ring && Queue.IsEmpty(); ++Y) for (int32 X = -Ring; X <= Ring; ++X)
	{
		const int32 I = First + Y * N + X;
		if (I >= 0 && I < N * N && Try(I, From.Z)) { Seen[I] = true; Queue.Add(I); break; }
	}
	for (int32 K = 0; K < Queue.Num(); ++K)
	{
		const int32 I = Queue[K], X = I % N, Y = I / N;
		for (const FIntPoint& D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
		{
			const int32 AX = X + D.X, AY = Y + D.Y, J = AY * N + AX;
			if (AX < 0 || AY < 0 || AX >= N || AY >= N || Seen[J]) continue;
			Seen[J] = true;
			if (Try(J, Floor[I])) Queue.Add(J);
		}
	}
	Reached = Queue.Num();
}

double FJadeGround::High(const FVector2D& P) const
{
	// between the middles of four squares, as far as they are free
	const double FX = (P.X - Mid.X + Radius) / Cell - .5, FY = (P.Y - Mid.Y + Radius) / Cell - .5;
	const int32 X = FMath::FloorToInt(FX), Y = FMath::FloorToInt(FY);
	double Sum = 0., All = 0.;
	for (int32 J = 0; J < 2; ++J) for (int32 I = 0; I < 2; ++I)
	{
		const int32 AX = X + I, AY = Y + J;
		if (AX < 0 || AY < 0 || AX >= N || AY >= N || !Open[AY * N + AX]) continue;
		const double W = (I ? FX - X : 1. - FX + X) * (J ? FY - Y : 1. - FY + Y) + 1e-6;
		Sum += W * Floor[AY * N + AX]; All += W;
	}
	if (All > 0.) return Sum / All;
	FVector2D Q;
	return Nearest(P, Q) ? Floor[At(Q)] : 0.;
}

bool FJadeGround::Pick(FRandomStream& Dice, const FVector2D& Near, double R, FVector2D& Out) const
{
	for (int32 I = 0; I < 60; ++I)
	{
		const double A = Dice.FRand() * UE_DOUBLE_TWO_PI, D = FMath::Sqrt(Dice.FRand()) * R;
		const FVector2D P = Near + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D;
		if (Free(P)) { Out = P; return true; }
	}
	return Nearest(Near, Out);
}

bool FJadeGround::Nearest(const FVector2D& P, FVector2D& Out) const
{
	const int32 X = FMath::Clamp(FMath::FloorToInt((P.X - Mid.X + Radius) / Cell), 0, N - 1), Y = FMath::Clamp(FMath::FloorToInt((P.Y - Mid.Y + Radius) / Cell), 0, N - 1);
	double Best = 1e18;
	for (int32 Ring = 0; Ring < N; ++Ring)
	{
		if (Best < FMath::Square((Ring - 1.) * Cell)) break;
		for (int32 J = -Ring; J <= Ring; ++J) for (int32 I = -Ring; I <= Ring; I += (FMath::Abs(J) == Ring ? 1 : FMath::Max(1, 2 * Ring)))
		{
			const int32 AX = X + I, AY = Y + J;
			if (AX < 0 || AY < 0 || AX >= N || AY >= N || !Open[AY * N + AX]) continue;
			const FVector2D Q = Middle(AY * N + AX);
			if (const double D = FVector2D::DistSquared(P, Q); D < Best) { Best = D; Out = Q; }
		}
	}
	return Best < 1e17;
}

bool FJadeGround::Clear(const FVector2D& A, const FVector2D& B) const
{
	const double Long = FVector2D::Distance(A, B);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Long / (Cell * .4)));
	const FVector2D Across = Long > 1. ? FVector2D(-(B - A).Y, (B - A).X) / Long * 34. : FVector2D::ZeroVector;
	int32 Was = -1;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const FVector2D P = FMath::Lerp(A, B, static_cast<double>(I) / Steps);
		const int32 Is = At(P);
		if (Is < 0 || !Open[Is] || (I && I < Steps && (!Free(P + Across) || !Free(P - Across)))) return false;
		if (Was >= 0 && Is != Was && FMath::Abs(Floor[Is] - Floor[Was]) > 85.f) return false;
		Was = Is;
	}
	return true;
}

bool FJadeGround::Path(const FVector2D& From, const FVector2D& To, TArray<FVector2D>& Out) const
{
	Out.Reset();
	FVector2D A = From, B = To;
	if (!Reached || (!Free(A) && !Nearest(From, A)) || (!Free(B) && !Nearest(To, B))) return false;
	if (Clear(A, B)) { Out.Add(B); return true; }
	const int32 Start = At(A), Goal = At(B);
	struct FNode { float F; int32 I; bool operator<(const FNode& O) const { return F < O.F; } };
	TArray<FNode> Heap;
	TArray<float> Cost; Cost.Init(1e9f, N * N);
	TArray<int32> Back; Back.Init(-1, N * N);
	const auto Guess = [&](int32 I) { const float X = FMath::Abs(I % N - Goal % N), Y = FMath::Abs(I / N - Goal / N); return FMath::Max(X, Y) + .414f * FMath::Min(X, Y); };
	Cost[Start] = 0.f; Heap.HeapPush({ Guess(Start), Start });
	bool bFound = false;
	while (Heap.Num())
	{
		FNode Now; Heap.HeapPop(Now, EAllowShrinking::No);
		if (Now.I == Goal) { bFound = true; break; }
		if (Now.F > Cost[Now.I] + Guess(Now.I) + .01f) continue;
		for (int32 DY = -1; DY <= 1; ++DY) for (int32 DX = -1; DX <= 1; ++DX)
		{
			int32 To1, S1, S2;
			if ((!DX && !DY) || !Side(Now.I, DX, DY, To1) || (DX && DY && (!Side(Now.I, DX, 0, S1) || !Side(Now.I, 0, DY, S2)))) continue;
			const float C = Cost[Now.I] + (DX && DY ? 1.414f : 1.f);
			if (C >= Cost[To1] - 1e-4f) continue;
			Cost[To1] = C; Back[To1] = Now.I; Heap.HeapPush({ C + Guess(To1), To1 });
		}
	}
	if (!bFound) return false;
	TArray<FVector2D> Raw;
	for (int32 I = Goal; I != Start && I >= 0; I = Back[I]) Raw.Add(Middle(I));
	Algo::Reverse(Raw);
	if (Raw.Num()) Raw.Last() = B;
	// straight where nothing is in the way
	FVector2D Here = A;
	for (int32 I = 0; I < Raw.Num();)
	{
		int32 Far = I;
		for (int32 K = FMath::Min(Raw.Num() - 1, I + 24); K > I; --K) if (Clear(Here, Raw[K])) { Far = K; break; }
		Here = Raw[Far]; Out.Add(Here); I = Far + 1;
	}
	return Out.Num() > 0;
}
