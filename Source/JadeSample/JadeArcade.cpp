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
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Board.M_Board"));
	for (int32 I = 0; I < 2; ++I)
	{
		UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(this);
		T->RenderTargetFormat = RTF_RGBA8_SRGB; T->ClearColor = FLinearColor(.004f, .003f, .01f);
		T->InitAutoFormat(1024, 240); T->UpdateResourceImmediate(true);
		Slates.Add(T);
		UProceduralMeshComponent* S = NewObject<UProceduralMeshComponent>(this);
		S->SetupAttachment(RootComponent); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false); S->bAffectDistanceFieldLighting = false;
		S->RegisterComponent();
		const double A = 3., B = I ? -8.4 : -5.2, H = Floor + 1.925, HA = .465, HH = .109;
		for (int32 E = 0; E < 2; ++E)
		{
			const double G = E ? 1. : -1., X = A + G * .083;
			// seen from the end it hangs towards, the picture begins on the left
			const TArray<FVector> V = { FVector(X, B + G * HA, H - HH) * 100., FVector(X, B - G * HA, H - HH) * 100., FVector(X, B - G * HA, H + HH) * 100., FVector(X, B + G * HA, H + HH) * 100. };
			TArray<FVector> Out; Out.Init(FVector(G, 0., 0.), 4);
			S->CreateMeshSection_LinearColor(E, V, { 0, 1, 2, 0, 2, 3 }, Out, { { 0., 1. }, { 1., 1. }, { 1., 0. }, { 0., 0. } }, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
			if (UMaterialInstanceDynamic* M = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr) { M->SetTextureParameterValue(TEXT("Map"), T); S->SetMaterial(E, M); }
		}
		Sheets.Add(S);
	}

	const auto Add = [this](TUniquePtr<FJadeTable> T, double A, double B) { T->Hall = this; T->Number = All2.Num(); T->A = A; T->B = B; All2.Add(MoveTemp(T)); All2.Last()->Prepare(); All2.Last()->Idle(); };
	Add(MakeUnique<FJadePoolTable>(), 3., -13.2); Add(MakeUnique<FJadePoolTable>(), 3., -17.4);
	Add(MakeUnique<FJadePuckTable>(), 3., -5.2); Add(MakeUnique<FJadePuckTable>(), 3., -8.4);

	// what waits for its own games: the pins, the balls on the two returns, the balls of the hoops
	static constexpr double Lanes[] = { -10.55, -8.65, -6.75, -4.85 };
	for (const double Lane : Lanes)
		for (int32 Row = 0; Row < 4; ++Row)
			for (int32 K = 0; K <= Row; ++K)
				if (UStaticMeshComponent* C = Thing(TEXT("arc_pin"))) C->SetRelativeLocation(FVector(Lane - (Row * .5 - K) * .3048, -10. - 18.288 - Row * .26396, Floor + .147) * 100.);
	for (int32 N = 0; N < 2; ++N)
		for (int32 K = 0; K < 4; ++K)
			if (UStaticMeshComponent* C = Thing(TEXT("arc_bowl")))
			{
				C->SetRelativeLocationAndRotation(FVector(N ? -5.80 : -9.60, -7.56 + K * .222, Floor + .520 + .108 * .80) * 100., FRotator(K * 70., K * 120., N * 57.));
				if (UTexture* Skin = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Jade/Pictures/A_bowl%d.A_bowl%d"), (N * 2 + K) % 4, (N * 2 + K) % 4)))
					if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) M->SetTextureParameterValue(TEXT("Map"), Skin);
			}
	for (const double B : { -16.6, -17.95 })
		for (int32 K = 0; K < 3; ++K)
			if (UStaticMeshComponent* C = Thing(TEXT("arc_hoop"))) C->SetRelativeLocation(FVector(9.05 + .50, B + (K - 1) * .21, Floor + .90 + .12 + .03) * 100.);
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

void AJadeArcade::Slate(int32 Which, const TArray<TTuple<FString, FVector2D, float, FLinearColor>>& Words)
{
	if (!Slates.IsValidIndex(Which)) return;
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Slates[Which], FLinearColor(.004f, .003f, .01f, 1.f));
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Slates[Which], Canvas, Size, Context);
	if (Canvas)
		for (const auto& W : Words)
		{
			FCanvasTextItem Item(FVector2D(W.Get<1>().X * Size.X, W.Get<1>().Y * Size.Y), FText::FromString(W.Get<0>()), GEngine->GetLargeFont(), W.Get<3>());
			Item.Scale = FVector2D(W.Get<2>(), W.Get<2>());
			Item.bCentreX = Item.bCentreY = true;
			Canvas->DrawItem(Item);
		}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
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
		const double Off = FMath::Sqrt(FMath::Square(FMath::Max(0., FMath::Abs(Q.X - T.A) - 1.1)) + FMath::Square(FMath::Max(0., FMath::Abs(Q.Y - T.B) - .6)));
		if (Off > 1.05 || Off >= Least) continue;
		const bool bA = At(I, 0) != nullptr, bB = At(I, 1) != nullptr;
		if (bA && bB) continue;
		Least = Off; Best = I;
		// alone: the side one stands at; to somebody else: the one that is left
		Side = bA ? 1 : bB ? 0 : I >= 2 && Q.X > T.A ? 1 : 0;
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
	FVector2D P = T.Place(Side);
	const FVector Q = In(Who.GetActorLocation());
	// they begin where they are, as long as that is not in the table
	if (I < 2) { P = FVector2D(Q.X - T.A, Q.Y - T.B); if (FMath::Abs(P.X) < 1.50 && FMath::Abs(P.Y) < .95) P.Y = P.Y < 0. ? -.98 : .98; }
	Lens.Stop();
	Pops.Reset();
	Who.TakeSeat(static_cast<uint8>(First + I * 2 + Side), Spot(T.A + P.X, T.B + P.Y, Floor), Facing(-P.X, -P.Y), TEXT("idle"));
	return true;
}

void AJadeArcade::Leave(AJadeCharacter& Who)
{
	const FJadeTable* T = TableOf(Who.Sits.Where);
	if (!T) return;
	const FVector Q = In(Who.GetActorLocation());
	FVector2D P(Q.X - T->A, Q.Y - T->B);
	if (T->Number >= 2) P = FVector2D((P.X < 0. ? -1. : 1.) * (JadePuck::HX + .75), P.Y);
	else if (FMath::Abs(P.X) < 1.60 && FMath::Abs(P.Y) < 1.02) P.Y = P.Y < 0. ? -1.06 : 1.06;
	Who.StandUp(Spot(T->A + P.X, T->B + P.Y, Floor), Facing(-P.X, -P.Y));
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
	if (Who.bGuest) Speed = Dt > 0.f ? FMath::Min(3., FVector::Dist2D(Q, S.WasAt) / Dt) : 0.;
	else
	{
		const FVector2D To = T->Way(Side, Is, Goal), D = To - Is;
		const double L = D.Size();
		Speed = FMath::Min(T->Number < 2 ? 2.6 : 1.7, Left * 5.);
		if (L > 1e-4) Is += D / L * FMath::Min(L, Speed * Dt);
		if (T->Number < 2 && Left > .5 && L > .01) Look = D;
		const double Yaw = Who.GetActorRotation().Yaw, Want = Facing(Look.X, Look.Y);
		Who.SetActorLocationAndRotation(Spot(T->A + Is.X, T->B + Is.Y, Floor) + FVector(0., 0., 86.), FRotator(0., Yaw + FRotator::NormalizeAxis(Want - Yaw) * (1. - FMath::Exp(-Dt * 8.)), 0.), false, nullptr, ETeleportType::TeleportPhysics);
		if (const APlayerController* PC = Cast<APlayerController>(Who.GetController())) if (const float Was = S.Step; FMath::FloorToInt(Was * 2.f) != FMath::FloorToInt((Was + static_cast<float>(Speed) * Dt / 1.35f) * 2.f) && S.Go > .3f && PC)
			AJadeFx::Say(this, *FString::Printf(TEXT("Step%d"), FMath::RandRange(0, 3)), Who.Feet(), .30f, 1200.f);
	}
	S.WasAt = In(Who.GetActorLocation());
	S.Go = static_cast<float>(Ease6(S.Go, FMath::Clamp(Speed / 1.1, 0., 1.), 12., Dt));
	S.Step = FMath::Fmod(S.Step + static_cast<float>(Speed) * Dt / 1.35f, 64.f);
	S.Lean = static_cast<float>(Ease6(S.Lean, T->Number >= 2 ? 1. : static_cast<const FJadePoolTable*>(T)->Shoots(Side) && Left < .12 && static_cast<const FJadePoolTable*>(T)->Wait <= 0. ? 1. : 0., 7., Dt));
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
	if (Lens.Age > .45) Who.Sits.bUnseen = !E.bBody;        // one's own body only comes and goes once the camera has left it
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

	static const TCHAR* const Loops[] = { TEXT("Engine_ice_air"), TEXT("Engine_ice_slide"), TEXT("Engine_balls") };
	for (int32 I = 0; I < 3; ++I)
	{
		Loud[I] += (Wants[I] - Loud[I]) * (1.f - FMath::Exp(-Dt * (Wants[I] > Loud[I] ? 16.f : 9.f)));
		Wants[I] = 0.f;
		if (Hums.Num() <= I) Hums.SetNum(I + 1);
		if (!Hums[I] && Loud[I] > .004f)
			if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Loops[I], Loops[I]))) Hums[I] = UGameplayStatics::SpawnSound2D(this, S, .01f, 1.f, 0.f, nullptr, false, false);
		if (Hums[I]) { if (Loud[I] < .002f) { Hums[I]->Stop(); Hums[I]->DestroyComponent(); Hums[I] = nullptr; } else { Hums[I]->SetVolumeMultiplier(Loud[I]); Hums[I]->SetPitchMultiplier(High[I]); } }
	}
	// the hall is never quite silent: now and then something from another corner
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (Me && Holds(Me->GetActorLocation()) && (Far -= Dt) <= 0.f)
	{
		Far = FMath::FRandRange(2.2f, 7.f);
		static const struct { const TCHAR* Name; float Power; double A, B; } Few[] = { { TEXT("Poolclick"), .30f, 3., -17.4 }, { TEXT("Puckwall"), .25f, 3., -8.4 }, { TEXT("Arc_coin"), .16f, 11.4, -7.4 }, { TEXT("Arc_down"), .14f, 7.5, -8.0 }, { TEXT("Arc_blip"), .16f, 11.4, -11. } };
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
		if (T->Number < 2) { const FJadePoolTable& P = static_cast<const FJadePoolTable&>(*T); int32 Gone = 0; for (int32 I = 1; I < 16; ++I) Gone += P.T.All.B[I].bIn ? 1 : 0; Out += FString::Printf(TEXT(", turn %d, rolling %d, down %d, white %.3f %.3f, winner %d"), P.S.Turn, P.bRoll ? 1 : 0, Gone, P.T.All.B[0].X, P.T.All.B[0].Y, P.S.Winner); }
		else { const FJadePuckTable& P = static_cast<const FJadePuckTable&>(*T); Out += FString::Printf(TEXT(", %d:%d, puck %.2f %.2f, owner %d"), P.R.Score[0], P.R.Score[1], P.R.P.X, P.R.P.Y, P.R.Owner); }
		Out += TEXT(", ") + T->Note + TEXT("]");
	}
	return Out;
}
