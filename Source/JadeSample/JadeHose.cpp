#include "JadeHose.h"
#include "JadeBattle.h"
#include "JadeBorder.h"
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeLast.h"
#include "JadeLink.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr double Pull9 = 981.;                                        // gravity, cm/s²
	constexpr double Longest = 2700.;                                     // so far one gets with it
	constexpr int32 Sides = 7, Rings = (FJadeRope::N - 1) * 2 + 1;        // the hose as it is drawn
	constexpr int32 JetRings = 34, JetSides = 12, SpotsMost = 40;
	constexpr double SpotApart = 42.;
	const FVector Reel(-3300., 2745., 0.);                                // where the reel stands, looking at the car park
	const FVector Tail(0., -2.8, -13.2);                                  // where the hose goes into the grip, in the gun's own frame

	/** Which way water has to leave so that it arrives. */
	FVector Aimed(const FVector& From, const FVector& To, double Speed)
	{
		const FVector D = To - From;
		const double Flat = D.Size2D();
		double L = D.Size(), H = D.Z;
		for (int32 I = 0; I < 4; ++I) { H = D.Z + .5 * Pull9 * FMath::Square(L / Speed); L = FMath::Max(1., FMath::Sqrt(Flat * Flat + H * H)); }
		return FVector(D.X / L, D.Y / L, H / L);
	}
	/** Where it is after this many centimetres of its way. */
	FVector Along(const FVector& From, const FVector& Way, double Speed, double S) { const double T = S / Speed; return From + Way * S - FVector(0., 0., .5 * Pull9 * T * T); }
	/** Not further than this angle away from an axis. */
	FVector Within(const FVector& Way, const FVector& Axis, double Most)
	{
		const double A = FMath::Acos(FMath::Clamp(FVector::DotProduct(Way, Axis), -1., 1.));
		return A <= Most ? Way : FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Axis, Way), Most / A).RotateVector(Axis);
	}
	float Rnd(float K = 1.f) { return FMath::FRandRange(-K, K); }
}

// ---------------------------------------------------------------- the chain
void FJadeRope::Lay(const FVector& A, const FVector& B, double InLong)
{
	const double D = FVector::Dist(A, B), Sag = FMath::Sqrt(FMath::Max(0., InLong * InLong - D * D)) * .5;
	for (int32 I = 0; I < N; ++I) { const double T = static_cast<double>(I) / (N - 1); P[I] = FMath::Lerp(A, B, T) - FVector(0., 0., Sag * FMath::Sin(PI * T)); Q[I] = P[I]; Low[I] = 0.; }
	Long = InLong; Left = Rest = 0.f; Wound = 0.; Pulled = Tight = 1.;
}

void FJadeRope::Step(float Dt, const FVector& A, const FVector* B, TFunctionRef<bool(FVector&)> Push)
{
	constexpr float H = 1.f / 90.f;
	for (Left = FMath::Min(.05f, Left + Dt); Left >= H; Left -= H) { Once(H, A, B, Push); Even(!B); }
}

void FJadeRope::Pull(int32 I, int32 J, double D, double K, bool bOnly)
{
	const FVector V = P[J] - P[I];
	const double L = V.Size();
	if (L < 1e-4 || (bOnly && L >= D)) return;
	const FVector S = V * ((L - D) / L * .5 * K);
	P[I] += S; P[J] -= S;
}

void FJadeRope::Once(double H, const FVector& A, const FVector* B, TFunctionRef<bool(FVector&)> Push)
{
	const double Seg = Long / (N - 1);
	for (int32 I = 0; I < N; ++I)
	{
		const bool bOn = P[I].Z < Low[I] + R + .4;
		const double Keep = bOn ? .55 : .985;
		const FVector Now = P[I];
		P[I] += (Now - Q[I]) * FVector(Keep, Keep, bOn ? .3 : .985);
		P[I].Z -= Pull9 * H * H;
		Q[I] = Now;
	}
	const auto Pin = [this](int32 I, const FVector& To) { P[I] = Q[I] = To; };
	for (int32 K = 0; K < 16; ++K)
	{
		if (K % 2) for (int32 I = 0; I < N - 1; ++I) Pull(I, I + 1, Seg, 1.); else for (int32 I = N - 2; I >= 0; --I) Pull(I, I + 1, Seg, 1.);
		if (K < 6)
		{
			for (int32 I = 0; I < N - 2; ++I) Pull(I, I + 2, Seg * 1.94, .30, true);
			if (Seg < 12.) for (int32 I = 0; I < N - 5; ++I) Pull(I, I + 5, Seg * 4.2, .25, true);
		}
		Pin(0, A);
		if (B) Pin(N - 1, *B);
	}
	double Most = 0., All = 0.;
	for (int32 I = 1; I < N - (B ? 1 : 0); ++I)
	{
		Push(P[I]);
		P[I].Z = FMath::Max(P[I].Z, Low[I] + R);
		const FVector D = (P[I] - Q[I]).GetAbs();
		Most = FMath::Max(Most, D.X + D.Y + D.Z);
	}
	for (int32 I = 0; I < N - 1; ++I) All += FVector::Dist(P[I], P[I + 1]);
	Rest = Most < .06 ? Rest + static_cast<float>(H) : 0.f;
	Tight = All / Long;
}

/** The points at equal distances again: a hose that comes off the reel slides along where it lies. Loose: what is too long is taken off at the end that nobody holds. */
void FJadeRope::Even(bool bLoose)
{
	double S[N], Least = 1e9, Most = 0.;
	S[0] = 0.;
	for (int32 I = 1; I < N; ++I) { const double D = FVector::Dist(P[I], P[I - 1]); S[I] = S[I - 1] + D; Least = FMath::Min(Least, D); Most = FMath::Max(Most, D); }
	const double All = S[N - 1];
	const bool bCut = bLoose && All > Long;
	const double Till = bCut ? Long : All, From = bLoose ? 0. : FMath::Min(Wound, All * .1);
	Wound = 0.;
	if (!bCut && From <= 0. && Most < Least * 1.06 + .01) return;
	FVector P0[N], Q0[N];
	for (int32 I = 0; I < N; ++I) { P0[I] = P[I]; Q0[I] = Q[I]; }
	int32 J = 0;
	for (int32 I = 1; I < N - (bCut ? 0 : 1); ++I)
	{
		const double T = From + (Till - From) * I / (N - 1);
		while (J < N - 2 && S[J + 1] < T) ++J;
		const double K = FMath::Clamp((T - S[J]) / FMath::Max(1e-6, S[J + 1] - S[J]), 0., 1.);
		P[I] = FMath::Lerp(P0[J], P0[J + 1], K);
		Q[I] = P[I] - (P0[J] - Q0[J]) * (1. - K) - (P0[J + 1] - Q0[J + 1]) * K;
	}
}

double FJadeRope::Feed(float Dt, double Apart)
{
	const double To = FMath::Max(150., Apart * 1.05 + 45.), Was = Long;
	if (To > Long) Long = To;
	else if (Pulled > 1.012) Long += FMath::Min(12., Long * (Pulled - 1.));
	else if (Long > To * 1.16 + 70.) { Long -= Dt * 160.; Wound += Dt * 160.; }
	Pulled += (Tight - Pulled) * FMath::Min(1.f, Dt * 3.f);
	return Long - Was;
}

// ---------------------------------------------------------------- the wash place
AJadeHose::AJadeHose()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;                       // after the arms, so that it never lags behind the gun
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Net = [this](const TCHAR* Name, bool bShade)
	{
		UProceduralMeshComponent* C = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bShade);
		C->bAffectDistanceFieldLighting = false;
		return C;
	};
	Line = Net(TEXT("Line"), true);
	Jet = Net(TEXT("Jet"), false);
	Loose = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Loose"));
	Loose->SetupAttachment(RootComponent);
	Loose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Loose->SetVisibility(false);
}

AJadeHose* AJadeHose::Of(const UObject* World)
{
	const UWorld* W = World ? World->GetWorld() : nullptr;
	if (!W) return nullptr;
	for (TActorIterator<AJadeHose> It(W); It; ++It) return *It;
	return nullptr;
}

void AJadeHose::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (const UStaticMesh* M = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr; M && M->GetName().StartsWith(TEXT("Spray_gun"))) { Hung = *It; break; }
	Loose->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Hosegun.Hosegun")));
	// the hose
	{
		TArray<FVector> V, Up; TArray<FVector2D> UV; TArray<FLinearColor> Color; TArray<FProcMeshTangent> Tangents; TArray<int32> Index;
		V.Init(FVector::ZeroVector, Rings * Sides); Up.Init(FVector::UpVector, Rings * Sides); UV.Init(FVector2D::ZeroVector, Rings * Sides);
		for (int32 I = 0; I < Rings - 1; ++I) for (int32 K = 0; K < Sides; ++K) { const int32 A = I * Sides + K, B = I * Sides + (K + 1) % Sides; Index.Append({ A, A + Sides, B, B, A + Sides, B + Sides }); }
		Line->CreateMeshSection_LinearColor(0, V, Index, Up, UV, Color, Tangents, false);
		Line->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Rubber.M_Rubber")));
	}
	// the water
	{
		const int32 Many = JetRings * (JetSides + 1);
		TArray<FVector> V, Up; TArray<FVector2D> UV; TArray<FLinearColor> Color; TArray<FProcMeshTangent> Tangents; TArray<int32> Index;
		V.Init(FVector::ZeroVector, Many); Up.Init(FVector::UpVector, Many); UV.Init(FVector2D::ZeroVector, Many); Color.Init(FLinearColor::White, Many);
		for (int32 I = 0; I < JetRings - 1; ++I) for (int32 K = 0; K < JetSides; ++K) { const int32 A = I * (JetSides + 1) + K; Index.Append({ A, A + JetSides + 1, A + 1, A + 1, A + JetSides + 1, A + JetSides + 2 }); }
		Jet->CreateMeshSection_LinearColor(0, V, Index, Up, UV, Color, Tangents, false);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Jet.M_Jet"))) { Water = UMaterialInstanceDynamic::Create(M, this); Jet->SetMaterial(0, Water); }
		Jet->SetVisibility(false);
	}
	// wet places on the ground
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Wet.M_Wet")))
		for (int32 I = 0; I < SpotsMost; ++I)
		{
			UDecalComponent* D = NewObject<UDecalComponent>(this);
			D->SetupAttachment(RootComponent);
			D->DecalSize = FVector(24., 62., 62.);
			UMaterialInstanceDynamic* L = UMaterialInstanceDynamic::Create(M, this);
			L->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(I) * 3.7f);
			D->SetDecalMaterial(L);
			D->SetVisibility(false);
			D->RegisterComponent();
			Marks.Add(D); Looks.Add(L);
			FSpot S; S.Mark = D; S.Look = L; Spots.Add(S);
		}
	for (const TCHAR* Name : { TEXT("Engine_hose_jet"), TEXT("Engine_hose_metal"), TEXT("Engine_hose_wash") })
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetupAttachment(RootComponent);
		A->bAutoActivate = false; A->bAutoDestroy = false; A->bAllowSpatialization = false;
		A->SetSound(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name)));
		A->RegisterComponent();
		Loops.Add(A);
	}
	FHitResult Hit;
	Post = Reel;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Reel + FVector(0., 90., 80.), Reel + FVector(0., 90., -200.), ECC_WorldStatic)) Post.Z = Hit.ImpactPoint.Z;
	Home();
}

FVector AJadeHose::Outlet() const { return Post + FVector(10., -18.5, 93.); }

/** The gun hangs in its cup. */
void AJadeHose::Home()
{
	Winding = -1.f;
	Loose->SetVisibility(false);
	if (Hung.IsValid()) Hung->SetActorHiddenInGame(false);
	End = Post + FVector(-42.6 + 2., 11.2, 101.1 - 13.);
	Rope.Lay(Outlet(), End, 150.);
	for (double& L : Rope.Low) L = Post.Z;
	bStill = false; Idle = 0.f;
}

const TCHAR* AJadeHose::Offers(const AJadeCharacter& Who) const
{
	if (Who.Holds() == EJadeGun::Hose || Who.Riding() || Who.Lying() || Who.InSky() || Who.Play.Racket || AJadeLast::Of(GetWorld()) || AJadeBattle::Of(GetWorld())) return TEXT("");
	return FVector::Dist2D(Who.GetActorLocation(), Post) < 190. && FMath::Abs(Who.Feet().Z - Post.Z) < 120. ? TEXT("Take the water hose") : TEXT("");
}

bool AJadeHose::Use(AJadeCharacter& Who)
{
	if (Who.Holds() == EJadeGun::Hose) { Who.Choose(EJadeGun::None); return true; }
	if (!*Offers(Who)) return false;
	if (Owner1.IsValid() && Owner1.Get() != &Who) { Who.Tell(TEXT("Somebody else has the hose"), 2.5f); return true; }
	bHinted = true;
	AJadeFx::Say(this, TEXT("Mag_out"), Post + FVector(0., 0., 100.), .6f, 1500.f);
	Who.Choose(EJadeGun::Hose);
	if (!bTaught) { bTaught = true; Who.Tell(TEXT("Left mouse button: water.   Right one: a wide spray.   E hangs it up."), 6.f); }
	return true;
}

FString AJadeHose::Readout() const { return Stay > 0.f ? FString::Printf(TEXT("%d%% clean"), FMath::Clamp(FMath::FloorToInt((1.f - Left) * 100.f), 0, 100)) : FString(); }

FString AJadeHose::Note() const
{
	return FString::Printf(TEXT("hose %s, %.0f cm long, tight %.3f, end %s, gun hung %d, water %.2f, left %.2f, wet places %d, near %d"), Owner1.IsValid() ? *Owner1->GetName() : TEXT("at home"), Rope.Long, Rope.Tight, *Rope.P[FJadeRope::N - 1].ToCompactString(),
		Hung.IsValid() ? (Hung->IsHidden() ? 0 : 1) : -1, On, Left, Spots.FilterByPredicate([](const FSpot& S) { return S.Much > .03f; }).Num(), Near.Num());
}

// ---------------------------------------------------------------- every picture
void AJadeHose::Tick(float Dt)
{
	Super::Tick(Dt);
	Told -= Dt; Cold -= Dt; Stay -= Dt;
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	AJadeCharacter* Me = Link ? Link->Own() : nullptr;
	// who has it: whoever took it first, and of two at the same moment the one with the lower seat
	const auto Has = [](const AJadeCharacter* C) { return C && C->Holds() == EJadeGun::Hose && !C->Riding() && !C->Lying(); };
	AJadeCharacter* Held = nullptr;
	int32 Best1 = MAX_int32;
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It)
		if (Has(*It)) { const int32 Seat = Link ? Link->SeatOf(*It) : 0; if (Seat < Best1) { Best1 = Seat; Held = *It; } }
	if (Held != Owner1.Get() || (!Held && !Owner1.IsExplicitlyNull()))
	{
		if (!Held)
		{
			if (FVector::Dist2D(End, Outlet()) < 240.) { Home(); AJadeFx::Say(this, TEXT("Mag_in"), Post + FVector(0., 0., 100.), .6f, 1500.f); }
			else { Winding = 0.f; Loose->SetVisibility(true); }
		}
		else { Winding = -1.f; Loose->SetVisibility(false); if (Hung.IsValid()) Hung->SetActorHiddenInGame(true); }
		Owner1 = Held;
	}
	if (Me && Has(Me) && Held != Me) { Me->Choose(EJadeGun::None); Me->Tell(TEXT("Somebody else was quicker"), 2.5f); }
	// nobody gets further away than the hose is long
	if (Me && Held == Me)
	{
		const FVector P = Me->GetActorLocation(), D = (P - Post) * FVector(1., 1., 0.);
		if (D.Size() > Longest * 1.6) Me->Choose(EJadeGun::None);
		else if (D.Size() > Longest)
		{
			const FVector To = Post + D.GetSafeNormal() * Longest;
			Me->SetActorLocation(FVector(To.X, To.Y, P.Z), true);
			if (Told <= 0.f) { Told = 6.f; Me->Tell(TEXT("The hose does not reach any further. Bring the car closer."), 3.f); }
		}
	}
	const FVector Eye = GetWorld()->GetFirstPlayerController() && GetWorld()->GetFirstPlayerController()->PlayerCameraManager ? GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation() : Post;
	Around(Dt);
	if (Held || Winding >= 0.f || FVector::DistSquared(Eye, Post) < FMath::Square(6000.)) Carry(Dt);
	const bool bPours = Held && Held->bSpray;
	On += ((bPours ? 1.f : 0.f) - On) * (1.f - FMath::Exp(-Dt * (bPours ? 16.f : 11.f)));
	if (bPours) Pour(*Held, Dt);
	else
	{
		if (On < .02f) { if (Jet->IsVisible()) Jet->SetVisibility(false); }
		Sound(0.f, 0.f, 0.f, Post);
	}
	if (Water && Jet->IsVisible()) { Flow = FMath::Fmod(Flow + Dt * 15.f, 4096.f); Water->SetScalarParameterValue(TEXT("Flow"), Flow); Water->SetScalarParameterValue(TEXT("Much"), On * 1.35f); }
	Dry(Dt);
	// a word to somebody who stands beside a muddy vehicle
	if (!bHinted && Me && !Held && Me->Near() && Me->Near()->Dirt() > .22f && FVector::Dist2D(Me->GetActorLocation(), Post) < 9000. && !*Offers(*Me)) { bHinted = true; Me->Tell(TEXT("Quite some mud! The hose to wash it off is beside the paint shop."), 5.f); }
}

/** The vehicles that the water can meet: their outsides can be hit from now on. */
void AJadeHose::Around(float Dt)
{
	if ((Look2 -= Dt) > 0.f) return;
	Look2 = .5f;
	TArray<TWeakObjectPtr<AJadeCar>> Now;
	if (Owner1.IsValid()) for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (FVector::DistSquared2D(It->GetActorLocation(), Owner1->GetActorLocation()) < FMath::Square(1800.)) Now.Add(*It);
	for (const TWeakObjectPtr<AJadeCar>& C : Near) if (C.IsValid() && !Now.Contains(C)) C->Bare(false);
	for (const TWeakObjectPtr<AJadeCar>& C : Now) if (!Near.Contains(C)) C->Bare(true);
	Near = MoveTemp(Now);
}

/** The drum gives a click now and then. */
void AJadeHose::Wind(double More)
{
	if ((Turned += FMath::Abs(More)) > 30.) { Turned = 0.; AJadeFx::Say(this, TEXT("Tick"), Post + FVector(0., 0., 95.), .16f, 1500.f); }
}

void AJadeHose::Carry(float Dt)
{
	const FVector A = Outlet();
	AJadeCharacter* Held = Owner1.Get();
	Idle = Held || Winding >= 0.f ? 0.f : Idle + Dt;
	if (!Held && Winding < 0.f && bStill && (Rope.Rest > .5f || Idle > 5.f)) return;
	// how high the ground is under every point of it
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeHose), false, this);
	if (Held) Query.AddIgnoredActor(Held);
	for (int32 I = 0; I < FJadeRope::N; ++I)
	{
		FHitResult Hit;
		const FVector P = Rope.P[I];
		if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0., 0., 45.), P - FVector(0., 0., 400.), ECC_WorldStatic, Query) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z > .5) Rope.Low[I] = Hit.ImpactPoint.Z;
	}
	TArray<AJadeCar*, TInlineAllocator<8>> Cars;
	for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (FVector::DistSquared2D(It->GetActorLocation(), Post) < FMath::Square(3300.)) Cars.Add(*It);
	const auto Push = [&Cars](FVector& P) { bool bHit = false; for (const AJadeCar* C : Cars) bHit |= C->PushOut(P, 2.); return bHit; };
	if (Winding >= 0.f)                                                   // it is wound up, and the gun slides along behind it
	{
		Winding += Dt;
		const double Step1 = Dt * FMath::Min(1500., 400. + Winding * 1400.);
		Rope.Long = FMath::Max(140., Rope.Long - Step1);
		Wind(Step1);
		Rope.Step(Dt, A, nullptr, Push);
		const FVector E = Rope.P[FJadeRope::N - 1], W = E - Rope.P[FJadeRope::N - 8];
		const FQuat Turn = FRotator(0.f, static_cast<float>(W.Rotation().Yaw) - 90.f, 0.f).Quaternion() * FQuat(FVector::YAxisVector, 1.35);
		FVector At = E - Turn.RotateVector(Tail);
		At.Z = FMath::Max(At.Z, Rope.Low[FJadeRope::N - 1] + 4.);
		Loose->SetWorldLocationAndRotation(At, Turn);
		End = E;
		Draw();
		if (Rope.Long <= 141. || Winding > 6.f) { Home(); Draw(); AJadeFx::Say(this, TEXT("Mag_in"), A, .7f, 1500.f); }
		return;
	}
	if (Held)
	{
		const FVector To = Held->GunPlace().TransformPosition(Tail);
		if (FVector::DistSquared(To, End) > FMath::Square(600.)) Rope.Lay(A, To, FMath::Max(150., FVector::Dist(A, To) * 1.1));   // put somewhere else
		End = To;
		Wind(Rope.Feed(Dt, FVector::Dist(A, End)));
	}
	Rope.Step(Dt, A, &End, Push);
	Draw();
	bStill = !Held;
}

/** The hose as a round tube through its points. */
void AJadeHose::Draw()
{
	TArray<FVector> V, Up;
	V.SetNumUninitialized(Rings * Sides); Up.SetNumUninitialized(Rings * Sides);
	const auto Get = [this](int32 I) -> const FVector& { return Rope.P[FMath::Clamp(I, 0, FJadeRope::N - 1)]; };
	FVector A(1., 0., 0.);
	for (int32 J = 0; J < Rings; ++J)
	{
		const int32 I = J >> 1;
		const bool bHalf = (J & 1) != 0;
		const FVector At = bHalf ? (9. * (Get(I) + Get(I + 1)) - Get(I - 1) - Get(I + 2)) / 16. : Get(I);
		FVector T = (bHalf ? Get(I + 1) - Get(I) : Get(I + 1) - Get(I - 1)).GetSafeNormal();
		if (T.IsZero()) T = FVector::UpVector;
		A -= T * FVector::DotProduct(A, T);
		if (A.SizeSquared() < 1e-4) A = FVector::CrossProduct(T, FMath::Abs(T.Z) < .9 ? FVector::UpVector : FVector::ForwardVector);
		A.Normalize();
		const FVector B = FVector::CrossProduct(T, A);
		for (int32 K = 0; K < Sides; ++K) { const double W = UE_DOUBLE_TWO_PI * K / Sides; const FVector N1 = A * FMath::Cos(W) + B * FMath::Sin(W); V[J * Sides + K] = At + N1 * FJadeRope::R; Up[J * Sides + K] = N1; }
	}
	Line->UpdateMeshSection_LinearColor(0, V, Up, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>());
}

// ---------------------------------------------------------------- the water
/** What it meets first on its way. */
AJadeHose::FHit AJadeHose::Flight(const FVector& From, const FVector& Way, double Speed, double Far, const AJadeCharacter& Who) const
{
	FHit Out;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWater), true, this);
	Query.AddIgnoredActor(&Who);
	for (const TWeakObjectPtr<AJadeCar>& C : Near) if (C.IsValid()) Query.AddIgnoredActor(C.Get());
	constexpr double Step1 = 45.;
	FVector A = From;
	for (double S = 0.; S < Far; S += Step1)
	{
		const FVector B = Along(From, Way, Speed, FMath::Min(Far, S + Step1)), To = (B - A).GetSafeNormal();
		double Least = FVector::Dist(A, B);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, A, B, ECC_Visibility, Query))
		{
			Least = Hit.Distance; Out.bAny = true; Out.At = Hit.ImpactPoint; Out.Out = Hit.ImpactNormal;
			Out.Who = Cast<AJadeCharacter>(Hit.GetActor()); Out.bGround = !Out.Who && Hit.ImpactNormal.Z > .7;
		}
		for (const TWeakObjectPtr<AJadeCar>& C : Near)
			if (C.IsValid() && FVector::DistSquared2D(C->GetActorLocation(), A) < FMath::Square(420.) && C->Met(A, B, Hit) && Hit.Distance < Least)
			{
				Least = Hit.Distance; Out.bAny = true; Out.At = Hit.ImpactPoint; Out.Out = Hit.ImpactNormal; Out.Car = C.Get(); Out.Who = nullptr; Out.bGround = false;
				if (FVector::DotProduct(Out.Out, To) > 0.) Out.Out = -Out.Out;
			}
		if (A.Z >= JadeBorder::Water && B.Z < JadeBorder::Water)
		{
			const double K = (A.Z - JadeBorder::Water) / FMath::Max(.01, A.Z - B.Z) * FVector::Dist(A, B);
			if (K < Least) { Least = K; Out = FHit(); Out.bAny = Out.bWater = true; Out.At = A + To * K; Out.Out = FVector::UpVector; }
		}
		if (Out.bAny) { Out.Far = S + Least; Out.Way = To; return Out; }
		A = B;
	}
	Out.Far = Far;
	return Out;
}

/** The stream: a tube that gets wider, falls a little and tears into drops (M_Jet). */
void AJadeHose::Stream(const FVector& From, const FVector& Way, double Speed, double Far, float Wide, bool bEnds)
{
	const int32 Many = JetRings * (JetSides + 1);
	TArray<FVector> V, Up; TArray<FVector2D> UV; TArray<FLinearColor> Color;
	V.SetNumUninitialized(Many); Up.SetNumUninitialized(Many); UV.SetNumUninitialized(Many); Color.SetNumUninitialized(Many);
	if (bEnds) Far += 5.;
	for (int32 I = 0; I < JetRings; ++I)
	{
		const double K = static_cast<double>(I) / (JetRings - 1), S = Far * FMath::Pow(K, 1.35), R = .62 + S * (.0085 + .135 * Wide) + (bEnds ? 1.8 * FMath::Exp(-(Far - S) * .30) : 0.);
		const FVector At = Along(From, Way, Speed, S), T = (Along(From, Way, Speed, S + 2.) - At).GetSafeNormal();
		FVector A = FVector::CrossProduct(FVector::UpVector, T).GetSafeNormal();
		if (A.IsZero()) A = FVector::ForwardVector;
		const FVector B = FVector::CrossProduct(T, A);
		const float Fade = (bEnds ? 1.f : 1.f - static_cast<float>(K * K * K)) * (1.f - .55f * Wide * static_cast<float>(K));
		for (int32 J = 0; J <= JetSides; ++J)
		{
			const double W = UE_DOUBLE_TWO_PI * J / JetSides;
			const FVector N1 = A * FMath::Cos(W) + B * FMath::Sin(W);
			const int32 O = I * (JetSides + 1) + J;
			V[O] = At + N1 * R; Up[O] = N1; UV[O] = FVector2D(FMath::Abs(2. * J / JetSides - 1.), S * .01); Color[O] = FLinearColor(1.f, 1.f, 1.f, Fade);
		}
	}
	Jet->UpdateMeshSection_LinearColor(0, V, Up, UV, Color, TArray<FProcMeshTangent>());
	if (!Jet->IsVisible()) Jet->SetVisibility(true);
	if (Water) Water->SetScalarParameterValue(TEXT("Wide"), Wide);
}

void AJadeHose::Pour(AJadeCharacter& Who, float Dt)
{
	const float Wide = Who.Wide;
	const double Speed = FMath::Lerp(2500., 1500., Wide), Far = FMath::Lerp(1100., 520., Wide);
	const FTransform Gun = Who.GunPlace();
	const FVector From = Gun.TransformPosition(Who.Spec().Muzzle), Barrel = Gun.TransformVectorNoScale(FVector::YAxisVector);
	const APlayerController* PC = Cast<APlayerController>(Who.GetController());
	if (PC)                                                               // the one who plays here: where the middle of the picture points
	{
		FVector Eye; FRotator Turn;
		PC->GetPlayerViewPoint(Eye, Turn);
		const FVector Way = Turn.Vector(), Begin = Eye + Way * FMath::Max(0., FVector::DotProduct(Who.GetActorLocation() - Eye, Way));
		FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeWaterAim), true, &Who);
		for (const TWeakObjectPtr<AJadeCar>& C : Near) if (C.IsValid()) Query.AddIgnoredActor(C.Get());
		FHitResult Hit;
		double Least = GetWorld()->LineTraceSingleByChannel(Hit, Begin, Begin + Way * 3000., ECC_Visibility, Query) ? Hit.Distance : 3000.;
		for (const TWeakObjectPtr<AJadeCar>& C : Near) if (C.IsValid() && C->Met(Begin, Begin + Way * Least, Hit)) Least = FMath::Min(Least, static_cast<double>(Hit.Distance));
		Who.SprayTo = Begin + Way * Least;
		if (FVector::DotProduct(Who.SprayTo - From, Barrel) < 30.) Who.SprayTo = From + Barrel * 300.;
	}
	const FVector Way = Within(Aimed(From, Who.SprayTo, Speed), Barrel, .30);
	const FHit Hit = Flight(From, Way, Speed, Far, Who);
	Stream(From, Way, Speed, Hit.Far, Wide, Hit.bAny);
	AJadeFx* Fx = AJadeFx::Of(GetWorld());
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : From;
	const float Loud = Who.bGuest ? UJadeLink::Loud(GetWorld(), From, 2600.f) : 1.f;
	Sound(Loud, Hit.Car ? Loud : 0.f, Hit.bAny && !Hit.Car ? Loud : 0.f, From);
	const FLinearColor Clear(.62f, .70f, .76f), Brown(.14f, .095f, .06f);
	const auto Drop = [&](const FVector& At, const FVector& Fast, float Mud, float Size) { if (Fx) Fx->Puff(At, Fast, FMath::Lerp(Clear, Brown, Mud), Size, 0.f, FMath::FRandRange(.28f, .55f), .80f, 0.f, -880.f, .4f); };
	if (!Hit.bAny)
	{
		for (Drops += Dt * 60.f; Drops > 1.f; Drops -= 1.f) Drop(Along(From, Way, Speed, Far * FMath::FRandRange(.8f, 1.f)), Way * Speed * .5 + FMath::VRand() * 60., 0.f, FMath::FRandRange(.8f, 1.8f));
		return;
	}
	const FVector P = Hit.At, N1 = Hit.Out;
	float Off = 0.f;
	if (Hit.Car)
	{
		AJadeCar& Car = *Hit.Car;
		const float Before = Car.Dirt();
		Off = Car.Hosed(P, 46.f + 26.f * Wide, Dt * (1.f - .30f * Wide));
		Muddy += (FMath::Min(1.f, Off * 3.f) - Muddy) * FMath::Min(1.f, Dt * 6.f);
		const FVector Under = P + N1 * FVector(12., 12., 0.);
		Wet(FVector(Under.X + Rnd(22.f), Under.Y + Rnd(22.f), Car.Ground()), Dt * 1.5f, Muddy);
		if (FMath::FRand() < Dt * (30.f + 90.f * Muddy)) Drop(FVector(Under.X + Rnd(25.f), Under.Y + Rnd(25.f), FMath::Lerp(Car.Ground() + 12., P.Z, static_cast<double>(FMath::FRand()))), N1 * 20. - FVector(0., 0., 40.), Muddy, FMath::FRandRange(.8f, 1.8f));
		if (Before > .02f || Washing.Get() == &Car)
		{
			if (Washing.Get() != &Car) { Washing = &Car; }
			Left = Car.Unwashed(); Stay = 2.5f;
			if (Left < .08f && Before > .02f && !Who.bGuest)
			{
				Car.Washed(); Left = 0.f;
				Who.Tell(TEXT("All clean! It shines again."), 3.5f);
				AJadeFx::Say2D(this, TEXT("Bank"), .7f);
				if (UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("clean"), { static_cast<float>(Car.Number()) });
			}
		}
	}
	else if (Hit.Who)
	{
		Hit.Who->Rinsed(P, 26.f + 14.f * Wide, Dt);
		Wet(FVector(P.X + Rnd(25.f), P.Y + Rnd(25.f), Hit.Who->Feet().Z), Dt * .9f, .2f);
		if (!Hit.Who->bGuest && Cold <= 0.f) { Cold = 9.f; Hit.Who->Tell(TEXT("Hey, that is cold! Somebody is hosing you down."), 2.4f); }
	}
	else if (Hit.bGround) Wet(P + FVector(Rnd(12.f + 30.f * Wide), Rnd(12.f + 30.f * Wide), 0.), Dt * 3.2f, 0.f);
	else if (!Hit.bWater) { FHitResult Down; if (GetWorld()->LineTraceSingleByChannel(Down, P + N1 * 12., P + N1 * 12. - FVector(0., 0., 400.), ECC_WorldStatic)) Wet(Down.ImpactPoint + FVector(Rnd(20.f), Rnd(20.f), 0.), Dt, 0.f); }
	// it bursts into drops and a fine mist
	const float Hard = 1.f - .55f * Wide;
	for (Drops = FMath::Min(24.f, Drops + Dt * (Hit.Who ? 110.f : 200.f) * Hard); Drops > 1.f; Drops -= 1.f)
	{
		const FVector Side = FMath::VRand(), Flat = Side - N1 * FVector::DotProduct(Side, N1) * .8;
		Drop(P + N1 * 2., N1 * FMath::FRandRange(50.f, 270.f) + Flat * 190. + FVector(0., 0., 80.), FMath::FRand() < Muddy * 1.3f && Hit.Car ? FMath::FRandRange(.35f, 1.f) : 0.f, .5f + 1.5f * FMath::Square(FMath::FRand()));
	}
	for (Puffs = FMath::Min(12.f, Puffs + Dt * (36.f + 26.f * Wide)); Puffs > 1.f; Puffs -= 1.f)
		if (Fx) Fx->Puff(P + N1 * 6. + FMath::VRand() * 6., N1 * 90. + FMath::VRand() * 55. + FVector(0., 0., 25.), FLinearColor(.74f, .80f, .86f), FMath::FRandRange(6.f, 13.f) * (1.f + .5f * Wide), 46.f, FMath::FRandRange(.45f, .9f), .15f, 0.f, -40.f, 3.2f);
}

// ---------------------------------------------------------------- wet ground
void AJadeHose::Wet(const FVector& At, float Much, float Mud)
{
	if (Spots.IsEmpty()) return;
	const FIntPoint Cell(FMath::RoundToInt32(At.X / SpotApart), FMath::RoundToInt32(At.Y / SpotApart));
	FSpot* S = Spots.FindByPredicate([&Cell](const FSpot& X) { return X.Much > .02f && X.Cell == Cell; });
	if (!S)
	{
		S = &Spots[0];
		for (FSpot& X : Spots) if (X.Much < S->Much) S = &X;
		S->Cell = Cell; S->Much = .12f; S->Mud = 0.f;
		S->Mark->SetWorldLocationAndRotation(FVector((Cell.X + Rnd(.25f)) * SpotApart, (Cell.Y + Rnd(.25f)) * SpotApart, At.Z), FRotator(-90.f, FMath::FRandRange(0.f, 360.f), 0.f));
	}
	S->Much = FMath::Min(1.f, S->Much + Much);
	S->Mud += (Mud - S->Mud) * FMath::Min(1.f, Much * (Mud > S->Mud ? 3.f : .7f));
}

void AJadeHose::Dry(float Dt)
{
	for (FSpot& S : Spots)
	{
		if (S.Much > 0.f) S.Much = FMath::Max(0.f, S.Much - Dt / 95.f);
		const bool bSeen = S.Much > .03f;
		if (S.Mark->IsVisible() != bSeen) S.Mark->SetVisibility(bSeen);
		if (bSeen) { S.Look->SetScalarParameterValue(TEXT("Much"), S.Much); S.Look->SetScalarParameterValue(TEXT("Mud"), S.Mud); }
	}
}

void AJadeHose::Sound(float Level, float Metal, float Else, const FVector& At)
{
	const float Beat = .86f + .14f * FMath::Sin(Flow * 2.1f) * FMath::Sin(Flow * .5f), To[] = { Level * .55f, Metal * .75f * Beat, Else * .45f };
	for (int32 I = 0; I < Loops.Num(); ++I)
	{
		UAudioComponent* A = Loops[I];
		if (To[I] > .001f) { if (!A->IsPlaying()) A->Play(FMath::FRandRange(0.f, 1.5f)); A->SetWorldLocation(At); A->SetVolumeMultiplier(To[I]); }
		else if (A->IsPlaying()) A->FadeOut(.09f, 0.f);
	}
}
