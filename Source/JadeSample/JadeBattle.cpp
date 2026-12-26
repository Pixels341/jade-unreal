#include "JadeBattle.h"
#include "JadeBot.h"
#include "JadeCar.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeLoot.h"
#include "JadeOutfits.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
	TWeakObjectPtr<AJadeBattle> Fighting;
	const FVector2D Area(-2800., 0.);
	constexpr double Reach1 = 12800.;
	constexpr float Delay = 38.f;                          // the zone waits until everybody is on the ground
	/** How large the zone is, how long it stays like that, and how long it takes to get there. */
	const float Steps1[][3] = { { 1.f, 0.f, 0.f }, { .62f, 40.f, 28.f }, { .36f, 26.f, 22.f }, { .20f, 20.f, 18.f }, { .095f, 16.f, 16.f }, { .03f, 12.f, 20.f } };
	const float Burns[] = { 0.f, 2.f, 3.f, 5.f, 8.f, 12.f };
	constexpr int32 Rounds1 = UE_ARRAY_COUNT(Steps1);
	const float Stacks[][5] = { { -34, -9, .3f, 3, 3 }, { -27, 6, 1.4f, 3, 2 }, { -16, -12, 1.2f, 4, 3 }, { -21, 17, .1f, 4, 3 }, { -10, 3, 0, 3, 3 }, { -38, 13, 1, 3, 3 }, { -12, -23, .2f, 3, 2 }, { -31, 22, 1.5f, 3, 2 }, { -24, -20, .7f, 3, 3 }, { -16, -40, .2f, 4, 3 }, { -30, -46, 1.1f, 3, 2 }, { -6, -50, .9f, 3, 3 }, { -34, 42, .5f, 4, 3 }, { -26, 56, 1.3f, 3, 2 }, { -5, 47, .2f, 3, 3 }, { -58, -22, .9f, 3, 3 }, { -62, 20, 2, 3, 3 }, { -70, -2, .1f, 4, 2 } };
	const TCHAR* const Names1[] = { TEXT("Nova"), TEXT("Rio"), TEXT("Kit"), TEXT("Max"), TEXT("Ivy"), TEXT("Skye"), TEXT("Theo"), TEXT("Wren"), TEXT("Juno"), TEXT("Ash"), TEXT("Lux"), TEXT("Remy") };
	/** What the announcer has to say: how many ways there are to say it, how much it matters, and how seldom it is said. */
	struct FLine1 { const TCHAR* Id; int32 Many, Rank; float Wait; };
	const FLine1 Lines[] = { { TEXT("fly"), 3, 2, 0 }, { TEXT("ramp"), 2, 4, 0 }, { TEXT("dive"), 3, 1, 0 }, { TEXT("land"), 3, 3, 0 }, { TEXT("first"), 2, 3, 0 }, { TEXT("ko"), 5, 2, 0 }, { TEXT("two"), 2, 3, 0 }, { TEXT("three"), 2, 4, 0 }, { TEXT("many"), 2, 4, 0 }, { TEXT("rifle"), 1, 1, 40 }, { TEXT("crate"), 2, 1, 25 }, { TEXT("heal"), 1, 1, 30 }, { TEXT("zone"), 3, 3, 0 }, { TEXT("out"), 2, 2, 14 }, { TEXT("low"), 2, 1, 25 }, { TEXT("five"), 2, 3, 0 }, { TEXT("three_left"), 1, 3, 0 }, { TEXT("last"), 2, 4, 0 }, { TEXT("win"), 3, 6, 0 }, { TEXT("best"), 1, 5, 0 }, { TEXT("lost"), 2, 5, 0 }, { TEXT("second"), 1, 5, 0 }, { TEXT("over"), 2, 5, 0 } };
	const FLinearColor Pink(1.f, .10f, .38f), Orange(1.f, .32f, .04f), Yellow(1.f, .74f, .10f), Green(.08f, .90f, .30f), Cyan(.10f, .75f, 1.f), Violet(.40f, .22f, 1.f), Red(1.f, .07f, .08f), White(1.f, 1.f, 1.f);
	FString Nth(int32 N) { const int32 T = N % 10, H = N % 100; return FString::FromInt(N) + (T == 1 && H != 11 ? TEXT("st") : T == 2 && H != 12 ? TEXT("nd") : T == 3 && H != 13 ? TEXT("rd") : TEXT("th")); }
	int32 Kept1(const TCHAR* Key) { int32 V = 0; GConfig->GetInt(TEXT("Jade"), Key, V, GGameUserSettingsIni); return FMath::Max(0, V); }
	void Keep1(const TCHAR* Key, int32 V) { GConfig->SetInt(TEXT("Jade"), Key, V, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
}

// ---------------------------------------------------------------- the rules
void FJadeFight::Clean()
{
	bool bFine = false;
	for (const int32 C : CrewChoice) bFine |= C == Crew;
	if (!bFine) Crew = 9;
	Level = FMath::Clamp(Level, 0, 2); Seed = FMath::Clamp(Seed, 1, 1000000);
}
void FJadeFight::Read()
{
	GConfig->GetInt(TEXT("Jade"), TEXT("BattleCrew"), Crew, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("Jade"), TEXT("BattleLevel"), Level, GGameUserSettingsIni);
	GConfig->GetBool(TEXT("Jade"), TEXT("BattleNight"), bNight, GGameUserSettingsIni);
	GConfig->GetBool(TEXT("Jade"), TEXT("BattleVoice"), bVoice, GGameUserSettingsIni);
	Clean();
}
void FJadeFight::Write() const
{
	GConfig->SetInt(TEXT("Jade"), TEXT("BattleCrew"), Crew, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("Jade"), TEXT("BattleLevel"), Level, GGameUserSettingsIni);
	GConfig->SetBool(TEXT("Jade"), TEXT("BattleNight"), bNight, GGameUserSettingsIni);
	GConfig->SetBool(TEXT("Jade"), TEXT("BattleVoice"), bVoice, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
int32 FJadeFight::Wins() { return Kept1(TEXT("BattleWins")); }
int32 FJadeFight::Best() { return Kept1(TEXT("BattleBest")); }

// ---------------------------------------------------------------- there and back
AJadeBattle* AJadeBattle::Of(const UWorld* World) { return Fighting.IsValid() && Fighting->GetWorld() == World && !Fighting->bLeaving ? Fighting.Get() : nullptr; }
bool AJadeBattle::Thinks() const { const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>(); return !L || !L->Together() || L->Hosting(); }
void AJadeBattle::Tell(const TCHAR* What, const TArray<float>& N, int32 To) const { if (UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) L->Tell(What, N, To); }

AJadeBattle::AJadeBattle()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Wall = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Wall"));
	Wall->SetupAttachment(RootComponent);
	Wall->SetMobility(EComponentMobility::Movable);
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->SetCastShadow(false);
	Bales = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bales"));
	Bales->SetupAttachment(RootComponent);
	Bales->SetMobility(EComponentMobility::Movable);
	Bales->SetCollisionProfileName(TEXT("BlockAll"));
	Picture = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Picture"));
	Picture->SetupAttachment(RootComponent);
	Picture->bUnbound = true;
	Picture->bEnabled = false;
	Picture->Priority = 5.f;
	FPostProcessSettings& P = Picture->Settings;
	P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = P.bOverride_AutoExposureBias = true;
	P.AutoExposureMinBrightness = -2.6f; P.AutoExposureMaxBrightness = -1.2f; P.AutoExposureBias = .55f;
}

AJadeBattle* AJadeBattle::Open(UWorld& World, const FJadeFight& InRules, const TArray<float>& Told)
{
	if (AJadeBattle* Is = Of(&World)) { if (Told.Num()) { Is->Clear(); Is->Read(Told); Is->Build(); } return Is; }
	const UJadeLink* L = World.GetSubsystem<UJadeLink>();
	AJadeCharacter* P = L ? L->Own() : nullptr;
	if (!P) return nullptr;
	if (P->Riding()) P->GetOut();
	AJadeBattle* B = World.SpawnActorDeferred<AJadeBattle>(StaticClass(), FTransform::Identity);
	if (!B) return nullptr;
	B->Rules = InRules; B->Rules.Clean();
	B->Player = P; B->Home = P->GetActorLocation(); B->HomeYaw = P->GetActorRotation().Yaw;
	B->Me = L->Together() ? L->Seat() : 0;
	if (Told.Num()) B->Read(Told);
	Fighting = B;
	B->FinishSpawning(FTransform::Identity);
	return B;
}

void AJadeBattle::BeginPlay()
{
	Super::BeginPlay();
	Plane = GetWorld()->SpawnActor<AJadePlane>(AJadePlane::StaticClass(), FTransform(FVector(0., 0., 60000.)));
	Loot = GetWorld()->SpawnActor<AJadeLoot>();
	Cover();
	if (!Thinks()) { Build(); return; }
	if (AJadeCharacter* P = Own()) P->Board(Plane);
}

void AJadeBattle::EndPlay(const EEndPlayReason::Type Why)
{
	if (Fighting == this) Fighting.Reset();
	Super::EndPlay(Why);
}

/** Bales of straw to hide behind: they stay as long as the battle does. */
void AJadeBattle::Cover()
{
	UStaticMesh* Bale = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Bale.Bale"));
	if (!Bale) return;
	Bales->SetStaticMesh(Bale);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeBales), false, Own());
	for (const auto& S : Stacks)
	{
		const FVector Mid(S[0] * 100., S[1] * 100., 0.);
		const FRotator Turn(0.f, -FMath::RadiansToDegrees(S[2]), 0.f);
		const FVector Side = FRotationMatrix(Turn).GetUnitAxis(EAxis::X);
		double Low = 1e9;
		bool bFlat = true;
		for (const double K : { -1., 0., 1. })
		{
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Mid + Side * K * S[3] * 60. + FVector(0., 0., 4000.), Mid + Side * K * S[3] * 60. - FVector(0., 0., 2000.), ECC_WorldStatic, Query) || Hit.ImpactNormal.Z < .8f) { bFlat = false; break; }
			Low = FMath::Min(Low, Hit.ImpactPoint.Z);
		}
		if (!bFlat) continue;
		for (int32 H = 0; H < static_cast<int32>(S[4]); ++H)
		{
			const int32 N = static_cast<int32>(S[3]) - (H & 1);
			for (int32 I = 0; I < N; ++I) Bales->AddInstance(FTransform(Turn.Quaternion(), Mid + Side * (I - (N - 1) * .5) * 134. + FVector(0., 0., Low - 3. + H * 57.5), FVector(1.32, 1.35, 1.3)), true);
		}
	}
}

// ---------------------------------------------------------------- a new round
/** Who takes part. */
void AJadeBattle::Lineup()
{
	FRandomStream Dice(Rules.Seed * 7919 + 29);
	const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>();
	All.Reset(); Mask = 1 << Me;
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (I != Me && L && L->Together() && L->Other(I)) Mask |= 1 << I;
	TArray<int32> Who;
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Names1)); ++I) Who.Add(I);
	for (int32 I = Who.Num() - 1; I > 0; --I) Who.Swap(I, Dice.RandRange(0, I));
	for (int32 I = 0; I < Rules.Crew; ++I)
	{
		FOne& O = All.AddDefaulted_GetRef();
		O.Id = 10 + I; O.Name = Who[I]; O.Person = I % 4;
		O.Outfit = Dice.RandRange(1, FMath::Max(1, JadeOutfits::Of(O.Person).Num() - 1));
	}
}

/** The way of the plane, where everybody lands, how the zone gets smaller, and what lies about. */
void AJadeBattle::Draft()
{
	FRandomStream Dice(Rules.Seed * 31 + 5);
	double Top1 = 0.;
	for (int32 I = 0; I < 1600; ++I) { const FVector2D P = Area + FVector2D((I % 40) / 19.5 - 1., (I / 40) / 19.5 - 1.) * Reach1; if (Floor.Free(P)) Top1 = FMath::Max(Top1, Floor.High(P)); }
	const double Turn = Dice.FRand() * 2. * PI, Off = (Dice.FRand() - .5) * Reach1 * .7;
	Along = FVector2D(FMath::Cos(Turn), FMath::Sin(Turn));
	Line = Area + FVector2D(-Along.Y, Along.X) * Off;
	Height = static_cast<float>(Top1) + 17800.f;
	TArray<FVector2D> Spots;
	const int32 N = All.Num() + 1;
	const double From = Dice.FRand() * 2. * PI;
	for (int32 I = 0; I < All.Num(); ++I)
	{
		FOne& O = All[I];
		const double A = From + 2. * PI * I / N, D = Reach1 * (.30 + .55 * Dice.FRand());
		if (!Floor.Nearest(Area + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D, O.Spot)) Floor.Pick(Dice, Area, Reach1 * .8, O.Spot);
		const double S = FVector2D::DotProduct(O.Spot - Line, Along) / 100.;
		O.Jumps = static_cast<float>(FMath::Clamp((S - 45. + 345.) / 27. + (Dice.FRand() - .6) * 2.4, OpensAt + .5 + Dice.FRand() * 1.5, LastAt - .3));
		Spots.Add(O.Spot);
	}
	for (int32 I = 0; I < 6; ++I) if (FVector2D P; Floor.Pick(Dice, Area, Reach1 * .75, P)) Spots.Add(P);       // and where the players may come down
	Lying = AJadeLoot::Plan(Dice, Floor, Area, Reach1 * .95, 13, 14 + All.Num() + 4, Spots);
	if (Lying.Num() > 80 * 5) Lying.SetNum(80 * 5);
	Rings.Reset();
	Rings.Add({ Area, static_cast<float>(Reach1), 0.f, 0.f });
	for (int32 I = 1; I < Rounds1; ++I)
	{
		const FRing Was = Rings.Last();
		const float R = static_cast<float>(Reach1) * Steps1[I][0];
		FVector2D At = Was.At;
		for (int32 T = 0; T < 60; ++T)
		{
			const double A = Dice.FRand() * 2. * PI, D = (Was.R - R) * FMath::Sqrt(Dice.FRand()) * .92;
			const FVector2D P = Was.At + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D;
			if (P.X > 800. || !Floor.Free(P)) continue;
			At = P;
			break;
		}
		Rings.Add({ At, R, 0.f, 0.f });
	}
}

TArray<float> AJadeBattle::Tale() const
{
	const auto F = [](double V) { return static_cast<float>(V); };
	TArray<float> N = { F(Rules.Crew), F(Rules.Level), Rules.bNight ? 1.f : 0.f, F(Rules.Seed), F(Line.X), F(Line.Y), F(Along.X), F(Along.Y), Height, F(Mask) };
	for (int32 I = 0; I < Rounds1; ++I) { const FRing R1 = Rings.IsValidIndex(I) ? Rings[I] : FRing(); N.Append({ F(R1.At.X), F(R1.At.Y), R1.R }); }
	for (const FOne& O : All) if (O.Id >= 10) N.Append({ F(O.Name), F(O.Person), F(O.Outfit), O.Jumps, F(O.Spot.X), F(O.Spot.Y) });
	return N;
}

void AJadeBattle::Read(const TArray<float>& N)
{
	constexpr int32 Head = 10 + Rounds1 * 3;
	if (N.Num() < Head) return;
	for (const float V : N) if (!FMath::IsFinite(V) || FMath::Abs(V) > 1e7f) return;
	const auto I = [&N](int32 K, int32 Lo, int32 Hi) { return FMath::Clamp(FMath::RoundToInt(N[K]), Lo, Hi); };
	const bool bVoice = Rules.bVoice;
	Rules.Read(); (void)bVoice;
	Rules.Crew = I(0, 0, 11); Rules.Level = I(1, 0, 2); Rules.bNight = N[2] > .5f; Rules.Seed = I(3, 1, 1000000);
	Line = FVector2D(N[4], N[5]); Along = FVector2D(N[6], N[7]).GetSafeNormal(); Height = FMath::Clamp(N[8], 5000.f, 100000.f); Mask = I(9, 0, 15);
	Rings.Reset();
	for (int32 K = 0; K < Rounds1; ++K) Rings.Add({ FVector2D(N[10 + K * 3], N[11 + K * 3]), FMath::Clamp(N[12 + K * 3], 100.f, 50000.f), 0.f, 0.f });
	All.Reset();
	for (int32 K = Head; K + 5 < N.Num() && All.Num() < 11; K += 6)
	{
		FOne& O = All.AddDefaulted_GetRef();
		O.Id = 10 + All.Num() - 1; O.Name = I(K, 0, static_cast<int32>(UE_ARRAY_COUNT(Names1)) - 1); O.Person = I(K + 1, 0, 3); O.Outfit = I(K + 2, 0, JadeOutfits::Of(O.Person).Num() - 1);
		O.Jumps = N[K + 3]; O.Spot = FVector2D(N[K + 4], N[K + 5]);
	}
	Rules.Crew = All.Num();
}

void AJadeBattle::Clear()
{
	for (FOne& O : All) if (O.Id >= 10 && O.Body.IsValid()) O.Body->Vanish();
	All.Reset(); Big.Reset(); Numbers.Reset(); News.Reset(); Rings.Reset(); Seen.Reset();
	if (Loot) Loot->Clear();
	Lying.Reset();
	Now = EPhase::Wait; Time = Clock = After = Combo = Outside = Patience = Burn = 0.f; Score = Shown = Row1 = Place = Top = Knocked = 0; Few = 99; SaidStep = -1; InReach = -1; Looks = -1; WallR = -1.f;
	bRamp = bSaidOut = bAllDown = bLow = bOver = false;
	Next = FCall(); VoiceEnds = 0.f; VoiceRank = 0;
	for (float& S : SaidAt) S = -99.f;
	for (bool& B : bReady) B = false;
}

/** The people of this round, all in the plane. */
void AJadeBattle::Build()
{
	AJadeCharacter* P = Own();
	if (!P) return;
	UWorld& W = *GetWorld();
	float T = Delay;
	for (int32 I = 1; I < Rings.Num(); ++I) { Rings[I].From = T + Steps1[I][1]; T = Rings[I].To = Rings[I].From + Steps1[I][2]; }
	for (FOne& O : All)
	{
		FRandomStream Dice(Rules.Seed * 13 + O.Id);
		O.Sail = FJadeDesign::Any(Dice);
		AJadeCharacter* Body = W.SpawnActorDeferred<AJadeCharacter>(AJadeCharacter::StaticClass(), FTransform(FVector(0., 0., 60000.)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Body) continue;
		Body->bGuest = true;
		Body->FinishSpawning(Body->GetActorTransform());
		Body->Become(O.Person); Body->Wear(O.Outfit); Body->Design = O.Sail; Body->Dry = FVector(Area, 0.);
		O.Body = Body;
		if (Thinks()) { O.Bot = MakeShared<FJadeBot>(); O.Bot->Start(O.Id, Rules.Level, O.Spot, O.Jumps, Dice.FRandRange(4600.f, 6200.f)); }
	}
	const UJadeLink* L = W.GetSubsystem<UJadeLink>();
	for (int32 I = 0; I < UJadeLink::Seats; ++I)
	{
		if (!(Mask & (1 << I))) continue;
		AJadeCharacter* B = I == Me ? P : L ? L->Other(I) : nullptr;
		if (!B) continue;
		FOne& O = All.AddDefaulted_GetRef();
		O.Id = I; O.Body = B; O.Person = FMath::Max(0, B->Person());
	}
	Seat = 0;
	for (const FOne& O : All) if (O.Id < Me) ++Seat;
	P->SetActorHiddenInGame(false);
	P->Rise(100.f); P->Shield = 0.f;
	P->Arms = FJadeArms(); P->Arms.Has = 1 << static_cast<int32>(EJadeGun::Knife); P->Arms.Spare = 0; P->Arms.Mines = 0;
	for (int32& N : P->Arms.Also) N = 0;
	for (int32 G = 1; G < JadeArms::Count; ++G) P->Load(static_cast<EJadeGun>(G), 0);
	P->Dry = FVector(Area, 0.);
	P->Design.Read();
	P->Board(Plane);
	Tell(TEXT("sail"), P->Design.Numbers());
	Dark(Rules.bNight);
	Loot->Clear(); Loot->Add(Lying);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) const_cast<APlayerController*>(PC)->SetControlRotation(FRotator(-14.f, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X))) + 24.f, 0.f));
	Plane->Fly(Way1(0.f), static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X))), 0.f, 0.f, false);
}

void AJadeBattle::Start()
{
	if (Now != EPhase::Wait) return;
	Now = EPhase::Run; Clock = 0.f;
	Call(TEXT("fly"), 1.1f);
}

void AJadeBattle::Again()
{
	if (!Thinks()) return;
	const int32 Seed = (Rules.Seed * 31 + 7) % 1000000 + 1;
	Clear();
	Rules.Seed = Seed;
	if (AJadeCharacter* P = Own()) { P->SetActorHiddenInGame(false); P->Rise(100.f); P->Board(Plane); }
}

void AJadeBattle::Dark(bool bOn)
{
	if (bOn == bDark) return;
	bDark = bOn;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!L) continue;
		if (bOn) { Sun = L->Intensity; SunWarm = L->Temperature; }
		L->SetIntensity(bOn ? .30f : Sun); L->SetTemperature(bOn ? 9500.f : SunWarm);
		break;
	}
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)          // light from the sky, so that nobody stands in the pitch dark behind a tree
	{
		USkyLightComponent* L = It->GetLightComponent();
		if (!L) continue;
		if (bOn) Above = L->Intensity;
		L->SetIntensity(bOn ? Above * 3.2f : Above);
		break;
	}
	Picture->bEnabled = bOn;
	// the light that bounces off the ground is remembered for some seconds: forget it, or the valley stays bright in patches
	const auto Say1 = [](const TCHAR* Name, int32 To) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(To, ECVF_SetByCode); };
	Say1(TEXT("r.LumenScene.SurfaceCache.Reset"), 1);
	const auto Whole = [Say1](int32 To) { Say1(TEXT("r.Lumen.RadianceCache.ForceFullUpdate"), To); Say1(TEXT("r.LumenScene.Lighting.ForceLightingUpdate"), To); };
	Whole(1);
	FTimerHandle Soon;
	GetWorld()->GetTimerManager().SetTimer(Soon, FTimerDelegate::CreateLambda([Whole] { Whole(0); }), .5f, false);      // it belongs to the world, not to this round, which may be over by then
}

void AJadeBattle::Leave(bool bTold)
{
	if (bLeaving) return;
	if (!bTold) Tell(TEXT("bbye"));
	bLeaving = true;
	if (Voice) Voice->Stop();
	Dark(false);
	for (FOne& O : All) if (O.Id >= 10 && O.Body.IsValid()) O.Body->Vanish(); else if (O.Body.IsValid()) O.Body->SetActorHiddenInGame(false);
	if (AJadeCharacter* P = Own())
	{
		P->Touch();
		P->SetActorHiddenInGame(false);
		P->Arms = FJadeArms(); P->Shield = 0.f; P->Rise(100.f, true); P->Choose(EJadeGun::Rifle);
		P->SetActorLocationAndRotation(Home + FVector(0., 0., 4.), FRotator(0.f, HomeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		P->Settle();
		if (APlayerController* PC = Cast<APlayerController>(P->GetController())) PC->SetControlRotation(FRotator(-6.f, HomeYaw, 0.f));
	}
	if (Plane) Plane->Destroy();
	if (Loot) Loot->Destroy();
	Destroy();
}

// ---------------------------------------------------------------- how it goes
void AJadeBattle::Tick(float Dt)
{
	Super::Tick(Dt);
	AJadeCharacter* P = Own();
	if (bLeaving || !P) return;
	const float Real = Dt;
	Dt = FMath::Min(Dt, .1f);
	Time += Dt;
	const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>();
	if (Now == EPhase::Wait && Thinks())
	{
		if (All.IsEmpty())
		{
			if (Time < .4f) return;                             // the menu says that it is getting ready
			if (!Floor.Ready()) { Floor.Flood(*GetWorld(), Area, Reach1, FVector(-1950., 500., 15.)); UE_LOG(LogTemp, Display, TEXT("Jade: the battle has %d squares to stand on"), Floor.Many()); }
			if (!Floor.Ready()) { UE_LOG(LogTemp, Error, TEXT("Jade: there is no ground for the battle")); Leave(); return; }
			Lineup(); Draft();
			Tell(TEXT("battle"), Tale());
			const int32 Parts1 = FMath::DivideAndRoundUp(Lying.Num(), 195);
			for (int32 K = 0; K < Parts1; ++K) { TArray<float> N = { static_cast<float>(K), static_cast<float>(Parts1) }; N.Append(Lying.GetData() + K * 195, FMath::Min(195, Lying.Num() - K * 195)); Tell(TEXT("bloot"), N); }
			Build();
			return;
		}
		bool bAll = true;
		for (int32 S = 0; S < UJadeLink::Seats; ++S) if (S != Me && (Mask & (1 << S)) && L && L->Other(S) && !bReady[S]) bAll = false;
		Patience += Real;
		if ((bAll && Patience > .8f) || Patience > 45.f) { Tell(TEXT("bgo")); Start(); }
	}
	if (All.IsEmpty()) return;
	if (Now != EPhase::Wait) Clock += Dt;
	if (Now == EPhase::Done) After += Dt;
	for (FOne& O : All) if (O.Id < 10 && O.Id != Me && O.bAlive && !(L && L->Other(O.Id) == O.Body.Get() && O.Body.IsValid())) { O.bGone = true; Down(O.Id, -2, Zone, true); }     // somebody has left the game
	Air(Dt);
	Bots(Dt);
	if (Now == EPhase::Run) Rule(Dt);
	Near(Dt);
	Draw(Dt);
	Check();
}

FVector AJadeBattle::Hatch() const { return Plane ? Plane->GetActorTransform().TransformPosition(FVector(-920., 0., -160.)) : FVector::ZeroVector; }

bool AJadeBattle::InAir(const FOne& O) const
{
	if (O.Bot) return O.Bot->Sky != FJadeBot::ESky::None;
	return O.Body.IsValid() && O.Body->InSky();
}

/** The plane, and this player's way out of it. */
void AJadeBattle::Air(float Dt)
{
	AJadeCharacter* P = Own();
	const float Turn = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)));
	const bool bReady1 = Clock > OpensAt - .3f;
	if (Plane)
	{
		Plane->SetActorHiddenInGame(Clock > 34.f);
		Plane->Fly(Way1(Clock) + FVector(0., 0., 30. * FMath::Sin(Clock * .7f)), Turn, 1.6f * FMath::Sin(Clock * .5f), Clock > OpensAt - 2.6f ? 1.f : 0.f, bReady1);
	}
	if (Now == EPhase::Run && !bRamp && bReady1) { bRamp = true; Shout(TEXT("JUMP!"), TEXT("Press the space bar whenever you like"), Green, 2.4f); AJadeFx::Say2D(this, TEXT("Chip_go"), .6f); Call(TEXT("ramp")); }
	if (P->Air2.Is == EJadeSky::Plane && Plane)
	{
		P->SetActorLocationAndRotation(Plane->Seat(Seat) + FVector(0., 0., 86.), FRotator(0.f, Turn, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (Now == EPhase::Run && P->Air2.bAsks && Clock < OpensAt) { P->Air2.bAsks = false; P->Tell(TEXT("Wait for the ramp"), 1.2f); }
		if (Now == EPhase::Run && ((P->Air2.bAsks && Clock >= OpensAt) || Clock > LastAt)) { P->Jump2(Hatch(), Flying() * .9 + FVector(0., 0., -100.), Turn); Call(TEXT("dive"), .8f); }
	}
	const bool bUp = P->InSky();
	if (P->bWasUp && !bUp && !P->Lying())                       // on the ground
	{
		P->Choose(EJadeGun::Knife);
		Safe = 2.2f;
		Shout(TEXT("GO!"), TEXT("Find a weapon"), Green, 1.5f); AJadeFx::Say2D(this, TEXT("Chip_go"), .7f); Call(TEXT("land"));
	}
	P->bWasUp = bUp;
	Safe = FMath::Max(0.f, Safe - Dt);
	if (!bAllDown && Clock > OpensAt) { bAllDown = true; for (const FOne& O : All) if (O.bAlive && InAir(O)) bAllDown = false; }
}

/** Those of the computer's. */
void AJadeBattle::Bots(float Dt)
{
	const bool bThink = Thinks();
	if (bThink)
	{
		Seen.Reset(); Bodies.Reset();
		if (Plane) Bodies.Add(Plane);
		for (FOne& O : All)
		{
			AJadeCharacter* B = O.Body.Get();
			if (!B) continue;
			Bodies.Add(B);
			if (!O.Bot) { const uint8 S = B->ShotsSeen(); O.Age = S != O.Net.Shots ? 1.5f : FMath::Max(0.f, O.Age - Dt); if (S != O.Net.Shots) { O.Net.Shots = S; Heard(B->GetActorLocation(), O.Id); } }
			if (!O.bAlive || InAir(O) || (Now == EPhase::Done)) continue;
			FTarget& T = Seen.AddDefaulted_GetRef();
			T.Id = O.Id;
			if (O.Bot) { T.Feet = O.Bot->Pos; T.Speed = O.Bot->Vel; T.Loud = O.Bot->Loud; }
			else { T.Feet = B->Feet(); T.Speed = B->Moving(); T.Tall = B->Prone.On() ? 48.f : B->Ducked() ? 118.f : 168.f; T.Loud = O.Age; if (O.Id == Me && Safe > 0.f) Seen.Pop(); }
		}
		if (Now != EPhase::Wait) for (FOne& O : All) if (O.Bot) O.Bot->Think(Dt, *this);
	}
	for (FOne& O : All)
	{
		if (O.Flown >= 0.f)
		{
			const float Was = O.Flown;
			O.Flown += Dt;
			if (Was < .85f && O.Flown >= .85f && O.Body.IsValid())
			{
				const FVector At = O.Body->GetActorLocation();
				if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) for (int32 I = 0; I < 34; ++I) { const FLinearColor C[] = { Pink, Yellow, Cyan, White, Orange }; Fx->Puff(At + FMath::VRand() * 25., (FMath::VRand() + FVector(0., 0., .5)) * FMath::FRandRange(160.f, 620.f), C[I % 5], FMath::FRandRange(3.f, 7.f), 0.f, FMath::FRandRange(.5f, 1.1f), .95f, 4.f, -500.f, 1.3f); }
				AJadeFx::Say(this, TEXT("Chip_gone"), At, .8f, 6000.f);
				O.Body->SetActorHiddenInGame(true); O.Body->SetActorEnableCollision(false);
			}
		}
		if (O.Id < 10 || !O.Body.IsValid()) continue;
		FJadeState S;
		if (O.Bot) O.Bot->Shown(S); else S = O.Net;
		S.Count = 1; S.Person = static_cast<uint8>(O.Person); S.Outfit = static_cast<uint8>(O.Outfit);
		if (!bThink && !O.bAlive) S.Flags |= FJadeState::Down;
		if (!bThink && S.Feet.IsNearlyZero()) { S.Feet = FVector3f(Hatch()); S.Sky = static_cast<uint8>(EJadeSky::Plane); }
		if (O.Bot || O.Age <= 0.f) O.Body->Mirror(S);
		O.Age = O.Bot ? 0.f : 1.f;
	}
}

/** The zone gets smaller; outside of it nobody lasts long. */
void AJadeBattle::Rule(float Dt)
{
	AJadeCharacter* P = Own();
	if (Rings.Num() < 2) return;
	Ring = FNow();
	for (int32 I = 1; I <= Rings.Num(); ++I)
	{
		if (I == Rings.Num()) { const FRing& R = Rings.Last(); Ring.At = Ring.NextAt = R.At; Ring.R = Ring.NextR = R.R; Ring.Step = I - 1; Ring.bLast = true; Ring.Left = 9999.f; break; }
		const FRing &A = Rings[I - 1], &B = Rings[I];
		if (Clock >= B.To) continue;
		const float K = FMath::Clamp((Clock - B.From) / FMath::Max(.1f, B.To - B.From), 0.f, 1.f);
		Ring.At = FMath::Lerp(A.At, B.At, static_cast<double>(K)); Ring.R = FMath::Lerp(A.R, B.R, K); Ring.NextAt = B.At; Ring.NextR = B.R;
		Ring.bMoving = K > 0.f; Ring.Left = K > 0.f ? B.To - Clock : B.From - Clock; Ring.Step = K > 0.f ? I : I - 1;
		break;
	}
	const bool bIn = Inside(FVector2D(P->GetActorLocation())), bUp = P->InSky();
	Outside = bIn || bUp || P->Lying() ? FMath::Max(0.f, Outside - Dt * 3.f) : FMath::Min(1.f, Outside + Dt * 3.f);
	const int32 Said1 = Ring.Step * 2 + (Ring.bMoving ? 1 : 0);
	if (Said1 != SaidStep)
	{
		SaidStep = Said1;
		if (Ring.bMoving) { Shout(TEXT("ZONE CLOSING!"), bIn ? TEXT("Stay inside") : TEXT("Get back inside"), bIn ? Violet : Red, 1.9f); AJadeFx::Say2D(this, TEXT("Chip_siren"), .6f); Call(TEXT("zone"), .35f); }
	}
	if (!bIn && !bUp && !P->Lying()) { Call(TEXT("out")); if (Big.IsEmpty()) Shout(TEXT("BACK INTO THE ZONE!"), TEXT(""), Red, .8f); }
	if ((Burn += Dt) >= 1.f && bAllDown)
	{
		Burn = 0.f;
		const float Much = Burns[FMath::Clamp(Ring.Step, 0, static_cast<int32>(UE_ARRAY_COUNT(Burns)) - 1)];
		if (Much > 0.f)
		{
			if (!bIn && !bUp && !P->Lying()) P->Hurt(Much, -1);
			if (Thinks()) for (FOne& O : All) if (O.Bot && O.bAlive && !Inside(FVector2D(O.Bot->Pos)) && O.Bot->Hit(Much, -1, FVector::ZeroVector, false)) Down(O.Id, -1, Zone, false);
		}
	}
	const float H = P->Health();
	if (H < 30.f && H > 0.f && !bLow) { bLow = true; Call(TEXT("low"), .5f); } else if (H > 45.f) bLow = false;
	if (H < 32.f && H > 0.f && (NextBeat -= Dt) <= 0.f) { NextBeat = .85f; AJadeFx::Say2D(this, TEXT("Chip_heart"), .5f); }
}

// ---------------------------------------------------------------- finding things
void AJadeBattle::Near(float Dt)
{
	const AJadeCharacter* P = Own();
	InReach = -1; Tip = FMath::Max(0.f, Tip - Dt);
	if (!Loot || P->Lying() || P->InSky() || Now == EPhase::Wait) return;
	InReach = Loot->Near(P->Feet());
	if (InReach < 0 || Tip > 0.f) return;
	// what is of use is picked up by walking over it; crates want to be opened
	const AJadeLoot::FItem& It = Loot->All[InReach];
	if (It.Kind == AJadeLoot::Crate || FVector::Dist2D(It.At, P->Feet()) > 105.) return;
	const EJadeGun G = AJadeLoot::Gun(It.Kind);
	const bool bAny = P->Arms.Got(EJadeGun::Rifle) || P->Arms.Got(EJadeGun::Pistol) || P->Arms.Got(EJadeGun::Sniper);
	if (G != EJadeGun::None ? !P->Arms.Got(G) : It.Kind == AJadeLoot::Ammo ? bAny : It.Kind == AJadeLoot::Medkit ? P->Health() < 85.f : It.Kind == AJadeLoot::Claymore ? P->Arms.Mines < 4 : true) Take();
}

void AJadeBattle::Take()
{
	if (InReach < 0 || !Loot || Tip > 0.f) return;
	const int32 I = InReach;
	Tip = .35f; InReach = -1;
	if (!Thinks()) { Tell(TEXT("btake"), { static_cast<float>(I) }, 0); return; }
	Loot->Remove(I, true);
	Tell(TEXT("btook"), { static_cast<float>(I), static_cast<float>(Me) });
	Got(I);
}

void AJadeBattle::Got(int32 Item)
{
	AJadeCharacter* P = Own();
	if (!P || !Loot->All.IsValidIndex(Item)) return;
	const AJadeLoot::FItem& It = Loot->All[Item];
	const bool bCrate = It.Kind == AJadeLoot::Crate;
	Gain(bCrate ? 25 : 10);
	AJadeFx::Say2D(this, bCrate ? TEXT("Chip_crate") : *FString::Printf(TEXT("Chip_found%d"), FMath::RandHelper(3)), .6f);
	float Up = 0.f;
	for (const int32 Kind : AJadeLoot::Holds(It))
	{
		const EJadeGun G = AJadeLoot::Gun(Kind);
		FString Text;
		if (G != EJadeGun::None)
		{
			if (P->Arms.Got(G)) { P->Arms.Rest(G) = FMath::Min(240, P->Arms.Rest(G) + AJadeLoot::Rounds(G)); Text = FString::Printf(TEXT("+%d rounds"), AJadeLoot::Rounds(G)); }
			else
			{
				P->Arms.Has |= 1 << static_cast<int32>(G);
				P->Load(G, JadeArms::Of(G).Of); P->Arms.Rest(G) = AJadeLoot::Rounds(G) - (G == EJadeGun::Pistol || G == EJadeGun::Rifle ? JadeArms::Of(G).Of : 0);
				Text = AJadeLoot::Name(Kind);
				if (P->Holds() == EJadeGun::Knife || P->Holds() == EJadeGun::None || (G == EJadeGun::Rifle && P->Holds() == EJadeGun::Pistol)) P->Choose(G);
				if (G == EJadeGun::Rifle) Call(TEXT("rifle"), .3f);
			}
		}
		else if (Kind == AJadeLoot::Ammo) { for (int32 K = 1; K < JadeArms::Count; ++K) if (const EJadeGun A = static_cast<EJadeGun>(K); A != EJadeGun::Knife && P->Arms.Got(A)) P->Arms.Rest(A) = FMath::Min(240, P->Arms.Rest(A) + AJadeLoot::Rounds(A)); Text = TEXT("+ rounds"); }
		else if (Kind == AJadeLoot::Medkit) { P->Heal(60.f); Text = TEXT("First aid"); Call(TEXT("heal"), .3f); }
		else if (Kind == AJadeLoot::Armor) { P->Shield = FMath::Min(100.f, P->Shield + 60.f); Text = TEXT("Armor"); AJadeFx::Say2D(this, TEXT("Chip_shield"), .5f); }
		else if (Kind == AJadeLoot::Claymore) { P->Arms.Mines = FMath::Min(4, P->Arms.Mines + 1); Text = TEXT("Claymore"); }
		Numbers.Add({ It.At + FVector(0., 0., 95. + Up), Text, AJadeLoot::Color(Kind), 0.f, .8f });
		Up += 30.f;
	}
	if (bCrate) Call(TEXT("crate"), .3f);
}

void AJadeBattle::Took(FJadeBot& Bot, int32 Item)
{
	if (!Loot || !Loot->All.IsValidIndex(Item) || Loot->All[Item].bGone) return;
	Loot->Remove(Item, false);
	Tell(TEXT("btook"), { static_cast<float>(Item), static_cast<float>(Bot.Id) });
	for (const int32 K : AJadeLoot::Holds(Loot->All[Item])) Bot.Give(K);
}

// ---------------------------------------------------------------- shooting and being hit
bool AJadeBattle::Sees(const FVector& From, const FVector& To) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSees), false);
	Query.AddIgnoredActors(Bodies);
	return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Query);
}

void AJadeBattle::Heard(const FVector& At, int32 Who, float Reach) { for (FOne& O : All) if (O.Bot && O.Id != Who && FVector::DistSquared(O.Bot->Pos, At) < FMath::Square(Reach)) O.Bot->Hear(At, *this); }

/** One of the computer's shoots: whom or what does it hit? */
void AJadeBattle::Shoots(FJadeBot& Bot, const FVector& From, const FVector& Way)
{
	const FJadeGun& G = Bot.Spec();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeBotShot), true);
	Query.AddIgnoredActors(Bodies);
	FHitResult Hit;
	double Far = 18000.;
	const bool bMet = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way * Far, ECC_Visibility, Query);
	if (bMet) Far = Hit.Distance;
	const FTarget* Whom = nullptr;
	double High1 = 0.;
	for (const FTarget& T : Seen)
	{
		if (T.Id == Bot.Id) continue;
		FVector A, B;
		FMath::SegmentDistToSegmentSafe(From, From + Way * Far, T.Feet + FVector(0., 0., 18.), T.Feet + FVector(0., 0., T.Tall - 10.), A, B);
		const double D = FVector::DotProduct(A - From, Way);
		if (FVector::DistSquared(A, B) > FMath::Square(24.) || D < 20. || D >= Far) continue;
		Far = D; Whom = &T; High1 = (B.Z - T.Feet.Z) / T.Tall;
	}
	AJadeFx* Fx = AJadeFx::Of(GetWorld());
	if (Whom)
	{
		const bool bHead = High1 > .87;
		const float Much = (bHead ? G.Head : High1 < .45 ? G.Legs : G.Chest) * Bot.Bias() * (Whom->Id >= 10 ? .4f : 1.f);
		const FVector At = From + Way * Far;
		if (Fx) Fx->Impact(At, -Way, true);
		Harm(Whom->Id, Bot.Id, Much, Way, Shot);
	}
	else if (bMet && Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal); AJadeFx::Say(this, TEXT("Crack"), Hit.ImpactPoint, .4f, 2500.f, FMath::FRandRange(.85f, 1.15f)); }
	if (const AJadeCharacter* P = Own(); P && (!Whom || Whom->Id != Me))                           // a shot that goes close by is heard
	{
		const FVector Ear = P->GetActorLocation() + FVector(0., 0., 60.);
		const FVector Near1 = FMath::ClosestPointOnSegment(Ear, From, From + Way * Far);
		if (FVector::DistSquared(Near1, Ear) < FMath::Square(220.) && FVector::DistSquared(From, Ear) > FMath::Square(600.)) AJadeFx::Say(this, TEXT("Whiz"), Near1, .6f, 900.f, FMath::FRandRange(.9f, 1.15f));
	}
	Heard(From, Bot.Id);
}

void AJadeBattle::Stabs(FJadeBot& Bot, int32 Id)
{
	const FTarget* T = Target(Id);
	if (!T) return;
	AJadeFx::Say(this, TEXT("Stab"), T->Feet + FVector(0., 0., 110.), .8f);
	Harm(Id, Bot.Id, 40.f * (Id >= 10 ? .6f : Bot.Bias() + .15f), (T->Feet - Bot.Pos).GetSafeNormal(), Knife);
}

/** Whoever is hit is told; the computer that thinks for them takes it from there. */
void AJadeBattle::Harm(int32 Id, int32 By, float Much, const FVector& Way, int32 How)
{
	if (Id == Me) { LastHow = How; if (AJadeCharacter* P = Own()) P->Hurt(Much, By, FVector::ZeroVector); return; }
	const TArray<float> N = { static_cast<float>(Id < 10 ? By : Id), Much, static_cast<float>(Way.X), static_cast<float>(Way.Y), static_cast<float>(How) };
	if (Id < 10) { Tell(TEXT("bhurt"), N, Id); return; }
	if (!Thinks()) { Tell(TEXT("bhit"), N, 0); return; }
	FOne* O = My(Id);
	if (O && O->Bot && O->bAlive && O->Bot->Hit(Much, By, Way, How == Blast)) Down(Id, By, How, false);
}

bool AJadeBattle::Hit(AJadeCharacter& Whom, float Much, const FVector& Way, int32 How, bool bGood, const FVector& At)
{
	const FOne* O = All.FindByPredicate([&Whom](const FOne& Q) { return Q.Body.Get() == &Whom; });
	if (!O || !O->bAlive) return true;
	Numbers.Add({ At, FString::FromInt(FMath::RoundToInt(Much)), bGood ? Yellow : White, 0.f, bGood ? 1.25f : 1.f });
	if (Numbers.Num() > 24) Numbers.RemoveAt(0);
	AJadeFx::Say2D(this, bGood ? TEXT("Chip_head") : *FString::Printf(TEXT("Chip_hit%d"), FMath::RandHelper(6)), .45f);
	Harm(O->Id, Me, Much, Way, How);
	return true;
}

void AJadeBattle::Felt(float Much) { AJadeFx::Say2D(this, TEXT("Chip_hurt"), .35f); }
void AJadeBattle::Fell(int32 By) { Down(Me, By, By < 0 ? Zone : LastHow, false); }

/** Somebody is knocked out. */
void AJadeBattle::Down(int32 Id, int32 By, int32 How, bool bTold)
{
	FOne* O = My(Id);
	if (!O || !O->bAlive || Now == EPhase::Wait) return;
	O->bAlive = false; O->Out = Clock; O->Flown = 0.f;
	if (!bTold) Tell(TEXT("bfell"), { static_cast<float>(Id), static_cast<float>(By), static_cast<float>(How) });
	FOne* K = By == Id ? nullptr : My(By);
	if (K) ++K->Kills;
	const FString Whom = NameOf(Id);
	const FLinearColor Ink = By == Me ? Yellow : Id == Me ? Red : White;
	Report(O->bGone ? Whom + TEXT(" has left") : !K ? Whom + TEXT(" was caught by the zone") : FString::Printf(TEXT("%s %s %s"), *NameOf(By), How == Knife ? TEXT("got close to") : How == Blast ? TEXT("blew up") : How == Fists ? TEXT("knocked down") : TEXT("knocked out"), Id == Me ? TEXT("you") : *Whom), Ink);
	int32 Row = 0;
	if (By == Me && Id != Me)
	{
		Row = Row1 = Combo > 0.f ? Row1 + 1 : 1;
		Combo = 7.f;
		const FVector At = O->Body.IsValid() ? O->Body->GetActorLocation() + FVector(0., 0., 70.) : FVector::ZeroVector;
		Gain(100 + 50 * (Row - 1) + (How == Knife ? 100 : How == Blast ? 50 : 0), &At);
		const TCHAR* const Words[] = { TEXT("K.O.!"), TEXT("DOUBLE K.O.!"), TEXT("TRIPLE K.O.!"), TEXT("QUAD K.O.!"), TEXT("UNSTOPPABLE!") };
		const FLinearColor Inks[] = { Yellow, Orange, Pink, Violet, Red };
		const int32 W = FMath::Clamp(Row - 1, 0, 4);
		Shout(Words[W], Whom, Inks[W], 1.5f);
		AJadeFx::Say2D(this, *FString::Printf(TEXT("Chip_knock%d"), FMath::Clamp(Row, 1, 4)), .7f);
	}
	const int32 N = Left();
	const bool bFirst = !Knocked++;
	if (!O->bGone)
	{
		if (N == 2 && Few > 2) Call(TEXT("last"), Row ? 1.3f : 0.f);
		else if (N == 3 && Few > 3 && All.Num() > 4) Call(TEXT("three_left"), Row ? 1.3f : 0.f);
		else if (N == 5 && Few > 5 && All.Num() > 7) Call(TEXT("five"), Row ? 1.3f : 0.f);
		if (N > 1 && (Row || bFirst)) Call(Row >= 4 ? TEXT("many") : Row == 3 ? TEXT("three") : Row == 2 ? TEXT("two") : bFirst ? TEXT("first") : TEXT("ko"));
	}
	Few = FMath::Min(Few, N);
	if (Id != Me) return;
	Place = N + 1;
	Close();
	Shout(Nth(Place).ToUpper() + TEXT(" PLACE"), K ? NameOf(By) + TEXT(" got you") : FString(TEXT("The zone got you")), Cyan, 2.6f);
	AJadeFx::Say2D(this, TEXT("Chip_lose"), .6f);
	Call(Place == 2 ? TEXT("second") : TEXT("lost"), .5f);
	if (Top) Call(TEXT("best"), 2.4f);
}

void AJadeBattle::Gain(int32 Points, const FVector* At)
{
	Score += Points;
	if (At) Numbers.Add({ *At, FString::Printf(TEXT("+%d"), Points), Yellow, 0.f, 1.5f });
	if (Points >= 100) AJadeFx::Say2D(this, TEXT("Chip_coin"), .5f);
}

/** The points that are added at the end; the best score is kept. */
void AJadeBattle::Close()
{
	if (bOver) return;
	bOver = true;
	Score += Place == 1 ? 500 : (All.Num() - Place) * 20;
	Record = FJadeFight::Best();
	Top = Score > Record ? 1 : 0;
	if (Top) Keep1(TEXT("BattleBest"), Score);
	if (Place == 1) Keep1(TEXT("BattleWins"), FJadeFight::Wins() + 1);
}

int32 AJadeBattle::Left() const { int32 N = 0; for (const FOne& O : All) N += O.bAlive; return N; }

void AJadeBattle::Check()
{
	if (Now != EPhase::Run || !Thinks() || Left() > 1) return;
	const FOne* O = All.FindByPredicate([](const FOne& Q) { return Q.bAlive; });
	const int32 Id = O ? O->Id : -1;
	Tell(TEXT("bend"), { static_cast<float>(Id) });
	Won(Id);
}

void AJadeBattle::Won(int32 Id)
{
	if (Now != EPhase::Run) return;
	Now = EPhase::Done; After = 0.f; Winner = Id;
	if (Id == Me)
	{
		Place = 1; Close();
		Shout(TEXT("WINNER!"), TEXT("Last one standing"), Yellow, 4.f);
		AJadeFx::Say2D(this, TEXT("Chip_win"), .8f);
		Call(TEXT("win"), .3f); if (Top) Call(TEXT("best"), 2.6f);
		if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) if (const AJadeCharacter* P = Own()) for (int32 I = 0; I < 160; ++I) { const FLinearColor C[] = { Pink, Yellow, Cyan, Green, Orange, Violet }; Fx->Puff(P->GetActorLocation() + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(180.f, 420.f)), FMath::VRand() * 90., C[I % 6], FMath::FRandRange(3.f, 6.f), 0.f, FMath::FRandRange(2.f, 4.f), .95f, 2.f, -60.f, 1.2f); }
	}
	else { const FOne* W = One(Id); Shout(W ? NameOf(Id).ToUpper() + TEXT(" WINS!") : FString(TEXT("NOBODY IS LEFT")), TEXT(""), Cyan, 3.f); if (Place != 2) Call(TEXT("over"), .4f); }
}

FString AJadeBattle::NameOf(int32 Id) const
{
	if (Id == Me) return TEXT("You");
	const FOne* O = One(Id);
	return !O ? FString(TEXT("Somebody")) : Id >= 10 ? FString(Names1[O->Name]) : FString(JadeMoves::Bodies[FMath::Clamp(O->Person, 0, 3)].Name);
}

TArray<const AJadeBattle::FOne*> AJadeBattle::Order() const
{
	TArray<const FOne*> Out;
	for (const FOne& O : All) Out.Add(&O);
	Out.StableSort([](const FOne& A, const FOne& B) { return A.bAlive != B.bAlive ? A.bAlive : A.bAlive ? A.Kills > B.Kills : A.Out > B.Out; });
	return Out;
}

AJadeCharacter* AJadeBattle::Watching() const
{
	const FOne* M = Mine();
	if (!M || M->bAlive || Clock - M->Out < 1.8f) return nullptr;
	const FOne* O = One(Looks);
	return O && O->Body.IsValid() ? O->Body.Get() : nullptr;
}

void AJadeBattle::Watch(int32 Way)
{
	TArray<int32> Ids;
	for (const FOne& O : All) if (O.bAlive && O.Body.IsValid()) Ids.Add(O.Id);
	if (Ids.IsEmpty()) return;
	const int32 I = Ids.Find(Looks);
	Looks = Ids[I == INDEX_NONE ? 0 : (I + Way + Ids.Num()) % Ids.Num()];
}

// ---------------------------------------------------------------- what is drawn
void AJadeBattle::Draw(float Dt)
{
	Combo = FMath::Max(0.f, Combo - Dt);
	Shown += FMath::CeilToInt((Score - Shown) * FMath::Min(1.f, Dt * 7.f));
	for (int32 I = Big.Num() - 1; I >= 0; --I) if (I == 0) { if ((Big[I].Age += Dt) > Big[I].Long) Big.RemoveAt(I); }
	for (int32 I = Numbers.Num() - 1; I >= 0; --I) if ((Numbers[I].Age += Dt) > 1.1f) Numbers.RemoveAt(I);
	for (int32 I = News.Num() - 1; I >= 0; --I) if ((News[I].Age += Dt) > 6.f) News.RemoveAt(I);
	if (const FOne* M = Mine(); M && !M->bAlive) { const FOne* O = One(Looks); if (!O || !O->bAlive) { const FOne* Best = nullptr; for (const FOne& Q : All) if (Q.bAlive && (!Best || Q.Id < Best->Id)) Best = &Q; Looks = Best ? Best->Id : -1; } }
	// the announcer: what matters more comes first; what is no longer true is not said at all
	if (Next.Line >= 0 && Time >= Next.From)
	{
		const bool bBusy = Time < VoiceEnds;
		if (bBusy && Next.Rank <= VoiceRank) { if (Time > Next.Until && Next.Rank < 5) Next = FCall(); }
		else { const FCall C = Next; Next = FCall(); if (Time <= C.Until || C.Rank >= 5) Speak(C.Line, C.Rank); }
	}
	// the wall of the zone
	if (Rings.Num() < 2 || Now == EPhase::Wait) { Wall->SetVisibility(false); return; }
	Wall->SetVisibility(Now == EPhase::Run);
	if (!Wall->GetStaticMesh())
	{
		Wall->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Net = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Zone.M_Zone")), this);
		Wall->SetMaterial(0, Net);
	}
	if (FMath::IsNearlyEqual(WallR, Ring.R, .5f) && Wall->GetInstanceCount()) return;
	WallR = Ring.R;
	constexpr int32 Sheets = 72;
	const double Tall = 6000., Wide = 2. * PI * Ring.R / Sheets * 1.004;
	TArray<FTransform> To; To.Reserve(Sheets);
	for (int32 I = 0; I < Sheets; ++I) { const double A = 2. * PI * I / Sheets; To.Emplace(FRotator(0.f, static_cast<float>(FMath::RadiansToDegrees(A)) - 90.f, 90.f).Quaternion(), FVector(Ring.At + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Ring.R, Tall * .5 - 1500.), FVector(Wide / 100., Tall / 100., 1.)); }
	if (Wall->GetInstanceCount() != Sheets) { Wall->ClearInstances(); Wall->AddInstances(To, false, true); } else Wall->BatchUpdateInstancesTransforms(0, To, true, true, true);
}

void AJadeBattle::Call(const TCHAR* What, float Later)
{
	if (!Rules.bVoice) return;
	int32 L = 0;
	while (L < static_cast<int32>(UE_ARRAY_COUNT(Lines)) && FCString::Strcmp(Lines[L].Id, What)) ++L;
	if (L >= static_cast<int32>(UE_ARRAY_COUNT(Lines))) return;
	const FLine1& Q = Lines[L];
	if (Q.Wait > 0.f && Time - SaidAt[L] < Q.Wait) return;
	if (Later <= 0.f && (Time >= VoiceEnds || Q.Rank > VoiceRank)) { Speak(L, Q.Rank); return; }
	if (Next.Line >= 0 && Q.Rank < Next.Rank) return;
	Next = { L, Q.Rank, Time + Later, Time + Later + (Q.Rank > 2 ? 3.2f : 1.1f) };
}

void AJadeBattle::Speak(int32 Line1, int32 Rank)
{
	const FLine1& Q = Lines[Line1];
	int32 N = FMath::RandHelper(Q.Many);
	if (Q.Many > 1 && N + 1 == LastSaid[Line1]) N = (N + 1) % Q.Many;
	LastSaid[Line1] = N + 1; SaidAt[Line1] = Time;
	const FString Name = FString::Printf(TEXT("Say_%s%d"), Q.Id, N + 1);
	USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), *Name, *Name));
	if (!S) return;
	if (Voice) Voice->FadeOut(.05f, 0.f);
	Voice = UGameplayStatics::SpawnSound2D(this, S, 1.25f);
	VoiceRank = Rank; VoiceEnds = Time + S->GetDuration() + .12f;
}

// ---------------------------------------------------------------- the other players
void AJadeBattle::Hear(int32 From, const FString& What, const TArray<float>& N)
{
	const auto I = [&N](int32 K) { return N.IsValidIndex(K) ? FMath::RoundToInt(FMath::Clamp(N[K], -1e6f, 1e6f)) : -1; };
	if (What == TEXT("bready")) { if (From > 0 && From < UJadeLink::Seats) bReady[From] = true; }
	else if (What == TEXT("bgo")) { if (!From) Start(); }
	else if (What == TEXT("bloot") && !From && !Thinks() && N.Num() > 2)
	{
		for (const float V : N) if (!FMath::IsFinite(V)) return;
		if (I(0) == 0) { Lying.Reset(); Loot->Clear(); }
		TArray<float> Part(N.GetData() + 2, N.Num() - 2);
		Lying.Append(Part); Loot->Add(Part);
		if (I(0) == I(1) - 1) Tell(TEXT("bready"), {}, 0);
	}
	else if (What == TEXT("bhit") && Thinks() && N.Num() == 5) { if (I(0) >= 10) Harm(I(0), From, FMath::Clamp(N[1], 0.f, 200.f), FVector(FMath::Clamp(N[2], -1.f, 1.f), FMath::Clamp(N[3], -1.f, 1.f), 0.), I(4)); }
	else if (What == TEXT("bhurt") && N.Num() == 5) { if (I(0) < 10 && I(0) != From) return; Harm(Me, I(0), FMath::Clamp(N[1], 0.f, 200.f), FVector(FMath::Clamp(N[2], -1.f, 1.f), FMath::Clamp(N[3], -1.f, 1.f), 0.), I(4)); }
	else if (What == TEXT("bfell") && N.Num() == 3) { if (I(0) >= 10 ? !From : I(0) == From) Down(I(0), I(1), I(2), true); }
	else if (What == TEXT("btake") && Thinks()) { if (Loot->All.IsValidIndex(I(0)) && !Loot->All[I(0)].bGone) { Loot->Remove(I(0), false); Tell(TEXT("btook"), { static_cast<float>(I(0)), static_cast<float>(From) }); } }
	else if (What == TEXT("btook") && !From) { const bool bMine = I(1) == Me; Loot->Remove(I(0), bMine); if (bMine) Got(I(0)); }
	else if (What == TEXT("bend") && !From) Won(I(0));
	else if (What == TEXT("sail")) { if (FOne* O = My(From); O && O->Body.IsValid()) O->Body->Design = O->Sail = FJadeDesign::From(N); }
	else if (What == TEXT("bbye")) { if (!From) Leave(true); else if (FOne* O = My(From); O && O->bAlive) { O->bGone = true; Down(From, -2, Zone, true); } }
}

void AJadeBattle::TellBots(FArchive& Ar)
{
	uint8 Many = 0;
	for (const FOne& O : All) Many += O.Bot.IsValid();
	float C = Now == EPhase::Wait ? -1.f : Clock;
	Ar << C << Many;
	for (const FOne& O : All) if (O.Bot)
	{
		FJadeState S;
		O.Bot->Shown(S);
		uint8 K = static_cast<uint8>(O.Id - 10);
		Ar << K << S.Feet << S.Speed << S.Yaw << S.LookYaw << S.LookPitch << S.Flags << S.Gun << S.Shots << S.Act << S.Acts << S.Sky << S.Bend[0] << S.Bend[1] << S.Bend[2];
	}
}

void AJadeBattle::HearBots(FArchive& Ar)
{
	uint8 Many = 0;
	float C = 0.f;
	Ar << C << Many;
	if (Ar.IsError() || !FMath::IsFinite(C) || C < 0.f || C > 1e5f || Now == EPhase::Wait) return;
	if (FMath::Abs(C - Clock) > .6f) Clock = C; else Clock += (C - Clock) * .08f;
	for (int32 I = 0; I < Many && I < 11; ++I)
	{
		uint8 K = 0;
		FJadeState S;
		Ar << K << S.Feet << S.Speed << S.Yaw << S.LookYaw << S.LookPitch << S.Flags << S.Gun << S.Shots << S.Act << S.Acts << S.Sky << S.Bend[0] << S.Bend[1] << S.Bend[2];
		if (Ar.IsError() || S.Feet.ContainsNaN() || S.Speed.ContainsNaN() || S.Feet.GetAbsMax() > 1e7f || S.Speed.GetAbsMax() > 1e5f || !FMath::IsFinite(S.Yaw) || !FMath::IsFinite(S.LookYaw) || !FMath::IsFinite(S.LookPitch)) return;
		if (FOne* O = My(10 + K)) { O->Net = S; O->Age = 0.f; }
	}
}

FString AJadeBattle::Note() const
{
	FString Out = FString::Printf(TEXT("battle phase %d, clock %.1f, %d of %d left, score %d, zone step %d r %.0f m, things %d, squares %d:"), static_cast<int32>(Now), Clock, Left(), All.Num(), Score, Ring.Step, Ring.R / 100.f, Loot ? Loot->All.Num() : 0, Floor.Many());
	for (const FOne& O : All) { const FVector P = O.Bot ? O.Bot->Pos : O.Body.IsValid() ? O.Body->Feet() : FVector::ZeroVector; Out += FString::Printf(TEXT(" [%s %s at %.0f %.0f %.1f gun %d hp %.0f got %d]"), *NameOf(O.Id), !O.bAlive ? TEXT("out") : InAir(O) ? TEXT("in the air") : TEXT("in"), P.X / 100., P.Y / 100., P.Z / 100., O.Bot ? static_cast<int32>(O.Bot->Gun) : -1, O.Bot ? O.Bot->Health : O.Body.IsValid() ? O.Body->Health() : 0.f, O.Kills); }
	return Out;
}
