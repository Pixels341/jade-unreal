#include "JadeLast.h"
#include "JadeAnim.h"
#include "JadeCar.h"
#include "JadeCharacter.h"
#include "JadeGame.h"
#include "JadeLink.h"
#include "JadeStation.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float PickTime = 24.f, CalmTime = 4.5f, BleedTime = 40.f, ZoneTime = 34.f, ZoneWide = 4.2f, BurnTime = 10.f, HelpTime = 3.6f;
	constexpr int32 SpareAll = 120, SpareBox = 90, Sticks8 = 8;
	enum EClip { Walk, Run, Sprint, Idle, SwipeClip, HowlClip, ReelClip, BackClip, FrontClip, ClipCount };
	const TCHAR* ClipNames[ClipCount] = { TEXT("walk"), TEXT("run"), TEXT("sprint"), TEXT("idle"), TEXT("swipe"), TEXT("howl"), TEXT("reel"), TEXT("back"), TEXT("front") };
	/** Metres in one round of walking, running and sprinting, for each of the three. Import/dead_*.json has them. */
	constexpr float Metres[3][3] = { { 1.199f, 2.281f, 2.950f }, { .986f, 1.876f, 2.426f }, { 1.115f, 2.122f, 2.744f } };
	const TCHAR* FaceNames[3] = { TEXT("D"), TEXT("Pixels"), TEXT("Robin") };
	float Soft(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	double Near(double A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
	TWeakObjectPtr<AJadeLast> Running;
	FString Comma(int64 N) { return FText::AsNumber(N, &FNumberFormattingOptions::DefaultWithGrouping()).ToString(); }

	/** How far along the ray a round piece from A to B is met; below 0: not at all. */
	double Pierce(const FVector& From, const FVector& Way, double Reach, const FVector& A, const FVector& B, double Thick)
	{
		FVector P, Q;
		FMath::SegmentDistToSegmentSafe(From, From + Way * Reach, A, B, P, Q);
		const double D = FVector::Dist(P, Q);
		return D > Thick ? -1. : FMath::Max(0., FVector::DotProduct(P - From, Way) - FMath::Sqrt(FMath::Max(0., Thick * Thick - D * D)));
	}
}

AJadeLast* AJadeLast::Of(const UWorld* World) { return Running.IsValid() && Running->GetWorld() == World && !Running->bLeaving ? Running.Get() : nullptr; }

AJadeLast::AJadeLast()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	const auto Lamp = [this](const TCHAR* Name, float Inner, float Outer, float Power, bool bShade)
	{
		USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name);
		L->SetupAttachment(Root);
		L->SetUsingAbsoluteLocation(true); L->SetUsingAbsoluteRotation(true);
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(Power);
		L->SetInnerConeAngle(Inner); L->SetOuterConeAngle(Outer); L->SetAttenuationRadius(3800.f); L->SetSourceRadius(1.5f);
		L->SetLightColor(FLinearColor(1.f, .92f, .78f)); L->SetCastShadows(bShade); L->VolumetricScatteringIntensity = .5f;
		return L;
	};
	Beam = Lamp(TEXT("Beam"), 7.f, 23.f, 62.f, true);
	Wide = Lamp(TEXT("Wide"), 20.f, 54.f, 6.f, false);
}

bool AJadeLast::Hosts() const { return Me == 0; }
AJadeCharacter* AJadeLast::Own() const { return Player.Get(); }
AJadeCharacter* AJadeLast::Mate(int32 Seat) const { const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>(); return L && L->Together() && Seat >= 0 && Seat < UJadeLink::Seats && Mates[Seat].bHere ? L->Other(Seat) : nullptr; }
int32 AJadeLast::Along() const { int32 N = 0; for (int32 I = 0; I < UJadeLink::Seats; ++I) N += Mate(I) != nullptr; return N; }
bool AJadeLast::Alive() const { const AJadeCharacter* P = Own(); return P && !P->Lying() && !bOut; }
bool AJadeLast::Alive(int32 Seat) const { if (Seat == Me) return Alive(); const AJadeCharacter* P = Mate(Seat); return P && !P->Lying() && !Mates[Seat].bOut; }
/** Who the dead can go for. */
void AJadeLast::Everybody()
{
	Horde.Players.Reset();
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* P = I == Me ? Own() : Mate(I)) Horde.Players.Add({ I, Here(P), Alive(I) });
}
FVector2D AJadeLast::Here(const AJadeCharacter* Who) const { return Who ? AJadeStation::Plan2(Who->GetActorLocation()) : FVector2D::ZeroVector; }
void AJadeLast::Send(const TCHAR* What, const TArray<float>& N, int32 To) const { if (UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) L->Tell(What, N, To); }

void AJadeLast::Play(const TCHAR* Name, float Loud, const FVector* At, float Reach)
{
	TObjectPtr<USoundBase>* S = Sounds.Find(Name);
	if (!S) S = &Sounds.Add(Name, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name)));
	if (!*S) return;
	if (!At) { UGameplayStatics::PlaySound2D(this, *S, Loud); return; }
	const float Heard = Loud * UJadeLink::Loud(GetWorld(), *At, Reach);
	if (Heard > .01f) UGameplayStatics::PlaySoundAtLocation(this, *S, *At, Heard, FMath::FRandRange(.93f, 1.07f));
}

// ---------------------------------------------------------------- down there and up again
AJadeLast* AJadeLast::Open(UWorld& World, int32 InLevel, bool bTold)
{
	if (AJadeLast* Is = Of(&World)) return Is;
	const UJadeLink* L = World.GetSubsystem<UJadeLink>();
	AJadeCharacter* P = L ? L->Own() : nullptr;
	if (!P) return nullptr;
	if (Cast<AJadeCar>(World.GetFirstPlayerController()->GetPawn())) P->GetOut();
	AJadeLast* G = World.SpawnActorDeferred<AJadeLast>(StaticClass(), FTransform::Identity);
	if (!G) return nullptr;
	G->Level = FMath::Clamp(InLevel, 0, 2);
	G->Player = P;
	G->Me = L->Together() ? L->Seat() : 0;
	if (G->Me) G->Mates[0].bHere = true;
	Running = G;
	G->FinishSpawning(FTransform::Identity);
	if (!bTold && !G->Me) G->Send(TEXT("last"), { static_cast<float>(G->Level) });
	GConfig->SetInt(TEXT("Jade"), TEXT("LastLevel"), G->Level, GGameUserSettingsIni);
	return G;
}

void AJadeLast::BeginPlay()
{
	Super::BeginPlay();
	Station = GetWorld()->SpawnActor<AJadeStation>(AJadeStation::StaticClass(), FTransform(AJadeStation::Origin));
	for (const TCHAR* Name : FaceNames)
	{
		FJadeFace& F = Faces.AddDefaulted_GetRef();
		F.Shape = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Dead/Dead_%s.Dead_%s"), Name, Name));
		for (const TCHAR* C : ClipNames) F.Clips.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Jade/Dead/Moves_Dead_%s/%s.%s"), Name, C, C)));
	}
	UStaticMesh* Rod = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInstanceDynamic* Hot = nullptr;
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Glow.M_Glow"))) { Hot = UMaterialInstanceDynamic::Create(Glow, this); Hot->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .10f, .03f)); Hot->SetScalarParameterValue(TEXT("GlowPower"), 18.f); }
	for (int32 I = 0; I < Sticks8; ++I)
	{
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this);
		S->SetupAttachment(Root); S->SetUsingAbsoluteLocation(true); S->SetUsingAbsoluteRotation(true); S->SetStaticMesh(Rod); S->SetWorldScale3D(FVector(.028, .028, .20)); if (Hot) S->SetMaterial(0, Hot);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false); S->SetVisibility(false); S->RegisterComponent();
		Sticks.Add(S);
		UPointLightComponent* G = NewObject<UPointLightComponent>(this);
		G->SetupAttachment(Root); G->SetUsingAbsoluteLocation(true); G->SetIntensityUnits(ELightUnits::Candelas); G->SetLightColor(FLinearColor(1.f, .16f, .06f)); G->SetAttenuationRadius(1300.f); G->SetIntensity(0.f); G->SetVisibility(false); G->VolumetricScatteringIntensity = 2.f; G->RegisterComponent();
		Glows.Add(G);
	}
	if (USoundBase* H = LoadObject<USoundBase>(nullptr, TEXT("/Game/Jade/Sound/Engine_station.Engine_station"))) Hum = UGameplayStatics::SpawnSound2D(this, H, .45f);
	if (Station) Horde.Make(Station->Plan());
	Horde.Level = Level;
	Horde.OnHurt = [this](int32 Who, float Harm, const FVector2D& Way) { if (Who == Me) Ouch(Harm, Way); else Send(TEXT("lhurt"), { Harm, static_cast<float>(Way.X), static_cast<float>(Way.Y) }, Who); };
	Horde.OnOut = [this](const FJadeZombie& Z, const FJadeHorde::FOut& How) { Send(TEXT("lout"), { static_cast<float>(Z.Id), static_cast<float>(How.By), How.How == JadeDead::Burn ? 1.f : 0.f, How.bCounter ? 1.f : 0.f, How.bSaved ? 1.f : 0.f }); Down(Z.Id, How); };
	Horde.OnClear = [this]() { Send(TEXT("lclear"), { static_cast<float>(Wave) }); ClearWave(); };
	Dark(true);
	Start();
	Send(TEXT("lready"));
}

/** No sun, no sky and no country down here. */
void AJadeLast::Dark(bool bOn)
{
	if (bSunOff == bOn) return;
	bSunOff = bOn;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) It->GetLightComponent()->SetVisibility(!bOn);
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) It->GetLightComponent()->SetVisibility(!bOn);
	int32 N = 0;
	if (bOn) Mist.Reset();
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It, ++N)
	{
		UExponentialHeightFogComponent* F = It->GetComponent();
		if (bOn) Mist.Add({ F->FogDensity, F->FogHeightFalloff, F->VolumetricFogDistance, static_cast<bool>(F->bEnableVolumetricFog), F->FogInscatteringLuminance });
		else if (!Mist.IsValidIndex(N)) continue;
		const FMist M = bOn ? FMist{ .035f, .001f, 5000.f, true, FLinearColor(.0006f, .0008f, .001f) } : Mist[N];
		F->SetFogDensity(M.Thick); F->SetFogHeightFalloff(M.Fall); F->SetVolumetricFogDistance(M.Far); F->SetVolumetricFog(M.bVolume); F->SetFogInscatteringColor(M.Color);
	}
	for (TObjectIterator<UVolumetricCloudComponent> It; It; ++It) if (It->GetWorld() == GetWorld()) It->SetVisibility(!bOn);
}

void AJadeLast::Leave(bool bTold)
{
	if (bLeaving) return;
	Save();
	if (!bTold) Send(TEXT("lbye"));
	bLeaving = true;
	Dark(false);
	if (AJadeCharacter* P = Own())
	{
		P->Arms = FJadeArms();
		P->Rise(100.f, true);
		FVector Up(-1950., 500., 110.);
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) { Up = It->GetActorLocation(); break; }
		P->SetActorLocation(Up + FVector(0., Me * 170., 0.), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (Hum) Hum->Stop();
	if (Station) Station->Destroy();
	Destroy();
}

void AJadeLast::EndPlay(const EEndPlayReason::Type Why) { if (Running.Get() == this) Running = nullptr; Super::EndPlay(Why); }

/** Everything from the beginning. */
void AJadeLast::Start()
{
	FString Text;
	Best = GConfig->GetString(TEXT("Jade"), TEXT("LastBest"), Text, GGameUserSettingsIni) ? FCString::Atoi64(*Text) : 0;
	Score = FJadeScore(); Cards.Reset(); Flares.Reset(); Dealt.Reset(); Used.Reset(); Arcs.Reset(); Horde.Clear();
	for (auto& P : Shown) if (P.Value.Body >= 0) { Bodies[P.Value.Body].By = -1; Bodies[P.Value.Body].Mesh->SetVisibility(false); }
	Shown.Reset();
	Now = EPhase::Wait; Rest = 3.f; Wave = 0; Left = 0; Clock = 0.f; Over = 0.f; FlareCount = 2; Zone = -1; ZoneLeft = 0.f; Chosen = -1; Bleed = 0.f; WheelAt = 0.f; Ending = 0.f;
	for (FMate& M : Mates) { M.Points = 0; M.Kills = 0; M.bOut = M.bPicked = false; }
	bOut = bSpin = bCharged = bRecord = false;
	if (Station) { Station->Mark(-1); for (int32 I = 0; I < Station->BoxCount(); ++I) Station->Spent(I, false); }
	Stand(); Equip(); Spec();
	Big = { TEXT("HARBOR STREET"), Hosts() && GetWorld()->GetSubsystem<UJadeLink>()->Others() > Along() ? TEXT("WAITING FOR THE OTHERS") : TEXT("LAST STOP"), 4.f, 0 };
}

void AJadeLast::Stand()
{
	AJadeCharacter* P = Own();
	if (!P || !Station || Station->Plan().Starts.IsEmpty()) return;
	const FJadeSpot& S = Station->Plan().Starts[Me % Station->Plan().Starts.Num()];
	const FRotator Turned(0., 90. - FMath::RadiansToDegrees(S.Turn), 0.);
	P->SetActorLocationAndRotation(AJadeStation::World(S.At, .02) + FVector(0., 0., 92.), Turned, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* C = P->GetController()) C->SetControlRotation(Turned);
	P->Settle();
}

void AJadeLast::Equip()
{
	AJadeCharacter* P = Own();
	if (!P) return;
	P->Arms.Spare = SpareAll;
	P->Rise(100.f, true);
}

/** What the upgrades and the overdrive make of the rifle. */
void AJadeLast::Spec()
{
	AJadeCharacter* P = Own();
	if (!P) return;
	const float Firm = FMath::Pow(.8f, static_cast<float>(Score.Rank[JadeDead::Steady]));
	const bool bOver = Over > 0.f;
	P->Arms.Spread = Firm * (bOver ? .55f : 1.f); P->Arms.Kick = Firm * (bOver ? .7f : 1.f);
	P->Arms.Load = 2.15f * FMath::Pow(.82f, static_cast<float>(Score.Rank[JadeDead::Quick])) * (bOver ? .75f : 1.f);
	P->Arms.Rate = .095f * (bOver ? .70f : 1.f);
}

// ---------------------------------------------------------------- how a game goes; the host leads
void AJadeLast::Lead(float Dt)
{
	if (Now == EPhase::Wait)
	{
		if (!bReady && GetWorld()->GetSubsystem<UJadeLink>()->Others() > Along() && (Opened += Dt) < 30.f) return;
		if ((Rest -= Dt) <= 0.f) Go(Wave + 1);
		return;
	}
	if (Now == EPhase::Pick)
	{
		Rest -= Dt;
		bool bAll = Cards.IsEmpty();
		for (int32 I = 0; I < UJadeLink::Seats; ++I) bAll &= !Mate(I) || Mates[I].bPicked;
		if (bAll || Rest <= 0.f) { Send(TEXT("lcalm")); CalmDown(); }
		return;
	}
	if (Now != EPhase::Wave) return;
	Everybody();
	if (!Horde.Players.ContainsByPredicate([](const FJadeHorde::FPlayer& P) { return P.bAlive; })) { if ((Ending += Dt) > 1.8f) { Send(TEXT("lover")); Finish(); return; } } else Ending = 0.f;
	for (float T = FMath::Min(Dt, .2f); T > 1e-4f && Now == EPhase::Wave; T -= .05f) Horde.Step(FMath::Min(T, .05f));
	Left = Horde.Remain();
	if (Now == EPhase::Wave && (ZoneLeft -= Dt) <= 0.f) NextZone();
}

void AJadeLast::NextZone()
{
	const TArray<FJadeSpot>& L = Station->Plan().Zones;
	TArray<int32> Can;
	for (int32 I = 0; I < L.Num(); ++I) { const double D = Zone < 0 ? 20. : FVector2D::Distance(L[I].At, L[Zone].At); if (I != Zone && D > 9. && D < 40.) Can.Add(I); }
	Zone = Can.Num() ? Can[FMath::RandHelper(Can.Num())] : 0;
	ZoneLeft = ZoneTime;
	Send(TEXT("lzone"), { static_cast<float>(Zone), ZoneLeft });
	Station->Mark(Zone);
	Play(TEXT("Rung"), .35f);
	Note = { TEXT("DOUBLE POINTS: ") + L[Zone].Title.ToUpper(), TEXT(""), 2.6f, 1 };
}

void AJadeLast::Go(int32 N)
{
	Everybody();
	const JadeDead::FWave W = Horde.Begin(N);
	Send(TEXT("lwave"), { static_cast<float>(N), static_cast<float>(W.Total) });
	WaveOn(N, W.Total);
	Zone = -1;
	NextZone();
}

/** A wave begins, on both computers. */
void AJadeLast::WaveOn(int32 N, int32 Total)
{
	if (Cards.Num()) Pick(0);
	Now = EPhase::Wave; Wave = N; Left = Total; Ending = 0.f; Used.Reset(); Chosen = -1; Cards.Reset(); GetReady = 0.f;
	for (int32 I = 0; I < Station->BoxCount(); ++I) Station->Spent(I, false);
	if (N > 1) FlareCount = FMath::Min(5, FlareCount + 1 + Score.Rank[JadeDead::Signal]);
	Big = { FString::Printf(TEXT("WAVE %d"), N), JadeDead::Wave(N, 1, Level).Name, 3.4f, 0 };
	Play(TEXT("Horn"), .45f);
}

/** All of them are down: put away what is in the pot, get up, choose something. */
void AJadeLast::ClearWave()
{
	const int64 Pot = Score.Bank(true), More = 500 * Wave;
	Now = EPhase::Pick; Rest = PickTime;
	for (FMate& M : Mates) M.bPicked = M.bOut = false;
	Score.Safe += More;
	AJadeCharacter* P = Own();
	if (P && !Alive()) Rise(60.f);
	Cards = JadeDead::Draw(Score.Rank, P ? P->Health() / 100.f : 1.f, P ? FMath::Clamp((P->Arms.Spare + P->RoundsLeft()) / static_cast<float>(SpareAll + 30), 0.f, 1.f) : 1.f);
	Chosen = -1; Zone = -1; Station->Mark(-1);
	Big = { FString::Printf(TEXT("WAVE %d CLEAR"), Wave), FString::Printf(TEXT("+%s%s   ·   LONGEST CHAIN %d"), *Comma(More), Pot ? *FString::Printf(TEXT("   ·   POT +%s SAFE"), *Comma(Pot)) : TEXT(""), Score.Longest), PickTime, 1 };
	Play(TEXT("Calm"), .5f);
	Save();
}

void AJadeLast::CalmDown()
{
	if (Cards.Num()) Pick(0);
	Now = EPhase::Wait; Rest = CalmTime; GetReady = .95f; bReady = true;
}

void AJadeLast::Pick(int32 Which)
{
	if (!Cards.IsValidIndex(Which) || Chosen >= 0) return;
	const int32 Id = Cards[Which];
	Chosen = Which; CardsGone = .9f;
	Play(TEXT("Card"), .5f);
	AJadeCharacter* P = Own();
	if (JadeDead::Card(Id).Most) ++Score.Rank[Id];
	else if (Id == JadeDead::Patch) { if (P) P->Heal(100.f); }
	else if (Id == JadeDead::Crates) Fill(true);
	else if (Id == JadeDead::Cash) Score.Safe += 2500;
	Spec();
	Big.Left = FMath::Min(Big.Left, .9f);
	Send(TEXT("lpicked"));
}

void AJadeLast::Save()
{
	if (Score.All() <= Best) return;
	bRecord = true;
	GConfig->SetString(TEXT("Jade"), TEXT("LastBest"), *LexToString(Score.All()), GGameUserSettingsIni);
	GConfig->SetInt(TEXT("Jade"), TEXT("LastWave"), Wave, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AJadeLast::Finish()
{
	if (Now == EPhase::Done) return;
	Now = EPhase::Done; Cards.Reset(); Zone = -1; Station->Mark(-1); Results = 2.6f; ToldSum = 0.f;
	Save();
	Play(TEXT("Lost"), .6f);
	Big = { TEXT("END OF THE LINE"), FString::Printf(TEXT("WAVE %d"), Wave), 1e9f, -1 };
}

// ---------------------------------------------------------------- hitting
bool AJadeLast::Shot(const FVector& From, const FVector& Way, double Reach, bool bLastRound)
{
	FShown* Best1 = nullptr;
	uint8 Part = JadeDead::Body;
	for (auto& P : Shown)
	{
		FShown& V = P.Value;
		if (V.Body < 0 || V.State == JadeDead::Back || V.State == JadeDead::Front) continue;
		const USkeletalMeshComponent* M = Bodies[V.Body].Mesh;
		const FVector Foot = AJadeStation::World(V.At);
		if (Pierce(From, Way, Reach, Foot + FVector(0., 0., 20.), Foot + FVector(0., 0., 190. * V.Size), 95.) < 0.) continue;
		const auto At = [M](const TCHAR* Bone) { return M->GetBoneLocation(Bone); };
		const auto Try = [&](const FVector& A, const FVector& B, double Thick, uint8 What) { const double D = Pierce(From, Way, Reach, A, B, Thick * V.Size); if (D >= 0. && D < Reach) { Reach = D; Best1 = &V; Part = What; } };
		const FVector Neck = At(TEXT("Neck")), HeadAt = At(TEXT("Head")), Up = (HeadAt - Neck).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		Try(HeadAt + Up * 4., HeadAt + Up * 11., 11.5, JadeDead::Head);
		Try(At(TEXT("Hips")), Neck - Up * 6., 18., JadeDead::Body);
		for (const TCHAR* Side : { TEXT("Left"), TEXT("Right") })
		{
			const FVector A = At(*(FString(Side) + TEXT("Arm"))), B = At(*(FString(Side) + TEXT("ForeArm"))), C = At(*(FString(Side) + TEXT("Hand")));
			Try(A, B, 6.5, JadeDead::Arm); Try(B, C, 6., JadeDead::Arm);
			const FVector D = At(*(FString(Side) + TEXT("UpLeg"))), E = At(*(FString(Side) + TEXT("Leg"))), F = At(*(FString(Side) + TEXT("Foot")));
			Try(D, E, 10., JadeDead::Leg); Try(E, F, 7.5, JadeDead::Leg);
		}
	}
	if (!Best1) return false;
	FShown& V = *Best1;
	const FVector At = From + Way * Reach;
	const float Harm = (Part == JadeDead::Head ? 34.f : Part == JadeDead::Body ? 15.f : 10.f) * (1.f + .12f * Score.Rank[JadeDead::Loads]) * (Over > 0.f ? 1.4f : 1.f);
	V.Hurt = 1.f;
	Play(TEXT("Blow"), .4f, &At, 3000.f);
	Dealt.Add(V.Id, { Part, static_cast<float>(FVector2D::Distance(V.At, Here(Own()))), bLastRound, At });
	const FVector2D Go = FVector2D(Way).GetSafeNormal();
	const auto Nick = [&]() { Pop(At, Score.Hit(Part), false, Part == JadeDead::Head); };
	const uint8 Id = V.Id;
	const float Hp = V.Hp;
	if (Hosts()) { if (!Horde.Hit(Id, Harm, Part, Me, JadeDead::Shot, Go)) Nick(); }
	else { Send(TEXT("lhit"), { static_cast<float>(Id), Harm, static_cast<float>(Part), static_cast<float>(Go.X), static_cast<float>(Go.Y) }, 0); if (Hp * 100.f > Harm) Nick(); }
	return true;
}

void AJadeLast::Pop(const FVector& At, const FJadeScore::FTaken& T, bool bBig, bool bHead)
{
	FWord& W = Words[NextWord++ % UE_ARRAY_COUNT(Words)];
	W = { At, TEXT("+") + Comma(T.Points), T.Words, 0.f, bBig, bHead };
}

/** One of them went down, on both computers. */
void AJadeLast::Down(uint8 Id, const FJadeHorde::FOut& How)
{
	if (How.By != Me) return;
	const FShown* V = Shown.Find(Id);
	FDealt D;
	Dealt.RemoveAndCopyValue(Id, D);
	const int32 Times = Score.Times();
	const bool bFire = How.How == JadeDead::Burn;
	const FJadeScore::FTaken T = Score.Kill({ D.Part, V ? V->Kind : static_cast<uint8>(0), D.Far, How.bCounter, How.bSaved, D.bLast, bFire });
	Pop(V ? AJadeStation::World(V->At, 1.62 * V->Size) : D.At, T, true, D.Part == JadeDead::Head && !bFire);
	if (!T.Streak.IsEmpty()) Streak = { T.Streak, TEXT(""), 2.2f, 1 };
	if (Score.Times() > Times) Play(TEXT("Rung"), .4f);
	if (Score.Charge >= 1.f && !bCharged) { bCharged = true; Play(TEXT("Charged"), .4f); }
	if (AJadeCharacter* P = Own(); P && Alive() && Score.Rank[JadeDead::Wind]) P->Heal(2.f * Score.Rank[JadeDead::Wind]);
}

// ---------------------------------------------------------------- being hit, going down, getting up
void AJadeLast::Ouch(float Harm, const FVector2D& Way)
{
	AJadeCharacter* P = Own();
	if (!P || !Alive() || Now == EPhase::Done || Safe > 0.f) return;
	Score.Hurt();
	Play(TEXT("Blow"), .8f);
	const double From = FMath::RadiansToDegrees(FMath::Atan2(-Way.Y, -Way.X));
	Arcs.Add(FVector2f(static_cast<float>(FRotator::NormalizeAxis(From - P->GetControlRotation().Yaw)), 0.f));
	P->Hurt(Softer(Harm));
}

void AJadeLast::Fell()
{
	const int64 Lost = Score.Down();
	bool bMate = false;
	for (int32 I = 0; I < UJadeLink::Seats; ++I) bMate |= I != Me && Alive(I);
	Bleed = bMate ? BleedTime : 0.f; Over = 0.f; Held = 0.f;
	Spec();
	Play(TEXT("Thud"), .9f);
	Big = { TEXT("YOU ARE DOWN"), bMate ? FString(TEXT("SOMEBODY HAS TO HELP YOU UP")) : Lost ? Comma(Lost) + TEXT(" POINTS LOST") : FString(), 3.5f, -1 };
}

void AJadeLast::Rise(float Health)
{
	bOut = false; Bleed = 0.f; Safe = 2.5f;
	if (AJadeCharacter* P = Own()) P->Rise(Health);
}

// ---------------------------------------------------------------- keys and what they do
void AJadeLast::Keys(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	Offer.Reset();
	if (!PC || !Screen || Screen->Menu() || Screen->Busy()) return;
	const auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	if (Now == EPhase::Done)
	{
		if (Results > 0.f) return;
		if (Hosts() && Hit(EKeys::Enter)) { Send(TEXT("lagain")); bReady = true; Start(); }
		return;
	}
	if (Cards.Num() && Chosen < 0)
	{
		const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three }, Pads[] = { EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Right };
		for (int32 I = 0; I < 3; ++I) if (Hit(Digits[I]) || Hit(Pads[I])) { Pick(I); break; }
	}
	if (Hit(EKeys::B) || (Cards.IsEmpty() && Hit(EKeys::Gamepad_DPad_Down))) Bank();
	if (Hit(EKeys::G) || Hit(EKeys::Gamepad_RightShoulder)) Throw();
	if (Hit(EKeys::T) || Hit(EKeys::Gamepad_LeftShoulder)) Surge();
	if (Hit(EKeys::Y) || (Cards.IsEmpty() && Hit(EKeys::Gamepad_DPad_Up))) Turn();
	if (Hit(EKeys::F) || (Cards.IsEmpty() && Hit(EKeys::Gamepad_DPad_Right))) { bLit = !bLit; Play(TEXT("Tick"), .4f); }
	Use(Dt);
}

void AJadeLast::Bank()
{
	if (!Alive() || Score.Pot <= 0) return;
	const int64 N = Score.Bank();
	Play(TEXT("Bank"), .5f);
	Note = { Comma(N) + TEXT(" POINTS PUT AWAY"), TEXT(""), 1.8f, 1 };
}

void AJadeLast::Surge()
{
	if (!Alive() || Score.Charge < 1.f || Over > 0.f || Now != EPhase::Wave) return;
	Score.Charge = 0.f; bCharged = false;
	OverAll = Over = JadeDead::Overdrive + 2.f * Score.Rank[JadeDead::Over];
	Spec();
	Play(TEXT("Surge"), .7f);
	Note = { TEXT("OVERDRIVE"), TEXT(""), 1.4f, 1 };
}

void AJadeLast::Turn()
{
	if (!Alive() || bSpin || Now != EPhase::Wave || Clock < WheelAt) return;
	if (Score.Safe < JadeDead::Stake) { Note = { TEXT("ROULETTE TAKES 1,500 POINTS THAT ARE PUT AWAY"), TEXT(""), 2.f, -1 }; return; }
	Score.Safe -= JadeDead::Stake;
	bSpin = true; bSpinDone = false; SpinTime = SpinNext = 0.f; SpinAt = 0; SpinEnd = JadeDead::Spin();
	WheelAt = Clock + 20.f;
}

void AJadeLast::Spinning(float Dt)
{
	if (!bSpin) return;
	SpinTime += Dt;
	if (bSpinDone) { if (SpinTime > 1.8f) { bSpin = false; Wheel.Left = 0.f; } return; }
	if (SpinTime < 1.9f)
	{
		if (SpinTime >= SpinNext) { ++SpinAt; SpinNext = SpinTime + .055f + .20f * FMath::Square(SpinTime / 1.9f); Wheel = { JadeDead::Stop(SpinAt % JadeDead::Stops).Text, TEXT(""), 9.f, 0 }; Play(TEXT("Tick"), .45f); }
		return;
	}
	bSpinDone = true; SpinTime = 0.f;
	const bool bBad = SpinEnd == JadeDead::Nothing || SpinEnd == JadeDead::Runners;
	Wheel = { JadeDead::Stop(SpinEnd).Text, TEXT(""), 9.f, bBad ? -1 : 1 };
	Play(bBad ? TEXT("Lost") : TEXT("Bank"), .6f);
	switch (SpinEnd)
	{
	case JadeDead::FullAmmo: Fill(true); break;
	case JadeDead::FirstAid: if (AJadeCharacter* P = Own(); P && Alive()) P->Heal(100.f); break;
	case JadeDead::Double: Score.Double = 20.f; break;
	case JadeDead::Charge: Score.Charge = 1.f; break;
	case JadeDead::TwoFlares: FlareCount = FMath::Min(6, FlareCount + 2); break;
	case JadeDead::Jackpot: Score.Safe += 5000; break;
	case JadeDead::Runners: if (!Hosts()) Send(TEXT("lrun"), {}, 0); else for (int32 I = 0; I < 3 && Now == EPhase::Wave; ++I) Horde.Spawn(JadeDead::Runner); break;
	default: break;
	}
}

void AJadeLast::Fill(bool bAll)
{
	AJadeCharacter* P = Own();
	if (!P) return;
	const float More = 1.f + .5f * Score.Rank[JadeDead::Pockets];
	const int32 Most = FMath::RoundToInt(SpareAll * More);
	P->Arms.Spare = bAll ? FMath::Max(P->Arms.Spare, Most) : FMath::Min(FMath::RoundToInt(Most * 1.5f), P->Arms.Spare + FMath::RoundToInt(SpareBox * More));
}
bool AJadeLast::Short() const { const AJadeCharacter* P = Own(); return P && P->Arms.Spare < SpareAll * (1.f + .5f * Score.Rank[JadeDead::Pockets]); }

/** E: a box, or a friend who lies there. */
void AJadeLast::Use(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AJadeCharacter* P = Own();
	if (!P || !Alive()) { Held = 0.f; return; }
	const FVector2D At = Here(P);
	const bool bPressed = PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left), bDown = PC->IsInputKeyDown(EKeys::E) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
	int32 Who = -1;
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* F = Mate(I); F && F->Lying() && !Mates[I].bOut && FVector2D::Distance(Here(F), At) < 2.) Who = I;
	if (const AJadeCharacter* M = Mate(Who))
	{
		Offer = FString::Printf(TEXT("E   Hold to help %s up"), JadeMoves::Bodies[FMath::Max(M->Person(), 0)].Name);
		Held = bDown ? Held + Dt : 0.f;
		if (Held < HelpTime) return;
		Held = 0.f;
		Send(TEXT("lup"), {}, Who);
		if (Hosts()) Horde.Shove(Here(M)); else Send(TEXT("lshove"), { static_cast<float>(Who) }, 0);
		Score.Safe += 500;
		Note = { TEXT("BACK ON THEIR FEET   +500"), TEXT(""), 2.4f, 1 };
		return;
	}
	Held = 0.f;
	for (int32 I = 0; I < Station->BoxCount(); ++I)
	{
		if (Used.Contains(I) || FVector2D::Distance(Station->Box(I).At, At) > 1.75) continue;
		const bool bAid = Station->IsAid(I);
		if (bAid ? P->Health() >= 100.f : !Short()) continue;
		Offer = bAid ? TEXT("E   First aid") : TEXT("E   Ammo");
		if (!bPressed) return;
		Used.Add(I); Station->Spent(I, true);
		Play(TEXT("Box"), .6f);
		if (bAid) { P->Heal(50.f); Note = { TEXT("+50 HEALTH"), TEXT(""), 1.6f, 1 }; } else { Fill(false); Note = { TEXT("AMMO"), TEXT(""), 1.6f, 1 }; }
		return;
	}
}

// ---------------------------------------------------------------- flares
void AJadeLast::Throw()
{
	if (!Alive() || Now != EPhase::Wave) return;
	if (FlareCount < 1) { Note = { TEXT("NO FLARES LEFT"), TEXT(""), 1.4f, -1 }; return; }
	--FlareCount;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector Eye; FRotator Turned;
	PC->GetPlayerViewPoint(Eye, Turned);
	const FVector From = Own()->GetActorLocation() + FVector(0., 0., 50.), Speed = Turned.Vector() * 850. + FVector(0., 0., 240.);
	Send(TEXT("lflare"), { static_cast<float>(From.X - AJadeStation::Origin.X), static_cast<float>(From.Y - AJadeStation::Origin.Y), static_cast<float>(From.Z), static_cast<float>(Speed.X), static_cast<float>(Speed.Y), static_cast<float>(Speed.Z) });
	Flare(From, Speed, Me);
}

void AJadeLast::Flare(const FVector& At, const FVector& Speed, int32 By)
{
	if (Flares.Num() >= Sticks8) Flares.RemoveAt(0);
	FStick S;
	S.At = At; S.Speed = Speed; S.By = By;
	Flares.Add(S);
	Play(TEXT("Flare"), .6f, &At, 3500.f);
}

/** The flares that fly or burn. */
void AJadeLast::Burn(float Dt)
{
	for (FStick& F : Flares)
	{
		F.T += Dt;
		if (F.bLies) { F.Burn -= Dt; continue; }
		for (float T = FMath::Min(Dt, .1f); T > 1e-4f && !F.bLies; T -= .02f)
		{
			const float S = FMath::Min(T, .02f);
			FHitResult Hit;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeFlare), false, Own());
			if (GetWorld()->LineTraceSingleByChannel(Hit, F.At, F.At + F.Speed * S + F.Speed.GetSafeNormal() * 3., ECC_Camera, Query))
			{
				F.Speed = (F.Speed - Hit.ImpactNormal * 1.35 * FVector::DotProduct(F.Speed, Hit.ImpactNormal)) * .55;
				if (Hit.ImpactNormal.Z > .5 && F.Speed.Size() < 160.) { F.bLies = true; F.At = Hit.ImpactPoint + FVector(0., 0., 2.); }
			}
			else F.At += F.Speed * S;
			F.Speed.Z -= 980. * S;
		}
		if (F.T > 4.f) F.bLies = true;
		if (F.bLies) { F.Burn = BurnTime; if (Hosts()) Horde.Flares.Add({ AJadeStation::Plan2(F.At), BurnTime, F.By }); }
	}
	Flares.RemoveAll([](const FStick& F) { return F.bLies && F.Burn <= 0.f; });
	for (int32 I = 0; I < Sticks8; ++I)
	{
		const bool bOn = Flares.IsValidIndex(I);
		Sticks[I]->SetVisibility(bOn); Glows[I]->SetVisibility(bOn);
		if (!bOn) continue;
		const FStick& F = Flares[I];
		Sticks[I]->SetWorldLocationAndRotation(F.At, F.bLies ? FRotator(90., F.T, 0.) : FRotator(F.T * 500., F.T * 300., 0.));
		Glows[I]->SetWorldLocation(F.At + FVector(0., 0., 30.));
		Glows[I]->SetIntensity((16.f + 7.f * FMath::FRand()) * FMath::Clamp(F.bLies ? F.Burn : 1.f, 0.f, 1.f));
	}
}

// ---------------------------------------------------------------- over the line
void AJadeLast::Hear(int32 From, const FString& What, const TArray<float>& N)
{
	if (From < 0 || From >= UJadeLink::Seats || From == Me) return;
	const auto At = [&N](int32 I) { return N.IsValidIndex(I) ? N[I] : 0.f; };
	if (What == TEXT("lbye")) { if (From) Mates[From].bHere = false; else Leave(true); return; }
	if (What == TEXT("lhurt")) Ouch(FMath::Clamp(At(0), 0.f, 80.f), FVector2D(At(1), At(2)).GetSafeNormal());
	else if (What == TEXT("lup")) { if (Own() && Own()->Lying()) { Rise(45.f); Note = { TEXT("YOU ARE UP AGAIN"), TEXT(""), 2.f, 1 }; } }
	else if (What == TEXT("lflare") && N.Num() == 6) { const FVector S(At(3), At(4), At(5)); if (S.Size() < 3000.) Flare(AJadeStation::Origin + FVector(At(0), At(1), At(2)).BoundToCube(6000.), S, From); }
	else if (What == TEXT("lsum")) { FMate& M = Mates[From]; M.bHere = true; M.Points = FMath::Max<int64>(0, static_cast<int64>(At(0))); M.Kills = FMath::RoundToInt(FMath::Clamp(At(1), 0.f, 1e6f)); M.bOut = At(2) > .5f; }
	else if (Hosts())
	{
		if (What == TEXT("lready")) 
		{
			Mates[From].bHere = true;
			if (Now == EPhase::Wave) { Send(TEXT("lwave"), { static_cast<float>(Wave), static_cast<float>(Left) }, From); Send(TEXT("lzone"), { static_cast<float>(Zone), ZoneLeft }, From); }
			else if (Now == EPhase::Done) Send(TEXT("lover"), {}, From);
		}
		else if (What == TEXT("lpicked")) Mates[From].bPicked = true;
		else if (What == TEXT("lhit") && N.Num() == 5) Horde.Hit(FMath::RoundToInt(At(0)), FMath::Clamp(At(1), 0.f, 900.f), static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(At(2)), 0, 3)), From, JadeDead::Shot, FVector2D(At(3), At(4)).GetSafeNormal());
		else if (What == TEXT("lrun")) { for (int32 I = 0; I < 3 && Now == EPhase::Wave; ++I) Horde.Spawn(JadeDead::Runner); }
		else if (What == TEXT("lshove")) { const int32 Who = FMath::RoundToInt(At(0)); if (const AJadeCharacter* P = Who == Me ? Own() : Mate(Who)) Horde.Shove(Here(P)); }
	}
	else if (From) {}                                              // the rest only the host may say
	else if (What == TEXT("lwave")) WaveOn(FMath::Clamp(FMath::RoundToInt(At(0)), 1, 999), FMath::Clamp(FMath::RoundToInt(At(1)), 0, 999));
	else if (What == TEXT("lclear")) { Wave = FMath::Clamp(FMath::RoundToInt(At(0)), 1, 999); ClearWave(); }
	else if (What == TEXT("lcalm")) CalmDown();
	else if (What == TEXT("lzone") && Station && Station->Plan().Zones.IsValidIndex(FMath::RoundToInt(At(0)))) { Zone = FMath::RoundToInt(At(0)); ZoneLeft = FMath::Clamp(At(1), 0.f, 90.f); Station->Mark(Zone); Play(TEXT("Rung"), .35f); Note = { TEXT("DOUBLE POINTS: ") + ZoneName().ToUpper(), TEXT(""), 2.6f, 1 }; }
	else if (What == TEXT("lout") && N.Num() == 5) Down(static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(At(0)), 0, 255)), { FMath::RoundToInt(At(1)), static_cast<uint8>(At(2) > .5f ? JadeDead::Burn : JadeDead::Shot), At(3) > .5f, At(4) > .5f });
	else if (What == TEXT("lover")) Finish();
	else if (What == TEXT("lagain")) Start();
}

/** The dead, as the host sees them: twelve bytes for each. */
void AJadeLast::TellHorde(FArchive& Ar)
{
	uint16 Remain = static_cast<uint16>(FMath::Clamp(Left, 0, 65535));
	uint8 Many = static_cast<uint8>(FMath::Min(Horde.All.Num(), 100));
	Ar << Remain << Many;
	for (int32 I = 0; I < Many; ++I)
	{
		FJadeZombie& Z = Horde.All[I];
		uint8 Bits = Z.Kind | Z.State << 2 | Z.Face << 5, Yaw = static_cast<uint8>(FMath::RoundToInt((Near(Z.Yaw) + UE_DOUBLE_PI) / UE_DOUBLE_TWO_PI * 255.)), Speed = static_cast<uint8>(FMath::Min(255, FMath::RoundToInt(Z.Speed * 40.f))), T = static_cast<uint8>(FMath::Min(255, FMath::RoundToInt(Z.T * 25.f))), Hp = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Z.Hp / Z.Full * 255.f), 0, 255));
		int16 X = static_cast<int16>(FMath::RoundToInt(Z.At.X * 100.)), Y = static_cast<int16>(FMath::RoundToInt(Z.At.Y * 100.));
		Ar << Z.Id << Bits << Z.Look << X << Y << Yaw << Speed << T << Hp;
	}
}

void AJadeLast::HearHorde(FArchive& Ar)
{
	uint16 Remain = 0;
	uint8 Many = 0;
	Ar << Remain << Many;
	if (Hosts() || Ar.IsError()) return;
	if (Now == EPhase::Wave) Left = Remain;
	for (auto& P : Shown) P.Value.bSeen = false;
	for (int32 I = 0; I < Many && !Ar.IsError(); ++I)
	{
		uint8 Id = 0, Bits = 0, Look = 0, Yaw = 0, Speed = 0, T = 0, Hp = 0;
		int16 X = 0, Y = 0;
		Ar << Id << Bits << Look << X << Y << Yaw << Speed << T << Hp;
		if ((Bits & 3) > 2 || (Bits >> 2 & 7) > JadeDead::Howl || (Bits >> 5 & 3) > 2 || Ar.IsError()) continue;
		Take(Id, Bits & 3, Bits >> 5 & 3, Look, Bits >> 2 & 7, FVector2D(X, Y) / 100., Yaw / 255. * UE_DOUBLE_TWO_PI - UE_DOUBLE_PI, T / 25.f, Speed / 40.f, Hp / 255.f, false);
	}
}

// ---------------------------------------------------------------- how the dead look and move here
void AJadeLast::Take(uint8 Id, uint8 Kind, uint8 Face, uint8 Look, uint8 State, const FVector2D& At, double Yaw, float T, float Speed, float Hp, bool bExact)
{
	FShown* V = Shown.Find(Id);
	if (V && (V->Kind != Kind || V->Look != Look)) { if (V->Body >= 0) { Bodies[V->Body].By = -1; Bodies[V->Body].Mesh->SetVisibility(false); } Shown.Remove(Id); V = nullptr; }
	if (!V)
	{
		V = &Shown.Add(Id);
		V->Id = Id; V->Kind = Kind; V->Face = Face; V->Look = Look; V->State = State; V->T = T; V->At = At; V->Yaw = Yaw;
		V->Size = JadeDead::Kinds[Kind].Size * (.96f + (Look % 13) / 13.f * .08f); V->Phase = (Look % 31) / 31.f;
	}
	V->bSeen = true; V->Speed = Speed; V->Hp = Hp;
	if (bExact) { V->At = At; V->Yaw = Yaw; } else { V->To = At; V->ToYaw = Yaw; V->Age = 0.f; }
	if (V->State != State || FMath::Abs(V->T - T) > .35f)
	{
		if (V->State != State)
		{
			const FVector Mouth = AJadeStation::World(V->At, 1.4);
			if (State == JadeDead::Swipe) Play(*FString::Printf(TEXT("Growl%d"), FMath::RandHelper(3)), .6f, &Mouth);
			else if (State == JadeDead::Back || State == JadeDead::Front) { Play(*FString::Printf(TEXT("Moan%d"), FMath::RandHelper(4)), .4f, &Mouth); const FVector Floor = AJadeStation::World(V->At, .1); FTimerHandle H; GetWorldTimerManager().SetTimer(H, [Self = TWeakObjectPtr<AJadeLast>(this), Floor]() { if (Self.IsValid()) Self->Play(TEXT("Thud"), .6f, &Floor); }, .42f, false); }
			else if (State == JadeDead::Howl) Play(*FString::Printf(TEXT("Howl%d"), FMath::RandHelper(2)), .7f, &Mouth, 4000.f);
		}
		V->State = State; V->T = T;
	}
	else if (bExact) V->T = T;
}

void AJadeLast::Lend(FShown& V)
{
	int32 I = Bodies.IndexOfByPredicate([&V](const FJadeBody& B) { return B.By < 0 && B.Face == V.Face; });
	if (I == INDEX_NONE)
	{
		if (!Faces.IsValidIndex(V.Face) || !Faces[V.Face].Shape) return;
		USkeletalMeshComponent* M = NewObject<USkeletalMeshComponent>(this);
		M->SetupAttachment(Root);
		M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
		M->SetSkeletalMesh(Faces[V.Face].Shape);
		M->SetAnimInstanceClass(UJadeAnim::StaticClass());
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		M->bEnableUpdateRateOptimizations = true;
		M->SetGenerateOverlapEvents(false);
		M->RegisterComponent();
		I = Bodies.Add({ M, V.Face, -1 });
	}
	Bodies[I].By = V.Id; V.Body = I;
	Dye(V, *Bodies[I].Mesh);
	Bodies[I].Mesh->SetVisibility(true);
}

void AJadeLast::Dye(const FShown& V, USkeletalMeshComponent& M) const
{
	static const FVector3f Shirts[] = { { .16f, .03f, .03f }, { .04f, .06f, .13f }, { .24f, .21f, .15f }, { .05f, .09f, .06f }, { .20f, .20f, .21f }, { .13f, .08f, .04f }, { .07f, .04f, .09f }, { .22f, .19f, .09f }, { .10f, .13f, .16f }, { .17f, .10f, .08f } }, Legs[] = { { .03f, .04f, .08f }, { .05f, .045f, .04f }, { .09f, .08f, .06f }, { .025f, .025f, .03f }, { .07f, .06f, .045f } }, Quick[] = { { .20f, .02f, .03f }, { .03f, .10f, .17f }, { .13f, .14f, .02f } };
	const FVector3f S = V.Kind == JadeDead::Heavy ? FVector3f(.34f, .11f, .02f) : V.Kind == JadeDead::Runner ? Quick[V.Look % 3] : Shirts[V.Look % 10], L = Legs[(V.Look >> 3) % 5];
	const float Numbers[] = { 1.25f, .55f + (V.Look % 7) * .05f, 0.f, .92f, S.X, S.Y, S.Z, L.X, L.Y, L.Z, (V.Look % 97) / 97.f };
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Numbers)); ++I) M.SetCustomPrimitiveDataFloat(I, Numbers[I]);
}

/** Which two of the movements are shown, and how much of each. */
void AJadeLast::Pose(FShown& V, float Dt)
{
	static const float Times[] = { 0.f, JadeDead::SwipeTime, .75f, 1.4f, 1.4f, 1.5f };
	static const int32 Of1[] = { 0, SwipeClip, ReelClip, BackClip, FrontClip, HowlClip };
	const bool bDown = V.State == JadeDead::Back || V.State == JadeDead::Front, bCome = V.State == JadeDead::Come;
	const int32 Want = !bCome ? Of1[V.State] : V.Speed < .15f ? Idle : V.Speed > 2.6f ? Sprint : V.Speed > 2.1f ? Run : Walk;
	const TArray<TObjectPtr<UAnimSequence>>& Clips = Faces[V.Face].Clips;
	const auto Long = [&Clips](int32 I) { return Clips.IsValidIndex(I) && Clips[I] ? Clips[I]->GetPlayLength() : 1.f; };
	const auto Time = [&](int32 I) { return I <= Idle ? FMath::Frac(V.Phase) * Long(I) : FMath::Clamp(V.T / Times[V.State], 0.f, 1.f) * (Long(I) - .001f); };
	if (Want != V.Clip) { V.FromClip = V.Clip; V.FromTime = V.Clip < 0 ? 0.f : V.Clip <= Idle ? FMath::Frac(V.Phase) * Long(V.Clip) : Long(V.Clip) - .001f; V.Ease = V.Clip < 0 ? 1.f : 0.f; V.Clip = Want; }
	if (Want == Idle) V.Phase += Dt / Long(Idle); else if (Want < Idle) V.Phase += V.Speed * Dt / (Metres[V.Face][Want] * V.Size);
	V.Ease = FMath::Min(1.f, V.Ease + Dt / (bDown ? .10f : .16f));
	UJadeAnim* A = Cast<UJadeAnim>(Bodies[V.Body].Mesh->GetAnimInstance());
	if (!A) return;
	const float K = Soft(V.Ease);
	A->Pose.Whole.Reset();
	if (K < .998f && V.FromClip >= 0) A->Pose.Whole.Add({ Clips[V.FromClip], 1.f - K, V.FromTime });
	A->Pose.Whole.Add({ Clips[V.Clip], K, Time(V.Clip) });
}

void AJadeLast::Show(float Dt)
{
	if (Hosts())
	{
		for (auto& P : Shown) P.Value.bSeen = false;
		for (const FJadeZombie& Z : Horde.All) Take(Z.Id, Z.Kind, Z.Face, Z.Look, Z.State, Z.At, Z.Yaw, Z.T, Z.Speed, FMath::Max(0.f, Z.Hp / Z.Full), true);
	}
	for (auto It = Shown.CreateIterator(); It; ++It)
	{
		FShown& V = It.Value();
		if (!V.bSeen) { if (V.Body >= 0) { Bodies[V.Body].By = -1; Bodies[V.Body].Mesh->SetVisibility(false); } It.RemoveCurrent(); continue; }
		if (!Hosts())
		{
			V.Age += Dt; V.T += Dt;
			const float K = 1.f - FMath::Exp(-Dt * 13.f);
			const FVector2D Goal = V.To + FVector2D(FMath::Cos(V.ToYaw), FMath::Sin(V.ToYaw)) * (V.State == JadeDead::Come ? FMath::Min(V.Age, .25f) * V.Speed : 0.f);
			if (V.bNew || FVector2D::Distance(Goal, V.At) > 3.) { V.At = Goal; V.Yaw = V.ToYaw; } else { V.At += (Goal - V.At) * K; V.Yaw = Near(V.Yaw + Near(V.ToYaw - V.Yaw) * K); }
		}
		V.bNew = false;
		if (V.Body < 0) Lend(V);
		if (V.Body < 0) continue;
		Pose(V, Dt);
		USkeletalMeshComponent* M = Bodies[V.Body].Mesh;
		const bool bDown = V.State == JadeDead::Back || V.State == JadeDead::Front;
		const float Sunk = bDown ? FMath::Clamp((V.T - (JadeDead::Gone - 1.3f)) / 1.3f, 0.f, 1.f) * .42f : 0.f;      // in the end the floor takes them
		M->SetWorldTransform(FTransform(FRotator(0., FMath::RadiansToDegrees(V.Yaw) - 90., 0.), AJadeStation::World(V.At, -Sunk), FVector(V.Size)));
		if (V.Hurt > 0.f) { V.Hurt = FMath::Max(0.f, V.Hurt - Dt * 5.f); M->SetCustomPrimitiveDataFloat(2, V.Hurt); }
	}
}

// ---------------------------------------------------------------- light and sounds
void AJadeLast::Torch(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AJadeCharacter* P = Own();
	if (!PC || !P) return;
	FVector Eye; FRotator Turned;
	PC->GetPlayerViewPoint(Eye, Turned);
	const FVector Way = Turned.Vector(), Right = FRotationMatrix(Turned).GetScaledAxis(EAxis::Y);
	const bool bEyes = P->ThroughEyes();
	FVector From = bEyes ? Eye : P->GetActorLocation() + FVector(0., 0., 62.) + Way * 34.;
	// what is close would be white: the light gives way, as the eye would
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeTorch), false, P);
	double Close = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way * 900., ECC_Visibility, Query) ? Hit.Distance : 900.;
	if (bEyes) From += Right * 10. - FVector(0., 0., 5.) + Way * FMath::Clamp(Close - 25., 0., 85.);   // the lamp sits at the front end of the rifle, so that it does not light the rifle
	for (const auto& V : Shown)
	{
		const FVector D = AJadeStation::World(V.Value.At, 1.2) - From;
		if (const double Ahead = FVector::DotProduct(D, Way); Ahead > 0. && (D - Way * Ahead).Size2D() < 60. && V.Value.State != JadeDead::Back && V.Value.State != JadeDead::Front) Close = FMath::Min(Close, Ahead);
	}
	Dim = FMath::FInterpTo(Dim, static_cast<float>(FMath::Clamp(FMath::Square(Close / 600.), .035, 1.)), Dt, 9.f);
	Beam->SetIntensity(62.f * Dim); Wide->SetIntensity(6.f * FMath::Sqrt(Dim));
	for (USpotLightComponent* L : { Beam.Get(), Wide.Get() })
	{
		L->SetVisibility(bLit && Alive());
		L->SetWorldLocationAndRotation(From, Turned);
	}
}

void AJadeLast::Around(float Dt)
{
	TArray<const FShown*, TInlineAllocator<40>> Up;
	for (const auto& P : Shown) if (P.Value.State != JadeDead::Back && P.Value.State != JadeDead::Front) Up.Add(&P.Value);
	if (Up.Num() && FMath::FRand() < Dt * FMath::Min(2.4f, .22f * Up.Num()))
	{
		const FShown& V = *Up[FMath::RandHelper(Up.Num())];
		const FVector Mouth = AJadeStation::World(V.At, 1.5);
		const float Loud = V.Kind == JadeDead::Heavy ? .75f : .5f;
		if (V.Kind == JadeDead::Runner && FMath::RandBool()) Play(*FString::Printf(TEXT("Howl%d"), FMath::RandHelper(2)), Loud, &Mouth);
		else if (FMath::FRand() < .7f) Play(*FString::Printf(TEXT("Moan%d"), FMath::RandHelper(4)), Loud, &Mouth);
		else Play(*FString::Printf(TEXT("Growl%d"), FMath::RandHelper(3)), Loud, &Mouth);
	}
	const FJadePlan& Plan = Station->Plan();
	if (Plan.Drips.Num() && FMath::FRand() < Dt * .55f) { const FVector At = AJadeStation::World(Plan.Drips[FMath::RandHelper(Plan.Drips.Num())].At, .1); Play(*FString::Printf(TEXT("Drip%d"), FMath::RandHelper(3)), .5f, &At, 2000.f); }
	if (Plan.Sparks.Num() && FMath::FRand() < Dt * .3f) { const FJadeSpot& S = Plan.Sparks[FMath::RandHelper(Plan.Sparks.Num())]; const FVector At = AJadeStation::World(S.At, S.Z > 0. ? S.Z : 2.6); Play(TEXT("Spark"), .5f, &At); }
	const AJadeCharacter* P = Own();
	if (P && Alive() && P->Health() < 30.f && (Beat -= Dt) <= 0.f) { Beat = .95f; Play(TEXT("Heart"), .6f); }
	// nobody walks through anybody
	if (AJadeCharacter* Mine = Own(); Mine && Alive())
	{
		FVector2D At = Here(Mine);
		bool bPushed = false;
		for (const FShown* V : Up) { const FVector2D D = At - V->At; if (const double L = D.Size(); L < .62 && L > 1e-3) { At += D / L * (.62 - L) * .5; bPushed = true; } }
		if (bPushed && Plan.KeepOut(At, .36)) { const FVector Is = Mine->GetActorLocation(); Mine->SetActorLocation(FVector(AJadeStation::Origin.X + At.X * 100., AJadeStation::Origin.Y + At.Y * 100., Is.Z), true); }
	}
}

FString AJadeLast::ZoneName() const { return Station && Station->Plan().Zones.IsValidIndex(Zone) ? Station->Plan().Zones[Zone].Title : FString(); }
bool AJadeLast::ZoneWay(float& Far, float& Turned) const
{
	if (!Station || !Own() || !Station->Plan().Zones.IsValidIndex(Zone)) return false;
	const FVector2D D = Station->Plan().Zones[Zone].At - Here(Own());
	Far = FMath::Max(0.f, static_cast<float>(D.Size()) - ZoneWide);
	Turned = static_cast<float>(FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) - Own()->GetControlRotation().Yaw));
	return true;
}

FString AJadeLast::Tale() const
{
	int32 Bent = 0, Hurting = 0;
	double Close = 1e9;
	for (const auto& P : Shown) { Bent += P.Value.Body >= 0; Hurting += P.Value.State == JadeDead::Swipe; Close = FMath::Min(Close, FVector2D::Distance(P.Value.At, Here(Own()))); }
	return FString::Printf(TEXT("phase %d, wave %d, %d left, %d seen, %d with a body, %d striking, nearest %.1f m, %lld points (%lld safe), chain %d, %d got, %d heads, health %.0f, rounds %d + %d, zone %s, me %d of %d, theirs %lld, clock %.0f"), static_cast<int32>(Now), Wave, Left, Shown.Num(), Bent, Hurting, Close, Score.All(), Score.Safe, Score.Chain, Score.Kills, Score.Heads, Own() ? Own()->Health() : 0.f, Own() ? Own()->RoundsLeft() : 0, Own() ? Own()->Arms.Spare : 0, *ZoneName(), Me, Along() + 1, Mates[Me ? 0 : 1].Points, Clock);
}

bool AJadeLast::Target(FVector& Head) const
{
	double Best1 = 1e9;
	for (const auto& P : Shown)
	{
		const FShown& V = P.Value;
		if (V.Body < 0 || V.State == JadeDead::Back || V.State == JadeDead::Front) continue;
		const double D = FVector2D::Distance(V.At, Here(Own()));
		if (D >= Best1 || !Station->Plan().Sees(Here(Own()), V.At)) continue;
		Best1 = D;
		Head = Bodies[V.Body].Mesh->GetBoneLocation(TEXT("Head")) + FVector(0., 0., 6.);
	}
	return Best1 < 1e8;
}

// ---------------------------------------------------------------- every picture
void AJadeLast::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bLeaving || !Station) return;
	Dt = FMath::Min(Dt, .25f);
	if (!Own()) { Leave(); return; }
	if (Me && !Mate(0)) { Leave(true); return; }                  // whoever led the game is gone
	if (Now == EPhase::Wave) Clock += Dt;
	Results -= Dt; Safe = FMath::Max(0.f, Safe - Dt);
	Keys(Dt);
	if (bLeaving) return;
	if (Hosts()) Lead(Dt); else { ZoneLeft = FMath::Max(0.f, ZoneLeft - Dt); if (Now == EPhase::Pick) Rest = FMath::Max(0.f, Rest - Dt); }
	Show(Dt);
	Burn(Dt);
	float Far = 0.f, Turned = 0.f;
	Score.bZone = Now == EPhase::Wave && ZoneWay(Far, Turned) && Far <= 0.f;
	if (const int64 Lost = Score.Tick(Dt, Now != EPhase::Wave)) { Play(TEXT("Lost"), .45f); Note = { FString::Printf(TEXT("CHAIN OVER: %s POINTS LOST"), *Comma(Lost)), TEXT(""), 2.f, -1 }; }
	if (Over > 0.f && (Over -= Dt) <= 0.f) { Over = 0.f; Spec(); }
	Spinning(Dt);
	if (Bleed > 0.f && Now == EPhase::Wave && Own()->Lying() && !bOut && (Bleed -= Dt) <= 0.f) { bOut = true; ToldSum = 0.f; Big = { TEXT("OUT FOR THIS WAVE"), TEXT("YOU ARE BACK WHEN IT IS CLEAR"), 3.5f, -1 }; }
	if (GetReady > 0.f && (GetReady -= Dt) <= 0.f) { Cards.Reset(); Big = { TEXT("GET READY"), FString::Printf(TEXT("WAVE %d"), Wave + 1), 2.4f, 0 }; }
	if (Chosen >= 0 && Cards.Num() && (CardsGone -= Dt) <= 0.f) { Cards.Reset(); Chosen = -1; }
	Around(Dt);
	Torch(Dt);
	for (FLine* L : { &Big, &Note, &Streak }) L->Left = FMath::Max(0.f, L->Left - Dt);
	for (FWord& W : Words) W.T += Dt;
	for (FVector2f& A : Arcs) A.Y += Dt;
	Arcs.RemoveAll([](const FVector2f& A) { return A.Y > 1.3f; });
	if ((ToldSum -= Dt) <= 0.f) { ToldSum = 1.f; Send(TEXT("lsum"), { static_cast<float>(Score.All()), static_cast<float>(Score.Kills), bOut ? 1.f : 0.f }); }
}
