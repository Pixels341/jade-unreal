// A vehicle in the mud: ruts, what the wheels throw up, how it slows and slides, and what stays on it.
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeBorder.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeLink.h"
#include "JadeMud.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

/** Each part of the vehicle keeps where it sits, so that mud stays at its place on a door that opens. */
void AJadeCar::Placed(UStaticMeshComponent* C, const FCarPart& P)
{
	const FString Name(P.Name);
	const bool bWithin = Name.StartsWith(TEXT("interior")) || Name.StartsWith(TEXT("needle")) || Name.StartsWith(TEXT("popup")) || (Name.StartsWith(TEXT("steering")) && Sort() == ESort::Car);
	if (bWithin) return;
	C->SetCustomPrimitiveDataVector4(0, FVector4(P.At.X * .01, P.At.Z * .01, P.At.Y * .01, Name.StartsWith(TEXT("wheel")) || Name.StartsWith(TEXT("caliper")) ? 1. : 0.));
	C->SetCustomPrimitiveDataVector4(8, FVector4(Is->HalfBase * .01, Is->Radius * .01, Is->HalfLong * .01, 0.));
	Outside.Add(C);
}

/** The mud under one wheel. Gives how much lower than the untouched mud it stands there. */
float AJadeCar::Mired(FWheel& W, const FVector& Ground)
{
	W.Mud = W.Water = 0.f;
	AJadeMud* Mud = Mire.Get();
	FJadeMire There;
	const FVector Mid = Sort() == ESort::Bike ? Ground - GetActorRightVector() * W.At.Y : Ground;   // the bike stands on four wheels that nobody sees, its ruts run down the middle
	if (!Mud || !Mud->Ask(Mid, There) || There.Much < .3f) return 0.f;
	W.Mud = There.Much; W.Water = There.Water;
	return FMath::Clamp(static_cast<float>(There.Rest - There.Bed) - 6.f, -6.f, 9.f);        // what one stands on lies six centimetres below the untouched mud
}

void AJadeCar::Muddy(float Dt)
{
	if (Dt <= 0.f) return;
	if (!Mire.IsValid()) Mire = AJadeMud::Of(this);
	AJadeMud* Mud = Mire.Get();
	if (!Mud || Sort() == ESort::Copter) return;
	const FTransform T = GetActorTransform();
	const FVector Ahead = T.GetUnitAxis(EAxis::X), Across = T.GetUnitAxis(EAxis::Y);
	const float V = static_cast<float>(FVector::DotProduct(GetVelocity(), Ahead)) * .01f, Slip = FMath::Abs(static_cast<float>(FVector::DotProduct(GetVelocity(), Across))) * .01f;
	const bool bSingle = Sort() == ESort::Bike, bSaddle = bSingle || Sort() == ESort::Quad;
	const auto Rnd = [] { return FMath::FRand(); };
	float All = 0.f, Most = 0.f, Whirl = 0.f;
	RingWait -= Dt; SayWait -= Dt;
	for (int32 I = 0; I < 4; ++I)
	{
		FWheel& W = Wheels[I];
		if (bSingle && I % 2) continue;
		const bool bDriven = Is->Drive == 2 || W.bFront == (Is->Drive == 1);
		const float To = bDriven && W.bOnGround && W.Mud > .3f && FMath::Abs(Gas) > .35f ? Gas * 9.f * FMath::Clamp(1.f - FMath::Abs(V) / 15.f, 0.f, 1.f) : 0.f;
		W.Whirl += (To - W.Whirl) * (1.f - FMath::Exp(-Dt * 6.f));
		W.Spin += W.Whirl * 100.f / Is->Radius * Dt;
		const FVector P = T.TransformPosition(FVector(W.At.X, bSingle ? 0. : W.At.Y, W.At.Z)), Go3 = W.Was.IsZero() ? FVector::ZeroVector : (P - W.Was) * .01;
		const float Go = static_cast<float>(Go3.Size2D());
		W.Was = P;
		All += W.Mud / (bSingle ? 2.f : 4.f); Most = FMath::Max(Most, W.Mud);
		if (FMath::Abs(W.Whirl) > FMath::Abs(Whirl)) Whirl = W.Whirl;
		if (!W.bOnGround || W.Mud < .3f) continue;
		FJadeMire There;
		if (!Mud->Ask(P, There)) continue;
		const float Fast = FMath::Abs(V) + FMath::Abs(W.Whirl), Wide = bSingle ? 5.5f : Sort() == ESort::Quad ? 11.f : 11.5f, Deep = FMath::Min(12.f, 6.2f + .6f * FMath::Abs(W.Whirl)) * (bSingle ? .85f : 1.f);
		const FVector Way = Ahead.RotateAngleAxis(W.bFront ? FMath::RadiansToDegrees(Steer * Is->Lock) : 0.f, FVector::UpVector);
		if ((Go > .004f && Go < 2.5f) || FMath::Abs(W.Whirl) > .8f)
		{
			const int32 N = FMath::Clamp(FMath::CeilToInt(Go / .11f), 1, 8);
			for (int32 K = 1; K <= N; ++K) Mud->Press(P - Go3 * 100. * (1. - static_cast<double>(K) / N), Way, 13.f, Wide, Deep, .5f, false, .8f);
		}
		if (There.Water > .4f && Fast > .6f && RingWait < 0.f) { RingWait = .10f; Mud->Ring(P, FMath::Min(1.f, .2f + Fast * .07f)); }
		// what the tread picks up leaves it on the way up, backwards and high; a wheel that spins throws far more
		const float Wet1 = There.Water > .4f ? 1.5f : 1.f, Rear = V + W.Whirl < 0.f ? -1.f : 1.f, Turn = FMath::Abs(V) + FMath::Abs(W.Whirl), Side = bSingle ? 0.f : W.At.Y > 0. ? 1.f : -1.f;
		W.Due = FMath::Min(24.f, W.Due + Dt * W.Mud * Wet1 * (FMath::Min(FMath::Abs(V), 16.f) * (W.bFront ? 2.2f : 3.2f) + FMath::Abs(W.Whirl) * 22.f + Slip * 4.f));
		for (; W.Due >= 1.f; W.Due -= 1.f)
		{
			const float A = .16f + .74f * FMath::Pow(Rnd(), 1.5f), U = FMath::Min(11.5f, Turn) * (.55f + .5f * Rnd()), Out = V - Rear * U * FMath::Cos(A) * (FMath::Abs(W.Whirl) > 1.f ? 1.f : 1.12f), Up = FMath::Min(4.6f, U * FMath::Sin(A) * .8f + .5f);
			const float Over = (Rnd() - .5f) * (1.2f + .10f * Turn) + Side * .5f * Rnd(), Size = Rnd() < .55f ? .4f + .6f * Rnd() : (.8f + 2.f * FMath::Square(Rnd())) * (FMath::Abs(W.Whirl) > 2.f && Rnd() < .25f ? 1.8f : 1.f);
			Mud->Throw(FVector(P.X, P.Y, There.Top + 6. + 12. * Rnd()) - Way * (Rear * Is->Radius * .55f) + Across * ((Rnd() - .5f) * Wide * 2.f), (Way * Out + Across * Over + FVector(0., 0., Up)) * 100., Size);
		}
	}
	const float Fast = FMath::Abs(V) + 1.5f * FMath::Abs(Whirl);
	const bool bIn = Most > .3f;
	if (bIn)
	{
		Coat.Y = FMath::Min(1.f, Coat.Y + Dt * All * (1.f + Fast * .3f));
		Coat.X = FMath::Min(1.f, Coat.X + Dt * All * (.018f * Fast + .035f * FMath::Abs(Whirl)) * (1.15f - Coat.X));
		Coat.Z += (1.f - Coat.Z) * FMath::Min(1.f, Dt * 3.f);
		if (SayWait < 0.f && Fast > 1.f)
		{
			SayWait = FMath::Clamp(.55f - Fast * .018f, .13f, .5f) * (.8f + .4f * Rnd());
			const bool bChurn = FMath::Abs(Whirl) > 3.f && Rnd() < .5f;
			AJadeFx::Say(this, *(bChurn ? FString(TEXT("Churn")) + FString::FromInt(FMath::RandHelper(2)) : FString(Rnd() < .6f ? TEXT("Squelch") : TEXT("Splosh")) + FString::FromInt(FMath::RandHelper(3))), GetActorLocation(), FMath::Clamp(.25f + Fast * .05f, 0.f, .9f) * (Own() ? 1.f : UJadeLink::Loud(GetWorld(), GetActorLocation(), 4000.f)), 4000.f, FMath::FRandRange(.88f, 1.1f));
		}
		// whoever sits astride gets a share of it
		if (bSaddle && Fast > 1.5f) for (AJadeCharacter* Who : { Driver.Get(), Mate.Get() }) if (Who) Who->Splashed(Dt * All * FMath::Min(1.f, Fast * .08f));
	}
	else
	{
		Coat.Y = FMath::Max(Coat.Y - Dt * FMath::Abs(V) * .012f * Coat.Y, FMath::Min(Coat.Y, .42f));
		if (T.GetLocation().Z - 62. < JadeBorder::Water - 8.) { Coat.Y = FMath::Max(0.f, Coat.Y - Dt * (.25f + .08f * FMath::Abs(V))); Coat.X = FMath::Max(0.f, Coat.X - Dt * .04f * FMath::Abs(V)); }
	}
	Washing(Dt, bIn ? Dt * All * (.15f + Fast * .05f) : 0.f);
	Coat.Z *= FMath::Exp(-Dt / 70.f);
	if ((CoatWait -= Dt) > 0.f || Coat.Equals(CoatShown, .004f)) return;
	CoatWait = .06f; CoatShown = Coat;
	const FVector4 Now(Coat.X, Coat.Y, Coat.Z, bSaddle ? 1. : 0.);
	for (UStaticMeshComponent* C : Outside) C->SetCustomPrimitiveDataVector4(4, Now);
}

/** For the tours: how high the wheels stand over the mud, centimetres. */
FString AJadeCar::MudNote() const
{
	FString Out = FString::Printf(TEXT("coat %.2f %.2f %.2f, parts %d, unwashed %.2f, clean"), Coat.X, Coat.Y, Coat.Z, Outside.Num(), Unwashed());
	for (const float C : Clean) Out += FString::Printf(TEXT(" %.2f"), C);
	FJadeMire There;
	for (const FWheel& W : Wheels)
	{
		const FVector P = GetActorTransform().TransformPosition(FVector(W.At.X, Sort() == ESort::Bike ? 0. : W.At.Y, W.At.Z + W.Bob));
		Out += FString::Printf(TEXT("; wheel under %.1f drop %.1f bob %.1f press %.0f mud %.2f whirl %.1f"), P.Z - Is->Radius, W.Drop, W.Bob, W.Press, W.Mud, W.Whirl);
		if (const AJadeMud* Under = Mire.Get(); Under && Under->Ask(P, There)) Out += FString::Printf(TEXT(" top %.1f bed %.1f rest %.1f"), There.Top, There.Bed, There.Rest);
	}
	return Out;
}
