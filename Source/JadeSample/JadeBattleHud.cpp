// What stands on the screen in the battle royale, and the menu with the parachute.
#include "JadeGame.h"
#include "JadeBattle.h"
#include "JadeBot.h"
#include "JadeCharacter.h"
#include "JadeLink.h"
#include "JadeLoot.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	const FLinearColor Rose1(1.f, .45f, .62f, 1.f), Clear1(1.f, 1.f, 1.f, .95f), Soft1(1.f, 1.f, 1.f, .72f), Gold1(1.f, .78f, .20f, 1.f), Bad1(1.f, .20f, .16f, 1.f), Plate1(0.f, 0.f, 0.f, .45f), Blue1(.36f, .70f, 1.f, 1.f);
	FString Watch1(float S) { const int32 T = FMath::Max(0, FMath::CeilToInt(S)); return FString::Printf(TEXT("%d:%02d"), T / 60, T % 60); }
	FString Nth1(int32 N) { const int32 T = N % 10, H = N % 100; return FString::FromInt(N) + (T == 1 && H != 11 ? TEXT("st") : T == 2 && H != 12 ? TEXT("nd") : T == 3 && H != 13 ? TEXT("rd") : TEXT("th")); }
}

void AJadeHUD::Fight(AJadeBattle& Game, float W, float H, float K)
{
	AJadeCharacter* Me = Cast<AJadeCharacter>(PlayerOwner->GetPawn());
	if (!Me) return;
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	const AJadeBattle::EPhase Phase = Game.Phase();
	if (Phase == AJadeBattle::EPhase::Wait)
	{
		if (Game.Rules.bNight) DrawRect(FLinearColor::Black, 0.f, 0.f, W, H); else DrawRect(FLinearColor(0.f, 0.f, 0.f, .55f), 0.f, H * .40f, W, 150.f * K);
		Say(TEXT("Getting the battle royale ready"), W * .5f, H * .42f, 2.2f * K, Clear1, true);
		Say(Game.All.IsEmpty() ? TEXT("Laying out weapons and crates") : TEXT("Waiting for the others"), W * .5f, H * .49f, 1.2f * K, Soft1, true);
		return;
	}
	const bool bUp = Me->InSky(), bOut = Me->Lying(), bDone = Phase == AJadeBattle::EPhase::Done;
	const AJadeBattle::FNow& Z = Game.Zone1();
	const AJadeCharacter* Seen = Game.Watching();
	if (Game.Rules.bNight && Game.Clock < 3.6f) DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp((3.6f - Game.Clock) / 1.2f, 0.f, 1.f)), 0.f, 0.f, W, H);      // the light needs a moment to become night
	if (Game.Outside > 0.f) { const float A = Game.Outside * (.16f + .05f * FMath::Sin(Game.Clock * 6.f)); DrawRect(FLinearColor(.30f, .10f, 1.f, A), 0.f, 0.f, W, H); }
	if (Me->Struck() > 0.f && !bOut) DrawRect(FLinearColor(.7f, .02f, .02f, .24f * Me->Struck()), 0.f, 0.f, W, H);
	if (!bOut && !bUp) Armed(*Me, W, H, K);
	const bool bScope = Me->Scoped();

	// numbers in the world
	for (const AJadeBattle::FNumber& N : Game.Numbers)
	{
		const FVector P = Project(N.At + FVector(0., 0., 60. * N.Age));
		if (P.Z <= 0.) continue;
		FLinearColor C = N.Color; C.A = FMath::Clamp((1.1f - N.Age) * 2.4f, 0.f, 1.f);
		const float Pop = 1.f + .6f * FMath::Exp(-N.Age * 14.f);
		Say(N.Text, P.X + 2.f * K, P.Y + 2.f * K, 1.5f * N.Size * Pop * K, FLinearColor(0.f, 0.f, 0.f, .6f * C.A), true);
		Say(N.Text, P.X, P.Y, 1.5f * N.Size * Pop * K, C, true);
	}

	// how many are left, the zone, the points
	DrawRect(Plate1, 34.f * K, 34.f * K, 330.f * K, 128.f * K);
	Say(FString::FromInt(Game.Left()), 58.f * K, 40.f * K, 2.7f * K, Clear1);
	Say(TEXT("left"), 58.f * K, 116.f * K, 1.f * K, Soft1);
	Say(FString::FromInt(Game.Mine() ? Game.Mine()->Kills : 0), 160.f * K, 40.f * K, 2.7f * K, Rose1);
	Say(TEXT("K.O.s"), 160.f * K, 116.f * K, 1.f * K, Soft1);
	Say(FString::Printf(TEXT("%d"), Game.Shown), 256.f * K, 62.f * K, 1.5f * K, Gold1);
	Say(TEXT("points"), 256.f * K, 116.f * K, 1.f * K, Soft1);
	if (!bDone)
	{
		DrawRect(Plate1, W * .5f - 170.f * K, 34.f * K, 340.f * K, 74.f * K);
		Say(Z.bLast ? TEXT("The zone is at its smallest") : Z.bMoving ? TEXT("Zone is closing") : TEXT("Zone closes in"), W * .5f, 40.f * K, 1.f * K, Z.bMoving ? FLinearColor(.70f, .55f, 1.f, 1.f) : Soft1, true);
		if (!Z.bLast) Say(Watch1(Z.Left), W * .5f, 66.f * K, 1.5f * K, Z.bMoving ? FLinearColor(.70f, .55f, 1.f, 1.f) : Clear1, true);
	}

	// news
	for (int32 I = 0; I < Game.News.Num(); ++I)
	{
		FLinearColor C = Game.News[I].Color; C.A = FMath::Clamp(6.f - Game.News[I].Age, 0.f, 1.f) * .95f;
		Say(Game.News[I].Text, 40.f * K, (180.f + 32.f * I) * K, 1.05f * K, C);
	}

	// the map: where the zone is and where it goes, what lies near, and where this player is
	if (!bScope)
	{
		const double R = 120. * K, Wide = 13400.;
		const FVector2D Mid(W - 46. * K - R, 46. * K + R), Home(-2800., 0.);
		const auto Dot = [&](const FVector2D& P) { return Mid + (P - Home) * (R / Wide); };
		const auto Circle = [&](const FVector2D& At, double Rad, const FLinearColor& C, float Thick) { constexpr int32 N = 56; for (int32 I = 0; I < N; ++I) { const double A = 2. * PI * I / N, B = 2. * PI * (I + 1) / N; const FVector2D P = Dot(At + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Rad), Q = Dot(At + FVector2D(FMath::Cos(B), FMath::Sin(B)) * Rad); DrawLine(P.X, P.Y, Q.X, Q.Y, C, Thick); } };
		DrawRect(FLinearColor(.01f, .015f, .02f, .55f), Mid.X - R, Mid.Y - R, 2.f * R, 2.f * R);
		Circle(Z.At, Z.R, FLinearColor(.62f, .45f, 1.f, 1.f), 2.6f * K);
		if (!Z.bLast) Circle(Z.NextAt, Z.NextR, FLinearColor(1.f, 1.f, 1.f, .75f), 1.6f * K);
		const FVector Mine1 = Seen ? Seen->GetActorLocation() : Me->GetActorLocation();
		if (const AJadeLoot* L = Game.Things()) for (const AJadeLoot::FItem& It : L->All)
		{
			if (It.bGone || FVector::Dist2D(It.At, Mine1) > (bUp ? 20000. : 4500.)) continue;
			const FVector2D P = Dot(FVector2D(It.At));
			FLinearColor C = AJadeLoot::Color(It.Kind); C.A = .9f;
			const float D = (It.Kind == AJadeLoot::Crate ? 6.f : 4.f) * K;
			DrawRect(C, P.X - D * .5f, P.Y - D * .5f, D, D);
		}
		FVector2D P = Dot(FVector2D(Mine1));
		P = FVector2D(FMath::Clamp(P.X, Mid.X - R, Mid.X + R), FMath::Clamp(P.Y, Mid.Y - R, Mid.Y + R));      // far away it stays at the edge
		const float Turn = FMath::DegreesToRadians(Seen ? Seen->GetActorRotation().Yaw : PlayerOwner->GetControlRotation().Yaw);
		const FVector2D F(FMath::Cos(Turn), FMath::Sin(Turn)), S(-F.Y, F.X);
		const FVector2D A = P + F * 11. * K, B = P - F * 7. * K + S * 7. * K, C = P - F * 7. * K - S * 7. * K;
		DrawLine(A.X, A.Y, B.X, B.Y, Rose1, 3.f * K); DrawLine(B.X, B.Y, C.X, C.Y, Rose1, 3.f * K); DrawLine(C.X, C.Y, A.X, A.Y, Rose1, 3.f * K);
	}

	// health and armor
	if (!bOut)
	{
		const float Wide = 360.f * K, X = 60.f * K, Y = H - 92.f * K, Life = Me->Health();
		DrawRect(Plate1, X - 22.f * K, Y - 46.f * K, Wide + 44.f * K, 100.f * K);
		Say(FString::FromInt(FMath::CeilToInt(Life)), X, Y - 40.f * K, 1.25f * K, Life > 32.f ? Clear1 : Bad1);
		if (Me->Shield > 0.f) Say(FString::Printf(TEXT("Armor %d"), FMath::CeilToInt(Me->Shield)), X + 130.f * K, Y - 36.f * K, 1.05f * K, Blue1);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, .16f), X, Y, Wide, 14.f * K);
		DrawRect(Life > 32.f ? FLinearColor(.24f, .86f, .42f, 1.f) : FLinearColor(1.f, .16f, .14f, .7f + .3f * FMath::Sin(Game.Clock * 9.f)), X, Y, Wide * Life / 100.f, 14.f * K);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, .12f), X, Y + 20.f * K, Wide, 8.f * K);
		DrawRect(Blue1, X, Y + 20.f * K, Wide * Me->Shield / 100.f, 8.f * K);
	}

	// what to do
	if (bUp)
	{
		const FJadeSky& S = Me->Air2;
		if (S.Is == EJadeSky::Plane) Say(Game.Ramp() ? TEXT("Space   Jump") : TEXT("The ramp opens in a moment"), W * .5f, H * .80f, 1.7f * K, Game.Ramp() ? Gold1 : Soft1, true);
		else if (S.Is == EJadeSky::Fall) Say(TEXT("Mouse   Where to      W   Dive      A D   Sideways      Space   Open the parachute"), W * .5f, H * .84f, 1.2f * K, Clear1, true);
		else Say(TEXT("A D   Steer      W   Faster      S   Slower"), W * .5f, H * .84f, 1.2f * K, Clear1, true);
		if (S.Is != EJadeSky::Plane && S.High < 59000.f) Say(FString::Printf(TEXT("%d ft"), FMath::RoundToInt(S.High * .0328084f)), W * .5f, H * .78f, 1.7f * K, Clear1, true);
	}
	else if (!bOut && !bScope)
	{
		if (const int32 I = Game.Reaches(); I >= 0)
		{
			const int32 Kind = Game.Things()->All[I].Kind;
			Say(Kind == AJadeLoot::Crate ? FString(TEXT("E   Open the crate")) : FString(TEXT("E   Take: ")) + AJadeLoot::Name(Kind), W * .5f, H * .70f, 1.4f * K, AJadeLoot::Color(Kind), true);
		}
		if (Game.Combo > 0.f && Game.Row1 > 0) { DrawRect(FLinearColor(1.f, 1.f, 1.f, .15f), W * .5f - 90.f * K, H * .145f, 180.f * K, 5.f * K); DrawRect(Gold1, W * .5f - 90.f * K, H * .145f, 180.f * K * Game.Combo / 7.f, 5.f * K); }
	}
	else if (bOut && Seen && !bDone)
	{
		const AJadeBattle::FOne* O = Game.All.FindByPredicate([Seen](const AJadeBattle::FOne& Q) { return Q.Body.Get() == Seen; });
		Say(O ? TEXT("You are watching ") + Game.NameOf(O->Id) : FString(), W * .5f, H * .84f, 1.4f * K, Clear1, true);
		Say(TEXT("Left, right mouse button   Somebody else"), W * .5f, H * .88f, 1.05f * K, Soft1, true);
		if (Hit(EKeys::LeftMouseButton) || Hit(EKeys::D)) Game.Watch(1); else if (Hit(EKeys::RightMouseButton) || Hit(EKeys::A)) Game.Watch(-1);
	}

	// the big words
	if (!Game.Big.IsEmpty())
	{
		const AJadeBattle::FBig& B = Game.Big[0];
		const float In = FMath::Clamp(B.Age / .16f, 0.f, 1.f), Out = FMath::Clamp((B.Long - B.Age) / .22f, 0.f, 1.f), Pop = 1.f + .9f * (1.f - In) * (1.f - In) + .05f * FMath::Sin(B.Age * 14.f) * FMath::Exp(-B.Age * 3.f);
		FLinearColor C = B.Color; C.A = In * Out;
		const float Y = H * .20f;
		Say(B.Text, W * .5f + 5.f * K, Y + 5.f * K, 5.2f * Pop * K, FLinearColor(0.f, 0.f, 0.f, .65f * C.A), true);
		Say(B.Text, W * .5f, Y, 5.2f * Pop * K, C, true);
		if (!B.Under.IsEmpty()) Say(B.Under, W * .5f, Y + 118.f * K, 1.7f * K, FLinearColor(1.f, 1.f, 1.f, C.A), true);
	}

	// how it ended
	if (bDone && Game.After > (Game.Winner == (Game.Mine() ? Game.Mine()->Id : -9) ? 4.2f : 3.f))
	{
		const TArray<const AJadeBattle::FOne*> Order = Game.Order();
		const float X = W * .5f, High = 40.f * K, Top = H * .5f - High * Order.Num() * .5f + 20.f * K;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .72f), X - 430.f * K, Top - 170.f * K, 860.f * K, High * Order.Num() + 290.f * K);
		Say(Game.Place == 1 ? FString(TEXT("You won!")) : FString::Printf(TEXT("You finished %s of %d"), *Nth1(Game.Place), Game.All.Num()), X, Top - 150.f * K, 2.5f * K, Game.Place == 1 ? Gold1 : Clear1, true);
		Say(FString::Printf(TEXT("%d points%s"), Game.Score, Game.Top ? TEXT(", your best so far") : *FString::Printf(TEXT(", your best is %d"), FJadeFight::Best())), X, Top - 68.f * K, 1.2f * K, Soft1, true);
		for (int32 I = 0; I < Order.Num(); ++I)
		{
			const AJadeBattle::FOne& O = *Order[I];
			const bool bMine = &O == Game.Mine();
			const float Y = Top + High * I;
			Say(FString::FromInt(I + 1), X - 380.f * K, Y, 1.15f * K, Soft1);
			Say(Game.NameOf(O.Id), X - 310.f * K, Y, 1.15f * K, bMine ? Rose1 : O.Id < 10 ? Blue1 : Clear1);
			Say(FString::Printf(TEXT("%d K.O.%s"), O.Kills, O.Kills == 1 ? TEXT("") : TEXT("s")), X + 20.f * K, Y, 1.15f * K, Soft1);
			Say(O.Out < 0.f ? FString(TEXT("Winner")) : O.bGone ? FString(TEXT("Left")) : Watch1(O.Out), X + 260.f * K, Y, 1.15f * K, O.Out < 0.f ? Gold1 : Soft1);
		}
		const bool bMay = Game.Thinks();
		Say(bMay ? TEXT("Enter   Play again          Esc   Menu, leave") : TEXT("Whoever made the game starts the next round.          Esc   Menu, leave"), X, Top + High * Order.Num() + 45.f * K, 1.2f * K, Clear1, true);
		if (bMay && (Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Top))) Game.Again();
	}
}

/** The menu: the rules on the left, and beside them the parachute as it will look. */
void AJadeHUD::FightMenu(AJadeCharacter& Me, float W, float H, float K)
{
	const auto Hit = [this](const FKey& Key) { return PlayerOwner->WasInputKeyJustPressed(Key); };
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	const bool bMay = !Link || !Link->Together() || Link->Hosting();
	FJadeDesign& D = Me.Design;
	struct FRow { const TCHAR* Name; FString Is; FLinearColor Color; };
	const auto Colour = [](int32 I) { return FJadeDesign::Color(I) * 1.f; };
	TArray<FRow> Rows = {
		{ TEXT("Opponents"), FString::FromInt(Brawl.Crew), Clear1 }, { TEXT("How good they are"), FJadeAim::Of(Brawl.Level).Name, Clear1 }, { TEXT("Light"), Brawl.bNight ? TEXT("Night") : TEXT("Day"), Clear1 }, { TEXT("Announcer"), Brawl.bVoice ? TEXT("On") : TEXT("Off"), Clear1 },
		{ TEXT("Parachute"), FJadeDesign::ShapeName(D.Shape), Clear1 }, { TEXT("Pattern"), FJadeDesign::PatternName(D.Pattern), Clear1 }, { TEXT("First color"), FJadeDesign::ColorName(D.A), Colour(D.A) }, { TEXT("Second color"), FJadeDesign::ColorName(D.B), Colour(D.B) }, { TEXT("Third color"), FJadeDesign::ColorName(D.C), Colour(D.C) }, { TEXT("Smoke"), FJadeDesign::SmokeName(D.Smoke), D.Smoke ? FJadeDesign::SmokeColor(D.Smoke) : Clear1 } };
	const float X = 90.f * K, Line = 47.f * K, Gap = 26.f * K, Top = H * .5f - Line * Rows.Num() * .5f - 10.f * K;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .58f), 40.f * K, Top - 185.f * K, 660.f * K, Line * Rows.Num() + 395.f * K);
	Say(TEXT("Battle royale"), X, Top - 165.f * K, 2.4f * K, Clear1);
	Say(TEXT("Jump out of a plane, find weapons, stay inside the zone,"), X, Top - 88.f * K, 1.f * K, Soft1);
	Say(TEXT("be the last one standing."), X, Top - 60.f * K, 1.f * K, Soft1);
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const bool bOn = I == Row;
		const float Y = Top + Line * I + (I > 3 ? Gap : 0.f);
		if (bOn) DrawRect(Rose1, X - 22.f * K, Y + 6.f * K, 6.f * K, Line - 14.f * K);
		Say(Rows[I].Name, X, Y, 1.2f * K, bOn ? Rose1 : Soft1);
		if (Rows[I].Color != Clear1) DrawRect(FLinearColor(Rows[I].Color.R, Rows[I].Color.G, Rows[I].Color.B, 1.f), X + 285.f * K, Y + 8.f * K, 26.f * K, 24.f * K);
		Say((bOn ? TEXT("<  ") : TEXT("    ")) + Rows[I].Is + (bOn ? TEXT("  >") : TEXT("")), X + 325.f * K, Y, 1.2f * K, bOn ? Clear1 : Soft1);
	}
	const float Low = Top + Line * Rows.Num() + Gap;
	if (const int32 Wins = FJadeFight::Wins(), Best = FJadeFight::Best(); Best > 0) Say(FString::Printf(TEXT("%s      Best: %d points"), Wins == 1 ? TEXT("Won once") : *FString::Printf(TEXT("Won %d times"), Wins), Best), X, Low + 10.f * K, 1.05f * K, Gold1);
	Say(TEXT("W S   Choose      A D   Change"), X, Low + 48.f * K, 1.05f * K, Soft1);
	Say(bMay ? TEXT("Enter   Start      Esc   Back") : TEXT("Whoever made the game starts it.      Esc   Back"), X, Low + 86.f * K, 1.2f * K, Clear1);

	const int32 Down1 = (Hit(EKeys::S) || Hit(EKeys::Down) || Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::W) || Hit(EKeys::Up) || Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0);
	Row = (Row + Down1 + Rows.Num()) % Rows.Num();
	const int32 By = (Hit(EKeys::D) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Right) ? 1 : 0) - (Hit(EKeys::A) || Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left) ? 1 : 0);
	if (By)
	{
		const auto Turn = [By](int32& V, int32 N) { V = (V + By + N) % N; };
		switch (Row)
		{
		case 0: { int32 I = 3; for (int32 Q = 0; Q < 5; ++Q) if (FJadeFight::CrewChoice[Q] == Brawl.Crew) I = Q; Turn(I, 5); Brawl.Crew = FJadeFight::CrewChoice[I]; break; }
		case 1: Turn(Brawl.Level, 3); break;
		case 2: Brawl.bNight = !Brawl.bNight; break;
		case 3: Brawl.bVoice = !Brawl.bVoice; break;
		case 4: Turn(D.Shape, FJadeDesign::Shapes); break;
		case 5: Turn(D.Pattern, FJadeDesign::Patterns); break;
		case 6: Turn(D.A, FJadeDesign::Colors); break;
		case 7: Turn(D.B, FJadeDesign::Colors); break;
		case 8: Turn(D.C, FJadeDesign::Colors); break;
		default: Turn(D.Smoke, FJadeDesign::Smokes); break;
		}
		Brawl.Write(); D.Write();
	}
	if (bMay && (Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Bottom)))
	{
		Me.ShowSail(false); bFight = false;
		Brawl.Seed = FMath::RandRange(1, 999999);
		AJadeBattle::Open(*GetWorld(), Brawl);
	}
	else if (Hit(EKeys::Escape) || Hit(EKeys::B) || Hit(EKeys::Gamepad_FaceButton_Right)) { Me.ShowSail(false); bFight = false; }
}
