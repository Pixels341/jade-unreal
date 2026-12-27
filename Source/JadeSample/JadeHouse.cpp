#include "JadeHouse.h"
#include "JadeCharacter.h"
#include "JadeCrowd.h"
#include "JadeFx.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---------------------------------------------------------------- any house
AJadeHouse::AJadeHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;                       // after the camera, for the mirrors
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AJadeHouse::BeginPlay()
{
	Super::BeginPlay();
	FString Text;
	TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Jade/World/house_") + Id + TEXT(".json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J)
	{
		UE_LOG(LogTemp, Warning, TEXT("Jade: no plan of the house %s"), *Id);
		SetActorTickEnabled(false);
		return;
	}
	const auto Row = [&J](const TCHAR* Name) { TArray<double> Out; for (const TSharedPtr<FJsonValue>& N : J->GetArrayField(Name)) Out.Add(N->AsNumber()); return Out; };
	const TArray<double> At = Row(TEXT("at")), D = Row(TEXT("door"));
	SetActorTransform(FTransform(FRotator(0., -90., 0.), FVector(At[0], At[1], At[2]) * 100.));
	Half = J->GetNumberField(TEXT("half")); Deep = J->GetNumberField(TEXT("deep")); Top = J->GetNumberField(TEXT("top")); Floor = J->GetNumberField(TEXT("floor"));
	Door = FVector(D[0], D[1], D[2]); Stations = Row(TEXT("stations"));
	// a big hall says itself where one cannot walk; a small house is as solid as it looks
	const TArray<TSharedPtr<FJsonValue>>* Lights1 = nullptr;
	const bool bHall = J->TryGetArrayField(TEXT("lamps"), Lights1) && Lights1->Num() > 0;
	Put(TEXT("Room"), Id + TEXT("in"), !bHall);
	if (bHall)
	{
		for (const TSharedPtr<FJsonValue>& V : *Lights1)
		{
			const TArray<TSharedPtr<FJsonValue>>& L = V->AsArray();
			if (L.Num() >= 6) Lamps.Add({ FVector(L[0]->AsNumber(), L[2]->AsNumber(), L[1]->AsNumber()), static_cast<float>(L[3]->AsNumber()), static_cast<float>(L[4]->AsNumber()), L.Num() > 6, FLinearColor(FColor::FromHex(L[5]->AsString())) });
		}
		const auto Solid = [this](const FVector& A, const FVector& B)
		{
			UBoxComponent* C = NewObject<UBoxComponent>(this);
			C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent);
			C->SetBoxExtent((B - A).GetAbs() * 50.); C->SetRelativeLocation((A + B) * 50.);
			C->SetCollisionProfileName(TEXT("BlockAll")); C->SetHiddenInGame(true); C->SetCastShadow(false);
			C->RegisterComponent(); AddInstanceComponent(C);
		};
		Solid(FVector(-Half, -Deep, Floor - .25), FVector(Half, 0., Floor));
		Solid(FVector(-Half, -Deep, Top), FVector(Half, 0., Top + .2));
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("blocks"))) { const TArray<TSharedPtr<FJsonValue>>& B = V->AsArray(); if (B.Num() >= 6) Solid(FVector(B[0]->AsNumber(), B[2]->AsNumber(), B[4]->AsNumber()), FVector(B[1]->AsNumber(), B[3]->AsNumber(), B[5]->AsNumber())); }
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("leaves")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		const FString Model = O->GetStringField(TEXT("model"));
		Take(Model);
		FLeaf L;
		L.At = FVector(O->GetNumberField(TEXT("a")), O->GetNumberField(TEXT("b")), Floor); L.Turn = O->GetNumberField(TEXT("turn")); L.Slide = O->GetNumberField(TEXT("slide"));
		for (UStaticMeshComponent* C : Put(TEXT("Land"), Model, true)) { C->SetRelativeLocation(L.At * 100.); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); L.Parts.Add(C); }
		Leaves.Add(MoveTemp(L));
	}
	for (const FLamp& L : Lamps)
	{
		UPointLightComponent* O = NewObject<UPointLightComponent>(this);
		O->SetMobility(EComponentMobility::Movable);
		O->SetupAttachment(RootComponent);
		O->SetRelativeLocation(L.At * 100.);
		O->SetIntensityUnits(ELightUnits::Candelas); O->SetIntensity(L.Power);
		O->SetLightColor(L.Color);
		O->SetAttenuationRadius(L.Reach); O->SetSourceRadius(6.f); O->SetSoftSourceRadius(22.f);
		O->SetCastShadows(L.bShade);
		O->SetVisibility(false);
		O->RegisterComponent();
		Lights.Add(O);
	}
}

TArray<FTransform> AJadeHouse::Take(const FString& Model)
{
	TArray<FTransform> Out;
	const FString Pane = Model + TEXT("_glass");
	const auto Is = [&](const UStaticMesh* M) { return M && (M->GetName() == Model || M->GetName() == Pane); };
	const auto Gone = [](AActor* A) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); };
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (const UStaticMeshComponent* C = It->GetStaticMeshComponent(); C && Is(C->GetStaticMesh())) { if (C->GetStaticMesh()->GetName() == Model) Out.Add(It->GetActorTransform()); Gone(*It); }
	for (TActorIterator<AJadeCrowd> It(GetWorld()); It; ++It)
		if (Is(It->Model)) { if (It->Model->GetName() == Model) Out.Append(It->Places); Gone(*It); }
	return Out;
}

TArray<UStaticMeshComponent*> AJadeHouse::Put(const FString& Folder, const FString& Model, bool bSolid)
{
	TArray<UStaticMeshComponent*> Out;
	for (const TCHAR* End : { TEXT(""), TEXT("_glass") })
	{
		const FString Name = Model + End;
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/%s/%s.%s"), *Folder, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M) { if (!*End) UE_LOG(LogTemp, Warning, TEXT("Jade: the model %s is not here"), *Name); continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(M);
		C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		if (*End) C->SetCastShadow(false);
		C->RegisterComponent();
		Out.Add(C); All.Add(C);
	}
	return Out;
}

bool AJadeHouse::Holds(const FVector& P, double Pad) const
{
	const FVector Q = In(P);
	return FMath::Abs(Q.X) < Half + Pad && Q.Y < Pad && Q.Y > -Deep - Pad && Q.Z > -.5 && Q.Z < Top + .5;
}

void AJadeHouse::Tick(float Dt)
{
	Super::Tick(Dt);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector Q = In(PC->PlayerCameraManager->GetCameraLocation());
	Eye = FVector::Dist(Q, FVector(0., -Deep * .5, 1.5));
	if (const bool bNow = Eye < Deep * .5 + (bLit ? 48. : 44.); bNow != bLit) { bLit = bNow; for (UPointLightComponent* L : Lights) L->SetVisibility(bLit); }
	if (Eye < 60.) Doors(Dt);
}

/** They open for whoever comes close. */
void AJadeHouse::Doors(float Dt)
{
	if (Leaves.IsEmpty()) return;
	bool bWho = false;
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It && !bWho; ++It)
	{
		if (It->Riding() || It->InSky()) continue;
		const FVector Q = In(It->GetActorLocation());
		bWho = FMath::Abs(Q.X - Door.X) < Door.Y + .7 && FMath::Abs(Q.Y) < 1.9 && FMath::Abs(Q.Z - 1.) < 2.;
	}
	if (bWho && !bOpening) AJadeFx::Say(this, Bell, Spot(Door.X, 0., 2.), .55f, 2200.f);
	bOpening = bWho;
	const float Was = Open;
	Open = FMath::Clamp(Open + (bWho ? Dt / .38f : -Dt / .75f), 0.f, 1.f);
	if (Open == Was) return;
	if (Open <= 0.f) AJadeFx::Say(this, Shut, Spot(Door.X, 0., 1.), .6f, 2000.f);
	const double K = FMath::SmoothStep(0., 1., static_cast<double>(Open));
	for (const FLeaf& L : Leaves)
		for (UStaticMeshComponent* C : L.Parts)
		{
			C->SetRelativeLocationAndRotation((L.At + FVector(L.Slide * K, 0., 0.)) * 100., FRotator(0., -FMath::RadiansToDegrees(L.Turn * K), 0.));
			if ((Was <= 0.f) != (Open <= 0.f)) C->SetCollisionEnabled(Open <= 0.f ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
}

// ---------------------------------------------------------------- the barber shop
namespace
{
	constexpr double GlassA = -4.363, GlassHalf = .635, GlassLow = 1.115, GlassHigh = 2.495;      // the mirrors
	constexpr int32 PictureW = 1100, PictureH = 1196, Settled = 14;                   // Settled: so many pictures until the light in a mirror is right
}

AJadeSalon::AJadeSalon()
{
	Id = TEXT("salon");
	for (const double B : { -1.747, -3.797, -5.847 }) Lamps.Add({ FVector(-1.9, B, 2.40), 7.5f, 720.f, true });
	for (const double B : { -2.397, -5.297 }) Lamps.Add({ FVector(1.7, B, 2.40), 6.5f, 700.f, false });
	for (const double B : { -1.8, -3.78, -5.76 }) Lamps.Add({ FVector(-4.02, B, 1.95), 1.3f, 300.f, false });     // the bulbs beside the mirrors
	Glass = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(RootComponent);
	Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glass->SetCastShadow(false);
	Glass->bAffectDistanceFieldLighting = false;
	Eye2 = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Eye"));
	Eye2->SetupAttachment(RootComponent);
	Eye2->bCaptureEveryFrame = false; Eye2->bCaptureOnMovement = false; Eye2->bAlwaysPersistRenderingState = true;
	Eye2->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	Eye2->bUseCustomProjectionMatrix = true;
	Eye2->MaxViewDistanceOverride = 3000.f;
	Eye2->LODDistanceFactor = 1.5f;
	// a second whole picture costs as much as the first: what nobody misses in a mirror stays off
	Eye2->ShowFlags.SetLumenReflections(false); Eye2->ShowFlags.SetScreenSpaceReflections(false); Eye2->ShowFlags.SetVolumetricFog(false); Eye2->ShowFlags.SetMotionBlur(false);
	Eye2->ShowFlags.SetBloom(false); Eye2->ShowFlags.SetContactShadows(false); Eye2->ShowFlags.SetCloud(false);
}

AJadeSalon* AJadeSalon::Of(const UObject* World)
{
	const UWorld* W = World ? World->GetWorld() : nullptr;
	if (!W) return nullptr;
	for (TActorIterator<AJadeSalon> It(W); It; ++It) return *It;
	return nullptr;
}

void AJadeSalon::BeginPlay()
{
	Super::BeginPlay();
	if (Stations.Num() < Chairs) return;
	const TArray<FTransform> Stood = Take(TEXT("barberchair"));
	for (int32 I = 0; I < Chairs; ++I)
	{
		const FVector At = Spot(ChairA, Stations[I], Floor);
		FQuat Base = FQuat::Identity;
		double Best = 1e12;
		for (const FTransform& T : Stood) if (const double Far = FVector::DistSquared(T.GetLocation(), At); Far < Best) { Best = Far; Base = T.GetRotation(); }
		Bases.Add(Base);
		for (UStaticMeshComponent* C : Put(TEXT("Land"), TEXT("barberchair"), true)) { C->SetWorldLocationAndRotation(At, Base); Stools.Add(C); }
	}
	for (const FTransform& T : Take(TEXT("barberpole"))) for (UStaticMeshComponent* C : Put(TEXT("Land"), TEXT("barberpole"), false)) { C->SetWorldTransform(T); Pole.Add(C); }

	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Mirror.M_Mirror"));
	for (int32 I = 0; I < Chairs; ++I)
	{
		UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(this);
		T->RenderTargetFormat = RTF_RGBA16f; T->ClearColor = FLinearColor(.02f, .022f, .022f); T->bAutoGenerateMips = false;
		T->InitAutoFormat(PictureW, PictureH); T->UpdateResourceImmediate(true);
		Pictures.Add(T);
		const double B0 = Stations[I] - GlassHalf, B1 = Stations[I] + GlassHalf;
		// the camera behind the glass looks into the room: b goes to its right
		const TArray<FVector> V = { FVector(GlassA, B0, GlassLow) * 100., FVector(GlassA, B1, GlassLow) * 100., FVector(GlassA, B1, GlassHigh) * 100., FVector(GlassA, B0, GlassHigh) * 100. };
		const TArray<FVector2D> UV = { { 0., 1. }, { 1., 1. }, { 1., 0. }, { 0., 0. } };
		TArray<FVector> Out; Out.Init(FVector::XAxisVector, 4);
		Glass->CreateMeshSection_LinearColor(I, V, { 0, 2, 1, 0, 3, 2 }, Out, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		UMaterialInstanceDynamic* M = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
		if (M) { M->SetTextureParameterValue(TEXT("Map"), T); Glass->SetMaterial(I, M); }
		Looks.Add(M);
	}
	FPostProcessSettings& P = Eye2->PostProcessSettings;
	P.bOverride_DynamicGlobalIlluminationMethod = true; P.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
	P.bOverride_ReflectionMethod = true; P.ReflectionMethod = EReflectionMethod::None;
}

AJadeCharacter* AJadeSalon::In2(int32 Chair) const
{
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It) if (It->Sits.Where == Chair + 1) return *It;
	return nullptr;
}

int32 AJadeSalon::Free(const AJadeCharacter& Who) const
{
	if (Stations.Num() < Chairs || Who.Sits.Where || Who.Riding() || Who.InSky() || Who.Lying() || !Holds(Who.GetActorLocation())) return -1;
	const FVector Q = In(Who.GetActorLocation());
	int32 Best = -1;
	double Near = 1.45;
	for (int32 I = 0; I < Chairs; ++I) if (const double Far = FVector2D::Distance(FVector2D(Q), FVector2D(ChairA, Stations[I])); Far < Near && !In2(I)) { Near = Far; Best = I; }
	return Best;
}

bool AJadeSalon::Use(AJadeCharacter& Who)
{
	const int32 I = Free(Who);
	if (I < 0) return false;
	Who.TakeSeat(I + 1, Seat(I), Facing(-1., 0.), TEXT("chair_sit"));
	AJadeFx::Say(this, TEXT("Sit"), Seat(I), .8f, 1600.f);
	return true;
}

void AJadeSalon::Leave(AJadeCharacter& Who)
{
	const int32 I = Who.Sits.Where - 1;
	if (I < 0 || !Stations.IsValidIndex(I)) return;
	Who.StandUp(Spot(ChairA + .30, Stations[I] + .80, Floor), Facing(-1., 0.));
	AJadeFx::Say(this, TEXT("Sit"), Seat(I), .5f, 1600.f);
}

void AJadeSalon::Watch(int32 Chair, float Yaw, float Pitch, FVector& At, FVector& To) const
{
	const double B = Stations.IsValidIndex(Chair) ? Stations[Chair] : 0.;
	const FVector Head(ChairA, B, 1.47);
	const FQuat Q(FVector::ZAxisVector, FMath::DegreesToRadians(Yaw));
	const auto Round = [&](const FVector& P) { const FVector D = Q.RotateVector(P - Head); const FVector Side1 = Q.RotateVector(FVector(0., 1., 0.)); return Head + D.RotateAngleAxis(Pitch, Side1); };
	FVector P = Round(FVector(ChairA + 1.30, B - .62, 1.70)), T = Round(FVector(ChairA - .70, B - .66, 1.55));
	P.X = FMath::Clamp(P.X, -4.22, 4.15); P.Y = FMath::Clamp(P.Y, -7.2, -.35); P.Z = FMath::Clamp(P.Z, .35, 2.9);
	At = Spot(P.X, P.Y, P.Z); To = Spot(T.X, T.Y, T.Z);
}

/** One picture of what the mirror shows for an eye that is there (metres, in the house): the room, seen by the same eye behind the glass. */
void AJadeSalon::Mirror(int32 Which, const FVector& From)
{
	const double D = From.X - GlassA, L = Stations[Which] - GlassHalf - From.Y, R = Stations[Which] + GlassHalf - From.Y, B = GlassLow - From.Z, T = GlassHigh - From.Z;
	if (D < .05) return;
	FMatrix M(ForceInitToZero);
	M.M[0][0] = 2. * D / (R - L); M.M[2][0] = -(R + L) / (R - L);
	M.M[1][1] = 2. * D / (T - B); M.M[2][1] = -(T + B) / (T - B);
	M.M[2][3] = 1.; M.M[3][2] = D * 100. + 1.;
	Eye2->CustomProjectionMatrix = M;
	Eye2->TextureTarget = Pictures[Which];
	Eye2->SetWorldLocationAndRotation(Spot(2. * GlassA - From.X, From.Y, From.Z), FRotator(0., Facing(1., 0.), 0.));
	if (Live != Which) Eye2->bCameraCutThisFrame = true;
	Live = Which;
	Eye2->CaptureSceneDeferred();
}

void AJadeSalon::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Stations.Num() < Chairs || Eye > 60.) return;
	Spun = FMath::Fmod(Spun + Dt * 74.5f, 360.f);
	for (UStaticMeshComponent* C : Pole) C->SetRelativeRotation(FRotator(0., -Spun, 0.));

	bool bCut = false;
	for (int32 I = 0; I < Chairs; ++I)
	{
		const AJadeCharacter* Who = In2(I);
		const double Goal = Who ? FRotator::NormalizeAxis(Who->GetActorRotation().Yaw - Facing(-1., 0.)) : 0., Gap = FRotator::NormalizeAxis(Goal - Turned[I]);
		if (Who && Who->Sits.Cutting > 0.f) { bCut = true; if ((Snips -= Dt) <= 0.f) { Snips = FMath::FRandRange(.17f, .33f); AJadeFx::Say(this, TEXT("Snip"), Spot(ChairA, Stations[I], 1.6), .8f, 1500.f, FMath::FRandRange(.94f, 1.06f)); } }
		if (FMath::Abs(Gap) < .01) continue;
		Turned[I] += Gap * (Who ? 1. : 1. - FMath::Exp(-Dt * 4.));
		if (Stools.IsValidIndex(I)) Stools[I]->SetWorldRotation(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Turned[I])) * Bases[I]);
	}
	if (!bCut) Snips = 0.f;

	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It) It->bIndoors = Holds(It->GetActorLocation(), -.1);
	// the mirrors: the one that is looked into shows what happens, the others keep their last picture
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Q = In(PC->PlayerCameraManager->GetCameraLocation());
	if (Eye > 14. || Q.X < GlassA + .1) return;
	const FVector Way = GetActorTransform().InverseTransformVectorNoScale(PC->PlayerCameraManager->GetCameraRotation().Vector());
	for (int32 I = 0; I < Chairs; ++I) if (Drawn[I] < Settled) { ++Drawn[I]; Mirror(I, FVector(-1., Stations[I] - .5, 1.6)); return; }
	int32 Best = -1;
	double Most = .30;
	for (int32 I = 0; I < Chairs; ++I)
	{
		const FVector D = FVector(GlassA, Stations[I], 1.8) - Q;
		const double Seen = FVector::DotProduct(D.GetSafeNormal(), Way) / FMath::Max(1., D.Size() * .35);
		if (Seen > Most) { Most = Seen; Best = I; }
	}
	// at most fifty pictures a second, that leaves time for the room itself
	Pause -= Dt;
	if (Best >= 0 && (Best != Live || Pause <= 0.f)) { Pause = FMath::Max(Pause, -.02f) + .02f; Mirror(Best, Q); }
}

FString AJadeSalon::Note() const
{
	const AJadeCharacter* Who = nullptr;
	for (int32 I = 0; I < Chairs && !Who; ++I) Who = In2(I);
	return FString::Printf(TEXT("salon: %d stools, pole %d, live mirror %d, camera %.1f m, sits %d"), Stools.Num(), Pole.Num(), Live, Eye, Who ? Who->Sits.Where : 0);
}
