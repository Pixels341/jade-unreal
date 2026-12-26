#include "JadeTennis.h"
#include "JadeBattle.h"
#include "JadeCar.h"
#include "JadeCharacter.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeLast.h"
#include "JadeOutfits.h"
#include "JadeRace.h"
#include "JadeStrokes.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	TWeakObjectPtr<AJadeTennis> Playing;
	constexpr double TossUp = .36, SwingTime = .18, Flick = 2.6;
	const FLinearColor White(1.f, 1.f, 1.f, 1.f), Lime(.67f, .85f, .045f, 1.f), Good1(.27f, 1.f, .33f, 1.f), Bad1(1.f, .34f, .25f, 1.f), Gold(1.f, .76f, .19f, 1.f);
	double Flat(const FVector& A, const FVector& B) { return FMath::Sqrt(FMath::Square(A.X - B.X) + FMath::Square(A.Z - B.Z)); }
	/** Directions on the court are told like in the browser game: 0 looks along +Z, a quarter turn along +X. */
	float Yaw(double Face) { return static_cast<float>(90. - FMath::RadiansToDegrees(Face)); }
	EJadeStroke Sliced(EJadeStroke Kind) { return Kind == EJadeStroke::Fore ? EJadeStroke::ForeSlice : Kind == EJadeStroke::Back ? EJadeStroke::BackSlice : Kind; }
	const TCHAR* SeatName(const UJadeLink* L, int32 Seat) { const AJadeCharacter* B = L && Seat >= 0 ? L->Other(Seat) : nullptr; return B ? JadeMoves::Bodies[FMath::Max(B->Person(), 0)].Name : TEXT("The other player"); }
	AJadeCharacter* Own(const UWorld& World) { const UJadeLink* L = World.GetSubsystem<UJadeLink>(); return L ? L->Own() : nullptr; }
}

const FJadeForce AJadeTennis::Forces[3] = {
	{ TEXT("Easy"), TEXT("slow and friendly"), 2.6, .42, .055, .40, .22, .15, .3, .35 },
	{ TEXT("Normal"), TEXT("runs well and aims"), 3.0, .34, .040, .66, .50, .50, .7, .5 },
	{ TEXT("Strong"), TEXT("fast, hard and near the lines"), 3.7, .26, .026, .92, .80, .85, .95, .75 } };
AJadeTennis::FAsk AJadeTennis::Asked, AJadeTennis::Asking;

void FJadeMatch::Read() { GConfig->GetInt(TEXT("Jade"), TEXT("TennisLength"), Length, GGameUserSettingsIni); GConfig->GetInt(TEXT("Jade"), TEXT("TennisLevel"), Level, GGameUserSettingsIni); Length = FMath::Clamp(Length, 0, 2); Level = FMath::Clamp(Level, 0, 2); }
void FJadeMatch::Write() const { GConfig->SetInt(TEXT("Jade"), TEXT("TennisLength"), Length, GGameUserSettingsIni); GConfig->SetInt(TEXT("Jade"), TEXT("TennisLevel"), Level, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }

AJadeTennis* AJadeTennis::Of(const UWorld* World) { AJadeTennis* T = Playing.Get(); return T && T->GetWorld() == World && !T->bLeaving ? T : nullptr; }

AJadeTennis::AJadeTennis()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	const auto Mesh = [this](const TCHAR* Name) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetVisibility(false); return C; };
	Felt = Mesh(TEXT("Ball"));
	const TCHAR* const Names[] = { TEXT("Shadow"), TEXT("Ring"), TEXT("Goal"), TEXT("Spot") };
	for (int32 I = 0; I < 4; ++I) { Marks[I] = Mesh(Names[I]); Marks[I]->SetCastShadow(false); Marks[I]->TranslucencySortPriority = I; }
	for (int32 I = 0; I < 6; ++I)
	{
		UStaticMeshComponent* C = Mesh(*FString::Printf(TEXT("Plate%d"), I));
		C->SetCastShadow(false);
		Plates.Add(C);
	}
	for (int32 I = 0; I < 12; ++I)
	{
		UTextRenderComponent* T = CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("Text%d"), I));
		T->SetupAttachment(RootComponent);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetHorizontalAlignment(I % 3 ? EHTA_Center : EHTA_Left);
		T->SetWorldSize(I % 3 ? 35.f : 28.f);
		T->SetTextRenderColor(I % 3 == 2 ? FColor(214, 238, 60) : FColor(242, 240, 228));
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->SetCastShadow(false);
		T->SetText(FText::GetEmpty());
		Texts.Add(T);
	}
}

// ---------------------------------------------------------------- coming and going
AJadeTennis* AJadeTennis::Open(UWorld& World, const FJadeMatch& Match)
{
	AJadeCharacter* P = Own(World);
	const UJadeLink* L = World.GetSubsystem<UJadeLink>();
	if (!P || Of(&World) || AJadeRace::Of(&World) || AJadeLast::Of(&World) || AJadeBattle::Of(&World)) return nullptr;
	if (Match.Seat >= 0 && !(L && L->Other(Match.Seat))) return nullptr;
	if (P->Riding()) P->GetOut();
	AJadeTennis* T = World.SpawnActorDeferred<AJadeTennis>(StaticClass(), FTransform::Identity);
	if (!T) return nullptr;
	T->Is = Match; T->Is.Length = FMath::Clamp(Match.Length, 0, 2); T->Is.Level = FMath::Clamp(Match.Level, 0, 2); T->Is.Mine = Match.Mine ? 1 : 0;
	T->Player = P; T->Home = P->GetActorLocation(); T->HomeYaw = P->GetActorRotation().Yaw;
	Playing = T;
	T->FinishSpawning(FTransform::Identity);
	return T;
}

void AJadeTennis::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Sheet = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Mark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Jade/Materials/M_Mark.M_Mark"));
	Felt->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Tennis_ball.Tennis_ball")));
	const auto Painted = [&](UStaticMeshComponent* C, const FLinearColor& Color, float Inner, float Outer, float Alpha, float Soft)
	{
		C->SetStaticMesh(Sheet);
		UMaterialInstanceDynamic* D = Mark ? UMaterialInstanceDynamic::Create(Mark, this) : nullptr;
		if (!D) return D;
		D->SetVectorParameterValue(TEXT("Color"), Color); D->SetScalarParameterValue(TEXT("Inner"), Inner); D->SetScalarParameterValue(TEXT("Outer"), Outer); D->SetScalarParameterValue(TEXT("Alpha"), Alpha); D->SetScalarParameterValue(TEXT("Soft"), Soft);
		C->SetMaterial(0, D);
		return D;
	};
	Paints[0] = Painted(Marks[0], FLinearColor(.004f, .008f, .016f), -1.f, .9f, .42f, .10f);
	Paints[1] = Painted(Marks[1], Lime, .85f, .98f, .85f, 0.f);
	Paints[2] = Painted(Marks[2], White, .91f, .98f, .50f, 0.f);
	Paints[3] = Painted(Marks[3], White, .45f, .96f, .80f, 0.f);
	// the boards above both ends, on the side of the court: a dark plate, two rows, and a yellow spot for whoever serves
	for (int32 B = 0; B < 2; ++B)
	{
		const double S = B ? 1. : -1., Z = S * (JadeCourt::HalfLong - .12 - .078);
		const FRotator To(0.f, S < 0. ? 90.f : -90.f, 0.f);
		const auto At = [&](double Aside, double Up, double Before) { return JadeCourt::World(FVector(-S * Aside, JadeCourt::Fence + Up, Z - S * Before)); };
		Painted(Plates[B * 3], FLinearColor(.0052f, .0092f, .0103f), -1.f, 2.f, 1.f, 0.f);
		// a sheet lies flat; upright it looks to the net
		Plates[B * 3]->SetWorldTransform(FTransform(To.Quaternion() * FQuat(FVector::YAxisVector, UE_DOUBLE_HALF_PI), At(0., .69, 0.), FVector(1.06, 3.76, 1.)));
		Plates[B * 3]->SetVisibility(true);
		for (int32 R = 0; R < 2; ++R)
		{
			UStaticMeshComponent* Dot = Plates[B * 3 + 1 + R];
			Painted(Dot, Lime, -1.f, .96f, 1.f, 0.f);
			const double Up = R ? .44 : .94;
			Dot->SetWorldTransform(FTransform(To.Quaternion() * FQuat(FVector::YAxisVector, UE_DOUBLE_HALF_PI), At(-1.69, Up, .012), FVector(.14, .14, 1.)));
			const double Sides[] = { -1.54, .69, 1.39 };
			for (int32 C = 0; C < 3; ++C) Texts[(B * 2 + R) * 3 + C]->SetWorldLocationAndRotation(At(Sides[C], Up, .014), To);
		}
	}

	// the two of them
	UWorld& W = *GetWorld();
	const UJadeLink* L = W.GetSubsystem<UJadeLink>();
	AJadeCharacter* P = Player.Get();
	for (int32 I = 0; I < 2; ++I) { All[I].Index = I; All[I].Side = I ? 1 : -1; All[I].Kind = I == Is.Mine ? EKind::Me : Two() ? EKind::Them : EKind::Computer; }
	Me().Body = P; Me().Name = TEXT("You");
	FSomebody& O = All[1 - Is.Mine];
	if (Two()) { O.Body = L ? L->Other(Is.Seat) : nullptr; O.Name = SeatName(L, Is.Seat); }
	else
	{
		constexpr int32 People = static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Bodies));
		const int32 Who = (FMath::Max(P ? P->Person() : 0, 0) + FMath::RandRange(1, People - 1)) % People;
		AJadeCharacter* Body = W.SpawnActorDeferred<AJadeCharacter>(AJadeCharacter::StaticClass(), FTransform(JadeCourt::World(FVector(0., .9, O.Side * 12.))), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Body)
		{
			Body->bGuest = true;
			Body->FinishSpawning(Body->GetActorTransform());
			Body->Become(Who); Body->Wear(FMath::RandRange(0, JadeOutfits::Of(Who).Num() - 1));
			Body->PlayTennis(static_cast<uint8>(O.Index + 1), true);
			Body->AddTickPrerequisiteActor(this);
		}
		O.Body = Body; O.Name = JadeMoves::Bodies[Who].Name;
	}
	if (!P || !O.Body.IsValid()) { Leave(); return; }
	P->PlayTennis(static_cast<uint8>(Is.Mine + 1), true);
	P->AddTickPrerequisiteActor(this);
	Score.Start(Is.Length, Is.First);
	for (FSomebody& Q : All) { Q.P = Place(Q); Q.Face = Q.Side < 0 ? 0. : UE_DOUBLE_PI; if (Q.Kind != EKind::Them && Q.Body.IsValid()) { Q.Body->Stand(JadeCourt::World(Q.P), Yaw(Q.Face), FVector::ZeroVector); Q.Body->SetActorRotation(FRotator(0.f, Yaw(Q.Face), 0.f)); } }
	if (const APlayerController* PC = W.GetFirstPlayerController()) if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .7f, FLinearColor::Black);
	Next();
	Call(Serving() ? FString(TEXT("You serve")) : All[Score.Server].Name + TEXT(" serves"), Lime, true, .4);
}

void AJadeTennis::Leave(bool bTell)
{
	if (bLeaving) return;
	bLeaving = true;
	if (bTell && Two()) Tell(TEXT("ten_quit"));
	const FSomebody& O = All[1 - Is.Mine];
	if (!Two() && O.Body.IsValid()) O.Body->Destroy();
	if (AJadeCharacter* P = Player.Get())
	{
		P->RemoveTickPrerequisiteActor(this);
		P->PlayTennis(0);
		// whoever came from far away goes back there; whoever was here stays on the court
		if (!JadeCourt::Inside(Home, 2.)) P->SetActorLocationAndRotation(Home, FRotator(0.f, HomeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		else P->SetActorLocation(P->GetActorLocation() + FVector(0., 0., 3.), false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(0.f, P->GetActorRotation().Yaw, 0.f)); if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .5f, FLinearColor::Black); }
		P->Settle();
	}
	Destroy();
}
void AJadeTennis::EndPlay(const EEndPlayReason::Type Why) { if (Playing.Get() == this) Playing = nullptr; Super::EndPlay(Why); }

/** Where somebody waits for the next point. */
FVector AJadeTennis::Place(const FSomebody& P) const { return Score.Server == P.Index ? JadeShots::ServePlace(P.Side, Score.Even()) : JadeShots::WaitPlace(P.Side, Score.Even()); }
void AJadeTennis::Next() { Now = EPhase::Set; Hold = 0.; for (FSomebody& P : All) P.Clear(); Rally.bOver = true; Shown.Reset(); Debt = 0.; }
void AJadeTennis::Fresh(int32 First) { Is.First = First; Score.Start(Is.Length, First); Faults = 0; Next(); }
void AJadeTennis::Rematch()
{
	if (!Two()) { Fresh(1 - Score.First); return; }
	if (Is.Mine == 0) { const int32 First = 1 - Score.First; Tell(TEXT("ten_again"), { static_cast<float>(First) }); Fresh(First); }
	else { Tell(TEXT("ten_again"), { -1.f }); Call(TEXT("Asked for another match"), White, true); }
}

// ---------------------------------------------------------------- your keys
void AJadeTennis::Keys(APlayerController& PC, float Dt)
{
	const auto Hit = [&PC](std::initializer_list<FKey> Which) { for (const FKey& K : Which) if (PC.WasInputKeyJustPressed(K)) return true; return false; };
	if (Hit({ EKeys::V, EKeys::Gamepad_Special_Left })) View = 1 - View;
	if (Hit({ EKeys::E }))
	{
		if (Now == EPhase::Over || Clock - AskedOut < 3.) { Leave(); return; }
		AskedOut = Clock; Call(TEXT("Press E again to leave the match"), White, true);
	}
	if (Hit({ EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_FaceButton_Bottom })) Press(EJadeHow::Drive);
	else if (Hit({ EKeys::RightMouseButton, EKeys::R, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_FaceButton_Top })) Press(EJadeHow::Lob);
	else if (Hit({ EKeys::Q, EKeys::Gamepad_FaceButton_Left })) Press(EJadeHow::Slice);
	// a quick move of the mouse is a swing too: sideways a drive, up a lob, down a slice; the faster, the harder
	float MX = 0.f, MY = 0.f;
	PC.GetInputMouseDelta(MX, MY);
	Moves.Add({ Clock, FVector2D(MX, MY) / .07 });
	while (Moves.Num() && Clock - Moves[0].T > .060) Moves.RemoveAt(0);
	FVector2D D = FVector2D::ZeroVector;
	for (const FMouse& M : Moves) D += M.D;
	const double Fast = D.Size() / 60.;
	if (Fast < .8) bCalm = true;
	if (Fast < Flick || !bCalm || Clock - Flicked < .35) return;
	bCalm = false; Flicked = Clock; Moves.Reset();
	Press(FMath::Abs(D.Y) > FMath::Abs(D.X) * 1.5 ? (D.Y > 0. ? EJadeHow::Lob : EJadeHow::Slice) : EJadeHow::Drive, FMath::Clamp((Fast - Flick) / 4.5 + .35, 0., 1.), true);
}

void AJadeTennis::Press(EJadeHow How, double Force1, bool bFlick)
{
	FSomebody& P = Me();
	if (Now == EPhase::Over) { if (How == EJadeHow::Drive && !bFlick && Clock - Ended > 1.2) Rematch(); return; }
	if (Score.Server == P.Index && Now == EPhase::Ready && !P.bToss) { if (!bFlick || How == EJadeHow::Lob) { P.bToss = true; P.bFree = false; P.TossT = P.TossF = 0.; Now = EPhase::Toss; } return; }
	if (Score.Server == P.Index && Now == EPhase::Toss)
	{
		if (!P.bToss || !P.bFree || P.bHit) return;
		const double Off = P.TossF + SwingTime - P.Best;                    // hit early it goes left, late right
		MeetServe(P, FMath::Clamp(Off / .10, -1., 1.), FMath::Clamp(1. - FMath::Abs(Off) / .20, .15, 1.) * (.8 + .2 * Force1), 1.);
		return;
	}
	if (Now == EPhase::Rally && Rally.By != P.Index && !Rally.bOver && !P.bHit && Clock >= P.Again) Swing(P, How, Force1);
}

/** Your swing at the coming ball starts now. Too early, too late or out of reach: it goes through the air, and you may try again in a moment. */
void AJadeTennis::Swing(FSomebody& P, EJadeHow How, double Force1)
{
	using namespace JadeShots;
	const bool bPlanned = P.bPlan && P.Plan.bAny;
	const double Left = bPlanned ? P.Due - Clock : 9., Off = JadeShots::Best - Left, T = FMath::Max(.07, Left - FMath::Clamp((Left - JadeShots::Best) * .25, 0., .05));
	FJadeWayPoint Q{ FVector::ZeroVector, 0., 9 };
	FVector2D S = FVector2D::ZeroVector;
	bool bGood = false;
	if (bPlanned && Off > -Early && Off < Late)
	{
		double Least = 1e9;
		for (const FJadeWayPoint& A : Way(Ball, T + .03, 2, Rally.Hops)) if (FMath::Abs(A.T - T) < Least) { Least = FMath::Abs(A.T - T); Q = A; }
		const double K = FMath::Min(1., Runs(P) * T / FMath::Max(1e-4, Flat(P.Plan.Spot, P.P)));
		S = Seen(Q.P, FMath::Lerp(P.P, P.Plan.Spot, K), P.Side);
		bGood = Q.Hops <= 1 && Within(S, Q.P.Y);
	}
	AJadeCharacter* Body = P.Body.Get();
	if (!bGood)
	{
		if (Body) Body->Play.Go(bPlanned ? P.Plan.Kind : EJadeStroke::Fore, .17f);
		P.bAt = false; P.Again = Clock + .50; Speed = 0;
		Shown = !bPlanned || Off <= 0. ? TEXT("Too early") : TEXT("Too late");
		Play(TEXT("Ten_swish"), .5, FVector(P.P.X, 1., P.P.Z));
		return;
	}
	const EJadeStroke Kind = For(S, Q.P.Y);
	const FJadeTimed M = Timed(Off, Kind, Force1);
	const double Stretch = FMath::Clamp(Strain(S, Q.P.Y, Kind) - .7, 0., 1.);
	P.Word = M.Word; P.bHit = true; P.Hit = FHit();
	P.Hit.In = T; P.Hit.Stroke = Kind; P.Hit.How = How; P.Hit.Side = M.Side; P.Hit.Deep = M.Deep; P.Hit.Power = M.Power * (1. - .3 * Stretch); P.Hit.Good = M.Good - .3 * Stretch;
	P.At = Q.P; P.bAt = true;
	const FVector At = JadeCourt::World(P.At);
	if (Body) Body->Play.Go(How == EJadeHow::Slice ? Sliced(Kind) : Kind, static_cast<float>(T), &At);
}

/** The swing at a thrown ball: it is hit in a moment. */
void AJadeTennis::MeetServe(FSomebody& P, double Side, double Power, double Good)
{
	P.bHit = true; P.Hit = FHit(); P.Hit.In = SwingTime; P.Hit.Stroke = EJadeStroke::Over; P.Hit.bServe = true; P.Hit.Side = Side; P.Hit.Power = Power; P.Hit.Good = Good;
	FJadeBall B = Ball;
	for (int32 I = 0; I < SwingTime / JadeCourt::Step; ++I) B.Step();
	P.At = B.P; P.bAt = true;
	const FVector At = JadeCourt::World(P.At);
	if (AJadeCharacter* Body = P.Body.Get()) Body->Play.Go(EJadeStroke::Over, static_cast<float>(SwingTime), &At);
}

/** The ball leaves the left hand, so high that it comes back to where this person meets it best. */
void AJadeTennis::Release(FSomebody& P)
{
	const AJadeCharacter* Body = P.Body.Get();
	if (!Body) return;
	const FVector Best = Body->Sweet(EJadeStroke::Over, 220.f) / 100.;
	const double High = Best.Z, Turned = FMath::DegreesToRadians(static_cast<double>(Yaw((P.Side < 0 ? 0. : UE_DOUBLE_PI) - .15)));
	FVector Start = JadeCourt::Local(Body->Palm());
	Start.Y = FMath::Max(Start.Y, 1.2);
	// forward and left of somebody who is turned like that, along X and Z of the court
	const FVector To(P.P.X + FMath::Cos(Turned) * Best.Y + FMath::Sin(Turned) * Best.X, High, P.P.Z + FMath::Sin(Turned) * Best.Y - FMath::Cos(Turned) * Best.X);
	const double Up = FMath::Sqrt(2. * JadeCourt::Gravity * FMath::Max(.3, High + .30 - Start.Y)), Whole = Up / JadeCourt::Gravity + FMath::Sqrt(2. * .30 / JadeCourt::Gravity);
	Ball.Set(Start, FVector((To.X - Start.X) / Whole, Up * 1.01, (To.Z - Start.Z) / Whole));
	P.bFree = true; P.Best = Whole; P.TossF = 0.;
	if (P.Kind == EKind::Me && Two()) Tell(TEXT("ten_toss"), { static_cast<float>(Start.X), static_cast<float>(Start.Y), static_cast<float>(Start.Z), static_cast<float>(Ball.V.X), static_cast<float>(Ball.V.Y), static_cast<float>(Ball.V.Z) });
}

// ---------------------------------------------------------------- the ball
/** One step of time: strokes that are due, flight, and what comes of it. */
void AJadeTennis::Fly()
{
	for (FSomebody& P : All) if (P.bHit && (P.Hit.In -= JadeCourt::Step) <= 0.) Strike(P);
	if (Held()) return;
	const EJadeBall What = Ball.Step();
	if (What == EJadeBall::None) return;
	const double Fast = Ball.V.Size();
	if (What == EJadeBall::Bounce)
	{
		Play(TEXT("Ten_bounce"), FMath::Clamp(Fast / 16., .12, 1.), Ball.P);
		if (Fast > 8.) if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) for (int32 I = 0; I < 5; ++I) Fx->Puff(JadeCourt::World(Ball.P) + FVector(0., 0., 1.), FMath::VRand() * 34. + FVector(0., 0., 22.), FLinearColor(.75f, .78f, .72f), 2.4f, 14.f, FMath::FRandRange(.16f, .32f), .16f, 0.f, 10.f, 4.f);
	}
	else if (What == EJadeBall::Fence) Play(TEXT("Ten_fence"), FMath::Clamp(Fast / 6., .15, 1.), Ball.P);
	else Play(TEXT("Ten_net"), FMath::Clamp(Fast / 9. + .4, .3, 1.), Ball.P);
	if (Now != EPhase::Rally) return;
	int32 To = -1;
	FJadeRally::EWhy Why = FJadeRally::EWhy::Out;
	if (Rally.Event(What, Ball.P, To, Why) && All[1 - Rally.By].Kind != EKind::Them) Decide(To, Why);   // the side it flew to decides
}

void AJadeTennis::Strike(FSomebody& P)
{
	const FHit H = P.Hit;
	P.bHit = P.bPlan = false;
	const bool bEven = Score.Even();
	FJadeShot S;
	double Power = .5;
	if (H.bServe)
	{
		if (Now != EPhase::Toss) return;
		const AJadeCharacter* Body = P.Body.Get();
		const double High = Body ? Body->Sweet(EJadeStroke::Over, 220.f).Z / 100. : 2.2, Good = FMath::Clamp(H.Good - FMath::Max(0., FMath::Abs(Ball.P.Y - High) - .07) * 2.1, 0., 1.);
		P.bToss = P.bFree = false;
		S = JadeShots::Serve(Ball.P, P.Side, bEven, H.Side, H.Power, Good, Faults > 0);
		Now = EPhase::Rally; Rally.Hit(P.Index, P.Side, true, bEven);
		Power = .6 + .4 * H.Power * Good;
		if (P.Kind == EKind::Me) { Shown.Reset(); if (Good > .88 && H.Power > .8) { Shown = TEXT("Power serve"); Call(TEXT("Power serve!"), Good1, true); } }
	}
	else
	{
		if (Now != EPhase::Rally || Rally.By == P.Index || Rally.bOver) return;
		JadeShots::FPlan Plan;
		Plan.How = H.How; Plan.Side = H.Side; Plan.Deep = H.Deep; Plan.Power = H.Power; Plan.Good = H.Good; Plan.Stroke = H.Stroke; Plan.bLow = H.bLow; Plan.bVolley = Rally.Hops == 0 && FMath::Abs(Ball.P.Z) < 6.5;
		S = JadeShots::Shot(Ball.P, P.Side, Plan);
		Rally.Hit(P.Index, P.Side);
		Power = .35 + .65 * H.Power;
	}
	Ball.Set(FVector(Ball.P), S.V, S.Spin);
	Gone(P, S.How, Power);
	if (P.Kind != EKind::Me) return;
	if (!H.bServe) { Shown = P.Word; if (Shown == TEXT("Perfect")) Call(TEXT("Perfect!"), Good1, true); }
	if (Two()) { const auto F = [](double A) { return static_cast<float>(A); }; Tell(TEXT("ten_shot"), { F(Ball.P.X), F(Ball.P.Y), F(Ball.P.Z), F(S.V.X), F(S.V.Y), F(S.V.Z), F(S.Spin), static_cast<float>(S.How), F(Power), H.bServe ? 1.f : 0.f }); }
}

/** Somebody has hit it: it is on its way to the other one. */
void AJadeTennis::Gone(FSomebody& P, EJadeHow How, double Power)
{
	Play(How == EJadeHow::Slice || How == EJadeHow::Lob ? TEXT("Ten_slice") : TEXT("Ten_hit"), .35 + .65 * Power, Ball.P);
	Speed = FMath::RoundToInt(Ball.V.Size() * 2.237);
	FSomebody& O = All[1 - P.Index];
	O.bHit = O.bPlan = O.bLeave = false;
	Trail = JadeCourt::World(Ball.P);
}

/** Out, in, or whose point: counts it and tells the other computer. */
void AJadeTennis::Decide(int32 To, FJadeRally::EWhy Why)
{
	const int32 Was = Score.Server;
	int32 Won = -1;
	if (Why == FJadeRally::EWhy::Fault) { if (++Faults > 1) { Why = FJadeRally::EWhy::Double; To = 1 - Was; } else To = -1; }
	if (To >= 0) { Faults = 0; Won = static_cast<int32>(Score.Win(To)); }
	if (Two())
	{
		TArray<float> N = { static_cast<float>(To), static_cast<float>(Why), static_cast<float>(Won), static_cast<float>(Faults) };
		N.Append(Score.Pack());
		Tell(TEXT("ten_point"), N);
	}
	Settle(To, Why, Won);
}

void AJadeTennis::Settle(int32 To, FJadeRally::EWhy Why, int32 Won)
{
	using EWhy = FJadeRally::EWhy;
	Rally.bOver = true; Now = EPhase::Dead;
	Hold = Why == EWhy::Fault || Why == EWhy::Let ? 1.0 : 2.3;
	for (FSomebody& P : All) { P.bPlan = P.bToss = P.bFree = false; if (P.bHit && !P.Hit.bServe) P.bHit = false; }
	const bool bMine = To == Is.Mine, bMatch = Won == static_cast<int32>(FJadePoints::EWon::Match), bGame = Won == static_cast<int32>(FJadePoints::EWon::Game);
	const FString Names[2] = { All[0].Name, All[1].Name };
	Call(FJadeRally::Word(Why), To < 0 ? Gold : bMine ? Good1 : Bad1);
	if (bMatch) Call(bMine ? FString(TEXT("You win the match!")) : Names[FMath::Max(To, 0)] + TEXT(" wins the match"), bMine ? Good1 : Gold, false, .9, bMine ? 1 : 2);
	else if (bGame) Call(TEXT("Game, ") + (bMine ? FString(TEXT("you")) : Names[FMath::Max(To, 0)]), bMine ? Good1 : Gold, true, .9);
	else if (To >= 0) Call(Score.Call(Names), White, true, .7);
	if (bMatch) { Now = EPhase::Over; Ended = Clock; }
	Shown.Reset();
}

void AJadeTennis::Call(const FString& Text, const FLinearColor& Color, bool bSmall, double After, int32 Sound)
{
	if (After > 0.) { Later.Add({ Clock + After, Text, Color, bSmall, Sound }); return; }
	Words.Add({ Text, Color, bSmall, 0.f });
	if (Words.Num() > 4) Words.RemoveAt(0);
}

void AJadeTennis::Play(const TCHAR* Name, double Power, const FVector& At) const { AJadeFx::Say(this, Name, JadeCourt::World(At), static_cast<float>(Power), 9000.f, FMath::FRandRange(.97f, 1.03f)); }

// ---------------------------------------------------------------- from point to point
void AJadeTennis::Flow(double Dt)
{
	FSomebody& S = Server();
	Hold += Now == EPhase::Dead ? -Dt : Dt;
	if (Now == EPhase::Dead && Hold <= 0.) { Next(); return; }
	if (Now == EPhase::Set && (S.Kind == EKind::Them ? Hold > .8 : Hold > .5 && Flat(S.P, Place(S)) < .30)) { Now = EPhase::Ready; Hold = 0.; }
	if (S.bToss && S.Kind != EKind::Them)
	{
		S.TossT += Dt;
		if (!S.bFree) { if (S.TossT >= TossUp) Release(S); }
		else
		{
			S.TossF += Dt;
			if (Thinks(S) && !S.bHit && S.TossF >= S.Best - SwingTime + S.Off) MeetServe(S, (FMath::FRand() - .5) * 2., Faults ? .5 : Force().Serve, 1. - Force().Error * 3.);
			if (!S.bHit && Ball.P.Y < 1.35 && Ball.V.Y < 0.) { S.bToss = S.bFree = false; Now = EPhase::Ready; Hold = 0.; }   // not hit: once more
		}
	}
	if (Now == EPhase::Ready && Thinks(S) && !S.bToss && Hold > 1.25) { S.bToss = true; S.bFree = false; S.TossT = S.TossF = 0.; S.Off = JadeShots::Luck() * Force().Error * .45; Now = EPhase::Toss; }
	if (Now == EPhase::Rally) for (FSomebody& P : All) if (P.Kind != EKind::Them && Rally.By != P.Index) Arrange(P);
}

/** The ball comes: finds the place to meet it. The computer also picks its shot and swings in time; you swing yourself. */
void AJadeTennis::Arrange(FSomebody& P)
{
	using namespace JadeShots;
	const bool bThinks = Thinks(P);
	if (P.bHit || Rally.bOver || (P.bPlan && (!bThinks || P.bLeave || !P.Plan.bAny || P.Due - Clock > .6))) return;
	const FJadeForce& F = Force();
	TArray<FJadeWayPoint> Path1 = Way(Ball, 2.6, 4, Rally.Hops);
	Path1.RemoveAll([&](const FJadeWayPoint& Q) { return Q.P.Z * P.Side <= .1 || (Rally.bServe && !Q.Hops); });
	if (P.Kind == EKind::Me || !Two()) Coming = Path1;
	if (!P.bPlan && Path1.Num())
	{
		P.Plan = Meet(Path1, P.P, P.Side, Runs(P), Waits(P)); P.bPlan = true;
		P.PlanAt = Clock; P.Due = Clock + P.Plan.T; P.bLeave = false; P.Miss = 0.;
		if (bThinks)
		{
			const FJadeWayPoint* Land = nullptr;
			for (int32 I = 1; I < Path1.Num() && !Land; ++I) if (Path1[I].Hops == 1 && Rally.Hops == 0) Land = &Path1[I];
			P.bLeave = Land && (FMath::Abs(Land->P.X) > JadeCourt::Single + .10 || FMath::Abs(Land->P.Z) > JadeCourt::Long + .12) && FMath::FRand() < F.Eye;
			P.Miss = (FMath::FRand() - .5) * 2.4 * F.Error;
			P.Ran = P.Plan.bAny ? Flat(P.Plan.Spot, P.P) : 0.;
		}
	}
	if (!bThinks || P.bLeave || !P.bPlan || !P.Plan.bAny) return;
	const FJadeWayPoint* Way1 = nullptr;
	FVector2D S = FVector2D::ZeroVector;
	double Least = 1e9;
	for (const FJadeWayPoint& Q : Path1)
	{
		if (Q.T > .75) break;
		const FVector2D A = Seen(Q.P, P.P, P.Side);
		if (!Within(A, Q.P.Y)) continue;
		const double C = Strain(A, Q.P.Y, For(A, Q.P.Y)) + (Q.T < .05 ? (.05 - Q.T) * 6. : 0.);
		if (C < Least) { Least = C; Way1 = &Q; S = A; }
	}
	if (!Way1 || Way1->T > .30) return;
	const FSomebody& O = All[1 - P.Index];
	const double T = FMath::Max(.03, Way1->T), Away = O.P.X * P.Side > 0. ? -1. : 1., Off = Luck() * F.Error * (1. + .8 * FMath::Clamp((Ball.V.Size() - 11.) / 10., 0., 1.) + .7 * FMath::Clamp(P.Ran / 4., 0., 1.) + .5 * Least), Power = FMath::Clamp(F.Power * (.65 + .5 * FMath::FRand()), .1, 1.), X = FMath::FRand();
	const EJadeStroke Kind = For(S, Way1->P.Y);
	const double Deep = FMath::FRand() < .12 * F.Wit && FMath::Abs(O.P.Z) > 10. ? -1. : FMath::FRand();
	EJadeHow How = Kind == EJadeStroke::Over ? EJadeHow::Drive : FMath::Abs(O.P.Z) < 5. && X < .5 ? EJadeHow::Lob : Least > .9 || X < .14 ? EJadeHow::Slice : EJadeHow::Drive;
	if (Deep < 0. && How == EJadeHow::Drive) How = EJadeHow::Slice;
	AJadeCharacter* Body = P.Body.Get();
	if (FMath::Abs(Off) > Early) { if (Body) Body->Play.Go(Kind, static_cast<float>(T)); P.bAt = false; P.bLeave = true; return; }
	double Aside = (FMath::FRand() < F.Wit ? Away * F.Aim * (.7 + .3 * FMath::FRand()) : (FMath::FRand() - .5) * 2. * F.Aim) + Off / .15;
	bool bLow = false;
	if (FMath::Abs(Aside) > 1.2 && FMath::FRand() < .4) { Aside *= .4; bLow = true; }
	P.bHit = true; P.Hit = FHit();
	P.Hit.In = T; P.Hit.Stroke = Kind; P.Hit.How = How; P.Hit.Side = Aside; P.Hit.Deep = Deep; P.Hit.Power = Power; P.Hit.Good = .82 + .18 * (1. - FMath::Abs(Off) / Early); P.Hit.bLow = bLow; P.Word = TEXT("");
	P.At = Way1->P; P.bAt = true;
	const FVector At = JadeCourt::World(P.At);
	if (Body) Body->Play.Go(How == EJadeHow::Slice ? Sliced(Kind) : Kind, static_cast<float>(T), &At);
}

/** Runs to where they have to be, and looks to the net on the way. */
void AJadeTennis::Move(FSomebody& P, float Dt)
{
	AJadeCharacter* Body = P.Body.Get();
	if (!Body) return;
	if (P.Kind == EKind::Them) { P.P = JadeCourt::Local(Body->Feet()); P.P.Y = 0.; return; }
	const double Ahead = P.Side < 0 ? 0. : UE_DOUBLE_PI;
	FVector Want = FVector::ZeroVector;
	P.Face = Ahead;
	const auto To = [&](const FVector& Goal, double Most, double Least)
	{
		const double Dx = Goal.X - P.P.X, Dz = Goal.Z - P.P.Z, L = FMath::Sqrt(Dx * Dx + Dz * Dz);
		if (L < Least) return;
		const double Pace = FMath::Min(Most, FMath::Max(.8, L * 4.5));
		Want = FVector(Dx / L * Pace, 0., Dz / L * Pace);
		if (L > 1.6 && FMath::Abs(Dx) > FMath::Abs(Dz)) P.Face = Ahead + FMath::Clamp(FMath::UnwindRadians(FMath::Atan2(Dx, Dz) - Ahead), -1., 1.) * .8;
	};
	const bool bServes = Score.Server == P.Index;
	if (Now == EPhase::Over) To(Place(P), 1.6, .3);
	else if (Now == EPhase::Dead) {}
	else if (Now == EPhase::Set || (bServes && Now != EPhase::Rally))
	{
		const FVector H = Place(P);
		To(H, Flat(H, P.P) > 5. ? 4.6 : 2.4, .12);
		if (bServes && Now != EPhase::Set) P.Face = Ahead - (P.bHit ? .15 : .62);
	}
	else if (P.bHit && P.bAt)
	{
		// the last steps, as fast as they have to be, to where the racket meets the ball
		const FVector Racket = Body->Sweet(P.Hit.How == EJadeHow::Slice ? Sliced(P.Hit.Stroke) : P.Hit.Stroke, static_cast<float>(P.At.Y * 100.)) / 100.;
		const FVector Goal(P.At.X + Racket.X * P.Side, 0., P.At.Z + Racket.Y * P.Side);
		To(Goal, FMath::Clamp(Flat(Goal, P.P) / FMath::Max(.05, P.Hit.In), 2.2, Runs(P)), .05);
	}
	else if (Now == EPhase::Rally && Rally.By != P.Index && !Rally.bOver) { if (P.bPlan && P.Plan.bAny && !P.bLeave && Clock - P.PlanAt >= Waits(P)) To(P.Plan.Spot + FVector(P.Miss, 0., 0.), Runs(P), .07); }
	else if (Now == EPhase::Rally) To(FVector(-All[1 - P.Index].P.X * .18, 0., P.Side * (JadeCourt::Long + .45)), Runs(P) * .75, .25);   // after the own shot back to the middle
	P.V += (Want - P.V) * (1. - FMath::Exp(-Dt * (Want.IsNearlyZero() ? 11. : 16.)));
	P.P += P.V * Dt;
	JadeCourt::Keep(P.P, P.Side);
	Body->Stand(JadeCourt::World(P.P), Yaw(P.Face), FVector(P.V.X, P.V.Z, 0.) * 100.);
}

/** What arms, chest and head do. */
void AJadeTennis::Pose(FSomebody& P)
{
	AJadeCharacter* Body = P.Body.Get();
	if (!Body || P.Kind == EKind::Them) return;
	FJadePlay& S = Body->Play;
	const bool bServes = Score.Server == P.Index && (Now == EPhase::Set || Now == EPhase::Ready || Now == EPhase::Toss);
	S.bServes = bServes; S.Toss = bServes && P.bToss ? static_cast<float>(P.TossT) : -1.f;
	S.bLoad = false;
	if (!bServes && !P.bHit && Now == EPhase::Rally && Rally.By != P.Index && P.bPlan && P.Plan.bAny && !P.bLeave && P.Due - Clock < .85 && Clock >= P.Again)
	{
		S.bLoad = true; S.TakenHigh = static_cast<float>(P.Plan.At.Y * 100.);
		S.Taken = JadeShots::For(JadeShots::Seen(P.Plan.At, P.P, P.Side), P.Plan.At.Y);
	}
	// the eyes stay on the ball
	const FVector Eye1 = Body->Feet() + FVector(0., 0., JadeStrokes::Bodies[FMath::Clamp(Body->Person(), 0, 3)].Eyes * 100.f), To = JadeCourt::World(Ball.P) - Eye1;
	const FRotator R = To.Rotation();
	S.Look = bServes && !P.bToss ? FVector2D(0., -5.) : FVector2D(FMath::Clamp(-FMath::FindDeltaAngleDegrees(Body->GetActorRotation().Yaw, R.Yaw), -63., 63.), FMath::Clamp(R.Pitch, -34., 43.));
}

void AJadeTennis::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bLeaving) return;
	Dt = FMath::Min(Dt, .1f);
	Clock += Dt;
	UWorld& W = *GetWorld();
	APlayerController* PC = W.GetFirstPlayerController();
	const UJadeLink* L = W.GetSubsystem<UJadeLink>();
	if (!Player.IsValid() || !PC) { Leave(); return; }
	if (Two() && !(L && L->Other(Is.Seat) && L->Other(Is.Seat) == All[1 - Is.Mine].Body.Get())) { Player->Tell(TEXT("The other player is gone. The match is over."), 4.f); Leave(false); return; }
	const AJadeHUD* Screen = Cast<AJadeHUD>(PC->GetHUD());
	if (!(Screen && Screen->Menu())) { Keys(*PC, Dt); if (bLeaving) return; }
	for (FWord& A : Words) A.Age += Dt;
	Words.RemoveAll([](const FWord& A) { return A.Age > (A.bSmall ? 1.7f : 1.5f); });
	for (int32 I = 0; I < Later.Num(); ++I) if (Clock >= Later[I].At) { const FLater A = Later[I]; Later.RemoveAt(I--); Call(A.Text, A.Color, A.bSmall); if (A.Sound) AJadeFx::Say2D(this, A.Sound == 1 ? TEXT("Ten_win") : TEXT("Ten_lose"), .8f); }

	Flow(Dt);
	Debt += Dt;
	const int32 Steps = FMath::Min(40, FMath::FloorToInt(Debt / JadeCourt::Step));
	Debt -= Steps * JadeCourt::Step;
	for (int32 I = 0; I < Steps; ++I) Fly();
	for (FSomebody& P : All) { Move(P, Dt); Pose(P); }
	Draw(Dt);
}

/** The ball with its shadow and trail, the rings at your feet, where it comes down, and the boards. */
void AJadeTennis::Draw(float Dt)
{
	const FSomebody& S = All[Score.Server];
	const bool bHand = Held();
	AJadeCharacter* Body = S.Body.Get();
	if (bHand && Body)
	{
		// fixed to the hand, so that it does not lag behind while they walk
		USkeletalMeshComponent* M = Body->GetMesh();
		const FVector In = Body->Palm();
		Ball.Set(JadeCourt::Local(In), FVector::ZeroVector);
		if (Felt->GetAttachParent() != M) Felt->AttachToComponent(M, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("LeftHand"));
		Felt->SetRelativeLocation(M->GetSocketTransform(TEXT("LeftHand")).InverseTransformPosition(In));
		Trail = In; Slip = FVector::ZeroVector;
	}
	else if (Felt->GetAttachParent() != RootComponent) Felt->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
	Felt->SetVisibility(true);
	FVector At = JadeCourt::World(Ball.P);
	if (!bHand)
	{
		Slip *= FMath::Exp(-Dt * 11.);
		At += Slip * 100.;
		const double Fast = Ball.V.Size();
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, FVector(Ball.V.X, Ball.V.Z, 0.)).GetSafeNormal();
		Felt->SetWorldLocationAndRotation(At, FQuat(Axis.IsNearlyZero() ? FVector::XAxisVector : Axis, Dt * (4. + Fast * (Ball.Spin >= 0. ? 1. : -1.))) * Felt->GetComponentQuat());
		if (Fast > 7.)
			if (AJadeFx* Fx = AJadeFx::Of(GetWorld()))
			{
				const double Far = FVector::Dist(Trail, At);
				const int32 N = FMath::Clamp(FMath::CeilToInt(Far / 9.), 1, 6);
				if (Far < 400.) for (int32 I = 0; I < N; ++I) Fx->Puff(FMath::Lerp(Trail, At, (I + .5) / N), FVector::ZeroVector, FLinearColor(.80f, 1.f, .14f), 5.f, -16.f, .15f, .16f, 1.2f, 0.f, 0.f);
			}
		Trail = At;
	}
	const auto Put = [](UStaticMeshComponent* C, const FVector& Where, double Radius, bool bShow) { C->SetVisibility(bShow); if (bShow) C->SetWorldTransform(FTransform(FQuat::Identity, Where, FVector(Radius * 2., Radius * 2., 1.))); };
	const FVector Down(At.X, At.Y, JadeCourt::Top * 100. + 1.2);
	Put(Marks[0], Down, .055 + Ball.P.Y * .014, !bHand && Ball.P.Y < 9. && FMath::Abs(Ball.P.X) < JadeCourt::HalfWide && FMath::Abs(Ball.P.Z) < JadeCourt::HalfLong);
	if (Paints[0]) Paints[0]->SetScalarParameterValue(TEXT("Alpha"), static_cast<float>(.46 / (1. + Ball.P.Y * .45)));
	// the outer ring closes around your feet: swing when it meets the inner one
	const FSomebody& P = Me();
	const bool bComes = Now == EPhase::Rally && Rally.By != P.Index && !Rally.bOver, bPlanned = bComes && P.bPlan && P.Plan.bAny;
	const double Left = bPlanned ? P.Due - Clock - JadeShots::Best : 9.;
	const bool bHelp = bPlanned && !P.bHit && Left > -JadeShots::Late && Left < 1.1 && Clock >= P.Again && !(!Two() && Is.Level == 2);
	const FVector Feet = JadeCourt::World(P.P) + FVector(0., 0., 1.5);
	Put(Marks[1], Feet, .47 * (1. + FMath::Clamp(Left, -.12, 1.1) * 2.4), bHelp);
	Put(Marks[2], Feet, .43, bHelp);
	if (Paints[1]) Paints[1]->SetVectorParameterValue(TEXT("Color"), FMath::Abs(Left) < .05 ? Good1 : FMath::Abs(Left) < .15 ? Lime : White);
	const FJadeWayPoint* Land = bComes && Rally.Hops == 0 ? Coming.FindByPredicate([](const FJadeWayPoint& Q) { return Q.Hops > 0; }) : nullptr;
	Put(Marks[3], Land ? JadeCourt::World(FVector(Land->P.X, .013, Land->P.Z)) : Down, .15, Land != nullptr);
	Board();
}

void AJadeTennis::Board()
{
	for (int32 B = 0; B < 2; ++B)
		for (int32 R = 0; R < 2; ++R)
		{
			const FString Name = All[R].Kind == EKind::Me && Player.IsValid() ? FString(JadeMoves::Bodies[FMath::Max(Player->Person(), 0)].Name) : All[R].Name;
			const FString Rows[] = { Name, FString::FromInt(Score.Games[R]), Now == EPhase::Over ? FString() : Score.Shown(R) };
			for (int32 C = 0; C < 3; ++C) if (UTextRenderComponent* T = Texts[(B * 2 + R) * 3 + C]; T && T->Text.ToString() != Rows[C]) T->SetText(FText::FromString(Rows[C]));
			Plates[B * 3 + 1 + R]->SetVisibility(Score.Server == R);
		}
}

void AJadeTennis::Shoot(float Dt, FMinimalViewInfo& Out)
{
	const FSomebody& P = Me();
	const double S = P.Side, Px = P.P.X, Pz = FMath::Abs(P.P.Z), Bx = Ball.P.X;
	const bool bClose = View == 1;
	const FVector Eye1 = bClose ? FVector(Px * .92, 2.25, S * (Pz + 3.7)) : FVector(Px * .42, 4.7, S * (FMath::Max(11.6, Pz) + 6.6)), To = bClose ? FVector(Px * .55 + Bx * .16, 1.05, -S * 4.) : FVector(Px * .30 + Bx * .10, .55, S * 1.2);
	const double K = bSeenOnce ? 1. - FMath::Exp(-Dt * (bClose ? 7. : 4.5)) : 1., Angle = bClose ? 89.1 : 75.3;
	bSeenOnce = true;
	From = FMath::Lerp(From, Eye1, K); Onto = FMath::Lerp(Onto, To, K); Wide = FMath::Lerp(Wide, Angle, K);
	Out.Location = JadeCourt::World(From); Out.Rotation = (JadeCourt::World(Onto) - Out.Location).Rotation(); Out.FOV = static_cast<float>(Wide);
	// from outside the fence: everything nearer than it is left out
	const double Beyond = FMath::Abs(From.Z) - (JadeCourt::HalfLong - .12), Down = FMath::DegreesToRadians(-Out.Rotation.Pitch);
	Out.PerspectiveNearClipPlane = Beyond > -.35 ? static_cast<float>(100. * FMath::Max(.1, (Beyond + .10) * FMath::Cos(Down) + From.Y * FMath::Sin(Down) + .08)) : -1.f;
}

// ---------------------------------------------------------------- for the screen
FString AJadeTennis::Line() const
{
	const FSomebody& P = Me();
	if (Now == EPhase::Over) return (Score.Winner == Is.Mine ? FString(TEXT("You won")) : All[1 - Is.Mine].Name + TEXT(" won")) + TEXT(".   Click to play again");
	if (Serving() && Now == EPhase::Ready) return Faults ? TEXT("Second serve. Click to throw the ball up") : TEXT("Your serve. Click to throw the ball up");
	if (Serving() && Now == EPhase::Toss) return P.bHit ? TEXT("") : TEXT("Swing when the bar reaches the bright field");
	if (Now == EPhase::Rally) return Shown + (Speed > 0 ? FString::Printf(TEXT("%s%d mph"), Shown.IsEmpty() ? TEXT("") : TEXT("     "), Speed) : FString());
	const FString Chance = Score.Chance();
	return !Chance.IsEmpty() ? Chance : Faults ? TEXT("Second serve") : Score.bTie ? TEXT("Tiebreak") : TEXT("");
}

bool AJadeTennis::Meter(float& At, float& Good) const
{
	const FSomebody& P = Me();
	if (!Serving() || Now != EPhase::Toss || !P.bToss) return false;
	const double Whole = P.Best + .25;
	At = P.bFree ? static_cast<float>(FMath::Clamp(P.TossF / Whole, 0., 1.)) : 0.f; Good = static_cast<float>((P.Best - SwingTime) / Whole);
	return true;
}

FString AJadeTennis::Note() const
{
	const TCHAR* const Phases[] = { TEXT("set"), TEXT("ready"), TEXT("toss"), TEXT("rally"), TEXT("dead"), TEXT("over") };
	FString Out = FString::Printf(TEXT("%s, games %d:%d, points %s:%s, server %d, faults %d, rally of %d, ball %s at %.1f m/s, word '%s'"), Phases[static_cast<int32>(Now)], Score.Games[0], Score.Games[1], *Score.Shown(0), *Score.Shown(1), Score.Server, Faults, Rally.Shots, *Ball.P.ToCompactString(), Ball.V.Size(), *Shown);
	for (const FSomebody& P : All) if (const AJadeCharacter* B = P.Body.Get()) Out += FString::Printf(TEXT(" | %s at %s, strokes %d"), *P.Name, *P.P.ToCompactString(), B->Play.Count);
	return Out;
}

// ---------------------------------------------------------------- the line to the other player
void AJadeTennis::Tell(const TCHAR* What, const TArray<float>& N) const { if (UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) if (L->Together()) L->Tell(What, N, Is.Seat); }

void AJadeTennis::Ask(UWorld& World, int32 Seat, int32 Length)
{
	UJadeLink* L = World.GetSubsystem<UJadeLink>();
	if (!L || !L->Other(Seat)) return;
	Asking = { Seat, Length, 40.f };
	L->Tell(TEXT("ten_ask"), { static_cast<float>(Length) }, Seat);
}
void AJadeTennis::Cancel(UWorld& World)
{
	if (Asking.Seat >= 0) if (UJadeLink* L = World.GetSubsystem<UJadeLink>()) L->Tell(TEXT("ten_cancel"), {}, Asking.Seat);
	Asking = FAsk();
}
void AJadeTennis::Answer(UWorld& World, bool bYes)
{
	UJadeLink* L = World.GetSubsystem<UJadeLink>();
	const FAsk Is1 = Asked;
	Asked = FAsk();
	if (!L || Is1.Seat < 0) return;
	if (bYes)
	{
		FJadeMatch M; M.Seat = Is1.Seat; M.Length = Is1.Length; M.Mine = 1;
		bYes = Open(World, M) != nullptr;
	}
	L->Tell(bYes ? TEXT("ten_yes") : TEXT("ten_no"), { 0.f }, Is1.Seat);
}
/** Questions do not stay open for ever. */
void AJadeTennis::Wait(UWorld& World, float Dt)
{
	const UJadeLink* L = World.GetSubsystem<UJadeLink>();
	if (Asked.Seat >= 0 && ((Asked.Left -= Dt) <= 0.f || !L || !L->Other(Asked.Seat))) Asked = FAsk();
	if (Asking.Seat >= 0 && ((Asking.Left -= Dt) <= 0.f || !L || !L->Other(Asking.Seat))) Cancel(World);
}

void AJadeTennis::Hear(UWorld& World, int32 From1, const FString& What, const TArray<float>& N)
{
	UJadeLink* L = World.GetSubsystem<UJadeLink>();
	AJadeCharacter* P = Own(World);
	AJadeTennis* T = Of(&World);
	if (!L || !P) return;
	if (What == TEXT("ten_ask"))
	{
		if (N.Num() != 1) return;
		const bool bBusy = T || AJadeRace::Of(&World) || AJadeLast::Of(&World) || AJadeBattle::Of(&World) || P->Riding() || P->Dressing() || P->Lying() || Asked.Seat >= 0 || Asking.Seat >= 0;
		if (bBusy) { L->Tell(TEXT("ten_no"), { 1.f }, From1); return; }
		Asked = { From1, FMath::Clamp(FMath::RoundToInt(N[0]), 0, 2), 38.f };
		AJadeFx::Say2D(P, TEXT("Ping"), .5f);
		return;
	}
	if (What == TEXT("ten_cancel")) { if (Asked.Seat == From1) Asked = FAsk(); return; }
	if (What == TEXT("ten_yes"))
	{
		if (Asking.Seat != From1) { L->Tell(TEXT("ten_quit"), {}, From1); return; }
		FJadeMatch M; M.Seat = From1; M.Length = Asking.Length; M.Mine = 0;
		Asking = FAsk();
		if (!Open(World, M)) L->Tell(TEXT("ten_quit"), {}, From1);
		return;
	}
	if (What == TEXT("ten_no")) { if (Asking.Seat == From1) { Asking = FAsk(); P->Tell(*(FString(SeatName(L, From1)) + (N.Num() && N[0] > 0.f ? TEXT(" is busy right now") : TEXT(" does not want to play now"))), 4.f); } return; }
	if (!T || T->Is.Seat != From1) return;
	if (What == TEXT("ten_quit")) { P->Tell(*(FString(SeatName(L, From1)) + TEXT(" left the court")), 4.f); T->Leave(false); return; }
	T->Listen(What, N);
}

/** From the one on the other side of the net. */
void AJadeTennis::Listen(const FString& What, const TArray<float>& N)
{
	FSomebody& P = All[1 - Is.Mine];
	const auto Three = [&N](int32 I, double Most) { return FVector(FMath::Clamp<double>(N[I], -Most, Most), FMath::Clamp<double>(N[I + 1], -Most, Most), FMath::Clamp<double>(N[I + 2], -Most, Most)); };
	if (What == TEXT("ten_toss") && N.Num() == 6 && Score.Server == P.Index)
	{
		P.bToss = P.bFree = true; P.TossT = TossUp; P.TossF = 0.; Now = EPhase::Toss;
		Ball.Set(Three(0, 20.), Three(3, 12.)); Trail = JadeCourt::World(Ball.P);
	}
	else if (What == TEXT("ten_shot") && N.Num() == 10)
	{
		const FVector Was = Ball.P, At = Three(0, 20.);
		const bool bServe = N[9] > .5f;
		if (bServe) { if (Score.Server != P.Index) return; P.bToss = P.bFree = false; Now = EPhase::Rally; Rally.Hit(P.Index, P.Side, true, Score.Even()); }
		else { if (Now != EPhase::Rally) return; Rally.Hit(P.Index, P.Side); }
		Ball.Set(At, Three(3, 70.), FMath::Clamp<double>(N[6], -1., 1.));
		const FVector D = (Was - At).GetClampedToMaxSize(4.);
		Slip = FVector(D.X, D.Z, D.Y);
		Gone(P, static_cast<EJadeHow>(FMath::Clamp(FMath::RoundToInt(N[7]), 0, 5)), FMath::Clamp<double>(N[8], 0., 1.));
		// it has been flying for as long as the message took
		if (const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) Debt += FMath::Clamp(L->Ping() / 2000., 0., .10);
	}
	else if (What == TEXT("ten_point") && N.Num() == 13)
	{
		if (!Score.Read(N, 4)) return;
		Faults = N[3] > .5f ? 1 : 0;
		Settle(FMath::Clamp(FMath::RoundToInt(N[0]), -1, 1), static_cast<FJadeRally::EWhy>(FMath::Clamp(FMath::RoundToInt(N[1]), 0, 6)), FMath::Clamp(FMath::RoundToInt(N[2]), -1, 2));
	}
	else if (What == TEXT("ten_again") && N.Num() == 1 && Now == EPhase::Over) { if (N[0] < 0.f) { if (Is.Mine == 0) Rematch(); } else Fresh(N[0] > .5f ? 1 : 0); }
}
