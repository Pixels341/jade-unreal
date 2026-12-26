#include "JadeGame.h"
#include "JadeCar.h"
#include "JadeCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

AJadeGame::AJadeGame()
{
	DefaultPawnClass = AJadeCharacter::StaticClass();
	HUDClass = AJadeHUD::StaticClass();
}

void AJadeHUD::Say(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bMiddle)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Size);
	if (bMiddle) X -= W * .5f;
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, .55f * Color.A), X + 1.5f, Y + 1.5f, Font, Size);
	DrawText(Text, Color, X, Y, Font, Size);
}

void AJadeHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner) { PlayerOwner->SetInputMode(FInputModeGameOnly()); PlayerOwner->SetShowMouseCursor(false); }
}

/** Esc stops the game and gives the mouse back. */
void AJadeHUD::Pause(bool bOn)
{
	bPaused = bOn;
	UGameplayStatics::SetGamePaused(this, bOn);
	PlayerOwner->SetShowMouseCursor(bOn);
	if (bOn) PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); else PlayerOwner->SetInputMode(FInputModeGameOnly());
}

void AJadeHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !PlayerOwner) return;
	const float W = Canvas->ClipX, H = Canvas->ClipY, K = H / 1080.f;
	const FLinearColor White(1.f, 1.f, 1.f, .95f), Soft(1.f, 1.f, 1.f, .72f);
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::Escape) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) Pause(!bPaused);
	if (bPaused)
	{
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::Q)) UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .55f), 0.f, 0.f, W, H);
		Say(TEXT("Paused"), W * .5f, H * .36f, 3.f * K, White, true);
		Say(TEXT("Esc   Keep playing"), W * .5f, H * .50f, 1.4f * K, White, true);
		Say(TEXT("Q   Quit"), W * .5f, H * .55f, 1.4f * K, White, true);
		return;
	}
	Told += GetWorld()->GetDeltaSeconds();

	if (const AJadeCharacter* Jade = Cast<AJadeCharacter>(PlayerOwner->GetPawn()))
	{
		if (Jade->HasRifle())
		{
			const float Gap = FMath::Lerp(Jade->Sprinting() ? 22.f : 12.f, 4.f, Jade->Aimed()) * K, Long = 9.f * K, X = W * .5f, Y = H * .5f, A = .85f * (1.f - .9f * Jade->Aimed());
			const FLinearColor C(1.f, 1.f, 1.f, A);
			DrawLine(X - Gap - Long, Y, X - Gap, Y, C, 1.6f * K); DrawLine(X + Gap, Y, X + Gap + Long, Y, C, 1.6f * K);
			DrawLine(X, Y - Gap - Long, X, Y - Gap, C, 1.6f * K); DrawLine(X, Y + Gap, X, Y + Gap + Long, C, 1.6f * K);
			Say(Jade->Loading() ? TEXT("Reloading") : FString::Printf(TEXT("%d / 30"), Jade->RoundsLeft()), W - 210.f * K, H - 90.f * K, 1.5f * K, White);
		}
		if (Jade->Near()) Say(TEXT("F   Get in"), W * .5f, H * .70f, 1.3f * K, White, true);
		const float Fade = FMath::Clamp(14.f - Told, 0.f, 1.f);
		if (Fade > 0.f)
		{
			const TCHAR* Lines[] = { TEXT("W A S D   Walk      Shift   Sprint"), TEXT("Space   Jump      C   Crouch"), TEXT("Mouse   Look, shoot, aim      R   Reload      1   Rifle away"), TEXT("V   View      X   Other shoulder      F   Car      Esc   Pause, quit") };
			for (int32 I = 0; I < 4; ++I) Say(Lines[I], 40.f * K, H - (190.f - 38.f * I) * K, 1.05f * K, FLinearColor(1.f, 1.f, 1.f, .8f * Fade));
		}
	}
	else if (const AJadeCar* Car = Cast<AJadeCar>(PlayerOwner->GetPawn()))
	{
		Say(FString::Printf(TEXT("%d"), FMath::RoundToInt(Car->MilesPerHour())), W - 260.f * K, H - 150.f * K, 3.2f * K, White);
		Say(FString::Printf(TEXT("mph      gear %d"), Car->Gear()), W - 258.f * K, H - 70.f * K, 1.f * K, Soft);
		Say(TEXT("W S   Gas, brake      A D   Steer      Space   Handbrake      V   View      L   Lights      R   Back on its wheels      F   Get out"), 40.f * K, H - 60.f * K, .95f * K, Soft);
		if (Car->InShop()) Say(TEXT("Q   E   Paint color"), W * .5f, H * .70f, 1.3f * K, White, true);
	}
}
