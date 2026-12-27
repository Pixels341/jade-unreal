#include "JadeTour.h"
#include "JadeGame.h"
#include "JadeArcade.h"
#include "JadeCar.h"
#include "JadeHouse.h"
#include "JadeCharacter.h"
#include "JadeHose.h"
#include "JadeLink.h"
#include "JadeLast.h"
#include "JadeRace.h"
#include "JadeBattle.h"
#include "JadeBot.h"
#include "JadeLoot.h"
#include "JadeCars.h"
#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

bool FJadeOrbit::bOn = false;
float FJadeOrbit::Yaw = 0.f;
float FJadeOrbit::Pitch = 0.f;
float FJadeOrbit::Far = 300.f;
float FJadeOrbit::High = 0.f;
float FJadeOrbit::Fov = 50.f;

bool FJadeOrbit::Apply(const AActor& Who, FMinimalViewInfo& Out)
{
	if (!bOn) return false;
	const FRotator Look(Pitch, Who.GetActorRotation().Yaw + Yaw, 0.f);
	Out.Location = Who.GetActorLocation() + FVector(0.f, 0.f, High) - Look.Vector() * Far;
	Out.Rotation = Look;
	Out.FOV = Fov;
	return true;
}

bool UJadeTour::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FCString::Strifind(FCommandLine::Get(), TEXT("-JadeTour=")) && Super::ShouldCreateSubsystem(Outer);
}

void UJadeTour::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString File;
	if (FParse::Value(FCommandLine::Get(), TEXT("-JadeTour="), File) && !FFileHelper::LoadFileToStringArray(Lines, *File)) { UE_LOG(LogTemp, Error, TEXT("Tour: cannot read %s"), *File); }
	Wait = 2.f;
}

/** The packed game writes no log, so what was measured also goes beside the pictures. */
static void Note(const FString& What)
{
	UE_LOG(LogTemp, Display, TEXT("Tour: %s"), *What);
	FFileHelper::SaveStringToFile(What + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("Tour/notes.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

void UJadeTour::Key(const FString& Name, bool bDown) const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const UGameViewportClient* View = GetWorld()->GetGameViewport();
	const FKey Which(*Name);
	if (!PC || !Which.IsValid()) { UE_LOG(LogTemp, Error, TEXT("Tour: no key %s"), *Name); return; }
	PC->InputKey(FInputKeyEventArgs(View ? View->Viewport : nullptr, FInputDeviceId::CreateFromInternalId(0), Which, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
}

void UJadeTour::Do(const TArray<FString>& W, const FString& Line)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Who = PC ? PC->GetPawn() : nullptr;
	AJadeCharacter* Jade = Cast<AJadeCharacter>(Who);
	const auto Number = [&W](int32 I, float Else = 0.f) { return W.IsValidIndex(I) ? FCString::Atof(*W[I]) : Else; };
	const FString& Verb = W[0];
	if (Verb == TEXT("wait")) Wait = Number(1);
	else if (Verb == TEXT("press")) Key(W[1], true);
	else if (Verb == TEXT("release")) Key(W[1], false);
	else if (Verb == TEXT("turn") && PC) PC->SetControlRotation(PC->GetControlRotation() + FRotator(Number(2), Number(1), 0.f));
	else if (Verb == TEXT("look") && PC) PC->SetControlRotation(FRotator(Number(2), Number(1), 0.f));
	else if (Verb == TEXT("orbit")) { FJadeOrbit::bOn = W.Num() > 2; FJadeOrbit::Yaw = Number(1); FJadeOrbit::Pitch = Number(2); FJadeOrbit::Far = Number(3, 300.f); FJadeOrbit::High = Number(4); FJadeOrbit::Fov = Number(5, 50.f); }
	else if (Verb == TEXT("goto") && Who) Who->SetActorLocationAndRotation(FVector(Number(1), Number(2), Number(3)), FRotator(0.f, Number(4), 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	else if (Verb == TEXT("be") && Jade) Jade->Become(FMath::RoundToInt(Number(1)));
	else if (Verb == TEXT("wear") && Jade) Jade->Wear(FMath::RoundToInt(Number(1)));
	else if (Verb == TEXT("comb") && Jade) Jade->Comb(FMath::RoundToInt(Number(1)), FMath::RoundToInt(Number(2)));
	else if (Verb == TEXT("wish") && Jade) { Jade->WishHair(FMath::RoundToInt(Number(1)), FMath::RoundToInt(Number(2)), .65f); Jade->Sits.Cutting = 1.3f; }
	else if (Verb == TEXT("sit") && Jade) { if (AJadeSalon* Shop = AJadeSalon::Of(this)) { Jade->SetActorLocation(Shop->Seat(FMath::RoundToInt(Number(1)) - 1) + FVector(80., 0., 90.), false, nullptr, ETeleportType::TeleportPhysics); const bool bSat = Shop->Use(*Jade); Note(FString::Printf(TEXT("sat down %d, "), bSat ? 1 : 0) + Shop->Note()); } }
	else if (Verb == TEXT("arcade")) { if (const AJadeArcade* Hall = AJadeArcade::Of(this)) Note(Hall->Note()); }
	// table n (0 and 1 pool, 2 and 3 air hockey), beside it on the side of player s
	else if (Verb == TEXT("table") && Jade)
	{
		if (AJadeArcade* Hall = AJadeArcade::Of(this))
		{
			static constexpr double Rows[] = { -13.2, -17.4, -5.2, -8.4 }, Lanes[] = { -10.55, -8.65, -6.75, -4.85 };
			const int32 N = FMath::Clamp(FMath::RoundToInt(Number(1)), 0, 8), Side = FMath::RoundToInt(Number(2));
			// 4 to 7 the lanes, 8 the hoops
			const FVector Place1 = N < 4 ? Hall->Spot(3. + (Side ? 1.9 : -1.9), Rows[N], .15) : N < 8 ? Hall->Spot(Lanes[N - 4] + (Side ? .4 : -.4), -6.6, .15) : Hall->Spot(8.1, Side ? -17.95 : -16.6, .15);
			Jade->SetActorLocation(Place1 + FVector(0., 0., 90.), false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator(-10.f, N < 4 ? Hall->Facing(Side ? -1. : 1., 0.) : N < 8 ? Hall->Facing(0., -1.) : Hall->Facing(1., 0.), 0.f));
		}
	}
	else if (Verb == TEXT("salon")) { if (const AJadeSalon* Shop = AJadeSalon::Of(this)) Note(Shop->Note()); }
	else if (Verb == TEXT("side") && Jade) Jade->DressTurn = Number(1);
	else if (Verb == TEXT("shot")) { FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour") / W[1] + TEXT(".png")), true, false); Wait = .25f; }
	else if (Verb == TEXT("dirt") && Who)                          // how high feet or wheels stand over the mud, and how dirty everything is
	{
		if (const AJadeCharacter* Her = Cast<AJadeCharacter>(Who)) Note(Her->MudNote());
		else if (const AJadeCar* It = Cast<AJadeCar>(Who)) Note(It->MudNote());
	}
	else if (Verb == TEXT("hose")) { if (const AJadeHose* Hose = AJadeHose::Of(this)) Note(Hose->Note()); }
	else if (Verb == TEXT("roll") && Jade) Jade->RollFrom(FVector(Number(1), Number(2), Number(3)), Number(4), Number(5));
	else if (Verb == TEXT("board")) { if (const AJadeCharacter* Her = Cast<AJadeCharacter>(Who)) Note(Her->SkateNote()); }
	else if (Verb == TEXT("soil") && Jade) { if (Jade->Near()) Jade->Near()->Soil(Number(1)); else Note(TEXT("no vehicle near")); }
	else if (Verb == TEXT("limbs") && Who)                         // where her head, hips and feet are, seen from her place, and how she is turned
	{
		const AJadeCharacter* Her = Cast<AJadeCharacter>(Who);
		if (!Her) return;
		const USkeletalMeshComponent* M = Her->GetMesh();
		const auto Of = [&](const TCHAR* Bone) { return Who->GetActorTransform().InverseTransformPosition(M->GetSocketLocation(Bone)).ToCompactString(); };
		Note(FString::Printf(TEXT("head %s hips %s foot %s, yaw %.0f, mesh %s, rolled %.2f tuck %.2f"), *Of(TEXT("Head")), *Of(TEXT("Hips")), *Of(TEXT("LeftFoot")), Who->GetActorRotation().Yaw, *M->GetRelativeRotation().ToCompactString(), Her->Prone.Roll, Her->Prone.Tuck));
	}
	else if (Verb == TEXT("where") && Who) { Note(FString::Printf(TEXT("at %s, turned %.0f, speed %.0f"), *Who->GetActorLocation().ToCompactString(), Who->GetActorRotation().Yaw, Who->GetVelocity().Size())); }
	else if (Verb == TEXT("bounds") && Who)
	{
		TArray<USkeletalMeshComponent*> Bodies;
		Who->GetComponents(Bodies);
		for (const USkeletalMeshComponent* B : Bodies) { UE_LOG(LogTemp, Display, TEXT("Tour: %s stands at %s, seen as %s with half size %s, own %s"), *B->GetName(), *B->GetComponentLocation().ToCompactString(), *B->Bounds.Origin.ToCompactString(), *B->Bounds.BoxExtent.ToCompactString(), B->GetSkeletalMeshAsset() ? *B->GetSkeletalMeshAsset()->GetBounds().ToString() : TEXT("none")); }
	}
	else if (Verb == TEXT("pace")) { if (Frames > 0) { Note(FString::Printf(TEXT("%s %.1f frames a second, slowest frame %.1f ms"), W.IsValidIndex(1) ? *W[1] : TEXT(""), Frames / FMath::Max(.001, FPlatformTime::Seconds() - Since), Worst)); } Since = FPlatformTime::Seconds(); Frames = 0; Worst = 0.f; }
	else if (Verb == TEXT("meet"))                                 // goes on once the other player is there, or after a minute
	{
		const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
		if (Link && !Link->Together() && Patience < 60.f) { Patience += .25f; --At; Wait = .25f; return; }
		UE_LOG(LogTemp, Display, TEXT("Tour: %s"), Link && Link->Together() ? TEXT("together") : TEXT("nobody came"));
		Patience = 0.f;
	}
	else if (Verb == TEXT("other"))
	{
		const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
		const AJadeCharacter* They = Link ? Link->Other() : nullptr;
		const AJadeCharacter* I = Link ? Link->Own() : nullptr;
		UE_LOG(LogTemp, Display, TEXT("Tour: other %s at %s, person %d, %d ms; own at %s, health %.0f, points %d, %s"), They ? TEXT("is") : TEXT("is not"), They ? *They->GetActorLocation().ToCompactString() : TEXT("-"), They ? They->Person() : -1, Link ? Link->Ping() : 0, I ? *I->GetActorLocation().ToCompactString() : TEXT("-"), I ? I->Health() : 0.f, Link ? Link->Score() : 0, Link ? *Link->Words() : TEXT(""));
		for (TActorIterator<AJadeCar> It(GetWorld()); I && It; ++It) if (FVector::Dist(It->GetActorLocation(), I->GetActorLocation()) < 600.) UE_LOG(LogTemp, Display, TEXT("Tour: %s at %s, driver %d, room %d, in reach %d, near %d, down %d"), *It->Kind.ToString(), *It->GetActorLocation().ToCompactString(), It->Taken(), It->Room(), It->Reaches(I->GetActorLocation()), I->Near() == *It, I->Lying());
	}
	else if (Verb == TEXT("last")) AJadeLast::Open(*GetWorld(), FMath::RoundToInt(Number(1, 1.f)));
	else if (Verb == TEXT("up")) { if (AJadeLast* Game = AJadeLast::Of(GetWorld())) Game->Leave(); }
	else if (Verb == TEXT("hunt")) bHunt = Number(1) > 0.f;
	else if (Verb == TEXT("hurt") && Jade) Jade->Hurt(Number(1));
	else if (Verb == TEXT("gun") && Jade) Jade->Choose(static_cast<EJadeGun>(FMath::Clamp(FMath::RoundToInt(Number(1)), 0, JadeArms::Count - 1)));
	else if (Verb == TEXT("hands")) { if (Jade) Note(Jade->HandsNote()); }
	else if (Verb == TEXT("rise") && Jade) Jade->Rise(100.f, true);
	else if (Verb == TEXT("last?")) { if (const AJadeLast* Game = AJadeLast::Of(GetWorld())) Note(Game->Tale()); else Note(TEXT("no game")); }
	else if (Verb == TEXT("race")) { FJadeRules R; R.Laps = FMath::RoundToInt(Number(1, 1.f)); R.Crew = FMath::RoundToInt(Number(2, 5.f)); R.Level = FMath::RoundToInt(Number(3, 1.f)); R.bNight = Number(4) > 0.f; R.Seed = FMath::RoundToInt(Number(5, 7.f)); AJadeRace::Open(*GetWorld(), R); }
	else if (Verb == TEXT("auto")) { if (AJadeRace* Race = AJadeRace::Of(GetWorld())) Race->bAuto = Number(1, 1.f) > 0.f; }
	else if (Verb == TEXT("ride") && W.Num() > 1) { for (int32 I = 0; I < JadeCars::All().Num(); ++I) if (W[1] == JadeCars::All()[I].Id) AJadeRace::Choose(I); }
	else if (Verb == TEXT("race?")) { if (const AJadeRace* Race = AJadeRace::Of(GetWorld())) Note(Race->Note()); else Note(TEXT("no race")); }
	else if (Verb == TEXT("battle")) { FJadeFight R; R.Crew = FMath::RoundToInt(Number(1, 9.f)); R.Level = FMath::RoundToInt(Number(2, 1.f)); R.bNight = Number(3) > 0.f; R.Seed = FMath::RoundToInt(Number(4, 7.f)); AJadeBattle::Open(*GetWorld(), R); }
	else if (Verb == TEXT("tennis")) { FJadeMatch M; M.Level = FMath::RoundToInt(Number(1, 1.f)); M.Length = FMath::RoundToInt(Number(2)); M.First = FMath::RoundToInt(Number(3)); AJadeTennis::Open(*GetWorld(), M); }
	else if (Verb == TEXT("tennis?")) { if (const AJadeTennis* T = AJadeTennis::Of(GetWorld())) Note(T->Note()); else Note(TEXT("no match")); }
	else if (Verb == TEXT("rally")) { if (AJadeTennis* T = AJadeTennis::Of(GetWorld())) T->bAuto = Number(1, 1.f) > 0.f; }      // the computer plays this side too
	else if (Verb == TEXT("ask")) { const UJadeLink* L = GetWorld()->GetSubsystem<UJadeLink>(); for (int32 I = 0; L && I < UJadeLink::Seats; ++I) if (L->Other(I)) { AJadeTennis::Ask(*GetWorld(), I, FMath::RoundToInt(Number(1))); break; } }
	else if (Verb == TEXT("yes")) AJadeTennis::Answer(*GetWorld(), true);
	else if (Verb == TEXT("battle?")) { if (const AJadeBattle* B = AJadeBattle::Of(GetWorld())) Note(B->Note()); else Note(TEXT("no battle")); }
	else if (Verb == TEXT("loot"))       // to the nearest thing of a kind (0 rifle, 1 pistol, 2 rounds, 3 medkit, 4 claymore, 5 armor, 6 crate, 7 sniper rifle)
	{
		AJadeBattle* B = AJadeBattle::Of(GetWorld());
		if (!B || !Jade || !B->Things()) { Note(TEXT("no battle")); return; }
		const AJadeLoot::FItem* Best = nullptr;
		for (const AJadeLoot::FItem& It : B->Things()->All) if (!It.bGone && It.Kind == FMath::RoundToInt(Number(1)) && (!Best || FVector::DistSquared(It.At, Jade->GetActorLocation()) < FVector::DistSquared(Best->At, Jade->GetActorLocation()))) Best = &It;
		if (!Best) { Note(TEXT("nothing of that kind")); return; }
		if (Jade->InSky()) Jade->Touch();
		Jade->SetActorLocation(Best->At + FVector(-90., 0., 100.), false, nullptr, ETeleportType::TeleportPhysics);
		if (PC) PC->SetControlRotation(FRotator(-14.f, 0.f, 0.f));
	}
	else if (Verb == TEXT("foe"))        // some metres away from the nearest opponent, looking at them
	{
		AJadeBattle* B = AJadeBattle::Of(GetWorld());
		if (!B || !Jade) { Note(TEXT("no battle")); return; }
		TOptional<FVector> Best;                             // where they stand; a guest only knows their bodies
		for (const AJadeBattle::FOne& O : B->All) if (O.Id >= 10 && O.bAlive && (O.Bot || O.Body.IsValid()))
		{
			const FVector Feet = O.Bot ? O.Bot->Pos : O.Body->GetActorLocation() - FVector(0., 0., 88.);
			if (!Best || FVector::DistSquared(Feet, Jade->GetActorLocation()) < FVector::DistSquared(*Best, Jade->GetActorLocation())) Best = Feet;
		}
		if (!Best) { Note(TEXT("nobody left")); return; }
		const float Far = Number(1, 800.f);
		if (Far > 0.f) { if (Jade->InSky()) Jade->Touch(); Jade->SetActorLocation(*Best + FVector(-Far, 0., 130.), false, nullptr, ETeleportType::TeleportPhysics); }
		if (!PC) return;
		FVector From; FRotator Turned;                       // the shot goes where the camera looks, not where the body stands
		PC->GetPlayerViewPoint(From, Turned);
		if (Far > 0.f) From = Jade->GetActorLocation() + FVector(0., 0., 70.);
		PC->SetControlRotation((*Best + FVector(0., 0., 115.) - From).Rotation());
	}
	else if (Verb == TEXT("skip")) { if (AJadeBattle* B = AJadeBattle::Of(GetWorld())) B->Quick(Number(1)); }
	else if (Verb == TEXT("sail") && W.Num() > 6) { if (AJadeCharacter* Me = Jade) { FJadeDesign D; D.Shape = FMath::RoundToInt(Number(1)); D.Pattern = FMath::RoundToInt(Number(2)); D.A = FMath::RoundToInt(Number(3)); D.B = FMath::RoundToInt(Number(4)); D.C = FMath::RoundToInt(Number(5)); D.Smoke = FMath::RoundToInt(Number(6)); D.Clean(); Me->Design = D; Me->ShowSail(true); } }
	else if (Verb == TEXT("furl")) { if (AJadeCharacter* Me = Jade) Me->ShowSail(false); }
	else if (Verb == TEXT("exec") && PC) PC->ConsoleCommand(Line.Mid(5));
	else if (Verb == TEXT("quit")) UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}

void UJadeTour::Tick(float Dt)
{
	Super::Tick(Dt);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AJadeHUD* Screen = PC ? Cast<AJadeHUD>(PC->GetHUD()) : nullptr;
	if (!Screen || Screen->Busy()) return;
	++Frames; Worst = FMath::Max(Worst, Dt * 1000.f);
	if (APlayerController* Hand = GetWorld()->GetFirstPlayerController(); bHunt && Hand)
	{
		FVector Eye, Head; FRotator Turned;
		Hand->GetPlayerViewPoint(Eye, Turned);
		if (const AJadeLast* Game = AJadeLast::Of(GetWorld()); Game && Game->Target(Head)) Hand->SetControlRotation((Head - Eye).Rotation());
	}
	Wait -= Dt;
	while (Wait <= 0.f && At < Lines.Num())
	{
		const FString Line = Lines[At++].TrimStartAndEnd();
		TArray<FString> Words;
		Line.ParseIntoArrayWS(Words);
		if (Words.Num() && !Words[0].StartsWith(TEXT("#"))) Do(Words, Line);
	}
}
