#include "JadeCrowd.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AJadeCrowd::AJadeCrowd()
{
	Copies = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Copies"));
	Copies->SetMobility(EComponentMobility::Static);
	RootComponent = Copies;
}

void AJadeCrowd::Fill(UStaticMesh* InModel, const TArray<FTransform>& InPlaces, bool bInSolid)
{
	Modify();
	Model = InModel;
	Places = InPlaces;
	bSolid = bInSolid;
	Build();
}

void AJadeCrowd::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AJadeCrowd::Build()
{
	Copies->ClearInstances();
	Copies->SetStaticMesh(Model);
	Copies->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	if (Model) Copies->AddInstances(Places, false, true);
}
