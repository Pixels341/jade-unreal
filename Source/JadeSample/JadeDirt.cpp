// Mud and water on a person: what touches the mud gets dirty and leaves its print, grass rubs it off, the lake washes it off and leaves everything wet.
#include "JadeDirt.h"
#include "JadeCharacter.h"
#include "JadeBorder.h"
#include "JadeFx.h"
#include "JadeLink.h"
#include "JadeMud.h"
#include "JadeSkirt.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	constexpr float Thick[FJadeDirt::Count] = { 6.f, 6.f, 6.f, 6.f, 9.f, 9.f, 5.f, 5.f, 5.f, 5.f, 5.f, 5.f, 6.f, 6.f, 6.f, 6.f };
	/** Half the length and half the width of what each part presses into the mud. */
	constexpr float Print[FJadeDirt::Count][2] = { { 13.f, 5.f }, { 13.f, 5.f }, { 17.f, 5.5f }, { 17.f, 5.5f }, { 19.f, 7.5f }, { 19.f, 7.5f }, { 15.f, 15.f }, { 15.f, 15.f }, { 18.f, 16.f }, { 18.f, 16.f }, { 15.f, 5.f }, { 15.f, 5.f }, { 14.f, 6.f }, { 14.f, 6.f }, { 9.f, 8.f }, { 9.f, 8.f } };
	/** Which part of the weight each one stands for. */
	constexpr float Share[FJadeDirt::Count] = { .06f, .06f, .07f, .07f, .09f, .09f, .09f, .09f, .10f, .10f, .05f, .05f, .03f, .03f, .01f, .01f };
}

void AJadeCharacter::Soil(float Dt)
{
	FJadeDirt& D = Grime;
	if (Dt <= 0.f) return;
	D.Rings -= Dt; D.Told -= Dt;
	const USkeletalMeshComponent& M = *GetMesh();
	const auto Bone = [&M](const TCHAR* Name) { return M.GetSocketLocation(Name); };
	const FVector Hips = Bone(TEXT("Hips")), Chest = Bone(TEXT("Spine2")), LegL = Bone(TEXT("LeftUpLeg")), LegR = Bone(TEXT("RightUpLeg")), KneeL = Bone(TEXT("LeftLeg")), KneeR = Bone(TEXT("RightLeg")), FootL = Bone(TEXT("LeftFoot")), FootR = Bone(TEXT("RightFoot"));
	const FVector ElbowL = Bone(TEXT("LeftForeArm")), ElbowR = Bone(TEXT("RightForeArm")), HandL = Bone(TEXT("LeftHand")), HandR = Bone(TEXT("RightHand")), Head = Bone(TEXT("Head")), ArmL = Bone(TEXT("LeftArm")), ArmR = Bone(TEXT("RightArm"));
	const FVector Up = (Chest - Hips).GetSafeNormal(), Front = FVector::CrossProduct((LegR - LegL).GetSafeNormal(), Up).GetSafeNormal(), Face = GetActorForwardVector();
	const FVector Sole(0., 0., FMath::Max(0.f, D.Ankle - Thick[0]));
	const FVector At[FJadeDirt::Count] = { FootL + Face * 6. - Sole, FootR + Face * 6. - Sole, (KneeL * .6 + FootL * .4), (KneeR * .6 + FootR * .4), (LegL * .4 + KneeL * .6), (LegR * .4 + KneeR * .6), Hips + Front * 9., Hips - Front * 9., Chest + Front * 10., Chest - Front * 9., (ElbowL * .4 + HandL * .6), (ElbowR * .4 + HandR * .6), (ArmL * .4 + ElbowL * .6), (ArmR * .4 + ElbowR * .6), Head + Up * 8. + Front * 8., Head + Up * 8. - Front * 8. };
	const FVector Along[FJadeDirt::Count] = { Face, Face, KneeL - FootL, KneeR - FootR, LegL - KneeL, LegR - KneeR, Up, Up, Up, Up, HandL - ElbowL, HandR - ElbowR, ElbowL - ArmL, ElbowR - ArmR, Up, Up };
	const float Pace = static_cast<float>(GetVelocity().Size());
	const bool bRiding = Car != nullptr || InSky();

	AJadeMud* Mire = Mud.Get();
	if (!Mire) { Mire = AJadeMud::Of(this); Mud = Mire; }
	const double Floor = Feet().Z;
	float Holds = 0.f;
	for (int32 I = 0; I < FJadeDirt::Count; ++I)
	{
		const FVector P = At[I], V = D.bNew ? FVector::ZeroVector : (P - D.Was[I]) / Dt;
		D.Was[I] = P;
		if (V.SizeSquared() > 4e6) continue;                      // she was put somewhere else
		const double Low1 = P.Z - Thick[I];
		if (P.Z < JadeBorder::Water)                              // in the lake
		{
			D.Mud[I] = FMath::Max(0.f, D.Mud[I] - Dt * (1.1f + .012f * static_cast<float>(V.Size())));
			D.Wet[I] = 1.f; D.bDown[I] = false;
			continue;
		}
		FJadeMire There;
		if (!bRiding && Mire && Low1 < Floor + 60. && Mire->Ask(P, There) && There.Much > .3f)
		{
			const bool bFoot = I < 2, bTouch = Low1 < There.Top + (bFoot ? 3.5 : 1.5);
			if (bFoot && Low1 < There.Top + 12.) { Holds = FMath::Max(Holds, There.Much); }
			if (bTouch)
			{
				const float Deep = FMath::Clamp(static_cast<float>(There.Top + 1.5 - Low1) / (Thick[I] * 1.3f), bFoot ? .8f : .25f, 1.f);
				D.Mud[I] = FMath::Max(D.Mud[I], FMath::Min(Deep, D.Mud[I] + Dt * There.Much * (bFoot ? 2.4f : 1.5f + .012f * static_cast<float>(V.Size()))));
				D.Wet[I] = FMath::Max(D.Wet[I], There.Water > .5f ? .9f : .62f);
				// the print it leaves
				const float Cap = bFoot ? 7.f : I < 6 ? 7.f : I < 10 ? 10.f : 5.f;
				Mire->Press(P, Along[I], Print[I][0], Print[I][1], FMath::Clamp(static_cast<float>(There.Rest - Low1), 2.f, Cap), bFoot ? .28f : .35f, true, .6f);
				if (!D.bDown[I])
				{
					D.bDown[I] = true;
					const float Hit = FMath::Clamp(FMath::Max(-static_cast<float>(V.Z), Pace * .5f) / 320.f, 0.f, 1.f), Far = bGuest ? UJadeLink::Loud(GetWorld(), GetActorLocation(), 1500.f) : 1.f;
					const bool bPool = There.Water > .5f;
					if (bFoot)
					{
						if (Pace > 20.f || Hit > .2f) AJadeFx::Say(this, *((bPool ? FString(TEXT("Splosh")) : FString(TEXT("Squelch"))) + FString::FromInt(FMath::RandHelper(3))), P, (.25f + .5f * Hit) * Far, 1800.f, FMath::FRandRange(.9f, 1.12f));
						Mire->Fling(FVector(P.X, P.Y, There.Top + 1.), FVector(V.X * .22, V.Y * .22, 70. + 140. * Hit), FMath::RoundToInt((bPool ? 6.f : 2.f) + 9.f * Hit), .8f, bPool ? .7f : .8f);
						// what the feet throw up lands on the legs, and from a run higher than that
						const float Splash = Hit * (bPool ? .10f : .07f);
						for (const int32 Leg : { FJadeDirt::ShinL, FJadeDirt::ShinR }) { D.Mud[Leg] = FMath::Max(D.Mud[Leg], FMath::Min(.72f, D.Mud[Leg] + Splash * 1.6f)); D.Wet[Leg] = FMath::Max(D.Wet[Leg], .6f); }
						if (Pace > 300.f) for (const int32 Leg : { FJadeDirt::ThighL, FJadeDirt::ThighR, FJadeDirt::HipsBack }) { D.Mud[Leg] = FMath::Max(D.Mud[Leg], FMath::Min(.46f, D.Mud[Leg] + Splash * .6f)); D.Wet[Leg] = FMath::Max(D.Wet[Leg], .5f); }
					}
					else if (Hit > .15f)
					{
						const bool bBody = I >= 6 && I < 10;
						Mire->Fling(FVector(P.X, P.Y, There.Top + 1.), FVector(V.X * .45, V.Y * .45, 100. + 220. * Hit), FMath::RoundToInt((bBody ? 70.f : 14.f) * Hit), 1.f, 1.1f);
						if (bBody && D.Told <= 0.f) { D.Told = .3f; AJadeFx::Say(this, bPool ? TEXT("Splash") : TEXT("Wallow"), P, (.5f + .5f * Hit) * Far, 2500.f); }
					}
					if (bPool) Mire->Ring(P, .3f + .7f * Hit);
				}
				else if (There.Water > .5f && Pace > 25.f && D.Rings < 0.f) { D.Rings = .28f; Mire->Ring(P, FMath::Min(.6f, .15f + Pace * .002f)); }
			}
			else if (Low1 > There.Top + 6.) D.bDown[I] = false;
			continue;
		}
		D.bDown[I] = false;
		// grass and road rub it off: under the feet quickly, on the body only when she lies or crawls on it
		const bool bRubs = !bRiding && Low1 < Floor + (I < 2 ? 4. : 3.);
		if (bRubs) { const float R = static_cast<float>(V.Size2D()) * Dt; if (I >= 2 || D.Mud[I] > .42f) D.Mud[I] = FMath::Max(0.f, D.Mud[I] - R * (I < 2 ? .0006f : .0022f)); D.Wet[I] = FMath::Max(0.f, D.Wet[I] - R * .0010f); }
		D.Wet[I] = FMath::Max(0.f, D.Wet[I] - Dt / 95.f);
	}
	D.bNew = false;

	float Much = 0.f, Damp = 0.f;
	for (int32 I = 0; I < FJadeDirt::Count; ++I) { Much += D.Mud[I] * Share[I]; Damp += D.Wet[I] * Share[I]; }
	D.Load = FMath::FInterpTo(D.Load, FMath::Clamp(.80f * Much + .25f * Damp, 0.f, 1.f), Dt, 3.f);
	const float Water = FMath::Clamp(static_cast<float>(JadeBorder::Water - Floor) / 105.f, 0.f, 1.f);
	// up to the hips in the lake: she splashes the rest clean
	if (Water > .55f && !bRiding) for (int32 I = 0; I < FJadeDirt::Count; ++I) { D.Mud[I] = FMath::Max(0.f, D.Mud[I] - Dt * .30f * Water); D.Wet[I] = FMath::Max(D.Wet[I], FMath::Min(.85f, D.Wet[I] + Dt * .5f)); }
	D.Wade = FMath::FInterpTo(D.Wade, FMath::Max(.32f * Holds, .5f * Water * Water * (3.f - 2.f * Water)), Dt, 8.f);

	// to the surfaces, only what has changed
	if ((D.Wait -= Dt) > 0.f) return;
	D.Wait = .05f;
	for (int32 I = 0; I < FJadeDirt::Count; ++I)
	{
		const float Now = FJadeDirt::Packed(D.Mud[I], D.Wet[I]);
		if (FMath::Abs(Now - D.Sent[I]) < .012f) continue;
		D.Sent[I] = Now;
		GetMesh()->SetCustomPrimitiveDataFloat(FJadeDirt::First + I, Now);
		Clothes->SetCustomPrimitiveDataFloat(FJadeDirt::First + I, Now);
		Skirt->SetCustomPrimitiveDataFloat(FJadeDirt::First + I, Now);
	}
}

/** How the places on a body and its clothes are counted: Jade's are stored around her middle, or as she stands, the others' in metres from the ground. */
void AJadeCharacter::Counted()
{
	const auto Tell = [this](UPrimitiveComponent* C, const USkinnedAsset* Asset)
	{
		if (!C || !Asset) return;
		const FBoxSphereBounds B = Asset->GetBounds();
		const bool bMiddle = Who == 0 && B.Origin.Z - B.BoxExtent.Z < -40., bJade = Who == 0;
		C->SetCustomPrimitiveDataFloat(FJadeDirt::First + 16, bMiddle || !bJade ? 1.f : 1.f / .952f);
		C->SetCustomPrimitiveDataFloat(FJadeDirt::First + 17, bMiddle ? .951f : 0.f);
	};
	Tell(GetMesh(), GetMesh()->GetSkeletalMeshAsset());
	Tell(Clothes, Clothes->GetSkeletalMeshAsset());
	Tell(Skirt, Skirt->GetSkinnedAsset());
	for (float& S : Grime.Sent) S = -1.f;
	// the ankle as the body was made, over the lowest point of its shape
	if (const USkeletalMesh* Shape = GetMesh()->GetSkeletalMeshAsset())
	{
		const FReferenceSkeleton& Bones = Shape->GetRefSkeleton();
		FTransform Place = FTransform::Identity;
		for (int32 B = Bones.FindBoneIndex(TEXT("LeftFoot")); B != INDEX_NONE; B = Bones.GetParentIndex(B)) Place = Place * Bones.GetRefBonePose()[B];
		const FBoxSphereBounds Around1 = Shape->GetImportedBounds();
		Grime.Ankle = FMath::Clamp(static_cast<float>(Place.GetLocation().Z - (Around1.Origin.Z - Around1.BoxExtent.Z)), 6.f, 17.f);
	}
}

/** Under the water hose. */
void AJadeCharacter::Rinsed(const FVector& P, float Reach, float Dt)
{
	for (int32 I = 0; I < FJadeDirt::Count; ++I)
	{
		const float K = FMath::Exp(-static_cast<float>(FVector::DistSquared(P, Grime.Was[I])) / FMath::Square(Reach));
		if (K < .03f) continue;
		Grime.Mud[I] = FMath::Max(0.f, Grime.Mud[I] - Dt * 1.5f * K);
		Grime.Wet[I] = FMath::Min(1.f, Grime.Wet[I] + Dt * 3.f * K);
	}
}

/** What a wheel throws at whoever sits astride it: most of it onto the legs, some onto the back and the arms. */
void AJadeCharacter::Splashed(float Much)
{
	const auto Add = [this, Much](int32 I, float K, float Top) { Grime.Mud[I] = FMath::Max(Grime.Mud[I], FMath::Min(Top, Grime.Mud[I] + Much * K)); Grime.Wet[I] = FMath::Max(Grime.Wet[I], .6f); };
	for (const int32 I : { FJadeDirt::FootL, FJadeDirt::FootR, FJadeDirt::ShinL, FJadeDirt::ShinR }) Add(I, .30f, .85f);
	for (const int32 I : { FJadeDirt::ThighL, FJadeDirt::ThighR, FJadeDirt::HipsBack }) Add(I, .17f, .66f);
	for (const int32 I : { FJadeDirt::ChestBack, FJadeDirt::ArmL, FJadeDirt::ArmR }) Add(I, .09f, .5f);
	Add(FJadeDirt::ChestFront, .05f, .38f); Add(FJadeDirt::Face, .025f, .26f);
}

/** For the tours: heights over the mud in centimetres. */
FString AJadeCharacter::MudNote() const
{
	FString Out = FString::Printf(TEXT("floor %.1f"), Feet().Z);
	FJadeMire There;
	for (const TCHAR* Name : { TEXT("LeftFoot"), TEXT("RightFoot"), TEXT("LeftLeg"), TEXT("Hips"), TEXT("Spine2"), TEXT("LeftForeArm") })
	{
		const FVector P = GetMesh()->GetSocketLocation(Name);
		if (const AJadeMud* Mire = Mud.Get(); Mire && Mire->Ask(P, There)) Out += FString::Printf(TEXT(", %s %.1f over top %.1f bed %.1f rest %.1f much %.2f water %.1f"), Name, P.Z, There.Top, There.Bed, There.Rest, There.Much, There.Water);
		else Out += FString::Printf(TEXT(", %s %.1f no mud"), Name, P.Z);
	}
	Out += TEXT("; mud");
	for (const float M : Grime.Mud) Out += FString::Printf(TEXT(" %.2f"), M);
	Out += TEXT("; wet");
	for (const float M : Grime.Wet) Out += FString::Printf(TEXT(" %.2f"), M);
	return Out + FString::Printf(TEXT("; load %.2f wade %.2f ankle %.1f"), Grime.Load, Grime.Wade, Grime.Ankle);
}
