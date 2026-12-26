// Mud: what feet, bodies and wheels press into it, the puddles and what flies up. The shape is the browser game's own (drive/mud.js), metre by metre.
#include "JadeMud.h"
#include "JadeFx.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/Texture2DResource.h"

namespace JadeMire
{
	constexpr int32 Most = 4, RingsMost = 8, LumpsMost = 480;
	constexpr double Far = 170.;

	float Smooth(double A, double B, double X) { const double T = FMath::Clamp((X - A) / (B - A), 0., 1.); return static_cast<float>(T * T * (3. - 2. * T)); }
	double Hash(int32 X, int32 Z)
	{
		uint32 K = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Z) * 668265263u;
		K = (K ^ (K >> 13)) * 1274126177u;
		return static_cast<double>(K ^ (K >> 16)) / 4294967296.;
	}
	double Mix(double A, double B, double T) { return A + (B - A) * T; }
	double Fbm(double X, double Z, int32 N)
	{
		double S = 0., A = .5;
		for (int32 I = 0; I < N; ++I) { S += A * AJadeMud::Noise(X, Z); X = X * 2.03 + 17.1; Z = Z * 2.03 - 9.7; A *= .5; }
		return S;
	}
	/** Only where there is plenty of mud can anything sink in. */
	float Give(float M) { return Smooth(.46, .88, M); }
	/** Old tracks through a hole: start, end and bend, in parts of its size. */
	constexpr double Old[3][5] = { { -.25, -1.1, .15, 1.1, .35 }, { .55, -1., -.45, 1.05, -.3 }, { -1., .25, 1., -.35, .25 } };
}
using namespace JadeMire;

float AJadeMud::Noise(double X, double Z)
{
	const double A = FMath::FloorToDouble(X), B = FMath::FloorToDouble(Z);
	const int32 I = static_cast<int32>(A), J = static_cast<int32>(B);
	double U = X - A, V = Z - B;
	U = U * U * (3. - 2. * U); V = V * V * (3. - 2. * V);
	return static_cast<float>(Mix(Mix(Hash(I, J), Hash(I + 1, J), U), Mix(Hash(I, J + 1), Hash(I + 1, J + 1), U), V));
}

// ── one hole ────────────────────────────────────────────────────────────────

void FJadePit::Set(double InX, double InZ, double InRx, double InRz, double InTurn, double InLevel)
{
	X = InX; Z = InZ; Rx = InRx; Rz = InRz; Turn = InTurn; Level = InLevel;
	const double C = FMath::Abs(FMath::Cos(Turn)), S = FMath::Abs(FMath::Sin(Turn)), HX = (Rx * C + Rz * S) * 1.08, HZ = (Rx * S + Rz * C) * 1.08;
	X0 = X - HX; Z0 = Z - HZ;
	W = FMath::CeilToInt(2. * HX / Fine) + 1; H = FMath::CeilToInt(2. * HZ / Fine) + 1;
}

float FJadePit::Amount(double AtX, double AtZ) const
{
	const double A = AtX - X, B = AtZ - Z, C = FMath::Cos(Turn), S = FMath::Sin(Turn);
	const double D = FMath::Sqrt(FMath::Square((A * C - B * S) / Rx) + FMath::Square((A * S + B * C) / Rz));
	if (D > 1.2) return 0.f;
	return 1.f - Smooth(.84, 1.02, D + .24 * (AJadeMud::Noise(AtX / 3.7 + 11., AtZ / 3.7) - .5) + .10 * (AJadeMud::Noise(AtX / 1.1, AtZ / 1.1 + 5.) - .5));
}

void FJadePit::Make()
{
	if (bMade) return;
	constexpr int32 C5 = 5;
	const int32 N = W * H, CW = FMath::CeilToInt(static_cast<float>(W) / C5) + 2, CH = FMath::CeilToInt(static_cast<float>(H) / C5) + 2;
	TArray<float> Broad, Rim;
	Broad.SetNumZeroed(CW * CH); Rim.SetNumZeroed(CW * CH);
	High.SetNumUninitialized(N); Rest.SetNumUninitialized(N); Much.SetNumUninitialized(N); Fresh.SetNumZeroed(N);
	const double C = FMath::Cos(Turn), S = FMath::Sin(Turn);
	FVector2D Lines[3][41];
	for (int32 L = 0; L < 3; ++L) for (int32 I = 0; I < 41; ++I)
	{
		const double (&O)[5] = Old[L];
		const double T = I / 40., Q = O[4] * FMath::Sin(T * PI), P = (O[0] + (O[2] - O[0]) * T + Q * (O[3] - O[1]) * .5) * Rx, R = (O[1] + (O[3] - O[1]) * T - Q * (O[2] - O[0]) * .5) * Rz;
		Lines[L][I] = FVector2D(X + P * C + R * S, Z - P * S + R * C);
	}
	// the broad shape on a coarse net, the fine grain on every point
	for (int32 J = 0, K = 0; J < CH; ++J) for (int32 I = 0; I < CW; ++I, ++K)
	{
		const double PX = X0 + I * C5 * Fine, PZ = Z0 + J * C5 * Fine;
		Rim[K] = Amount(PX, PZ);
		if (Rim[K] <= 0.f) continue;
		double Y = -.055 + .24 * (Fbm(PX / 4.6 + 3., PZ / 4.6 + 8., 2) - .39) + .085 * (AJadeMud::Noise(PX / 1.25 + 9., PZ / 1.25) - .5);
		for (int32 L = 0; L < 3; ++L)
		{
			double Best1 = 1e9;
			for (int32 M = 0; M < 40; ++M)
			{
				const FVector2D A = Lines[L][M], D = Lines[L][M + 1] - A, To = FVector2D(PX, PZ) - A;
				Best1 = FMath::Min(Best1, (To - D * FMath::Clamp(FVector2D::DotProduct(To, D) / D.SizeSquared(), 0., 1.)).Size());
			}
			const double E = Best1 - .74, Worn = .45 + .75 * AJadeMud::Noise(PX / 2.6 + L * 7., PZ / 2.6);
			Y += (-.125 * FMath::Exp(-FMath::Pow(E / .17, 4.)) + .055 * FMath::Exp(-FMath::Square((FMath::Abs(E) - .27) / .10))) * Worn;
		}
		Broad[K] = static_cast<float>(Y);
	}
	for (int32 J = 0, K = 0; J < H; ++J) for (int32 I = 0; I < W; ++I, ++K)
	{
		const int32 A = I / C5, B = J / C5, Q = B * CW + A;
		const float F = static_cast<float>(I % C5) / C5, G = static_cast<float>(J % C5) / C5;
		const auto Net = [&](const TArray<float>& O) { return FMath::Lerp(FMath::Lerp(O[Q], O[Q + 1], F), FMath::Lerp(O[Q + CW], O[Q + CW + 1], F), G); };
		const float M = Much[K] = Net(Rim);
		if (M <= 0.f) { High[K] = Rest[K] = -.02f; continue; }
		const double PX = X0 + I * Fine, PZ = Z0 + J * Fine;
		const float Lump = AJadeMud::Noise(PX * 3.4 + 20., PZ * 3.4), Y = Net(Broad) + .030f * (Lump - .5f) + .014f * (AJadeMud::Noise(PX * 8.3, PZ * 8.3 + 4.) - .5f);
		High[K] = Rest[K] = FMath::Lerp(.016f * Smooth(0., .3, M) + .012f * Lump * Smooth(.1, .4, M) - .012f, Y, Give(M));
	}
	Lo = H; Hi = -1; Used0 = H; Used1 = -1; At = 0; bMade = true;
}

float FJadePit::Read(const TArray<float>& Of, double AtX, double AtZ) const
{
	const double U = (AtX - X0) / Fine, V = (AtZ - Z0) / Fine;
	const int32 I = FMath::Clamp(FMath::FloorToInt(U), 0, W - 2), J = FMath::Clamp(FMath::FloorToInt(V), 0, H - 2), K = J * W + I;
	const float A = static_cast<float>(U - I), B = static_cast<float>(V - J);
	return FMath::Lerp(FMath::Lerp(Of[K], Of[K + 1], A), FMath::Lerp(Of[K + W], Of[K + W + 1], A), B);
}

bool FJadePit::Press(double AtX, double AtZ, double Dx, double Dz, float Long, float Wide, float Depth, float Rise, bool bRound, float Soft)
{
	if (!bMade) return false;
	const double R = FMath::Sqrt(Long * Long + Wide * Wide) * 1.75 + Fine;
	const int32 I0 = FMath::Max(1, FMath::FloorToInt((AtX - R - X0) / Fine)), I1 = FMath::Min(W - 2, FMath::CeilToInt((AtX + R - X0) / Fine));
	const int32 J0 = FMath::Max(1, FMath::FloorToInt((AtZ - R - Z0) / Fine)), J1 = FMath::Min(H - 2, FMath::CeilToInt((AtZ + R - Z0) / Fine));
	if (I0 > I1 || J0 > J1) return false;
	const double L = FMath::Sqrt(Dx * Dx + Dz * Dz);
	if (L > 1e-6) { Dx /= L; Dz /= L; } else { Dx = 1.; Dz = 0.; }
	bool bAny = false;
	for (int32 J = J0; J <= J1; ++J) for (int32 I = I0; I <= I1; ++I)
	{
		const int32 K = J * W + I;
		const float M = Much[K];
		if (M < .3f) continue;
		const double A = X0 + I * Fine - AtX, B = Z0 + J * Fine - AtZ;
		const float U = static_cast<float>(FMath::Abs(A * Dx + B * Dz)), V = static_cast<float>(FMath::Abs(A * Dz - B * Dx));
		const float Q = bRound ? FMath::Sqrt(FMath::Square(U / Long) + FMath::Square(V / Wide)) : FMath::Max(V / Wide, U / Long), Y = High[K], G = Give(M);
		if (Q < 1.f)
		{
			const float T = FMath::Max(Deepest, Rest[K] - Depth) * G + Rest[K] * (1.f - G), E = 1.f - Smooth(.72, 1., Q), To = FMath::Lerp(Y, T, E * Soft);
			if (To < Y - 1e-4f) { High[K] = To; bAny = true; }
			if (E > .2f && Fresh[K] < 1.f) { Fresh[K] = 1.f; bAny = true; }
		}
		else if (Rise > 0.f && (bRound ? Q : V / Wide) < 1.75f && (bRound || U < Long))
		{
			const float E = FMath::Sin((FMath::Clamp(Q, 1.f, 1.75f) - 1.f) / .75f * PI), Clod = .35f + .95f * AJadeMud::Noise((I + .3 * J) * .11, (J - .3 * I) * .11) + .35f * AJadeMud::Noise(I * .33, J * .33);
			const float To = Rest[K] + Depth * Rise * E * Clod * G;
			if (To > Y + 1e-4f && Y > Rest[K] - Depth * .55f) { High[K] = FMath::Lerp(Y, To, .5f * Soft); Fresh[K] = FMath::Max(Fresh[K], .8f * E); bAny = true; }
		}
	}
	if (bAny) { Lo = FMath::Min(Lo, J0); Hi = FMath::Max(Hi, J1); Used0 = FMath::Min(Used0, J0); Used1 = FMath::Max(Used1, J1); }
	return bAny;
}

/** Wet mud slowly flows level again. A few rows at a time. */
void FJadePit::Flow(float Dt)
{
	if (!bMade || Used1 < Used0) return;
	const int32 N = Used1 - Used0 + 1, Many = FMath::Clamp(FMath::CeilToInt(N * Dt / 5.f), 1, N);
	const float K = 1.f - FMath::Exp(-Dt * N / Many / Keep), F = 1.f - FMath::Exp(-Dt * N / Many / 45.f);
	for (int32 R = 0; R < Many; ++R)
	{
		At = At < Used0 || At >= Used1 ? Used0 : At + 1;
		for (int32 I = At * W, End = I + W; I < End; ++I) { High[I] += (Rest[I] - High[I]) * K; Fresh[I] -= Fresh[I] * F; }
		Lo = FMath::Min(Lo, At); Hi = FMath::Max(Hi, At);
	}
}

// ── all of them ─────────────────────────────────────────────────────────────

AJadeMud::AJadeMud()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(RootComponent);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCastShadow(false);
	Drops->bAffectDistanceFieldLighting = false;
}

AJadeMud* AJadeMud::Of(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (World) for (TActorIterator<AJadeMud> It(World); It; ++It) return *It;
	return nullptr;
}

void AJadeMud::BeginPlay()
{
	Super::BeginPlay();
	Done = MakeShared<TQueue<TPair<int32, TSharedPtr<FJadePit>>, EQueueMode::Mpsc>>();
	TArray<FString> Rows;
	FFileHelper::LoadFileToStringArray(Rows, *(FPaths::ProjectContentDir() / TEXT("Jade/World/mud.txt")));
	for (int32 I = 1; I < Rows.Num(); ++I)
	{
		TArray<FString> V;
		Rows[I].ParseIntoArrayWS(V);
		if (V.Num() >= 6) Pits.AddDefaulted_GetRef().Set(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2]), FCString::Atod(*V[3]), FCString::Atod(*V[4]), FCString::Atod(*V[5]));
	}
	Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/MI_mud.MI_mud"));
	Drops->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Land/Mud_lump.Mud_lump")));
	Drops->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Lump.M_Lump")));
	// what one stands on in there, never seen
	for (int32 I = 0; I < Pits.Num(); ++I)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Land/Mudfloor_%d.Mudfloor_%d"), I, I));
		if (!Shape) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Shape);
		C->SetVisibility(false);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetupAttachment(RootComponent);
		C->SetRelativeLocation(FVector(Pits[I].X * 100., Pits[I].Z * 100., 0.));
		C->RegisterComponent();
		Held.Add(C);
	}
	TArray<FTransform> List;
	if (UMaterialInstanceDynamic* Look = Drops->CreateDynamicMaterialInstance(0)) Look->SetVectorParameterValue(TEXT("Color"), FLinearColor(.115f, .074f, .045f));
	List.Init(FTransform(FQuat::Identity, FVector(0., 0., -1e6), FVector(.0001)), LumpsMost);
	Drops->AddInstances(List, false, true);
}

FJadePit* AJadeMud::Find(double X, double Z) { for (FJadePit& P : Pits) if (P.Inside(X, Z)) return &P; return nullptr; }
const FJadePit* AJadeMud::Find(double X, double Z) const { for (const FJadePit& P : Pits) if (P.Inside(X, Z)) return &P; return nullptr; }

bool AJadeMud::Ask(const FVector& At, FJadeMire& Out) const
{
	const double X = At.X * .01, Z = At.Y * .01;
	const FJadePit* P = Find(X, Z);
	if (!P || FMath::Abs(At.Z * .01 - P->Level) > 4.) return false;
	Out.Much = P->bMade ? P->Read(P->Much, X, Z) : P->Amount(X, Z);
	if (Out.Much < .02f) return false;
	const float Y = P->bMade ? P->Read(P->High, X, Z) : -.05f, R = P->bMade ? P->Read(P->Rest, X, Z) : -.05f;
	Out.Water = Out.Much > .6f ? FMath::Max(0.f, FJadePit::Pool - Y) * 100.f : 0.f;
	Out.Bed = (P->Level + Y) * 100.;
	Out.Top = (P->Level + (Out.Water > 0.f ? FJadePit::Pool : Y)) * 100.; Out.Rest = (P->Level + R) * 100.;
	return true;
}

bool AJadeMud::Press(const FVector& At, const FVector& Along, float Long, float Wide, float Depth, float Rise, bool bRound, float Soft)
{
	FJadePit* P = Find(At.X * .01, At.Y * .01);
	return P && P->Press(At.X * .01, At.Y * .01, Along.X, Along.Y, Long * .01f, Wide * .01f, Depth * .01f, Rise, bRound, Soft);
}

void AJadeMud::Ring(const FVector& At, float Power)
{
	if (Rings.Num() >= RingsMost) Rings.RemoveAt(0);
	FRing& R = Rings.AddDefaulted_GetRef();
	R.At = FVector2D(At) * .01; R.Power = Power;
}

void AJadeMud::Fling(const FVector& From, const FVector& Speed, int32 Many, float Spread, float Size)
{
	const double Pace = Speed.Size();
	for (int32 I = 0; I < Many; ++I)
	{
		FLump* L = nullptr;
		if (Flying.Num() < LumpsMost) L = &Flying.AddDefaulted_GetRef(); else L = &Flying[FMath::RandHelper(LumpsMost)];
		L->At = From + FMath::VRand() * FMath::FRandRange(0., 6.);
		L->V = Speed * FMath::FRandRange(.45, 1.25) + FMath::VRand() * (Pace * .35 + 40.) * Spread;
		L->V.Z = FMath::Abs(L->V.Z);
		L->Size = Size * FMath::Lerp(.35f, 1.7f, FMath::Square(FMath::FRand()));
		L->T = 0.f;
	}
}

void AJadeMud::Throw(const FVector& From, const FVector& Speed, float Size)
{
	FLump& L = Flying.Num() < LumpsMost ? Flying.AddDefaulted_GetRef() : Flying[FMath::RandHelper(LumpsMost)];
	L.At = From; L.V = Speed; L.Size = Size; L.T = 0.f;
}

void AJadeMud::Tick(float Dt)
{
	Super::Tick(Dt);
	TPair<int32, TSharedPtr<FJadePit>> One;
	while (Done->Dequeue(One)) { Pits[One.Key] = MoveTemp(*One.Value); Making.Remove(One.Key); }
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager && (Due -= Dt) <= 0.f) { Due = .25f; Near(PC->PlayerCameraManager->GetCameraLocation() * .01); }
	for (FRing& R : Rings) R.T += Dt;
	while (!Rings.IsEmpty() && Rings[0].T > 3.f) Rings.RemoveAt(0);
	for (FJadePit& P : Pits) P.Flow(Dt);
	for (const FShown& S : Shown)
	{
		if (S.Pit < 0) continue;
		FJadePit& P = Pits[S.Pit];
		if (P.Hi >= P.Lo) { Send(S, P.Lo, FMath::Min(P.Hi, P.H - 1)); P.Lo = P.H; P.Hi = -1; }
		for (int32 I = 0; I < RingsMost; ++I) S.Look->SetVectorParameterValue(*FString::Printf(TEXT("Ring%d"), I), Rings.IsValidIndex(I) ? FLinearColor(static_cast<float>(Rings[I].At.X - P.X0), static_cast<float>(Rings[I].At.Y - P.Z0), Rings[I].T, Rings[I].Power) : FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
	Lumps(Dt);
}

/** Only the holes near you are there in full. The others are worked out on the way to them, beside the game. */
void AJadeMud::Near(const FVector& Eye)
{
	TArray<TPair<double, int32>> List;
	for (int32 I = 0; I < Pits.Num(); ++I)
	{
		const double D = FVector(Pits[I].X - Eye.X, Pits[I].Z - Eye.Y, FMath::Max(0., Eye.Z - Pits[I].Level) * .7).Size() - FMath::Max(Pits[I].Rx, Pits[I].Rz);
		if (D < Far) List.Emplace(D, I);
	}
	List.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	if (List.Num() > Most) List.SetNum(Most);
	for (FShown& S : Shown) if (S.Pit >= 0 && !List.ContainsByPredicate([&S](const TPair<double, int32>& L) { return L.Value == S.Pit; })) Hide(S);
	for (const TPair<double, int32>& L : List)
	{
		const int32 I = L.Value;
		if (Shown.ContainsByPredicate([I](const FShown& S) { return S.Pit == I; })) continue;
		if (Pits[I].bMade) { Show(I); break; }
		if (Making.Contains(I)) continue;
		Making.Add(I);
		TSharedPtr<FJadePit> Mine = MakeShared<FJadePit>();
		const FJadePit& P = Pits[I];
		Mine->Set(P.X, P.Z, P.Rx, P.Rz, P.Turn, P.Level);
		Async(EAsyncExecution::ThreadPool, [Mine, I, Out = Done]() { Mine->Make(); Out->Enqueue(TPair<int32, TSharedPtr<FJadePit>>(I, Mine)); });
	}
}

void AJadeMud::Hide(FShown& S)
{
	if (S.Mesh) S.Mesh->SetVisibility(false);
	S.Pit = -1;
}

void AJadeMud::Show(int32 Which)
{
	FShown* S = Shown.FindByPredicate([](const FShown& Q) { return Q.Pit < 0; });
	if (!S) S = &Shown.AddDefaulted_GetRef();
	FJadePit& P = Pits[Which];
	S->Pit = Which;
	if (!S->Mesh)
	{
		S->Mesh = NewObject<UStaticMeshComponent>(this);
		S->Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Land/Mud_net.Mud_net")));
		S->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		S->Mesh->SetCastShadow(false);
		S->Mesh->bAffectDistanceFieldLighting = false;
		S->Mesh->SetupAttachment(RootComponent);
		S->Mesh->RegisterComponent();
		S->Look = UMaterialInstanceDynamic::Create(Surface, this);
		S->Mesh->SetMaterial(0, S->Look);
		Held.Add(S->Mesh); Held.Add(S->Look);
	}
	if (!S->Map || S->Map->GetSizeX() != P.W || S->Map->GetSizeY() != P.H)
	{
		if (S->Map) Held.Remove(S->Map);
		S->Map = UTexture2D::CreateTransient(P.W, P.H, PF_FloatRGBA);
		S->Map->SRGB = false;
		S->Map->Filter = TF_Bilinear;
		S->Map->AddressX = S->Map->AddressY = TA_Clamp;
		S->Map->NeverStream = true;
		S->Map->UpdateResource();
		Held.Add(S->Map);
	}
	const double WX = P.W * FJadePit::Fine, WZ = P.H * FJadePit::Fine;
	S->Look->SetTextureParameterValue(TEXT("Heights"), S->Map);
	S->Look->SetVectorParameterValue(TEXT("Box"), FLinearColor(static_cast<float>(P.X0), static_cast<float>(P.Z0), static_cast<float>(WX), static_cast<float>(WZ)));
	S->Mesh->SetWorldTransform(FTransform(FQuat::Identity, FVector((P.X0 + .5 * WX) * 100., (P.Z0 + .5 * WZ) * 100., P.Level * 100.), FVector(WX, WZ, 1.)));
	Send(*S, 0, P.H - 1);
	P.Lo = P.H; P.Hi = -1;
	S->Mesh->SetVisibility(true);
}

void AJadeMud::Send(const FShown& S, int32 J0, int32 J1) const
{
	const FJadePit& P = Pits[S.Pit];
	const int32 Many = J1 - J0 + 1;
	if (Many <= 0) return;
	FFloat16Color* Data = new FFloat16Color[P.W * Many];
	for (int32 K = J0 * P.W, End = (J1 + 1) * P.W, O = 0; K < End; ++K, ++O) { Data[O].R = P.High[K]; Data[O].G = P.Much[K]; Data[O].B = P.Fresh[K]; Data[O].A = 1.f; }
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, J0, 0, 0, P.W, Many);
	S.Map->UpdateTextureRegions(0, 1, Region, P.W * sizeof(FFloat16Color), sizeof(FFloat16Color), reinterpret_cast<uint8*>(Data), [](uint8* Bytes, const FUpdateTextureRegion2D* Regions) { delete[] reinterpret_cast<FFloat16Color*>(Bytes); delete Regions; });
}

/** What flies: it falls, and where it comes down in the mud it leaves a dent or a ring. */
void AJadeMud::Lumps(float Dt)
{
	if (Flying.IsEmpty() && Drops->GetNumRenderInstances() == 0) return;
	static const FTransform Gone(FQuat::Identity, FVector(0., 0., -1e6), FVector(.0001));
	TArray<FTransform> List;
	List.Reserve(LumpsMost);
	for (int32 I = Flying.Num() - 1; I >= 0; --I)
	{
		FLump& L = Flying[I];
		L.T += Dt;
		L.V *= FMath::Exp(-Dt * .35f);
		L.V.Z -= 981. * Dt;
		const FVector To = L.At + L.V * Dt;
		bool bOver = L.T > 3.f;
		if (L.V.Z < 0.)
		{
			FJadeMire M;
			if (Ask(To, M))
			{
				if (To.Z <= M.Top) { bOver = true; if (M.Water > .3f) { if (L.Size > 1.4f) Ring(To, FMath::Min(1.f, L.Size * .22f)); } else if (L.Size > 1.6f) Press(To, FVector::XAxisVector, L.Size * 2.4f, L.Size * 2.4f, 1.8f, .3f, true); }
			}
			else if (L.T > .12f)
			{
				FHitResult Hit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeLump), false);
				if (GetWorld()->LineTraceSingleByChannel(Hit, L.At, To, ECC_WorldStatic, Query)) bOver = true;
			}
		}
		L.At = To;
		if (bOver) { Flying.RemoveAtSwap(I); continue; }
		const FVector Way1 = L.V.GetSafeNormal();
		const double Long = FMath::Clamp(L.V.Size() / 500., 1., 2.2);
		List.Add(FTransform(FRotationMatrix::MakeFromX(Way1).ToQuat(), L.At, FVector(Long, 1., 1.) * (L.Size * .01)));
	}
	while (List.Num() < LumpsMost) List.Add(Gone);
	Drops->BatchUpdateInstancesTransforms(0, List, true, true, true);
}
