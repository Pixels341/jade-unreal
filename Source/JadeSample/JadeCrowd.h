// One model that stands in many places. The import script fills it in; the copies are made here.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JadeCrowd.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS()
class JADESAMPLE_API AJadeCrowd : public AActor
{
	GENERATED_BODY()

public:
	AJadeCrowd();
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Writes everything in one go, for the import script. */
	UFUNCTION(BlueprintCallable, Category = "Jade")
	void Fill(UStaticMesh* InModel, const TArray<FTransform>& InPlaces, bool bInSolid);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jade")
	TObjectPtr<UStaticMesh> Model;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jade")
	TArray<FTransform> Places;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jade")
	bool bSolid = true;

private:
	UPROPERTY(VisibleAnywhere, Category = "Jade")
	TObjectPtr<UInstancedStaticMeshComponent> Copies;

	void Build();
};
