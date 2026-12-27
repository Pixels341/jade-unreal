// The wash place beside the paint shop: a reel, a long hose that lies and drags on the ground, a spray gun that anybody can take, the water, and what gets clean and wet from it.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeHose.generated.h"

class AJadeCar;
class AJadeCharacter;
class UAudioComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/** The hose: a chain of points, centimetres. The first one is at the reel, the last one at the gun. */
struct FJadeRope
{
	static constexpr int32 N = 88;
	static constexpr double R = 1.25;
	FVector P[N], Q[N];
	double Low[N], Long = 150., Wound = 0., Pulled = 1., Tight = 1.;
	float Left = 0.f, Rest = 0.f;

	/** Straight from one end to the other, with a belly that hangs down. */
	void Lay(const FVector& A, const FVector& B, double InLong);
	/** B: nothing if it lies loose. Push moves a point out of what stands there. */
	void Step(float Dt, const FVector& A, const FVector* B, TFunctionRef<bool(FVector&)> Push);
	/** It comes off the reel when it gets tight, and is wound up slowly when there is much to spare. Gives how much came off. */
	double Feed(float Dt, double Apart);

private:
	void Once(double H, const FVector& A, const FVector* B, TFunctionRef<bool(FVector&)> Push);
	void Even(bool bLoose);
	void Pull(int32 I, int32 J, double D, double K, bool bOnly = false);
};

UCLASS()
class JADESAMPLE_API AJadeHose : public AActor
{
	GENERATED_BODY()

public:
	AJadeHose();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static AJadeHose* Of(const UObject* World);

	/** What E does with it for whoever stands there; empty if nothing. */
	const TCHAR* Offers(const AJadeCharacter& Who) const;
	/** Takes it or hangs it up. False: E is for something else. */
	bool Use(AJadeCharacter& Who);
	AJadeCharacter* Holder() const { return Owner1.Get(); }
	/** How clean the vehicle is that is being washed, for the screen; empty if none is. */
	FString Readout() const;
	FString Note() const;

private:
	struct FHit { bool bAny = false, bGround = false, bWater = false; FVector At, Out, Way; double Far = 0.; AJadeCar* Car = nullptr; AJadeCharacter* Who = nullptr; };
	struct FSpot { TObjectPtr<UDecalComponent> Mark; TObjectPtr<UMaterialInstanceDynamic> Look; float Much = 0.f, Mud = 0.f; FIntPoint Cell = FIntPoint(MAX_int32, 0); };

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Line;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Jet;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Loose;         // the gun, sliding back behind the hose
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Loops;       // the jet, water on a vehicle, water on anything else
	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> Marks;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Water;
	TWeakObjectPtr<AActor> Hung;                                // the gun in its cup
	TWeakObjectPtr<AJadeCharacter> Owner1;
	TArray<TWeakObjectPtr<AJadeCar>> Near;
	TArray<FSpot> Spots;
	FJadeRope Rope;
	FVector End = FVector::ZeroVector, Post = FVector::ZeroVector;
	double Turned = 0.;
	float Winding = -1.f, Idle = 0.f, On = 0.f, Flow = 0.f, Told = 0.f, Cold = 0.f, Stay = 0.f, Left = 1.f, Drops = 0.f, Puffs = 0.f, Muddy = 0.f, Look2 = 0.f;
	bool bStill = false, bTaught = false, bHinted = false;
	TWeakObjectPtr<AJadeCar> Washing;

	FVector Outlet() const;
	void Home();
	void Carry(float Dt);
	void Draw();
	void Wind(double More);
	void Around(float Dt);
	void Pour(AJadeCharacter& Who, float Dt);
	FHit Flight(const FVector& From, const FVector& Way, double Speed, double Far, const AJadeCharacter& Who) const;
	void Stream(const FVector& From, const FVector& Way, double Speed, double Far, float Wide, bool bEnds);
	void Wet(const FVector& At, float Much, float Mud);
	void Dry(float Dt);
	void Sound(float Level, float Metal, float Else, const FVector& At);
};
