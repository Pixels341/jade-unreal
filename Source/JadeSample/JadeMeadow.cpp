#include "JadeMeadow.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	/** A number from 0 to 1 that always belongs to the same place. */
	float Chance(int32 X, int32 Y, int32 K)
	{
		uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(K) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return static_cast<float>((H ^ (H >> 16)) & 0xffffff) / 16777215.f;
	}
	float Smooth(float X, float Y)
	{
		const int32 I = FMath::FloorToInt(X), J = FMath::FloorToInt(Y);
		float U = X - I, V = Y - J;
		U = U * U * (3.f - 2.f * U); V = V * V * (3.f - 2.f * V);
		return FMath::Lerp(FMath::Lerp(Chance(I, J, 99), Chance(I + 1, J, 99), U), FMath::Lerp(Chance(I, J + 1, 99), Chance(I + 1, J + 1, 99), U), V);
	}
	const TCHAR* const Names[] = { TEXT("Grass_blade"), TEXT("Grass_blade_2"), TEXT("Grass_blade_3"), TEXT("Grass_leaf"), TEXT("Grass_leaf_2"), TEXT("Small_plants_leaf"), TEXT("Small_plants_leaf_2"), TEXT("Small_plants_leaf_3"), TEXT("Small_plants_leaf_4") };
}

AJadeMeadow::AJadeMeadow()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AJadeMeadow::BeginPlay()
{
	Super::BeginPlay();
	TArray<uint8> Raw;
	if (!FFileHelper::LoadFileToArray(Raw, *(FPaths::ProjectContentDir() / TEXT("Jade/World") / File)) || Raw.Num() < 20) { SetActorTickEnabled(false); return; }
	float Head[3];
	int32 Size[2];
	FMemory::Memcpy(Head, Raw.GetData(), 12);
	FMemory::Memcpy(Size, Raw.GetData() + 12, 8);
	X0 = Head[0]; Z0 = Head[1]; Wide = Head[2]; Nx = Size[0]; Nz = Size[1];
	if (Raw.Num() != 20 + 2 * Nx * Nz) { SetActorTickEnabled(false); return; }
	Map.Append(Raw.GetData() + 20, Raw.Num() - 20);
	for (const TCHAR* N : Names) Models.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Land/%s.%s"), N, N)));
	if (Ground.IsEmpty()) for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (const UStaticMesh* M = It->GetStaticMeshComponent()->GetStaticMesh(); M && M->GetName().StartsWith(TEXT("Ground"))) Ground.Add(It->GetStaticMeshComponent());
	Carpets.Add({ 1.f, 9, 27.f, 0, 3 });
	Carpets.Add({ 1.9f, 11, 72.f, 3, 2 });
	Carpets.Add({ 2.7f, 8, 46.f, 5, 4 });
	for (FCarpet& C : Carpets)
	{
		const float Side = C.Cell * C.Side;
		C.Patches.SetNum(FMath::CeilToInt(PI * FMath::Square(C.Reach / Side + 1.6f)));
		for (FPatch& P : C.Patches) for (int32 K = 0; K < C.Many; ++K)
		{
			UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
			I->SetMobility(EComponentMobility::Movable);
			I->SetStaticMesh(Models[C.First + K]);
			I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			I->SetCanEverAffectNavigation(false);
			I->bAffectDistanceFieldLighting = false;
			I->SetCastShadow(C.First != 0);
			I->SetupAttachment(RootComponent);
			I->RegisterComponent();
			All.Add(I);
			P.Of[K] = I;
		}
	}
}

float AJadeMeadow::Grows(float X, float Z, uint8& Marks) const
{
	const float U = (X - X0) / Wide, V = (Z - Z0) / Wide;
	const int32 I = FMath::FloorToInt(U), J = FMath::FloorToInt(V);
	if (I < 0 || J < 0 || I >= Nx - 1 || J >= Nz - 1) return 0.f;
	const auto At = [this](int32 A, int32 B) { return static_cast<float>(Map[2 * (B * Nx + A)]); };
	Marks = Map[2 * (FMath::RoundToInt(V) * Nx + FMath::RoundToInt(U)) + 1];
	return FMath::Lerp(FMath::Lerp(At(I, J), At(I + 1, J), U - I), FMath::Lerp(At(I, J + 1), At(I + 1, J + 1), U - I), V - J) / 255.f;
}

/** Stands a plant on the ground, leaning as the ground does. */
bool AJadeMeadow::Rest(float X, float Z, float Turn, float Size, float Tall, float Sink, FTransform& Out) const
{
	const FVector Top = Shift + FVector(X * 100., Z * 100., 40000.), Low = Shift + FVector(X * 100., Z * 100., -8000.);
	for (UPrimitiveComponent* G : Ground)
	{
		const FBoxSphereBounds& B = G->Bounds;
		if (FMath::Abs(B.Origin.X - Top.X) > B.BoxExtent.X || FMath::Abs(B.Origin.Y - Top.Y) > B.BoxExtent.Y) continue;
		FHitResult Hit;
		if (!G->LineTraceComponent(Hit, Top, Low, FCollisionQueryParams(SCENE_QUERY_STAT(JadeMeadow), true))) continue;
		if (Hit.ImpactNormal.Z < .6f) return false;
		Out = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal) * FQuat(FVector::UpVector, Turn), Hit.ImpactPoint - FVector(0., 0., Sink * 100.), FVector(Size, Size, Size * Tall));
		return true;
	}
	return false;
}

void AJadeMeadow::Grow(int32 Which, FPatch& P, const FIntPoint& At)
{
	const FCarpet& C = Carpets[Which];
	TArray<FTransform> List[4];
	for (int32 B = 0; B < C.Side; ++B) for (int32 A = 0; A < C.Side; ++A)
	{
		const int32 I = At.X * C.Side + A, J = At.Y * C.Side + B;
		const auto H = [I, J](int32 K) { return Chance(I, J, K); };
		FTransform T;
		uint8 Marks = 0;
		if (Which == 0)
		{
			const float X = I + (H(1) - .5f) * .3f, Z = J + (H(2) - .5f) * .3f, G = Grows(X, Z, Marks);
			if (G < .12f || H(5) > G * 1.6f) continue;
			const float N = Smooth(X / 6.f + 70.f, Z / 6.f);
			if (Rest(X, Z, H(3) * 6.28f, 1.02f + .3f * H(4), .75f + .7f * G * H(6) + .2f, .005f, T)) List[N > .62f ? 1 : N > .3f ? 0 : 2].Add(T);
		}
		else if (Which == 1) for (int32 K = 0; K < 2; ++K)
		{
			const float X = I * C.Cell + (H(1 + K) - .5f) * 1.9f, Z = J * C.Cell + (H(3 + K) - .5f) * 1.9f, G = Grows(X, Z, Marks), N = Smooth(X / 11.f + 20.f, Z / 11.f);
			if ((Marks & 1) || H(5 + K) > G * (.25f + N)) continue;
			if (Rest(X, Z, H(9 + K) * 6.28f, .55f + .55f * H(11 + K), .9f, .02f, T)) List[N > .55f && H(7 + K) > .5f ? 1 : 0].Add(T);
		}
		else
		{
			const float X = I * C.Cell + (H(21) - .5f) * 2.7f, Z = J * C.Cell + (H(22) - .5f) * 2.7f, G = Grows(X, Z, Marks);
			if ((Marks & 1) || G < .4f) continue;
			const float N = Smooth(X / 13.f + 3.f, Z / 13.f + 8.f), Q = H(23), Size = .7f + .5f * H(25);
			const int32 Kind = (Marks & 2) && Q < .30f ? 0 : N > .58f && Q < .42f ? (Smooth(X / 25.f, Z / 25.f) > .5f ? 1 : 2) : Q > .74f ? 3 : -1;
			if (Kind >= 0 && Rest(X, Z, H(24) * 6.28f, Size * (Kind == 0 ? .9f : Kind == 3 ? .5f : .75f), 1.f, .02f, T)) List[Kind].Add(T);
		}
	}
	for (int32 K = 0; K < C.Many; ++K)
	{
		P.Of[K]->ClearInstances();
		if (List[K].Num()) P.Of[K]->AddInstances(List[K], false, true);
	}
	P.At = At; P.bUsed = true;
}

void AJadeMeadow::Tick(float Dt)
{
	Super::Tick(Dt);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager || Ground.IsEmpty()) return;
	const FVector Eye = (PC->PlayerCameraManager->GetCameraLocation() - Shift) / 100.;
	int32 Work = 3;      // squares per picture, the nearest first
	for (int32 W = 0; W < Carpets.Num(); ++W)
	{
		FCarpet& C = Carpets[W];
		const float Side = C.Cell * C.Side;
		const auto Far = [&](const FIntPoint& At) { return FVector2D(FMath::Max(0., FMath::Abs((At.X + .5) * Side - Eye.X) - Side * .5), FMath::Max(0., FMath::Abs((At.Y + .5) * Side - Eye.Y) - Side * .5)).Size(); };
		for (FPatch& P : C.Patches) if (P.bUsed && Far(P.At) > C.Reach + Side * .3f) { P.bUsed = false; C.There.Remove(P.At); for (int32 K = 0; K < C.Many; ++K) P.Of[K]->ClearInstances(); }
		const FIntPoint Mid(FMath::FloorToInt(Eye.X / Side), FMath::FloorToInt(Eye.Y / Side));
		const int32 R = FMath::CeilToInt(C.Reach / Side);
		while (Work > 0)
		{
			FIntPoint Best(0, 0);
			double Near = C.Reach;
			bool bAny = false;
			for (int32 J = -R; J <= R; ++J) for (int32 I = -R; I <= R; ++I)
			{
				const FIntPoint At(Mid.X + I, Mid.Y + J);
				if (C.There.Contains(At)) continue;
				const double D = Far(At);
				if (D < Near) { Near = D; Best = At; bAny = true; }
			}
			FPatch* Free = bAny ? C.Patches.FindByPredicate([](const FPatch& P) { return !P.bUsed; }) : nullptr;
			if (!Free) break;
			Grow(W, *Free, Best);
			C.There.Add(Best);
			--Work;
		}
	}
}
