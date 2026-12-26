#include "JadeStation.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const FVector AJadeStation::Origin(300000., 300000., 0.);

// ---------------------------------------------------------------- the plan
TConstArrayView<FBox2D> FJadePlan::Gates()
{
	static const FBox2D All[] = { { { -34.6, 6.4 }, { -34.2, 8.8 } }, { { 34.2, 4.6 }, { 34.6, 8.4 } }, { { -14.9, 13.95 }, { -13.3, 14.15 } }, { { -.8, 13.95 }, { .8, 14.15 } }, { { 25.9, 13.95 }, { 27.5, 14.15 } }, { { -2.6, -14.35 }, { 2.6, -14.1 } }, { { -28.2, -14.35 }, { -26., -14.1 } }, { { 27., -14.35 }, { 29.2, -14.1 } } };
	return All;
}

bool FJadePlan::Load()
{
	FString Text;
	TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Jade/World/station.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return false;
	const auto Row = [](const TSharedPtr<FJsonValue>& V) { TArray<double> Out; for (const TSharedPtr<FJsonValue>& N : V->AsArray()) Out.Add(N->AsNumber()); return Out; };
	Blocks.Reset(); Cells.Reset(); Lamps.Reset();
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("blocks")))
	{
		const TArray<double> N = Row(V);
		if (N.Num() < 6) continue;
		const int32 Index = Blocks.Add({ N[0], N[1], N[2], N[3], N[4], N[5], N.Num() > 6 && N[6] > 0. });
		for (int32 I = FMath::FloorToInt32((N[0] - 1.) / 2.); I <= FMath::FloorToInt32((N[1] + 1.) / 2.); ++I)
			for (int32 K = FMath::FloorToInt32((N[2] - 1.) / 2.); K <= FMath::FloorToInt32((N[3] + 1.) / 2.); ++K) Cells.FindOrAdd(I * 4096 + K).Add(Index);
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("lamps"))) { const TArray<double> N = Row(V); if (N.Num() >= 7) Lamps.Add({ FVector(N[0], N[2], N[1]), static_cast<float>(N[3]), FLinearColor(N[4], N[5], N[6]) }); }
	const TSharedPtr<FJsonObject> S = J->GetObjectField(TEXT("spots"));
	const auto Read = [&S](const TCHAR* Name, TArray<FJadeSpot>& To)
	{
		To.Reset();
		const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
		if (!S->TryGetArrayField(Name, L)) return;
		for (const TSharedPtr<FJsonValue>& V : *L)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FJadeSpot P;
			P.At = FVector2D(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("z")));
			O->TryGetNumberField(TEXT("y"), P.Z); O->TryGetNumberField(TEXT("a"), P.Turn); O->TryGetNumberField(TEXT("w"), P.Wide); O->TryGetStringField(TEXT("title"), P.Title);
			To.Add(P);
		}
	};
	Read(TEXT("den"), Dens); Read(TEXT("ammo"), Ammo); Read(TEXT("aid"), Aid); Read(TEXT("fire"), Fires); Read(TEXT("spark"), Sparks); Read(TEXT("drip"), Drips); Read(TEXT("start"), Starts); Read(TEXT("zone"), Zones);
	return Blocks.Num() > 0 && Dens.Num() > 0 && Starts.Num() > 0 && Zones.Num() > 0;
}

bool FJadePlan::Free(const FVector2D& P, double Pad) const
{
	if (Beyond(P)) return false;
	if (const TArray<int32>* L = Round(P))
		for (const int32 I : *L)
		{
			const FJadeBlock& B = Blocks[I];
			if (B.Z1 > .35 && B.Z0 < 1.5 && FVector2D::Distance(P, FVector2D(FMath::Clamp(P.X, B.X0, B.X1), FMath::Clamp(P.Y, B.Y0, B.Y1))) < Pad) return false;
		}
	return true;
}

bool FJadePlan::KeepOut(FVector2D& P, double Pad, int32 Tries) const
{
	for (int32 N = 0; N < Tries; ++N)
	{
		const TArray<int32>* L = Round(P);
		if (!L) return true;
		bool bHit = false;
		for (const int32 I : *L)
		{
			const FJadeBlock& B = Blocks[I];
			if (B.Z1 <= .35 || B.Z0 >= 1.5) continue;
			const FVector2D C(FMath::Clamp(P.X, B.X0, B.X1), FMath::Clamp(P.Y, B.Y0, B.Y1)), D = P - C;
			const double Far = D.Size();
			if (Far >= Pad - 1e-5) continue;
			bHit = true;
			if (Far > 1e-5) { P = C + D / Far * Pad; continue; }
			const double S[] = { P.X - B.X0, B.X1 - P.X, P.Y - B.Y0, B.Y1 - P.Y };
			int32 K = 0;
			for (int32 Q = 1; Q < 4; ++Q) if (S[Q] < S[K]) K = Q;
			if (K == 0) P.X = B.X0 - Pad; else if (K == 1) P.X = B.X1 + Pad; else if (K == 2) P.Y = B.Y0 - Pad; else P.Y = B.Y1 + Pad;
		}
		if (!bHit) return true;
	}
	return false;
}

double FJadePlan::Cast(const FVector& From, const FVector& Way, double Reach) const
{
	double Far = Reach;
	for (const FJadeBlock& B : Blocks)
	{
		const double Lo[] = { B.X0, B.Y0, B.Z0 }, Hi[] = { B.X1, B.Y1, B.Z1 };
		double T0 = 0., T1 = Far;
		for (int32 I = 0; I < 3 && T0 <= T1; ++I)
		{
			if (FMath::Abs(Way[I]) < 1e-9) { if (From[I] < Lo[I] || From[I] > Hi[I]) T1 = -1.; continue; }
			const double P = (Lo[I] - From[I]) / Way[I], Q = (Hi[I] - From[I]) / Way[I];
			T0 = FMath::Max(T0, FMath::Min(P, Q)); T1 = FMath::Min(T1, FMath::Max(P, Q));
		}
		if (T0 > 0. && T0 <= T1) Far = FMath::Min(Far, T0);
	}
	return Far;
}

bool FJadePlan::Sees(const FVector2D& A, const FVector2D& B, double Za, double Zb) const
{
	const FVector From(A.X, A.Y, Za), Way = FVector(B.X, B.Y, Zb) - From;
	const double Long = Way.Size();
	return Long < .05 || Cast(From, Way / Long, Long - .02) >= Long - .021;
}

// ---------------------------------------------------------------- the way
void FJadeField::Make(const FJadePlan& Plan)
{
	W = FMath::RoundToInt32((FJadePlan::X1 - FJadePlan::X0) / Cell); H = FMath::RoundToInt32((FJadePlan::Y1 - FJadePlan::Y0) / Cell);
	bShut.SetNumUninitialized(W * H); Far.Init(65535, W * H);
	for (int32 J = 0; J < H; ++J) for (int32 I = 0; I < W; ++I) bShut[J * W + I] = !Plan.Free(FVector2D(FJadePlan::X0 + (I + .5) * Cell, FJadePlan::Y0 + (J + .5) * Cell), .27);
	const FVector2D Start(0., 3.);
	Flood(MakeArrayView(&Start, 1));
	for (int32 K = 0; K < W * H; ++K) if (Far[K] == 65535) bShut[K] = true;      // corners nobody can get into do not count
}

int32 FJadeField::Index(const FVector2D& P) const
{
	return FMath::Clamp(FMath::FloorToInt32((P.Y - FJadePlan::Y0) / Cell), 0, H - 1) * W + FMath::Clamp(FMath::FloorToInt32((P.X - FJadePlan::X0) / Cell), 0, W - 1);
}

/** The free square closest to a place. */
int32 FJadeField::Open(const FVector2D& P) const
{
	const int32 K = Index(P), I = K % W, J = K / W;
	if (!bShut[K]) return K;
	for (int32 R = 1; R < 6; ++R)
	{
		int32 Best = -1, Least = MAX_int32;
		for (int32 A = -R; A <= R; ++A) for (int32 B = -R; B <= R; ++B)
		{
			if (FMath::Max(FMath::Abs(A), FMath::Abs(B)) != R) continue;
			const int32 U = I + A, V = J + B;
			if (U < 0 || V < 0 || U >= W || V >= H || bShut[V * W + U]) continue;
			if (const int32 D = A * A + B * B; D < Least) { Least = D; Best = V * W + U; }
		}
		if (Best >= 0) return Best;
	}
	return -1;
}

void FJadeField::Flood(TConstArrayView<FVector2D> Goals)
{
	for (uint16& F : Far) F = 65535;
	for (TArray<int32>& R : Rings) R.Reset();
	int32 Left = 0;
	for (const FVector2D& G : Goals) if (const int32 K = Open(G); K >= 0 && Far[K]) { Far[K] = 0; Rings[0].Add(K); ++Left; }
	for (int32 D = 0; Left > 0 && D < 65000; ++D)
	{
		TArray<int32>& Ring = Rings[D & 7];
		for (int32 N = 0; N < Ring.Num(); ++N)
		{
			const int32 K = Ring[N];
			--Left;
			if (Far[K] != D) continue;
			const int32 I = K % W, J = K / W;
			const bool L = I > 0, R = I < W - 1, U = J > 0, V = J < H - 1;
			const auto Go = [&](int32 Q, int32 C) { if (bShut[Q] || Far[Q] <= D + C) return; Far[Q] = static_cast<uint16>(D + C); Rings[(D + C) & 7].Add(Q); ++Left; };
			if (L) Go(K - 1, 5);
			if (R) Go(K + 1, 5);
			if (U) Go(K - W, 5);
			if (V) Go(K + W, 5);
			if (L && U && !bShut[K - 1] && !bShut[K - W]) Go(K - W - 1, 7);
			if (R && U && !bShut[K + 1] && !bShut[K - W]) Go(K - W + 1, 7);
			if (L && V && !bShut[K - 1] && !bShut[K + W]) Go(K + W - 1, 7);
			if (R && V && !bShut[K + 1] && !bShut[K + W]) Go(K + W + 1, 7);
		}
		Ring.Reset();
	}
}

double FJadeField::Metres(const FVector2D& P) const { const int32 K = Open(P); return K < 0 || Far[K] == 65535 ? 1e9 : Far[K] / 5. * Cell; }

bool FJadeField::Way(const FVector2D& From, FVector2D& Out) const
{
	const int32 K = Open(From);
	if (K < 0) return false;
	const int32 I = K % W, J = K / W;
	int32 At = Far[K], Best = -1;
	if (bShut[Index(From)]) Best = K;
	else for (int32 A = -1; A <= 1; ++A) for (int32 B = -1; B <= 1; ++B)
	{
		const int32 U = I + A, V = J + B, Q = V * W + U;
		if (U < 0 || V < 0 || U >= W || V >= H || bShut[Q] || (A && B && (bShut[J * W + U] || bShut[V * W + I]))) continue;
		if (Far[Q] < At) { At = Far[Q]; Best = Q; }
	}
	if (Best < 0) return false;
	Out = FVector2D(FJadePlan::X0 + (Best % W + .5) * Cell, FJadePlan::Y0 + (Best / W + .5) * Cell) - From;
	return Out.Normalize();
}

// ---------------------------------------------------------------- the place itself
AJadeStation::AJadeStation()
{
	PrimaryActorTick.bCanEverTick = true;
	Shape = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
	Shape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);     // shots meet what is seen; people walk along the plain boxes
	RootComponent = Shape;
	Picture = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Picture"));
	Picture->SetupAttachment(Shape);
	Picture->bUnbound = true; Picture->Priority = 10.f;
	FPostProcessSettings& P = Picture->Settings;
	P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = P.bOverride_AutoExposureBias = true;
	P.AutoExposureMinBrightness = -3.2f; P.AutoExposureMaxBrightness = -.6f; P.AutoExposureBias = .2f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = .55f;
	P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = .18f;
}

void AJadeStation::Solid(const FVector& Lo, const FVector& Hi, bool bPeopleOnly)
{
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetMobility(EComponentMobility::Movable);
	B->SetupAttachment(Shape);
	B->SetRelativeLocation((Lo + Hi) * 50.);
	B->SetBoxExtent((Hi - Lo) * 50., false);
	B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	B->SetCollisionObjectType(ECC_WorldStatic);
	B->SetCollisionResponseToAllChannels(ECR_Ignore);
	B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	B->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	if (!bPeopleOnly) { B->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block); B->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); B->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block); }
	B->CanCharacterStepUpOn = Hi.Z > .5 ? ECB_No : ECB_Yes;
	B->RegisterComponent();
}

void AJadeStation::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(Origin);
	if (!Map.Load()) { UE_LOG(LogTemp, Error, TEXT("Jade: the plan of the station cannot be read")); return; }
	Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Land/Station.Station")));
	if (UStaticMesh* Glass = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Land/Station_glass.Station_glass")))
	{
		UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
		G->SetupAttachment(Shape); G->SetStaticMesh(Glass); G->SetCollisionEnabled(ECollisionEnabled::NoCollision); G->SetCastShadow(false); G->RegisterComponent();
	}
	for (const FJadeBlock& B : Map.Blocks) Solid(FVector(B.X0, B.Y0, B.Z0), FVector(B.X1, B.Y1, B.Z1));
	for (const FBox2D& G : FJadePlan::Gates()) Solid(FVector(G.Min.X, G.Min.Y, 0.), FVector(G.Max.X, G.Max.Y, 4.), true);
	Solid(FVector(-45., -25., -1.), FVector(45., 20., 0.));
	// ceilings: the rooms, and the vault over the platform in slices
	Solid(FVector(-30.2, 11.05, 2.3), FVector(30.2, 14., 2.6)); Solid(FVector(-9.4, -18.6, 3.3), FVector(9.4, -.2, 3.7)); Solid(FVector(-32.4, -17., 3.6), FVector(-11.6, -.2, 4.)); Solid(FVector(11.6, -17., 3.6), FVector(32.4, -.2, 4.)); Solid(FVector(11.6, -14.4, 3.), FVector(22.2, -7., 3.4));
	for (double Y = -.2; Y < 15.; Y += 1.5) { const double Z = 3.75 + 1.55 * FMath::Sqrt(FMath::Max(0., 1. - FMath::Square((Y + .75 - 7.4) / 7.9))); Solid(FVector(-38., Y, Z), FVector(40., Y + 1.5, Z + .4)); }

	for (const FJadeLamp& L : Map.Lamps)
	{
		if (L.At.Z > 5.6) continue;                                   // the moon has its own
		UPointLightComponent* O = NewObject<UPointLightComponent>(this);
		O->SetMobility(EComponentMobility::Movable);
		O->SetupAttachment(Shape);
		O->SetRelativeLocation(L.At * 100.);
		O->SetIntensityUnits(ELightUnits::Candelas);
		O->SetIntensity(L.Power * .75f);
		O->SetLightColor(L.Color);
		O->SetAttenuationRadius(FMath::Clamp(330.f + L.Power * 45.f, 380.f, 1150.f));
		O->SetSourceRadius(4.f); O->SetSoftSourceRadius(12.f);
		O->SetCastShadows(L.Power > 8.f);
		O->VolumetricScatteringIntensity = .7f;
		O->RegisterComponent();
		Lamps.Add(O);
	}
	Moon = NewObject<USpotLightComponent>(this);
	Moon->SetupAttachment(Shape);
	Moon->SetRelativeLocationAndRotation(FVector(720., 640., 1050.), FRotationMatrix::MakeFromX(FVector(840., 500., 0.) - FVector(720., 640., 1050.)).Rotator());
	Moon->SetIntensityUnits(ELightUnits::Candelas); Moon->SetIntensity(420.f); Moon->SetLightColor(FLinearColor(.55f, .72f, 1.f));
	Moon->SetInnerConeAngle(12.f); Moon->SetOuterConeAngle(19.f); Moon->SetAttenuationRadius(1500.f); Moon->SetSourceRadius(10.f);
	Moon->VolumetricScatteringIntensity = 5.f;
	Moon->RegisterComponent();
	if (Map.Fires.Num())
	{
		Fire = NewObject<UPointLightComponent>(this);
		Fire->SetupAttachment(Shape); Fire->SetRelativeLocation(FVector(Map.Fires[0].At.X, Map.Fires[0].At.Y, Map.Fires[0].Z + .45) * 100.);
		Fire->SetIntensityUnits(ELightUnits::Candelas); Fire->SetLightColor(FLinearColor(1.f, .45f, .12f)); Fire->SetAttenuationRadius(900.f); Fire->SetIntensity(26.f);
		Fire->RegisterComponent();
	}

	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	const auto Sheet = [this, Plane](const TCHAR* Look, double Wide)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Shape); C->SetStaticMesh(Plane); C->SetRelativeScale3D(FVector(Wide));
		C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Look));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->bAffectDynamicIndirectLighting = false;
		C->RegisterComponent();
		return C;
	};
	Ring = Sheet(TEXT("/Game/Jade/Materials/M_Ring.M_Ring"), 8.4);
	Ring->SetVisibility(false);
	for (int32 I = 0; I < BoxCount(); ++I)
	{
		UStaticMeshComponent* S = Sheet(IsAid(I) ? TEXT("/Game/Jade/Materials/M_MarkAid.M_MarkAid") : TEXT("/Game/Jade/Materials/M_MarkAmmo.M_MarkAmmo"), .2);
		S->SetRelativeLocation(FVector(Box(I).At.X, Box(I).At.Y, (Box(I).Z > 0. ? Box(I).Z : .9) + .42) * 100.);
		Signs.Add(S);
	}
}

void AJadeStation::Mark(int32 Zone)
{
	if (!Ring) return;
	Ring->SetVisibility(Map.Zones.IsValidIndex(Zone));
	if (Map.Zones.IsValidIndex(Zone)) Ring->SetRelativeLocation(FVector(Map.Zones[Zone].At.X, Map.Zones[Zone].At.Y, .025) * 100.);
}

void AJadeStation::Spent(int32 Box1, bool bYes) { if (Signs.IsValidIndex(Box1)) Signs[Box1]->SetVisibility(!bYes); }

void AJadeStation::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	if (Fire) Fire->SetIntensity(26.f + 7.f * FMath::Sin(Clock * 11.f) * FMath::Sin(Clock * 7.3f) + 3.f * FMath::Sin(Clock * 23.f));
	// three old tubes that flicker
	for (int32 I = 4; I < Lamps.Num(); I += 13)
	{
		const float N = FMath::Sin(Clock * 1.7f + I) + FMath::Sin(Clock * 2.9f + I * 2.f) * .7f;
		const bool bOff = N > 1.25f && FMath::Frac(Clock * 13.f + I * .37f) < .55f;
		if (Lamps[I]->IsVisible() == bOff) Lamps[I]->SetVisibility(!bOff);
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;
	FVector Eye; FRotator Turned;
	PC->GetPlayerViewPoint(Eye, Turned);
	for (UStaticMeshComponent* S : Signs)
	{
		const FVector To = Eye - S->GetComponentLocation();
		const double Far = To.Size();
		S->SetWorldRotation(FRotationMatrix::MakeFromZX(To, FVector::UpVector).Rotator());
		S->SetWorldScale3D(FVector(FMath::Clamp(Far * .00035, .13, .34) * (Far < 1600. && Far > 90. ? 1. : 0.001)));
	}
}
