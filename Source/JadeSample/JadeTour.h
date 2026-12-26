// For testing without hands: "-JadeTour=file" plays a list of key presses and takes pictures. See Tools/tours.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "JadeTour.generated.h"

struct FMinimalViewInfo;

/** A camera that stands around whoever is played, instead of the game's own. */
struct FJadeOrbit
{
	static bool bOn;
	static float Yaw, Pitch, Far, High, Fov;
	static bool Apply(const AActor& Who, FMinimalViewInfo& Out);
};

UCLASS()
class JADESAMPLE_API UJadeTour : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UJadeTour, STATGROUP_Tickables); }

private:
	TArray<FString> Lines;
	int32 At = 0, Pictures = 0;
	float Wait = 0.f;
	double Since = 0.;
	bool bHunt = false;             // aims at the nearest of the dead by itself
	int32 Frames = 0;
	float Worst = 0.f, Patience = 0.f;

	void Do(const TArray<FString>& Words, const FString& Line);
	void Key(const FString& Name, bool bDown) const;
};
