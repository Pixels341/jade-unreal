#include "JadeRace.h"
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeOutfits.h"
#include "JadeTrack.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
	TWeakObjectPtr<AJadeRace> Running;
	/** Whoever is not played races too; after them come people who look like them, in other clothes. */
	struct FName1 { const TCHAR* Name; int32 Person; };
	constexpr FName1 People[] = { { TEXT("Jade"), 0 }, { TEXT("D"), 1 }, { TEXT("Pixels"), 2 }, { TEXT("Robin"), 3 }, { TEXT("Nova"), 2 }, { TEXT("Rio"), 1 }, { TEXT("Kit"), 0 }, { TEXT("Max"), 1 }, { TEXT("Ivy"), 3 }, { TEXT("Skye"), 0 }, { TEXT("Theo"), 1 } };
	constexpr int32 Names = static_cast<int32>(UE_ARRAY_COUNT(People)), Paints = 8;
	constexpr float Gravity = 9.81f;
	const FCarSpec& Spec(int32 Kind) { return JadeCars::All()[FMath::Clamp(Kind, 0, JadeCars::All().Num() - 1)]; }
	/** What a car can do in a bend and under its brakes, in m/s². */
	float Sideways(const FCarSpec& S) { return S.Grip * 1.217f * Gravity * .80f; }
	float Stopping(const FCarSpec& S) { return FMath::Square(26.82f) / (2.f * S.StopFeet * .3048f); }
}

// ---------------------------------------------------------------- the rules
void FJadeRules::Clean()
{
	const auto Of = [](int32& V, TConstArrayView<int32> Choice, int32 Usual) { if (!Choice.Contains(V)) V = Usual; };
	Of(Laps, LapChoice, 3); Of(Crew, CrewChoice, 5);
	Level = FMath::Clamp(Level, 0, 2); Seed = FMath::Clamp(Seed, 1, 1000000);
}
void FJadeRules::Read()
{
	GConfig->GetInt(TEXT("Jade"), TEXT("RaceLaps"), Laps, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("Jade"), TEXT("RaceCrew"), Crew, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("Jade"), TEXT("RaceLevel"), Level, GGameUserSettingsIni);
	GConfig->GetBool(TEXT("Jade"), TEXT("RaceNight"), bNight, GGameUserSettingsIni);
	Clean();
}
void FJadeRules::Write() const
{
	GConfig->SetInt(TEXT("Jade"), TEXT("RaceLaps"), Laps, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("Jade"), TEXT("RaceCrew"), Crew, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("Jade"), TEXT("RaceLevel"), Level, GGameUserSettingsIni);
	GConfig->SetBool(TEXT("Jade"), TEXT("RaceNight"), bNight, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

TArray<int32> AJadeRace::Cars() { TArray<int32> Out; for (int32 I = 0; I < JadeCars::All().Num(); ++I) if (JadeCars::All()[I].Sort == 0) Out.Add(I); return Out; }
int32 AJadeRace::Chosen()
{
	FString Id;
	GConfig->GetString(TEXT("Jade"), TEXT("RaceCar"), Id, GGameUserSettingsIni);
	for (const int32 I : Cars()) if (Id == JadeCars::All()[I].Id) return I;
	return 0;
}
void AJadeRace::Choose(int32 Kind) { GConfig->SetString(TEXT("Jade"), TEXT("RaceCar"), Spec(Kind).Id, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
float AJadeRace::Record(int32 Kind) { float T = 0.f; GConfig->GetFloat(TEXT("Jade"), *(FString(TEXT("RaceBest_")) + Spec(Kind).Id), T, GGameUserSettingsIni); return T; }
FString AJadeRace::Watch(float S) { S = FMath::Max(0.f, S); const int32 M = FMath::FloorToInt(S / 60.f); return FString::Printf(TEXT("%d:%05.2f"), M, S - 60.f * M); }

// ---------------------------------------------------------------- there and back
AJadeRace* AJadeRace::Of(const UWorld* World) { return Running.IsValid() && Running->GetWorld() == World && !Running->bLeaving ? Running.Get() : nullptr; }

AJadeRace::AJadeRace()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

const FJadeCourse& AJadeRace::Course() const { static const FJadeCourse None; return Track ? Track->Course : None; }
AJadeRace::FRacer* AJadeRace::My() { return All.FindByPredicate([this](const FRacer& R) { return R.Seat == Me; }); }
const AJadeRace::FRacer* AJadeRace::Mine() const { return All.FindByPredicate([this](const FRacer& R) { return R.Seat == Me; }); }
bool AJadeRace::Thinks() const { const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>(); return !L || !L->Together() || L->Hosting(); }
void AJadeRace::Tell(const TCHAR* What, const TArray<float>& N, int32 To) const { if (UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) L->Tell(What, N, To); }

AJadeRace* AJadeRace::Open(UWorld& World, const FJadeRules& InRules, const TArray<float>& Told)
{
	if (AJadeRace* Is = Of(&World)) { if (Told.Num()) { Is->Take(Told); Is->Grid(); Is->Tell(TEXT("rready"), {}, 0); } return Is; }
	const UJadeLink* L = World.GetSubsystem<UJadeLink>();
	AJadeCharacter* P = L ? L->Own() : nullptr;
	if (!P) return nullptr;
	if (Cast<AJadeCar>(World.GetFirstPlayerController()->GetPawn())) P->GetOut();
	AJadeRace* R = World.SpawnActorDeferred<AJadeRace>(StaticClass(), FTransform::Identity);
	if (!R) return nullptr;
	R->Rules = InRules; R->Rules.Clean();
	R->Player = P; R->Home = P->GetActorLocation(); R->HomeYaw = P->GetActorRotation().Yaw;
	R->Me = L->Together() ? L->Seat() : 0;
	if (Told.Num()) R->Take(Told);
	Running = R;
	R->FinishSpawning(FTransform::Identity);
	return R;
}

void AJadeRace::BeginPlay()
{
	Super::BeginPlay();
	Track = GetWorld()->SpawnActor<AJadeTrack>(AJadeTrack::StaticClass(), FTransform(FJadeCourse::Origin));
	if (!Track || Track->Course.Num() < 100) { UE_LOG(LogTemp, Error, TEXT("Jade: there is no race track")); Leave(); return; }
	if (Crew.IsEmpty() && Thinks()) Lineup();
	Track->Night(Rules.bNight);
	Build();
	Grid();
	if (Thinks()) Tell(TEXT("race"), Tale()); else Tell(TEXT("rready"), {}, 0);
}

void AJadeRace::EndPlay(const EEndPlayReason::Type Why)
{
	if (Running == this) Running.Reset();
	Super::EndPlay(Why);
}

void AJadeRace::Leave(bool bTold)
{
	if (bLeaving) return;
	if (!bTold) Tell(TEXT("rbye"));
	bLeaving = true;
	if (AJadeCharacter* P = Own())
	{
		P->GetOut();
		P->SetActorLocationAndRotation(Home + FVector(0., 0., 4.), FRotator(0.f, HomeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* PC = Cast<APlayerController>(P->GetController())) PC->SetControlRotation(FRotator(-6.f, HomeYaw, 0.f));
	}
	for (const TWeakObjectPtr<AActor>& A : Lent) if (A.IsValid()) { if (AJadeCharacter* B = Cast<AJadeCharacter>(A.Get())) B->Vanish(); else A->Destroy(); }
	if (Track) Track->Destroy();
	Destroy();
}

// ---------------------------------------------------------------- who drives
/** The computer drivers: first those whom nobody plays. */
void AJadeRace::Lineup()
{
	FRandomStream Dice(Rules.Seed * 7919 + 17);
	const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>();
	TSet<int32> Played;
	if (const AJadeCharacter* P = Own()) Played.Add(P->Person());
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* P = L && L->Together() ? L->Other(I) : nullptr) Played.Add(P->Person());
	TArray<int32> Who, Kinds = Cars(), Colours;
	for (int32 I = 0; I < Names; ++I) if (I > 3 || !Played.Contains(I)) Who.Add(I);
	for (int32 I = 0; I < Paints; ++I) Colours.Add(I);
	const auto Mix = [&Dice](TArray<int32>& A) { for (int32 I = A.Num() - 1; I > 0; --I) A.Swap(I, Dice.RandRange(0, I)); };
	Mix(Kinds); Mix(Colours);
	Crew.Reset();
	for (int32 K = 0; K < FMath::Min(Rules.Crew, Who.Num()); ++K)
	{
		FCrew& C = Crew.AddDefaulted_GetRef();
		C.Name = Who[K]; C.Person = People[Who[K]].Person; C.Kind = Kinds[K % Kinds.Num()]; C.Colour = Colours[K % Colours.Num()];
		C.Outfit = Who[K] < 4 ? 0 : Dice.RandRange(1, FMath::Max(1, JadeOutfits::Of(C.Person).Num() - 1));
		C.Talent = FMath::Clamp(1.f - K * .15f + (Dice.FRand() - .5f) * .2f, 0.f, 1.f);
	}
}

TArray<float> AJadeRace::Tale() const
{
	const auto F = [](int32 V) { return static_cast<float>(V); };
	TArray<float> N = { F(Rules.Laps), F(Rules.Crew), F(Rules.Level), Rules.bNight ? 1.f : 0.f, F(Rules.Seed) };
	for (const FCrew& C : Crew) N.Append({ F(C.Name), F(C.Person), F(C.Outfit), F(C.Kind), F(C.Colour), C.Talent });
	return N;
}

/** What whoever hosts has said about the race. */
void AJadeRace::Take(const TArray<float>& N)
{
	if (N.Num() < 5) return;
	const auto I = [&N](int32 K) { return FMath::RoundToInt(FMath::Clamp(N[K], -1e6f, 1e6f)); };
	Rules.Laps = I(0); Rules.Crew = I(1); Rules.Level = I(2); Rules.bNight = N[3] > .5f; Rules.Seed = I(4);
	Rules.Clean();
	TArray<FCrew> New;
	for (int32 K = 5; K + 5 < N.Num() && New.Num() < 7; K += 6)
	{
		FCrew& C = New.AddDefaulted_GetRef();
		C.Name = FMath::Clamp(I(K), 0, Names - 1); C.Person = FMath::Clamp(I(K + 1), 0, 3); C.Outfit = FMath::Clamp(I(K + 2), 0, JadeOutfits::Of(C.Person).Num() - 1);
		C.Kind = Cars().Contains(I(K + 3)) ? I(K + 3) : 0; C.Colour = FMath::Clamp(I(K + 4), 0, 20); C.Talent = FMath::Clamp(N[K + 5], 0.f, 1.f);
	}
	const bool bSame = New == Crew;
	Crew = MoveTemp(New);
	if (!Track) return;
	Track->Night(Rules.bNight);
	if (!bSame) Build();
}

/** The cars and their drivers. */
void AJadeRace::Build()
{
	AJadeCharacter* P = Own();
	if (!P || !Track) return;
	P->GetOut();
	for (const TWeakObjectPtr<AActor>& A : Lent) if (A.IsValid()) { if (AJadeCharacter* B = Cast<AJadeCharacter>(A.Get())) B->Vanish(); else A->Destroy(); }
	Lent.Reset(); All.Reset();
	UWorld& W = *GetWorld();
	const FJadeCourse& C = Track->Course;
	const auto Place = [&C](int32 Slot, float& Yaw) { double Left = 0., Turn = 0.; const double I = C.Slot(Slot, Left); const FVector2D At = C.At(I, Left, &Turn); Yaw = static_cast<float>(FMath::RadiansToDegrees(Turn)); return FJadeCourse::World(At, C.High(I)); };
	const int32 Kind = Chosen();
	const FCarSpec& Best = Spec(Kind);
	float Yaw = 0.f;
	for (int32 K = 0; K < Crew.Num(); ++K)
	{
		const FCrew& Q = Crew[K];
		const FVector At = Place(K, Yaw);
		AJadeCar* Car = AJadeCar::Lend(W, (5 + K) * 16 + Q.Kind, At, Yaw);
		if (!Car) continue;
		Car->Match(Best, .8f); Car->Paint(Q.Colour);
		Car->Runs(Thinks() ? AJadeCar::ERun::Thinks : AJadeCar::ERun::Follows);
		AJadeCharacter* Body = W.SpawnActorDeferred<AJadeCharacter>(AJadeCharacter::StaticClass(), FTransform(At + FVector(0., 0., 200.)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Body)
		{
			Body->bGuest = true;
			Body->FinishSpawning(Body->GetActorTransform());
			Body->Become(Q.Person); Body->Wear(Q.Outfit); Body->Ride(Car);
			Lent.Add(Body);
		}
		Lent.Add(Car);
		FRacer& R = All.AddDefaulted_GetRef();
		R.Name = People[Q.Name].Name; R.Crew = K; R.Car = Car; R.Body = Body; R.Talent = Q.Talent; R.bHere = true;
	}
	const FVector At = Place(Crew.Num() + Me, Yaw);
	AJadeCar* Car = AJadeCar::Lend(W, (1 + Me) * 16 + Kind, At, Yaw);
	if (!Car) return;
	const AJadeCar* Real = AJadeCar::Find(&W, Kind);            // the paint that this player's own one has
	if (Real) Car->Paint(Real->Painted());
	Lent.Add(Car);
	P->SetActorLocation(At + FVector(0., 0., 150.), false, nullptr, ETeleportType::TeleportPhysics);
	P->GetIn(Car);
	FRacer& R = All.AddDefaulted_GetRef();
	R.Name = JadeMoves::Bodies[FMath::Max(P->Person(), 0)].Name; R.Seat = Me; R.Car = Car; R.Body = P; R.bHere = true;
}

/** Everybody to their box. */
void AJadeRace::Grid()
{
	if (!Track) return;
	const FJadeCourse& C = Track->Course;
	All.RemoveAll([this](const FRacer& R) { return R.Seat >= 0 && R.Seat != Me; });
	for (FRacer& R : All)
	{
		double Left = 0., Turn = 0.;
		const double I = C.Slot(R.Crew >= 0 ? R.Crew : Crew.Num() + Me, Left);
		const FVector2D At = C.At(I, Left, &Turn);
		if (AJadeCar* Car = R.Car.Get())
		{
			Car->Put(FJadeCourse::World(At, C.High(I)), static_cast<float>(FMath::RadiansToDegrees(Turn)));
			Car->Lights(Rules.bNight);
			const FCarSpec& S = Car->Spec();
			R.Pilot.Begin(C, R.Crew >= 0 ? Rules.Level : 1, R.Crew >= 0 ? R.Talent : .9f, R.Crew + 2 + Rules.Seed % 5, Sideways(S), Stopping(S), S.Top / 100.f);
		}
		R.Lap.Reset(C, At); R.Pilot.Lap = R.Lap;
		R.Done = -1.f; R.Times.Reset(); R.Net = FJadeState(); R.Age = 0.f;
	}
	Now = EPhase::Wait; Time = Clock = After = Starts = Patience = 0.f; Lit = 0; bFresh = false;
	FRandomStream Dice(Rules.Seed + 5);
	Hold = .5f + 1.1f * Dice.FRand();
	for (bool& B : bReady) B = false;
	Track->Signal(0); Track->Cheer = .4f;
	Say(TEXT("Get ready"), 1.6f);
	Friends();
}

/** The other players' cars, as soon as they stand at the track. */
void AJadeRace::Friends()
{
	const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>();
	for (int32 S = 0; S < UJadeLink::Seats; ++S)
	{
		if (S == Me) continue;
		AJadeCharacter* P = L && L->Together() ? L->Other(S) : nullptr;
		AJadeCar* Car = P ? P->Riding() : nullptr;
		if (Car && Car->Extra != S + 1) Car = nullptr;
		FRacer* R = All.FindByPredicate([S](const FRacer& Q) { return Q.Seat == S; });
		if (!R)
		{
			if (!Car) continue;
			R = &All.AddDefaulted_GetRef();
			R->Seat = S;
			R->Lap.Reset(Track->Course, FJadeCourse::Flat(Car->GetActorLocation()));
		}
		R->bHere = Car != nullptr;
		if (!Car) continue;
		if (R->Car != Car) { R->Car = Car; }
		R->Body = P; R->Name = JadeMoves::Bodies[FMath::Max(P->Person(), 0)].Name;
	}
	All.RemoveAll([](const FRacer& R) { return R.Seat >= 0 && !R.bHere && R.Done < 0.f; });
}

// ---------------------------------------------------------------- how it goes
void AJadeRace::Go() { if (Now != EPhase::Wait) return; Now = EPhase::Lights; Starts = 0.f; }

/** One red light after the other; when they go out the race is on. */
void AJadeRace::Lights(float Dt)
{
	Starts += Dt;
	const float T = Starts - .9f;
	const int32 N = FMath::Clamp(FMath::FloorToInt(T / .85f) + 1, 0, 5);
	if (N > Lit) { Lit = N; Track->Signal(N); Play(TEXT("Beep"), .6f); }
	if (T < 4.f * .85f + .5f + Hold) return;
	Now = EPhase::Run; Clock = 0.f;
	Track->Signal(0); Track->Cheer = 1.f;
	Say(TEXT("GO!"), 1.1f, 1); Play(TEXT("Go"), .7f);
}

void AJadeRace::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Track || bLeaving || !Own()) return;
	Dt = FMath::Min(Dt, .1f);
	Time += Dt; WordLeft = FMath::Max(0.f, WordLeft - Dt); NextThud = FMath::Max(0.f, NextThud - Dt);
	const FJadeCourse& C = Track->Course;
	const bool bThink = Thinks();
	if (bThink && !bThought) for (FRacer& R : All) if (R.Crew >= 0 && R.Car.IsValid()) R.Car->Runs(AJadeCar::ERun::Thinks);     // whoever thought for them is gone
	bThought = bThink;
	Friends();
	if (Now == EPhase::Wait && bThink)
	{
		const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>();
		bool bAll = true;
		for (int32 S = 1; S < UJadeLink::Seats; ++S) if (L && L->Together() && L->Other(S) && !bReady[S]) bAll = false;
		Patience += Dt;
		if (!bAll && Time > 2.f) Say(TEXT("Waiting for the others"), .3f);
		if ((bAll && Time > 1.f) || Patience > 45.f) { Tell(TEXT("rgo")); Go(); }
	}
	if (Now == EPhase::Lights) Lights(Dt);
	const bool bMoving = Now == EPhase::Run || Now == EPhase::Done;
	if (bMoving) Clock += Dt;

	// where everybody is
	TArray<FJadePilot::FOther> Cars1;
	double Lead = -1e9;
	for (FRacer& R : All)
	{
		const AJadeCar* Car = R.Car.Get();
		if (Car)
		{
			R.Lap.Tick(C, FJadeCourse::Flat(Car->GetActorLocation()), FVector2D(Car->GetVelocity()) / 100., FVector2D(Car->GetActorForwardVector()).GetSafeNormal(), Dt);
			if (R.Seat >= 0 && R.Done < 0.f) Lead = FMath::Max(Lead, R.Lap.Run);
		}
		Cars1.Add({ Car ? R.Lap.Run : -1e6, R.Lap.Left, R.Lap.Along, Car ? Car->Spec().HalfLong / 100.f : 2.f });
		if (bMoving) Count(R);
	}
	for (int32 I = 0; I < All.Num(); ++I)
	{
		FRacer& R = All[I];
		AJadeCar* Car = R.Car.Get();
		if (!Car || (R.Crew < 0 && R.Seat != Me)) continue;
		if (R.Crew >= 0 && !bThink) { if (R.Net.Count) { R.Age += Dt; Car->Follow(R.Net, R.Age, Dt); } continue; }
		if (R.Crew >= 0 || bAuto)
		{
			if (R.Crew < 0) Car->Runs(AJadeCar::ERun::Thinks);
			FJadePilot::FOrder O;
			if (bMoving)
			{
				TArray<FJadePilot::FOther> Rest = Cars1;
				Rest.RemoveAt(I);
				const FCarSpec& S = Car->Spec();
				R.Pilot.Lap = R.Lap;
				O = R.Pilot.Think(C, Dt, { FJadeCourse::Flat(Car->GetActorLocation()), FVector2D(Car->GetActorForwardVector()).GetSafeNormal(), static_cast<float>(FVector::DotProduct(Car->GetVelocity(), Car->GetActorForwardVector()) / 100.), S.HalfLong / 100.f, S.HalfBase * 2.f / 100.f, S.Lock * 1.03f, Sideways(S) }, Rest, R.Crew >= 0 && Lead > -1e8 ? (Lead - R.Lap.Run) * C.Step : 0.);
				if (R.Done >= 0.f) O.Drive = R.Lap.Along > 13.f ? -.35f : FMath::Min(O.Drive, .4f);
				if (R.Pilot.Lost()) { double Turn = 0.; const FVector2D At = C.At(R.Lap.I, C.Line(R.Lap.I), &Turn); Car->Put(FJadeCourse::World(At, C.High(R.Lap.I)), static_cast<float>(FMath::RadiansToDegrees(Turn))); R.Pilot.Saved(); }
			}
			Car->Command(O.Drive, O.Steer);
		}
		if (const float Hard = Car->Fence(C, R.Lap.I); Hard > 260.f && R.Seat == Me && NextThud <= 0.f) { NextThud = .35f; Play(TEXT("Blow"), FMath::Clamp(Hard / 1400.f, .15f, 1.f)); }
	}
	if (Now == EPhase::Run) Track->Cheer = FMath::FInterpTo(Track->Cheer, .6f, Dt, .4f);
	if (const FRacer* R = Mine(); R && Now == EPhase::Run && R->Lap.Wrong > 1.2f && WordLeft < .3f) Say(TEXT("Wrong way"), .5f, -1);
	if (Now == EPhase::Done) After += Dt;
}

/** Laps and finishes. */
void AJadeRace::Count(FRacer& R)
{
	if (R.Done >= 0.f) return;
	const int32 N = R.Lap.Laps(Track->Course);
	if (N <= R.Times.Num()) return;
	float Before = 0.f;
	for (const float T : R.Times) Before += T;
	const float T = Clock - Before;
	R.Times.Add(T);
	const bool bLast = N >= Rules.Laps;
	if (R.Seat == Me)
	{
		const AJadeCar* Car = R.Car.Get();
		const int32 Kind = Car ? Car->Number() & 15 : 0;
		const float Old = Record(Kind);
		bFresh = Old <= 0.f || T < Old;
		if (bFresh && !bAuto) { GConfig->SetFloat(TEXT("Jade"), *(FString(TEXT("RaceBest_")) + Spec(Kind).Id), T, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
		if (!bLast) Say(N == Rules.Laps - 1 ? TEXT("Last lap      ") + Watch(T) : Watch(T) + (bFresh && Old > 0.f ? TEXT("      Best lap yet") : TEXT("")), 2.4f, bFresh ? 1 : 0);
	}
	if (!bLast) return;
	if (R.Seat == Me) { R.Done = Clock; Finished(); }
	else if (R.Crew >= 0 && Thinks()) { R.Done = Clock; Tell(TEXT("rend"), { static_cast<float>(R.Crew), R.Done, R.Best() }); }
}

void AJadeRace::Finished()
{
	const FRacer* R = Mine();
	Now = EPhase::Done; After = 0.f;
	const int32 Place = Order().IndexOfByKey(R) + 1;
	Tell(TEXT("rdone"), { R->Done, R->Best() });
	const TCHAR* Tail = Place % 10 == 1 && Place != 11 ? TEXT("st") : Place % 10 == 2 && Place != 12 ? TEXT("nd") : Place % 10 == 3 && Place != 13 ? TEXT("rd") : TEXT("th");
	Say(All.Num() == 1 ? Watch(R->Done) : Place == 1 ? FString(TEXT("You won!")) : FString::Printf(TEXT("You finished %d%s"), Place, Tail), 4.f, Place == 1 ? 1 : 0);
	Play(TEXT("Go"), .6f);
	Track->Cheer = 1.f;
}

TArray<const AJadeRace::FRacer*> AJadeRace::Order() const
{
	TArray<const FRacer*> Out;
	for (const FRacer& R : All) Out.Add(&R);
	Out.StableSort([](const FRacer& A, const FRacer& B) { return A.Done >= 0.f && B.Done >= 0.f ? A.Done < B.Done : A.Done >= 0.f ? true : B.Done >= 0.f ? false : A.Lap.Run > B.Lap.Run; });
	return Out;
}

void AJadeRace::Again()
{
	if (!Thinks() || !Track) return;
	Rules.Seed = (Rules.Seed * 31 + 7) % 1000000 + 1;
	Grid();
	Tell(TEXT("race"), Tale());
}

void AJadeRace::Rescue()
{
	FRacer* R = My();
	if (!R || Held() || !R->Car.IsValid()) return;
	const FJadeCourse& C = Track->Course;
	double Turn = 0.;
	const FVector2D At = C.At(R->Lap.I, FMath::Clamp(R->Lap.Left, -4., 4.), &Turn);
	R->Car->Put(FJadeCourse::World(At, C.High(R->Lap.I)), static_cast<float>(FMath::RadiansToDegrees(Turn)));
	R->Lap.Wrong = 0.f;
}

void AJadeRace::Play(const TCHAR* Name, float Loud)
{
	TObjectPtr<USoundBase>* S = Sounds.Find(Name);
	if (!S) S = &Sounds.Add(Name, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name)));
	if (*S) UGameplayStatics::PlaySound2D(this, *S, Loud);
}

// ---------------------------------------------------------------- the other players
void AJadeRace::Hear(int32 From, const FString& What, const TArray<float>& N)
{
	if (What == TEXT("rready")) { if (From > 0 && From < UJadeLink::Seats) bReady[From] = true; }
	else if (What == TEXT("rgo")) { if (!From) Go(); }
	else if (What == TEXT("rend") && !From && N.Num() == 3)
	{
		if (FRacer* R = All.FindByPredicate([&N](const FRacer& Q) { return Q.Crew == FMath::RoundToInt(N[0]); })) { R->Done = FMath::Clamp(N[1], 0.f, 1e5f); }
	}
	else if (What == TEXT("rdone") && N.Num() == 2)
	{
		FRacer* R = All.FindByPredicate([From](const FRacer& Q) { return Q.Seat == From; });
		if (!R || R->Done >= 0.f) return;
		R->Done = FMath::Clamp(N[0], 0.f, 1e5f);
		if (Now == EPhase::Run && WordLeft < .5f) Say(R->Name + TEXT(" has finished"), 2.f);
	}
	else if (What == TEXT("rbye")) { if (!From) Leave(true); else All.RemoveAll([From](const FRacer& Q) { return Q.Seat == From; }); }
}

/** Where the computer drivers are, for everybody who only watches them. */
void AJadeRace::TellCars(FArchive& Ar)
{
	uint8 Many = 0;
	for (const FRacer& R : All) Many += R.Crew >= 0 && R.Car.IsValid();
	Ar << Many;
	for (const FRacer& R : All) if (R.Crew >= 0 && R.Car.IsValid())
	{
		FJadeState S;
		R.Car->Shown(S, false);
		uint8 K = static_cast<uint8>(R.Crew);
		Ar << K << S.CarAt << S.CarSpeed << S.CarTurn << S.Gas << S.Steer << S.CarFlags;
	}
}

void AJadeRace::HearCars(FArchive& Ar)
{
	uint8 Many = 0;
	Ar << Many;
	for (int32 I = 0; I < Many && I < 7 && !Ar.IsError(); ++I)
	{
		uint8 K = 0;
		FJadeState S;
		Ar << K << S.CarAt << S.CarSpeed << S.CarTurn << S.Gas << S.Steer << S.CarFlags;
		if (Ar.IsError() || S.CarAt.ContainsNaN() || S.CarSpeed.ContainsNaN() || S.CarTurn.ContainsNaN() || S.CarAt.GetAbsMax() > 1e7f || S.CarSpeed.GetAbsMax() > 1e5f) return;
		if (FRacer* R = All.FindByPredicate([K](const FRacer& Q) { return Q.Crew == K; })) { S.Count = 1; S.Colour = R->Car.IsValid() ? static_cast<uint8>(R->Car->Painted()) : 0; R->Net = S; R->Age = 0.f; }
	}
}

FString AJadeRace::Note() const
{
	FString Out = FString::Printf(TEXT("race phase %d, clock %.1f, %d racers:"), static_cast<int32>(Now), Clock, All.Num());
	for (const FRacer* R : Order()) Out += FString::Printf(TEXT(" [%s %s lap %d at %.0f left %.1f, %.0f mph%s]"), *R->Name, R->Car.IsValid() ? R->Car->Spec().Name : TEXT("-"), R->Lap.Laps(Course()) + 1, R->Lap.I, R->Lap.Left, R->Lap.Along * 2.237f, R->Done >= 0.f ? *(TEXT(", done in ") + Watch(R->Done)) : R->Times.Num() ? *(TEXT(", best ") + Watch(R->Best())) : TEXT(""));
	return Out;
}
