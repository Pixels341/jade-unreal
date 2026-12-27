// What the screen shows in the barber's chair: the hairstyles, the colors, and what the keys do.
#include "JadeGame.h"
#include "JadeCharacter.h"
#include "JadeHairs.h"
#include "GameFramework/PlayerController.h"

/** Rows of small squares, one for each hair color; Own is the color of their own hair. */
void AJadeHUD::Swatches(const AJadeCharacter& Me, int32 On, float X, float Y, float K)
{
	const int32 Many = UE_ARRAY_COUNT(JadeHairs::Shades);
	const float Side = 34.f * K, Gap = 7.f * K;
	const auto Lit = [](float V) { return FMath::Min(1.f, FMath::Pow(FMath::Max(V, 0.f), .72f) * 1.15f + .012f); };      // as the strands look in the light
	for (int32 I = 0; I < Many; ++I)
	{
		const FLinearColor C = I ? JadeHairs::Shades[I].Color : JadeHairs::Heads[FMath::Max(0, Me.Person())].Own;
		const float X0 = X + (I % 9) * (Side + Gap), Y0 = Y + (I / 9) * (Side + Gap);
		if (I == On) DrawRect(FLinearColor(1.f, .45f, .62f, 1.f), X0 - 4.f * K, Y0 - 4.f * K, Side + 8.f * K, Side + 8.f * K);
		DrawRect(FLinearColor(Lit(C.R), Lit(C.G), Lit(C.B), 1.f), X0, Y0, Side, Side);
	}
}

void AJadeHUD::Salon(AJadeCharacter& Me, float W, float H, float K)
{
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	const FLinearColor Pink(1.f, .45f, .62f, 1.f), Soft(1.f, 1.f, 1.f, .8f);
	const int32 Many = UE_ARRAY_COUNT(JadeHairs::Styles), Style = Me.NextStyle(), Shade = Me.NextShade();
	const float X = W - 420.f * K, Line = 34.f * K, Top = H * .5f - Line * Many * .5f - 60.f * K;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .5f), X - 45.f * K, Top - 100.f * K, 435.f * K, Line * Many + 400.f * K);
	Say(TEXT("Fresh Cuts"), X, Top - 80.f * K, 1.9f * K, FLinearColor::White);
	for (int32 I = 0; I < Many; ++I)
	{
		const bool bOn = I == Style;
		if (bOn) DrawRect(Pink, X - 22.f * K, Top + Line * I + 5.f * K, 6.f * K, Line - 12.f * K);
		Say(JadeHairs::Styles[I].Name, X, Top + Line * I, (bOn ? 1.3f : 1.15f) * K, bOn ? Pink : Soft);
	}
	float Y = Top + Line * Many + 18.f * K;
	Say(FString(TEXT("Color:  ")) + JadeHairs::Shades[Shade].Name, X, Y, 1.15f * K, FLinearColor::White);
	Swatches(Me, Shade, X, Y + 40.f * K, K);
	Y += 135.f * K;
	const TCHAR* Lines[] = { TEXT("W S or wheel   Style      A D   Color"), TEXT("Mouse   Look around"), TEXT("Hold left or right button   Turn the chair"), TEXT("E   Done, stand up") };
	for (int32 I = 0; I < 4; ++I) Say(Lines[I], X, Y + 32.f * K * I, .95f * K, Soft);
	const int32 S = (Hit(EKeys::S) || Hit(EKeys::Down) || Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::W) || Hit(EKeys::Up) || Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0);
	const int32 C = (Hit(EKeys::D) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Right) ? 1 : 0) - (Hit(EKeys::A) || Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left) ? 1 : 0);
	if (!S && !C) return;
	Me.WishHair(Style + S, Shade + C, S ? .65f : .25f);      // first the scissors, then the new hair
	Me.Sits.Cutting = FMath::Max(Me.Sits.Cutting, S ? 1.3f : .5f);
}
