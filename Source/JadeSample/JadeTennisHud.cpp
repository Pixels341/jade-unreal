// What stands on the screen for tennis: the menu, the question from another player, and during a match the points, what the umpire says and the keys.
#include "JadeGame.h"
#include "JadeCharacter.h"
#include "JadeLink.h"
#include "JadeTennis.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	const FLinearColor Clear(1.f, 1.f, 1.f, .95f), Dim(1.f, 1.f, 1.f, .66f), Rose(1.f, .45f, .62f, 1.f), Yellow(.80f, .93f, .21f, 1.f), Plate(0.f, 0.f, 0.f, .42f);
}

/** Against whom, how strong, how long. */
void AJadeHUD::TennisMenu(float W, float H, float K)
{
	const auto Hit = [this](std::initializer_list<FKey> Keys) { for (const FKey& Key : Keys) if (PlayerOwner->WasInputKeyJustPressed(Key)) return true; return false; };
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	const float X = W * .5f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, .45f), W * .28f, H * .15f, W * .44f, H * .69f);
	Say(TEXT("Tennis"), X, H * .18f, 3.f * K, Rose, true);
	Say(TEXT("You run by yourself and only swing: early or late aims the ball."), X, H * .275f, 1.2f * K, Dim, true);
	TArray<int32> Whom = { -1 };
	if (Link && Link->Together()) for (int32 I = 0; I < UJadeLink::Seats; ++I) if (Link->Other(I)) Whom.Add(I);
	if (!Whom.Contains(Court.Seat)) Court.Seat = -1;
	const bool bComputer = Court.Seat < 0;
	const FString Other = bComputer ? FString(TEXT("The computer")) : FString(JadeMoves::Bodies[FMath::Max(Link->Other(Court.Seat)->Person(), 0)].Name);
	const FJadeForce& F = AJadeTennis::Forces[Court.Level];
	const FJadePoints::FLength& L = FJadePoints::Lengths[Court.Length];
	struct FRow { const TCHAR* Name; FString Now; FString About; };
	TArray<FRow> Rows;
	Rows.Add({ TEXT("Against"), Other, Whom.Num() > 1 ? TEXT("") : TEXT("for another player, start a game with a code first (Esc, then H)") });
	Rows.Add({ TEXT("How long"), L.Name, L.About });
	if (bComputer) Rows.Add({ TEXT("How strong"), F.Name, F.About });
	const int32 Many = Rows.Num();
	Row = (FMath::Min(Row, Many - 1) + (Hit({ EKeys::S, EKeys::Down, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down }) ? 1 : 0) - (Hit({ EKeys::W, EKeys::Up, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up }) ? 1 : 0) + Many) % Many;
	const int32 Step = (Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::LeftMouseButton }) ? 1 : 0) - (Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::RightMouseButton }) ? 1 : 0);
	if (Step)
	{
		if (Row == 0) Court.Seat = Whom[(Whom.IndexOfByKey(Court.Seat) + Step + Whom.Num()) % Whom.Num()];
		if (Row == 1) Court.Length = (Court.Length + Step + 3) % 3;
		if (Row == 2) Court.Level = (Court.Level + Step + 3) % 3;
		Court.Write();
	}
	const float Line = 74.f * K, Top = H * .36f;
	for (int32 I = 0; I < Many; ++I)
	{
		const bool bOn = I == Row;
		if (bOn) DrawRect(FLinearColor(1.f, 1.f, 1.f, .08f), X - 380.f * K, Top + Line * I - 7.f * K, 760.f * K, Line - 6.f * K);
		Say(Rows[I].Name, X - 350.f * K, Top + Line * I, 1.35f * K, bOn ? Clear : Dim);
		Say(bOn ? TEXT("<   ") + Rows[I].Now + TEXT("   >") : Rows[I].Now, X + 130.f * K, Top + Line * I, 1.35f * K, bOn ? Rose : Clear, true);
		if (!Rows[I].About.IsEmpty()) Say(Rows[I].About, X + 130.f * K, Top + Line * I + 34.f * K, .92f * K, Dim, true);
	}
	Say(TEXT("W S   Choose          A D   Change"), X, Top + Line * Many + 14.f * K, 1.05f * K, Dim, true);
	Say(bComputer ? TEXT("Enter   Play") : *FString::Printf(TEXT("Enter   Ask %s"), *Other), X, H * .675f, 1.7f * K, Rose, true);
	Say(TEXT("Esc   Back"), X, H * .79f, 1.4f * K, Clear, true);
	if (!Hit({ EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom })) return;
	bCourt = false;
	Pause(false);
	if (!bComputer) { AJadeTennis::Ask(*GetWorld(), Court.Seat, Court.Length); return; }
	FJadeMatch M = Court;
	M.Mine = 0; M.First = FMath::RandRange(0, 1);
	AJadeTennis::Open(*GetWorld(), M);
}

/** Somebody asks for a match, or has been asked. True: the keys Y and N are meant for this. */
void AJadeHUD::Invited(float W, float H, float K)
{
	UWorld& World = *GetWorld();
	AJadeTennis::Wait(World, World.GetDeltaSeconds());
	const UJadeLink* Link = World.GetSubsystem<UJadeLink>();
	const float X = W * .5f, Y = H * .20f;
	const auto Name = [&](int32 Seat) { const AJadeCharacter* C = Link ? Link->Other(Seat) : nullptr; return FString(C ? JadeMoves::Bodies[FMath::Max(C->Person(), 0)].Name : TEXT("The other player")); };
	if (const AJadeTennis::FAsk& A = AJadeTennis::Asked; A.Seat >= 0)
	{
		const FJadePoints::FLength& L = FJadePoints::Lengths[A.Length];
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .55f), X - 330.f * K, Y - 20.f * K, 660.f * K, 150.f * K);
		Say(Name(A.Seat) + TEXT(" asks you to play tennis"), X, Y, 1.7f * K, Rose, true);
		Say(FString::Printf(TEXT("%s, %s"), L.Name, L.About), X, Y + 46.f * K, 1.1f * K, Dim, true);
		Say(TEXT("Y   Play          N   Not now"), X, Y + 82.f * K, 1.4f * K, Clear, true);
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::Y)) AJadeTennis::Answer(World, true);
		else if (PlayerOwner->WasInputKeyJustPressed(EKeys::N)) AJadeTennis::Answer(World, false);
	}
	else if (const AJadeTennis::FAsk& B = AJadeTennis::Asking; B.Seat >= 0)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .45f), X - 300.f * K, Y - 20.f * K, 600.f * K, 105.f * K);
		Say(TEXT("Waiting for ") + Name(B.Seat), X, Y, 1.5f * K, Clear, true);
		Say(TEXT("N   Cancel"), X, Y + 42.f * K, 1.1f * K, Dim, true);
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::N)) AJadeTennis::Cancel(World);
	}
}

void AJadeHUD::Tennis(AJadeTennis& Game, float W, float H, float K)
{
	const float X = W * .5f, Left = 40.f * K, Top = 40.f * K, Line = 52.f * K;
	const FJadePoints& S = Game.Score;
	const bool bOver = Game.Phase() == AJadeTennis::EPhase::Over;
	// the points: your line first
	DrawRect(Plate, Left, Top, 430.f * K, Line * 2.f + 44.f * K);
	Say(TEXT("Games"), Left + 262.f * K, Top + 8.f * K, .85f * K, Dim, true);
	Say(TEXT("Points"), Left + 366.f * K, Top + 8.f * K, .85f * K, Dim, true);
	for (int32 R = 0; R < 2; ++R)
	{
		const int32 I = R ? 1 - Game.Mine() : Game.Mine();
		const float Y = Top + 36.f * K + Line * R;
		if (S.Server == I && !bOver) DrawRect(Yellow, Left + 14.f * K, Y + 14.f * K, 11.f * K, 11.f * K);
		Say(Game.NameOf(I), Left + 38.f * K, Y, 1.6f * K, R ? Clear : Rose);
		Say(FString::FromInt(S.Games[I]), Left + 262.f * K, Y, 1.7f * K, Clear, true);
		if (!bOver) Say(S.Shown(I), Left + 366.f * K, Y, 1.7f * K, Yellow, true);
	}
	// what was just called
	float Y = H * .25f;
	for (const AJadeTennis::FWord& A : Game.Words)
	{
		const float Long = A.bSmall ? 1.7f : 1.5f, In = FMath::Clamp(A.Age / .12f, 0.f, 1.f), Fade = FMath::Clamp((Long - A.Age) / .35f, 0.f, 1.f), Size = (A.bSmall ? 1.9f : 3.6f) * (1.f + .35f * (1.f - In)) * K;
		FLinearColor C = A.Color; C.A = Fade * FMath::Min(1.f, In * 1.5f);
		Say(A.Text, X, Y, Size, C, true);
		Y += (A.bSmall ? 46.f : 82.f) * K;
	}
	const FString Now = Game.Line();
	if (!Now.IsEmpty()) Say(Now, X, H * .80f, 1.4f * K, Clear, true);
	float At = 0.f, Best = 0.f;
	if (Game.Meter(At, Best))
	{
		const float Wide = 420.f * K, MX = X - Wide * .5f, MY = H * .76f, High = 18.f * K;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .55f), MX - 3.f * K, MY - 3.f * K, Wide + 6.f * K, High + 6.f * K);
		DrawRect(FLinearColor(.80f, .93f, .21f, .85f), MX + Wide * (Best - .07f), MY, Wide * .14f, High);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, .95f), MX + Wide * At - 3.f * K, MY - 5.f * K, 6.f * K, High + 10.f * K);
	}
	const bool bServe = Game.Serving() && (Game.Phase() == AJadeTennis::EPhase::Ready || Game.Phase() == AJadeTennis::EPhase::Toss || Game.Phase() == AJadeTennis::EPhase::Set);
	Say(FString(bOver ? TEXT("") : bServe ? TEXT("Click   Throw, then swing      ") : TEXT("Click or flick the mouse   Swing; early or late aims the ball      Right click   Lob      Q   Slice      ")) + TEXT("V   View      E   Leave"), 40.f * K, H - 60.f * K, .95f * K, Dim);
}
