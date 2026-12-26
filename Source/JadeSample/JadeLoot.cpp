#include "JadeLoot.h"
#include "JadeFx.h"
#include "JadeGround.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** What the crates hold, one after the other. */
	const TArray<int32> Inside[] = { { AJadeLoot::Goshawk, AJadeLoot::Armor }, { AJadeLoot::Ammo, AJadeLoot::Armor }, { AJadeLoot::Goshawk, AJadeLoot::Medkit }, { AJadeLoot::Nightjar, AJadeLoot::Armor }, { AJadeLoot::Ammo, AJadeLoot::Medkit, AJadeLoot::Claymore }, { AJadeLoot::Goshawk, AJadeLoot::Ammo }, { AJadeLoot::Lanner, AJadeLoot::Armor } };
	constexpr int32 Sorts = UE_ARRAY_COUNT(Inside);
	const TCHAR* const Models[] = { TEXT("Goshawk"), TEXT("Nightjar"), TEXT("Tin"), TEXT("Medkit"), TEXT("Claymore"), TEXT("Tin"), TEXT("Crate"), TEXT("Lanner") };
	const FVector LidAt(0., -17., 22.);
	float BackOut(float T) { T = FMath::Clamp(T, 0.f, 1.f) - 1.f; return T * T * (3.2f * T + 2.2f) + 1.f; }
}

const TCHAR* AJadeLoot::Name(int32 Kind) { const TCHAR* const N[] = { TEXT("Goshawk rifle"), TEXT("Nightjar pistol"), TEXT("Rounds"), TEXT("First aid"), TEXT("Claymore"), TEXT("Armor"), TEXT("Crate"), TEXT("Lanner sniper rifle") }; return N[FMath::Clamp(Kind, 0, Kinds - 1)]; }
FLinearColor AJadeLoot::Color(int32 Kind) { const uint32 C[] = { 0xffb03a, 0xffd36a, 0xd9e06a, 0xff6b6b, 0x7fe08a, 0x6ab8ff, 0x6ab8ff, 0xc79bff }; const uint32 H = C[FMath::Clamp(Kind, 0, Kinds - 1)]; return FLinearColor(FColor(static_cast<uint8>(H >> 16), static_cast<uint8>(H >> 8), static_cast<uint8>(H))); }
TArray<int32> AJadeLoot::Holds(const FItem& It) { return It.Kind == Crate ? Inside[FMath::Clamp(It.What, 0, Sorts - 1)] : TArray<int32>{ It.Kind }; }

AJadeLoot::AJadeLoot()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Beams = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Beams"));
	Beams->SetupAttachment(RootComponent);
	Beams->SetMobility(EComponentMobility::Movable);
	Beams->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beams->SetCastShadow(false);
	Beams->NumCustomDataFloats = 3;
}

TArray<float> AJadeLoot::Plan(FRandomStream& Dice, const FJadeGround& Ground, const FVector2D& Mid, double R, int32 Crates, int32 Loose, const TArray<FVector2D>& Landings)
{
	TArray<float> Out;
	TArray<FVector2D> Used;
	const auto Lay = [&](int32 Kind, const FVector2D& P, int32 What) { Used.Add(P); Out.Append({ float(Kind * 100 + What), float(P.X), float(P.Y), float(Ground.High(P)), Dice.FRand() * 360.f }); };
	const auto Put = [&](int32 Kind, double K, double Apart, int32 What)
	{
		for (int32 T = 0; T < 40; ++T)
		{
			FVector2D P;
			if (!Ground.Pick(Dice, Mid, R * K, P) || Used.ContainsByPredicate([&](const FVector2D& Q) { return FVector2D::DistSquared(P, Q) < Apart * Apart; })) continue;
			Lay(Kind, P, What);
			return;
		}
	};
	const int32 Order[] = { Nightjar, Ammo, Goshawk, Medkit, Nightjar, Ammo, Medkit, Claymore, Lanner };
	for (int32 I = 0; I < Crates; ++I) Put(Crate, I % 3 ? .95 : .5, 1100., I % Sorts);
	for (int32 I = 0; I < Loose; ++I) Put(Order[I % 9], I % 3 ? .95 : .5, 600., 0);
	for (const FVector2D& L : Landings) { FVector2D P; if (Ground.Pick(Dice, L, 1300., P)) Lay(Dice.FRand() < .6f ? Nightjar : Goshawk, P, 0); }
	return Out;
}

void AJadeLoot::Clear()
{
	for (UStaticMeshComponent* C : Shapes) if (C) C->DestroyComponent();
	Shapes.Reset(); All.Reset(); bStale = true;
}

UStaticMeshComponent* AJadeLoot::Shape(const TCHAR* Model, const FVector& At, float Turn, float Size, bool bSolid)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Gun/%s.%s"), Model, Model));
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(M);
	C->SetupAttachment(RootComponent);
	C->SetWorldLocationAndRotation(At, FRotator(0.f, Turn, 0.f));
	C->SetWorldScale3D(FVector(Size));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bSolid) { C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->SetCollisionProfileName(TEXT("BlockAll")); }
	C->LDMaxDrawDistance = 9000.f;
	C->RegisterComponent();
	Shapes.Add(C);
	return C;
}

void AJadeLoot::Add(const TArray<float>& N)
{
	for (int32 K = 0; K + 4 < N.Num() && All.Num() < 90; K += 5)
	{
		const int32 Code = FMath::RoundToInt(FMath::Clamp(N[K], 0.f, 799.f));
		FItem& It = All.AddDefaulted_GetRef();
		It.Kind = Code / 100; It.What = Code % 100;
		It.At = FVector(FMath::Clamp(N[K + 1], -1e5f, 1e5f), FMath::Clamp(N[K + 2], -1e5f, 1e5f), FMath::Clamp(N[K + 3], -1e4f, 1e5f));
		It.Turn = N[K + 4]; It.Age = -.02f * (All.Num() % 25);
		const bool bCrate = It.Kind == Crate;
		It.Main = Shape(Models[It.Kind], It.At, It.Turn, bCrate ? 1.25f : 1.5f, bCrate);
		if (bCrate) { It.Lid = Shape(TEXT("Crate_lid"), It.At, It.Turn, 1.f, false); It.Lid->AttachToComponent(It.Main.Get(), FAttachmentTransformRules::SnapToTargetNotIncludingScale); It.Lid->SetRelativeLocation(LidAt); It.Lid->SetRelativeScale3D(FVector::OneVector); }
	}
	bStale = true;
}

int32 AJadeLoot::Near(const FVector& Feet) const
{
	int32 Best = -1;
	double Least = 1e9;
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FItem& It = All[I];
		const double D = FVector::Dist2D(It.At, Feet);
		if (It.bGone || FMath::Abs(It.At.Z - Feet.Z) > 160. || D > (It.Kind == Crate ? 170. : 150.) || D >= Least) continue;
		Best = I; Least = D;
	}
	return Best;
}

void AJadeLoot::Remove(int32 I, bool bMine)
{
	if (!All.IsValidIndex(I) || All[I].bGone) return;
	FItem& It = All[I];
	It.bGone = true; It.Opened = .001f; bStale = true;
	const FVector P = It.At + FVector(0., 0., 60.);
	if (It.Kind != Crate) { if (UStaticMeshComponent* C = It.Main.Get()) { Shapes.Remove(C); C->DestroyComponent(); } }
	else AJadeFx::Say(this, TEXT("Box"), P, bMine ? .8f : .5f, 4000.f);
	if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) for (int32 K = 0; K < (It.Kind == Crate ? 26 : 9); ++K)
		Fx->Puff(P + FMath::VRand() * 12., (FMath::VRand() + FVector(0., 0., .8)) * FMath::FRandRange(120.f, It.Kind == Crate ? 420.f : 260.f), K % 3 ? Color(It.Kind) : FLinearColor::White, FMath::FRandRange(2.f, 4.5f), 0.f, FMath::FRandRange(.4f, .9f), .9f, 5.f, -420.f, 1.4f);
}

void AJadeLoot::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	for (FItem& It : All)
	{
		It.Age += Dt;
		UStaticMeshComponent* C = It.Main.Get();
		if (!C) continue;
		if (It.Kind == Crate)
		{
			if (!It.bGone)
			{
				const float K = FMath::Max(0.f, FMath::Sin(Clock * 1.7f + It.At.X) - .86f) / .14f;      // now and then it shakes: there is something in it
				C->SetWorldRotation(FRotator(2.f * K * FMath::Sin(Clock * 44.f), It.Turn, 0.f));
				C->SetWorldScale3D(FVector(1.25f * FMath::Max(.05f, .2f + .8f * BackOut(It.Age / .5f))));
			}
			else if (It.Opened > 0.f && It.Opened < 2.f)
			{
				It.Opened += Dt;
				const float T = It.Opened;
				if (UStaticMeshComponent* L = It.Lid.Get())
				{
					if (T > .85f) { Shapes.Remove(L); L->DestroyComponent(); }
					else { L->SetRelativeLocation(LidAt + FVector(20. * T, -110. * T, 416. * T - 440. * T * T)); L->SetRelativeRotation(FQuat(FVector(1., .3, .2).GetSafeNormal(), 11.f * T)); }
				}
				const float S = FMath::Exp(-T * 7.f) * FMath::Cos(T * 26.f);
				C->SetWorldRotation(FRotator(0.f, It.Turn, 0.f));
				C->SetWorldScale3D(FVector(1.25f * (1.f + .22f * S), 1.25f * (1.f + .22f * S), 1.25f * (1.f - .30f * S)));
			}
			continue;
		}
		const bool bGun = Gun(It.Kind) != EJadeGun::None;
		C->SetWorldLocationAndRotation(It.At + FVector(0., 0., (bGun ? 62. : 40.) + 9. * FMath::Sin(Clock * 2.6f + It.At.Y)), FRotator(0.f, It.Turn + Clock * 120.f, 0.f));
		C->SetWorldScale3D(FVector(1.5f * FMath::Max(.01f, BackOut(It.Age / .45f))));
	}
	if (!bStale) return;
	bStale = false;
	if (!Beams->GetStaticMesh())
	{
		Beams->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Beams->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Beam.M_Beam")));
	}
	Beams->ClearInstances();
	for (const FItem& It : All)
	{
		if (It.bGone) continue;
		const bool bCrate = It.Kind == Crate;
		const float Tall = bCrate ? 5.5f : 3.6f, Wide = bCrate ? 1.1f : .7f;
		const FLinearColor C = Color(It.Kind);
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 N = Beams->AddInstance(FTransform(FRotator(0.f, 60.f * K, 90.f), It.At + FVector(0., 0., 50. * Tall), FVector(Wide, Tall, 1.)), true);
			Beams->SetCustomData(N, { C.R, C.G, C.B });
		}
	}
	Beams->MarkRenderStateDirty();
}
