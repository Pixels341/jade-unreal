// A skirt in motion. Its cloth hangs on a grid of places: the two upper rows go with the waist, the others fall, swing and are pushed by the legs.
// To Unreal the grid is a skeleton of its own, so the skirt is drawn like any other piece of clothing. The grids come out of Tools/from-game/outfits.mjs.
#pragma once
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "JadeSkirt.generated.h"

class USkeletalMeshComponent;

UCLASS()
class JADESAMPLE_API UJadeSkirt : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UJadeSkirt();
	/** Hangs the skirt of an outfit on a body. False if there is none. */
	bool Hang(USkeletalMeshComponent* On, const FString& Name);
	virtual void TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Function) override;

private:
	struct FLink { int32 A, B; float Rest, Most, WeightA, WeightB, Back; };
	using FLeg = FVector[3];
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	int32 Rows = 0, Cols = 0, N = 0;
	bool bDrape = false, bFresh = true;
	float Leg = 1.f, Boot = 0.f, Size = 1.f, Calm = 0.f, Yaw = 0.f, Now = 0.f;
	TArray<FVector> Rest, Scan, X, V, Old, Goal;         // metres, z up; Rest and Scan against the body (standing on the ground, and as its bones were scanned), the others in the world
	TArray<float> Wide, Hold, Near[2][2];
	TArray<uint8> Joint, Weight;
	TArray<int32> Used, Firm;
	int32 Hips = 0, LegBones[2][3] = {};
	TArray<FTransform> Bones, Back;                      // how every used bone carries the body, now; and its place at rest, undone
	TArray<FLink> Links;
	TArray<FMatrix> Turn;                                // how the cloth lies at rest, at every place
	FVector Was = FVector::ZeroVector, Go = FVector::ZeroVector, Pull = FVector::ZeroVector, LegWas[2][3];

	void Frames(const TArray<FVector>& P, TArray<FMatrix>& Out) const;
	void Move(float Dt);
	void Push(const FLeg* Legs, float Low);
	void Show();
};
