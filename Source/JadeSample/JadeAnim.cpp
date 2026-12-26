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

	// In her mesh, forward is +Y and her left is +X, so a turn about +X looks up.
	const auto Up = [](const float Degrees) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)); };
	if (Pose.bEyes) Turn(Output.Pose, Find(Bones, TEXT("Spine2")), Up(Pose.Pitch + Pose.Kick));   // arms, rifle and eyes go together
	else
	{
		for (const TCHAR* Name : { TEXT("Spine"), TEXT("Spine1"), TEXT("Spine2") }) Turn(Output.Pose, Find(Bones, Name), Up(Pose.Pitch * .30f + Pose.Kick * .5f));
		Turn(Output.Pose, Find(Bones, TEXT("Head")), Up(Pose.Pitch * .10f));
	}

	if (!Pose.bEyes && !Pose.Sway.IsNearlyZero(1e-4))
	{
		if (Serial != Bones.GetSerialNumber()) Comb(Bones);
		const FVector Axis(Pose.Sway.Y, -Pose.Sway.X, 0.f), Along = Axis.GetSafeNormal();
		for (const FStrand& S : Strands) Turn(Output.Pose, S.Bone, FQuat(Along, Axis.Size() * S.Own * S.Share));
	}
	return true;
}
