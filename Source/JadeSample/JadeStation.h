// The underground station Harbor Street, where the game Last Stop is played: its walls and places as plain numbers (Content/Jade/World/station.json, the plan its model was
// built with), the way through it for many at once, and the actor that shows it. Plain numbers are metres in the station's own frame: X along the platform, Y across it.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeStation.generated.h"

class UAudioComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USpotLightComponent;
class UStaticMeshComponent;

struct FJadeBlock { double X0, X1, Y0, Y1, Z0, Z1; bool bWall; };
struct FJadeSpot { FVector2D At = FVector2D::ZeroVector; double Z = 0., Turn = 0., Wide = 1.5; FString Title; };
struct FJadeLamp { FVector At; float Power; FLinearColor Color; };

class FJadePlan
{
public:
	static constexpr double X0 = -37.4, X1 = 39.4, Y0 = -19.68, Y1 = 15.52;

	TArray<FJadeBlock> Blocks;
	TArray<FJadeSpot> Dens, Ammo, Aid, Fires, Sparks, Drips, Starts, Zones;
	TArray<FJadeLamp> Lamps;
	bool Load();

	/** Outside of everything there is. */
	static bool Beyond(const FVector2D& P) { return P.X < X0 || P.X > X1 || P.Y < Y0 || P.Y > Y1; }
	/** Nothing stands within this distance. */
	bool Free(const FVector2D& P, double Pad) const;
	/** Moves a circle out of everything that stands there. */
	bool KeepOut(FVector2D& P, double Pad = .25, int32 Tries = 3) const;
	/** The first wall or thing on a line, as a distance; Reach if there is none. */
	double Cast(const FVector& From, const FVector& Way, double Reach) const;
	bool Sees(const FVector2D& A, const FVector2D& B, double Za = 1.45, double Zb = 1.2) const;
	/** The gates that only the dead come through. */
	static TConstArrayView<FBox2D> Gates();

private:
	TMap<int32, TArray<int32>> Cells;
	const TArray<int32>* Round(const FVector2D& P) const { return Cells.Find(FMath::FloorToInt32(P.X / 2.) * 4096 + FMath::FloorToInt32(P.Y / 2.)); }
};

/** The way to somewhere for many at once: every free square knows how far it still is. */
class FJadeField
{
public:
	void Make(const FJadePlan& Plan);
	void Flood(TConstArrayView<FVector2D> Goals);
	/** The direction to walk in from there, or nothing at the goal. */
	bool Way(const FVector2D& From, FVector2D& Out) const;
	bool Shut(const FVector2D& P) const { return bShut[Index(P)]; }
	double Metres(const FVector2D& P) const;

private:
	static constexpr double Cell = .4;
	int32 W = 0, H = 0;
	TArray<bool> bShut;
	TArray<uint16> Far;
	TArray<int32> Rings[8];
	int32 Index(const FVector2D& P) const;
	int32 Open(const FVector2D& P) const;
};

UCLASS()
class JADESAMPLE_API AJadeStation : public AActor
{
	GENERATED_BODY()

public:
	AJadeStation();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	/** Far away from the country, where nothing else is. */
	static const FVector Origin;
	static FVector World(const FVector2D& P, double Z = 0.) { return Origin + FVector(P.X, P.Y, Z) * 100.; }
	static FVector2D Plan2(const FVector& P) { return FVector2D(P.X - Origin.X, P.Y - Origin.Y) / 100.; }

	const FJadePlan& Plan() const { return Map; }
	/** Where the points count double right now; below 0: nowhere. */
	void Mark(int32 Zone);
	/** The markers over the boxes with ammunition and first aid: used ones are dark until the next wave. */
	void Spent(int32 Box, bool bYes);
	int32 BoxCount() const { return Map.Ammo.Num() + Map.Aid.Num(); }
	const FJadeSpot& Box(int32 I) const { return I < Map.Ammo.Num() ? Map.Ammo[I] : Map.Aid[I - Map.Ammo.Num()]; }
	bool IsAid(int32 I) const { return I >= Map.Ammo.Num(); }

private:
	FJadePlan Map;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shape;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Picture;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Signs;
	UPROPERTY() TObjectPtr<USpotLightComponent> Moon;
	UPROPERTY() TObjectPtr<UPointLightComponent> Fire;
	float Clock = 0.f;
	void Solid(const FVector& Lo, const FVector& Hi, bool bPeopleOnly = false);
};
