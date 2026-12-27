#include "JadeGame.h"
#include "JadeArcade.h"
#include "JadeCar.h"
#include "JadeHouse.h"
#include "JadeHairs.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeOutfits.h"
#include "JadeLink.h"
#include "JadeLast.h"
#include "JadeMine.h"
#include "JadeHose.h"
#include "JadeMud.h"
#include "JadeRange.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "PipelineStateCache.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"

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
	AJadeRange::Open(*GetWorld());
	if (!AJadeMud::Of(this)) GetWorld()->SpawnActor<AJadeMud>();
	if (!AJadeHose::Of(this)) GetWorld()->SpawnActor<AJadeHose>();
	if (!AJadeSalon::Of(this)) GetWorld()->SpawnActor<AJadeSalon>();
	if (!AJadeArcade::Of(this)) GetWorld()->SpawnActor<AJadeArcade>();
	UGameplayStatics::SetGamePaused(this, true);
}

/** Esc stops the game and gives the mouse back. */
void AJadeHUD::Pause(bool bOn)
{
	bPaused = bOn; bTyping = false; bLast = bRace = bCourt = false; Soon = 0; Typed.Reset();
	UGameplayStatics::SetGamePaused(this, bOn);
	PlayerOwner->SetShowMouseCursor(bOn);
	if (bOn) PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); else PlayerOwner->SetInputMode(FInputModeGameOnly());
}

/** The world is drawn behind the curtain, so that everything it needs is asked for; the curtain goes up once nothing is left. */
void AJadeHUD::Prepare(float W, float H, float K)
{
	const float Dt = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), .25f);
	const uint32 Left = PipelineStateCache::NumActivePrecacheRequests();
	Most = FMath::Max(Most, Left);
	Waited += Dt;
	Calm = Left < 4 ? Calm + Dt : 0.f;
	// four seconds at least: the fine shape of the hills is still being read until then and throws jagged shadows
	if ((Waited > 4.f && Calm > .7f) || PlayerOwner->WasInputKeyJustPressed(EKeys::Enter))
	{
		bBusy = false;
		UE_LOG(LogTemp, Display, TEXT("Ready after %.0f s, %u pieces at most"), Waited, Most);
		UGameplayStatics::SetGamePaused(this, false);
		return;
	}
	Bar = FMath::Max(Bar, Most > 0 ? 1.f - static_cast<float>(Left) / Most : 0.f);
	DrawRect(FLinearColor(.012f, .012f, .018f, 1.f), 0.f, 0.f, W, H);
	Say(TEXT("JADE"), W * .5f, H * .36f, 4.f * K, FLinearColor(1.f, .45f, .62f, 1.f), true);
	if (Waited < 1.5f) return;
	Say(TEXT("Getting the graphics ready for your computer"), W * .5f, H * .50f, 1.4f * K, FLinearColor::White, true);
	const float Wide = 620.f * K, X = (W - Wide) * .5f, Y = H * .565f;
	DrawRect(FLinearColor(1.f, 1.f, 1.f, .14f), X, Y, Wide, 8.f * K);
	DrawRect(FLinearColor(1.f, .45f, .62f, 1.f), X, Y, Wide * FMath::Clamp(Bar, .01f, 1.f), 8.f * K);
	Say(FString::Printf(TEXT("%u left"), Left), W * .5f, H * .59f, 1.1f * K, FLinearColor(1.f, 1.f, 1.f, .7f), true);
	if (Waited > 8.f) Say(TEXT("This takes a few minutes the first time only.      Enter   Start anyway"), W * .5f, H * .66f, 1.1f * K, FLinearColor(1.f, 1.f, 1.f, .7f), true);
}

/** Playing with somebody else: one makes a game and tells the other the four digits. */
void AJadeHUD::Two(float W, float H, float K)
{
	UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	if (!Link) return;
	const FLinearColor White(1.f, 1.f, 1.f, .95f), Soft(1.f, 1.f, 1.f, .72f), Pink(1.f, .45f, .62f, 1.f);
	const float X = W * .5f;
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	Say(TEXT("Two to four players"), X, H * .485f, 1.2f * K, Soft, true);
	if (Link->Phase() == UJadeLink::EPhase::Alone)
	{
		if (bTyping)
		{
			const FKey Upper[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine }, Pad[] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
			for (int32 I = 0; I < 10; ++I) if (Typed.Len() < 4 && (Hit(Upper[I]) || Hit(Pad[I]))) Typed.AppendInt(I);
			if (Hit(EKeys::BackSpace)) { if (Typed.IsEmpty()) bTyping = false; else Typed.LeftChopInline(1); }
			FString Shown;
			for (int32 I = 0; I < 4; ++I) Shown += (I < Typed.Len() ? Typed.Mid(I, 1) : FString(TEXT("_"))) + TEXT("  ");
			Say(Shown.TrimEnd(), X, H * .525f, 2.6f * K, Pink, true);
			Say(TEXT("Type the four digits of whoever made the game"), X, H * .59f, 1.1f * K, Soft, true);
			if (Typed.Len() == 4) { const FString Code = Typed; bTyping = false; Typed.Reset(); Link->Join(Code); }
			return;
		}
		Say(TEXT("H   Start a game for up to four          J   Join with a code"), X, H * .535f, 1.4f * K, White, true);
		if (!Link->Words().IsEmpty()) Say(Link->Words(), X, H * .59f, 1.1f * K, Pink, true);
		if (Hit(EKeys::H)) Link->Host();
		else if (Hit(EKeys::J)) bTyping = true;
		return;
	}
	if (Link->Open()) Say(Link->Code(), X, H * .52f, 3.f * K, Pink, true);
	FString Here;
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* T = Link->Together() ? Link->Other(I) : nullptr) Here += (Here.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(JadeMoves::Bodies[FMath::Max(T->Person(), 0)].Name);
	const int32 Free = UJadeLink::Seats - 1 - Link->Others();
	Say(Link->Together() ? FString::Printf(TEXT("Here: %s      %d ms%s"), *Here, Link->Ping(), Link->Open() ? *FString::Printf(TEXT("      room for %d more"), Free) : TEXT("")) : Link->Phase() == UJadeLink::EPhase::Waiting ? FString(TEXT("Tell the others these four digits. You can keep playing meanwhile.")) : Link->Words(), X, H * .59f, 1.1f * K, White, true);
	Say(Link->Together() ? TEXT("O   Play alone again") : TEXT("O   Stop"), X, H * .63f, 1.1f * K, Soft, true);
	if (Hit(EKeys::O)) Link->Leave();
}

/** What two players see of each other on the screen. */
void AJadeHUD::Beside(const UJadeLink& Link, float W, float H, float K)
{
	const FLinearColor Pink(1.f, .45f, .62f, 1.f);
	if (AJadeBattle::Of(GetWorld())) return;                                             // there nobody says where they are
	const bool bGame = AJadeLast::Of(GetWorld()) || AJadeRace::Of(GetWorld()) || AJadeTennis::Of(GetWorld());         // those have their own screen
	if (bGame && !Link.Together()) return;
	if (Link.Phase() == UJadeLink::EPhase::Waiting) { Say(FString::Printf(TEXT("Code   %s"), *Link.Code()), W * .5f, 40.f * K, 1.5f * K, Pink, true); return; }
	if (!Link.Together())
	{
		if (Link.Words() != Heard) { Heard = Link.Words(); Fresh = 6.f; }
		Fresh -= GetWorld()->GetDeltaSeconds();
		if (Fresh > 0.f && !Heard.IsEmpty()) Say(Heard, W * .5f, 40.f * K, 1.3f * K, Pink, true);
		return;
	}
	Heard = Link.Words();
	for (int32 I = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* Them = Link.Other(I))
	{
		const FVector P = Project(Them->GetMesh()->GetBoneLocation(TEXT("Head")) + FVector(0.f, 0.f, 34.f));
		if (P.Z > 0.) Say(JadeMoves::Bodies[FMath::Max(Them->Person(), 0)].Name, P.X, P.Y - 34.f * K, 1.9f * K, FLinearColor(1.f, .45f, .62f, .95f), true);
	}
	const AJadeCharacter* Me = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
	if (!Me || bGame) return;
	if (Me->Struck() > 0.f) DrawRect(FLinearColor(.7f, .02f, .02f, .28f * Me->Struck()), 0.f, 0.f, W, H);
	if (Me->Lying()) Say(TEXT("You are down"), W * .5f, H * .42f, 2.4f * K, FLinearColor::White, true);
	const float Wide = 260.f * K, X = W * .5f - Wide * .5f, Y = H - 60.f * K;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .45f), X, Y, Wide, 10.f * K);
	DrawRect(Me->Health() > 35.f ? FLinearColor(1.f, 1.f, 1.f, .9f) : FLinearColor(1.f, .15f, .12f, .95f), X, Y, Wide * Me->Health() / 100.f, 10.f * K);
	if (Link.Score() > 0) Say(FString::Printf(TEXT("%d"), Link.Score()), W - 210.f * K, H - 140.f * K, 1.5f * K, Pink);
}

/** What is in the hands: the crosshair or the scope, the rounds, what was hit. */
void AJadeHUD::Armed(const AJadeCharacter& Me, float W, float H, float K)
{
	const float X = W * .5f, Y = H * .5f;
	const FLinearColor White(1.f, 1.f, 1.f, .95f), Soft(1.f, 1.f, 1.f, .72f), Pink(1.f, .45f, .62f, 1.f);
	const FJadeGun& G = Me.Spec();
	if (Me.Scoped())
	{
		const float R = H * .46f, Thin = FMath::Max(1.f, 1.2f * K);
		const FLinearColor Black(0.f, 0.f, 0.f, 1.f);
		DrawRect(Black, 0.f, 0.f, X - R, H); DrawRect(Black, X + R, 0.f, W - X - R, H);
		DrawRect(Black, X - R, 0.f, 2.f * R, Y - R); DrawRect(Black, X - R, Y + R, 2.f * R, H - Y - R);
		// the round edge: black outside, and a soft shadow at the rim
		TArray<FCanvasUVTri> Rim;
		const auto Ring = [&](float In, float Out, float InA, float OutA)
		{
			constexpr int32 Steps = 128;
			for (int32 I = 0; I < Steps; ++I)
			{
				const FVector2D A(FMath::Cos(I * UE_TWO_PI / Steps), FMath::Sin(I * UE_TWO_PI / Steps)), B(FMath::Cos((I + 1) * UE_TWO_PI / Steps), FMath::Sin((I + 1) * UE_TWO_PI / Steps)), M(X, Y);
				const FLinearColor CI(0.f, 0.f, 0.f, InA), CO(0.f, 0.f, 0.f, OutA);
				FCanvasUVTri T;
				T.V0_Pos = M + A * In; T.V1_Pos = M + A * Out; T.V2_Pos = M + B * Out; T.V0_Color = CI; T.V1_Color = T.V2_Color = CO; Rim.Add(T);
				T.V1_Pos = M + B * Out; T.V2_Pos = M + B * In; T.V1_Color = CO; T.V2_Color = CI; Rim.Add(T);
			}
		};
		Ring(R * .84f, R * .985f, 0.f, .42f); Ring(R * .985f, R, .42f, 1.f); Ring(R, R * 1.45f, 1.f, 1.f);
		FCanvasTriangleItem Round(Rim, Canvas->DefaultTexture ? Canvas->DefaultTexture->GetResource() : nullptr);
		Round.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Round);
		DrawLine(X - R, Y, X + R, Y, Black, Thin); DrawLine(X, Y - R, X, Y + R, Black, Thin);
		for (const float S : { -1.f, 1.f }) DrawLine(X + S * R * .45f, Y, X + S * R, Y, Black, 4.f * K);
		DrawLine(X, Y + R * .45f, X, Y + R, Black, 4.f * K);
		for (int32 I = 1; I <= 4; ++I) for (const float S : { -1.f, 1.f }) { DrawLine(X + S * I * R * .09f, Y - 4.f * K, X + S * I * R * .09f, Y + 4.f * K, Black, Thin); if (S > 0.f) DrawLine(X - 4.f * K, Y + I * R * .09f, X + 4.f * K, Y + I * R * .09f, Black, Thin); }
		DrawRect(FLinearColor(1.f, .05f, .03f, 1.f), X - 1.5f * K, Y - 1.5f * K, 3.f * K, 3.f * K);
		Say(FString::Printf(TEXT("%d x      Wheel   Closer, farther      Shift   Hold your breath"), FMath::RoundToInt(Me.ScopePower())), X, Y + R + 8.f * K, .95f * K, Soft, true);
	}
	else if (Me.HasRifle() && G.Of > 0)
	{
		const float Gap = (6.f + (Me.Sprinting() ? 14.f : 0.f) + FMath::Min(60.f, Me.Stray() * 560.f)) * K, Long = 9.f * K, A = Me.Holds() == EJadeGun::Sniper ? .45f : .85f;
		const float T = 1.6f * K, Seen = A * (1.f - (Me.ThroughEyes() ? 1.f : .25f) * Me.Aimed());
		const FLinearColor C(1.f, 1.f, 1.f, Seen);
		if (Seen > .02f)
		{
			// a dark edge, so that it can be seen in front of something white too
			const FLinearColor Edge(0.f, 0.f, 0.f, Seen * .45f); const float E = 1.f * K;
			DrawRect(Edge, X - Gap - Long - E, Y - T * .5f - E, Long + 2.f * E, T + 2.f * E); DrawRect(Edge, X + Gap - E, Y - T * .5f - E, Long + 2.f * E, T + 2.f * E);
			DrawRect(Edge, X - T * .5f - E, Y - Gap - Long - E, T + 2.f * E, Long + 2.f * E); DrawRect(Edge, X - T * .5f - E, Y + Gap - E, T + 2.f * E, Long + 2.f * E);
			DrawRect(C, X - Gap - Long, Y - T * .5f, Long, T); DrawRect(C, X + Gap, Y - T * .5f, Long, T);
			DrawRect(C, X - T * .5f, Y - Gap - Long, T, Long); DrawRect(C, X - T * .5f, Y + Gap, T, Long);
		}
		// the red dot in the sight of the rifle
		if (Me.ThroughEyes() && Me.Holds() == EJadeGun::Rifle && !Me.Loading() && Me.Aimed() > .8f) for (const float D : { 7.f, 4.f }) DrawRect(FLinearColor(1.f, .06f, .03f, D > 5.f ? .30f : .95f), X - D * .5f * K, Y - D * .5f * K, D * K, D * K);
	}
	else DrawRect(FLinearColor(1.f, 1.f, 1.f, .7f), X - 1.5f * K, Y - 1.5f * K, 3.f * K, 3.f * K);
	if (const float M = Me.MarkLeft(); M > 0.f)
	{
		const FLinearColor C = Me.MarkStrong() ? FLinearColor(1.f, .16f, .12f, M) : FLinearColor(1.f, 1.f, 1.f, M);
		const float In = (7.f + 5.f * (1.f - M)) * K, Out = In + (Me.MarkStrong() ? 12.f : 9.f) * K;
		for (const float SX : { -1.f, 1.f }) for (const float SY : { -1.f, 1.f }) DrawLine(X + SX * In, Y + SY * In, X + SX * Out, Y + SY * Out, C, 2.2f * K);
	}
	if (const TCHAR* Now = Me.Words(); *Now) Say(Now, X, H * .60f, 1.4f * K, Pink, true);
	const float RX = W - 330.f * K, Low = H - 100.f * K;
	if (Me.HasRifle() || Me.Arms.Mines > 0) DrawRect(FLinearColor(0.f, 0.f, 0.f, .38f), RX - 18.f * K, Low - 36.f * K, 300.f * K, (Me.Arms.Mines > 0 ? 112.f : 84.f) * K);
	if (Me.HasRifle())
	{
		Say(G.Name, RX, Low - 26.f * K, 1.05f * K, Soft);
		if (Me.Holds() == EJadeGun::Hose) Say(TEXT("E   Hang it up"), RX, Low + 4.f * K, 1.05f * K, White);
		if (G.Of > 0)
		{
			const int32 Rest = Me.Arms.Rest(Me.Holds());
			Say(Me.Loading() ? FString(TEXT("Reloading")) : FString::Printf(TEXT("%d / %s"), Me.RoundsLeft(), Rest < 0 ? *FString::FromInt(G.Of) : *FString::FromInt(Rest)), RX, Low, 1.7f * K, Me.RoundsLeft() == 0 && !Me.Loading() ? FLinearColor(1.f, .25f, .2f, 1.f) : White);
		}
	}
	if (Me.Arms.Mines > 0) Say(FString::Printf(TEXT("Q   Claymore   %d"), Me.Arms.Mines), RX, Low + 42.f * K, .95f * K, Soft);
	if (!Me.Near() && !Me.Riding()) if (const AJadeMine* M = AJadeMine::Near(*GetWorld(), Me.GetActorLocation())) Say(TEXT("E   Take the claymore back"), X, H * .69f, 1.4f * K, White, true);
}

/** Everything that hangs in the wardrobe of whoever is played, and she wears it at once. */
void AJadeHUD::Wardrobe(AJadeCharacter& Me, float W, float H, float K)
{
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	const TConstArrayView<JadeOutfits::FOutfit> All = JadeOutfits::Of(Me.Person());
	const FLinearColor Pink(1.f, .45f, .62f, 1.f), Soft(1.f, 1.f, 1.f, .8f);
	const float X = 90.f * K, Line = 36.f * K, Top = H * .5f - Line * All.Num() * .5f - 75.f * K;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .5f), 40.f * K, Top - 120.f * K, 460.f * K, Line * All.Num() + 390.f * K);
	Say(FString::Printf(TEXT("%s's clothes"), JadeMoves::Bodies[Me.Person()].Name), X, Top - 95.f * K, 1.9f * K, FLinearColor::White);
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const bool bOn = I == Me.Outfit();
		if (bOn) DrawRect(Pink, X - 22.f * K, Top + Line * I + 5.f * K, 6.f * K, Line - 12.f * K);
		Say(All[I].Name, X, Top + Line * I, (bOn ? 1.35f : 1.2f) * K, bOn ? Pink : Soft);
	}
	float Low = Top + Line * All.Num() + 14.f * K;
	Say(FString::Printf(TEXT("Q E   Hair:  %s"), JadeHairs::Styles[Me.NextStyle()].Name), X, Low, 1.1f * K, FLinearColor::White);
	Say(FString::Printf(TEXT("Z X   Color:  %s"), JadeHairs::Shades[Me.NextShade()].Name), X, Low + 34.f * K, 1.1f * K, FLinearColor::White);
	Swatches(Me, Me.NextShade(), X, Low + 74.f * K, K);
	Low += 170.f * K;
	Say(TEXT("W S or wheel   Choose      A D   Turn"), X, Low, .95f * K, Soft);
	Say(TEXT("1 - 4   Person      Enter   Done"), X, Low + 32.f * K, .95f * K, Soft);
	const int32 Style = (Hit(EKeys::E) ? 1 : 0) - (Hit(EKeys::Q) ? 1 : 0), Shade = (Hit(EKeys::X) ? 1 : 0) - (Hit(EKeys::Z) ? 1 : 0);
	if (Style || Shade) Me.WishHair(Me.NextStyle() + Style, Me.NextShade() + Shade, .12f);
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 I = 0; I < FMath::Min(4, static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Bodies))); ++I) if (Hit(Digits[I])) { Me.Become(I); return; }
	const int32 Step = (Hit(EKeys::S) || Hit(EKeys::Down) || Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::W) || Hit(EKeys::Up) || Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0);
	if (Step) Me.Wear((Me.Outfit() + Step + All.Num()) % All.Num());
	const auto Held = [this](const FKey& Key) { return PlayerOwner->IsInputKeyDown(Key) ? 1.f : 0.f; };
	Me.DressTurn += (Held(EKeys::D) + Held(EKeys::Right) - Held(EKeys::A) - Held(EKeys::Left)) * 130.f * GetWorld()->GetDeltaSeconds() + PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX) * 130.f * GetWorld()->GetDeltaSeconds();
	if (Hit(EKeys::Enter) || Hit(EKeys::Escape) || Hit(EKeys::C) || Hit(EKeys::Gamepad_FaceButton_Right)) { bDress = false; Me.Dress(false); }
}

/** In the car that drives itself: where to? */
void AJadeHUD::Trip(const AJadeCar& Car, float W, float H, float K)
{
	const TArray<FJadeRoads::FPlace>& Places = FJadeRoads::Get().Places;
	const FJadeWay& Way = Car.Way();
	const FLinearColor Pink(1.f, .45f, .62f, 1.f), Soft(1.f, 1.f, 1.f, .8f);
	if (Way.Moving() && Places.IsValidIndex(Way.To))
	{
		const float Miles = Way.Metres() / 1609.34f, Seconds = Way.Seconds();
		Say(Places[Way.To].Name, W * .5f, 50.f * K, 1.7f * K, Pink, true);
		Say(FString::Printf(TEXT("%s      %s"), *(Miles < .12f ? FString::Printf(TEXT("%d ft"), FMath::RoundToInt(Way.Metres() * .328084f) * 10) : FString::Printf(TEXT("%.1f mi"), Miles)), *(Seconds < 55.f ? FString::Printf(TEXT("%d s"), FMath::Max(5, FMath::RoundToInt(Seconds / 5.f) * 5)) : FString::Printf(TEXT("%d min"), FMath::RoundToInt(Seconds / 60.f)))), W * .5f, 95.f * K, 1.1f * K, FLinearColor::White, true);
		if (Car.Who() == Car.Own()) Say(TEXT("Space   Stop here"), W * .5f, 128.f * K, .95f * K, Soft, true);
		return;
	}
	if (Way.Arrived > 0.f && Places.IsValidIndex(Way.Last)) Say(FString::Printf(TEXT("%s. Here we are."), *Places[Way.Last].Name), W * .5f, 50.f * K, 1.6f * K, Pink, true);
	if (Car.Who() != Car.Own() || Places.IsEmpty()) return;
	const float X = 90.f * K, Line = 34.f * K, Top = H * .5f - Line * Places.Num() * .5f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .5f), 40.f * K, Top - 85.f * K, 400.f * K, Line * Places.Num() + 150.f * K);
	Say(TEXT("Where to?"), X, Top - 65.f * K, 1.7f * K, FLinearColor::White);
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		const bool bOn = I == Car.Picked();
		if (bOn) DrawRect(Pink, X - 22.f * K, Top + Line * I + 5.f * K, 6.f * K, Line - 12.f * K);
		Say(Places[I].Name, X, Top + Line * I, (bOn ? 1.3f : 1.15f) * K, bOn ? Pink : Soft);
	}
	Say(TEXT("W S or wheel   Choose      Enter   Go"), X, Top + Line * Places.Num() + 20.f * K, .95f * K, Soft);
}

void AJadeHUD::DrawHUD()
{
	Super::DrawHUD();
	// another window is in front: few pictures a second, so that the computer has its strength for that one
	static const bool bTour = FString(FCommandLine::Get()).Contains(TEXT("JadeTour"));
	if (const bool bAway = !bTour && !bBusy && !FApp::HasFocus(); bAway != bResting) { bResting = bAway; if (IConsoleVariable* Most1 = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))) Most1->Set(bAway ? 20.f : 0.f, ECVF_SetByCode); }
	if (!Canvas || !PlayerOwner) return;
	const float W = Canvas->ClipX, H = Canvas->ClipY, K = H / 1080.f;
	const FLinearColor White(1.f, 1.f, 1.f, .95f), Soft(1.f, 1.f, 1.f, .72f);
	if (bBusy) { Prepare(W, H, K); return; }
	if (bDress)
	{
		AJadeCharacter* Me = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
		if (Me && !Me->Lying()) { Wardrobe(*Me, W, H, K); return; }
		if (Me) Me->Dress(false);
		bDress = false;
	}
	if (bFight)
	{
		AJadeCharacter* Me = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
		if (Me && !Me->Lying() && !AJadeBattle::Of(GetWorld())) { FightMenu(*Me, W, H, K); return; }
		if (Me && !AJadeBattle::Of(GetWorld())) Me->ShowSail(false);
		bFight = false;
	}
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::Escape) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) { if (bPaused && (bLast || bRace || bCourt)) bLast = bRace = bCourt = false; else Pause(!bPaused); }
	AJadeLast* Game = AJadeLast::Of(GetWorld());
	AJadeRace* Track = AJadeRace::Of(GetWorld());
	AJadeBattle* Battle = AJadeBattle::Of(GetWorld());
	AJadeTennis* Match = AJadeTennis::Of(GetWorld());
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	const bool bTwo = Link && Link->Together();
	if (bPaused)
	{
		if (UGameplayStatics::IsGamePaused(this) == bTwo) UGameplayStatics::SetGamePaused(this, !bTwo);
		if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::Q)) UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .55f), 0.f, 0.f, W, H);
		if (bLast) { LastMenu(W, H, K); return; }
		if (bRace) { RaceMenu(W, H, K); return; }
		if (bCourt) { TennisMenu(W, H, K); return; }
		Say(bTwo ? TEXT("Menu") : TEXT("Paused"), W * .5f, H * .27f, 3.f * K, White, true);
		AJadeCharacter* Me = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
		if (const AJadeCar* In = Cast<AJadeCar>(PlayerOwner->GetPawn())) Me = In->Own();
		const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
		constexpr int32 People = static_cast<int32>(UE_ARRAY_COUNT(JadeMoves::Bodies));
		for (int32 I = 0; Me && I < FMath::Min(People, 4); ++I)
		{
			if (!bTyping && !Match && PlayerOwner->WasInputKeyJustPressed(Digits[I])) Me->Become(I);
			const bool bOwn = Me->Person() == I;
			Say(FString::Printf(TEXT("%d   %s"), I + 1, JadeMoves::Bodies[I].Name), W * .5f + (I - (FMath::Min(People, 4) - 1) * .5f) * 190.f * K, H * .39f, (bOwn ? 1.7f : 1.4f) * K, bOwn ? FLinearColor(1.f, .45f, .62f, 1.f) : Soft, true);
		}
		Two(W, H, K);
		if (Game)
		{
			Say(TEXT("L   Leave Last Stop"), W * .5f, H * .435f, 1.4f * K, White, true);
			if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::L)) { Pause(false); Game->Leave(); return; }
		}
		else if (Match)
		{
			Say(TEXT("T   Leave the match"), W * .5f, H * .435f, 1.4f * K, White, true);
			if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::T)) { Pause(false); Match->Leave(); return; }
		}
		else if (Battle)
		{
			Say(Battle->Thinks() ? TEXT("N   New round          B   Leave the battle") : TEXT("B   Leave the battle"), W * .5f, H * .435f, 1.4f * K, White, true);
			if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::B)) { Pause(false); Battle->Leave(); return; }
			if (!bTyping && Battle->Thinks() && PlayerOwner->WasInputKeyJustPressed(EKeys::N)) { Pause(false); Battle->Again(); return; }
		}
		else if (Track)
		{
			Say(Track->Thinks() ? TEXT("B   Start again          R   Leave the race") : TEXT("R   Leave the race"), W * .5f, H * .435f, 1.4f * K, White, true);
			if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::R)) { Pause(false); Track->Leave(); return; }
			if (!bTyping && Track->Thinks() && PlayerOwner->WasInputKeyJustPressed(EKeys::B)) { Pause(false); Track->Again(); return; }
		}
		else
		{
			AJadeCharacter* Foot = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
			const bool bMay = Foot && (!bTwo || Link->Hosting());
			Say(FString(Foot ? TEXT("C   Clothes          ") : TEXT("")) + (bMay ? TEXT("L   Last Stop          ") : TEXT("")) + TEXT("R   Race track") + (Foot ? TEXT("          T   Tennis          B   Battle royale") : TEXT("")), W * .5f, H * .435f, 1.4f * K, White, true);
			if (Foot && !bTyping && !Foot->Lying() && PlayerOwner->WasInputKeyJustPressed(EKeys::T)) { bCourt = true; Row = 0; Court.Read(); return; }
			if (bMay && !bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::L)) { bLast = true; return; }
			if (!bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::R)) { bRace = true; Row = 0; Rules.Read(); return; }
			if (Foot && !bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::B)) { Pause(false); bFight = true; Row = 0; Brawl.Read(); Foot->Design.Read(); Foot->ShowSail(true); return; }
			if (Foot && !bTyping && PlayerOwner->WasInputKeyJustPressed(EKeys::C)) { Pause(false); bDress = true; Foot->Dress(true); return; }
		}
		Say(TEXT("Esc   Keep playing"), W * .5f, H * .70f, 1.4f * K, White, true);
		Say(TEXT("Q   Quit"), W * .5f, H * .75f, 1.4f * K, White, true);
		return;
	}
	Told += GetWorld()->GetDeltaSeconds();
	if (Link) Beside(*Link, W, H, K);

	Invited(W, H, K);
	if (Match) { Tennis(*Match, W, H, K); return; }
	if (Game) { Last(*Game, W, H, K); return; }
	if (Track) { Race(*Track, W, H, K); return; }
	if (Battle) { Fight(*Battle, W, H, K); return; }
	if (AJadeCharacter* Seated = Cast<AJadeCharacter>(PlayerOwner->GetPawn()); Seated && Seated->Sits.Where) { if (AJadeArcade::Here(Seated->Sits.Where)) Arcade(*Seated, W, H, K); else Salon(*Seated, W, H, K); return; }
	if (const AJadeCharacter* Jade = Cast<AJadeCharacter>(PlayerOwner->GetPawn()))
	{
		if (const FJadeSkate& Board = Jade->Deck; Board.SaysLeft > 0.f && !Board.Says.IsEmpty())
		{
			const float Seen = FMath::Min(1.f, Board.SaysLeft * 3.f);
			Say(Board.Says, W * .5f, H * .13f, (Board.Says.Len() > 40 ? 1.7f : 2.3f) * K, Board.bBad ? FLinearColor(1.f, .36f, .30f, Seen) : FLinearColor(1.f, 1.f, 1.f, Seen), true);
			if (!Board.More.IsEmpty()) Say(Board.More, W * .5f, H * .13f + 52.f * K, 1.7f * K, FLinearColor(1.f, .45f, .62f, Seen), true);
		}
		if (Jade->Skates())
		{
			Say(FString::Printf(TEXT("%d"), FMath::RoundToInt32(Jade->Deck.Ride.Speed() * 2.237)), W - 200.f * K, H - 150.f * K, 3.2f * K, White);
			Say(TEXT("mph"), W - 198.f * K, H - 70.f * K, 1.2f * K, Soft);
			Say(TEXT("W   Push      Shift   Faster      S   Brake      A D   Turn      Hold Space, let go   Jump      Q  E   Tricks in the air      C   Grab      J   Get off"), 40.f * K, H - 60.f * K, .95f * K, Soft);
			return;
		}
		if (!Jade->Lying() && JadePark::Inside(Jade->GetActorLocation().X * .01, Jade->GetActorLocation().Y * .01, 1.5)) Say(TEXT("J   Get out the skateboard"), W * .5f, H * .70f, 1.3f * K, White, true);
		Armed(*Jade, W, H, K);
		if (Jade->Scoped()) return;
		if (!Jade->Near() && !Jade->Lying() && JadeCourt::Inside(Jade->GetActorLocation(), 1.))
		{
			Say(TEXT("E   Play tennis"), W * .5f, H * .70f, 1.3f * K, White, true);
			if (PlayerOwner->WasInputKeyJustPressed(EKeys::E)) { Pause(true); bCourt = true; Row = 0; Court.Read(); return; }
		}
		if (const AJadeSalon* Shop = AJadeSalon::Of(this); Shop && Shop->Free(*Jade) >= 0) Say(TEXT("E   Take a seat and get your hair done"), W * .5f, H * .70f, 1.3f * K, White, true);
		if (const AJadeArcade* Hall = AJadeArcade::Of(this)) if (const TCHAR* What = Hall->Offers(*Jade); *What) Say(FString(TEXT("E   ")) + What, W * .5f, H * .70f, 1.3f * K, White, true);
		if (const AJadeHose* Hose = AJadeHose::Of(this))
		{
			if (const TCHAR* What = Hose->Offers(*Jade); *What) Say(FString(TEXT("E   ")) + What, W * .5f, H * (Jade->Near() ? .665f : .70f), 1.3f * K, White, true);
			if (const FString Seen = Hose->Readout(); !Seen.IsEmpty() && Jade->Holds() == EJadeGun::Hose) Say(Seen, W * .5f, H * .56f, 1.5f * K, White, true);
		}
		if (const AJadeCar* By = Jade->Near())
		{
			Say(FString::Printf(TEXT("F   %s the %s"), By->Sort() == AJadeCar::ESort::Bike || By->Sort() == AJadeCar::ESort::Quad ? (By->Taken() ? TEXT("Get on behind on") : TEXT("Get on")) : By->Taken() ? TEXT("Ride along in") : TEXT("Get in"), By->Spec().Name), W * .5f, H * .70f, 1.3f * K, White, true);
			const FString Else = By->Offers(Jade->GetActorLocation());
			if (!Else.IsEmpty() && Jade->Holds() != EJadeGun::Hose) Say(TEXT("E   ") + Else, W * .5f, H * .735f, 1.3f * K, White, true);
		}
		const float Fade = FMath::Clamp(14.f - Told, 0.f, 1.f);
		if (Fade > 0.f)
		{
			const TCHAR* Lines[] = { TEXT("W A S D   Walk      Shift   Sprint"), TEXT("Space   Jump      C   Crouch      Hold Ctrl   Lie down, dive"), TEXT("Mouse   Look, shoot, aim      R   Reload      1   Rifle      2   Pistol      3   Knife      4   Sniper rifle      Q   Claymore"), TEXT("V   View      X   Other shoulder      F   Car      J   Skateboard      Esc   Person, two players, quit") };
			for (int32 I = 0; I < 4; ++I) Say(Lines[I], 40.f * K, H - (190.f - 38.f * I) * K, 1.05f * K, FLinearColor(1.f, 1.f, 1.f, .8f * Fade));
		}
	}
	else if (const AJadeCar* Car = Cast<AJadeCar>(PlayerOwner->GetPawn()))
	{
		Say(FString::Printf(TEXT("%d"), FMath::RoundToInt(Car->MilesPerHour())), W - 260.f * K, H - 150.f * K, 3.2f * K, White);
		const AJadeCar::ESort Sort = Car->Sort();
		const bool bBike = Sort == AJadeCar::ESort::Bike || Sort == AJadeCar::ESort::Quad;
		Say(Sort == AJadeCar::ESort::Copter ? FString::Printf(TEXT("mph      %d ft high"), FMath::RoundToInt(Car->Feet())) : Sort == AJadeCar::ESort::Pod ? FString(TEXT("mph")) : FString::Printf(TEXT("mph      gear %d"), Car->Gear()), W - 258.f * K, H - 70.f * K, 1.f * K, Soft);
		Say(Car->Spec().Name, W - 258.f * K, H - 190.f * K, 1.4f * K, FLinearColor(1.f, .45f, .62f, 1.f));
		if (Sort == AJadeCar::ESort::Pod) Trip(*Car, W, H, K);
		if (Car->Own() && Car->Who() != Car->Own()) { Say(TEXT("V   View      Mouse   Look      F   Get out"), 40.f * K, H - 60.f * K, .95f * K, Soft); return; }
		if (Sort == AJadeCar::ESort::Copter) { Say(FString(TEXT("Space   Up      C   Down      W S   Forward, back      A D   Turn      V   View      L   Light      ")) + (Car->Flying() ? TEXT("Land to get out") : TEXT("F   Get out")), 40.f * K, H - 60.f * K, .95f * K, Soft); return; }
		if (Sort == AJadeCar::ESort::Pod) { Say(TEXT("It drives by itself      V   View      Mouse   Look      L   Lights      F   Get out when it stands"), 40.f * K, H - 60.f * K, .95f * K, Soft); return; }
		if (bBike) { Say(TEXT("W S   Gas, brake      A D   Lean and steer      Space   Rear brake      V   View      L   Light      R   Back on its wheels      F   Get off"), 40.f * K, H - 60.f * K, .95f * K, Soft); return; }
		Say(FString(TEXT("W S   Gas, brake      A D   Steer      Space   Handbrake      V   View      L   Lights      ")) + (Car->HasTop() ? TEXT("T   Top      ") : TEXT("")) + TEXT("R   Back on its wheels      F   Get out"), 40.f * K, H - 60.f * K, .95f * K, Soft);
		if (Car->InShop()) Say(TEXT("Q   E   Paint color"), W * .5f, H * .70f, 1.3f * K, White, true);
	}
}
