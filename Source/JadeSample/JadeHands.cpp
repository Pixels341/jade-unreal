// What the hands do: drawing and putting away, shooting, loading, the knife, bare fists and the claymore. Movements come from JadeAnim, numbers from JadeArms.h.
#include "JadeCharacter.h"
#include "JadeBattle.h"
#include "JadeFx.h"
#include "JadeGame.h"
#include "JadeHose.h"
#include "JadeLast.h"
#include "JadeMagazine.h"
#include "JadeMine.h"
#include "JadeRange.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	float Part(float T, float A, float B) { return FMath::SmoothStep(A, B, T); }
	UStaticMesh* Piece(const TCHAR* Model, const TCHAR* Tail) { const FString N = FString(Model) + Tail; return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Gun/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet); }
}

float AJadeCharacter::LoadTime() const { return Gun == EJadeGun::Rifle ? Arms.Load : FMath::Max(.1f, Spec().Load); }

/** Another weapon is in the hand from this moment on. */
void AJadeCharacter::Hold(EJadeGun Which)
{
	Gun = Which; Reload = 0.f; Slid = 9.f;
	if (Act == EJadeAct::Bolt || Act == EJadeAct::Away || Act == EJadeAct::Stab) Act = EJadeAct::None;
	const FJadeGun& G = Spec();
	const bool bAny = Gun != EJadeGun::None;
	Rifle->SetStaticMesh(bAny ? Piece(G.Model, TEXT("")) : nullptr);
	Slide->SetStaticMesh(bAny && Gun != EJadeGun::Knife ? Piece(G.Model, TEXT("_slide")) : nullptr);
	Magazine->SetStaticMesh(bAny && Gun != EJadeGun::Knife ? Piece(G.Model, TEXT("_mag")) : nullptr);
	Flash->SetRelativeLocation(G.Muzzle);
	Flash->SetVisibility(false);
}

void AJadeCharacter::Choose(EJadeGun Which)
{
	if (Which == Want) return;
	if (!Arms.Got(Which)) { Tell(TEXT("You do not have that yet")); AJadeFx::Say2D(this, TEXT("Dry"), .4f); return; }
	if (Want != EJadeGun::None && Want != EJadeGun::Hose) Before = Want;
	Want = Which;
	if (Gun != EJadeGun::None) AJadeFx::Say(this, TEXT("Holster"), GetActorLocation(), .6f, 1200.f);
}

/** Something for the middle of the screen. */
void AJadeCharacter::Tell(const TCHAR* What, float Seconds) { if (!bGuest) { Word = What; WordLeft = Seconds; } }
void AJadeCharacter::Marked(bool bStrong) { Mark = .22f; bMarkStrong = bStrong; AJadeFx::Say2D(this, TEXT("Ping"), bStrong ? .35f : .16f, bStrong ? 1.25f : 1.f); }

void AJadeCharacter::Do(EJadeAct What)
{
	Act = What; ActTime = 0.f; bLanded = bOpened = bShut = false;
	++Acts;
	switch (What)
	{
	case EJadeAct::Plant: AJadeFx::Say(this, TEXT("Draw"), GetActorLocation(), .7f, 1200.f); break;
	case EJadeAct::Left: case EJadeAct::Right: AJadeFx::Say(this, TEXT("Swish"), GetActorLocation(), .5f, 1500.f); break;
	case EJadeAct::Big: case EJadeAct::Away: case EJadeAct::Stab: AJadeFx::Say(this, TEXT("Swish"), GetActorLocation(), .85f, 1500.f); break;
	default: break;
	}
}

/** Whoever is right in front, within reach. */
AJadeCharacter* AJadeCharacter::InFront(float Reach) const
{
	const FVector From = GetActorLocation(), Way1 = FRotator(0.f, Look().Yaw, 0.f).Vector();
	AJadeCharacter* Best = nullptr;
	double Least = Reach;
	for (TActorIterator<AJadeCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->Lying() || It->Riding() || FMath::Abs(It->GetActorLocation().Z - From.Z) > 130.) continue;
		const FVector To = (It->GetActorLocation() - From) * FVector(1., 1., 0.);
		const double Far = To.Size();
		if (Far < Least && (Far < 50. || FVector::DotProduct(To, Way1) / Far > .55)) { Least = Far; Best = *It; }
	}
	return Best;
}

/** Tells whoever was hit; their own computer takes it from there. */
void AJadeCharacter::Strike(AJadeCharacter& Whom, float Much, const FVector& Way1, float Shove, bool bStrong, int32 How, const FVector& At)
{
	if (AJadeBattle* Battle = AJadeBattle::Of(GetWorld())) { Marked(bStrong); Battle->Hit(Whom, Much, Way1, How, bStrong, At.IsNearlyZero() ? Whom.GetActorLocation() + FVector(0., 0., 70.) : At); return; }
	const bool bGame = AJadeLast::Of(GetWorld()) != nullptr;
	Marked(bStrong);
	if (UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>()) Link->Tell(TEXT("hit"), { Much * (bGame ? .12f : 1.f), static_cast<float>(Way1.X), static_cast<float>(Way1.Y), Shove }, Link->SeatOf(&Whom));
}

/** The moment in which a stroke arrives, or the claymore stands. */
void AJadeCharacter::Land()
{
	const FVector Flat = FRotator(0.f, GetActorRotation().Yaw, 0.f).Vector();
	if (Act == EJadeAct::Plant)
	{
		const FVector Ahead = GetActorLocation() + Flat * 56.;
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Ahead + FVector(0., 0., 60.), Ahead - FVector(0., 0., 220.), ECC_WorldStatic, FCollisionQueryParams(SCENE_QUERY_STAT(JadePlant), false, this))) return;
		const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
		const float Yaw = GetActorRotation().Yaw;
		--Arms.Mines;
		AJadeMine::Put(*GetWorld(), Hit.ImpactPoint, Yaw, Link ? Link->Seat() : 0, ++MineCount, true);
		AJadeFx::Say(this, TEXT("Plant"), Hit.ImpactPoint, .8f);
		if (UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>()) L->Tell(TEXT("mine"), { 0.f, static_cast<float>(MineCount), static_cast<float>(Hit.ImpactPoint.X), static_cast<float>(Hit.ImpactPoint.Y), static_cast<float>(Hit.ImpactPoint.Z), Yaw });
		return;
	}
	const bool bKnife = Act == EJadeAct::Away || Act == EJadeAct::Stab;
	if (AJadeCharacter* Whom = InFront(bKnife ? 195.f : 135.f))
	{
		const FVector To = (Whom->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const bool bBehind = bKnife && FVector::DotProduct(Whom->GetActorForwardVector(), To) > .45, bBig = Act == EJadeAct::Big;
		Strike(*Whom, bKnife ? (bBehind ? 130.f : 55.f) : bBig ? 24.f : Act == EJadeAct::Left ? 11.f : 13.f, To, bKnife ? 0.f : bBig ? 4.2f : 1.8f, bBehind || bBig, bKnife ? AJadeBattle::Knife : AJadeBattle::Fists);
		if (bBehind) Tell(TEXT("From behind"));
		if (AJadeFx* Fx = AJadeFx::Of(GetWorld()); Fx && bKnife) Fx->Impact(Whom->GetActorLocation() - To * 14. + FVector(0., 0., 35.), -To, true);
		AJadeFx::Say(this, bKnife ? TEXT("Stab") : TEXT("Punch"), Whom->GetActorLocation(), bKnife || bBig ? .9f : .7f);
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	FVector From; FRotator Turned;
	PC->GetPlayerViewPoint(From, Turned);
	const FVector Way1 = Turned.Vector(), Chest = GetActorLocation() + FVector(0., 0., 45.), Start = From + Way1 * FMath::Max(0., FVector::DotProduct(Chest - From, Way1));
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Way1 * (bKnife ? 150. : 95.), ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(JadeStroke), true, this))) return;
	if (UPrimitiveComponent* Thing = Hit.GetComponent()) if (Thing->IsSimulatingPhysics()) Thing->AddImpulseAtLocation(Way1 * (Act == EJadeAct::Big ? 24000. : 9000.), Hit.ImpactPoint);
	AJadeFx::Say(this, bKnife ? TEXT("Crack") : TEXT("Hit_body"), Hit.ImpactPoint, .55f);
	if (AJadeMine* M = Cast<AJadeMine>(Hit.GetActor())) M->Struck();
	else if (AJadeFx* Fx = AJadeFx::Of(GetWorld()); Fx && bKnife) Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal);
}

void AJadeCharacter::MineGone() { if (!AJadeLast::Of(GetWorld())) MineBack = 6.f; }

/** Time goes on for whatever the hands are doing; the same for everybody who is seen here. */
void AJadeCharacter::Acting(float Dt)
{
	Mark = FMath::Max(0.f, Mark - Dt); WordLeft = FMath::Max(0.f, WordLeft - Dt); Slid += Dt;
	Bloom *= FMath::Exp(-Dt * 4.5f);
	FistUp = FMath::Max(0.f, FistUp - Dt);
	Guard = FMath::FInterpTo(Guard, Gun == EJadeGun::None && FistUp > 0.f ? 1.f : 0.f, Dt, FistUp > 0.f ? 18.f : 7.f);
	if (MineBack > 0.f && (MineBack -= Dt) <= 0.f) Arms.Mines = FMath::Min(2, Arms.Mines + 1);
	// putting one away and drawing the next
	if (Gun != Want) { Drawn -= Dt / .20f; if (Drawn <= 0.f) { Drawn = Want == EJadeGun::None ? 1.f : 0.f; Hold(Want); if (Gun != EJadeGun::None) AJadeFx::Say(this, TEXT("Draw"), GetActorLocation(), .7f, 1200.f); } }
	else Drawn = FMath::Min(1.f, Drawn + Dt / .30f);
	if (Act == EJadeAct::None) return;
	const float Long = JadeArms::Long(Act);
	ActTime += Dt;
	if (Act == EJadeAct::Bolt)
	{
		const float T = ActTime / 1.05f - .16f;
		if (T > .22f && !bOpened) { bOpened = true; AJadeFx::Say(this, TEXT("Bolt_open"), GetActorLocation(), .8f, 2000.f); }
		if (T > .47f && !bShut) { bShut = true; AJadeFx::Say(this, TEXT("Bolt_shut"), GetActorLocation(), .8f, 2000.f); Eject(); }
	}
	else if (!bLanded && ActTime >= JadeArms::Lands(Act) * Long) { bLanded = true; if (!bGuest) Land(); }
	if (ActTime >= Long) Act = EJadeAct::None;
}

/** The empty case flies out to the side. */
void AJadeCharacter::Eject()
{
	if (!Rifle->IsVisible() || UJadeLink::Loud(GetWorld(), GetActorLocation(), 2500.f) <= 0.f) return;
	const FTransform& T = Rifle->GetComponentTransform();
	if (AJadeFx* Fx = AJadeFx::Of(GetWorld())) Fx->Casing(T.TransformPosition(Spec().Port), T.GetRotation(), T.TransformVectorNoScale(FVector(FMath::FRandRange(-220., -150.), FMath::FRandRange(-20., 20.), FMath::FRandRange(130., 200.))) + Speeding(), Spec().bLong);
}

/** What the player presses for the hands. */
void AJadeCharacter::Weapons(APlayerController& PC, bool bTrigger, float Dt)
{
	const AJadeLast* Game = AJadeLast::Of(GetWorld());
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	if (Game) { if (Want != EJadeGun::Rifle && Want != EJadeGun::None) Want = EJadeGun::Rifle; Before = EJadeGun::Rifle; }
	else
	{
		for (int32 I = 0; I < 4; ++I) if (PC.WasInputKeyJustPressed(Digits[I])) { const EJadeGun G = static_cast<EJadeGun>(I + 1); Choose(Want == G ? EJadeGun::None : G); }
		if (PC.WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right) || PC.WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))
		{
			const int32 By = PC.WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right) ? 1 : JadeArms::Real - 1;
			for (int32 I = 1; I <= JadeArms::Real; ++I) { const EJadeGun G = static_cast<EJadeGun>((static_cast<int32>(Later()) + By * I) % JadeArms::Real); if (Arms.Got(G)) { Choose(G); break; } }
		}
	}
	if (PC.WasInputKeyJustPressed(EKeys::H) || PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) Choose(Want == EJadeGun::None ? Before : EJadeGun::None);

	const bool bOnFoot = GetCharacterMovement()->IsMovingOnGround();
	if (!Game && Act == EJadeAct::None && bOnFoot && !Prone.On() && (PC.WasInputKeyJustPressed(EKeys::Q) || PC.WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down)))
	{
		if (Arms.Mines > 0) { Reload = 0.f; Do(EJadeAct::Plant); } else { Tell(TEXT("No claymores left")); AJadeFx::Say2D(this, TEXT("Dry"), .4f); }
	}
	if (AJadeBattle* Battle = AJadeBattle::Of(GetWorld()); Battle && Battle->Reaches() >= 0 && (PC.WasInputKeyJustPressed(EKeys::E) || PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) Battle->Take();
	else if (AJadeHose* Hose = Game || !PC.WasInputKeyJustPressed(EKeys::E) ? nullptr : AJadeHose::Of(this); Hose && Hose->Use(*this)) {}
	else if (!Game && !NearCar && PC.WasInputKeyJustPressed(EKeys::E)) if (AJadeMine* M = AJadeMine::Near(*GetWorld(), GetActorLocation())) M->TakeBack(*this);

	const FJadeGun& G = Spec();
	const bool bPressed = bTrigger && !bPulled;
	bPulled = bTrigger;
	Queued = bPressed ? .28f : FMath::Max(0.f, Queued - Dt);
	Cool -= Dt;
	int32& In = Rounds[static_cast<int32>(Gun)];
	int32& Rest = Arms.Rest(Gun);
	const bool bReady = Gun == Want && Drawn > .85f && Act == EJadeAct::None;
	bSpray = Gun == EJadeGun::Hose && bReady && (bTrigger || Aim > .5f) && Dash < .5f;
	if (Gun == EJadeGun::Hose) { Wide = FMath::FInterpTo(Wide, Aim > .5f ? 1.f : 0.f, Dt, 9.f); if (bSpray) Hot = .5f; return; }
	if (Gun == EJadeGun::None)
	{
		if (bReady && Dash < .5f && (bTrigger || Queued > 0.f) && !Game && bOnFoot)
		{
			const EJadeAct Order[] = { EJadeAct::Left, EJadeAct::Right, EJadeAct::Big };
			if (FistUp <= .7f) Blow = 0;
			FistUp = 1.8f; Queued = 0.f;
			Do(Order[Blow++ % 3]);
		}
		return;
	}
	if (Gun == EJadeGun::Knife) { if (bReady && (bTrigger || Queued > 0.f)) { Queued = 0.f; Do((++Blow & 1) != 0 ? EJadeAct::Away : EJadeAct::Stab); } return; }
	if (bReady && Reload <= 0.f && In < G.Of && Rest != 0 && (PC.WasInputKeyJustPressed(EKeys::R) || PC.WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder) || (bTrigger && In == 0 && Cool <= 0.f))) { Reload = LoadTime(); bLanded = bOpened = bShut = false; }
	else if (bPressed && In == 0 && Reload <= 0.f) AJadeFx::Say2D(this, TEXT("Dry"), .5f);
	if (Reload > 0.f)
	{
		Reload -= Dt;
		Clicks();
		if (Reload <= 0.f) { Reload = 0.f; const int32 More = Rest < 0 ? G.Of - In : FMath::Min(G.Of - In, Rest); In += More; if (Rest > 0) Rest -= More; }
		return;
	}
	if (bReady && In > 0 && Cool <= 0.f && Dash < .35f && (G.bAuto ? bTrigger : Queued > 0.f)) { Queued = 0.f; Fire(); }
}

/** The sounds of loading, at the moments when something clicks. */
void AJadeCharacter::Clicks()
{
	const float T = 1.f - Reload / LoadTime();
	if (T > .12f && !bLanded) { bLanded = true; AJadeFx::Say(this, TEXT("Mag_out"), GetActorLocation(), .7f, 1600.f); }
	if (T > .655f && !bOpened) { bOpened = true; AJadeFx::Say(this, TEXT("Mag_in"), GetActorLocation(), .8f, 1600.f); }
	if (T > .74f && !bShut) { bShut = true; AJadeFx::Say(this, TEXT("Rack"), GetActorLocation(), .8f, 1600.f); }
}

void AJadeCharacter::Fire()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	const FJadeGun& G = Spec();
	const bool bRifle = Gun == EJadeGun::Rifle;
	const float Firm = bRifle ? Arms.Kick : 1.f;
	AJadeLast* Game = AJadeLast::Of(GetWorld());
	int32& In = Rounds[static_cast<int32>(Gun)];
	--In; ++Fired;
	FVector From; FRotator Turned;
	PC->GetPlayerViewPoint(From, Turned);
	const float Loose = Game ? 1.f : (1.f + .8f * Move + Bloom) * (Flying() ? 2.2f : 1.f) * (1.f - .25f * Low) * (Prone.Lies() ? .6f : 1.f);
	const FVector Way3 = FMath::VRandCone(Turned.Vector(), FMath::Lerp(G.Loose, G.Sure, Scoped() ? 1.f : Gun == EJadeGun::Sniper ? 0.f : Aim) * (bRifle ? Arms.Spread : 1.f) * Loose);
	Bloom = FMath::Min(1.6f, Bloom + (G.bAuto ? .16f : .35f));
	FRotator Now = PC->GetControlRotation();
	Now.Pitch += FMath::Lerp(G.Climb, G.ClimbAimed, Aim) * Firm;
	Now.Yaw += FMath::FRandRange(-.16f, .16f) * (G.bAuto ? 1.f : 2.f) * Firm;
	PC->SetControlRotation(Now);
	Flare();

	const float Far = Gun == EJadeGun::Sniper ? 90000.f : 40000.f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(JadeShot), true, this);
	FHitResult Hit;
	const FVector Begin = Eyes() || Scoped() ? From : From + Way3 * FMath::Max(0., FVector::DotProduct(GetActorLocation() - From, Way3));   // the camera may stand behind her: whoever is behind her too is not in the way
	const bool bMet = GetWorld()->LineTraceSingleByChannel(Hit, Begin, Begin + Way3 * Far, ECC_Visibility, Query);
	if (Game && Game->Shot(Begin, Way3, bMet ? Hit.Distance : Far, In == 0)) return;
	if (!bMet) return;
	AJadeFx* Fx = AJadeFx::Of(GetWorld());
	if (AJadeCharacter* Whom = Cast<AJadeCharacter>(Hit.GetActor()))
	{
		const double High1 = Hit.ImpactPoint.Z - Whom->GetActorLocation().Z;
		const double Along = FVector::DotProduct(Hit.ImpactPoint - Whom->GetActorLocation(), Whom->GetActorForwardVector());
		const bool bFlat = Whom->Prone.On(), bHead = bFlat ? Along > 56. : High1 > (Whom->Ducked() ? 34. : 54.);
		Strike(*Whom, bHead ? G.Head : (bFlat ? Along < -12. : High1 < -22.) ? G.Legs : G.Chest, Way3, 0.f, bHead, AJadeBattle::Shot, Hit.ImpactPoint);
		if (Fx) Fx->Impact(Hit.ImpactPoint, -Way3, true);
		AJadeFx::Say(this, TEXT("Hit_body"), Hit.ImpactPoint, .8f, 9000.f);
		return;
	}
	if (AJadeMine* M = Cast<AJadeMine>(Hit.GetActor())) { M->Struck(); return; }
	if (AJadeRange* Range = Cast<AJadeRange>(Hit.GetActor())) if (const FString Said = Range->Struck(Hit, Way3); !Said.IsEmpty()) { Marked(Said.StartsWith(TEXT("Bull"))); Tell(*Said, 1.2f); }
	if (UPrimitiveComponent* Thing = Hit.GetComponent()) if (Thing->IsSimulatingPhysics()) Thing->AddImpulseAtLocation(Way3 * (Gun == EJadeGun::Sniper ? 26000.f : 9000.f), Hit.ImpactPoint);
	if (Fx) Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal);
	AJadeFx::Say(this, TEXT("Crack"), Hit.ImpactPoint, .5f, 5000.f, FMath::FRandRange(.85f, 1.15f));
	if (Hole && Hit.GetComponent()) UGameplayStatics::SpawnDecalAttached(Hole, FVector(5.f, 2.2f, 2.2f), Hit.GetComponent(), NAME_None, Hit.ImpactPoint, (-Hit.ImpactNormal).Rotation(), EAttachLocation::KeepWorldPosition, 25.f);
}

/** What a shot looks and sounds like, whoever fires it. */
void AJadeCharacter::Flare()
{
	const FJadeGun& G = Spec();
	const bool bLast = AJadeLast::Of(GetWorld()) != nullptr;
	Cool = Gun == EJadeGun::Rifle ? Arms.Rate : G.Rate;
	Hot = 1.6f; Slid = 0.f; FlashLeft = .05f;
	Kick += FMath::Lerp(G.Jolt, G.JoltAimed, Aim);
	Flash->SetIntensity(bLast ? 24.f : 160.f);      // eyes that are used to the dark
	Flash->SetVisibility(true);
	if (Gun == EJadeGun::Sniper) Do(EJadeAct::Bolt); else Eject();
	const FVector At = Rifle->GetComponentTransform().TransformPosition(G.Muzzle);
	if (AJadeFx* Fx = bLast || !Rifle->IsVisible() || Scoped() ? nullptr : AJadeFx::Of(GetWorld()))
	{
		const FVector Way1 = Rifle->GetComponentTransform().TransformVectorNoScale(FVector::YAxisVector);
		for (int32 I = 0; I < 3; ++I) Fx->Puff(At + Way1 * (3. + I * (G.bLong ? 6.5 : 4.5)) + FMath::VRand() * .8, Speeding() + Way1 * 40., FLinearColor(1.f, .60f - .08f * I, .24f - .05f * I), (G.bLong ? 5.6f : 4.4f) - I * 1.4f, 3.f, .045f, 1.f, 8.f, 0.f, 0.f);
		for (int32 I = 0; I < 2; ++I) Fx->Puff(At + Way1 * 8., Way1 * FMath::FRandRange(60.f, 190.f) + FMath::VRand() * 18.f, FLinearColor(.5f, .5f, .5f), 3.f, 26.f, FMath::FRandRange(.25f, .5f), .10f, 0.f, 20.f, 4.f);
	}
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Jade/Sound/%s.%s"), G.Sound, G.Sound))) UGameplayStatics::PlaySoundAtLocation(this, S, At, bGuest ? .85f * UJadeLink::Loud(GetWorld(), GetActorLocation(), Gun == EJadeGun::Sniper ? 30000.f : 16000.f) : .8f, FMath::FRandRange(.96f, 1.04f));
}

/** Slide, bolt and magazine stand where they belong at this moment. */
void AJadeCharacter::Parts()
{
	const bool bAny = Gun != EJadeGun::None && !Car && !(Act == EJadeAct::Plant) && !bDressing && (Eyes() || Drawn > .2f), bSeen = bAny && !(Scoped() && !bGuest);
	Rifle->SetVisibility(bSeen);
	Slide->SetVisibility(bSeen);
	const float T = Reload > 0.f ? 1.f - Reload / LoadTime() : -1.f;
	const JadeMagazine::FSpot* Track = Gun == EJadeGun::Rifle ? JadeMagazine::Rifle : Gun == EJadeGun::Pistol ? JadeMagazine::Pistol : Gun == EJadeGun::Sniper ? JadeMagazine::Sniper : nullptr;
	const JadeMagazine::FSpot Spot = Track && T >= 0.f ? Track[FMath::Clamp(FMath::RoundToInt(T * JadeMagazine::Steps), 0, JadeMagazine::Steps)] : JadeMagazine::FSpot{ 1, 0.f, 0.f, 0.f };
	Magazine->SetVisibility(bSeen && Track && Spot.Seen != 0);
	Magazine->SetRelativeLocation(FVector(Spot.X, Spot.Y, Spot.Z));
	if (Gun == EJadeGun::Sniper)
	{
		const float B = Act == EJadeAct::Bolt ? ActTime / 1.05f - .16f : -1.f, Lift = Part(B, .16f, .30f) - Part(B, .64f, .76f), Back1 = Part(B, .30f, .48f) - Part(B, .49f, .64f), A = -Lift * 1.05f;
		Slide->SetRelativeLocationAndRotation(FVector(8.6 * FMath::Sin(A), -Spec().Back * Back1, 8.6 * (1. - FMath::Cos(A))), FQuat(FVector::YAxisVector, -A));
	}
	else
	{
		const bool bOpen = Gun == EJadeGun::Pistol && Rounds[static_cast<int32>(Gun)] < 1 && T < .74f && !bGuest;
		const float Back1 = Slid < .03f ? Slid / .03f : bOpen ? 1.f : FMath::Max(0.f, 1.f - (Slid - .03f) / .05f), Racked = T > .72f ? FMath::Max(0.f, 1.f - FMath::Abs(T - .75f) / .03f) : 0.f;
		Slide->SetRelativeLocationAndRotation(FVector(0., -Spec().Back * FMath::Max(Back1, Racked), 0.), FQuat::Identity);
	}
	// the claymore in the left hand, until it stands
	const bool bCarry = Act == EJadeAct::Plant && ActTime > .10f && ActTime < JadeArms::Lands(Act) * JadeArms::Long(Act);
	if (bCarry && !Carried->GetStaticMesh()) Carried->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Jade/Gun/Claymore.Claymore")));
	Carried->SetVisibility(bCarry);
	if (bCarry) Carried->SetWorldLocationAndRotation(FMath::Lerp(GetMesh()->GetSocketLocation(TEXT("LeftHand")), GetMesh()->GetSocketLocation(TEXT("LeftHandMiddle1")), 1.2) - FVector(0., 0., 17.), FRotator(0.f, GetActorRotation().Yaw - 90.f, 0.f));
}

/** Through the scope: only when the sniper rifle is up and still. */
bool AJadeCharacter::Scoped() const { return !bGuest && Gun == EJadeGun::Sniper && Aim > .86f && Reload <= 0.f && !(Act == EJadeAct::Bolt && ActTime > .14f && ActTime < 1.04f) && !Lying() && !Car && !Prone.Busy(); }

FTransform AJadeCharacter::GunPlace() const { return Rifle->GetComponentTransform(); }

FString AJadeCharacter::HandsNote() const
{
	return FString::Printf(TEXT("%s (wants %s), drawn %.2f, %d in it, act %d at %.2f, loading %.2f, aim %.2f, %d mines, health %.0f, says '%s'"), Spec().Name, JadeArms::Of(Want).Name, Drawn, RoundsLeft(), static_cast<int32>(Act), ActTime, Reload, Aim, Arms.Mines, Health(), Words());
}
