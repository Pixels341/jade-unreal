#include "JadeSail.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* const ShapeIds[] = { TEXT("wing"), TEXT("glider"), TEXT("round") };
	const TCHAR* const ShapeNames[] = { TEXT("Wing"), TEXT("Glider"), TEXT("Round") };
	const TCHAR* const PatternIds[] = { TEXT("plain"), TEXT("cells"), TEXT("stripes"), TEXT("chevron"), TEXT("sun"), TEXT("fade"), TEXT("rainbow"), TEXT("checks"), TEXT("camo"), TEXT("stars"), TEXT("flames"), TEXT("blossom"), TEXT("waves"), TEXT("rings") };
	const TCHAR* const PatternNames[] = { TEXT("Plain"), TEXT("Cells"), TEXT("Stripes"), TEXT("Chevron"), TEXT("Sun rays"), TEXT("Fade"), TEXT("Rainbow"), TEXT("Checks"), TEXT("Camouflage"), TEXT("Stars"), TEXT("Flames"), TEXT("Blossoms"), TEXT("Waves"), TEXT("Rings") };
	const uint32 Hues[] = { 0xff4f9a, 0xe8323c, 0xf0702a, 0xffcf2e, 0x35b558, 0x19b5c4, 0x2f6fe0, 0x7a4be0, 0x17181c, 0x7d8794, 0xf4f3ee, 0x8a5a34 };
	const TCHAR* const HueNames[] = { TEXT("Pink"), TEXT("Red"), TEXT("Orange"), TEXT("Yellow"), TEXT("Green"), TEXT("Turquoise"), TEXT("Blue"), TEXT("Violet"), TEXT("Black"), TEXT("Gray"), TEXT("White"), TEXT("Brown") };
	const uint32 Fumes[] = { 0x000000, 0xffffff, 0xff4f9a, 0xff3b30, 0xff9a1f, 0xffe04a, 0x3ddc6a, 0x2f9bff, 0x9a5bff };
	const TCHAR* const FumeNames[] = { TEXT("None"), TEXT("White"), TEXT("Pink"), TEXT("Red"), TEXT("Orange"), TEXT("Yellow"), TEXT("Green"), TEXT("Blue"), TEXT("Violet") };
	FLinearColor Of(uint32 Hex) { return FLinearColor(FColor(static_cast<uint8>(Hex >> 16), static_cast<uint8>(Hex >> 8), static_cast<uint8>(Hex))); }
	const TCHAR* const Config = TEXT("Jade");
}

const TCHAR* FJadeDesign::ShapeName(int32 I) { return ShapeNames[I]; }
const TCHAR* FJadeDesign::PatternName(int32 I) { return PatternNames[I]; }
const TCHAR* FJadeDesign::ColorName(int32 I) { return HueNames[I]; }
const TCHAR* FJadeDesign::SmokeName(int32 I) { return FumeNames[I]; }
FLinearColor FJadeDesign::Color(int32 I) { return Of(Hues[I]); }
FLinearColor FJadeDesign::SmokeColor(int32 I) { return Of(Fumes[I]); }
void FJadeDesign::Clean() { Shape = FMath::Clamp(Shape, 0, Shapes - 1); Pattern = FMath::Clamp(Pattern, 0, Patterns - 1); A = FMath::Clamp(A, 0, Colors - 1); B = FMath::Clamp(B, 0, Colors - 1); C = FMath::Clamp(C, 0, Colors - 1); Smoke = FMath::Clamp(Smoke, 0, Smokes - 1); }
void FJadeDesign::Read()
{
	int32* const Into[] = { &Shape, &Pattern, &A, &B, &C, &Smoke };
	const TCHAR* const Keys[] = { TEXT("SailShape"), TEXT("SailPattern"), TEXT("SailColor1"), TEXT("SailColor2"), TEXT("SailColor3"), TEXT("SailSmoke") };
	for (int32 I = 0; I < 6; ++I) GConfig->GetInt(Config, Keys[I], *Into[I], GGameUserSettingsIni);
	Clean();
}
void FJadeDesign::Write() const
{
	const int32 Is[] = { Shape, Pattern, A, B, C, Smoke };
	const TCHAR* const Keys[] = { TEXT("SailShape"), TEXT("SailPattern"), TEXT("SailColor1"), TEXT("SailColor2"), TEXT("SailColor3"), TEXT("SailSmoke") };
	for (int32 I = 0; I < 6; ++I) GConfig->SetInt(Config, Keys[I], Is[I], GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
FJadeDesign FJadeDesign::Any(FRandomStream& Dice)
{
	FJadeDesign D;
	D.Shape = Dice.RandRange(0, 2); D.Pattern = Dice.RandRange(1, Patterns - 1);
	D.A = Dice.RandRange(0, 7); D.B = Dice.RandRange(8, 10); D.C = Dice.RandRange(0, Colors - 1);
	if (D.C == D.A || D.C == D.B) D.C = D.B == 10 ? 8 : 10;
	D.Smoke = Dice.RandRange(1, Smokes - 1);
	return D;
}
FJadeDesign FJadeDesign::From(const TArray<float>& N, int32 At)
{
	FJadeDesign D;
	if (N.Num() < At + 6) return D;
	const auto I = [&](int32 K) { return FMath::RoundToInt(FMath::Clamp(N[At + K], 0.f, 100.f)); };
	D.Shape = I(0); D.Pattern = I(1); D.A = I(2); D.B = I(3); D.C = I(4); D.Smoke = I(5);
	D.Clean();
	return D;
}

// ---------------------------------------------------------------- the parachute
AJadeSail::AJadeSail()
{
	PrimaryActorTick.bCanEverTick = true;
	Cloth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cloth"));
	RootComponent = Cloth;
	Cloth->SetMobility(EComponentMobility::Movable);
	Cloth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cloth->SetBoundsScale(1.3f);
	SetActorHiddenInGame(true);
}

void AJadeSail::Be(const FJadeDesign& New)
{
	if (bMade && New == Design) return;
	const bool bShape = !bMade || New.Shape != Design.Shape;
	Design = New; Design.Clean(); bMade = true;
	const TCHAR* Shape = ShapeIds[Design.Shape];
	if (bShape) { Cloth->EmptyOverrideMaterials(); Cloth->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sky/Chute_%s.Chute_%s"), Shape, Shape))); Paint = nullptr; }
	if (!Cloth->GetStaticMesh()) return;
	if (!Paint)
	{
		const int32 Slot = FMath::Max(0, Cloth->GetMaterialIndex(TEXT("sky_cloth")));
		Paint = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Sail.M_Sail")), this);
		Cloth->SetMaterial(Slot, Paint);
	}
	const auto Picture = [](const FString& Name) { return LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Jade/Pictures/%s.%s"), *Name, *Name)); };
	if (UTexture* T = Picture(FString::Printf(TEXT("sky_%s_%s"), Shape, PatternIds[Design.Pattern]))) Paint->SetTextureParameterValue(TEXT("Pattern"), T);
	if (UTexture* T = Picture(FString::Printf(TEXT("sky_seam_%s"), Shape))) Paint->SetTextureParameterValue(TEXT("Seam"), T);
	Paint->SetVectorParameterValue(TEXT("A"), FJadeDesign::Color(Design.A));
	Paint->SetVectorParameterValue(TEXT("B"), FJadeDesign::Color(Design.B));
	Paint->SetVectorParameterValue(TEXT("C"), FJadeDesign::Color(Design.C));
	Paint->SetScalarParameterValue(TEXT("Own"), Design.Pattern == 6 ? 1.f : 0.f);      // the rainbow brings its colors along
}

void AJadeSail::Place(const FVector& At, float Yaw, float Roll, float Pitch, float Open)
{
	if (Open <= .01f) { Hide(); return; }
	Gone = 0.f;
	SetActorHiddenInGame(false);
	const float O = FMath::Clamp(Open, 0.f, 1.f), W = .07f + .93f * FMath::Pow(O, 1.7f) * (1.f + .10f * FMath::Sin(PI * O) * (1.f - O));
	SetActorTransform(FTransform(FRotator(Pitch, Yaw, Roll).Quaternion() * FRotator(0.f, -90.f, 0.f).Quaternion(), At, FVector(W, .22f + .78f * O, .55f + .45f * FMath::Min(1.f, O * 1.7f))));
}

void AJadeSail::Drop() { if (Gone > 0.f || IsHidden()) return; Gone = .001f; Fell = GetActorTransform(); }

void AJadeSail::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Gone <= 0.f) return;
	Gone += Dt;
	const float A = FMath::Min(1.f, Gone / 1.15f), Q = FMath::Clamp((Gone - 1.15f) / .8f, 0.f, 1.f);
	const FVector Ahead = Fell.GetRotation().RotateVector(FVector::YAxisVector).GetSafeNormal2D();
	FVector S = Fell.GetScale3D() * FVector(1.f - .35f * A, 1.f - .2f * A, 1.f - .55f * A * A);
	S *= FMath::Max(.01f, 1.f - Q);
	SetActorTransform(FTransform(FQuat(FVector::CrossProduct(FVector::UpVector, Ahead), -1.35f * A * A) * Fell.GetRotation(), Fell.GetLocation() - Ahead * 260.f * A - FVector(0., 0., 110. * A + 60. * Q), S));
	if (Q >= 1.f) { Gone = 0.f; SetActorHiddenInGame(true); }
}

// ---------------------------------------------------------------- the plane
AJadePlane::AJadePlane()
{
	PrimaryActorTick.bCanEverTick = true;
	const auto Part = [this](const TCHAR* Name, USceneComponent* To, const FVector& At) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name); if (To) C->SetupAttachment(To); C->SetMobility(EComponentMobility::Movable); C->SetRelativeLocation(At); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Hull = Part(TEXT("Hull"), RootComponent, FVector::ZeroVector);
	Hull->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));                  // the models look along Y
	Gate = Part(TEXT("Gate"), Hull, FVector(0., -340., -150.));
	Lamp = Part(TEXT("Lamp"), Hull, FVector::ZeroVector);
	Props.Add(Part(TEXT("Prop0"), Hull, FVector(430., 402., 162.)));
	Props.Add(Part(TEXT("Prop1"), Hull, FVector(-430., 402., 162.)));
	Sound = CreateDefaultSubobject<UAudioComponent>(TEXT("Sound"));
	Sound->SetupAttachment(RootComponent);
	Sound->bAutoActivate = false;
}

void AJadePlane::BeginPlay()
{
	Super::BeginPlay();
	const auto Model = [](UStaticMeshComponent* C, const TCHAR* Name) { C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sky/%s.%s"), Name, Name))); };
	Model(Hull, TEXT("Plane")); Model(Gate, TEXT("Plane_ramp")); Model(Lamp, TEXT("Plane_lamp"));
	for (UStaticMeshComponent* P : Props) Model(P, TEXT("Plane_prop"));
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Engine_plane.Engine_plane")))
	{
		FSoundAttenuationSettings Far;
		Far.bSpatialize = true; Far.AttenuationShapeExtents = FVector(1500.f); Far.FalloffDistance = 30000.f;
		Sound->bOverrideAttenuation = true; Sound->AttenuationOverrides = Far;
		Sound->SetSound(S); Sound->SetVolumeMultiplier(.55f); Sound->Play();
	}
}

void AJadePlane::Fly(const FVector& At, float Yaw, float Bank, float Ramp, bool bReady)
{
	SetActorLocationAndRotation(At, FRotator(0.f, Yaw, Bank));
	Goal = Ramp;
	if (bReady == bGreen) return;
	bGreen = bReady;
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, bReady ? TEXT("/Game/Jade/Materials/Sky/MI_sky_light_25ff60.MI_sky_light_25ff60") : TEXT("/Game/Jade/Materials/Sky/MI_sky_light_ff3b30.MI_sky_light_ff3b30"))) Lamp->SetMaterial(0, M);
}

void AJadePlane::Tick(float Dt)
{
	Super::Tick(Dt);
	Down += (Goal - Down) * (1.f - FMath::Exp(-Dt * 1.6f));
	Turn = FMath::Fmod(Turn + Dt * 47.f, 2.f * PI);
	Gate->SetRelativeRotation(FQuat(FVector::XAxisVector, .62f * Down));
	for (UStaticMeshComponent* P : Props) P->SetRelativeRotation(FQuat(FVector::YAxisVector, Turn));
}

FVector AJadePlane::Seat(int32 N) const { return Hull->GetComponentTransform().TransformPosition(FVector(N % 2 ? 52. : -52., 390. - (N / 2) * 118., -114.)); }
