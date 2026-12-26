#include "JadeMine.h"
#include "JadeBattle.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeLink.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AJadeMine::AJadeMine()
{
	PrimaryActorTick.bCanEverTick = true;
	Shape = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
	RootComponent = Shape;
	Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
	Shape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

AJadeMine* AJadeMine::Put(UWorld& World, const FVector& At, float Yaw, int32 Seat, int32 Number, bool bOwn)
{
	AJadeMine* M = World.SpawnActor<AJadeMine>(At, FRotator(0.f, Yaw - 90.f, 0.f));   // its front is +Y in the model
	if (!M) return nullptr;
	M->Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Claymore.Claymore")));
	M->Seat = Seat; M->Number = Number; M->bOwn = bOwn;
	return M;
}

AJadeMine* AJadeMine::Find(UWorld& World, int32 Seat, int32 Number)
{
	for (TActorIterator<AJadeMine> It(&World); It; ++It) if (It->Seat == Seat && It->Number == Number && !It->bGone) return *It;
	return nullptr;
}

AJadeMine* AJadeMine::Near(UWorld& World, const FVector& From)
{
	for (TActorIterator<AJadeMine> It(&World); It; ++It) if (It->bOwn && !It->bGone && FVector::Dist2D(It->GetActorLocation(), From) < 150. && FMath::Abs(It->GetActorLocation().Z - From.Z) < 180.) return *It;
	return nullptr;
}

void AJadeMine::Clear(UWorld& World) { for (TActorIterator<AJadeMine> It(&World); It; ++It) It->Destroy(); }

float AJadeMine::Harm(float Yaw, const FVector& To)
{
	const float Far = static_cast<float>(To.Size2D()), Off = FMath::Abs(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(To.Rotation().Yaw)))), K = Off < 1.05f ? 1.f : Off < 1.6f ? .5f : .28f;
	return Far > Blast * (K < 1.f ? .55f : 1.f) ? 0.f : 135.f * K * (1.f - .75f * Far / Blast);
}

void AJadeMine::Hear(UWorld& World, int32 From, const TArray<float>& N)
{
	// what: 0 set, 1 taken back, 2 it goes off, 3 one of ours was shot
	if (N.Num() < 2) return;
	const int32 What = FMath::RoundToInt(N[0]), Which = FMath::RoundToInt(N[1]);
	const UJadeLink* Link = World.GetSubsystem<UJadeLink>();
	if (What == 0 && N.Num() >= 6)
	{
		int32 Theirs = 0;
		for (TActorIterator<AJadeMine> It(&World); It; ++It) Theirs += It->Seat == From;
		const FVector At(N[2], N[3], N[4]);
		if (Theirs < 8 && !Find(World, From, Which) && !At.ContainsNaN() && At.GetAbsMax() < 400000.) Put(World, At, N[5], From, Which, false);
	}
	else if (What == 3) { if (AJadeMine* M = Link ? Find(World, Link->Seat(), Which) : nullptr) M->Boom(true); }
	else if (AJadeMine* M = Find(World, From, Which)) { if (What == 2) M->Boom(false); else M->Destroy(); }
}

void AJadeMine::Struck()
{
	if (bOwn) { Fuse = 0.f; Age = FMath::Max(Age, Arm); return; }
	if (UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("mine"), { 3.f, static_cast<float>(Number) }, Seat);
}

void AJadeMine::TakeBack(AJadeCharacter& Who)
{
	++Who.Arms.Mines;
	AJadeFx::Say(this, TEXT("Pickup"), GetActorLocation(), .6f);
	if (UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("mine"), { 1.f, static_cast<float>(Number) });
	bGone = true;
	Destroy();
}

void AJadeMine::Boom(bool bTell)
{
	if (bGone) return;
	bGone = true;
	const FVector At = GetActorLocation();
	const float Yaw = GetActorRotation().Yaw + 90.f;
	if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) Fx->Boom(At + FVector(0., 0., 12.), (FRotator(0.f, Yaw, 0.f).Vector() + FVector(0., 0., .25)).GetSafeNormal());
	if (bOwn)
	{
		if (UJadeLink* Link = bTell ? GetWorld()->GetSubsystem<UJadeLink>() : nullptr) Link->Tell(TEXT("mine"), { 2.f, static_cast<float>(Number) });
		AJadeCharacter* Owner1 = nullptr;
		for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It) if (!It->bGuest) Owner1 = *It;
		for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It)
		{
			const FVector To = It->GetActorLocation() - At;
			if (It->Lying() || It->Riding() || FMath::Abs(To.Z - 90.) > 200.) continue;
			const float Much = Harm(Yaw, To);
			if (Much <= 0.f) continue;
			if (!It->bGuest) It->Hurt(Much, -1, To.GetSafeNormal2D() * 260.);
			else if (Owner1) Owner1->Strike(**It, Much, To.GetSafeNormal2D(), 3.f, Much > 90.f, AJadeBattle::Blast);
		}
		if (Owner1) Owner1->MineGone();
	}
	Destroy();
}

void AJadeMine::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Was = Age;
	Age += Dt;
	if (Was < Arm && Age >= Arm) AJadeFx::Say(this, TEXT("Tick"), GetActorLocation(), .9f, 1200.f);
	if (!bOwn || Age < Arm) return;
	if (Fuse >= 0.f) { if ((Fuse -= Dt) <= 0.f) Boom(true); return; }
	const float Yaw = GetActorRotation().Yaw + 90.f;
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bGuest || It->Lying() || It->Riding()) continue;
		const FVector To = It->GetActorLocation() - GetActorLocation();
		if (To.Size2D() < Reach && FMath::Abs(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(To.Rotation().Yaw)))) < Wide && FMath::Abs(To.Z - 90.) < 160.) { Fuse = .22f; AJadeFx::Say(this, TEXT("Dry"), GetActorLocation(), 1.f, 1500.f); break; }
	}
}
