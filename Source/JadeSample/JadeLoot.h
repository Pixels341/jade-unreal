// What lies about in the battle: weapons, rounds, first aid, armor, claymores and crates. The computer of whoever hosts decides who gets a thing.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeArms.h"
#include "JadeLoot.generated.h"

class FJadeGround;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UCLASS()
class JADESAMPLE_API AJadeLoot : public AActor
{
	GENERATED_BODY()

public:
	enum EKind : int32 { Goshawk, Nightjar, Ammo, Medkit, Claymore, Armor, Crate, Lanner, Kinds };
	struct FItem
	{
		int32 Kind = Ammo, What = 0, By = -1;            // By: who of the computer's is on the way to it
		FVector At = FVector::ZeroVector;
		float Turn = 0.f, Age = 0.f, Opened = 0.f;
		bool bGone = false;
		TWeakObjectPtr<UStaticMeshComponent> Main, Lid;
	};

	AJadeLoot();
	virtual void Tick(float DeltaSeconds) override;

	/** Where everything lies, for a new round: kind, what is in it, place and turn, five numbers each. */
	static TArray<float> Plan(FRandomStream& Dice, const FJadeGround& Ground, const FVector2D& Mid, double R, int32 Crates, int32 Loose, const TArray<FVector2D>& Landings);
	void Clear();
	void Add(const TArray<float>& Numbers);
	/** The nearest one that somebody who stands there can take. */
	int32 Near(const FVector& Feet) const;
	void Remove(int32 I, bool bMine);
	/** What is in it. */
	static TArray<int32> Holds(const FItem& It);
	static const TCHAR* Name(int32 Kind);
	static EJadeGun Gun(int32 Kind) { return Kind == Goshawk ? EJadeGun::Rifle : Kind == Nightjar ? EJadeGun::Pistol : Kind == Lanner ? EJadeGun::Sniper : EJadeGun::None; }
	static FLinearColor Color(int32 Kind);
	static int32 Rounds(EJadeGun G) { return G == EJadeGun::Rifle ? 60 : G == EJadeGun::Pistol ? 36 : G == EJadeGun::Sniper ? 10 : 0; }

	TArray<FItem> All;

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Beams;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
	bool bStale = true;
	float Clock = 0.f;
	UStaticMeshComponent* Shape(const TCHAR* Model, const FVector& At, float Turn, float Size, bool bSolid);
};
