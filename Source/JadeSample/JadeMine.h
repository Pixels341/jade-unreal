// The claymore: set down in front of somebody, it goes off when another one walks in front of it. Only the computer of its owner works out who is hurt.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeMine.generated.h"

class AJadeCharacter;
class UStaticMeshComponent;

UCLASS()
class JADESAMPLE_API AJadeMine : public AActor
{
	GENERATED_BODY()

public:
	AJadeMine();
	virtual void Tick(float DeltaSeconds) override;

	/** Seat: whose it is, Mine for the one who plays here. */
	static AJadeMine* Put(UWorld& World, const FVector& At, float Yaw, int32 Seat, int32 Number, bool bOwn);
	static AJadeMine* Find(UWorld& World, int32 Seat, int32 Number);
	/** The own one that can be taken back from here. */
	static AJadeMine* Near(UWorld& World, const FVector& From);
	static void Clear(UWorld& World);
	/** What the others say about theirs. */
	static void Hear(UWorld& World, int32 From, const TArray<float>& Numbers);

	/** A shot met it. */
	void Struck();
	void TakeBack(AJadeCharacter& Who);
	void Boom(bool bTell);
	static float Harm(float Yaw, const FVector& To);

	int32 Seat = 0, Number = 0;
	bool bOwn = false;
	static constexpr float Arm = 1.3f;
	static constexpr float Reach = 330.f;
	static constexpr float Wide = .95f;
	static constexpr float Blast = 650.f;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shape;
	float Age = 0.f, Fuse = -1.f;
	bool bGone = false;
};
