// A hairstyle in motion. Its locks hang on chains of bones that swing after the head, lie on the shoulders and fall; single strands lag behind on top of that,
// which the surface does by itself from a few numbers (M_Strand in Tools/build_sample.py). The hair and the chains come out of Tools/from-game/hair.mjs.
#pragma once
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "JadeHair.generated.h"

class USkeletalMeshComponent;

UCLASS()
class JADESAMPLE_API UJadeHair : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UJadeHair();
	/** Puts a hairstyle on a head, like Jade_waves. An empty name takes it off. False if there is none. */
	bool Put(USkeletalMeshComponent* On, const FString& Name);
	/** Scalp: how much of the color shows on the skin. Rough: how dull a strand is. */
	void Paint(const FLinearColor& Color, float Scalp, float Rough);
	/** After a jump to another place nothing swings. */
	void Settle() { bFresh = true; }
	bool Worn() const { return !Style.IsEmpty(); }
	const FString& Name() const { return Style; }
	virtual void TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Function) override;

private:
	struct FJoint { FVector Home, Axis; float Long = 0.f, Stiff = 0.f; int32 Up = INDEX_NONE; FVector Tip = FVector::ZeroVector, Rate = FVector::ZeroVector, At = FVector::ZeroVector; FQuat Turn = FQuat::Identity; };
	struct FRound { int32 Bone = 0; FVector A, B, NowA, NowB; float R = 0.f; };
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	FString Style;
	TArray<FJoint> Joints;                               // metres, z up; Home as the body was scanned
	TArray<FRound> Rounds;                               // what hair lies on
	int32 Bones[3] = {}, Mine[3] = {};                   // head, neck and chest: on the body, and here
	FVector Spots[3];
	TArray<int32> Own;                                   // the bone here of every joint
	TMap<int32, FTransform> Back;                        // the place of a bone at rest, undone
	float Size = 1.f, Drag = .5f, Fall = .3f, Clock = 0.f, Yaw = 0.f, Spin = 0.f, SpinRate = 0.f;
	bool bFresh = true;
	FVector Was = FVector::ZeroVector, Go = FVector::ZeroVector, Crown = FVector::ZeroVector, CrownGo = FVector::ZeroVector, Lag = FVector::ZeroVector, LagRate = FVector::ZeroVector;
	FTransform Head;                                     // how the head carried everything a moment ago

	void Move(float Dt);
	void Strands(float Dt, const FVector& Top, float NowYaw);
};
