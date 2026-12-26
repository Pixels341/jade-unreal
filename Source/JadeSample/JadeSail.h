// The parachute: three shapes, fourteen patterns, three colors and the smoke behind it. And the plane that everybody jumps out of.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeSail.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UAudioComponent;

/** What somebody has designed. The numbers count through the lists below. */
struct FJadeDesign
{
	int32 Shape = 0, Pattern = 3, A = 0, B = 8, C = 10, Smoke = 2;
	static constexpr int32 Shapes = 3;
	static constexpr int32 Patterns = 14;
	static constexpr int32 Colors = 12;
	static constexpr int32 Smokes = 9;
	static const TCHAR* ShapeName(int32 I);
	static const TCHAR* PatternName(int32 I);
	static const TCHAR* ColorName(int32 I);
	static const TCHAR* SmokeName(int32 I);
	static FLinearColor Color(int32 I);
	static FLinearColor SmokeColor(int32 I);
	void Clean();
	void Read();
	void Write() const;
	static FJadeDesign Any(FRandomStream& Dice);
	TArray<float> Numbers() const { return { float(Shape), float(Pattern), float(A), float(B), float(C), float(Smoke) }; }
	static FJadeDesign From(const TArray<float>& N, int32 At = 0);
	bool operator==(const FJadeDesign&) const = default;
};

UCLASS()
class JADESAMPLE_API AJadeSail : public AActor
{
	GENERATED_BODY()

public:
	AJadeSail();
	virtual void Tick(float DeltaSeconds) override;
	void Be(const FJadeDesign& New);
	const FJadeDesign& Is() const { return Design; }
	/** At: over the shoulders, where the lines meet. Open: 0 to 1. */
	void Place(const FVector& At, float Yaw, float Roll, float Pitch, float Open);
	/** Falls together and is gone. */
	void Drop();
	void Hide() { if (Gone <= 0.f) SetActorHiddenInGame(true); }

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cloth;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	FJadeDesign Design;
	bool bMade = false;
	float Gone = 0.f;
	FTransform Fell;
};

UCLASS()
class JADESAMPLE_API AJadePlane : public AActor
{
	GENERATED_BODY()

public:
	AJadePlane();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Ramp: 0 shut to 1 down. Ready: the lamps inside are green. */
	void Fly(const FVector& At, float Yaw, float Bank, float Ramp, bool bReady);
	/** A place inside for the nth of them, feet on the floor. */
	FVector Seat(int32 N) const;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Gate;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lamp;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Props;
	UPROPERTY() TObjectPtr<UAudioComponent> Sound;
	float Down = 0.f, Turn = 0.f, Goal = 0.f;
	bool bGreen = false;
};
