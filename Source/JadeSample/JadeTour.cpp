#include "JadeTour.h"
#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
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
#if UE_BUILD_SHIPPING
	return false;
#else
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FCString::Strifind(FCommandLine::Get(), TEXT("-JadeTour=")) && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UJadeTour::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString File;
	if (FParse::Value(FCommandLine::Get(), TEXT("-JadeTour="), File) && !FFileHelper::LoadFileToStringArray(Lines, *File)) { UE_LOG(LogTemp, Error, TEXT("Tour: cannot read %s"), *File); }
	Wait = 2.f;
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
	const auto Number = [&W](int32 I, float Else = 0.f) { return W.IsValidIndex(I) ? FCString::Atof(*W[I]) : Else; };
	const FString& Verb = W[0];
	if (Verb == TEXT("wait")) Wait = Number(1);
	else if (Verb == TEXT("press")) Key(W[1], true);
	else if (Verb == TEXT("release")) Key(W[1], false);
	else if (Verb == TEXT("turn") && PC) PC->SetControlRotation(PC->GetControlRotation() + FRotator(Number(2), Number(1), 0.f));
	else if (Verb == TEXT("look") && PC) PC->SetControlRotation(FRotator(Number(2), Number(1), 0.f));
	else if (Verb == TEXT("orbit")) { FJadeOrbit::bOn = W.Num() > 2; FJadeOrbit::Yaw = Number(1); FJadeOrbit::Pitch = Number(2); FJadeOrbit::Far = Number(3, 300.f); FJadeOrbit::High = Number(4); FJadeOrbit::Fov = Number(5, 50.f); }
	else if (Verb == TEXT("goto") && Who) Who->SetActorLocationAndRotation(FVector(Number(1), Number(2), Number(3)), FRotator(0.f, Number(4), 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	else if (Verb == TEXT("shot")) { FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour") / W[1] + TEXT(".png")), true, false); Wait = .25f; }
	else if (Verb == TEXT("where") && Who) { UE_LOG(LogTemp, Display, TEXT("Tour: at %s, turned %.0f, speed %.0f"), *Who->GetActorLocation().ToCompactString(), Who->GetActorRotation().Yaw, Who->GetVelocity().Size()); }
	else if (Verb == TEXT("bounds") && Who)
	{
		TArray<USkeletalMeshComponent*> Bodies;
		Who->GetComponents(Bodies);
		for (const USkeletalMeshComponent* B : Bodies) { UE_LOG(LogTemp, Display, TEXT("Tour: %s stands at %s, seen as %s with half size %s, own %s"), *B->GetName(), *B->GetComponentLocation().ToCompactString(), *B->Bounds.Origin.ToCompactString(), *B->Bounds.BoxExtent.ToCompactString(), B->GetSkeletalMeshAsset() ? *B->GetSkeletalMeshAsset()->GetBounds().ToString() : TEXT("none")); }
	}
	else if (Verb == TEXT("pace")) { if (Frames > 0) { UE_LOG(LogTemp, Display, TEXT("Tour: %s %.1f frames a second, slowest frame %.1f ms"), W.IsValidIndex(1) ? *W[1] : TEXT(""), Frames / FMath::Max(.001, FPlatformTime::Seconds() - Since), Worst); } Since = FPlatformTime::Seconds(); Frames = 0; Worst = 0.f; }
	else if (Verb == TEXT("exec") && PC) PC->ConsoleCommand(Line.Mid(5));
	else if (Verb == TEXT("quit")) UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}

void UJadeTour::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!GetWorld()->GetFirstPlayerController()) return;
	++Frames; Worst = FMath::Max(Worst, Dt * 1000.f);
	Wait -= Dt;
	while (Wait <= 0.f && At < Lines.Num())
	{
		const FString Line = Lines[At++].TrimStartAndEnd();
		TArray<FString> Words;
		Line.ParseIntoArrayWS(Words);
		if (Words.Num() && !Words[0].StartsWith(TEXT("#"))) Do(Words, Line);
	}
}
