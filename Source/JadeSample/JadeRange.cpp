#include "JadeRange.h"
#include "JadeFx.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

AJadeRange::AJadeRange()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AJadeRange::Open(UWorld& World)
{
	for (TActorIterator<AJadeRange> It(&World); It; ++It) return;
	// what stands there in the map is one piece in which nothing moves; the bales behind it stay
	for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		if (UStaticMeshComponent* C = It->GetStaticMeshComponent(); C && C->GetStaticMesh() && C->GetStaticMesh()->GetName().StartsWith(TEXT("Shooting_range_0"))) { It->SetActorHiddenInGame(true); It->SetActorEnableCollision(false); }
	World.SpawnActor<AJadeRange>(FVector(-1000., -2460., 0.), FRotator::ZeroRotator);
}

UStaticMeshComponent* AJadeRange::Put(const TCHAR* Model, const FVector& At, float Yaw, bool bHit)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Gun/%s.%s"), Model, Model)));
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
	C->SetCollisionEnabled(bHit ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	C->SetCollisionResponseToAllChannels(ECR_Ignore);
	C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	C->RegisterComponent();
	Shapes.Add(C);
	return C;
}

void AJadeRange::BeginPlay()
{
	Super::BeginPlay();
	const auto Add = [this](UStaticMeshComponent* C, ESort Sort) -> FItem& { FItem& I = Items.AddDefaulted_GetRef(); I.Shape = C; I.Sort = Sort; I.Home = C->GetRelativeTransform(); return I; };
	for (const float X : { -295.f, -195.f, -95.f }) { Put(TEXT("Stand"), FVector(X, 5., 0.)); Add(Put(TEXT("Plate"), FVector(X, 17., 139. - 15.8)), ESort::Plate); }
	for (const float X : { -245.f, -145.f }) { Put(TEXT("Popper_foot"), FVector(X, -100., 2.8)); Add(Put(TEXT("Popper"), FVector(X, -100., 3.5)), ESort::Popper); }
	Put(TEXT("Bench"), FVector(125., 0., 0.));
	const TCHAR* Row[] = { TEXT("Bottle"), TEXT("Can_red"), TEXT("Bottle_brown"), TEXT("Can_blue") };
	for (int32 I = 0; I < 8; ++I) { const bool bCan = (I & 1) != 0; FItem& One = Add(Put(Row[I % 4], FVector(25. + I * 28.5, -2. + 5. * (I % 2), 80.7), I * 57.f), bCan ? ESort::Can : ESort::Bottle); One.bBrown = I % 4 == 2; }
	Put(TEXT("Board"), FVector(345., -55., 0.));
	Rings = Put(TEXT("Board"), FVector(345., -51.6, 120.));
	Rings->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Rings->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Rings.M_Rings")));
	Rings->SetRelativeRotation(FRotationMatrix::MakeFromZX(FVector::YAxisVector, FVector::XAxisVector).ToQuat());
	Rings->SetRelativeScale3D(FVector(1.12));
	Add(Rings, ESort::Board);
	const auto Solid = [this](const FVector& At, const FVector& Half) { UBoxComponent* B = NewObject<UBoxComponent>(this); B->SetBoxExtent(Half); B->SetupAttachment(RootComponent); B->SetRelativeLocation(At); B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); B->SetCollisionResponseToAllChannels(ECR_Block); B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); B->SetHiddenInGame(true); B->RegisterComponent(); };
	Solid(FVector(125., 0., 40.), FVector(118., 24., 40.));
	Solid(FVector(-195., 0., 60.), FVector(135., 14., 60.));
	Solid(FVector(345., -55., 70.), FVector(62., 8., 70.));
}

FString AJadeRange::Struck(const FHitResult& Hit, const FVector& Way)
{
	FItem* I = Items.FindByPredicate([&Hit](const FItem& One) { return One.Shape == Hit.GetComponent(); });
	if (!I) return FString();
	const FVector At = Hit.ImpactPoint;
	switch (I->Sort)
	{
	case ESort::Plate: I->Rate += 5.6f * (Way.Y < 0. ? -1.f : 1.f); AJadeFx::Say(this, TEXT("Clank"), At, .9f, 9000.f, FMath::FRandRange(1.3f, 1.5f)); return TEXT("Plate");
	case ESort::Popper: if (I->Wait > 0.f) return FString(); I->Rate = -2.2f; I->Wait = .01f; AJadeFx::Say(this, TEXT("Clank"), At, .9f, 9000.f, 1.15f); return TEXT("Down");
	case ESort::Can:
		I->bMoving = true; I->Wait = FMath::Max(I->Wait, .01f);
		I->Speed += Way * FMath::FRandRange(340.f, 500.f) + FVector(FMath::FRandRange(-45.f, 45.f), 0., FMath::FRandRange(230.f, 330.f));
		I->Turning = FVector(FMath::FRandRange(8.f, 14.f), FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-6.f, 6.f));
		AJadeFx::Say(this, TEXT("Clank"), At, .5f, 5000.f, 2.1f);
		return TEXT("Can");
	case ESort::Bottle:
		if (!I->Shape->IsVisible()) return FString();
		I->Shape->SetVisibility(false); I->Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->Wait = .01f;
		if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) for (int32 N = 0; N < 26; ++N) Fx->Puff(I->Shape->GetComponentLocation() + FVector(0., 0., FMath::FRandRange(2.f, 20.f)), Way * FMath::FRandRange(20.f, 200.f) + FMath::VRand() * 190.f + FVector(0., 0., 60.), I->bBrown ? FLinearColor(.16f, .07f, .02f) : FLinearColor(.08f, .30f, .14f), FMath::FRandRange(.8f, 2.f), 0.f, FMath::FRandRange(.4f, .8f), .9f, 0.f, -700.f, .6f);
		AJadeFx::Say(this, TEXT("Crack"), At, .9f, 6000.f, 1.7f);
		return TEXT("Bottle");
	default:
		AJadeFx::Say(this, TEXT("Hit_body"), At, .6f, 5000.f);
		const FVector Off = At - Rings->GetComponentLocation();
		const float R = static_cast<float>(FVector2D(Off.X, Off.Z).Size()) / 56.f * 512.f / 500.f;
		if (R > 1.f) return FString();
		const int32 N = FMath::Clamp(10 - FMath::FloorToInt(R * 10.f), 1, 10);
		return N == 10 ? FString(TEXT("Bullseye, 10")) : FString::Printf(TEXT("%d points"), N);
	}
}

void AJadeRange::Tick(float Dt)
{
	Super::Tick(Dt);
	Dt = FMath::Min(Dt, .05f);
	for (FItem& I : Items)
	{
		if (I.Sort == ESort::Plate && (I.Rate != 0.f || I.Angle != 0.f))
		{
			I.Rate += (-I.Angle * 34.f - I.Rate * .75f) * Dt; I.Angle += I.Rate * Dt;
			if (FMath::Abs(I.Angle) + FMath::Abs(I.Rate) < .004f) I.Angle = I.Rate = 0.f;
			const FQuat Q(FVector::XAxisVector, -I.Angle);              // it hangs from a hook above it
			I.Shape->SetRelativeLocationAndRotation(I.Home.GetLocation() + FVector(0., 0., 15.8) - Q.RotateVector(FVector(0., 0., 15.8)), Q * I.Home.GetRotation());
		}
		else if (I.Sort == ESort::Popper && I.Wait > 0.f)
		{
			I.Wait += Dt;
			if (I.Wait < 4.f)
			{
				I.Rate -= 9.f * FMath::Max(.2f, FMath::Sin(-I.Angle)) * Dt;
				I.Angle = FMath::Max(-1.52f, I.Angle + I.Rate * Dt);
				if (I.Angle <= -1.52f) { if (I.Rate < -1.f) AJadeFx::Say(this, TEXT("Clank"), I.Shape->GetComponentLocation(), .5f, 3000.f, .8f); I.Rate = 0.f; }
			}
			else { I.Angle = FMath::Min(0.f, I.Angle + Dt * 1.7f); if (I.Angle == 0.f) { I.Wait = 0.f; I.Rate = 0.f; } }
			I.Shape->SetRelativeRotation(FQuat(FVector::XAxisVector, -I.Angle) * I.Home.GetRotation());
		}
		else if (I.Sort == ESort::Can || I.Sort == ESort::Bottle)
		{
			if (I.bMoving)
			{
				I.Speed.Z -= 981. * Dt;
				FVector At = I.Shape->GetRelativeLocation() + I.Speed * Dt;
				if (At.Y < -160. && At.Z < 130.) { At.Y = -160.; I.Speed.Y *= -.25; }
				if (At.Z < 3.3) { At.Z = 3.3; I.Speed = FVector(I.Speed.X * .6, I.Speed.Y * .6, FMath::Abs(I.Speed.Z) * .3); I.Turning *= .6; if (I.Speed.Size() < 30.) { I.bMoving = false; I.Speed = FVector::ZeroVector; } }
				I.Shape->SetRelativeLocationAndRotation(At, FQuat(I.Turning.GetSafeNormal(), I.Turning.Size() * Dt) * I.Shape->GetRelativeRotation().Quaternion());
			}
			if (I.Wait > 0.f && (I.Wait += Dt) > 12.f && !I.bMoving) { I.Wait = 0.f; I.Shape->SetRelativeTransform(I.Home); I.Shape->SetVisibility(true); I.Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly); }
		}
	}
}
