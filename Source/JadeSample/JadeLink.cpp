#include "JadeLink.h"
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeRtc.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "IWebSocket.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "WebSocketsModule.h"

namespace
{
	const TCHAR* Prefix = TEXT("jade-unreal-1-");
	constexpr float Version = 2.f;                    // both need the same one

	FString Letters(int32 N) { FString S; const FString All = TEXT("abcdefghijklmnopqrstuvwxyz0123456789"); for (int32 I = 0; I < N; ++I) S.AppendChar(All[FMath::RandHelper(All.Len())]); return S; }
	FString Fresh() { const FGuid G = FGuid::NewGuid(); return FString::Printf(TEXT("%04u"), G.A % 10000u); }
	/** Whatever comes from another computer may hold anything. */
	bool Sane(const FVector3f& V, float Most) { return !V.ContainsNaN() && V.GetAbsMax() < Most; }
}

void FJadeState::Pass(FArchive& Ar)
{
	Ar << Count << Person << Outfit << Flags << Shots << Car << Feet << Speed << Yaw << LookYaw << LookPitch;
	if (Car >= 0) Ar << CarFlags << Colour << Gas << Steer << CarAt << CarSpeed << CarTurn;
}

bool UJadeLink::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}
void UJadeLink::Deinitialize() { Them = nullptr; Leave(); Super::Deinitialize(); }
AJadeCharacter* UJadeLink::Own() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return nullptr;
	if (const AJadeCar* In = Cast<AJadeCar>(PC->GetPawn())) return In->Own();
	return Cast<AJadeCharacter>(PC->GetPawn());
}
float UJadeLink::Loud(const UWorld* World, const FVector& At, float Reach)
{
	const APlayerController* PC = World->GetFirstPlayerController();
	const float Far = PC && PC->PlayerCameraManager ? static_cast<float>(FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), At)) : 0.f;
	return FMath::Square(FMath::Clamp(1.f - Far / Reach, 0.f, 1.f));
}

// ---------------------------------------------------------------- the introduction
void UJadeLink::Host()
{
	Leave();
	bHost = true; Tries = 0; Said.Reset();
	if (!Open()) return;
	FString Wanted;
	Digits4 = FParse::Value(FCommandLine::Get(), TEXT("JadeCode="), Wanted) ? Wanted : Fresh();
	Now = EPhase::Asking;
	Said = TEXT("Getting a code");
	Enter(Prefix + Digits4);
}

void UJadeLink::Join(const FString& Digits)
{
	Leave();
	bHost = false; Said.Reset();
	if (!Open()) return;
	Digits4 = Digits; Dst = Prefix + Digits;
	Now = EPhase::Joining;
	Said = TEXT("Looking for the other player");
	Enter(Prefix + Digits + TEXT("-") + Letters(8));
}

void UJadeLink::Enter(const FString& Name)
{
	DropBroker();
	Id = Name; Since = 0.f; Beat = 5.f; bLive = false;
	FString Where = TEXT("wss://0.peerjs.com/peerjs");
	FParse::Value(FCommandLine::Get(), TEXT("JadeBroker="), Where);      // for tests on one computer
	const TSharedRef<IWebSocket> S = FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets")).CreateWebSocket(FString::Printf(TEXT("%s?key=peerjs&id=%s&token=%s&version=1.5.4"), *Where, *Name, *Letters(12)));
	Broker = S;
	const TWeakObjectPtr<UJadeLink> Self(this);
	const IWebSocket* Same = &S.Get();
	S->OnMessage().AddLambda([Self, Same](const FString& Text) { if (Self.IsValid() && Self->Broker.Get() == Same) Self->Signal(Text); });
	S->OnConnectionError().AddLambda([Self, Same](const FString& Why) { UE_LOG(LogTemp, Display, TEXT("Link: %s"), *Why); if (Self.IsValid() && Self->Broker.Get() == Same && Self->Now != EPhase::Together) Self->End(TEXT("Could not reach the service that matches codes. Check the internet connection.")); });
	S->OnClosed().AddLambda([Self, Same](int32 Code, const FString& Why, bool) { UE_LOG(LogTemp, Display, TEXT("Link: the matching service closed, %d %s"), Code, *Why); if (Self.IsValid() && Self->Broker.Get() == Same && Self->Now != EPhase::Together) Self->End(TEXT("The service that matches codes hung up. Please try again.")); });
	S->Connect();
}

void UJadeLink::DropBroker()
{
	if (!Broker) return;
	const TSharedPtr<IWebSocket> Old = Broker;
	Broker.Reset();
	Old->OnMessage().Clear(); Old->OnConnectionError().Clear(); Old->OnClosed().Clear();
	if (Old->IsConnected()) Old->Close();
}

void UJadeLink::Signal(const FString& Text)
{
	TSharedPtr<FJsonObject> M;
	if (Text.Len() > 40000 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), M) || !M) return;
	const FString Type = M->GetStringField(TEXT("type"));
	if (Type == TEXT("OPEN"))
	{
		bLive = true;
		if (bHost) { Now = EPhase::Waiting; Said = TEXT("Waiting for the other player"); }
		else { Talk = TEXT("dc_") + Letters(10); Rtc->Offer(); }
		return;
	}
	if (Type == TEXT("ID-TAKEN"))
	{
		if (bHost && ++Tries < 15) { Digits4 = Fresh(); Enter(Prefix + Digits4); } else End(TEXT("Could not get a free code. Please try again."));
		return;
	}
	if (Type == TEXT("EXPIRE")) { if (!bHost && !bAnswered) End(TEXT("No game is waiting with that code.")); return; }
	if (Type == TEXT("ERROR")) { End(TEXT("The service that matches codes refused. Please try again.")); return; }
	UE_LOG(LogTemp, Display, TEXT("Link: heard %s"), *Type);
	const TSharedPtr<FJsonObject>* P = nullptr;
	const TSharedPtr<FJsonObject>* Part = nullptr;
	FString From, Number, Text1;
	if (!M->TryGetStringField(TEXT("src"), From) || !M->TryGetObjectField(TEXT("payload"), P) || !(*P)->TryGetStringField(TEXT("connectionId"), Number)) return;
	if (Type == TEXT("OFFER") && bHost && Now == EPhase::Waiting)          // one guest at a time
	{
		if (!From.StartsWith(Id + TEXT("-")) || Number.Len() > 40 || !(*P)->TryGetObjectField(TEXT("sdp"), Part) || !(*Part)->TryGetStringField(TEXT("sdp"), Text1)) return;
		Dst = From; Talk = Number;
		Now = EPhase::Meeting; Since = 0.f; Said = TEXT("Connecting");
		Rtc->Remote(true, Text1);
		return;
	}
	if (From != Dst || Number != Talk || !Rtc) return;
	if (Type == TEXT("ANSWER") && !bHost && !bAnswered && (*P)->TryGetObjectField(TEXT("sdp"), Part) && (*Part)->TryGetStringField(TEXT("sdp"), Text1))
	{
		bAnswered = true;
		Now = EPhase::Meeting; Since = 0.f; Said = TEXT("Connecting");
		Rtc->Remote(false, Text1);
	}
	else if (Type == TEXT("CANDIDATE") && (*P)->TryGetObjectField(TEXT("candidate"), Part) && (*Part)->TryGetStringField(TEXT("candidate"), Text1))
	{
		FString Line;
		int32 Index = 0;
		(*Part)->TryGetStringField(TEXT("sdpMid"), Line);
		(*Part)->TryGetNumberField(TEXT("sdpMLineIndex"), Index);
		if (!Text1.IsEmpty()) Rtc->Candidate(Line, Index, Text1);
	}
}

/** To the other computer, by way of the server. */
void UJadeLink::Write(const TCHAR* Type, const TSharedRef<FJsonObject>& What)
{
	if (!Broker || !bLive || Dst.IsEmpty()) return;
	What->SetStringField(TEXT("type"), TEXT("data"));
	What->SetStringField(TEXT("connectionId"), Talk);
	const TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("type"), Type);
	M->SetObjectField(TEXT("payload"), What);
	M->SetStringField(TEXT("dst"), Dst);
	FString Text;
	FJsonSerializer::Serialize(M, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
	Broker->Send(Text);
	UE_LOG(LogTemp, Display, TEXT("Link: wrote %s"), Type);
	if (FParse::Param(FCommandLine::Get(), TEXT("JadeLinkLog"))) UE_LOG(LogTemp, Display, TEXT("Link: %s"), *Text);
}

// ---------------------------------------------------------------- the direct line
bool UJadeLink::Open()
{
	Rtc = MakeShared<FJadeRtc>();
	Sent = Heard = 0; Quiet = 0.f; bAnswered = false;
	if (Rtc->Works()) return true;
	End(TEXT("This computer has no network connection."));
	return false;
}

void UJadeLink::Broken()
{
	if (!bHost || Now == EPhase::Together || !Broker) { End(Now == EPhase::Together ? TEXT("The connection to the other player was lost.") : TEXT("Found the game, but the two networks would not connect directly. Try another network.")); return; }
	Dst.Reset(); Talk.Reset();
	if (!Open()) return;
	Now = EPhase::Waiting; Said = TEXT("Waiting for the other player");
}

/** What has come over the line since the last picture. */
void UJadeLink::Hear()
{
	FJadeNews N;
	for (int32 I = 0; I < 400 && Rtc && Rtc->News(N); ++I)
	{
		if (N.Kind == FJadeNews::Described)
		{
			const TSharedRef<FJsonObject> P = MakeShared<FJsonObject>(), S = MakeShared<FJsonObject>();
			S->SetStringField(TEXT("type"), N.A);
			S->SetStringField(TEXT("sdp"), N.B);
			P->SetObjectField(TEXT("sdp"), S);
			if (!bHost)          // the server only passes on offers that are complete in its own sense
			{
				P->SetStringField(TEXT("label"), Talk);
				P->SetBoolField(TEXT("reliable"), false);
				P->SetStringField(TEXT("serialization"), TEXT("binary"));
			}
			Write(bHost ? TEXT("ANSWER") : TEXT("OFFER"), P);
		}
		else if (N.Kind == FJadeNews::Candidate)
		{
			const TSharedRef<FJsonObject> P = MakeShared<FJsonObject>(), C = MakeShared<FJsonObject>();
			C->SetStringField(TEXT("candidate"), N.B);
			C->SetStringField(TEXT("sdpMid"), N.A);
			C->SetNumberField(TEXT("sdpMLineIndex"), N.Index);
			P->SetObjectField(TEXT("candidate"), C);
			Write(TEXT("CANDIDATE"), P);
		}
		else if (N.Kind == FJadeNews::Open) Post(TEXT("hello"), { Version });
		else if (N.Kind == FJadeNews::Closed && Together()) { End(TEXT("The other player left.")); return; }
		else if (N.Kind == FJadeNews::Closed || N.Kind == FJadeNews::Failed) { Broken(); return; }
		else if (N.Kind == FJadeNews::Quick)
		{
			FMemoryReader Ar(N.Data);
			FJadeState S;
			S.Pass(Ar);
			Quiet = 0.f;
			if (Ar.IsError() || S.Count <= Heard || !Sane(S.Feet, 1e7f) || !Sane(S.Speed, 1e5f) || !Sane(S.CarAt, 1e7f) || !Sane(S.CarSpeed, 1e5f) || S.CarTurn.ContainsNaN() || !FMath::IsFinite(S.Yaw) || !FMath::IsFinite(S.LookYaw) || !FMath::IsFinite(S.LookPitch)) continue;
			Heard = S.Count;
			if (Them) Them->Mirror(S);
		}
		else if (N.Kind == FJadeNews::Sure)
		{
			FMemoryReader Ar(N.Data);
			FString What;
			TArray<float> Numbers;
			uint8 Long = 0, Many = 0;
			bool bGood = true;
			Ar << Long;
			for (int32 K = 0; K < Long && !Ar.IsError(); ++K) { uint8 C = 0; Ar << C; What.AppendChar(static_cast<TCHAR>(C)); }
			Ar << Many;
			for (int32 K = 0; K < Many && !Ar.IsError(); ++K) { float F = 0.f; Ar << F; bGood &= FMath::IsFinite(F); Numbers.Add(F); }
			Quiet = 0.f;
			if (bGood && !Ar.IsError()) Obey(What, Numbers);
		}
	}
}

void UJadeLink::Tell(const FString& What, const TArray<float>& Numbers) { if (Together()) Post(What, Numbers); }

void UJadeLink::Post(const FString& What, const TArray<float>& Numbers)
{
	if (!Rtc) return;
	TArray<uint8> Data;
	FMemoryWriter W(Data);
	uint8 Long = static_cast<uint8>(FMath::Min(What.Len(), 200)), Many = static_cast<uint8>(FMath::Min(Numbers.Num(), 200));
	W << Long;
	for (int32 I = 0; I < Long; ++I) { uint8 C = static_cast<uint8>(What[I]); W << C; }
	W << Many;
	for (int32 I = 0; I < Many; ++I) { float F = Numbers[I]; W << F; }
	Rtc->Send(true, Data);
}

// ---------------------------------------------------------------- together
void UJadeLink::Met()
{
	if (Now == EPhase::Together) return;
	Now = EPhase::Together; Quiet = 0.f; NextPing = 0.f;
	Said = TEXT("The other player is here");
	UE_LOG(LogTemp, Display, TEXT("Link: together after %.1f s"), Since);
	DropBroker();
	AJadeCharacter* Me = Own();
	if (Me && !bHost) Me->AddActorWorldOffset(FVector(-90.f, 170.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);   // both start in the same place
	Them = GetWorld()->SpawnActorDeferred<AJadeCharacter>(AJadeCharacter::StaticClass(), FTransform(Me ? Me->GetActorLocation() + FVector(120.f, 0.f, 0.f) : FVector(-1950.f, 500.f, 110.f)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Them) { Them->bGuest = true; Them->FinishSpawning(Them->GetActorTransform()); }
	if (bHost)                                           // the cars stand where they stand for the host
		for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) Tell(TEXT("car"), It->Tale());
}

void UJadeLink::Obey(const FString& What, const TArray<float>& N)
{
	if (What == TEXT("hello")) { if (N.Num() == 1 && N[0] == Version) Met(); else End(TEXT("The other player has a different version of the game.")); return; }
	if (!Together()) return;
	if (What == TEXT("ping")) Post(TEXT("pong"), N);
	else if (What == TEXT("pong") && N.Num() == 1) { const float D = Clock - N[0]; if (D >= 0.f && D < 5.f) Delay = Delay > 0.f ? FMath::Lerp(Delay, D, .25f) : D; }
	else if (What == TEXT("bye")) End(TEXT("The other player left."));
	else if (What == TEXT("car") && N.Num() >= 14) { if (AJadeCar* Car = AJadeCar::Find(GetWorld(), FMath::RoundToInt(N[0]))) Car->Hear(N); }
	else if (What == TEXT("hit") && N.Num() >= 1) { if (AJadeCharacter* Me = Own()) Me->Hurt(FMath::Clamp(N[0], 0.f, 100.f)); }
	else if (What == TEXT("down")) ++Points;
}

void UJadeLink::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Now == EPhase::Alone) return;
	Dt = static_cast<float>(FMath::Min(FApp::GetDeltaTime(), .25));        // also while the game stands still behind the menu
	Since += Dt; Clock += Dt;
	Hear();
	if (Now == EPhase::Alone || !Rtc) return;
	if (Broker && bLive && (Beat -= Dt) <= 0.f) { Broker->Send(TEXT("{\"type\":\"HEARTBEAT\"}")); Beat = 5.f; }
	if (Now == EPhase::Asking && Since > 12.f) { End(TEXT("Could not reach the service that matches codes. Check the internet connection.")); return; }
	if (Now == EPhase::Joining && Since > 14.f) { End(TEXT("No game is waiting with that code.")); return; }
	if (Now == EPhase::Meeting && Since > 20.f) { Broken(); return; }
	if (Now != EPhase::Together) return;
	Quiet += Dt;
	if (Quiet > 9.f) { End(TEXT("The connection to the other player was lost.")); return; }
	if ((NextState -= Dt) <= 0.f)
	{
		NextState = FMath::Max(0.f, NextState + 1.f / 30.f);
		if (const AJadeCharacter* Me = Own())
		{
			FJadeState S = Me->Shown();
			S.Count = ++Sent;
			TArray<uint8> Data;
			FMemoryWriter W(Data);
			S.Pass(W);
			Rtc->Send(false, Data);
		}
	}
	if (bHost && (NextCars -= Dt) <= 0.f) { NextCars = 1.f; for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (It->Moved()) Tell(TEXT("car"), It->Tale()); }   // cars that were pushed
	if ((NextPing -= Dt) <= 0.f) { NextPing = 1.f; Post(TEXT("ping"), { Clock }); }
}

void UJadeLink::End(const TCHAR* Why)
{
	UE_LOG(LogTemp, Display, TEXT("Link: ended, %s"), Why);
	const FString Keep(Why);
	Leave();
	Said = Keep;
}

void UJadeLink::Leave()
{
	if (Now == EPhase::Together) Post(TEXT("bye"), {});
	DropBroker();
	Rtc.Reset();
	if (Them) { Them->Vanish(); Them = nullptr; }
	Now = EPhase::Alone; Said.Reset(); Dst.Reset(); Talk.Reset(); Delay = 0.f; bLive = false; Points = 0;
}
