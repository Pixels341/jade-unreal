// The houses one can walk into: what is inside, the doors that open by themselves, and the lamps. The plans come from Tools/from-game/rooms.mjs.
// Places in a house are written as in the browser game: a to the side, b out through the front (inside is less than nothing), h up, in metres.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeHouse.generated.h"

class AJadeCharacter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

UCLASS()
class JADESAMPLE_API AJadeHouse : public AActor
{
	GENERATED_BODY()

public:
	AJadeHouse();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	FVector Spot(double A, double B, double H) const { return GetActorTransform().TransformPosition(FVector(A, B, H) * 100.); }
	/** The other way round, metres. */
	FVector In(const FVector& P) const { return GetActorTransform().InverseTransformPosition(P) / 100.; }
	/** Which way something looks that points along a and b. */
	double Facing(double A, double B) const { return GetActorTransform().TransformVectorNoScale(FVector(A, B, 0.)).Rotation().Yaw; }
	bool Holds(const FVector& P, double Pad = 0.) const;

protected:
	struct FLeaf { TArray<TObjectPtr<UStaticMeshComponent>> Parts; FVector At; double Turn = 0., Slide = 0.; };
	struct FLamp { FVector At; float Power, Reach; bool bShade; FLinearColor Color = FLinearColor(1.f, .86f, .68f); };

	FString Id;
	const TCHAR* Bell = TEXT("Bell");
	const TCHAR* Shut = TEXT("Latch");
	TArray<FLamp> Lamps;
	TArray<double> Stations;
	double Half = 4., Deep = 7., Top = 3., Floor = .15, Eye = 1e9;      // Eye: how far away the camera is, metres

	/** Something from the map comes into the hands of this house: the one there goes away. Gives where it stood. */
	TArray<FTransform> Take(const FString& Model);
	TArray<UStaticMeshComponent*> Put(const FString& Folder, const FString& Model, bool bSolid);

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> All;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FLeaf> Leaves;
	FVector Door = FVector(0., .5, 2.1);
	float Open = 0.f;
	bool bOpening = false, bLit = false;
	void Doors(float Dt);
};

/** The barber shop: three chairs, their mirrors, and the turning pole outside. */
UCLASS()
class JADESAMPLE_API AJadeSalon : public AJadeHouse
{
	GENERATED_BODY()

public:
	static constexpr int32 Chairs = 3;
	static constexpr double Lifted = .16;
	static constexpr double ChairA = -2.75;                      // where the chairs stand, and how much higher than the floor the feet of somebody are who sits there

	AJadeSalon();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	static AJadeSalon* Of(const UObject* World);

	/** The chair in reach that nobody sits in, or -1. */
	int32 Free(const AJadeCharacter& Who) const;
	/** E: takes the seat. False if E is for something else. */
	bool Use(AJadeCharacter& Who);
	void Leave(AJadeCharacter& Who);
	/** Where somebody in this chair is: under the feet. */
	FVector Seat(int32 Chair) const { return Spot(ChairA, Stations.IsValidIndex(Chair) ? Stations[Chair] : 0., Floor + Lifted); }
	/** The camera behind the shoulder, with the face in the mirror. Yaw and Pitch: how far the player has looked around, degrees. */
	void Watch(int32 Chair, float Yaw, float Pitch, FVector& At, FVector& To) const;
	FString Note() const;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stools;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pole;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Glass;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Eye2;
	UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Pictures;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
	TArray<FQuat> Bases;
	double Turned[Chairs] = {};
	float Spun = 0.f, Snips = 0.f;
	int32 Drawn[Chairs] = {}, Live = -1;
	float Pause = 0.f;
	void Mirror(int32 Which, const FVector& From);
	AJadeCharacter* In2(int32 Chair) const;
};
