// On the skateboard: the keys, what the wheels roll over, how she stands on it, what is heard and written, the camera behind her, and the board one sees. The sums are in JadeBoard.cpp.
#include "JadeCharacter.h"
#include "JadeAnim.h"
#include "JadeBattle.h"
#include "JadeBorder.h"
#include "JadeCar.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeLast.h"
#include "JadeLink.h"
#include "JadeMeadow.h"
#include "JadeMud.h"
#include "JadeRace.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* const Where5 = TEXT("Jade");
	float Near5(float A, float B, float K, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Dt * K)); }
	double Heading(double Rad) { return 90. - FMath::RadiansToDegrees(Rad); }        // of the sums, as a yaw of the world
	struct FThing { double A, B, R, High; };
	/** What stands about in the park and is part of it: the post in the gate, and the board beside it. */
	constexpr FThing Posts[] = { { .8, -12.4, .09, .9 }, { -3.56, -13.3, .06, 2.2 }, { -1.84, -13.3, .06, 2.2 } };
	/** The low fence around it, with the gap for the gate: A along the park, B across, metres. */
	constexpr double Fence[][4] = { { -21.9, -12.4, -.8, -12.4 }, { 2.4, -12.4, 21.9, -12.4 }, { 21.9, -12.4, 21.9, 12.4 }, { 21.9, 12.4, -21.9, 12.4 }, { -21.9, 12.4, -21.9, -12.4 } };
	constexpr double FenceHigh = 1.08, Thick5 = .17;

	UAudioComponent* Loop5(AJadeCharacter* Of, const TCHAR* Name)
	{
		USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), Name, Name));
		return S ? UGameplayStatics::SpawnSound2D(Of, S, .01f, 1.f, 0.f, nullptr, false, false) : nullptr;
	}
}

// ---------------------------------------------------------------- on and off
void AJadeCharacter::OnBoard()
{
	if (Deck.bOn) { OffBoard(); return; }
	if (bGuest || Car || InSky() || Sits.Where || Play.Racket || bDressing || Lying() || Flying() || Act == EJadeAct::Plant) return;
	if (AJadeLast::Of(GetWorld()) || AJadeBattle::Of(GetWorld()) || AJadeRace::Of(GetWorld())) { Tell(TEXT("No skateboard while a game is running"), 2.4f); return; }
	if (Prone.On()) { ComeUp(); return; }
	const FVector Foot = Feet();
	if (Foot.Z < JadeBorder::Water - 20.) { Tell(TEXT("Not in the water"), 2.f); return; }
	const float Fast = static_cast<float>(GetVelocity().Size2D()) / 100.f;
	Shrink(86.f); bStayLow = false;
	Dash = Aim = Move = Air = 0.f; Reload = 0.f; Act = EJadeAct::None; FistUp = Guard = 0.f;
	Kept = Later(); Want = EJadeGun::None; Hold(EJadeGun::None); Drawn = 1.f;
	GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement();
	if (View == 2) View = 0;
	const int32 Best = Deck.Combo.Best;
	Deck = FJadeSkate();
	Deck.bOn = true; Deck.Bump = .25f; Deck.Combo.Best = Best;
	if (!Best) GConfig->GetInt(Where5, TEXT("SkateBest"), Deck.Combo.Best, GGameUserSettingsIni);
	Deck.Ride.Start(Foot / 100., FMath::DegreesToRadians(90. - GetActorRotation().Yaw), FMath::Min(6.f, Fast), [this](double X, double Y, double Z) { return Paving(X, Y, Z); });
	Deck.Frame = Deck.Ride.Frame();
	Deck.Watch = Deck.Ride.P;
	AJadeFx::Say2D(this, TEXT("Skland"), .5f);
}

/** On foot again. */
void AJadeCharacter::OffBoard()
{
	if (!Deck.bOn) return;
	Deck.bOn = false; Deck.bCrouch = false;
	const float Tall = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Tall), FRotator(0.f, -90.f, 0.f));
	for (TObjectPtr<UAudioComponent>* A : { &Rolls, &Grinds }) if (*A) { (*A)->FadeOut(.15f, 0.f); *A = nullptr; }
	Sway = SwayRate = FVector2D::ZeroVector;
	if (bGuest) return;
	const FJadeRide& R = Deck.Ride;
	const FVector Goes = R.V * 100.;
	const double Yaw = Goes.Size2D() > 60. ? Goes.Rotation().Yaw : Heading(R.Yaw());
	const FJadeRide::FGround G = Paving(R.P.X, R.P.Y, R.P.Z);
	SetActorLocationAndRotation(FVector(R.P.X, R.P.Y, FMath::Max(R.P.Z, G.Z)) * 100. + FVector(0., 0., Tall + 2.4), FRotator(0., Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(R.P.Z > G.Z + .3 ? MOVE_Falling : MOVE_Walking);
	GetCharacterMovement()->Velocity = FVector(Goes.X, Goes.Y, 0.) * .8 + FVector(0., 0., R.P.Z > G.Z + .3 ? Goes.Z : 0.);
	Want = Kept; Drawn = 0.f; Push = 1.f; Fall = 220.f;
	Deck.Combo.Clear();
	Eye = FVector::ZeroVector; Distance = 430.f;
	AJadeFx::Say2D(this, TEXT("Hop"), .5f);
}

/** Down she goes; the board rolls on alone. */
void AJadeCharacter::Bail(FJadeRide::EWhy Why)
{
	FJadeSkate& S = Deck;
	const FJadeRide R = S.Ride;
	const float Fast = static_cast<float>(FVector2D(R.V.X, R.V.Y).Size());
	const bool bLost = S.Combo.Points > 0;
	const auto Ask = [this](double X, double Y, double Z) { return Paving(X, Y, Z); };
	S.Alone = FJadeRide();
	S.Alone.Start(R.P, R.Yaw() + (FMath::RandBool() ? 1. : -1.) * FMath::FRandRange(.5, .9), FMath::Clamp(FMath::Abs(R.S) * .8, 2.2, 4.5), Ask);
	S.Alone.Stance = R.Stance; S.Loose = 0.f;
	OffBoard();
	FVector Goes = FVector(R.V.X, R.V.Y, 0.).GetSafeNormal();
	if (Goes.IsNearlyZero()) Goes = GetActorForwardVector();
	// thrown back by a wall she still falls towards it: that is where she looked
	const bool bBack = Why == FJadeRide::EWhy::Wall && FVector::DotProduct(Goes, FRotator(0., GetControlRotation().Yaw, 0.).Vector()) < 0.;
	SetActorRotation(FRotator(0., (bBack ? -Goes : Goes).Rotation().Yaw, 0.));
	GetCharacterMovement()->Velocity = Goes * FMath::Clamp(Fast, 1.5f, 5.f) * 100.;
	GoDown(true);
	S.Lying = 1.7f;
	AJadeFx::Say2D(this, TEXT("Thud"), .8f); AJadeFx::Say2D(this, TEXT("Skpop"), .5f);
	S.Says = bLost ? TEXT("Bail! The points are gone.") : Why == FJadeRide::EWhy::Flip ? TEXT("Bail! The board was still turning.") : Why == FJadeRide::EWhy::Side ? TEXT("Bail! You came down sideways.") : Why == FJadeRide::EWhy::Hard ? TEXT("Bail! That was too high.") : TEXT("Bail!");
	S.More.Reset(); S.SaysLeft = 2.f; S.bBad = true;
}

// ---------------------------------------------------------------- what the wheels roll over, metres
FJadeRide::FGround AJadeCharacter::Paving(double X, double Y, double Z) const
{
	FJadeRide::FGround G;
	if (JadePark::Inside(X, Y))
	{
		const FVector H = JadePark::Shape(Y - JadePark::Y, X - JadePark::X);
		G.Z = JadePark::Top + H.X; G.N = FVector(-H.Z, -H.Y, 1.).GetSafeNormal();
		return G;
	}
	const UWorld* World = GetWorld();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSkate), false, this);
	const auto High1 = [&](double A, double B)
	{
		FHitResult Hit;
		const FVector C(A * 100., B * 100., Z * 100.);
		return World->LineTraceSingleByObjectType(Hit, C + FVector(0., 0., 55.), C - FVector(0., 0., 3000.), FCollisionObjectQueryParams(ECC_WorldStatic), Query) ? Hit.ImpactPoint.Z * .01 : Z - 30.;
	};
	constexpr double E = .24;
	G.Z = High1(X, Y);
	G.N = FVector(-(High1(X + E, Y) - High1(X - E, Y)) / (2. * E), -(High1(X, Y + E) - High1(X, Y - E)) / (2. * E), 1.).GetSafeNormal();
	const FVector At(X * 100., Y * 100., G.Z * 100.);
	if (const AJadeMeadow* Green = Lawn.Get()) G.Soft = FMath::Clamp(Green->Thick(At) * 1.6f, 0.f, 1.f);
	FJadeMire There;
	if (const AJadeMud* Mire = Mud.Get()) if (Mire->Ask(At, There)) G.Soft += 1.2f * There.Much;
	return G;
}

/** Walls, trunks, vehicles, and what stands in the park. */
void AJadeCharacter::SkateWalls(const FVector& From)
{
	FJadeRide& R = Deck.Ride;
	if (R.Mode == FJadeRide::EMode::Grind || R.Mode == FJadeRide::EMode::Down) return;
	FVector Out = FVector::ZeroVector;
	if (JadePark::Inside(R.P.X, R.P.Y, 1.2))
	{
		const double A = R.P.Y - JadePark::Y, B = R.P.X - JadePark::X, A0 = From.Y - JadePark::Y, B0 = From.X - JadePark::X;
		const double Floor = JadePark::Top + JadePark::Shape(FMath::Clamp(A, -21.89, 21.89), FMath::Clamp(B, -12.39, 12.39)).X;
		for (const FThing& T : Posts)
		{
			const FVector2D D(A - T.A, B - T.B);
			if (R.P.Z < JadePark::Top + T.High && D.SizeSquared() < FMath::Square(T.R + Thick5)) { const FVector2D N2 = D.GetSafeNormal(); Out = FVector(N2.Y, N2.X, 0.); R.P.X = JadePark::X + T.B + N2.Y * (T.R + Thick5); R.P.Y = JadePark::Y + T.A + N2.X * (T.R + Thick5); }
		}
		if (R.P.Z < Floor + FenceHigh) for (const double (&F)[4] : Fence)
		{
			const FVector2D P0(F[0], F[1]), Along = FVector2D(F[2], F[3]) - P0, P1(A, B), Pw(A0, B0);
			const double L = Along.Size(), T = FVector2D::DotProduct(P1 - P0, Along) / (L * L);
			if (T < 0. || T > 1.) continue;
			const FVector2D Side2 = FVector2D(-Along.Y, Along.X) / L;
			const double Was = FVector2D::DotProduct(Pw - P0, Side2), Is = FVector2D::DotProduct(P1 - P0, Side2), Sign = Was >= 0. ? 1. : -1.;
			if (Is * Sign > Thick5) continue;
			const FVector2D To = P0 + Along * T + Side2 * Sign * (Thick5 + .005);
			Out = FVector(Side2.Y * Sign, Side2.X * Sign, 0.); R.P.X = JadePark::X + To.Y; R.P.Y = JadePark::Y + To.X;
		}
	}
	if (Out.IsZero())
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSkateWall), false, this);
		if (const AActor* Whole = Park.Get()) Query.AddIgnoredActor(Whole);
		FCollisionObjectQueryParams What(ECC_WorldStatic); What.AddObjectTypesToQuery(ECC_WorldDynamic); What.AddObjectTypesToQuery(ECC_Vehicle); What.AddObjectTypesToQuery(ECC_PhysicsBody);
		const FVector Up = R.N * 100.;
		FHitResult Hit;
		if (GetWorld()->SweepSingleByObjectType(Hit, From * 100. + Up, R.P * 100. + Up, FQuat::Identity, What, FCollisionShape::MakeCapsule(17.f, 62.f), Query) && (Hit.bStartPenetrating || Hit.ImpactNormal.Z < .5))
		{
			const FVector N2 = (Hit.bStartPenetrating ? FVector(Hit.Normal) : FVector(Hit.ImpactNormal)).GetSafeNormal2D();
			if (!N2.IsNearlyZero())
			{
				Out = N2;
				const FVector To = Hit.bStartPenetrating ? R.P + N2 * FMath::Min(.12, Hit.PenetrationDepth * .01 + .01) : (FVector(Hit.Location) - Up) * .01 + N2 * .01;
				R.P.X = To.X; R.P.Y = To.Y;
			}
		}
		const double Edge = JadeBorder::Inside / 100.;                    // the end of the country
		if (Out.IsZero() && FJadeCourse::Holds(R.P * 100.) == false)
		{
			const FVector To(FMath::Clamp(R.P.X, JadeBorder::X0 / 100. + Edge, JadeBorder::X1 / 100. - Edge), FMath::Clamp(R.P.Y, JadeBorder::Y0 / 100. + Edge, JadeBorder::Y1 / 100. - Edge), R.P.Z);
			if (!To.Equals(R.P, .001)) { Out = (To - R.P).GetSafeNormal2D(); R.P = To; }
		}
	}
	if (Out.IsZero()) return;
	const FVector Goes = R.Mode == FJadeRide::EMode::Ground ? R.F * R.S : R.V;
	if (FVector::DotProduct(Goes, Out) < -.25) { R.Bump(Out, Goes.Size()); if (R.Mode == FJadeRide::EMode::Ground) R.V = R.F * R.S; }
}

// ---------------------------------------------------------------- every picture
void AJadeCharacter::Skate(float Dt)
{
	FJadeSkate& S = Deck;
	FJadeRide& R = S.Ride;
	APlayerController* PC = Cast<APlayerController>(GetController());
	const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	const bool bKeys = PC && !(Screen && Screen->Menu());
	if (Down > 0.f || !PC) { OffBoard(); return; }
	if (Dt <= 0.f) return;
	if (!Lawn.IsValid()) for (TActorIterator<AJadeMeadow> It(GetWorld()); It; ++It) if (It->Shift.IsZero()) { Lawn = *It; break; }
	if (!Park.IsValid()) for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (const UStaticMesh* M = It->GetStaticMeshComponent()->GetStaticMesh()) if (M->GetName().StartsWith(TEXT("Skate_park"))) { Park = *It; break; }
	S.Looked += Dt;
	if (bKeys)
	{
		float MX = 0.f, MY = 0.f;
		PC->GetInputMouseDelta(MX, MY);
		const float LX = MX * 2.1f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX) * 150.f * Dt, LY = MY * 2.1f + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY) * 110.f * Dt;
		if (FMath::Abs(LX) + FMath::Abs(LY) > .05f) S.Looked = 0.f;
		FRotator L = PC->GetControlRotation();
		L.Yaw += LX; L.Pitch = FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(L.Pitch)) + LY, -72.f, 40.f); L.Roll = 0.f;
		PC->SetControlRotation(L);
	}
	const auto On = [&](std::initializer_list<FKey> Keys) { if (bKeys) for (const FKey& K : Keys) if (PC->IsInputKeyDown(K)) return true; return false; };
	const auto Hit = [&](std::initializer_list<FKey> Keys) { if (bKeys) for (const FKey& K : Keys) if (PC->WasInputKeyJustPressed(K)) return true; return false; };
	if (Hit({ EKeys::J, EKeys::F, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_DPad_Up })) { OffBoard(); return; }

	const bool bAir = R.Mode == FJadeRide::EMode::Air;
	FJadeRide::FIn In;
	In.bPush = On({ EKeys::W, EKeys::Up }) || (bKeys && PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .3f);
	In.bBrake = On({ EKeys::S, EKeys::Down }) || (bKeys && PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .3f);
	In.bFast = On({ EKeys::LeftShift, EKeys::RightShift, EKeys::Gamepad_LeftThumbstick });
	In.bGrab = On({ EKeys::C, EKeys::Gamepad_LeftShoulder });
	const float Tilt = bKeys ? PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX) : 0.f;
	In.Turn = FMath::Clamp((On({ EKeys::A, EKeys::Left }) ? 1.f : 0.f) - (On({ EKeys::D, EKeys::Right }) ? 1.f : 0.f) - (FMath::Abs(Tilt) > .15f ? Tilt : 0.f), -1.f, 1.f);
	if (Hit({ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) { S.bCrouch = true; S.Charge = 0.f; }
	if (S.bCrouch) { S.Charge += Dt; if (!On({ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) { S.bCrouch = false; if (bKeys) S.Pop = FMath::Clamp((S.Charge - .05f) / .42f, 0.f, 1.f); } }
	if (Hit({ EKeys::Q, EKeys::Gamepad_FaceButton_Left })) S.Q = .22f;
	if (Hit({ EKeys::E, EKeys::Gamepad_FaceButton_Right })) S.E = .22f;
	In.bCrouch = S.bCrouch;
	if (S.Q > 0.f || S.E > 0.f)                                           // both within a moment are the big one
	{
		const bool bBoth = S.Q > 0.f && S.E > 0.f;
		S.Q -= Dt; S.E -= Dt;
		if (bAir && R.Flip == EJadeFlip::None && (bBoth || FMath::Max(S.Q, S.E) < .15f)) { In.Flip = bBoth ? EJadeFlip::Tre : S.Q > S.E ? EJadeFlip::Kick : EJadeFlip::Shove; S.Q = S.E = 0.f; }
	}
	In.Pop = bAir ? -1.f : S.Pop;
	if (!bAir) { S.Pop = -1.f; S.Late = 0.f; }
	else if (S.Pop >= 0.f && (S.Late += Dt) > .12f) { S.Pop = -1.f; S.Late = 0.f; }      // let go just before landing still counts

	const auto Ask = [this](double X, double Y, double Z) { return Paving(X, Y, Z); };
	const float Whole = FMath::Min(Dt, .1f);
	const int32 N = FMath::Max(1, FMath::CeilToInt32(Whole / .0125f));
	for (int32 I = 0; I < N && R.Mode != FJadeRide::EMode::Down; ++I)
	{
		const FVector From = R.P;
		R.Step(Whole / N, In, Ask);
		In.Pop = -1.f; In.Flip = EJadeFlip::None;
		SkateWalls(From);
	}
	SkateNews();
	if (!S.bOn) return;
	if (R.P.Z * 100. < JadeBorder::Water - 22.) { OffBoard(); AJadeFx::Say2D(this, TEXT("Splash"), .5f); return; }
	const double Turned = Heading(R.Yaw());
	SetActorLocationAndRotation(R.P * 100. + FVector(0., 0., GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0., Turned, 0.), false, nullptr, ETeleportType::TeleportPhysics);

	// how she stands
	const auto To = [Dt](float& V, float Goal, float K) { V = Near5(V, Goal, K, Dt); };
	const bool bUp = R.Mode == FJadeRide::EMode::Air, bGrind = R.Mode == FJadeRide::EMode::Grind, bPipe = !bUp && R.N.Z < .93;
	const float Fast = static_cast<float>(FMath::Abs(R.S));
	S.Bump *= FMath::Exp(-Dt * 6.f);
	S.Up = bUp ? S.Up + Dt : 0.f;
	To(S.Crouch, S.bCrouch ? .95f : bUp ? (S.Up < .10f && !R.bVert ? .10f : R.Grab > .3f ? .95f : .62f) : bGrind ? .50f : (bPipe ? .46f : .20f) + FMath::Min(.16f, Fast * .018f) * (1.f - S.Push) + S.Bump, bUp ? 11.f : 9.f);
	To(S.Push, R.bKicking && R.Kick > 0.f ? 1.f : 0.f, 11.f);
	To(S.Lean, bUp ? 0.f : FMath::Clamp(R.TurnV * Fast * .075f, -1.f, 1.f), 7.f);
	To(S.Air, bUp ? 1.f : 0.f, 8.f); To(S.Tuck, R.Flip != EJadeFlip::None ? 1.f : 0.f, 16.f); To(S.Slide, bGrind ? 1.f : 0.f, 9.f);
	S.Grab = R.Grab; S.Dir = R.Stance * R.Lead;
	if (R.Kick > 0.f) S.Kick = R.Kick;
	S.Frame = FQuat::Slerp(S.Frame, R.Frame(), 1.f - FMath::Exp(-Dt * (R.Mode == FJadeRide::EMode::Ground && Fast < .5f ? 14.f : 34.f)));

	// the camera comes along by itself unless the mouse says otherwise
	const FVector Goal = R.P + R.N - FVector::UpVector;
	S.Watch.X = FMath::Lerp(S.Watch.X, Goal.X, 1. - FMath::Exp(-Dt * 22.)); S.Watch.Y = FMath::Lerp(S.Watch.Y, Goal.Y, 1. - FMath::Exp(-Dt * 22.)); S.Watch.Z = FMath::Lerp(S.Watch.Z, Goal.Z, 1. - FMath::Exp(-Dt * 9.));
	if (FVector::DistSquared(S.Watch, Goal) > 9.) S.Watch = Goal;
	const FVector2D Flat(R.V.X, R.V.Y);
	if (S.Looked > 1.3f && Flat.Size() > .9 && !R.bVert && !(R.Mode == FJadeRide::EMode::Ground && R.N.Z < .55))
	{
		FRotator L = PC->GetControlRotation();
		const float Off = FMath::FindDeltaAngleDegrees(static_cast<float>(L.Yaw), static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Flat.Y, Flat.X))));
		L.Yaw += Off * (1.f - FMath::Exp(-Dt * (FMath::Abs(Off) > 103.f ? 1.7f : 2.6f)));
		L.Pitch = Near5(static_cast<float>(FRotator::NormalizeAxis(L.Pitch)), -9.7f, 1.2f, Dt);
		PC->SetControlRotation(L);
	}

	// points
	if (R.Mode == FJadeRide::EMode::Ground)
	{
		if (const int32 W = S.Combo.Rest(Dt))
		{
			const bool bBest = W > S.Combo.Best && W >= 300;
			if (bBest) { S.Combo.Best = W; GConfig->SetInt(Where5, TEXT("SkateBest"), W, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
			S.Says = TEXT("+") + FText::AsNumber(W).ToString(); S.More = bBest ? FString(TEXT("Your best run so far")) : TEXT("Best: ") + FText::AsNumber(S.Combo.Best).ToString(); S.SaysLeft = 2.2f; S.bBad = false;
			AJadeFx::Say2D(this, bBest ? TEXT("Charged") : TEXT("Bank"), .4f);
		}
	}
	if (S.Combo.List.Num())
	{
		S.Says.Reset();
		for (int32 I = FMath::Max(0, S.Combo.List.Num() - 6); I < S.Combo.List.Num(); ++I) S.Says += (S.Says.IsEmpty() ? TEXT("") : TEXT(" + ")) + S.Combo.List[I];
		const int32 Many = S.Combo.Many();
		S.More = FText::AsNumber(S.Combo.Points).ToString() + (Many > 1 ? FString::Printf(TEXT("  x  %d"), Many) : FString());
		S.SaysLeft = 1.f; S.bBad = false;
	}

	// wheels on the ground, the deck on steel
	if (!Rolls) Rolls = Loop5(this, TEXT("Engine_sk_roll"));
	if (!Grinds) Grinds = Loop5(this, TEXT("Engine_sk_grind"));
	const float Pace = FMath::Clamp(Fast / 9.f, 0.f, 1.2f);
	if (Rolls) { Rolls->SetVolumeMultiplier(R.Mode == FJadeRide::EMode::Ground ? FMath::Max(.004f, Pace * (R.Soft > .4f ? .45f : .85f)) : .004f); Rolls->SetPitchMultiplier((R.Soft > .4f ? .55f : .7f) + .8f * Pace); }
	if (Grinds) { Grinds->SetVolumeMultiplier(bGrind ? .5f + .4f * Pace : .004f); Grinds->SetPitchMultiplier(.85f + .5f * Pace); }
	// the joints between the slabs of the park
	S.JointWait -= Dt;
	if (R.Mode == FJadeRide::EMode::Ground && JadePark::Inside(R.P.X, R.P.Y) && R.P.Z < JadePark::Top + .02)
	{
		const int32 Slab = FMath::FloorToInt32((R.P.Y - JadePark::Y + 5.5) / 2.75) + 100 * FMath::FloorToInt32((R.P.X - JadePark::X + 12.5) / 3.125);
		if (S.Joint != MIN_int32 && Slab != S.Joint && S.JointWait <= 0.f && Fast > 1.f) { S.JointWait = .09f; AJadeFx::Say2D(this, TEXT("Skjoint"), FMath::Clamp(Fast / 9.f, .15f, .8f) * .5f, FMath::FRandRange(.94f, 1.07f)); }
		S.Joint = Slab;
	}
	else S.Joint = MIN_int32;
}

/** What the board did: sounds and tricks. */
void AJadeCharacter::SkateNews()
{
	FJadeSkate& S = Deck;
	const TArray<FJadeRide::FNews> All = MoveTemp(S.Ride.News);
	S.Ride.News.Reset();
	const auto Play1 = [this](const TCHAR* Name, float Power) { AJadeFx::Say2D(this, Name, Power, FMath::FRandRange(.94f, 1.07f)); };
	using EWhat = FJadeRide::EWhat;
	for (const FJadeRide::FNews& E : All) switch (E.What)
	{
		case EWhat::Push: Play1(TEXT("Skpush"), .55f); break;
		case EWhat::Pop: Play1(TEXT("Skpop"), .9f); S.bLip = false; break;
		case EWhat::Lip: Play1(TEXT("Skpop"), .35f); S.bLip = true; break;
		case EWhat::Launch: S.bLip = false; break;
		case EWhat::Flip: ++S.Flips; S.Kind = static_cast<uint8>(static_cast<int32>(E.Flip) - 1); break;
		case EWhat::Caught: Play1(TEXT("Skcatch"), .6f); S.Combo.Add(FJadeRide::FlipName(E.Flip), FJadeRide::FlipPoints(E.Flip)); break;
		case EWhat::Grind: { Play1(TEXT("Skland"), .8f); FJadeRide::FNews Short = E; Short.Air = 0.f; Short.High = 0.f; S.Combo.Flight(Short, false); S.Combo.Add(E.Name, 100.f); break; }
		case EWhat::Ungrind: S.Combo.Points += FMath::RoundToInt(200.f * E.Air); S.Combo.Idle = 0.f; break;
		case EWhat::Land: if (E.Air > .12f) Play1(TEXT("Skland"), FMath::Clamp(.35f + E.Into * .09f, .35f, 1.f)); S.Bump = FMath::Clamp(E.Into * .09f, 0.f, .55f); S.Combo.Flight(E, S.bLip); S.bLip = false; break;
		case EWhat::Bump: if (Clock - S.HitWait > .4f && E.Fast > .8f) { S.HitWait = Clock; Play1(TEXT("Skland"), .5f); } break;
		case EWhat::Fall: Bail(E.Why); return;
	}
}

// ---------------------------------------------------------------- what is seen
/** Her body, standing on the board: the recorded ways of standing, mixed. */
void AJadeCharacter::Skated(FJadePose& P) const
{
	const FJadeSkate& S = Deck;
	const float Other = FMath::Clamp((1.f - S.Dir) * .5f, 0.f, 1.f);
	float Left = 1.f;
	const auto Put = [&](const TCHAR* Name, float W, float At)
	{
		if (W < .002f) return;
		for (int32 B = 0; B < 2; ++B)
		{
			const float Much = W * (B ? Other : 1.f - Other);
			const UAnimSequence* A = Much > .002f ? Clip(*(FString(Name) + (B ? TEXT("_b") : TEXT("")))) : nullptr;
			if (A) P.Whole.Add({ A, Much, At * FMath::Max(.01f, A->GetPlayLength() - .001f) });
		}
	};
	const auto Take = [&](const TCHAR* Name, float W, float At = 0.f) { W = Left * FMath::Clamp(W, 0.f, 1.f); Put(Name, W, At); Left -= W; };
	Take(TEXT("sk_push"), S.Push, FMath::Clamp(S.Kick, 0.f, 1.f));
	Take(TEXT("sk_grab"), S.Grab); Take(TEXT("sk_tuck"), S.Tuck); Take(TEXT("sk_slide"), S.Slide); Take(TEXT("sk_air"), S.Air * .85f);
	const float Side1 = S.Lean * (S.Dir < 0.f ? -1.f : 1.f);
	Take(TEXT("sk_leanl"), Side1); Take(TEXT("sk_leanr"), -Side1);
	Take(TEXT("sk_low"), (S.Crouch - .2f) / .75f); Take(TEXT("sk_roll"), 1.f);
}

/** Puts her body onto the board. */
void AJadeCharacter::SkateStand(float Dt)
{
	const FVector At = bGuest ? Feet() : Deck.Ride.P * 100.;
	GetMesh()->SetWorldLocationAndRotation(At, Deck.Frame);
	Clock += Dt; Move = 0.f;
	const float Fast = FMath::Min(1.f, static_cast<float>(Speeding().Size()) / 900.f);
	Sway += (FVector2D(-.03 - .16 * Fast + .03 * Fast * FMath::Sin(Clock * 11.), .04 * Fast * FMath::Sin(Clock * 8.3) - .06 * Deck.Lean) - Sway) * (1. - FMath::Exp(-Dt * 8.));
}

/** Somebody else on a board. */
void AJadeCharacter::SkateShown(float Dt)
{
	FJadeSkate& S = Deck;
	float* const Own[] = { &S.Crouch, &S.Push, &S.Kick, &S.Lean, &S.Air, &S.Tuck, &S.Slide, &S.Grab, &S.Dir };
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Own)); ++I)
	{
		const float Goal = Theirs.Body[I] * .01f;
		*Own[I] = I == 2 && FMath::Abs(Goal - *Own[I]) > .5f ? Goal : Near5(*Own[I], Goal, 20.f, Dt);
	}
	S.Frame = FQuat::Slerp(S.Frame, FQuat(Theirs.CarTurn).GetNormalized(), 1.f - FMath::Exp(-Dt * 24.f));
	const bool bUp = (Theirs.Skate & 2) != 0;
	const float Loud = UJadeLink::Loud(GetWorld(), GetActorLocation(), 3500.f);
	if (bUp != S.bLip) { S.bLip = bUp; AJadeFx::Say(this, bUp ? TEXT("Skpop") : TEXT("Skland"), GetActorLocation(), .8f * Loud, 3500.f); }
	const uint8 Turn1 = Theirs.Skate >> 2;                                // which flip, and how many so far
	if (Turn1 != S.Flips) { S.Flips = Turn1; if (bUp) { S.Ride.Flip = static_cast<EJadeFlip>(1 + FMath::Min(2, Turn1 >> 4)); S.Ride.FlipT = 0.f; } }
	if (S.Ride.Flip != EJadeFlip::None && (S.Ride.FlipT += Dt / FJadeRide::FlipLong(S.Ride.Flip)) >= 1.f) S.Ride.Flip = EJadeFlip::None;
	if (!Rolls) Rolls = Loop5(this, TEXT("Engine_sk_roll"));
	const float Pace = FMath::Clamp(static_cast<float>(FVector(Theirs.Speed).Size()) / 900.f, 0.f, 1.2f);
	if (Rolls) { Rolls->SetVolumeMultiplier(FMath::Max(.004f, bUp ? 0.f : .8f * Pace * Loud)); Rolls->SetPitchMultiplier(.7f + .8f * Pace); }
}

/** For the others. */
void AJadeCharacter::SkateTell(FJadeState& S) const
{
	const FJadeSkate& D = Deck;
	S.Speed = FVector3f(D.Ride.V * 100.);
	S.CarTurn = FQuat4f(D.Frame);
	S.Skate = static_cast<uint8>(1 | (D.Ride.Mode == FJadeRide::EMode::Air ? 2 : 0) | (D.Flips & 15) << 2 | (D.Kind & 3) << 6);
	const float Own[] = { D.Crouch, D.Push, D.Kick, D.Lean, D.Air, D.Tuck, D.Slide, D.Grab, D.Dir };
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Own)); ++I) S.Body[I] = static_cast<int8>(FMath::RoundToInt(FMath::Clamp(Own[I], -1.f, 1.f) * 100.f));
}

/** The board one sees: under her feet, turning in the air, or rolling on alone. */
void AJadeCharacter::Boards(float Dt)
{
	FJadeSkate& S = Deck;
	if (S.SaysLeft > 0.f && !(S.bOn && S.Combo.List.Num())) S.SaysLeft -= Dt;
	if (S.Lying > 0.f && (S.Lying -= Dt) <= 0.f && Prone.Lies()) ComeUp();
	if (S.Loose >= 0.f)
	{
		S.Loose += Dt;
		if (S.Loose > 4.5f || S.bOn) S.Loose = -1.f;
		else if (S.Alone.Mode != FJadeRide::EMode::Down) { S.Alone.Step(FMath::Min(Dt, .04f), FJadeRide::FIn(), [this](double X, double Y, double Z) { return Paving(X, Y, Z); }); S.Alone.News.Reset(); }
	}
	const bool bShow = S.bOn || S.Loose >= 0.f;
	if (!bShow) { if (Plank && Plank->IsVisible()) Plank->SetVisibility(false); return; }
	if (!Plank)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Skateboard.Skateboard"));
		if (!Shape) return;
		Plank = NewObject<UStaticMeshComponent>(this);
		Plank->SetMobility(EComponentMobility::Movable);
		Plank->SetStaticMesh(Shape);
		Plank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plank->SetUsingAbsoluteLocation(true); Plank->SetUsingAbsoluteRotation(true); Plank->SetUsingAbsoluteScale(true);
		Plank->SetupAttachment(RootComponent);
		Plank->RegisterComponent();
	}
	if (!Plank->IsVisible()) Plank->SetVisibility(true);
	FVector At = S.bOn ? (bGuest ? Feet() : S.Ride.P * 100.) : S.Alone.P * 100.;
	FQuat Turn1 = S.bOn ? S.Frame : S.Alone.Frame();
	if (S.bOn && S.Ride.Flip != EJadeFlip::None)
	{
		const float T = FMath::Clamp(S.Ride.FlipT, 0.f, 1.f), U = T * T * (3.f - 2.f * T);
		const FQuat Round(FVector::UpVector, S.Ride.Flip == EJadeFlip::Kick ? 0. : -U * PI * (S.Ride.Flip == EJadeFlip::Tre ? 2. : 1.)), Over(FVector::YAxisVector, S.Ride.Flip == EJadeFlip::Shove ? 0. : -U * 2. * PI);
		const FVector Mid(0., 0., 7.);
		const FQuat Is = Turn1 * Round * Over;
		At += Turn1.RotateVector(Mid) - Is.RotateVector(Mid) - FVector(0., 0., 5. * FMath::Sin(PI * T));
		Turn1 = Is;
	}
	Plank->SetWorldLocationAndRotation(At, Turn1);
}

void AJadeCharacter::SkateCamera(float Dt, FMinimalViewInfo& Out)
{
	const FRotator L = Look();
	const FVector Mid = Deck.Watch * 100. + FVector(0., 0., 122.);
	Distance = Near5(Distance, 430.f, 4.f, Dt);
	Eye = Mid;
	const FVector Goal = Mid + FVector(0., 0., 30.) - L.Vector() * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeSkateCamera), false, this);
	Out.Location = GetWorld()->SweepSingleByChannel(Hit, Mid, Goal, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Query) ? FVector(Hit.Location) : Goal;
	Out.Rotation = L;
	Fov = Near5(Fov, 80.f + 8.f * FMath::Clamp(static_cast<float>(Deck.Ride.V.Size()) / 9.f, 0.f, 1.f), 4.f, Dt);
	Out.FOV = Fov;
}

void AJadeCharacter::RollFrom(const FVector& At, float Yaw, float Fast)
{
	if (!Deck.bOn) OnBoard();
	if (!Deck.bOn) return;
	Deck.Ride.Start(At * .01, FMath::DegreesToRadians(90. - Yaw), Fast, [this](double X, double Y, double Z) { return Paving(X, Y, Z); });
	Deck.Frame = Deck.Ride.Frame(); Deck.Watch = Deck.Ride.P; Deck.Looked = 9.f;
	if (APlayerController* PC = Cast<APlayerController>(GetController())) PC->SetControlRotation(FRotator(-9.7f, Yaw, 0.f));
}

FString AJadeCharacter::SkateNote() const
{
	const FJadeSkate& S = Deck; const FJadeRide& R = S.Ride;
	static const TCHAR* const Modes[] = { TEXT("ground"), TEXT("air"), TEXT("grind"), TEXT("down") };
	return FString::Printf(TEXT("board %s, %s, at (%.2f %.2f %.2f), %.1f m/s, height over ground %.2f, up %.2f, soft %.2f, crouch %.2f push %.2f lean %.2f, points %d (%s | %s), loose %.1f"), S.bOn ? TEXT("on") : TEXT("off"), Modes[static_cast<int32>(R.Mode)], R.P.X, R.P.Y, R.P.Z, R.Speed(), R.P.Z - Paving(R.P.X, R.P.Y, R.P.Z).Z, R.N.Z, R.Soft, S.Crouch, S.Push, S.Lean, S.Combo.Points, *S.Says, *S.More, S.Loose);
}
