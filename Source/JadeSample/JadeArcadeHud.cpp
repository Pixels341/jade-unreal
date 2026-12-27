// What the screen shows at a table in the arcade: whose turn it is, the balls of both sides, how hard the shot will be, the big words, and the keys.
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
	const bool bPool = T->Number < 2;
	const float PX = bPool ? X : 356.f * K;                       // over the air hockey table hangs a board of its own, which stays in sight
	FString Turn, Under = T->Note;
	const TCHAR* Keys = TEXT("");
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
			DrawRect(Plate9, X - BW * .5f - 6.f * K, Y0 - 6.f * K, BW + 12.f * K, 30.f * K);
			DrawRect(FLinearColor(FMath::Min(1.f, .45f + At), FMath::Max(.18f, 1.f - .8f * At), .32f, 1.f), X - BW * .5f, Y0, BW * At, 18.f * K);
			for (int32 I = 1; I < 4; ++I) DrawRect(FLinearColor(1.f, 1.f, 1.f, .22f), X - BW * .5f + BW * .25f * I, Y0, 2.f * K, 18.f * K);
			const float R1 = 34.f * K, CX = X + BW * .5f + 70.f * K, CY = Y0 + 9.f * K;
			for (int32 I = 0; I < 17; ++I) { const float Y1 = -R1 + (I + .5f) * R1 * 2.f / 17.f, HW = FMath::Sqrt(FMath::Max(0.f, R1 * R1 - Y1 * Y1)); DrawRect(FLinearColor(.95f, .94f, .90f, .95f), CX - HW, CY + Y1 - R1 / 17.f, HW * 2.f, R1 * 2.f / 17.f + 1.f); }
			DrawRect(FLinearColor(.82f, .12f, .14f, 1.f), CX - static_cast<float>(P.Side1) * R1 * .68f - 5.f * K, CY - static_cast<float>(P.High) * R1 * .68f - 5.f * K, 10.f * K, 10.f * K);
		}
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
