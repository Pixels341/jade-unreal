#include "JadeTrack.h"
#include "JadeMeadow.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr double Gate = 1.25;                               // the frame over the start is this much bigger than it was made
	const FLinearColor Cloths[] = { FLinearColor(.69f, .058f, .21f), FLinearColor(.013f, .023f, .069f), FLinearColor(.81f, .80f, .74f), FLinearColor(.75f, .43f, .014f), FLinearColor(.028f, .16f, .43f) };
}

AJadeTrack::AJadeTrack()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Picture = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Picture"));
	Picture->SetupAttachment(Root);
	Picture->bUnbound = true; Picture->Priority = 10.f; Picture->bEnabled = false;
	FPostProcessSettings& P = Picture->Settings;
	P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = P.bOverride_AutoExposureBias = true;
	P.AutoExposureMinBrightness = -2.6f; P.AutoExposureMaxBrightness = -.9f; P.AutoExposureBias = 0.f;
}

void AJadeTrack::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(FJadeCourse::Origin);
	if (!Course.Load()) { UE_LOG(LogTemp, Error, TEXT("Jade: the course of the race track cannot be read")); return; }
	Things();
	Lights();
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Engine_crowd.Engine_crowd"))) Noise = UGameplayStatics::SpawnSound2D(this, S, .01f);
}

void AJadeTrack::EndPlay(const EEndPlayReason::Type Why)
{
	Night(false);
	if (Noise) Noise->Stop();
	if (Grass) Grass->Destroy();
	Super::EndPlay(Why);
}

/** Everything that stands there, one model in all its places. */
void AJadeTrack::Things()
{
	FString Text;
	TSharedPtr<FJsonObject> All;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Jade/World/track.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All) || !All) { UE_LOG(LogTemp, Error, TEXT("Jade: what stands at the race track cannot be read")); return; }
	const auto Vector = [](const TArray<TSharedPtr<FJsonValue>>& A) { return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); };
	TArray<UStaticMeshComponent*> Hills;
	for (const TSharedPtr<FJsonValue>& V : All->GetArrayField(TEXT("things")))
	{
		const TSharedPtr<FJsonObject> T = V->AsObject();
		const FString Name = T->GetStringField(TEXT("name"));
		const bool bGround = Name.Contains(TEXT("Ground")) || Name.Contains(TEXT("Road")) || Name.Contains(TEXT("Shoulder")), bFlag = Name.Contains(TEXT("Flags")), bFan = Name.Contains(TEXT("cheer"));
		TArray<FTransform> Places;
		for (const TSharedPtr<FJsonValue>& P : T->GetArrayField(TEXT("places")))
		{
			const TSharedPtr<FJsonObject> O = P->AsObject();
			const TArray<TSharedPtr<FJsonValue>>& Q = O->GetArrayField(TEXT("turn"));
			Places.Emplace(FQuat(Q[0]->AsNumber(), Q[1]->AsNumber(), Q[2]->AsNumber(), Q[3]->AsNumber()), Vector(O->GetArrayField(TEXT("at"))), Vector(O->GetArrayField(TEXT("size"))));
		}
		if (Places.IsEmpty()) continue;
		for (const TSharedPtr<FJsonValue>& M : T->GetArrayField(TEXT("models")))
		{
			UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Land/%s.%s"), *M->AsString(), *M->AsString()));
			if (!Shape) { UE_LOG(LogTemp, Warning, TEXT("Jade: %s is not here"), *M->AsString()); continue; }
			const auto Ready = [&](UStaticMeshComponent* C)
			{
				C->SetMobility(EComponentMobility::Movable);
				C->SetupAttachment(Root);
				C->SetStaticMesh(Shape);
				C->SetCollisionProfileName(bGround ? TEXT("BlockAll") : TEXT("NoCollision"));
				C->SetCanEverAffectNavigation(false);
				if (Name.Contains(TEXT("fan")) || bFan) C->SetCastShadow(false);
			};
			if (bFlag || Places.Num() == 1) for (int32 K = 0; K < Places.Num(); ++K)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				Ready(C);
				C->SetRelativeTransform(Places[K]);
				C->RegisterComponent();
				if (Name.Contains(TEXT("Ground"))) Hills.Add(C);
				if (!bFlag) continue;
				if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(0)) D->SetVectorParameterValue(TEXT("Color"), Cloths[K % UE_ARRAY_COUNT(Cloths)]);
				Flags.Add(C); FlagTurn.Add(static_cast<float>(Places[K].Rotator().Yaw));
			}
			else
			{
				UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
				Ready(C);
				C->RegisterComponent();
				C->AddInstances(Places, false, false);
				if (bFan) Crowd.Add(C);
			}
		}
	}
	if (Hills.IsEmpty()) return;
	Grass = GetWorld()->SpawnActorDeferred<AJadeMeadow>(AJadeMeadow::StaticClass(), FTransform::Identity);
	if (!Grass) return;
	Grass->File = TEXT("meadow2.bin"); Grass->Shift = FJadeCourse::Origin;
	for (UStaticMeshComponent* H : Hills) Grass->On(H);
	Grass->FinishSpawning(FTransform::Identity);
}

/** Where the lamps for the night stand: at the stands, at the garages, and at the bends. */
TArray<AJadeTrack::FMast> AJadeTrack::Masts() const
{
	TArray<FVector2D> At = { { -184., -40. }, { -184., 40. }, { -116., -86. }, { -116., 74. } };
	for (const int32 I : { 70, 150, 235, 330, 420, 500, 580, 660 }) if (Course.Points.IsValidIndex(I)) { const double S = Course.Points[I].Bend > 0. ? 1. : -1.; At.Add(Course.At(I, S * (Course.Points[I].Wide[S > 0. ? 0 : 1] + 5.))); }
	TArray<FMast> Out;
	for (const FVector2D& P : At) { const FVector2D D = Course.At(Course.Where(P).I) - P; Out.Add({ P, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X))) }); }
	return Out;
}

void AJadeTrack::Lights()
{
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Glow.M_Glow"));
	const FVector2D Start = Course.At(0.);
	for (int32 I = 0; I < 5; ++I)
	{
		UMaterialInstanceDynamic* M = Glow ? UMaterialInstanceDynamic::Create(Glow, this) : nullptr;
		Reds.Add(M);
		for (int32 J = 0; J < 2; ++J)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Movable);
			C->SetupAttachment(Root); C->SetStaticMesh(Ball); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			C->SetRelativeLocation(FVector(Start.X + (-1.72 + I * .86) * Gate, Start.Y + .4 - .56 * Gate, Course.High(0.) + (4.88 + J * .6) * Gate) * 100.);
			C->SetRelativeScale3D(FVector(.34, .153, .34) * Gate);
			C->RegisterComponent();
			if (M) C->SetMaterial(0, M);
		}
	}
	Signal(0);
	for (const FMast& M : Masts())
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Root);
		L->SetRelativeLocation(FVector(M.At.X, M.At.Y, Course.High(Course.Where(M.At).I) + 10.5) * 100.);
		L->SetRelativeRotation(FRotator(-26.f, M.Turn, 0.f));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(5200.f); L->SetAttenuationRadius(15000.f);
		L->SetInnerConeAngle(38.f); L->SetOuterConeAngle(76.f); L->SetLightColor(FLinearColor(1.f, .93f, .82f)); L->SetCastShadows(false); L->SetVisibility(false);
		L->RegisterComponent();
		Lamps.Add(L);
	}
}

void AJadeTrack::Signal(int32 Lit)
{
	for (int32 I = 0; I < Reds.Num(); ++I) if (Reds[I])
	{
		Reds[I]->SetVectorParameterValue(TEXT("Color"), I < Lit ? FLinearColor(1.f, .024f, .007f) : FLinearColor(.0104f, .0018f, .0015f));
		Reds[I]->SetScalarParameterValue(TEXT("GlowPower"), I < Lit ? 14.f : 1.f);
	}
}

/** The moon instead of the sun, and the lamps on. */
void AJadeTrack::Night(bool bOn)
{
	if (bOn == bNight) return;
	bNight = bOn;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!L) continue;
		if (bOn) { Sun = L->Intensity; SunWarm = L->Temperature; }
		L->SetIntensity(bOn ? .11f : Sun); L->SetTemperature(bOn ? 9500.f : SunWarm);
		break;
	}
	Picture->bEnabled = bOn;
	for (USpotLightComponent* L : Lamps) L->SetVisibility(bOn);
}

void AJadeTrack::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	for (int32 I = 0; I < Crowd.Num(); ++I) Crowd[I]->SetRelativeLocation(FVector(0., 0., 5. * FMath::Max(0.f, FMath::Sin(Clock * (6.f + I) + I * 2.f)) * Cheer));
	for (int32 I = 0; I < Flags.Num(); ++I) Flags[I]->SetRelativeRotation(FRotator(0.f, FlagTurn[I] + 7.f * FMath::Sin(Clock * 1.3f + I * 1.7f) + 3.f * FMath::Sin(Clock * 3.7f + I), 2.f * FMath::Sin(Clock * 2.6f + I)));
	const APlayerCameraManager* C = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Noise || !C) return;
	const FVector E = (C->GetCameraLocation() - FJadeCourse::Origin) / 100.;
	const double Far = FVector::Dist(E, FVector(-160., FMath::Clamp(E.Y, -60., 50.), 3.));
	Noise->SetVolumeMultiplier(static_cast<float>((.10 + .55 * Cheer) / (1. + FMath::Pow(Far / 22., 1.6))));
}
