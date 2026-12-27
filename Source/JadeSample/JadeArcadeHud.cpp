// What the screen shows at a game in the arcade: whose turn it is, the balls of both sides, how hard the shot will be, the big words, and the keys.
#include "JadeGame.h"
#include "JadeArcade.h"
#include "JadeCharacter.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FLinearColor Clear9(1.f, 1.f, 1.f, .95f), Soft9(1.f, 1.f, 1.f, .72f), Rose9(1.f, .45f, .62f, 1.f), Plate9(0.f, 0.f, 0.f, .46f);
	const FLinearColor Balls9[9] = { FColor(0xf4, 0xf0, 0xe6), FColor(0xf2, 0xb9, 0x0f), FColor(0x17, 0x46, 0xb0), FColor(0xd0, 0x23, 0x23), FColor(0x53, 0x26, 0x8a), FColor(0xe8, 0x66, 0x1b), FColor(0x13, 0x77, 0x3f), FColor(0x7d, 0x1a, 0x24), FColor(0x14, 0x14, 0x16) };
	FLinearColor Shown9(const FLinearColor& C, float A) { return FLinearColor(FMath::Pow(C.R, .4545f), FMath::Pow(C.G, .4545f), FMath::Pow(C.B, .4545f), A); }
}

void AJadeHUD::Arcade(AJadeCharacter& Me, float W, float H, float K)
{
	AJadeArcade* Hall = AJadeArcade::Of(this);
	FJadeTable* T = Hall ? Hall->TableOf(Me.Sits.Where) : nullptr;
	if (!T) return;
	const float X = W * .5f, Top = 26.f * K;
	const int32 Kind = T->Kind();
	const bool bPool = Kind == 0;
	const float PX = bPool ? X : 356.f * K;                       // over the other games hangs a board of its own, which stays in sight
	FString Turn, Under = T->Note;
	const TCHAR* Keys = TEXT("");
	// how hard: a bar that fills, with the best part marked
	const auto Meter = [&](float At, float Low, float Best)
	{
		const float BW = 420.f * K, Y0 = H - 142.f * K;
		DrawRect(Plate9, X - BW * .5f - 6.f * K, Y0 - 6.f * K, BW + 12.f * K, 30.f * K);
		if (Best > Low) DrawRect(FLinearColor(.30f, 1.f, .50f, .42f), X - BW * .5f + BW * Low, Y0, BW * (Best - Low), 18.f * K);
		DrawRect(FLinearColor(FMath::Min(1.f, .45f + At), FMath::Max(.18f, 1.f - .8f * At), .32f, Best > Low ? .85f : 1.f), X - BW * .5f, Y0 + (Best > Low ? 5.f * K : 0.f), BW * At, Best > Low ? 8.f * K : 18.f * K);
		for (int32 I = 1; I < 4; ++I) DrawRect(FLinearColor(1.f, 1.f, 1.f, .22f), X - BW * .5f + BW * .25f * I, Y0, 2.f * K, 18.f * K);
	};
	if (bPool)
	{
		const FJadePoolTable& P = *static_cast<const FJadePoolTable*>(T);
		using namespace JadePool;
		const auto Of = [&P](int32 Side) { const EKind G = P.S.Group[Side]; return G == EKind::None ? FString() : FString::Printf(TEXT("   (%s, %d left)"), G == EKind::Solid ? TEXT("solids") : TEXT("stripes"), Left(P.T.All, G)); };
		const bool bMine = P.S.Turn == P.Mine;
		if (!P.bOver) Turn = P.bRoll ? FString(TEXT(" ")) : (bMine ? FString(TEXT("Your turn")) : P.Name(P.S.Turn) + TEXT("'s turn")) + Of(P.S.Turn);
		Keys = P.bOver ? TEXT("Enter   Play again          E   Leave") : !bMine ? TEXT("V   Camera          E   Leave") : P.S.Phase == EPhase::Place ? TEXT("Mouse   Move the white ball          Click   Put it down          E   Leave")
			: TEXT("Mouse   Aim          Hold the button, let go   Shoot          A D   Aim finely          Arrows   Spin          V   Camera          E   Leave");
		// the balls of both sides
		if (P.S.Group[0] != EKind::None)
			for (int32 Which = 0; Which < 2; ++Which)
			{
				const int32 Side = P.Mine == 1 ? 1 - Which : Which;
				const bool bSolid = P.S.Group[Side] == EKind::Solid;
				for (int32 I = 0; I < 8; ++I)
				{
					const int32 N = I == 7 ? 8 : (bSolid ? 1 : 9) + I;
					const bool bGone = P.T.All.B[N].bIn;
					const float D = 30.f * K, X0 = Which ? X + 34.f * K + I * (D + 6.f * K) : X - 34.f * K - D - (7 - I) * (D + 6.f * K), Y0 = Top + 128.f * K;
					const FLinearColor C = Shown9(Balls9[N > 8 ? N - 8 : N], bGone ? .16f : 1.f);
					DrawRect(N > 8 ? FLinearColor(.95f, .94f, .90f, bGone ? .16f : 1.f) : C, X0, Y0, D, D);
					if (N > 8) DrawRect(C, X0, Y0 + D * .24f, D, D * .52f);
					Say(FString::FromInt(N), X0 + D * .5f, Y0 + D * .14f, .82f * K, N == 1 || N == 9 ? FLinearColor(.05f, .05f, .05f, bGone ? .4f : 1.f) : FLinearColor(1.f, 1.f, 1.f, bGone ? .4f : 1.f), true);
				}
			}
		// how hard, and where the tip meets the ball
		if (bMine && !P.bOver && !P.bRoll && P.S.Phase != EPhase::Place)
		{
			const float BW = 420.f * K, Y0 = H - 142.f * K, At = static_cast<float>(FMath::Max(0., P.Charge));
			Meter(At, 0.f, 0.f);
			const float R1 = 34.f * K, CX = X + BW * .5f + 70.f * K, CY = Y0 + 9.f * K;
			for (int32 I = 0; I < 17; ++I) { const float Y1 = -R1 + (I + .5f) * R1 * 2.f / 17.f, HW = FMath::Sqrt(FMath::Max(0.f, R1 * R1 - Y1 * Y1)); DrawRect(FLinearColor(.95f, .94f, .90f, .95f), CX - HW, CY + Y1 - R1 / 17.f, HW * 2.f, R1 * 2.f / 17.f + 1.f); }
			DrawRect(FLinearColor(.82f, .12f, .14f, 1.f), CX - static_cast<float>(P.Side1) * R1 * .68f - 5.f * K, CY - static_cast<float>(P.High) * R1 * .68f - 5.f * K, 10.f * K, 10.f * K);
		}
	}
	else if (Kind == 2)
	{
		const FJadeBowlTable& P = *static_cast<const FJadeBowlTable*>(T);
		using EPhase = FJadeBowlTable::EPhase;
		const auto S = [&P](int32 Side) { return JadeBowl::Sheet(P.Rolls[Side]); };
		const int32 Of = P.Pair() ? P.Turn : FMath::Max(0, P.Mine);
		const bool bMine = P.My();
		Turn = P.Pair() ? FString::Printf(TEXT("%s    %d : %d    %s"), *P.Name(0), S(0).Total, S(1).Total, *P.Name(1)) : FString::Printf(TEXT("Frame %d    %d points"), FMath::Min(10, S(Of).Frame + 1), S(Of).Total);
		if (!P.bOver) Under = P.Phase == EPhase::Clear ? P.Note : P.Phase == EPhase::Roll ? FString::Printf(TEXT("%.1f mph"), P.O.Speed * 2.23694) : P.Phase == EPhase::Aim && P.Pair() ? (bMine ? FString(TEXT("Your turn")) : P.Name(P.Turn) + TEXT("'s turn")) + FString::Printf(TEXT(", frame %d"), FMath::Min(10, S(Of).Frame + 1)) : FString();
		const bool bFirst = !P.bTwo && P.Rolls[0].IsEmpty() && P.Rolls[1].IsEmpty();
		Keys = P.bOver ? TEXT("Enter   Play again          E   Leave") : P.Again1() ? TEXT("Click   Skip") : !bMine ? TEXT("V   Camera          E   Leave")
			: bFirst ? (P.bCpu ? TEXT("Mouse   Aim          Hold the button, let go   Throw          A D   Step aside          Left Right   Curve          F   Ball          B   Bumpers          C   Play alone          E   Leave") : TEXT("Mouse   Aim          Hold the button, let go   Throw          A D   Step aside          Left Right   Curve          F   Ball          B   Bumpers          C   Play the computer          E   Leave"))
			: TEXT("Mouse   Aim          Hold the button, let go   Throw          A D   Step aside          Left Right   Curve          F   Ball          B   Bumpers          V   Camera          E   Leave");
		if (bMine)
		{
			Meter(static_cast<float>(FMath::Max(0., P.Charge)), .50f, .72f);
			// which way the ball will curve
			const float CX = X + 300.f * K, CY = H - 133.f * K, L = 60.f * K;
			DrawRect(Plate9, CX - L - 8.f * K, CY - 15.f * K, L * 2.f + 16.f * K, 30.f * K);
			DrawRect(FLinearColor(1.f, 1.f, 1.f, .35f), CX - 1.f * K, CY - 9.f * K, 2.f * K, 18.f * K);
			const float To = -static_cast<float>(P.Spin1) * L;
			DrawRect(FLinearColor(1.f, .82f, .24f, 1.f), CX + FMath::Min(0.f, To), CY - 4.f * K, FMath::Abs(To), 8.f * K);
			Say(TEXT("Curve"), CX, CY - 46.f * K, .8f * K, Soft9, true);
		}
		if (P.Again1())
		{
			const float Edge = H * .10f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0.f, 0.f, W, Edge); DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0.f, H - Edge, W, Edge);
			if (FMath::Fmod(P.Time, 1.) < .65) { DrawRect(FLinearColor(1.f, .10f, .12f, 1.f), 60.f * K, Edge + 30.f * K, 22.f * K, 22.f * K); Say(TEXT("REPLAY"), 98.f * K, Edge + 24.f * K, 1.5f * K, Clear9, false); }
			Say(Keys, X, H - 62.f * K, .95f * K, Soft9, true);
			return;
		}
	}
	else if (Kind == 3)
	{
		const FJadeHoopTable& P = *static_cast<const FJadeHoopTable*>(T);
		const int32 Me1 = FMath::Max(0, P.Mine);
		Turn = P.bTwo ? FString::Printf(TEXT("You    %d : %d    %s"), P.R[Me1].Score, P.R[1 - Me1].Score, *P.Name(1 - Me1)) : FString::Printf(TEXT("%d points"), P.R[Me1].Score);
		if (!P.bOver) Under = P.Wait > 0. ? FString(TEXT("Get ready!")) : P.R[Me1].Left <= 0. ? FString(TEXT("Time is up!")) : P.R[Me1].IsHot() ? FString(TEXT("Every basket counts three!")) : FString();
		Keys = P.bOver ? TEXT("Enter   Play again          E   Leave") : TEXT("Mouse   Aim          Hold the button, let go   Throw          E   Leave");
		if (!P.bOver && P.Wait <= 0. && P.R[Me1].Left > 0.) Meter(static_cast<float>(FMath::Max(0., P.Charge)), static_cast<float>(JadeHoop::Perfect()) - .035f, static_cast<float>(JadeHoop::Perfect()) + .035f);
	}
	else
	{
		const FJadePuckTable& P = *static_cast<const FJadePuckTable*>(T);
		Turn = FString::Printf(TEXT("%s    %d : %d    %s"), *P.Name(0), P.R.Score[0], P.R.Score[1], *P.Name(1));
		if (!P.bOver && P.Time - P.Noted > 2.) Under = FString::Printf(TEXT("First to %d"), JadePuck::Win);
		Keys = P.bOver ? TEXT("Enter   Play again          E   Leave") : TEXT("Mouse or W A S D   Move your mallet          E   Leave");
	}
	DrawRect(Plate9, PX - 330.f * K, Top - 12.f * K, 660.f * K, 128.f * K);
	Say(T->Title(), PX, Top - 4.f * K, 1.05f * K, Rose9, true);
	Say(Turn, PX, Top + 26.f * K, 1.6f * K, Clear9, true);
	Say(Under, PX, Top + 78.f * K, 1.05f * K, Soft9, true);
	Say(Keys, X, H - 62.f * K, .95f * K, Soft9, true);
	for (const AJadeArcade::FPop& P : Hall->Pops)
	{
		const float Long = P.bSmall ? 1.9f : 2.4f, In1 = FMath::Min(1.f, P.Age / .16f), A = FMath::Clamp((Long - P.Age) / .5f, 0.f, 1.f), Size = (P.bSmall ? 2.4f : 5.2f) * K * (.55f + .45f * FMath::InterpEaseOut(0.f, 1.f, In1, 3.f) + (P.bSmall ? 0.f : .10f * FMath::Exp(-P.Age * 7.f)));
		Say(P.Text, X, H * (P.bSmall ? .455f : .30f) - P.Age * 8.f * K, Size, FLinearColor(P.Color.R, P.Color.G, P.Color.B, A), true);
	}
}
