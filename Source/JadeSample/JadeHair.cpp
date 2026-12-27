#include "JadeHair.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TAutoConsoleVariable<int32> Combed(TEXT("jade.HairStill"), 0, TEXT("1: the hair lies as it was combed and does not swing"));
	constexpr float Thick = .012f;                                     // a lock keeps this far away from the body
	float Soon(float Speed, float Dt) { return 1.f - FMath::Exp(-Speed * Dt); }
	/** The game counts x, up, ahead. */
	FVector Point(const TArray<TSharedPtr<FJsonValue>>& A, int32 I) { return FVector(A[I]->AsNumber(), A[I + 2]->AsNumber(), A[I + 1]->AsNumber()); }
}

UJadeHair::UJadeHair()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;                   // after everybody has taken their pose
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetBoundsScale(2.5f);
	SetVisibility(false);
}

bool UJadeHair::Put(USkeletalMeshComponent* On, const FString& Name)
{
	Style.Empty(); Joints.Reset(); Rounds.Reset(); Own.Reset(); Back.Reset(); Body = On; bFresh = true;
	USkeletalMesh* Shape = Name.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Jade/Hair/%s.%s"), *Name, *Name));
	const USkeletalMesh* Under = On ? On->GetSkeletalMeshAsset() : nullptr;
	FString Text;
	TSharedPtr<FJsonObject> J;
	const bool bRead = Shape && Under && FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Jade/Skirts/Hair_") + Name + TEXT(".json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) && J;
	if (!bRead)
	{
		if (!Name.IsEmpty()) UE_LOG(LogTemp, Warning, TEXT("Jade: the hair %s is not here"), *Name);
		SetSkinnedAssetAndUpdate(nullptr);
		return false;
	}
	Size = J->GetNumberField(TEXT("size")); Drag = J->GetNumberField(TEXT("drag")); Fall = J->GetNumberField(TEXT("fall"));
	const FVector From = Point(J->GetArrayField(TEXT("from")), 0);
	const auto Scan = [&](const FVector& P) { return (P - From) / Size; };
	const FReferenceSkeleton& S = Under->GetRefSkeleton();
	const FReferenceSkeleton& M = Shape->GetRefSkeleton();
	const auto Bone = [&](const FString& Called)
	{
		const int32 B = S.FindBoneIndex(FName(*Called));
		if (B != INDEX_NONE && !Back.Contains(B)) { FTransform T = S.GetRefBonePose()[B]; for (int32 P = S.GetParentIndex(B); P != INDEX_NONE; P = S.GetParentIndex(P)) T *= S.GetRefBonePose()[P]; Back.Add(B, T.Inverse()); }
		return B;
	};
	const TSharedPtr<FJsonObject>& Three = J->GetObjectField(TEXT("bones"));
	const TCHAR* Keys[] = { TEXT("head"), TEXT("neck"), TEXT("chest") };
	const FName Here[] = { TEXT("Head"), TEXT("Neck"), TEXT("Chest") };
	for (int32 I = 0; I < 3; ++I)
	{
		Bones[I] = Bone(Three->GetStringField(Keys[I])); Mine[I] = M.FindBoneIndex(Here[I]); Spots[I] = Scan(Point(J->GetArrayField(Keys[I]), 0));
		if (Bones[I] == INDEX_NONE) { SetSkinnedAssetAndUpdate(nullptr); return false; }
	}
	const float Stiff = J->GetNumberField(TEXT("stiff"));
	const TArray<TSharedPtr<FJsonValue>>& Chains = J->GetArrayField(TEXT("chains"));
	for (int32 C = 0; C < Chains.Num(); ++C)
	{
		const TArray<TSharedPtr<FJsonValue>>& Line = Chains[C]->AsArray();
		const int32 N = Line.Num() / 3;
		for (int32 I = 0; I + 1 < N; ++I)
		{
			FJoint& Q = Joints.AddDefaulted_GetRef();
			const FVector A = Point(Line, 3 * I), B = Point(Line, 3 * I + 3);
			Q.Home = Scan(A); Q.Long = FMath::Max(.004, FVector::Dist(A, B)); Q.Axis = (B - A).GetSafeNormal(); Q.Stiff = Stiff * (1.f - .5f * I / N); Q.Up = I ? Joints.Num() - 2 : INDEX_NONE;
			Own.Add(M.FindBoneIndex(FName(*FString::Printf(TEXT("H%d_%d"), C, I))));
		}
	}
	for (const TSharedPtr<FJsonValue>& E : J->GetArrayField(TEXT("round")))
	{
		const TSharedPtr<FJsonObject>& O = E->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& P = O->GetArrayField(TEXT("at"));
		FRound& R = Rounds.AddDefaulted_GetRef();
		R.Bone = Bone(O->GetStringField(TEXT("bone"))); R.A = Scan(Point(P, 0)); R.B = Scan(Point(P, 3)); R.R = P[6]->AsNumber() + Thick;
		if (R.Bone == INDEX_NONE) Rounds.Pop();
	}
	Style = Name;
	SetSkinnedAssetAndUpdate(Shape);
	return true;
}

void UJadeHair::Paint(const FLinearColor& C, float Scalp, float Rough)
{
	const float Light = .3f * C.R + .59f * C.G + .11f * C.B;           // dark hair on fair skin looks dark long before it covers it
	const auto Deep = [](float V) { return FMath::Pow(FMath::Max(V, 0.f), 1.35f); };
	SetCustomPrimitiveDataVector4(0, FVector4(Deep(C.R), Deep(C.G), Deep(C.B), Scalp * (1.f - .35f * FMath::Min(1.f, 2.f * Light))));
	SetCustomPrimitiveDataFloat(12, Rough);
}

void UJadeHair::TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Function)
{
	if (!Style.IsEmpty() && IsVisible() && Body && Body->GetSkeletalMeshAsset() && !Body->GetComponentSpaceTransforms().IsEmpty()) Move(Dt); else bFresh = true;
	Super::TickComponent(Dt, Kind, Function);
}

void UJadeHair::Move(float Dt)
{
	const TArray<FTransform>& Pose = Body->GetComponentSpaceTransforms();
	const FTransform& World = Body->GetComponentTransform();
	const auto Carry = [&](int32 B) { return Pose.IsValidIndex(B) ? Back[B] * Pose[B] * World : World; };
	const auto On = [](const FTransform& T, const FVector& Scan) { return T.TransformPosition(Scan * 100.) / 100.; };
	const FTransform Now = Carry(Bones[0]);
	for (FRound& R : Rounds) { const FTransform T = Carry(R.Bone); R.NowA = On(T, R.A); R.NowB = On(T, R.B); }
	const FVector Here = World.GetLocation() / 100., Ahead = Now.GetRotation().RotateVector(FVector(0., 1., 0.));
	const float NowYaw = FMath::Atan2(Ahead.Y, Ahead.X);
	Clock += Dt;
	const bool bJump = bFresh || Combed.GetValueOnGameThread() || Dt > .3f || FVector::Dist(Was, Here) > FMath::Max(1.5f, 90.f * Dt);
	if (bJump)
	{
		Head = Now; Was = Here; Go = FVector::ZeroVector; bFresh = false; Yaw = NowYaw; Spin = SpinRate = 0.f; Lag = LagRate = CrownGo = FVector::ZeroVector; Crown = On(Now, Spots[0] + FVector(0., 0., .13));
		for (FJoint& Q : Joints)
		{
			Q.At = Q.Up == INDEX_NONE ? On(Now, Q.Home) : Joints[Q.Up].Tip;
			Q.Turn = Now.GetRotation(); Q.Tip = Q.At + Q.Turn.RotateVector(Q.Axis) * Q.Long; Q.Rate = FVector::ZeroVector;
		}
	}
	else if (Dt > .0005f)
	{
		// the way she goes carries the hair along; what it feels of that is the air, every start and every stop
		const FVector Moved = Here - Was, Before = Go;
		Go += (Moved / Dt - Go) * Soon(14.f, Dt);
		const FVector Air = (-Go * .055 - (Go - Before) / Dt * .012).GetClampedToMaxSize(.8);
		Was = Here;
		for (FJoint& Q : Joints) Q.Tip += Moved;
		Head.AddToTranslation(Moved * 100.);
		const int32 Parts = FMath::Clamp(FMath::CeilToInt32(Dt * 60.f), 1, 5);
		const float H = Dt / Parts, K = H * 60.f, Keep = FMath::Pow(1.f - Drag, K);
		for (int32 P = 0; P < Parts; ++P)
		{
			const float T = (P + 1.f) / Parts;
			const FQuat Turn = FQuat::Slerp(Head.GetRotation(), Now.GetRotation(), T);
			for (int32 I = 0; I < Joints.Num(); ++I)
			{
				FJoint& Q = Joints[I];
				const FJoint* Up = Q.Up == INDEX_NONE ? nullptr : &Joints[Q.Up];
				Q.At = Up ? Up->Tip : FMath::Lerp(On(Head, Q.Home), On(Now, Q.Home), static_cast<double>(T));
				const FQuat& Base = Up ? Up->Turn : Turn;
				const FVector Aim = Base.RotateVector(Q.Axis), Old = Q.Tip;
				const double Flap = Air.Size() * .5 * FMath::Sin(Clock * 11.f + I * 2.3f);
				const FVector Force = Aim * Q.Stiff + (FVector(0., 0., -1.) + Base.GetUpVector()) * Fall + Air + FVector(-Air.Y, Air.X, .3 * Air.Size()) * Flap;
				Q.Rate = Q.Rate * Keep + Force * (K / 60.f);
				FVector Next = Q.At + (Old + Q.Rate * K - Q.At).GetSafeNormal(1e-8, Aim) * Q.Long;
				for (const FRound& R : Rounds)
				{
					const FVector D = R.NowB - R.NowA;
					const double L = D.SizeSquared(), S = L > 1e-8 ? FMath::Clamp(FVector::DotProduct(Next - R.NowA, D) / L, 0., 1.) : 0.;
					const FVector E = Next - R.NowA - D * S;
					const double Far = E.SizeSquared();
					if (Far < R.R * R.R && Far > 1e-10) Next = Q.At + (Next + E * (R.R / FMath::Sqrt(Far) - 1.) - Q.At).GetSafeNormal(1e-8, Aim) * Q.Long;
				}
				Q.Rate = ((Next - Old) / K).GetClampedToMaxSize(.06);
				Q.Tip = Next;
				Q.Turn = (FQuat::FindBetweenNormals(Aim, (Next - Q.At).GetSafeNormal(1e-8, Aim)) * Base).GetNormalized();
			}
		}
		Head = Now;
	}
	Strands(bJump ? 0.f : Dt, On(Now, Spots[0] + FVector(0., 0., .13)), NowYaw);

	// all of it as bones, which all stand straight at rest
	if (BoneSpaceTransforms.Num() < 4) return;
	const FTransform& Room = GetComponentTransform();
	const FQuat Undo = Room.GetRotation().Inverse();
	BoneSpaceTransforms[0] = FTransform::Identity;
	const auto Give = [&](int32 B, const FQuat& Q, const FVector& At) { if (BoneSpaceTransforms.IsValidIndex(B)) BoneSpaceTransforms[B] = FTransform(Undo * Q, Room.InverseTransformPosition(At * 100.)); };
	for (int32 I = 0; I < 3; ++I) { const FTransform T = Carry(Bones[I]); Give(Mine[I], T.GetRotation(), On(T, Spots[I])); }
	for (int32 I = 0; I < Joints.Num(); ++I) Give(Own[I], Joints[I].Turn, Joints[I].At);
	MarkRefreshTransformDirty();
}

/** How single strands move against each other: they lag behind the head, swing back and flutter in the wind. */
void UJadeHair::Strands(float Dt, const FVector& Top, float NowYaw)
{
	if (Dt > .0005f)
	{
		const FVector Pace = (Top - Crown) / Dt, Jerk = ((Pace - CrownGo) / Dt).GetClampedToMaxSize(60.);
		CrownGo += (Pace - CrownGo) * Soon(25.f, Dt);
		const FVector Aim = (CrownGo * -.010 - Jerk * .0005).GetClampedToMaxSize(.034);
		const float Turned = FMath::FindDeltaAngleRadians(Yaw, NowYaw) / Dt, Trail = FMath::Clamp(-Turned * .045f, -.35f, .35f);
		const int32 N = FMath::Max(1, FMath::CeilToInt32(Dt / .012f));
		const float T = Dt / N, Soft = FMath::Exp(-8.f * T);
		for (int32 I = 0; I < N; ++I)
		{
			LagRate = (LagRate + (Aim - Lag) * (190. * T)) * Soft; Lag += LagRate * T;
			SpinRate = (SpinRate + (Trail - Spin) * 190.f * T) * Soft; Spin += SpinRate * T;
		}
		Lag = Lag.GetClampedToMaxSize(.045);
	}
	Crown = Top; Yaw = NowYaw;
	SetCustomPrimitiveDataVector4(4, FVector4(Lag.X * 100., Lag.Y * 100., Lag.Z * 100., FMath::Min(.5, CrownGo.Size() * .08)));
	SetCustomPrimitiveDataVector4(8, FVector4(Top.X * 100., Top.Y * 100., Top.Z * 100., FMath::Clamp(Spin, -.5f, .5f)));
}
