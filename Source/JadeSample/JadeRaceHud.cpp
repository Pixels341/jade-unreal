// What stands on the screen before, during and after a race: the menu, the place, laps, times, the list of racers, the small map and the order at the finish.
#include "JadeGame.h"
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeLink.h"
#include "JadeRace.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	const FLinearColor Clear(1.f, 1.f, 1.f, .95f), Soft2(1.f, 1.f, 1.f, .66f), Rose(1.f, .45f, .62f, 1.f), Gold(1.f, .81f, .35f, 1.f), Sky2(.35f, .82f, 1.f, 1.f), Bad(1.f, .22f, .16f, 1.f), Plate(0.f, 0.f, 0.f, .42f);
	const TCHAR* Ending(int32 N) { return N % 10 == 1 && N != 11 ? TEXT("st") : N % 10 == 2 && N != 12 ? TEXT("nd") : N % 10 == 3 && N != 13 ? TEXT("rd") : TEXT("th"); }
	template <int32 N> int32 Next(const int32 (&List)[N], int32 Is, int32 Step) { for (int32 I = 0; I < N; ++I) if (List[I] == Is) return List[(I + Step + N) % N]; return List[0]; }
}

/** Laps, drivers, light and car. Whoever joined somebody's game only chooses a car. */
void AJadeHUD::RaceMenu(float W, float H, float K)
{
	const auto Hit = [this](std::initializer_list<FKey> Keys) { for (const FKey& Key : Keys) if (PlayerOwner->WasInputKeyJustPressed(Key)) return true; return false; };
	const UJadeLink* Link = GetWorld()->GetSubsystem<UJadeLink>();
	const bool bTwo = Link && Link->Together(), bMay = !bTwo || Link->Hosting();
	const float X = W * .5f;
	if (Soon > 0 && --Soon == 0) { bRace = false; Pause(false); AJadeRace::Open(*GetWorld(), Rules); return; }
	Say(TEXT("Race track"), X, H * .18f, 3.f * K, Rose, true);
	if (Soon > 0) { Say(TEXT("Getting the race track ready..."), X, H * .45f, 1.6f * K, Clear, true); return; }
	const TArray<int32> Cars = AJadeRace::Cars();
	const int32 Mine = AJadeRace::Chosen();
	const float Record = AJadeRace::Record(Mine);
	Say(Record > 0.f ? FString::Printf(TEXT("Your best lap with the %s: %s"), JadeCars::All()[Mine].Name, *AJadeRace::Watch(Record)) : FString(TEXT("One lap is a mile long.")), X, H * .275f, 1.2f * K, Soft2, true);
	const FString Rows[][2] = {
		{ TEXT("Your car"), JadeCars::All()[Mine].Name },
		{ TEXT("Laps"), FString::FromInt(Rules.Laps) },
		{ TEXT("Computer drivers"), Rules.Crew ? FString::FromInt(Rules.Crew) : FString(TEXT("None")) },
		{ TEXT("How good they are"), JadeSkills::All[Rules.Level].Name },
		{ TEXT("Light"), Rules.bNight ? TEXT("Night") : TEXT("Day") } };
	const int32 Many = bMay ? 5 : 1;
	Row = (Row + (Hit({ EKeys::S, EKeys::Down, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down }) ? 1 : 0) - (Hit({ EKeys::W, EKeys::Up, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up }) ? 1 : 0) + Many) % Many;
	const int32 Step = (Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::LeftMouseButton }) ? 1 : 0) - (Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::RightMouseButton }) ? 1 : 0);
	if (Step)
	{
		if (Row == 0) AJadeRace::Choose(Cars[(Cars.IndexOfByKey(Mine) + Step + Cars.Num()) % Cars.Num()]);
		if (Row == 1) Rules.Laps = Next(FJadeRules::LapChoice, Rules.Laps, Step);
		if (Row == 2) Rules.Crew = Next(FJadeRules::CrewChoice, Rules.Crew, Step);
		if (Row == 3) Rules.Level = (Rules.Level + Step + 3) % 3;
		if (Row == 4) Rules.bNight = !Rules.bNight;
		Rules.Write();
	}
	const float Line = 52.f * K, Top = H * .345f;
	for (int32 I = 0; I < Many; ++I)
	{
		const bool bOn = I == Row;
		if (bOn) DrawRect(FLinearColor(1.f, 1.f, 1.f, .08f), X - 330.f * K, Top + Line * I - 7.f * K, 660.f * K, Line - 6.f * K);
		Say(Rows[I][0], X - 300.f * K, Top + Line * I, 1.35f * K, bOn ? Clear : Soft2);
		Say(bOn ? TEXT("<   ") + Rows[I][1] + TEXT("   >") : Rows[I][1], X + 150.f * K, Top + Line * I, 1.35f * K, bOn ? Rose : Clear, true);
	}
	Say(TEXT("W S   Choose          A D   Change"), X, Top + Line * Many + 14.f * K, 1.05f * K, Soft2, true);
	if (bMay)
	{
		Say(TEXT("Enter   Start the race"), X, H * .675f, 1.7f * K, Rose, true);
		Say(bTwo ? TEXT("Everybody in your game races along, each in their own car.") : TEXT("For up to four players, start a game with a code first (Esc, then H)."), X, H * .725f, 1.1f * K, Soft2, true);
		if (Hit({ EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom })) { Rules.Seed = FMath::RandRange(1, 900000); Soon = 3; }
	}
	else Say(TEXT("Whoever made the game starts the race."), X, H * .675f, 1.2f * K, Clear, true);
	Say(TEXT("Esc   Back"), X, H * .79f, 1.4f * K, Clear, true);
}

void AJadeHUD::Race(AJadeRace& Game, float W, float H, float K)
{
	const AJadeRace::FRacer* Me = Game.Mine();
	const FJadeCourse& C = Game.Course();
	if (!Me || !C.Num()) return;
	const TArray<const AJadeRace::FRacer*> Order = Game.Order();
	const int32 Place = Order.IndexOfByKey(Me) + 1;
	const float Best = Me->Best();

	// names over the other cars
	if (const AJadeCar* Own = Me->Car.Get()) for (const AJadeRace::FRacer& R : Game.All)
	{
		const AJadeCar* Car = &R != Me && R.Crew >= 0 ? R.Car.Get() : nullptr;      // the players carry theirs already
		const double Far = Car ? FVector::Dist(Car->GetActorLocation(), Own->GetActorLocation()) : 1e9;
		if (Far > 7000.) continue;
		const FVector P = Project(Car->GetActorLocation() + FVector(0., 0., 135.));
		if (P.Z > 0.) Say(R.Name, P.X, P.Y, 1.15f * K, FLinearColor(1.f, 1.f, 1.f, static_cast<float>(FMath::Clamp((7000. - Far) / 2500., 0., .85))), true);
	}

	// place, lap and time
	DrawRect(Plate, 34.f * K, 34.f * K, 372.f * K, 150.f * K);
	Say(FString::FromInt(Place), 58.f * K, 44.f * K, 4.6f * K, Rose);
	Say(FString::Printf(TEXT("/ %d"), Order.Num()), (Place > 9 ? 164.f : 122.f) * K, 94.f * K, 1.6f * K, Soft2);
	Say(FString::Printf(TEXT("Lap   %d / %d"), FMath::Min(Me->Lap.Laps(C) + 1, Game.Rules.Laps), Game.Rules.Laps), 204.f * K, 50.f * K, 1.3f * K, Clear);
	Say(AJadeRace::Watch(Me->Done >= 0.f ? Me->Done : Game.Clock), 204.f * K, 88.f * K, 1.7f * K, Clear);
	Say(TEXT("Best   ") + (Best > 0.f ? AJadeRace::Watch(Best) : FString(TEXT("-"))), 204.f * K, 142.f * K, 1.05f * K, Soft2);
	const float Line = 33.f * K;
	if (Order.Num() > 1)
	{
		DrawRect(Plate, 34.f * K, 192.f * K, 372.f * K, Line * Order.Num() + 18.f * K);
		for (int32 I = 0; I < Order.Num(); ++I)
		{
			const AJadeRace::FRacer& R = *Order[I];
			const FLinearColor Ink = &R == Me ? Rose : R.Seat >= 0 ? Sky2 : Clear;
			const float Y = 202.f * K + Line * I;
			Say(FString::FromInt(I + 1), 56.f * K, Y, 1.05f * K, Soft2);
			Say(R.Name, 100.f * K, Y, 1.05f * K, Ink);
			const double Gap = (R.Lap.Run - Me->Lap.Run) * C.Step;
			const FString Tail = R.Done >= 0.f ? AJadeRace::Watch(R.Done) : &R == Me || Game.Held() ? FString() : FString::Printf(TEXT("%s%.0f m"), Gap > 0. ? TEXT("+") : TEXT("-"), FMath::Abs(Gap));
			Say(Tail, 268.f * K, Y, 1.05f * K, Soft2);
		}
	}

	// the lap from above, north up as in the browser game
	FVector2D Lo(1e9, 1e9), Hi(-1e9, -1e9);
	for (const FJadeCourse::FPoint& P : C.Points) { Lo = FVector2D::Min(Lo, P.At); Hi = FVector2D::Max(Hi, P.At); }
	const double Size = 250. * K, Scale = Size / FMath::Max(Hi.X - Lo.X, Hi.Y - Lo.Y);
	const FVector2D Mid(W - 60. * K - Size * .5, 60. * K + Size * .5), Half = (Lo + Hi) * .5;
	const auto Dot = [&](const FVector2D& P) { return Mid + (P - Half) * Scale; };
	for (int32 Layer = 0; Layer < 2; ++Layer) for (int32 I = 0; I < C.Num(); I += 6)
	{
		const FVector2D A = Dot(C.Points[I].At), B = Dot(C.Points[FMath::Min(I + 6, C.Num()) % C.Num()].At);
		DrawLine(A.X, A.Y, B.X, B.Y, Layer ? FLinearColor(.82f, .85f, .92f, .9f) : FLinearColor(0.f, 0.f, 0.f, .55f), (Layer ? 4.5f : 10.f) * K);
	}
	{ const FVector2D S = Dot(C.Points[0].At); DrawRect(Rose, S.X - 9.f * K, S.Y - 2.f * K, 18.f * K, 4.f * K); }
	for (int32 Pass = 0; Pass < 2; ++Pass) for (const AJadeRace::FRacer& R : Game.All) if ((&R == Me) == (Pass == 1)) if (const AJadeCar* Car = R.Car.Get())
	{
		const FVector2D P = Dot(FJadeCourse::Flat(Car->GetActorLocation()));
		const float D = (Pass ? 15.f : 11.f) * K;
		DrawRect(FLinearColor(.01f, .012f, .02f, 1.f), P.X - D * .5f - 2.f * K, P.Y - D * .5f - 2.f * K, D + 4.f * K, D + 4.f * K);
		DrawRect(Pass ? Rose : R.Seat >= 0 ? Sky2 : Gold, P.X - D * .5f, P.Y - D * .5f, D, D);
	}

	// how fast
	if (const AJadeCar* Car = Me->Car.Get())
	{
		Say(FString::FromInt(FMath::RoundToInt(Car->MilesPerHour())), W - 260.f * K, H - 150.f * K, 3.2f * K, Clear);
		Say(FString::Printf(TEXT("mph      gear %d"), Car->Gear()), W - 258.f * K, H - 70.f * K, 1.f * K, Soft2);
		Say(Car->Spec().Name, W - 258.f * K, H - 190.f * K, 1.4f * K, Rose);
	}
	if (Game.WordLeft > 0.f) Say(Game.Word, W * .5f, H * .24f, (Game.Mood > 0 && Game.Phase() == AJadeRace::EPhase::Run && Game.Clock < 2.f ? 5.f : 2.6f) * K, Game.Mood > 0 ? Gold : Game.Mood < 0 ? Bad : Clear, true);

	if (Game.Phase() == AJadeRace::EPhase::Done && Game.After > 2.6f)
	{
		const float X = W * .5f, High = 46.f * K, Top = H * .5f - High * Order.Num() * .5f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, .66f), X - 470.f * K, Top - 160.f * K, 940.f * K, High * Order.Num() + 290.f * K);
		Say(Order.Num() == 1 ? FString::Printf(TEXT("%d %s in %s"), Game.Rules.Laps, Game.Rules.Laps == 1 ? TEXT("lap") : TEXT("laps"), *AJadeRace::Watch(Me->Done)) : Place == 1 ? FString(TEXT("You won the race!")) : FString::Printf(TEXT("You finished %d%s"), Place, Ending(Place)), X, Top - 140.f * K, 2.4f * K, Place == 1 ? Gold : Clear, true);
		Say(FString::Printf(TEXT("Your best lap: %s%s"), *AJadeRace::Watch(Best), Game.bFresh ? TEXT(", your best in this car yet") : TEXT("")), X, Top - 62.f * K, 1.15f * K, Soft2, true);
		for (int32 I = 0; I < Order.Num(); ++I)
		{
			const AJadeRace::FRacer& R = *Order[I];
			const FLinearColor Ink = &R == Me ? Rose : R.Seat >= 0 ? Sky2 : Clear;
			const float Y = Top + High * I;
			Say(FString::FromInt(I + 1), X - 420.f * K, Y, 1.3f * K, Soft2);
			Say(R.Name, X - 350.f * K, Y, 1.3f * K, Ink);
			Say(R.Car.IsValid() ? R.Car->Spec().Name : TEXT(""), X - 60.f * K, Y, 1.3f * K, Soft2);
			Say(R.Done >= 0.f ? AJadeRace::Watch(R.Done) : FString(TEXT("still driving")), X + 235.f * K, Y, 1.3f * K, Ink);
		}
		const bool bMay = Game.Thinks();
		Say(bMay ? TEXT("Enter   Race again          Esc   Menu, leave") : TEXT("Whoever made the game starts the next race.          Esc   Menu, leave"), X, Top + High * Order.Num() + 50.f * K, 1.2f * K, Clear, true);
		if (bMay && (PlayerOwner->WasInputKeyJustPressed(EKeys::Enter) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) Game.Again();
	}
	else if (Game.Held() || Game.Clock < 6.f) Say(TEXT("W S   Gas, brake      A D   Steer      Space   Handbrake      V   View      R   Back on the track      Esc   Menu"), 40.f * K, H - 60.f * K, .95f * K, Soft2);
}
