#include "JadeFx.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

AJadeFx::AJadeFx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Made = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* I = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		I->SetupAttachment(RootComponent);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(false);
		I->SetAffectDistanceFieldLighting(false);
		return I;
	};
	Sheets = Made(TEXT("Sheets"));
	Sheets->NumCustomDataFloats = 6;
	Brass = Made(TEXT("Brass"));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetLightColor(FLinearColor(1.f, .62f, .26f));
	Light->SetAttenuationRadius(1800.f);
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
}

AJadeFx* AJadeFx::Of(UWorld* World)
{
	if (!World || !World->IsGameWorld()) return nullptr;
	for (TActorIterator<AJadeFx> It(World); It; ++It) return *It;
	return World->SpawnActor<AJadeFx>();
}

void AJadeFx::BeginPlay()
{
	Super::BeginPlay();
	const FTransform Away(FQuat::Identity, FVector(0., 0., -90000.), FVector::ZeroVector);
	Sheets->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Sheets->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Puff.M_Puff")));
	Brass->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Brass->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/Guns/MI_gun_brass.MI_gun_brass")));
	TArray<FTransform> List;
	List.Init(Away, Many);
	Sheets->AddInstances(List, false, true);
	List.Init(Away, Shells);
	Brass->AddInstances(List, false, true);
}

void AJadeFx::Puff(const FVector& At, const FVector& Speed, const FLinearColor& Color, float Size, float Grow, float Life, float Strength, float Glow, float Rise, float Drag)
{
	FPuff& P = All[Next = (Next + 1) % Many];
	P.At = At; P.Speed = Speed; P.Color = Color; P.Size = Size; P.Grow = Grow; P.Life = Life; P.Age = 0.f; P.Strength = Strength; P.Glow = Glow; P.Rise = Rise; P.Drag = Drag; P.Spin = FMath::FRandRange(0.f, 6.28f);
	bBusy = true;
}

void AJadeFx::Impact(const FVector& At, const FVector& Out, bool bBody)
{
	const FLinearColor Dust = bBody ? FLinearColor(.20f, .012f, .010f) : FLinearColor(.34f, .31f, .27f);
	for (int32 I = 0; I < (bBody ? 5 : 7); ++I) Puff(At + Out * 2., (Out * FMath::FRandRange(60.f, 260.f) + FMath::VRand() * 70.f), Dust, FMath::FRandRange(3.f, 7.f), bBody ? 26.f : 55.f, FMath::FRandRange(.25f, bBody ? .4f : .7f), bBody ? .7f : .42f, 0.f, bBody ? -300.f : 10.f, 5.f);
	if (!bBody) for (int32 I = 0; I < 3; ++I) Puff(At + Out * 2., (Out + FMath::VRand() * .7f) * FMath::FRandRange(200.f, 520.f), FLinearColor(1.f, .55f, .18f), 1.3f, 0.f, FMath::FRandRange(.08f, .18f), 1.f, 6.f, -500.f, 1.f);
}

void AJadeFx::Boom(const FVector& At, const FVector& Way)
{
	for (int32 I = 0; I < 14; ++I) Puff(At + FMath::VRand() * 12.f, Way * FMath::FRandRange(100.f, 900.f) + FMath::VRand() * 420.f, FLinearColor(1.f, FMath::FRandRange(.32f, .55f), .10f), 26.f, 420.f, FMath::FRandRange(.16f, .34f), .9f, 9.f, 60.f, 5.f);
	for (int32 I = 0; I < 26; ++I) { const float G = FMath::FRandRange(.05f, .17f); Puff(At + FMath::VRand() * 20.f, Way * FMath::FRandRange(50.f, 700.f) + FMath::VRand() * 330.f + FVector(0., 0., 120.), FLinearColor(G, G * .95f, G * .88f), 34.f, FMath::FRandRange(80.f, 170.f), FMath::FRandRange(1.4f, 3.4f), .55f, 0.f, 45.f, 2.6f); }
	for (int32 I = 0; I < 20; ++I) Puff(At, (Way + FMath::VRand() * .8f) * FMath::FRandRange(700.f, 2100.f), FLinearColor(1.f, .60f, .20f), 2.6f, 0.f, FMath::FRandRange(.25f, .8f), 1.f, 9.f, -900.f, 1.1f);
	Light->SetWorldLocation(At + FVector(0., 0., 60.));
	Bright = 1.f;
	Say(this, TEXT("Boom"), At, 1.f, 24000.f);
}

void AJadeFx::Casing(const FVector& At, const FQuat& Turn, const FVector& Speed, bool bLong)
{
	FShell& S = Loose[NextShell = (NextShell + 1) % Shells];
	S.At = At; S.Turn = Turn * FQuat(FVector::XAxisVector, UE_HALF_PI); S.Speed = Speed; S.Turning = FMath::VRand() * 14.f; S.Age = 0.f; S.Long = bLong ? 1.9f : 1.f; S.bRang = false;
	bShells = true;
}

void AJadeFx::Say(const UObject* World, const TCHAR* Name, const FVector& At, float Power, float Reach, float Pitch)
{
	if (!World || !World->GetWorld()) return;
	const APlayerController* PC = World->GetWorld()->GetFirstPlayerController();
	const float Far = PC && PC->PlayerCameraManager ? static_cast<float>(FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), At)) : 0.f, Loud = Power * FMath::Square(FMath::Clamp(1.f - Far / Reach, 0.f, 1.f));
	if (Loud < .01f) return;
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name))) UGameplayStatics::PlaySoundAtLocation(World, S, At, Loud, Pitch);
}

void AJadeFx::Say2D(const UObject* World, const TCHAR* Name, float Power, float Pitch)
{
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name))) UGameplayStatics::PlaySound2D(World, S, Power, Pitch);
}

void AJadeFx::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Bright > 0.f)
	{
		Bright = FMath::Max(0.f, Bright - Dt * 4.5f);
		Light->SetIntensity(1500.f * Bright * Bright);
		Light->SetVisibility(Bright > 0.f);
	}
	const FTransform Away(FQuat::Identity, FVector(0., 0., -90000.), FVector::ZeroVector);
	if (bBusy)
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const FVector From = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		TArray<FTransform> List;
		List.Init(Away, Many);
		bBusy = false;
		for (int32 I = 0; I < Many; ++I)
		{
			FPuff& P = All[I];
			if (P.Age >= P.Life) continue;
			P.Age += Dt;
			if (P.Age >= P.Life) continue;
			bBusy = true;
			P.Speed *= FMath::Exp(-P.Drag * Dt);
			P.Speed.Z += P.Rise * Dt;
			P.At += P.Speed * Dt;
			const float K = P.Age / P.Life, Wide = P.Size + P.Grow * FMath::Sqrt(K) * FMath::Min(1.f, P.Life);
			const FVector To = (From - P.At).GetSafeNormal();
			List[I] = FTransform(FRotationMatrix::MakeFromZ(To.IsNearlyZero() ? FVector::UpVector : To).ToQuat() * FQuat(FVector::ZAxisVector, P.Spin), P.At, FVector(Wide * .02));
			const float Data[] = { P.Color.R, P.Color.G, P.Color.B, P.Strength * FMath::Square(1.f - K) * FMath::Min(1.f, P.Age * 30.f), P.Glow * (1.f - K), P.Spin };
			Sheets->SetCustomData(I, MakeArrayView(Data, 6), false);
		}
		Sheets->BatchUpdateInstancesTransforms(0, List, true, true, true);
	}
	if (bShells)
	{
		TArray<FTransform> List;
		List.Init(Away, Shells);
		bShells = false;
		for (int32 I = 0; I < Shells; ++I)
		{
			FShell& S = Loose[I];
			if (S.Age > 6.f) continue;
			S.Age += Dt; bShells = true;
			if (S.Speed.SizeSquared() > 25.)
			{
				S.Speed.Z -= 981. * Dt;
				const FVector To = S.At + S.Speed * Dt;
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, S.At, To, ECC_WorldStatic, FCollisionQueryParams(SCENE_QUERY_STAT(JadeShell), false)))
				{
					S.At = Hit.ImpactPoint + Hit.ImpactNormal * .5;
					S.Speed = (S.Speed - 2. * FVector::DotProduct(S.Speed, Hit.ImpactNormal) * Hit.ImpactNormal) * .32;
					S.Turning *= .5;
					if (!S.bRang) { S.bRang = true; Say(this, TEXT("Case"), S.At, .5f, 900.f, FMath::FRandRange(.9f, 1.1f)); }
					if (S.Speed.Size() < 40.) S.Speed = FVector::ZeroVector;
				}
				else S.At = To;
				S.Turn = FQuat(S.Turning.GetSafeNormal(), S.Turning.Size() * Dt) * S.Turn;
			}
			List[I] = FTransform(S.Turn, S.At, FVector(.0095, .0095, .019 * S.Long));
		}
		Brass->BatchUpdateInstancesTransforms(0, List, true, true, true);
	}
}
