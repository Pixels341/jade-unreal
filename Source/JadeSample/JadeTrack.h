// The race circuit as it is seen: the models of Tools/from-game/land.mjs (track), the red lights over the start, flags, the crowd, the lamps at night. It is only there during a race.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeCourse.h"
#include "JadeTrack.generated.h"

class AJadeMeadow;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USpotLightComponent;
class UStaticMeshComponent;

UCLASS()
class JADESAMPLE_API AJadeTrack : public AActor
{
	GENERATED_BODY()

public:
	AJadeTrack();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	FJadeCourse Course;
	/** How many of the five red lights are on. */
	void Signal(int32 Lit);
	void Night(bool bOn);
	/** How much the crowd is moving, 0 to 1. */
	float Cheer = .4f;

private:
	struct FMast { FVector2D At; float Turn; };
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Jade") TObjectPtr<UPostProcessComponent> Picture;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Crowd;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flags;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Reds;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Lamps;
	UPROPERTY() TObjectPtr<UAudioComponent> Noise;
	UPROPERTY() TObjectPtr<AJadeMeadow> Grass;
	TArray<float> FlagTurn;
	float Clock = 0.f, Sun = 0.f, SunWarm = 0.f;
	bool bNight = false;

	TArray<FMast> Masts() const;
	void Things();
	void Lights();
};
