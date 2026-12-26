// Plays the movements that were recorded from the browser game and mixes them: no animation blueprint is needed.
#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "BoneIndices.h"
#include "JadeAnim.generated.h"

class UAnimSequence;

/** One recorded movement, where it is and how much of it is seen. */
struct FJadeLayer
{
	const UAnimSequence* Clip = nullptr;
	float Weight = 0.f;
	float Time = 0.f;
};
using FJadeLayers = TArray<FJadeLayer, TInlineAllocator<10>>;

/** Everything one picture of her needs. */
struct FJadePose
{
	FJadeLayers Whole;            // the whole body
	FJadeLayers Upper;            // from the waist up, over the other one
	float UpperWeight = 0.f;
	const UAnimSequence* Grip = nullptr;      // the weapon lies in the right hand as it does in this movement
	float GripWeight = 0.f;
	float Pitch = 0.f;            // degrees, up is positive
	float Kick = 0.f;             // degrees of recoil
	bool bEyes = false;           // seen through her own eyes
	FVector2D Sway = FVector2D::ZeroVector;   // how far the hair lags behind, radians
	FVector Reach = FVector::ZeroVector;      // the right hand, and with it what it holds, goes this much further: to the left, forward, up
	bool bBoth = false;                       // and the left hand with it
	FVector2D Look = FVector2D::ZeroVector;   // the head: degrees to the left and up
};

USTRUCT()
struct FJadeAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FJadeAnimProxy() {}
	explicit FJadeAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FJadePose Pose;

private:
	/** The bones of the hair on this body and how far each one swings. Looked up once per body. */
	struct FStrand { FCompactPoseBoneIndex Bone; float Own, Share; };
	TArray<FStrand> Strands;
	int32 Serial = -1;
	void Comb(const FBoneContainer& Bones);
};

UCLASS(Transient)
class JADESAMPLE_API UJadeAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Written by the character on the game thread, read by the proxy. */
	FJadePose Pose;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FJadeAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
};
