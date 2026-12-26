// The shooting range on the car park: steel plates that swing, figures that fall over, cans, bottles and a target with rings.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeRange.generated.h"

class UStaticMeshComponent;

UCLASS()
class JADESAMPLE_API AJadeRange : public AActor
{
	GENERATED_BODY()

public:
	AJadeRange();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Puts it up where it belongs. */
	static void Open(UWorld& World);
	/** One of the targets was hit. Gives what to say about it. */
	FString Struck(const FHitResult& Hit, const FVector& Way);

private:
	enum class ESort : uint8 { Plate, Popper, Can, Bottle, Board };
	struct FItem { UStaticMeshComponent* Shape; ESort Sort; FTransform Home; float Angle = 0.f, Rate = 0.f, Wait = 0.f; FVector Speed = FVector::ZeroVector, Turning = FVector::ZeroVector; bool bMoving = false, bBrown = false; };
	UStaticMeshComponent* Put(const TCHAR* Model, const FVector& At, float Yaw = 0.f, bool bHit = true);
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rings;
	TArray<FItem> Items;
};
