#include "JadeAnim.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BoneContainer.h"
#include "BonePose.h"

namespace
{
	FCompactPoseBoneIndex Find(const FBoneContainer& Bones, const FName Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	/** Mixes several movements. Returns the sum of what was mixed. */
	float Mix(const FJadeLayers& Layers, FPoseContext& Out)
	{
		float Sum = 0.f;
		for (const FJadeLayer& Layer : Layers)
		{
			if (!Layer.Clip || Layer.Weight < .002f) continue;
			FPoseContext One(Out);
			One.ResetToRefPose();
			FAnimationPoseData Data(One);
			Layer.Clip->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Layer.Time), false));
			Sum += Layer.Weight;
			if (Sum <= Layer.Weight) Out.Pose.CopyBonesFrom(One.Pose);
			else for (const FCompactPoseBoneIndex Bone : Out.Pose.ForEachBoneIndex()) Out.Pose[Bone].BlendWith(One.Pose[Bone], Layer.Weight / Sum);
		}
		return Sum;
	}

	/** Turns a bone and everything on it in the frame of the whole body. */
	void Turn(FCompactPose& Pose, const FCompactPoseBoneIndex Bone, const FQuat& By)
	{
		if (Bone.GetInt() == INDEX_NONE) return;
		FQuat Above = FQuat::Identity;
		for (FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(Bone); P.GetInt() != INDEX_NONE; P = Pose.GetParentBoneIndex(P)) Above = Pose[P].GetRotation() * Above;
		FTransform& Local = Pose[Bone];
		Local.SetRotation((Above.Inverse() * By * Above * Local.GetRotation()).GetNormalized());
	}

	FVector Place(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
	{
		FTransform T = Pose[Bone];
		for (FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(Bone); P.GetInt() != INDEX_NONE; P = Pose.GetParentBoneIndex(P)) T = T * Pose[P];
		return T.GetLocation();
	}

	/** The hand goes somewhere else, the elbow gives way, and the hand keeps its turn. */
	void Extend(FCompactPose& Pose, const FBoneContainer& Bones, const TCHAR* Arm, const TCHAR* Fore, const TCHAR* Hand, const FVector& By)
	{
		const FCompactPoseBoneIndex Upper = Find(Bones, Arm), Lower = Find(Bones, Fore), End = Find(Bones, Hand);
		if (Upper.GetInt() == INDEX_NONE || Lower.GetInt() == INDEX_NONE || End.GetInt() == INDEX_NONE) return;
		const FVector A = Place(Pose, Upper), B = Place(Pose, Lower), C = Place(Pose, End), Goal = C + By;
		const double L1 = FVector::Dist(A, B), L2 = FVector::Dist(B, C), D = FMath::Clamp(FVector::Dist(A, Goal), FMath::Abs(L1 - L2) + 1., (L1 + L2) * .998);
		const FVector N = (Goal - A).GetSafeNormal(), Bent = (B - A) - N * FVector::DotProduct(B - A, N), Bend = Bent.GetSafeNormal();
		if (N.IsNearlyZero() || Bend.IsNearlyZero()) return;
		const double Cos = FMath::Clamp((L1 * L1 + D * D - L2 * L2) / (2. * L1 * D), -1., 1.);
		const FVector B1 = A + N * L1 * Cos + Bend * L1 * FMath::Sqrt(1. - Cos * Cos), C1 = A + N * D;
		const FQuat Q1 = FQuat::FindBetweenVectors(B - A, B1 - A), Q2 = FQuat::FindBetweenVectors(C - B, C1 - B1);
		Turn(Pose, Upper, Q1); Turn(Pose, Lower, Q2 * Q1.Inverse()); Turn(Pose, End, Q2.Inverse());
	}
}

void FJadeAnimProxy::Comb(const FBoneContainer& Bones)
{
	Serial = Bones.GetSerialNumber();
	Strands.Reset();
	const TCHAR* Ends[] = { TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D") };
	const float Shares[] = { .55f, .75f, .45f, .35f };
	for (const TCHAR* Kind : { TEXT("Hair"), TEXT("Hair_back") })
		for (int32 N = 1; N <= 32; ++N)
			for (int32 E = 0; E < 4; ++E)
			{
				const FCompactPoseBoneIndex Bone = Find(Bones, *FString::Printf(TEXT("%s_%d_%s"), Kind, N, Ends[E]));
				if (Bone.GetInt() != INDEX_NONE) Strands.Add({ Bone, .80f + .40f * static_cast<float>(FMath::Frac(N * .618)), Shares[E] });
			}
}

void FJadeAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UJadeAnim* Anim = Cast<UJadeAnim>(InAnimInstance)) Pose = Anim->Pose;
}

bool FJadeAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	Mix(Pose.Whole, Output);
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Waist = Find(Bones, TEXT("Spine"));

	if (Pose.UpperWeight > .002f && Waist.GetInt() != INDEX_NONE)
	{
		FPoseContext Upper(Output);
		Upper.ResetToRefPose();
		if (Mix(Pose.Upper, Upper) > 0.f)
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				FCompactPoseBoneIndex P = Bone;   // parents come first, so this walk is short
				while (P.GetInt() > Waist.GetInt()) P = Output.Pose.GetParentBoneIndex(P);
				if (P == Waist) Output.Pose[Bone].BlendWith(Upper.Pose[Bone], Pose.UpperWeight);
			}
	}

	if (Pose.Grip && Pose.GripWeight > .002f)
	{
		const FCompactPoseBoneIndex Held = Find(Bones, TEXT("Rifle"));
		FPoseContext One(Output);
		One.ResetToRefPose();
		if (Held.GetInt() != INDEX_NONE && Mix({ { Pose.Grip, 1.f, 0.f } }, One) > 0.f) Output.Pose[Held].BlendWith(One.Pose[Held], Pose.GripWeight);
	}

	// In her mesh, forward is +Y and her left is +X, so a turn about +X looks up.
	const auto Up = [](const float Degrees) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)); };
	if (Pose.bEyes) Turn(Output.Pose, Find(Bones, TEXT("Spine2")), Up(Pose.Pitch + Pose.Kick));   // arms, rifle and eyes go together
	else
	{
		for (const TCHAR* Name : { TEXT("Spine"), TEXT("Spine1"), TEXT("Spine2") }) Turn(Output.Pose, Find(Bones, Name), Up(Pose.Pitch * .30f + Pose.Kick * .5f));
		Turn(Output.Pose, Find(Bones, TEXT("Head")), Up(Pose.Pitch * .10f));
	}

	if (!Pose.Reach.IsNearlyZero(.05))
	{
		Extend(Output.Pose, Bones, TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"), Pose.Reach);
		if (Pose.bBoth) Extend(Output.Pose, Bones, TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"), Pose.Reach);
	}
	if (!Pose.Look.IsNearlyZero(.05))
	{
		// the neck takes a part of it, the head most of the rest
		const FQuat Whole = FQuat(FVector::ZAxisVector, -FMath::DegreesToRadians(Pose.Look.X)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pose.Look.Y)), Neck = FQuat::Slerp(FQuat::Identity, Whole, .38), Head = FQuat::Slerp(FQuat::Identity, Whole, .80);
		Turn(Output.Pose, Find(Bones, TEXT("Neck")), Neck);
		Turn(Output.Pose, Find(Bones, TEXT("Head")), Head * Neck.Inverse());
	}

	if (!Pose.bEyes && !Pose.Sway.IsNearlyZero(1e-4))
	{
		if (Serial != Bones.GetSerialNumber()) Comb(Bones);
		const FVector Axis(Pose.Sway.Y, -Pose.Sway.X, 0.f), Along = Axis.GetSafeNormal();
		for (const FStrand& S : Strands) Turn(Output.Pose, S.Bone, FQuat(Along, Axis.Size() * S.Own * S.Share));
	}
	return true;
}
