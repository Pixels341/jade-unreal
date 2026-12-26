#pragma once
#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "GameFramework/Actor.h"
#include "JadeMud.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

/** One mud hole: a fine net of heights that feet, bodies and wheels press into and that slowly flows level again. Metres, seen from its own corner. */
struct FJadePit
{
	static constexpr float Fine = .055f;                                    // the size of one little square
	static constexpr float Pool = -.105f;                                   // how high the puddles stand
	static constexpr float Deepest = -.34f;
	static constexpr float Keep = 110.f;                                    // so many seconds a print stays

	double X = 0., Z = 0., Rx = 0., Rz = 0., Turn = 0., Level = 0., X0 = 0., Z0 = 0.;
	int32 W = 0, H = 0;
	TArray<float> High, Rest, Much, Fresh;
	int32 Lo = 0, Hi = -1, Used0 = 0, Used1 = -1, At = 0;
	bool bMade = false;

	void Set(double InX, double InZ, double InRx, double InRz, double InTurn, double InLevel);
	void Make();
	bool Inside(double AtX, double AtZ) const { return AtX > X0 + Fine && AtZ > Z0 + Fine && AtX < X0 + (W - 2) * Fine && AtZ < Z0 + (H - 2) * Fine; }
	/** 0 to 1: how much mud there is. */
	float Amount(double AtX, double AtZ) const;
	float Read(const TArray<float>& Of, double AtX, double AtZ) const;
	bool Press(double AtX, double AtZ, double Dx, double Dz, float Long, float Wide, float Depth, float Rise, bool bRound, float Soft);
	void Flow(float Dt);
};

/** What the mud is like somewhere. Unreal's centimetres. */
struct FJadeMire
{
	float Much = 0.f;                                                      // 0 to 1
	float Water = 0.f;                                                     // cm of water over it
	double Bed = 0.;                                                       // how high the mud itself is there now
	double Top = 0.;                                                       // how high the mud stands there, and the water if there is any
	double Rest = 0.;                                                      // the same before anybody trod on it: that is what one walks on
};

/** All the mud of the country (JadeMud.cpp): the holes near you are there in full, the others wait. */
UCLASS()
class JADESAMPLE_API AJadeMud : public AActor
{
	GENERATED_BODY()
public:
	AJadeMud();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	static AJadeMud* Of(const UObject* Context);
	static float Noise(double X, double Z);

	/** The mud at a place. False where there is none. */
	bool Ask(const FVector& At, FJadeMire& Out) const;
	/** Something presses in: middle, the way it points, half its length and width, how deep (cm). */
	bool Press(const FVector& At, const FVector& Along, float Long, float Wide, float Depth, float Rise = .3f, bool bRound = false, float Soft = 1.f);
	/** A ring runs over the puddle. */
	void Ring(const FVector& At, float Power);
	/** Lumps and drops fly up: from where, how fast on the average, how many, how wide they scatter and how thick they are (cm). */
	void Fling(const FVector& From, const FVector& Speed, int32 Many, float Spread, float Size);
	void Throw(const FVector& From, const FVector& Speed, float Size);
	const TArray<FJadePit>& Holes() const { return Pits; }

private:
	struct FShown { int32 Pit = -1; UStaticMeshComponent* Mesh = nullptr; UTexture2D* Map = nullptr; UMaterialInstanceDynamic* Look = nullptr; };
	struct FRing { FVector2D At = FVector2D::ZeroVector; float T = 0.f, Power = 0.f; };
	struct FLump { FVector At = FVector::ZeroVector, V = FVector::ZeroVector; float Size = 1.f, T = 0.f; };
	FJadePit* Find(double X, double Z);
	const FJadePit* Find(double X, double Z) const;
	void Near(const FVector& Eye);
	void Show(int32 Which);
	void Hide(FShown& S);
	void Send(const FShown& S, int32 J0, int32 J1) const;
	void Lumps(float Dt);

	TArray<FJadePit> Pits;
	TArray<FShown> Shown;
	TArray<FRing> Rings;
	TArray<FLump> Flying;
	TSet<int32> Making;
	UPROPERTY() TArray<TObjectPtr<UObject>> Held;                          // so that nothing of the above is cleared away
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Drops;
	UPROPERTY() TObjectPtr<class UMaterialInterface> Surface;
	TSharedPtr<TQueue<TPair<int32, TSharedPtr<FJadePit>>, EQueueMode::Mpsc>> Done;
	float Due = 0.f;
};
