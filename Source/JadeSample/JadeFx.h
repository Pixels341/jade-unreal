// Smoke, dust, sparks, fire and empty casings: soft little sheets that always face the camera, all drawn in one go.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeFx.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USoundBase;

UCLASS()
class JADESAMPLE_API AJadeFx : public AActor
{
	GENERATED_BODY()

public:
	AJadeFx();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world; it is made when somebody needs it for the first time. */
	static AJadeFx* Of(UWorld* World);

	/** One soft sheet. Size and how much it grows are in centimetres, Glow above 0 shines by itself. */
	void Puff(const FVector& At, const FVector& Speed, const FLinearColor& Color, float Size, float Grow, float Life, float Strength, float Glow = 0.f, float Rise = 0.f, float Drag = 2.f);
	/** Where a shot goes in. */
	void Impact(const FVector& At, const FVector& Out, bool bBody = false);
	void Boom(const FVector& At, const FVector& Way);
	void Casing(const FVector& At, const FQuat& Turn, const FVector& Speed, bool bLong);
	/** A sound in the world, by its name. */
	static void Say(const UObject* World, const TCHAR* Name, const FVector& At, float Power = 1.f, float Reach = 3000.f, float Pitch = 1.f);
	/** A sound for the one who plays here. */
	static void Say2D(const UObject* World, const TCHAR* Name, float Power = 1.f, float Pitch = 1.f);

private:
	static constexpr int32 Many = 900;
	static constexpr int32 Shells = 28;
	struct FPuff { FVector At, Speed; FLinearColor Color; float Size, Grow, Life, Age = 99.f, Strength, Glow, Rise, Drag, Spin; };
	struct FShell { FVector At, Speed, Turning; FQuat Turn = FQuat::Identity; float Age = 99.f, Long = 1.f; bool bRang = false; };
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sheets;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Brass;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	FPuff All[Many];
	FShell Loose[Shells];
	int32 Next = 0, NextShell = 0;
	bool bBusy = false, bShells = false;
	float Bright = 0.f;
};
