// A vehicle under the water hose: twenty-four places around it, each with how much of its mud is washed off and how wet it is. The surfaces read them (mire.hlsl).
#include "JadeCar.h"
#include "JadeCars.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	constexpr float LowRow = .25f, RowsApart = .70f, HalfSide = .80f;       // metres; the same numbers stand in mire.hlsl
	struct FShare { float W[24]; float Sum = 0.f; };

	/** Which of the places a point lies between, and how much it belongs to each. P: to the side, forward, up, centimetres. */
	FShare Shares(const FVector& P, float HalfLong)
	{
		FShare S;
		const float X = FMath::Clamp(static_cast<float>(P.X) * .01f / (2.f * HalfSide) + .5f, 0.f, 1.f) * 2.f, Y = FMath::Clamp((static_cast<float>(P.Z) * .01f - LowRow) / RowsApart, 0.f, 1.f), Z = FMath::Clamp(static_cast<float>(P.Y) / (2.f * HalfLong) + .5f, 0.f, 1.f) * 3.f;
		for (int32 J = 0; J < 2; ++J) for (int32 I = 0; I < 3; ++I) for (int32 K = 0; K < 4; ++K)
		{
			const float W = FMath::Max(0.f, 1.f - FMath::Abs(X - I)) * FMath::Max(0.f, 1.f - FMath::Abs(Y - J)) * FMath::Max(0.f, 1.f - FMath::Abs(Z - K));
			S.W[K + 4 * (I + 3 * J)] = W; S.Sum += W * W;
		}
		return S;
	}
}

float AJadeCar::Unwashed() const
{
	const bool bNarrow = Sort() == ESort::Bike;
	float Sum = 0.f, Left = 0.f;
	for (int32 J = 0; J < 2; ++J) for (int32 I = 0; I < 3; ++I) for (int32 K = 0; K < 4; ++K)
	{
		if (bNarrow ? I != 1 : (I == 1 && !J && (K == 1 || K == 2))) continue;      // nobody gets at the middle of the underside
		const float W = J ? .35f : 1.f;
		Sum += W; Left += W * (1.f - Clean[K + 4 * (I + 3 * J)]);
	}
	return Left / Sum;
}

float AJadeCar::Dirt() const { return FMath::Max(Coat.X, Coat.Y * .8f) * Unwashed(); }
double AJadeCar::Ground() const { return Rig->GetComponentLocation().Z; }

void AJadeCar::Washed()
{
	Coat.X = Coat.Y = 0.f;
	for (float& C : Clean) C = 0.f;
	bWashNew = true;
}

/** Water at this place. Gives how much mud comes off there, 0 to 1. */
float AJadeCar::Hosed(const FVector& P, float Reach, float Dt)
{
	const FTransform T = Rig->GetComponentTransform();
	const FVector Mid = T.InverseTransformPosition(P);
	const bool bMud = Coat.X + Coat.Y > .02f;
	float Off = 0.f, Add[24] = {};
	// the middle of the stream, and four places around it as far as it reaches
	const FVector Around1[] = { FVector::ZeroVector, FVector(0., Reach, 0.), FVector(0., -Reach, 0.), FVector(0., 0., Reach * .8), FVector(0., 0., -Reach) };
	for (int32 N = 0; N < 5; ++N)
	{
		const FShare S = Shares(Mid + Around1[N], Is->HalfLong);
		for (int32 I = 0; I < 24; ++I) Add[I] = FMath::Max(Add[I], S.W[I] / FMath::Max(.05f, S.Sum) * (N ? .55f : 1.f));
	}
	for (int32 I = 0; I < 12; ++I) Add[I] = FMath::Max(Add[I], Add[I + 12] * .30f);      // it runs down
	for (int32 I = 0; I < 24; ++I)
	{
		const float A = FMath::Min(1.f, Add[I]);
		if (A < .01f) continue;
		Soak[I] = FMath::Min(1.f, Soak[I] + Dt * 2.4f * A);
		if (!bMud) continue;
		const float Was = Clean[I];
		Clean[I] = FMath::Min(1.f, Was + Dt * .85f * A);
		Off = FMath::Max(Off, A * (1.f - Was));
	}
	// under the middle it gets clean with both sides
	if (Sort() != ESort::Bike) for (int32 K = 1; K < 3; ++K) Clean[K + 4] = FMath::Max(Clean[K + 4], .5f * (Clean[K] + Clean[K + 8]));
	bWashNew = true;
	return bMud ? Off * FMath::Max(Coat.X, Coat.Y) : 0.f;
}

/** The washed places dry, get muddy again, and go to the surfaces when something has changed. */
void AJadeCar::Washing(float Dt, float Again)
{
	float Wettest = 0.f;
	for (int32 I = 0; I < 24; ++I)
	{
		if (Soak[I] > 0.f) { Soak[I] = FMath::Max(0.f, Soak[I] - Dt / 28.f); bWashNew = true; }
		if (Again > 0.f && Clean[I] > 0.f) { Clean[I] = FMath::Max(0.f, Clean[I] - Again * (I < 12 ? 1.f : .5f)); bWashNew = true; }
		Wettest = FMath::Max(Wettest, Soak[I]);
	}
	if ((WashWait -= Dt) > 0.f || !bWashNew) return;
	WashWait = .06f; bWashNew = false;
	for (UStaticMeshComponent* C : Outside)
	{
		C->SetCustomPrimitiveDataFloat(11, Wettest);
		for (int32 N = 0; N < 6; ++N)
		{
			const auto Both = [this, N](int32 K) { const int32 I = K + 4 * N; return static_cast<double>(FMath::RoundToFloat(Clean[I] * 255.f) + FMath::Clamp(Soak[I], 0.f, .98f)); };
			C->SetCustomPrimitiveDataVector4(12 + 4 * N, FVector4(Both(0), Both(1), Both(2), Both(3)));
		}
	}
}

/** Water and nothing else can meet its outside while somebody washes near it. */
void AJadeCar::Bare(bool bOn)
{
	for (UStaticMeshComponent* C : Outside)
	{
		C->BodyInstance.bAutoWeld = false;
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

bool AJadeCar::Met(const FVector& A, const FVector& B, FHitResult& Hit) const
{
	const FBox Way(TArray<FVector>{ A, B });
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWash), true);
	double Least = FVector::Dist(A, B) + 1.;
	bool bAny = false;
	for (UStaticMeshComponent* C : Outside)
	{
		if (!C->IsVisible() || !C->Bounds.GetBox().Intersect(Way)) continue;
		FHitResult One;
		if (C->LineTraceComponent(One, A, B, Query) && One.Distance < Least) { Least = One.Distance; Hit = One; bAny = true; }
	}
	return bAny;
}

/** Moves a point of the hose out of the vehicle: it may lie under it, but not in the wheels. */
bool AJadeCar::PushOut(FVector& P, double Margin) const
{
	const FTransform T = Rig->GetComponentTransform();
	FVector L = T.InverseTransformPosition(P);
	const double Wide = Is->HalfWide + Margin, Long = Is->HalfLong + Margin;
	if (FMath::Abs(L.X) > Wide || FMath::Abs(L.Y) > Long || L.Z > 150. || L.Z < -30.) return false;
	if (L.Z < 20.)
	{
		for (const FWheel& W : Wheels)
		{
			const double Side = Sort() == ESort::Bike ? 0. : -W.At.Y, DX = L.X - Side, DY = L.Y - W.At.X, HX = (Sort() == ESort::Bike ? 7. : 13.) + Margin, HY = Is->Radius * .8 + Margin;
			if (FMath::Abs(DX) >= HX || FMath::Abs(DY) >= HY) continue;
			if (HX - FMath::Abs(DX) < HY - FMath::Abs(DY)) L.X = Side + (DX < 0. ? -HX : HX); else L.Y = W.At.X + (DY < 0. ? -HY : HY);
			P = T.TransformPosition(L);
			return true;
		}
		return false;
	}
	const double Top1 = Sort() == ESort::Bike || Sort() == ESort::Quad ? 85. : FMath::Abs(L.Y) < Is->HalfLong * .45 ? 128. : 92.;
	if (L.Z > Top1) return false;
	const double OutX = Wide - FMath::Abs(L.X), OutY = Long - FMath::Abs(L.Y), Up = Top1 - L.Z, Down = L.Z - 20.;
	if (Down < FMath::Min3(OutX, OutY, Up)) L.Z = 20.;
	else if (Up < FMath::Min(OutX, OutY)) L.Z = Top1;
	else if (OutX < OutY) L.X = L.X < 0. ? -Wide : Wide;
	else L.Y = L.Y < 0. ? -Long : Long;
	P = T.TransformPosition(L);
	return true;
}
