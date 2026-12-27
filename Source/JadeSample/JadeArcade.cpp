#include "JadeArcade.h"
#include "JadeAnim.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeLink.h"
#include "JadeMoves.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	double Soft6(double X) { X = FMath::Clamp(X, 0., 1.); return X * X * (3. - 2. * X); }
	double Near6(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
	double Ease6(double A, double B, double K, double Dt) { return A + (B - A) * (1. - FMath::Exp(-Dt * K)); }
}

// ---------------------------------------------------------------- the camera
void FJadeLens::Put(const FVector& T, const FVector& P, double F)
{
	const double OX = P.X - T.X, OY = P.Y - T.Y;
	X.Set(T.X); Y.Set(T.Y); Z.Set(T.Z); Yaw.Set(FMath::Atan2(OX, OY)); Up.Set(P.Z - T.Z); R.Set(FMath::Sqrt(OX * OX + OY * OY)); Fov.Set(F);
}

void FJadeLens::Start(const FVector& P, const FVector& Way, double F, double Far)
{
	Stop();
	Put(P + Way * Far, P, F);
	bOn = true;
}

FJadeLens::FShot FJadeLens::Follow(const FShot& W, double Dt)
{
	Dt = FMath::Clamp(Dt, 0., .1);
	Time += Dt;
	if (W.bCut) { Put(W.T, W.P, W.Fov); What = W.What; Age = 9.; Soft = W.Soft; Blend = W.Blend; }
	const double OX = W.P.X - W.T.X, OY = W.P.Y - W.T.Y;
	if (!bOn) { Put(W.T, W.P, W.Fov); bOn = true; What = W.What; Age = 9.; }
	if (W.What != What) { What = W.What; Age = 0.; Soft = W.Soft; Blend = W.Blend; }
	Age += Dt;
	const double Full = 2. * W.Quick, Slow = FMath::Min(Full, Soft), K = Slow * FMath::Pow(Full / Slow, Soft6(Age / Blend));
	X.To(W.T.X, K, Dt); Y.To(W.T.Y, K, Dt); Z.To(W.T.Z, K, Dt);
	Yaw.To(Yaw.X + Near6(FMath::Atan2(OX, OY) - Yaw.X), K, Dt); Up.To(W.P.Z - W.T.Z, K, Dt); R.To(FMath::Sqrt(OX * OX + OY * OY), K, Dt); Fov.To(W.Fov, FMath::Min(K, 16.), Dt);
	Trauma = FMath::Max(0., Trauma - Dt * 1.7); Punch *= FMath::Exp(-Dt * 6.);
	const double Q = Trauma * Trauma, N = Time;
	const auto Wob = [N](double A, double B, double C) { return (FMath::Sin(N * A + C) + .6 * FMath::Sin(N * B + C * 2.7)) / 1.6; };
	const double Rad = FMath::Max(.05, R.X), Turn = Yaw.X + Q * .010 * Wob(61., 97., 1.);
	FShot Out = W;
	Out.P = FVector(X.X + FMath::Sin(Turn) * Rad, Y.X + FMath::Cos(Turn) * Rad, Z.X + Up.X + Q * .030 * Wob(73., 113., 2.));
	Out.T = FVector(X.X, Y.X, Z.X + Q * .022 * Wob(67., 89., 4.));
	Out.Fov = Fov.X - Punch;
	return Out;
}

// ---------------------------------------------------------------- what every table has in common
FString FJadeTable::Name(int32 Side) const
{
	const AJadeCharacter* Who = Hall->At(Number, Side);
	if (!Who) return TEXT("Computer");
	const AJadeCharacter* Other = Hall->At(Number, 1 - Side);
	const FString N = JadeMoves::Bodies[FMath::Max(Who->Person(), 0)].Name;
	return Other && Other->Person() == Who->Person() && Side ? N + TEXT(" 2") : N;
}

void FJadeTable::Send(const TCHAR* What, TArray<float> N) const
{
	if (Mine < 0) return;
	N.Insert(static_cast<float>(Round), 0); N.Insert(static_cast<float>(Number), 0);
	if (UJadeLink* Link = Hall->GetWorld()->GetSubsystem<UJadeLink>(); Link && Link->Together()) Link->Tell(What, N);
}

void FJadeTable::Fresh(int32 NewFirst, bool bTell)
{
	Round = FMath::RandRange(1, 9999); First = NewFirst;
	if (bTell) Send(TEXT("arc_new"), { static_cast<float>(First) });
	Open();
}

void FJadeTable::Sound(const TCHAR* Which, double Power, double X, double Y) const
{
	if (Power > .01) AJadeFx::Say(Hall, Which, Hall->Spot(A + X, B + Y, 1.), static_cast<float>(FMath::Min(1.2, Power)), 1500.f, FMath::FRandRange(.97f, 1.03f));
}

// ---------------------------------------------------------------- the hall
AJadeArcade::AJadeArcade()
{
	Id = TEXT("arcade");
	Bell = TEXT("Slide");
	Shut = TEXT("Slideshut");
	Mood = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Mood"));
	Mood->SetupAttachment(RootComponent);
	Mood->bUnbound = true; Mood->Priority = 4.f; Mood->BlendWeight = 0.f;
	FPostProcessSettings& P = Mood->Settings;
	P.bOverride_AutoExposureBias = P.bOverride_ColorSaturation = P.bOverride_ColorContrast = P.bOverride_BloomIntensity = true;
	P.AutoExposureBias = -.95f; P.ColorSaturation = FVector4(1.22, 1.22, 1.22, 1.); P.ColorContrast = FVector4(1.06, 1.06, 1.06, 1.); P.BloomIntensity = .45f;
}

AJadeArcade* AJadeArcade::Of(const UObject* World)
{
	const UWorld* W = World ? World->GetWorld() : nullptr;
	if (!W) return nullptr;
	for (TActorIterator<AJadeArcade> It(W); It; ++It) return *It;
	return nullptr;
}

void AJadeArcade::BeginPlay()
{
	Super::BeginPlay();
	for (const TCHAR* Model : { TEXT("arcwash"), TEXT("arcboards"), TEXT("arcwords") }) Put(TEXT("Room"), Model, false);

	// the score boards over the air hockey tables: two pictures the game draws itself, each seen from both ends
	for (int32 I = 0; I < 2; ++I)
	{
		const double B = I ? -8.4 : -5.2, H = Floor + 1.925;
		Board(1024, 240, .93, .218, { MakeTuple(FVector(3. - .083, B, H), FVector(-1., 0., 0.), FVector(0., 0., 1.)), MakeTuple(FVector(3. + .083, B, H), FVector(1., 0., 0.), FVector(0., 0., 1.)) });
	}

	const auto Add = [this](TUniquePtr<FJadeTable> T, double A, double B) { T->Hall = this; T->Number = All2.Num(); T->A = A; T->B = B; All2.Add(MoveTemp(T)); All2.Last()->Prepare(); All2.Last()->Idle(); };
	Add(MakeUnique<FJadePoolTable>(), 3., -13.2); Add(MakeUnique<FJadePoolTable>(), 3., -17.4);
	Add(MakeUnique<FJadePuckTable>(), 3., -5.2); Add(MakeUnique<FJadePuckTable>(), 3., -8.4);

	for (const double Lane : { -10.55, -8.65, -6.75, -4.85 }) Add(MakeUnique<FJadeBowlTable>(), Lane, -10.);
	Add(MakeUnique<FJadeHoopTable>(), 9.05, -17.275);

	// more balls on the two returns; the first two of each belong to the lanes beside it
	for (int32 N = 0; N < 2; ++N)
		for (int32 K = 2; K < 4; ++K)
			if (UStaticMeshComponent* C = Thing(TEXT("arc_bowl")))
			{
				C->SetRelativeLocationAndRotation(FVector(N ? -5.80 : -9.60, -7.56 + K * .222, Floor + .520 + .108 * .80) * 100., FRotator(K * 70., K * 120., N * 57.));
				if (UTexture* Skin = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Jade/Pictures/A_bowl%d.A_bowl%d"), N + 4, N + 4)))
					if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) M->SetTextureParameterValue(TEXT("Map"), Skin);
			}
}

UStaticMeshComponent* AJadeArcade::Thing(const FString& Model, const FLinearColor* Color)
{
	const TArray<UStaticMeshComponent*> C = Put(TEXT("Room"), Model, false);
	if (C.IsEmpty()) return nullptr;
	if (Color) if (UMaterialInstanceDynamic* M = C[0]->CreateDynamicMaterialInstance(0)) M->SetVectorParameterValue(TEXT("Color"), *Color);
	return C[0];
}

UProceduralMeshComponent* AJadeArcade::Circle(double Radius, double Thick)
{
	UProceduralMeshComponent* S = NewObject<UProceduralMeshComponent>(this);
	S->SetupAttachment(RootComponent); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false); S->bAffectDistanceFieldLighting = false;
	S->RegisterComponent();
	TArray<FVector> V, Out; TArray<int32> F; TArray<FVector2D> UV;
	constexpr int32 N = 36;
	for (int32 I = 0; I <= N; ++I) for (const double R : { Radius - Thick, Radius }) { const double W = 2. * PI * I / N; V.Add(FVector(FMath::Cos(W) * R, FMath::Sin(W) * R, 0.) * 100.); Out.Add(FVector::ZAxisVector); UV.Add(FVector2D(.5, .5)); }
	for (int32 I = 0; I < N; ++I) { const int32 K = I * 2; F.Append({ K, K + 2, K + 1, K + 1, K + 2, K + 3, K, K + 1, K + 2, K + 1, K + 3, K + 2 }); }
	S->CreateMeshSection_LinearColor(0, V, F, Out, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Line.M_Line"))) S->SetMaterial(0, UMaterialInstanceDynamic::Create(Look, this));
	Sheets.Add(S);
	return S;
}

UProceduralMeshComponent* AJadeArcade::Pipe(double Radius, double Long)
{
	UProceduralMeshComponent* S = NewObject<UProceduralMeshComponent>(this);
	S->SetupAttachment(RootComponent); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->bAffectDistanceFieldLighting = false;
	S->RegisterComponent();
	TArray<FVector> V, Out; TArray<int32> F; TArray<FVector2D> UV;
	constexpr int32 N = 14;
	for (int32 I = 0; I <= N; ++I) for (const double E : { -.5, .5 }) { const double W = 2. * PI * I / N; const FVector D(FMath::Cos(W), 0., FMath::Sin(W)); V.Add((D * Radius + FVector(0., E * Long, 0.)) * 100.); Out.Add(D); UV.Add(FVector2D(I / static_cast<double>(N), (E + .5) * Long)); }
	for (int32 I = 0; I < N; ++I) { const int32 K = I * 2; F.Append({ K, K + 2, K + 1, K + 1, K + 2, K + 3 }); }
	S->CreateMeshSection_LinearColor(0, V, F, Out, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Toy.M_Toy"))) if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Look, this)) { M->SetVectorParameterValue(TEXT("Color"), FLinearColor(.89f, .87f, .95f)); S->SetMaterial(0, M); }
	Sheets.Add(S);
	return S;
}

UProceduralMeshComponent* AJadeArcade::Bare(const FLinearColor& Color)
{
	UProceduralMeshComponent* S = NewObject<UProceduralMeshComponent>(this);
	S->SetupAttachment(RootComponent); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->bAffectDistanceFieldLighting = false;
	S->RegisterComponent();
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Toy.M_Toy"))) if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Look, this)) { M->SetVectorParameterValue(TEXT("Color"), Color); S->SetMaterial(0, M); }
	Sheets.Add(S);
	return S;
}

void AJadeArcade::Confetti(const FVector& Where, int32 Many, double Wide)
{
	AJadeFx* Fx = AJadeFx::Of(GetWorld());
	if (!Fx) return;
	static const FLinearColor Papers[] = { FLinearColor(1.f, .03f, .27f), FLinearColor(.014f, .456f, 1.f), FLinearColor(1.f, .75f, .10f), FLinearColor(.21f, 1.f, .07f), FLinearColor(.45f, .12f, 1.f) };
	for (int32 I = 0; I < Many; ++I)
		Fx->Puff(Spot(Where.X + FMath::FRandRange(-Wide, Wide), Where.Y + FMath::FRandRange(-Wide, Wide), Where.Z + FMath::FRandRange(-.2, .5)), FVector(FMath::FRandRange(-60., 60.), FMath::FRandRange(-60., 60.), FMath::FRandRange(-20., 110.)), Papers[I % UE_ARRAY_COUNT(Papers)], 1.6f, 0.f, FMath::FRandRange(1.4f, 2.6f), .95f, 0.f, -110.f, 1.4f);
}

int32 AJadeArcade::Record(const TCHAR* Key, int32 Value)
{
	int32 Was = 0;
	if (!GConfig) return Was;
	GConfig->GetInt(TEXT("JadeArcade"), Key, Was, GGameUserSettingsIni);
	if (Value > Was) { GConfig->SetInt(TEXT("JadeArcade"), Key, Value, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
	return Was;
}

int32 AJadeArcade::Board(int32 Wide, int32 Tall, double W, double H, const TArray<TTuple<FVector, FVector, FVector>>& Places)
{
	UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(this);
	T->RenderTargetFormat = RTF_RGBA8_SRGB; T->ClearColor = FLinearColor(.004f, .003f, .01f);
	T->InitAutoFormat(Wide, Tall); T->UpdateResourceImmediate(true);
	UProceduralMeshComponent* S = NewObject<UProceduralMeshComponent>(this);
	S->SetupAttachment(RootComponent); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false); S->bAffectDistanceFieldLighting = false;
	S->RegisterComponent();
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Board.M_Board"));
	for (int32 E = 0; E < Places.Num(); ++E)
	{
		// for whoever stands in front of it the picture begins on the left
		const FVector P = Places[E].Get<0>(), N = Places[E].Get<1>(), Up = Places[E].Get<2>() * (H * .5), Left = FVector::CrossProduct(Places[E].Get<2>(), N) * (W * .5);
		TArray<FVector> Out; Out.Init(N, 4);
		S->CreateMeshSection_LinearColor(E, { (P + Left - Up) * 100., (P - Left - Up) * 100., (P - Left + Up) * 100., (P + Left + Up) * 100. }, { 0, 1, 2, 0, 2, 3 }, Out, { { 0., 1. }, { 1., 1. }, { 1., 0. }, { 0., 0. } }, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (UMaterialInstanceDynamic* M = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr) { M->SetTextureParameterValue(TEXT("Map"), T); S->SetMaterial(E, M); }
	}
	Sheets.Add(S);
	return Slates.Add(T);
}

/** The picture is stored with the brightness curve of a screen, and the canvas puts the same curve on it once more, even on what shines through: this takes one of them away. A light layer on dark and a dark one on light look as they do on a screen. */
FLinearColor AJadeArcade::Ink(const FLinearColor& C)
{
	const auto P = [](float X) { return FMath::Pow(FMath::Clamp(X, 0.f, 1.f), 2.2f); };
	const float A = C.A >= 1.f ? 1.f : C.GetLuminance() > .06f ? P(C.A) : 1.f - P(1.f - C.A);
	return FLinearColor(P(C.R), P(C.G), P(C.B), P(A));
}

void AJadeArcade::Word(UCanvas& C, const FString& Text, double X, double Y, double Tall, const FLinearColor& Color, int32 Align)
{
	const UFont* Font = GEngine->GetLargeFont();
	const double K = Tall / FMath::Max(1.f, Font->GetMaxCharHeight());
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Font, Ink(Color));
	Item.Scale = FVector2D(K, K);
	Item.BlendMode = SE_BLEND_Translucent;
	Item.bCentreX = Align == 0; Item.bCentreY = true;
	if (Align > 0) Item.Position.X -= Font->GetStringSize(*Text) * K;
	C.DrawItem(Item);
}

void AJadeArcade::Box(UCanvas& C, double X, double Y, double W, double H, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(X, Y), FVector2D(W, H), Ink(Color));
	Item.BlendMode = SE_BLEND_Translucent;
	C.DrawItem(Item);
}

void AJadeArcade::Draw(int32 Which, TFunctionRef<void(UCanvas&, double, double)> How)
{
	if (!Slates.IsValidIndex(Which)) return;
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Slates[Which], FLinearColor(.004f, .003f, .01f, 1.f));
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Slates[Which], Canvas, Size, Context);
	if (Canvas) How(*Canvas, Size.X, Size.Y);
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void AJadeArcade::Slate(int32 Which, const TArray<TTuple<FString, FVector2D, float, FLinearColor>>& Words)
{
	Draw(Which, [&Words](UCanvas& C, double W, double H)
	{
		for (const auto& Each : Words)
		{
			FCanvasTextItem Item(FVector2D(Each.Get<1>().X * W, Each.Get<1>().Y * H), FText::FromString(Each.Get<0>()), GEngine->GetLargeFont(), Each.Get<3>());
			Item.Scale = FVector2D(Each.Get<2>(), Each.Get<2>());
			Item.bCentreX = Item.bCentreY = true;
			C.DrawItem(Item);
		}
	});
}

void AJadeArcade::Hum(int32 Which, double Level, const FVector& Where, double Pitch)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const double Off = FVector::Dist(In(PC->PlayerCameraManager->GetCameraLocation()), Where);
	if (const float V = static_cast<float>(Level / (1. + Off * Off / 50.)); V > Wants[Which]) { Wants[Which] = V; High[Which] = static_cast<float>(FMath::Clamp(Pitch, .5, 2.)); }
}

void AJadeArcade::Pop(const FString& Text, const FLinearColor& Color, bool bSmall)
{
	Pops.RemoveAll([bSmall](const FPop& P) { return P.bSmall == bSmall; });
	Pops.Add({ Text, Color, 0.f, bSmall });
}

AJadeCharacter* AJadeArcade::At(int32 Table, int32 Side) const
{
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It) if (It->Sits.Where == First + Table * 2 + Side) return *It;
	return nullptr;
}

int32 AJadeArcade::Free(const AJadeCharacter& Who, int32& Side) const
{
	if (Who.Sits.Where || Who.Riding() || Who.InSky() || Who.Lying() || !Holds(Who.GetActorLocation())) return -1;
	const FVector Q = In(Who.GetActorLocation());
	int32 Best = -1;
	double Least = 1e9;
	for (int32 I = 0; I < All2.Num(); ++I)
	{
		const FJadeTable& T = *All2[I];
		const FVector2D Is(Q.X - T.A, Q.Y - T.B);
		const double Off = T.Off(Is);
		if (Off > (T.Kind() < 2 ? 1.05 : .35) || Off >= Least) continue;
		const bool bA = At(I, 0) != nullptr, bB = At(I, 1) != nullptr;
		if (bA && bB) continue;
		Least = Off; Best = I;
		// alone: the side one stands at; to somebody else: the one that is left
		Side = bA ? 1 : bB ? 0 : T.Nearer(Is);
	}
	return Best;
}

const TCHAR* AJadeArcade::Offers(const AJadeCharacter& Who) const
{
	int32 Side = 0;
	const int32 I = Free(Who, Side);
	return I < 0 ? TEXT("") : All2[I]->Asks(At(I, 1 - Side) != nullptr);
}

bool AJadeArcade::Use(AJadeCharacter& Who)
{
	int32 Side = 0;
	const int32 I = Free(Who, Side);
	if (I < 0) return false;
	const FJadeTable& T = *All2[I];
	const FVector Q = In(Who.GetActorLocation());
	// they begin where they are, as long as that is not in the table
	const FVector2D P = T.Enter(Side, FVector2D(Q.X - T.A, Q.Y - T.B));
	const double Yaw = T.Kind() < 2 ? Facing(-P.X, -P.Y) : Who.GetActorRotation().Yaw;
	Lens.Stop();
	Pops.Reset();
	Who.TakeSeat(static_cast<uint8>(First + I * 2 + Side), Spot(T.A + P.X, T.B + P.Y, Floor), Yaw, TEXT("idle"));
	return true;
}

void AJadeArcade::Leave(AJadeCharacter& Who)
{
	const FJadeTable* T = TableOf(Who.Sits.Where);
	if (!T) return;
	const FVector Q = In(Who.GetActorLocation());
	const FVector2D P = T->Out((Who.Sits.Where - First) & 1, FVector2D(Q.X - T->A, Q.Y - T->B));
	Who.StandUp(Spot(T->A + P.X, T->B + P.Y, Floor), T->Kind() < 2 ? Facing(-P.X, -P.Y) : T->Kind() == 2 ? Facing(0., -1.) : Facing(1., 0.));
	Who.Sits.bUnseen = Who.Sits.bHeadless = false;
	Lens.Stop();
	Pops.Reset();
}

void AJadeArcade::Again(FJadeTable& T)
{
	if (T.bTwo && T.Mine == 1) { T.Send(TEXT("arc_ask"), {}); return; }
	T.Fresh(T.bTwo ? 1 - T.First : T.Mine, true);
	Pops.Reset();
}

void AJadeArcade::Stand(AJadeCharacter& Who, float Dt)
{
	FJadeTable* T = TableOf(Who.Sits.Where);
	if (!T) return;
	FJadeSit& S = Who.Sits;
	const int32 Side = (S.Where - First) & 1;
	const FVector Q = In(Who.GetActorLocation());
	FVector2D Is(Q.X - T->A, Q.Y - T->B), Goal, Look;
	T->Stand(Side, Is, Goal, Look);
	const double Left = FVector2D::Distance(Is, Goal);
	double Speed = 0.;
	FVector2D Held;
	const bool bHeld = T->Held(Side, Held);
	if (bHeld) Who.SetActorLocationAndRotation(Spot(T->A + Held.X, T->B + Held.Y, Floor) + FVector(0., 0., 86.), FRotator(0., Facing(Look.X, Look.Y), 0.), false, nullptr, ETeleportType::TeleportPhysics);
	else if (Who.bGuest) Speed = Dt > 0.f ? FMath::Min(3., FVector::Dist2D(Q, S.WasAt) / Dt) : 0.;
	else
	{
		const FVector2D To = T->Way(Side, Is, Goal), D = To - Is;
		const double L = D.Size();
		Speed = FMath::Min(T->Pace(), Left * 5.);
		if (L > 1e-4) Is += D / L * FMath::Min(L, Speed * Dt);
		if (T->Turns() && Left > .5 && L > .01) Look = D;
		const double Yaw = Who.GetActorRotation().Yaw, Want = Facing(Look.X, Look.Y);
		Who.SetActorLocationAndRotation(Spot(T->A + Is.X, T->B + Is.Y, Floor) + FVector(0., 0., 86.), FRotator(0., Yaw + FRotator::NormalizeAxis(Want - Yaw) * (1. - FMath::Exp(-Dt * 8.)), 0.), false, nullptr, ETeleportType::TeleportPhysics);
		if (const APlayerController* PC = Cast<APlayerController>(Who.GetController())) if (const float Was = S.Step; FMath::FloorToInt(Was * 2.f) != FMath::FloorToInt((Was + static_cast<float>(Speed) * Dt / 1.35f) * 2.f) && S.Go > .3f && PC)
			AJadeFx::Say(this, *FString::Printf(TEXT("Step%d"), FMath::RandRange(0, 3)), Who.Feet(), .30f, 1200.f);
	}
	S.WasAt = In(Who.GetActorLocation());
	S.Go = static_cast<float>(Ease6(S.Go, FMath::Clamp(Speed / 1.1, 0., 1.), 12., Dt));
	S.Step = FMath::Fmod(S.Step + static_cast<float>(Speed) * Dt / 1.35f, 64.f);
	S.Lean = bHeld ? 1.f : static_cast<float>(Ease6(S.Lean, T->Leans(Side, Left), 7., Dt));
	if (bHeld) S.Go = 0.f;
}

void AJadeArcade::Pose(const AJadeCharacter& Who, FJadePose& P) const
{
	const FJadeTable* T = TableOf(Who.Sits.Where);
	if (!T) return;
	const FJadeSit& S = Who.Sits;
	const auto Add = [&](const TCHAR* Name, float Weight, float At) { if (const UAnimSequence* Clip = Who.Clip(Name); Clip && Weight > .002f) P.Whole.Add({ Clip, Weight, FMath::Fmod(At, 1.f) * Clip->GetPlayLength() }); };
	const float Clock = static_cast<float>(FMath::Fmod(GetWorld()->GetTimeSeconds(), 4000.));
	const UAnimSequence* Rest = Who.Clip(TEXT("idle"));
	Add(TEXT("idle"), (1.f - S.Lean) * (1.f - S.Go), Clock / FMath::Max(.5f, Rest ? Rest->GetPlayLength() : 4.f));
	Add(TEXT("walk"), (1.f - S.Lean) * S.Go, S.Step);
	T->Pose(Who, (S.Where - First) & 1, P);
}

void AJadeArcade::Shoot(AJadeCharacter& Who, float Dt, FMinimalViewInfo& Out)
{
	FJadeTable* T = TableOf(Who.Sits.Where);
	if (!T) return;
	const FJadeLens::FShot W = T->View(Dt);
	// a picture is as high as the browser's angle says, whatever its width
	const auto Flat = [](double V) { return FMath::RadiansToDegrees(2. * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(V * .5)) * 16. / 9.)); };
	if (!Lens.bOn && !Who.Sits.FromAt.IsZero())
	{
		const FVector P = In(Who.Sits.FromAt), Q = In(Who.Sits.FromAt + Who.Sits.FromTurn.Vector() * 100.);
		const double V = FMath::RadiansToDegrees(2. * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Who.Sits.FromFov * .5)) * 9. / 16.));
		Lens.Start(P, (Q - P).GetSafeNormal(), V, FMath::Clamp(FVector::Dist(W.P, W.T), 1., 3.5));
	}
	const FJadeLens::FShot E = Lens.Follow(W, Dt);
	const FVector P = Spot(E.P.X, E.P.Y, E.P.Z), To = Spot(E.T.X, E.T.Y, E.T.Z);
	Out.Location = P;
	Out.Rotation = (To - P).Rotation();
	Out.FOV = static_cast<float>(Flat(FMath::Clamp(E.Fov, 12., 80.)));
	if (Lens.Age > .45) { Who.Sits.bUnseen = !E.bBody; Who.Sits.bHeadless = !E.bHead; }        // one's own body only comes and goes once the camera has left it
}

void AJadeArcade::Hear(int32 From, const FString& What, const TArray<float>& N)
{
	if (N.Num() < 2 || !All2.IsValidIndex(FMath::RoundToInt32(N[0]))) return;
	for (const float V : N) if (!FMath::IsFinite(V)) return;
	FJadeTable& T = *All2[FMath::RoundToInt32(N[0])];
	const int32 R = FMath::RoundToInt32(N[1]);
	if (What == TEXT("arc_new") || (What == TEXT("arc_now") && R != T.Round))
	{
		if (N.Num() < 3) return;
		T.Round = R; T.First = N[2] > .5f ? 1 : 0; T.bUsed = true;
		T.Open();
	}
	if (R != T.Round) return;
	if (What == TEXT("arc_ask")) { if (T.bTwo && T.Mine == 0 && T.bOver) Again(T); return; }
	T.Hear(What, N);
}

void AJadeArcade::Tick(float Dt)
{
	Super::Tick(Dt);
	const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
	const bool bInside = Eyes && Eyes->PlayerCameraManager && Holds(Eyes->PlayerCameraManager->GetCameraLocation());
	Mood->BlendWeight = FMath::FInterpConstantTo(Mood->BlendWeight, bInside ? 1.f : 0.f, Dt, 2.5f);
	if (All2.IsEmpty() || Eye > 90.) return;
	const bool bTells = (TellIn -= Dt) <= 0.f;
	if (bTells) TellIn = 2.5f;
	for (const TUniquePtr<FJadeTable>& Each : All2)
	{
		FJadeTable& T = *Each;
		const AJadeCharacter* P0 = At(T.Number, 0);
		const AJadeCharacter* P1 = At(T.Number, 1);
		if (!P0 && !P1) { if (T.bUsed) { T.bUsed = false; T.Mine = -1; T.bTwo = false; T.Idle(); } continue; }
		const int32 Mine = P0 && !P0->bGuest ? 0 : P1 && !P1->bGuest ? 1 : -1;
		const bool bTwo = P0 && P1;
		if (Mine != T.Mine || bTwo != T.bTwo || !T.bUsed)
		{
			const bool bWasUsed = T.bUsed, bWasTwo = T.bTwo;
			T.Mine = Mine; T.bTwo = bTwo; T.bUsed = true;
			if (Mine >= 0 && (!bTwo || Mine == 0)) { T.Fresh(bTwo ? 0 : Mine, true); if (bTwo) Pop(TEXT("New game for two!"), FLinearColor(1.f, .85f, .45f), true); else if (bWasTwo) Pop(TEXT("You play on against the computer"), FLinearColor(1.f, .85f, .45f), true); }
			else if (!bWasUsed || Mine >= 0) { T.Round = 0; T.First = 0; T.Open(); }          // the other one says how it goes on
		}
		T.Time += Dt;
		T.Step(FMath::Min(Dt, .1f));
		if (bTells && Mine >= 0 && (!bTwo || Mine == 0)) T.Tell();
	}

	for (FPop& P : Pops) P.Age += Dt;
	Pops.RemoveAll([](const FPop& P) { return P.Age > (P.bSmall ? 1.9f : 2.4f); });

	static const TCHAR* const Names[Loops] = { TEXT("Engine_ice_air"), TEXT("Engine_ice_slide"), TEXT("Engine_balls"), TEXT("Engine_bowl_roll"), TEXT("Engine_bowl_gutter"), TEXT("Engine_bowl_under"), TEXT("Engine_bowl_machine") };
	for (int32 I = 0; I < Loops; ++I)
	{
		Loud[I] += (Wants[I] - Loud[I]) * (1.f - FMath::Exp(-Dt * (Wants[I] > Loud[I] ? 16.f : 9.f)));
		Wants[I] = 0.f;
		if (Hums.Num() <= I) Hums.SetNum(I + 1);
		if (!Hums[I] && Loud[I] > .004f)
			if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Names[I], Names[I]))) Hums[I] = UGameplayStatics::SpawnSound2D(this, S, .01f, 1.f, 0.f, nullptr, false, false);
		if (Hums[I]) { if (Loud[I] < .002f) { Hums[I]->Stop(); Hums[I]->DestroyComponent(); Hums[I] = nullptr; } else { Hums[I]->SetVolumeMultiplier(Loud[I]); Hums[I]->SetPitchMultiplier(High[I]); } }
	}
	// the hall is never quite silent: now and then something from another corner
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (Me && Holds(Me->GetActorLocation()) && (Far -= Dt) <= 0.f)
	{
		Far = FMath::FRandRange(2.2f, 7.f);
		static const struct { const TCHAR* Name; float Power; double A, B; } Few[] = { { TEXT("Poolclick"), .30f, 3., -17.4 }, { TEXT("Puckwall"), .25f, 3., -8.4 }, { TEXT("Arc_coin"), .16f, 11.4, -7.4 }, { TEXT("Arc_down"), .14f, 7.5, -8.0 }, { TEXT("Arc_blip"), .16f, 11.4, -11. }, { TEXT("Bowl_far_0"), .5f, -4.85, -28. }, { TEXT("Bowl_far_1"), .5f, -10.55, -28. } };
		const auto& F = Few[FMath::RandRange(0, UE_ARRAY_COUNT(Few) - 1)];
		if (FVector::Dist2D(In(Me->GetActorLocation()), FVector(F.A, F.B, 0.)) > 2.5) AJadeFx::Say(this, F.Name, Spot(F.A, F.B, 1.2), F.Power, 1600.f);
	}
}

FString AJadeArcade::Note() const
{
	FString Out = TEXT("arcade:");
	for (const TUniquePtr<FJadeTable>& T : All2)
	{
		if (!T->bUsed) { Out += TEXT(" -"); continue; }
		Out += FString::Printf(TEXT(" [%s, mine %d, two %d, round %d, over %d"), T->Title(), T->Mine, T->bTwo ? 1 : 0, T->Round, T->bOver ? 1 : 0);
		Out += T->Words();
		Out += TEXT(", ") + T->Note + TEXT("]");
	}
	return Out;
}
