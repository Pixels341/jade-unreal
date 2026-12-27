// Grass, tufts and small flowers. They are not stored anywhere: they grow around whoever looks, square by square, where the map says that something grows.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeMeadow.generated.h"

class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UStaticMesh;

UCLASS()
class JADESAMPLE_API AJadeMeadow : public AActor
{
	GENERATED_BODY()

public:
	AJadeMeadow();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	/** Which map it reads, where that map lies, and what it grows on. Set before it begins; the country's own if nothing is said. */
	FString File = TEXT("meadow.bin");
	FVector Shift = FVector::ZeroVector;
	void On(UPrimitiveComponent* What) { Ground.Add(What); }
	/** How much grows somewhere: 0 nothing, 1 as much as anywhere. */
	float Thick(const FVector& At) const { uint8 Marks = 0; return Map.Num() ? Grows(static_cast<float>(At.X - Shift.X) * .01f, static_cast<float>(At.Y - Shift.Y) * .01f, Marks) : 0.f; }

private:
	enum { Kinds = 9 };
	struct FPatch { TObjectPtr<UInstancedStaticMeshComponent> Of[4]; FIntPoint At = FIntPoint(MAX_int32, 0); bool bUsed = false; };
	/** One sort of growth: Cell is the width of a square in metres that holds one or two plants, Side how many squares a patch has on a side, Reach how far it is shown. */
	struct FCarpet { float Cell; int32 Side; float Reach; int32 First, Many; TArray<FPatch> Patches; TSet<FIntPoint> There; };
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Models;
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Ground;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> All;
	TArray<FCarpet> Carpets;

	/** From the map: how much grows (0 to 255), and whether it is mown (1) or in the woods (2). Metres. */
	TArray<uint8> Map;
	float X0 = 0.f, Z0 = 0.f, Wide = 1.f;
	int32 Nx = 0, Nz = 0;

	float Grows(float X, float Z, uint8& Marks) const;
	bool Rest(float X, float Z, float Turn, float Size, float Tall, float Sink, FTransform& Out) const;
	void Grow(int32 Which, FPatch& P, const FIntPoint& At);
};
