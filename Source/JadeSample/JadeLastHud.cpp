// What stands on the screen in the game Last Stop: points, chain and pot, wave, the place where points count double, health, cards, and words where somebody was hit.
#include "JadeGame.h"
#include "JadeCharacter.h"
#include "JadeLast.h"
#include "JadeLink.h"
#include "JadeMoves.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const FLinearColor Pale(1.f, 1.f, 1.f, .95f), Dim(1.f, 1.f, 1.f, .62f), Amber(1.f, .66f, .16f, 1.f), Red(1.f, .16f, .12f, 1.f), Green(.42f, 1.f, .55f, 1.f), Shade(0.f, 0.f, 0.f, .46f);
	FString Big(int64 N) { return FText::AsNumber(N, &FNumberFormattingOptions::DefaultWithGrouping()).ToString(); }
	FString Minutes(float S) { const int32 N = FMath::Max(0, FMath::CeilToInt(S)); return FString::Printf(TEXT("%d:%02d"), N / 60, N % 60); }
	FLinearColor Mood(int32 M) { return M > 0 ? Amber : M < 0 ? Red : Pale; }
	FLinearColor Fade(FLinearColor C, float A) { C.A *= FMath::Clamp(A, 0.f, 1.f); return C; }
}

/** One line in several colors, around a middle. */
void AJadeHUD::Middle(const TArray<TPair<FString, FLinearColor>>& Parts, float X, float Y, float Size)
{
	float Sum = 0.f;
	TArray<float> Wides;
	for (const auto& P : Parts) { float W = 0.f, H = 0.f; GetTextSize(P.Key, W, H, GEngine->GetLargeFont(), Size); Wides.Add(W); Sum += W; }
	X -= Sum * .5f;
	for (int32 I = 0; I < Parts.Num(); ++I) { Say(Parts[I].Key, X, Y, Size, Parts[I].Value); X += Wides[I]; }
}

/** How hard? Out of the menu. */
void AJadeHUD::LastMenu(float W, float H, float K)
{
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	const float X = W * .5f;
	int32 Was = 1;
	FString Record;
	GConfig->GetInt(TEXT("Jade"), TEXT("LastLevel"), Was, GGameUserSettingsIni);
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	Say(TEXT("Last Stop"), X, H * .20f, 3.f * K, Amber, true);
	Say(TEXT("The dead come up into Harbor Street station, wave after wave."), X, H * .30f, 1.25f * K, Pale, true);
	Say(TEXT("Collect points, put them away in time, and pick an upgrade after every wave."), X, H * .335f, 1.25f * K, Pale, true);
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three };
	for (int32 I = 0; I < 3; ++I)
	{
		Say(FString::Printf(TEXT("%d   %s"), I + 1, JadeDead::Levels[I].Name), X + (I - 1) * 260.f * K, H * .43f, (I == Was ? 1.9f : 1.6f) * K, I == Was ? Amber : Pale, true);
		if (Hit(Digits[I]) || (I == Was && Hit(EKeys::Enter))) { Pause(false); AJadeLast::Open(*GetWorld(), I); return; }
	}
	if (GConfig->GetString(TEXT("Jade"), TEXT("LastBest"), Record, GGameUserSettingsIni)) { int32 At = 0; GConfig->GetInt(TEXT("Jade"), TEXT("LastWave"), At, GGameUserSettingsIni); Say(FString::Printf(TEXT("Your best: %s points, wave %d"), *Big(FCString::Atoi64(*Record)), At), X, H * .50f, 1.2f * K, Dim, true); }
	Say(Link && Link->Together() ? TEXT("Everybody in your game comes along.") : TEXT("Alone. For up to four, start a game with a code first (Esc, then H)."), X, H * .545f, 1.1f * K, Dim, true);
	const TCHAR* Lines[] = { TEXT("B   Put your points away          G   Throw a flare: the dead walk into it          F   Flashlight"), TEXT("T   Overdrive, when it is charged          Y   Roulette for 1,500 points          E   Boxes, help a friend up") };
	for (int32 I = 0; I < 2; ++I) Say(Lines[I], X, H * (.62f + .035f * I), 1.05f * K, Dim, true);
	Say(TEXT("Esc   Back"), X, H * .75f, 1.4f * K, Pale, true);
}

void AJadeHUD::Last(AJadeLast& G, float W, float H, float K)
{
	using EPhase = AJadeLast::EPhase;
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	const AJadeCharacter* Me = Link ? Link->Own() : nullptr;
	if (!Me) return;
	const FJadeScore& S = G.Score;
	K *= 1.2f;                                                     // read in the middle of a fight
	const float Mid = W * .5f, Now = GetWorld()->GetTimeSeconds();
	const auto Bar1 = [this, K](float X, float Y, float Wide, float Tall, float Full, const FLinearColor& C) { DrawRect(FLinearColor(1.f, 1.f, 1.f, .16f), X, Y, Wide, Tall); DrawRect(C, X, Y, Wide * FMath::Clamp(Full, 0.f, 1.f), Tall); };
	const auto Right = [this](const FString& Text, float X, float Y, float Size, const FLinearColor& C) { float TW = 0.f, TH = 0.f; GetTextSize(Text, TW, TH, GEngine->GetLargeFont(), Size); Say(Text, X - TW, Y, Size, C); };

	// blows, and how little is left
	if (Me->Struck() > 0.f) DrawRect(FLinearColor(.6f, .01f, .01f, .26f * Me->Struck()), 0.f, 0.f, W, H);
	if (!Me->Lying() && Me->Health() < 30.f) { const float A = .10f + .07f * FMath::Sin(Now * 6.6f); for (int32 I = 0; I < 6; ++I) { const float B = (1.f - I / 6.f) * A, T = 26.f * K; DrawRect(FLinearColor(.5f, 0.f, 0.f, B), 0.f, I * T, W, T); DrawRect(FLinearColor(.5f, 0.f, 0.f, B), 0.f, H - (I + 1) * T, W, T); } }
	if (G.Over > 0.f) for (int32 I = 0; I < 4; ++I) { const float T = 12.f * K, A = .16f * (1.f - I / 4.f); DrawRect(Fade(Amber, A), I * T, 0.f, T, H); DrawRect(Fade(Amber, A), W - (I + 1) * T, 0.f, T, H); }
	for (const FVector2f& A : G.Arcs)
	{
		const FLinearColor C = Fade(Red, 1.f - A.Y / 1.3f);
		FVector2D Was = FVector2D::ZeroVector;
		for (int32 I = 0; I <= 8; ++I) { const float T = FMath::DegreesToRadians(A.X + (I - 4) * 5.f); const FVector2D P(Mid + FMath::Sin(T) * 190.f * K, H * .5f - FMath::Cos(T) * 190.f * K); if (I) DrawLine(Was.X, Was.Y, P.X, P.Y, C, 9.f * K); Was = P; }
	}

	// words where somebody was hit
	for (const AJadeLast::FWord& P : G.Words)
	{
		if (P.T > 1.25f) continue;
		const FVector At = Project(P.At);
		if (At.Z <= 0.) continue;
		const float A = 1.f - FMath::Square(P.T / 1.25f), Up = 74.f * K * (1.f - FMath::Exp(-P.T * 3.f)), Size = (P.bBig ? 1.75f : 1.1f) * K * (1.f + .35f * FMath::Max(0.f, 1.f - P.T * 9.f));
		const FLinearColor C = P.bHead ? Red : P.bBig ? Amber : Pale;
		Say(P.Points, At.X + 26.f * K, At.Y - Up - 20.f * K, Size, Fade(C, A));
		if (P.bBig) Say(P.Words, At.X + 26.f * K, At.Y - Up + 18.f * K, .95f * K, Fade(Pale, A));
	}

	// points, on the left
	const float L = 44.f * K;
	const FLinearColor Plate(0.f, 0.f, 0.f, .38f);
	DrawRect(Plate, 24.f * K, 24.f * K, 336.f * K, (S.Pot > 0 ? 246.f : S.Chain > 0 || S.Two() ? 184.f : 94.f) * K);
	Say(FString::Printf(TEXT("BEST   %s"), *Big(FMath::Max(G.Best, S.All()))), L, 34.f * K, .95f * K, Dim);
	Say(Big(S.All()), L, 54.f * K, 3.1f * K, Pale);
	if (S.Chain > 0 || S.Two())
	{
		Say(FString::Printf(TEXT("x%d"), S.Times() * (S.Two() ? 2 : 1)), L, 128.f * K, 2.4f * K, Amber);
		Say(FString::Printf(TEXT("%d IN A ROW"), S.Chain), L + 108.f * K, 132.f * K, 1.05f * K, Pale);
		Say(S.Next() ? FString::Printf(TEXT("%d TO x%d"), S.Next(), S.Times() + 1) : FString(TEXT("HIGHEST")), L + 108.f * K, 156.f * K, .85f * K, Dim);
		Bar1(L, 190.f * K, 280.f * K, 6.f * K, S.Chain ? S.Left / S.Long() : 0.f, S.Left < 2.f ? Red : Amber);
	}
	if (S.Pot > 0) { Say(FString::Printf(TEXT("+%s"), *Big(S.Pot)), L, 204.f * K, 1.5f * K, Amber); Say(TEXT("B   Put away"), L, 240.f * K, .95f * K, S.Pot > 6000 && FMath::Frac(Now * 1.6f) < .5f ? Amber : Dim); }

	// the wave, on the right
	const float R = W - 44.f * K;
	DrawRect(Plate, W - 304.f * K, 24.f * K, 280.f * K, 128.f * K);
	Right(FString::Printf(TEXT("WAVE   %d"), FMath::Max(G.Wave, 1)), R, 34.f * K, 2.3f * K, Pale);
	if (G.Phase() == EPhase::Wave) Right(FString::Printf(TEXT("%d LEFT"), G.Left), R, 88.f * K, 1.3f * K, G.Left < 6 ? Amber : Pale);
	Right(FString::Printf(TEXT("%s      %s"), JadeDead::Levels[G.Level].Name, *Minutes(FMath::FloorToFloat(G.Clock))), R, 122.f * K, .95f * K, Dim);
	float Far = 0.f, Turned = 0.f;
	if (G.Phase() == EPhase::Wave && G.ZoneWay(Far, Turned))
	{
		const bool bIn = Far <= 0.f;
		const float Y = 34.f * K, T = FMath::DegreesToRadians(Turned), Long = 17.f * K;
		DrawRect(Plate, Mid - 230.f * K, 24.f * K, 460.f * K, 78.f * K);
		Say(FString::Printf(TEXT("DOUBLE POINTS      %s"), *G.ZoneName().ToUpper()), Mid, Y, 1.15f * K, bIn ? Amber : Pale, true);
		const FVector2D C(Mid - 78.f * K, Y + 47.f * K), F(FMath::Sin(T), -FMath::Cos(T)), D(-F.Y, F.X);
		if (!bIn) { const FVector2D Tip = C + F * Long, A = C - F * Long * .7 + D * Long * .62, B = C - F * Long * .7 - D * Long * .62; DrawLine(Tip.X, Tip.Y, A.X, A.Y, Amber, 4.f * K); DrawLine(Tip.X, Tip.Y, B.X, B.Y, Amber, 4.f * K); DrawLine(A.X, A.Y, C.X, C.Y, Amber, 4.f * K); DrawLine(B.X, B.Y, C.X, C.Y, Amber, 4.f * K); }
		Say(bIn ? FString::Printf(TEXT("YOU ARE IN IT      %s"), *Minutes(G.ZoneLeft)) : FString::Printf(TEXT("%d ft      %s"), FMath::RoundToInt(Far * 3.28084f), *Minutes(G.ZoneLeft)), bIn ? Mid : Mid + 16.f * K, Y + 32.f * K, 1.05f * K, bIn ? Amber : Dim, true);
	}

	// the friend
	for (int32 I = 0, N = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* Them = G.Mate(I))
	{
		const AJadeLast::FMate& M = G.Mates[I];
		const float Y = (300.f + 92.f * N++) * K;
		const TCHAR* Name = JadeMoves::Bodies[FMath::Max(Them->Person(), 0)].Name;
		DrawRect(Plate, 24.f * K, Y - 6.f * K, 336.f * K, (Them->Lying() ? 90.f : 64.f) * K);
		Say(Name, L, Y, 1.2f * K, Them->Lying() ? Red : Pale);
		Say(FString::Printf(TEXT("%s      %d down"), *Big(M.Points), M.Kills), L, Y + 30.f * K, .95f * K, Dim);
		if (Them->Lying()) Say(M.bOut ? TEXT("Out until the next wave") : TEXT("Needs help. Hold E beside them"), L, Y + 56.f * K, .95f * K, Red);
	}

	// health and what is in the hands, below
	const float Low = H - 74.f * K;
	DrawRect(Plate, 24.f * K, Low - 36.f * K, 366.f * K, 92.f * K);
	DrawRect(Plate, W - 344.f * K, Low - 104.f * K, 320.f * K, 160.f * K);
	const FLinearColor Well = Me->Health() > 60.f ? Pale : Me->Health() > 30.f ? Amber : Red;
	Say(FString::Printf(TEXT("%d"), FMath::CeilToInt(Me->Health())), L, Low - 26.f * K, 2.1f * K, Well);
	for (int32 I = 0; I < 10; ++I) Bar1(L + (98.f + I * 27.f) * K, Low, 23.f * K, 11.f * K, (Me->Health() - I * 10.f) / 10.f, Well);
	Say(FString::Printf(TEXT("G   Flare   %d            F   Light"), G.FlareCount), L, Low + 26.f * K, .95f * K, G.FlareCount ? Pale : Dim);
	if (Me->HasRifle() || Me->Arms.Spare >= 0)
	{
		Right(Me->Loading() ? FString(TEXT("Reloading")) : FString::Printf(TEXT("%d"), Me->RoundsLeft()), R - 96.f * K, Low - 34.f * K, (Me->Loading() ? 1.4f : 2.7f) * K, Me->RoundsLeft() < 8 && !Me->Loading() ? Red : Pale);
		Say(FString::Printf(TEXT("%d"), FMath::Max(0, Me->Arms.Spare)), R - 78.f * K, Low - 6.f * K, 1.4f * K, Me->Arms.Spare < 30 ? Red : Dim);
	}
	const bool bFull = S.Charge >= 1.f;
	const float BX = R - 280.f * K;
	Say(G.Over > 0.f ? TEXT("OVERDRIVE") : TEXT("T   OVERDRIVE"), BX, Low - 94.f * K, 1.f * K, G.Over > 0.f || bFull ? Amber : Dim);
	Bar1(BX, Low - 64.f * K, 280.f * K, 7.f * K, G.Over > 0.f ? G.Over / G.OverAll : S.Charge, G.Over > 0.f || (bFull && FMath::Frac(Now * 2.f) < .6f) ? Amber : Pale);
	if (G.WheelReady()) Say(TEXT("Y   ROULETTE   1,500"), BX, Low + 26.f * K, .95f * K, Pale);

	// the middle of the picture
	if (Me->HasRifle() && !Me->Lying() && G.Cards.IsEmpty() && G.Phase() != EPhase::Done)
	{
		const float Gap = FMath::Lerp(Me->Sprinting() ? 22.f : 12.f, 4.f, Me->Aimed()) * K, Long = 9.f * K, Y = H * .5f;
		const FLinearColor C(1.f, 1.f, 1.f, .85f * (1.f - .9f * Me->Aimed()));
		DrawLine(Mid - Gap - Long, Y, Mid - Gap, Y, C, 1.6f * K); DrawLine(Mid + Gap, Y, Mid + Gap + Long, Y, C, 1.6f * K);
		DrawLine(Mid, Y - Gap - Long, Mid, Y - Gap, C, 1.6f * K); DrawLine(Mid, Y + Gap, Mid, Y + Gap + Long, C, 1.6f * K);
	}
	if (G.Wheel.Left > 0.f) { DrawRect(Shade, Mid - 330.f * K, H * .365f, 660.f * K, 62.f * K); Say(G.Wheel.Text, Mid, H * .365f + 13.f * K, 1.7f * K, Mood(G.Wheel.Mood), true); }
	if (G.Streak.Left > 0.f) Say(G.Streak.Text, Mid, H * .30f, 2.f * K, Fade(Amber, G.Streak.Left * 2.f), true);
	if (G.Note.Left > 0.f) Say(G.Note.Text, Mid, H * .66f, 1.3f * K, Fade(Mood(G.Note.Mood), G.Note.Left * 2.f), true);
	if (!G.Offer.IsEmpty()) { Say(G.Offer, Mid, H * .72f, 1.3f * K, Pale, true); if (G.Held > 0.f) Bar1(Mid - 150.f * K, H * .72f + 42.f * K, 300.f * K, 8.f * K, G.Held / 3.6f, Green); }
	if (G.Phase() == EPhase::Done)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .62f), 0.f, 0.f, W, H);
		Say(G.Big.Text, Mid, H * .20f, 3.6f * K, Red, true);
		Say(FString::Printf(TEXT("%s, wave %d"), JadeDead::Levels[G.Level].Name, G.Wave), Mid, H * .30f, 1.4f * K, Dim, true);
		Say(Big(S.All()), Mid, H * .37f, 4.2f * K, Amber, true);
		Say(G.bRecord ? FString(TEXT("YOUR BEST SO FAR")) : FString::Printf(TEXT("Your best is %s"), *Big(G.Best)), Mid, H * .47f, 1.2f * K, G.bRecord ? Green : Dim, true);
		Say(FString::Printf(TEXT("%d put down      %d headshots      longest chain %d      %s"), S.Kills, S.Heads, S.Longest, *Minutes(G.Clock)), Mid, H * .54f, 1.25f * K, Pale, true);
		for (int32 I = 0, N = 0; I < UJadeLink::Seats; ++I) if (const AJadeCharacter* Them = G.Mate(I)) Say(FString::Printf(TEXT("%s      %s points      %d put down"), JadeMoves::Bodies[FMath::Max(Them->Person(), 0)].Name, *Big(G.Mates[I].Points), G.Mates[I].Kills), Mid, H * (.585f + .032f * N++), 1.1f * K, Dim, true);
		Say(G.Hosts() ? TEXT("Enter   Play again          Esc, then L   Back up") : TEXT("Whoever made the game can start again          Esc, then L   Back up"), Mid, H * .70f, 1.4f * K, Pale, true);
		return;
	}
	if (G.Big.Left > 0.f)
	{
		const float A = FMath::Min(1.f, G.Big.Left * 2.f), Y = G.Cards.Num() ? H * .14f : H * .20f;
		Say(G.Big.Text, Mid, Y, 3.4f * K, Fade(Mood(G.Big.Mood), A), true);
		Say(G.Big.More, Mid, Y + 78.f * K, 1.25f * K, Fade(Pale, A), true);
	}
	if (Me->Lying())
	{
		if (G.Bleed > 0.f) { Say(FString::Printf(TEXT("%d s"), FMath::CeilToInt(G.Bleed)), Mid, H * .42f, 2.2f * K, Red, true); Bar1(Mid - 200.f * K, H * .42f + 62.f * K, 400.f * K, 8.f * K, G.Bleed / 40.f, Red); }
		else if (G.bOut) Say(TEXT("You are back when the wave is clear"), Mid, H * .42f, 1.4f * K, Pale, true);
	}

	// three cards after every wave
	if (G.Cards.Num())
	{
		const float Wide = 370.f * K, Tall = 250.f * K, Gap = 32.f * K, X0 = Mid - (Wide * 3.f + Gap * 2.f) * .5f, Y = H * .36f;
		const FLinearColor Colors[] = { FLinearColor(1.f, .45f, .22f, 1.f), Amber, FLinearColor(.35f, .85f, 1.f, 1.f), Green };
		Say(TEXT("CHOOSE AN UPGRADE"), Mid, Y - 48.f * K, 1.3f * K, Pale, true);
		for (int32 I = 0; I < G.Cards.Num(); ++I)
		{
			const JadeDead::FCard& C = JadeDead::Card(G.Cards[I]);
			const FString Group(C.Group);
			const FLinearColor Own = Colors[Group == TEXT("WEAPONS") ? 0 : Group == TEXT("SCORE") ? 1 : Group == TEXT("SURVIVAL") ? 2 : 3];
			const float X = X0 + I * (Wide + Gap), A = G.Chosen < 0 || G.Chosen == I ? 1.f : .25f;
			DrawRect(FLinearColor(.015f, .017f, .022f, .86f * A), X, Y, Wide, Tall);
			DrawRect(Fade(Own, A), X, Y, Wide, (G.Chosen == I ? 10.f : 5.f) * K);
			Say(Group, X + 24.f * K, Y + 24.f * K, .9f * K, Fade(Own, A));
			Say(C.Name, X + 24.f * K, Y + 52.f * K, 1.7f * K, Fade(Pale, A));
			// the text in as many lines as it needs
			TArray<FString> Words;
			FString(C.Text).ParseIntoArrayWS(Words);
			FString Line;
			float LY = Y + 104.f * K;
			for (const FString& Word : Words)
			{
				const FString More = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
				float TW = 0.f, TH = 0.f;
				GetTextSize(More, TW, TH, GEngine->GetLargeFont(), 1.08f * K);
				if (TW > Wide - 48.f * K) { Say(Line, X + 24.f * K, LY, 1.08f * K, Fade(Dim, A)); LY += 30.f * K; Line = Word; } else Line = More;
			}
			Say(Line, X + 24.f * K, LY, 1.08f * K, Fade(Dim, A));
			for (int32 Q = 0; Q < C.Most; ++Q) DrawRect(Fade(Q < S.Rank[G.Cards[I]] ? Own : FLinearColor(1.f, 1.f, 1.f, .2f), A), X + (24.f + Q * 34.f) * K, Y + Tall - 38.f * K, 27.f * K, 6.f * K);
			Right(FString::Printf(TEXT("%d"), I + 1), X + Wide - 24.f * K, Y + Tall - 66.f * K, 2.f * K, Fade(Pale, A));
		}
		Say(G.Chosen < 0 ? FString::Printf(TEXT("1   2   3          %d s"), FMath::CeilToInt(FMath::Max(0.f, G.Rest))) : FString(), Mid, Y + Tall + 22.f * K, 1.2f * K, Pale, true);
	}
	else if (G.Phase() == EPhase::Pick && Link->Together()) Say(FString::Printf(TEXT("The others are choosing      %d s"), FMath::CeilToInt(FMath::Max(0.f, G.Rest))), Mid, H * .36f, 1.2f * K, Dim, true);
}
