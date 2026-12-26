#include "JadeWay.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	constexpr float Between1 = 200.f, Lane = 240.f, Curb = 355.f;                       // the points of a way, and how far right of the middle it goes and stops
	constexpr float Quickest = 2200.f, Slowest = 550.f, Aside = 300.f, Slowing = 240.f, Going1 = 250.f;   // cm/s and cm/s²
	double Turn2(const FVector2D& A, const FVector2D& B) { return FMath::Atan2(FVector2D::CrossProduct(A, B), FVector2D::DotProduct(A, B)); }

	/** Points at equal distances along a line. */
	TArray<FVector2D> Even(const TArray<FVector2D>& In, double Step)
	{
		TArray<FVector2D> Out;
		if (In.IsEmpty()) return Out;
		Out.Add(In[0]);
		double Rest = Step;
		for (int32 I = 1; I < In.Num(); ++I)
		{
			FVector2D A = In[I - 1];
			const FVector2D B = In[I];
			double Long = FVector2D::Distance(A, B);
			while (Long >= Rest) { A += (B - A) * (Rest / Long); Out.Add(A); Long -= Rest; Rest = Step; }
			Rest -= Long;
		}
		if (FVector2D::Distance(Out.Last(), In.Last()) > 30.) Out.Add(In.Last());
		return Out;
	}
	/** Corners become round. */
	void Round(TArray<FVector2D>& P, int32 From, int32 To, int32 Times)
	{
		for (int32 T = 0; T < Times; ++T)
		{
			const TArray<FVector2D> Was = P;
			for (int32 I = FMath::Max(1, From); I < FMath::Min(To, P.Num() - 1); ++I) P[I] = (Was[I - 1] + Was[I] * 2. + Was[I + 1]) / 4.;
		}
	}
}

const FJadeRoads& FJadeRoads::Get()
{
	static const FJadeRoads All = []
	{
		FJadeRoads R;
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() / TEXT("Jade/World/roads.txt")));
		int32 Row = 0;
		const auto Count = [&](const TCHAR* Word) { FString Left, Right; if (!Lines.IsValidIndex(Row) || !Lines[Row].Split(TEXT(" "), &Left, &Right) || Left != Word) return 0; ++Row; return FCString::Atoi(*Right); };
		const int32 N = Count(TEXT("points"));
		R.Links.SetNum(N);
		for (int32 I = 0; I < N && Lines.IsValidIndex(Row); ++I, ++Row)
		{
			TArray<FString> W;
			Lines[Row].ParseIntoArray(W, TEXT(" "));
			R.Points.Add(W.Num() > 1 ? FVector2D(FCString::Atod(*W[0]), FCString::Atod(*W[1])) * 100. : FVector2D::ZeroVector);
			for (int32 K = 3; K < W.Num(); ++K) if (const int32 J = FCString::Atoi(*W[K]); J >= 0 && J < N) { R.Links[I].Add(J); R.Links[J].Add(I); }
		}
		for (int32 I = Count(TEXT("places")); I > 0 && Lines.IsValidIndex(Row); --I, ++Row)
		{
			TArray<FString> W;
			Lines[Row].ParseIntoArray(W, TEXT(" "));
			if (W.Num() < 4) continue;
			FPlace P;
			P.At = FVector2D(FCString::Atod(*W[0]), FCString::Atod(*W[1])) * 100.;
			P.bPaved = W[2] == TEXT("1");
			W.RemoveAt(0, 3);
			P.Name = FString::Join(W, TEXT(" "));
			R.Places.Add(P);
		}
		return R;
	}();
	return All;
}

int32 FJadeRoads::Nearest(const FVector2D& At) const
{
	int32 Best = INDEX_NONE;
	double Far = 1e30;
	for (int32 I = 0; I < Points.Num(); ++I) if (const double D = FVector2D::DistSquared(Points[I], At); D < Far) { Far = D; Best = I; }
	return Best;
}

TArray<FVector2D> FJadeRoads::Between(int32 From, int32 To, const FVector2D& Looks) const
{
	struct FTry { double Cost; int32 At; bool operator<(const FTry& O) const { return Cost < O.Cost; } };
	TArray<FVector2D> Out;
	if (!Points.IsValidIndex(From) || !Points.IsValidIndex(To)) return Out;
	TArray<double> Cost; Cost.Init(1e30, Points.Num());
	TArray<int32> Came; Came.Init(INDEX_NONE, Points.Num());
	TArray<FTry> Open;
	Cost[From] = 0.;
	Open.HeapPush({ 0., From });
	while (Open.Num())
	{
		FTry Now;
		Open.HeapPop(Now);
		if (Now.At == To) break;
		if (Now.Cost > Cost[Now.At]) continue;
		for (const int32 J : Links[Now.At])
		{
			double C = Now.Cost + FVector2D::Distance(Points[Now.At], Points[J]);
			if (Now.At == From && FVector2D::DotProduct(Points[J] - Points[From], Looks) < 0.) C += 9000.;
			if (C < Cost[J]) { Cost[J] = C; Came[J] = Now.At; Open.HeapPush({ C, J }); }
		}
	}
	if (Cost[To] > 1e29) return Out;
	for (int32 I = To; I != INDEX_NONE; I = Came[I]) Out.Insert(Points[I], 0);
	return Out;
}

bool FJadeWay::Go(int32 Place, const FVector2D& At, const FVector2D& Looks)
{
	const FJadeRoads& R = FJadeRoads::Get();
	Stop();
	if (!R.Places.IsValidIndex(Place)) return false;
	const FJadeRoads::FPlace& P = R.Places[Place];
	const int32 Start = R.Nearest(At), End = R.Nearest(P.At);
	TArray<FVector2D> Mid = Even(R.Between(Start, End, Looks), Between1), Line;
	const bool bOff = P.bPaved && FVector2D::Distance(P.At, R.Points[End]) > 600.;
	if (Mid.Num() > 3)
	{
		// from the middle of the road into the right lane; at the end to the side of the road
		for (int32 I = 0; I < Mid.Num(); ++I)
		{
			const FVector2D Dir = (Mid[FMath::Min(I + 1, Mid.Num() - 1)] - Mid[FMath::Max(I - 1, 0)]).GetSafeNormal();
			const float K = bOff ? 0.f : FMath::SmoothStep(static_cast<float>(Mid.Num() - 13), static_cast<float>(Mid.Num() - 3), static_cast<float>(I));
			Line.Add(Mid[I] + FVector2D(-Dir.Y, Dir.X) * FMath::Lerp(Lane, Curb, K));
		}
		Round(Line, 1, Line.Num(), 5);
		// onto the road: a little further along the way, so that it joins smoothly
		int32 Join = 0;
		for (int32 I = 1; I < FMath::Min(40, Line.Num()); ++I) if (FVector2D::DistSquared(Line[I], At) < FVector2D::DistSquared(Line[Join], At)) Join = I;
		const bool bOn = FVector2D::Distance(Line[Join], At) < 120.;
		Join = FMath::Min(Line.Num() - 1, Join + (bOn ? 2 : 6));
		Line.RemoveAt(0, Join);
		Line.Insert(At + Looks * (bOn ? 150. : 420.), 0);
	}
	Line.Insert(At, 0);
	if (bOff || Line.Num() < 3) Line.Add(bOff ? P.At : R.Points[End]);
	Line = Even(Line, Between1);
	Round(Line, 1, 14, 6);
	Round(Line, Line.Num() - 10, Line.Num(), 5);
	for (const FVector2D& Q : Line) Steps.Add({ Q });
	if (Steps.Num() < 3) { Stop(); return false; }
	Speeds();
	To = Place; On = 0; Waiting = Backing = Stuck = 0.f; Arrived = 0.f;
	return true;
}

/** How fast each point may be passed: slower in bends, and slowing down in time. */
void FJadeWay::Speeds()
{
	const int32 N = Steps.Num();
	for (int32 I = 0; I < N; ++I)
	{
		const FVector2D P = Steps[I].At, A = Steps[FMath::Max(0, I - 3)].At, B = Steps[FMath::Min(N - 1, I + 3)].At;
		const double Long = FMath::Max(1., (FVector2D::Distance(P, A) + FVector2D::Distance(B, P)) * .5), Bend = I < 1 || I > N - 2 ? 0. : FMath::Abs(Turn2(P - A, B - P)) / Long;
		Steps[I].Fastest = static_cast<float>(FMath::Min<double>(Quickest, FMath::Sqrt(Aside / FMath::Max(Bend, 1e-6))));
		Steps[I].Long = I ? static_cast<float>(FVector2D::Distance(P, Steps[I - 1].At)) : 0.f;
		if (I < 8) Steps[I].Fastest = FMath::Min(Steps[I].Fastest, Slowest);
	}
	Steps[N - 1].Fastest = 0.f;
	for (int32 I = N - 2; I >= 0; --I)
	{
		Steps[I].Fastest = FMath::Min(Steps[I].Fastest, FMath::Sqrt(FMath::Square(Steps[I + 1].Fastest) + 2.f * Slowing * .8f * Steps[I + 1].Long));
		Steps[I].Left = Steps[I + 1].Left + Steps[I + 1].Long;
	}
}

float FJadeWay::Seconds() const
{
	float T = 0.f;
	for (int32 I = On + 1; I < Steps.Num(); ++I) T += Steps[I].Long / FMath::Max(150.f, Steps[I].Fastest);
	return T;
}

FJadeWay::FOrder FJadeWay::Think(float Dt, const FVector2D& At, const FVector2D& Looks, float Along, float Room, float Wheelbase, float Lock)
{
	FOrder Out;
	Arrived = FMath::Max(0.f, Arrived - Dt);
	if (!Moving()) { Out.Brake = FMath::Abs(Along) > 25.f ? .3f : 0.f; Out.bHand = FMath::Abs(Along) < 60.f; return Out; }
	Out.bHand = false;
	double Best = 1e30;
	for (int32 I = On, E = FMath::Min(Steps.Num(), On + 14); I < E; ++I) if (const double D = FVector2D::DistSquared(Steps[I].At, At); D < Best) { Best = D; On = I; }
	const float V = FMath::Max(0.f, Along), Rest = Steps[On].Left;
	if (Rest < 70.f || (Rest < 190.f && V < 30.f)) { Last = To; Stop(); Arrived = 5.f; Out.Brake = .4f; Out.bHand = true; return Out; }
	if (Best > FMath::Square(1300.)) { const int32 Again = To; Go(Again, At, Looks); return Out; }
	if (Backing > 0.f)
	{
		Backing -= Dt;
		if (Backing <= 0.f) { const int32 Again = To; Go(Again, At, Looks); }
		Out.Gas = -.5f; Out.Steer = -Turned;
		return Out;
	}
	// the point it steers for
	const float Far = 340.f + V * .42f;
	int32 J = On;
	for (float D = 0.f; J < Steps.Num() - 1 && D < Far;) D += Steps[++J].Long;
	const FVector2D Off = Steps[J].At - At;
	const float A = static_cast<float>(Turn2(Looks, Off)), Angle = FMath::Atan(2.f * Wheelbase * FMath::Sin(A) / FMath::Max(250.f, static_cast<float>(Off.Size())));
	Out.Steer = FMath::Abs(A) > 1.5f ? FMath::Sign(A) : FMath::Clamp(Angle / FMath::Max(Lock, .02f), -1.f, 1.f);

	float Goal = Rest < 800.f ? FMath::Max(70.f, FMath::Sqrt(2.f * Slowing * .7f * Rest)) : 1e6f;
	Goal = FMath::Min(Goal, FMath::Max(120.f, Steps[On].Fastest));
	if (Rest >= 800.f) Goal = FMath::Min(Goal, Steps[FMath::Min(Steps.Num() - 1, On + FMath::RoundToInt(1.f + V / 100.f * .25f))].Fastest + 60.f);
	if (FMath::Abs(A) > .9f) Goal = FMath::Min(Goal, 300.f);
	const bool bShut = Room < 100.f;
	Goal = FMath::Min(Goal, FMath::Sqrt(FMath::Max(0.f, 2.f * Slowing * .8f * (Room - 90.f))));
	Waiting = bShut && V < 60.f ? Waiting + Dt : 0.f;
	if (Waiting > 4.f) { Waiting = 0.f; Backing = 1.6f; Turned = Out.Steer >= 0.f ? .8f : -.8f; }   // something that will not move: back a little and try again
	Stuck = Goal > 100.f && V < 25.f ? Stuck + Dt : 0.f;
	if (Stuck > 3.f) { Stuck = 0.f; Backing = 1.6f; Turned = Out.Steer >= 0.f ? 1.f : -1.f; }

	const float Want = FMath::Clamp((Goal - V) * 1.1f, -450.f, Going1);
	if (Want > 0.f) Out.Gas = FMath::Clamp(Want / 700.f + .05f + V / 9000.f, 0.f, 1.f);
	else if (Want < -60.f) Out.Brake = FMath::Clamp(-Want / 700.f, 0.f, 1.f);
	Out.bHand = Goal < 10.f && V < 40.f;
	return Out;
}
