#include "JadeSkirt.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr float Round[2][2] = { { .093f, .065f }, { .066f, .046f } }, Gap = .013f;      // how thick thigh and shin are at both ends, and how far the cloth keeps away
	float Ease(float A, float B, float T) { T = FMath::Clamp((T - A) / (B - A), 0.f, 1.f); return T * T * (3.f - 2.f * T); }
	float Keep(float Speed, float Dt) { return 1.f - FMath::Exp(-Speed * Dt); }
	FVector Ours(double A, double B, double C) { return FVector(A, C, B); }                   // the game counts x, up, ahead
	template <typename T> void Fill(const FJsonObject& J, const TCHAR* Name, TArray<T>& Out)
	{
		for (const TSharedPtr<FJsonValue>& E : J.GetArrayField(Name)) Out.Add(static_cast<T>(E->AsNumber()));
	}
}

UJadeSkirt::UJadeSkirt()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;          // after everybody has taken their pose
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetBoundsScale(2.5f);
}

bool UJadeSkirt::Hang(USkeletalMeshComponent* On, const FString& Name)
{
	Body = On; N = 0; bFresh = true;
	FString Text;
	TSharedPtr<FJsonObject> J;
	if (!On || !On->GetSkeletalMeshAsset() || !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Jade/Skirts") / Name + TEXT(".json")))) return false;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return false;
	Rows = J->GetIntegerField(TEXT("rows")); Cols = J->GetIntegerField(TEXT("cols"));
	bDrape = J->GetStringField(TEXT("kind")) == TEXT("drape");
	Leg = J->GetNumberField(TEXT("leg")); Boot = J->GetNumberField(TEXT("boot")); Size = J->GetNumberField(TEXT("size"));
	TArray<float> At;
	Wide.Reset(); Joint.Reset(); Weight.Reset(); Rest.Reset(); Scan.Reset(); Used.Reset(); Back.Reset(); Hold.Reset(); Firm.Reset(); Links.Reset();
	Fill(*J, TEXT("at"), At); Fill(*J, TEXT("wide"), Wide); Fill(*J, TEXT("joint"), Joint); Fill(*J, TEXT("weight"), Weight);
	const int32 Count = Rows * Cols;
	if (Rows < 4 || Cols < 4 || At.Num() != 3 * Count || Wide.Num() != Count || Joint.Num() != 4 * Count || Weight.Num() != 4 * Count) return false;
	const TArray<TSharedPtr<FJsonValue>>& F = J->GetArrayField(TEXT("from"));
	const FVector From = Ours(F[0]->AsNumber(), F[1]->AsNumber(), F[2]->AsNumber());
	for (int32 I = 0; I < Count; ++I) { Rest.Add(Ours(At[3 * I], At[3 * I + 1], At[3 * I + 2])); Scan.Add((Rest[I] - From) / Size); }

	// the bones it needs, and where they are at rest
	const FReferenceSkeleton& S = On->GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto Place = [&S](int32 B) { FTransform T = S.GetRefBonePose()[B]; for (int32 P = S.GetParentIndex(B); P != INDEX_NONE; P = S.GetParentIndex(P)) T *= S.GetRefBonePose()[P]; return T; };
	for (const TSharedPtr<FJsonValue>& E : J->GetArrayField(TEXT("joints")))
	{
		const int32 B = S.FindBoneIndex(FName(*E->AsString()));
		if (B == INDEX_NONE) return false;
		Used.Add(B); Back.Add(Place(B).Inverse());
	}
	Hips = S.FindBoneIndex(FName(*J->GetStringField(TEXT("hips"))));
	if (Hips == INDEX_NONE) return false;
	const TArray<TSharedPtr<FJsonValue>>& Two = J->GetArrayField(TEXT("legs"));
	FVector L[2][3];
	for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 3; ++K)
	{
		LegBones[I][K] = S.FindBoneIndex(FName(*Two[I]->AsArray()[K]->AsString()));
		if (LegBones[I][K] == INDEX_NONE) return false;
		L[I][K] = Place(LegBones[I][K]).GetLocation() / 100. * Size + From;
	}
	// how near the legs come to the cloth when they stand as they were scanned: no leg pushes it out further than that
	const float K1 = Leg * Size;
	for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 2; ++K)
	{
		Near[I][K].SetNum(Count);
		const FVector D = L[I][K + 1] - L[I][K];
		const float R0 = Round[K][0] * K1, R1 = K ? FMath::Max(Round[1][1] * K1, Boot) : Round[0][1] * K1;
		for (int32 Q = 0; Q < Count; ++Q)
		{
			const float T = FMath::Clamp(FVector::DotProduct(Rest[Q] - L[I][K], D) / D.SizeSquared(), 0., 1.), Full = R0 + (R1 - R0) * T + Gap * Size;
			Near[I][K][Q] = FMath::Min(1.f, FMath::Max(.55f, FVector::Dist(Rest[Q], L[I][K] + D * T) / Full * .985f));
		}
	}
	// over the hips the cloth has a body below it: there it cannot sink in
	const double Crotch = (L[0][0].Z + L[1][0].Z) / 2.;
	for (int32 I = 2 * Cols; I < Count; ++I) if (Rest[I].Z > Crotch - .13 * Size) Firm.Add(I);
	// how far apart the places are at rest, and how far the cloth between them reaches when its folds are pulled out
	const auto Id = [this](int32 R, int32 C) { return R * Cols + (C + Cols) % Cols; };
	const auto Far = [this](int32 A, int32 B) { return static_cast<float>(FVector::Dist(Rest[A], Rest[B])); };
	for (int32 R = 1; R < Rows; ++R) for (int32 C = 0; C < Cols; ++C)
	{
		const int32 A = Id(R, C);
		const float Mine = R == 1 ? 0.f : 1.f;
		if (R < Rows - 1)
		{
			const int32 B = Id(R + 1, C);
			const float D = Far(A, B);
			Links.Add({ A, B, D, D * 1.01f, Mine, 1.f, .8f });
			for (const int32 To : { -1, 1 }) { const int32 E = Id(R + 1, C + To); const float Q = Far(A, E); Links.Add({ A, E, Q, FMath::Max(Q * 1.03f, FMath::Sqrt(D * D + FMath::Square(FMath::Max(Wide[A], Wide[E])))), Mine, 1.f, .06f }); }
		}
		if (R > 1)
		{
			const int32 B = Id(R, C + 1);
			const float D = Far(A, B);
			Links.Add({ A, B, D, FMath::Max(D * 1.02f, Wide[A]), 1.f, 1.f, .10f });
			if (R < Rows - 2) { const int32 E = Id(R + 2, C); const float Q = Far(A, E); Links.Add({ A, E, Q, Q * 1.02f, 1.f, 1.f, .05f }); }
		}
	}
	const float Least[] = { 1.f, 1.f, .60f, .26f, .10f }, Own = J->GetNumberField(TEXT("hold"));
	for (int32 R = 0; R < Rows; ++R) Hold.Add(FMath::Max(Own, R < 5 ? Least[R] : 0.f));
	Frames(Rest, Turn);
	X = Goal = Rest; V.Init(FVector::ZeroVector, Count); Old = X; Bones.SetNum(Used.Num());
	N = Count;
	return true;
}

/** Which way the cloth lies at every place: three directions each, as the rows of a matrix. */
void UJadeSkirt::Frames(const TArray<FVector>& P, TArray<FMatrix>& Out) const
{
	Out.SetNum(P.Num());
	for (int32 R = 0; R < Rows; ++R) for (int32 C = 0; C < Cols; ++C)
	{
		const FVector U = P[R * Cols + (C + 1) % Cols] - P[R * Cols + (C + Cols - 1) % Cols], Down = (P[FMath::Min(Rows - 1, R + 1) * Cols + C] - P[FMath::Max(0, R - 1) * Cols + C]).GetSafeNormal();
		const FVector Away = FVector::CrossProduct(U, Down).GetSafeNormal();
		if (Away.IsZero() || Down.IsZero()) { if (Out[R * Cols + C].GetScaledAxis(EAxis::X).IsNearlyZero()) Out[R * Cols + C] = FMatrix::Identity; continue; }     // folded flat: as it lay before
		Out[R * Cols + C] = FMatrix(FVector::CrossProduct(Down, Away), Down, Away, FVector::ZeroVector);
	}
}

void UJadeSkirt::TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Function)
{
	if (N && Body && Body->GetSkeletalMeshAsset() && !Body->GetComponentSpaceTransforms().IsEmpty()) { Move(Dt); Show(); }
	Super::TickComponent(Dt, Kind, Function);
}

void UJadeSkirt::Move(float Dt)
{
	const TArray<FTransform>& Pose = Body->GetComponentSpaceTransforms();
	const FTransform& World = Body->GetComponentTransform();
	const auto Where = [&](int32 B) { return Pose.IsValidIndex(B) ? (Pose[B] * World).GetLocation() / 100. : FVector::ZeroVector; };
	// where the bones alone would carry every place
	for (int32 K = 0; K < Used.Num(); ++K) Bones[K] = Pose.IsValidIndex(Used[K]) ? Back[K] * Pose[Used[K]] * World : World;
	for (int32 I = 0; I < N; ++I)
	{
		FVector Sum = FVector::ZeroVector;
		for (int32 K = 0; K < 4; ++K) if (const uint8 W = Weight[4 * I + K]) Sum += Bones[Joint[4 * I + K]].TransformPosition(Scan[I] * 100.) * (W / 25500.);
		Goal[I] = Sum;
	}
	const FQuat Hip = (Pose[Hips] * World).GetRotation() * (Back[FMath::Max(0, Used.Find(Hips))]).GetRotation();
	const FVector UpNow = Hip.RotateVector(FVector::UpVector), Ahead = Hip.RotateVector(FVector(0., 1., 0.)), Here = Where(Hips);
	const float YawNow = static_cast<float>(FMath::Atan2(Ahead.Y, Ahead.X));
	FVector L[2][3];
	for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 3; ++K) L[I][K] = Where(LegBones[I][K]);
	Now += Dt;
	if (Dt < .002f && !bFresh) return;
	if (bFresh || Dt > .4f || FVector::Dist(Was, Here) > FMath::Max(1.5f, 90.f * Dt))
	{
		X = Goal; for (FVector& S : V) S = FVector::ZeroVector;
		Go = Pull = FVector::ZeroVector; Was = Here; Yaw = YawNow; Calm = 1.f; bFresh = false;
		for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 3; ++K) LegWas[I][K] = L[I][K] - Here;
		return;
	}
	Dt = FMath::Min(Dt, .05f);
	// it travels with the hips; what it feels of the way is the air and every start and stop
	const FVector Moved = Here - Was, Speed = Moved / Dt, Jerk = ((Speed - Go) * (Keep(14.f, Dt) / Dt)).GetClampedToMaxSize(14.);
	Go += (Speed - Go) * Keep(14.f, Dt);
	Pull += (Jerk - Pull) * Keep(20.f, Dt);
	const FQuat Round1(FVector::UpVector, FMath::FindDeltaAngleRadians(Yaw, YawNow) * .55f);
	for (int32 I = 2 * Cols; I < N; ++I) { const FVector D = Round1.RotateVector(FVector(X[I].X - Was.X, X[I].Y - Was.Y, 0.)); X[I] = FVector(Here.X + D.X, Here.Y + D.Y, X[I].Z + Moved.Z); }
	Was = Here; Yaw = YawNow;
	// sitting, crouching, lying: then the cloth lies on the legs
	float Bent = 9.f;
	double Far = 0.;
	for (int32 I = 0; I < 2; ++I)
	{
		Bent = FMath::Min(Bent, static_cast<float>(FMath::Acos(FMath::Clamp(-FVector::DotProduct((L[I][1] - L[I][0]).GetSafeNormal(), UpNow), -1., 1.))));
		for (int32 K = 0; K < 3; ++K) Far = FMath::Max(Far, FVector::Dist(L[I][K] - Here, LegWas[I][K]));
	}
	const float Lying = FMath::Max(Ease(.75f, 1.15f, Bent), Ease(-.78f, -.45f, static_cast<float>(-UpNow.Z)));
	Calm += (Lying - Calm) * Keep(Lying > Calm ? 14.f : 5.f, Dt);
	const float Gust = .5f + .5f * FMath::Sin(Now * .37f) * FMath::Sin(Now * .83f + 1.f);
	const FVector Air = (-Go + FVector(.55, .25, 0.) * (.4 + Gust)).GetClampedToMaxSize(6.);
	const float Drag = bDrape ? 1.25f : .9f;
	const int32 Parts = FMath::Min(8, FMath::Max(Dt > .02f ? 3 : 2, FMath::CeilToInt(static_cast<float>(Far) / (.032f * Size))));
	const float H = Dt / Parts, Low = static_cast<float>(FMath::Min(L[0][2].Z, L[1][2].Z)) - .16f * Size, Soft = FMath::Exp(-2.2f * H), Flutter = FMath::Min(1.f, static_cast<float>(Air.Size()) / 5.f) * 1.6f;
	TArray<float, TInlineAllocator<16>> Held;
	for (const float K : Hold) Held.Add(1.f - FMath::Pow(FMath::Max(0.f, 1.f - (1.f - K * (1.f - Calm) - Calm * .80f) * 0.f - (K * (1.f - Calm) + Calm * .80f)), H * 120.f));
	for (int32 Q = 0; Q < Parts; ++Q)
	{
		// a quick leg goes its way in small steps, so that it never jumps through the cloth
		const float F = (Q + 1.f) / Parts, T = Now + F * Dt;
		FVector Path[2][3];
		for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 3; ++K) Path[I][K] = Here + FMath::Lerp(L[I][K] - Here, LegWas[I][K], 1. - F);
		for (int32 I = 0; I < 2 * Cols; ++I) X[I] += (Goal[I] - X[I]) * (Q == Parts - 1 ? 1. : 1. / (Parts - Q));
		Old = X;
		for (int32 I = 2 * Cols; I < N; ++I)
		{
			const int32 R = I / Cols;
			const double W = Flutter * FMath::Sin(T * 13.f + (I % Cols) * 1.7f + R * .9f);
			FVector& S = V[I];
			S.X = (S.X + H * (Drag * (Air.X - S.X) - Pull.X * .55 + W * Air.Y * .3)) * Soft;
			S.Y = (S.Y + H * (Drag * (Air.Y - S.Y) - Pull.Y * .55 - W * Air.X * .3)) * Soft;
			S.Z = (S.Z - H * (9.3 * Size + Pull.Z * .4 - Drag * Air.Z * .6)) * Soft;
			X[I] += S * H;
			X[I] += (Goal[I] - X[I]) * Held[R];
		}
		for (int32 E = 0; E < 3; ++E)
		{
			for (const FLink& K : Links)
			{
				const FVector D = X[K.B] - X[K.A];
				const double Long = FMath::Max(D.Size(), 1e-6), Most = K.Most;
				double Too = Long > Most ? (Long - Most) / Long : 0.;
				Too += (FMath::Min(Long, Most) - K.Rest) / Long * K.Back * (1. - Too);
				const double W = Too / (K.WeightA + K.WeightB);
				X[K.A] += D * (W * K.WeightA); X[K.B] -= D * (W * K.WeightB);
			}
			Push(Path, Low);
		}
		for (int32 I = 2 * Cols; I < N; ++I) V[I] = ((X[I] - Old[I]) / H).GetClampedToMaxSize(5.);
	}
	for (int32 I = 0; I < 2; ++I) for (int32 K = 0; K < 3; ++K) LegWas[I][K] = L[I][K] - Here;
}

/** Out of the legs, the hips and the ground. */
void UJadeSkirt::Push(const FLeg* Legs, float Low)
{
	const float K1 = Leg * Size;
	for (int32 S = 0; S < 2; ++S) for (int32 J = 0; J < 2; ++J)
	{
		const FVector P = Legs[S][J], D = Legs[S][J + 1] - P;
		const double Long = FMath::Max(D.SizeSquared(), 1e-6);
		const float R0 = Round[J][0] * K1 + Gap * Size, R1 = (J ? FMath::Max(Round[1][1] * K1, Boot) : Round[0][1] * K1) + Gap * Size;
		for (int32 I = 2 * Cols; I < N; ++I)
		{
			const double T = FMath::Clamp(FVector::DotProduct(X[I] - P, D) / Long, 0., 1.);
			const FVector E = X[I] - P - D * T;
			const double R = (R0 + (R1 - R0) * T) * Near[S][J][I], D2 = E.SizeSquared();
			if (D2 < R * R && D2 > 1e-10) X[I] += E * (R / FMath::Sqrt(D2) - 1.);
		}
	}
	for (const int32 I : Firm)
	{
		const FVector Out = FVector(Goal[I].X - Was.X, Goal[I].Y - Was.Y, 0.).GetSafeNormal();
		const double D = FVector::DotProduct(X[I] - Goal[I], Out) + .004 * Size;
		if (D < 0.) X[I] -= Out * D;
	}
	for (int32 I = 2 * Cols; I < N; ++I) X[I].Z = FMath::Max(X[I].Z, static_cast<double>(Low));
}

/** Gives the places to the picture, as bones. */
void UJadeSkirt::Show()
{
	if (BoneSpaceTransforms.Num() < N + 1) return;
	TArray<FMatrix> Lie;
	Frames(X, Lie);
	const FTransform& World = GetComponentTransform();
	const FQuat Undo = World.GetRotation().Inverse();
	BoneSpaceTransforms[0] = FTransform::Identity;
	const FReferenceSkeleton& S = GetSkinnedAsset()->GetRefSkeleton();
	static const TArray<FName> Names = [] { TArray<FName> A; for (int32 I = 0; I < 400; ++I) A.Add(FName(*FString::Printf(TEXT("N%d"), I))); return A; }();
	for (int32 I = 0; I < N; ++I)
	{
		const int32 B = S.FindBoneIndex(Names[I]);
		if (B == INDEX_NONE) continue;
		FQuat Q;
		if (I < 2 * Cols)                                                       // sewn to the waist
		{
			Q = FQuat(0., 0., 0., 0.);
			for (int32 K = 0; K < 4; ++K) if (const uint8 W = Weight[4 * I + K]) { FQuat One = Bones[Joint[4 * I + K]].GetRotation(); if ((One | Q) < 0.) One = -One; Q += One * (W / 255.); }
			Q.Normalize();
		}
		else Q = (Turn[I].GetTransposed() * Lie[I]).ToQuat().GetNormalized();
		BoneSpaceTransforms[B] = FTransform(Undo * Q, World.InverseTransformPosition(X[I] * 100.));
	}
	MarkRefreshTransformDirty();
}
