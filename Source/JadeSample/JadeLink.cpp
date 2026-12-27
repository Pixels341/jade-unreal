#include "JadeLink.h"
#include "JadeCar.h"
#include "JadeCars.h"
#include "JadeCharacter.h"
#include "JadeLast.h"
#include "JadeMine.h"
#include "JadeRace.h"
#include "JadeArcade.h"
#include "JadeBattle.h"
#include "JadeTennis.h"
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
	constexpr float Version = 14.f;                   // all need the same one

	FString Letters(int32 N) { FString S; const FString All = TEXT("abcdefghijklmnopqrstuvwxyz0123456789"); for (int32 I = 0; I < N; ++I) S.AppendChar(All[FMath::RandHelper(All.Len())]); return S; }
	FString Fresh() { const FGuid G = FGuid::NewGuid(); return FString::Printf(TEXT("%04u"), G.A % 10000u); }
	/** Whatever comes from another computer may hold anything. */
	bool Sane(const FVector3f& V, float Most) { return !V.ContainsNaN() && V.GetAbsMax() < Most; }
}

void FJadeState::Pass(FArchive& Ar)
{
	Ar << Count << Person << Outfit << Hair << Shade << Flags << Shots << Gun << Act << Acts << Car << Feet << Speed << Yaw << LookYaw << LookPitch << Sky << Racket << Low;
	if (Low) Ar << Roll;
	Ar << Skate << Rest;
	if (Skate) { Ar << CarTurn; for (int8& Part : Body) Ar << Part; }
	if (Gun == 5) { Ar << Spray; if (Spray) Ar << Hit; }
	if (Racket) Ar << Strokes << Moves << Has << Until << Toss << High << Hit;
	if (Sky || Racket) Ar << Bend[0] << Bend[1] << Bend[2];
	if (Car >= 0) Ar << CarFlags << Colour << Gas << Steer << CarAt << CarSpeed << CarTurn;
}

bool UJadeLink::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}
void UJadeLink::Deinitialize() { for (TObjectPtr<AJadeCharacter>& T : Them) T = nullptr; Leave(); Super::Deinitialize(); }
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
AJadeCharacter* UJadeLink::Other(int32 Which) const
{
	if (Which >= 0) return Which < Seats ? Them[Which].Get() : nullptr;
	for (const TObjectPtr<AJadeCharacter>& T : Them) if (T) return T;
	return nullptr;
}
int32 UJadeLink::Others() const { int32 N = 0; for (const TObjectPtr<AJadeCharacter>& T : Them) N += T != nullptr; return N; }
int32 UJadeLink::SeatOf(const AJadeCharacter* Who) const { for (int32 I = 0; I < Seats; ++I) if (Who && Them[I] == Who) return I; return Mine; }
int32 UJadeLink::Ping() const { float D = 0.f; for (const TSharedPtr<FPeer>& P : Peers) D = FMath::Max(D, P->Delay); return FMath::RoundToInt(D * 1000.f); }

// ---------------------------------------------------------------- the introduction
void UJadeLink::Host()
{
	Leave();
	bHost = true; Tries = 0;
	FString Wanted;
	Digits4 = FParse::Value(FCommandLine::Get(), TEXT("JadeCode="), Wanted) ? Wanted : Fresh();
	Now = EPhase::Asking;
	Said = TEXT("Getting a code");
	Enter(Prefix + Digits4);
}

void UJadeLink::Join(const FString& Digits)
{
	Leave();
	const TSharedPtr<FPeer> P = Line();
	if (!P) { End(TEXT("This computer has no network connection.")); return; }
	Digits4 = Digits; P->Dst = Prefix + Digits;
	Now = EPhase::Joining;
	Said = TEXT("Looking for the other player");
	Enter(Prefix + Digits + TEXT("-") + Letters(8));
}

/** A new direct line. */
TSharedPtr<UJadeLink::FPeer> UJadeLink::Line()
{
	const TSharedPtr<FPeer> P = MakeShared<FPeer>();
	P->Rtc = MakeShared<FJadeRtc>();
	if (!P->Rtc->Works()) return nullptr;
	Peers.Add(P);
	return P;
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
	// once somebody is there, the game goes on without the server; only nobody else can come in
	const auto Over = [Self, Same](const TCHAR* Why) { if (!Self.IsValid() || Self->Broker.Get() != Same) return; if (Self->Together()) Self->DropBroker(); else Self->End(Why); };
	S->OnMessage().AddLambda([Self, Same](const FString& Text) { if (Self.IsValid() && Self->Broker.Get() == Same) Self->Signal(Text); });
	S->OnConnectionError().AddLambda([Over](const FString& Why) { UE_LOG(LogTemp, Display, TEXT("Link: %s"), *Why); Over(TEXT("Could not reach the service that matches codes. Check the internet connection.")); });
	S->OnClosed().AddLambda([Over](int32 Code, const FString& Why, bool) { UE_LOG(LogTemp, Display, TEXT("Link: the matching service closed, %d %s"), Code, *Why); Over(TEXT("The service that matches codes hung up. Please try again.")); });
	S->Connect();
}

void UJadeLink::DropBroker()
{
	if (!Broker) return;
	const TSharedPtr<IWebSocket> Old = Broker;
	Broker.Reset(); bLive = false;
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
		if (bHost) { if (!Together()) Now = EPhase::Waiting; Said = TEXT("Waiting for the other players"); }
		else if (Peers.Num()) { Peers[0]->Talk = TEXT("dc_") + Letters(10); Peers[0]->Rtc->Offer(); }
		return;
	}
	if (Type == TEXT("ID-TAKEN"))
	{
		if (bHost && ++Tries < 15) { Digits4 = Fresh(); Enter(Prefix + Digits4); } else End(TEXT("Could not get a free code. Please try again."));
		return;
	}
	if (Type == TEXT("EXPIRE")) { if (!bHost && Peers.Num() && !Peers[0]->bAnswered) End(TEXT("No game is waiting with that code.")); return; }
	if (Type == TEXT("ERROR")) { if (Together()) DropBroker(); else End(TEXT("The service that matches codes refused. Please try again.")); return; }
	UE_LOG(LogTemp, Display, TEXT("Link: heard %s"), *Type);
	const TSharedPtr<FJsonObject>* P = nullptr;
	const TSharedPtr<FJsonObject>* Part = nullptr;
	FString From, Number, Text1;
	if (!M->TryGetStringField(TEXT("src"), From) || !M->TryGetObjectField(TEXT("payload"), P) || !(*P)->TryGetStringField(TEXT("connectionId"), Number)) return;
	if (Type == TEXT("OFFER") && bHost)
	{
		if (!From.StartsWith(Id + TEXT("-")) || From.Len() > 80 || Number.Len() > 40 || !(*P)->TryGetObjectField(TEXT("sdp"), Part) || !(*Part)->TryGetStringField(TEXT("sdp"), Text1)) return;
		if (Peers.Num() >= Seats - 1 || Peers.ContainsByPredicate([&From](const TSharedPtr<FPeer>& Q) { return Q->Dst == From; })) return;
		const TSharedPtr<FPeer> New = Line();
		if (!New) return;
		New->Dst = From; New->Talk = Number; New->Seat = 1;
		while (Peers.ContainsByPredicate([&New](const TSharedPtr<FPeer>& Q) { return Q != New && Q->Seat == New->Seat; })) ++New->Seat;
		New->Rtc->Remote(true, Text1);
		return;
	}
	const TSharedPtr<FPeer>* Found = Peers.FindByPredicate([&](const TSharedPtr<FPeer>& Q) { return Q->Dst == From && Q->Talk == Number; });
	if (!Found) return;
	FPeer& One = **Found;
	if (Type == TEXT("ANSWER") && !bHost && !One.bAnswered && (*P)->TryGetObjectField(TEXT("sdp"), Part) && (*Part)->TryGetStringField(TEXT("sdp"), Text1))
	{
		One.bAnswered = true; One.Since = 0.f;
		Now = EPhase::Meeting; Since = 0.f; Said = TEXT("Connecting");
		One.Rtc->Remote(false, Text1);
	}
	else if (Type == TEXT("CANDIDATE") && (*P)->TryGetObjectField(TEXT("candidate"), Part) && (*Part)->TryGetStringField(TEXT("candidate"), Text1))
	{
		FString Way;
		int32 Index = 0;
		(*Part)->TryGetStringField(TEXT("sdpMid"), Way);
		(*Part)->TryGetNumberField(TEXT("sdpMLineIndex"), Index);
		if (!Text1.IsEmpty()) One.Rtc->Candidate(Way, Index, Text1);
	}
}

/** To another computer, by way of the server. */
void UJadeLink::Write(const FPeer& P, const TCHAR* Type, const TSharedRef<FJsonObject>& What)
{
	if (!Broker || !bLive || P.Dst.IsEmpty()) return;
	What->SetStringField(TEXT("type"), TEXT("data"));
	What->SetStringField(TEXT("connectionId"), P.Talk);
	const TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("type"), Type);
	M->SetObjectField(TEXT("payload"), What);
	M->SetStringField(TEXT("dst"), P.Dst);
	FString Text;
	FJsonSerializer::Serialize(M, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
	Broker->Send(Text);
	UE_LOG(LogTemp, Display, TEXT("Link: wrote %s"), Type);
}

// ---------------------------------------------------------------- the direct lines
/** What has come over a line since the last picture. */
void UJadeLink::Hear(const TSharedPtr<FPeer>& P)
{
	FJadeNews N;
	for (int32 I = 0; I < 400 && Peers.Contains(P) && P->Rtc->News(N); ++I)
	{
		if (N.Kind == FJadeNews::Described)
		{
			const TSharedRef<FJsonObject> D = MakeShared<FJsonObject>(), S = MakeShared<FJsonObject>();
			S->SetStringField(TEXT("type"), N.A);
			S->SetStringField(TEXT("sdp"), N.B);
			D->SetObjectField(TEXT("sdp"), S);
			if (!bHost)          // the server only passes on offers that are complete in its own sense
			{
				D->SetStringField(TEXT("label"), P->Talk);
				D->SetBoolField(TEXT("reliable"), false);
				D->SetStringField(TEXT("serialization"), TEXT("binary"));
			}
			Write(*P, bHost ? TEXT("ANSWER") : TEXT("OFFER"), D);
		}
		else if (N.Kind == FJadeNews::Candidate)
		{
			const TSharedRef<FJsonObject> D = MakeShared<FJsonObject>(), C = MakeShared<FJsonObject>();
			C->SetStringField(TEXT("candidate"), N.B);
			C->SetStringField(TEXT("sdpMid"), N.A);
			C->SetNumberField(TEXT("sdpMLineIndex"), N.Index);
			D->SetObjectField(TEXT("candidate"), C);
			Write(*P, TEXT("CANDIDATE"), D);
		}
		else if (N.Kind == FJadeNews::Open) { if (!bHost) Post(*P, 0, 0, TEXT("hello"), { Version }); }
		else if (N.Kind == FJadeNews::Closed) Lose(P, TEXT("The other player left."));
		else if (N.Kind == FJadeNews::Failed) Lose(P, P->bMet ? TEXT("The connection to the other player was lost.") : TEXT("Found the game, but the two networks would not connect directly. Try another network."));
		else if (N.Kind == FJadeNews::Quick) Quick(*P, N.Data);
		else if (N.Kind == FJadeNews::Sure) Sure(P, N.Data);
	}
}

void UJadeLink::Quick(FPeer& P, const TArray<uint8>& Data)
{
	FMemoryReader Ar(Data);
	uint8 Sort = 0, From = 0;                                    // 0: a player, 1: the dead of Last Stop, 2: the computer drivers of a race
	Ar << Sort << From;
	P.Quiet = 0.f;
	if (Sort == 1)
	{
		uint32 Count = 0;
		Ar << Count;
		if (AJadeLast* Game = AJadeLast::Of(GetWorld()); Game && !bHost && !Ar.IsError() && Count > HordeHeard) { HordeHeard = Count; Game->HearHorde(Ar); }
		return;
	}
	if (Sort == 2)
	{
		uint32 Count = 0;
		Ar << Count;
		if (AJadeRace* Race = AJadeRace::Of(GetWorld()); Race && !bHost && !Ar.IsError() && Count > RaceHeard) { RaceHeard = Count; Race->HearCars(Ar); }
		return;
	}
	if (Sort == 3)
	{
		uint32 Count = 0;
		Ar << Count;
		if (AJadeBattle* Battle = AJadeBattle::Of(GetWorld()); Battle && !bHost && !Ar.IsError() && Count > FightHeard) { FightHeard = Count; Battle->HearBots(Ar); }
		return;
	}
	if (Sort || !P.bMet) return;
	FJadeState S;
	S.Pass(Ar);
	if (bHost) From = static_cast<uint8>(P.Seat);
	if (From >= Seats || From == Mine || Ar.IsError() || S.Count <= Heard[From] || !Sane(S.Feet, 1e7f) || !Sane(S.Speed, 1e5f) || !Sane(S.CarAt, 1e7f) || !Sane(S.CarSpeed, 1e5f) || !Sane(S.Hit, 1e7f) || !FMath::IsFinite(S.Until) || !FMath::IsFinite(S.Toss) || !FMath::IsFinite(S.High) || S.CarTurn.ContainsNaN() || !FMath::IsFinite(S.Yaw) || !FMath::IsFinite(S.LookYaw) || !FMath::IsFinite(S.LookPitch)) return;
	if (!Them[From] && !bHost && Clock > Away[From]) Come(From);
	if (!Them[From]) return;
	Heard[From] = S.Count;
	Them[From]->Mirror(S);
	if (!bHost) return;
	TArray<uint8> On = Data;                                     // to the others, with the seat it came from
	On[1] = From;
	for (const TSharedPtr<FPeer>& Q : Peers) if (Q->bMet && Q->Seat != P.Seat) Q->Rtc->Send(false, On);
}

void UJadeLink::Sure(const TSharedPtr<FPeer>& P, const TArray<uint8>& Data)
{
	FMemoryReader Ar(Data);
	FString What;
	TArray<float> Numbers;
	uint8 From = 0, To = 0, Long = 0, Many = 0;
	bool bGood = true;
	Ar << From << To << Long;
	for (int32 K = 0; K < Long && !Ar.IsError(); ++K) { uint8 C = 0; Ar << C; What.AppendChar(static_cast<TCHAR>(C)); }
	Ar << Many;
	for (int32 K = 0; K < Many && !Ar.IsError(); ++K) { float F = 0.f; Ar << F; bGood &= FMath::IsFinite(F); Numbers.Add(F); }
	P->Quiet = 0.f;
	if (!bGood || Ar.IsError()) return;
	if (bHost) From = static_cast<uint8>(P->Seat);
	if (From >= Seats) return;
	// first what the lines need themselves
	if (What == TEXT("hello"))
	{
		if (!bHost || P->bMet) return;
		if (Numbers.Num() != 1 || Numbers[0] != Version) { Post(*P, 0, P->Seat, TEXT("other"), {}); return; }
		P->bMet = true;
		Post(*P, 0, P->Seat, TEXT("seat"), { static_cast<float>(P->Seat) });
		Come(P->Seat);
		return;
	}
	if (What == TEXT("other")) { if (!bHost) End(TEXT("The other player has a different version of the game.")); return; }
	if (What == TEXT("seat")) { if (!bHost && !P->bMet && Numbers.Num() == 1) { P->bMet = true; Mine = FMath::Clamp(FMath::RoundToInt(Numbers[0]), 1, Seats - 1); DropBroker(); Come(0); } return; }
	if (!P->bMet) return;
	if (What == TEXT("ping")) { Post(*P, Mine, From, TEXT("pong"), Numbers); return; }
	if (What == TEXT("pong")) { if (const float D = Numbers.Num() == 1 ? Clock - Numbers[0] : -1.f; D >= 0.f && D < 5.f) P->Delay = P->Delay > 0.f ? FMath::Lerp(P->Delay, D, .25f) : D; return; }
	if (What == TEXT("bye")) { Lose(P, TEXT("The other player left.")); return; }
	if (What == TEXT("gone")) { if (!bHost && Numbers.Num() == 1) Gone(FMath::RoundToInt(Numbers[0])); return; }
	if (bHost && To) for (const TSharedPtr<FPeer>& Q : Peers) if (Q != P && Q->bMet && (To == All || To == Q->Seat)) Post(*Q, From, To, What, Numbers);
	if (To == All || To == Mine) Obey(From, What, Numbers);
}

void UJadeLink::Post(const FPeer& P, int32 From, int32 To, const FString& What, const TArray<float>& Numbers)
{
	TArray<uint8> Data;
	FMemoryWriter W(Data);
	uint8 A = static_cast<uint8>(From), B = static_cast<uint8>(To), Long = static_cast<uint8>(FMath::Min(What.Len(), 200)), Many = static_cast<uint8>(FMath::Min(Numbers.Num(), 200));
	W << A << B << Long;
	for (int32 I = 0; I < Long; ++I) { uint8 C = static_cast<uint8>(What[I]); W << C; }
	W << Many;
	for (int32 I = 0; I < Many; ++I) { float F = Numbers[I]; W << F; }
	P.Rtc->Send(true, Data);
}

/** A guest tells the host, who passes it on. */
void UJadeLink::Tell(const FString& What, const TArray<float>& Numbers, int32 To)
{
	if (!Together() || To == Mine) return;
	for (const TSharedPtr<FPeer>& P : Peers) if (P->bMet && (!bHost || To == All || To == P->Seat)) Post(*P, Mine, To, What, Numbers);
}

// ---------------------------------------------------------------- together
void UJadeLink::Come(int32 Which)
{
	if (Which < 0 || Which >= Seats || Which == Mine || Them[Which]) return;
	AJadeCharacter* Me = Own();
	if (Now != EPhase::Together)
	{
		Now = EPhase::Together; NextPing = 0.f;
		UE_LOG(LogTemp, Display, TEXT("Link: together after %.1f s"), Since);
		if (Me && !bHost) Me->AddActorWorldOffset(FVector(-90.f, 170.f * Mine, 0.f), false, nullptr, ETeleportType::TeleportPhysics);   // all start in the same place
	}
	Said = TEXT("The other player is here");
	Heard[Which] = 0;
	AJadeCharacter* New = GetWorld()->SpawnActorDeferred<AJadeCharacter>(AJadeCharacter::StaticClass(), FTransform(Me ? Me->GetActorLocation() + FVector(120.f, 0.f, 0.f) : FVector(-1950.f, 500.f, 110.f)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Them[Which] = New;
	if (New) { New->bGuest = true; New->FinishSpawning(New->GetActorTransform()); }
	UE_LOG(LogTemp, Display, TEXT("Link: seat %d is taken, own seat %d"), Which, Mine);
	if (!bHost) return;
	for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (!It->Extra) Tell(TEXT("car"), It->Tale(), Which);      // the cars stand where they stand for the host
	if (const AJadeLast* Game = AJadeLast::Of(GetWorld())) Tell(TEXT("last"), { static_cast<float>(Game->Level) }, Which);
	if (Peers.Num() >= Seats - 1) DropBroker();
}

void UJadeLink::Gone(int32 Which)
{
	if (Which < 0 || Which >= Seats || !Them[Which]) return;
	Them[Which]->Vanish();
	Them[Which] = nullptr;
	Heard[Which] = 0; Away[Which] = Clock + 2.f;
}

void UJadeLink::Lose(const TSharedPtr<FPeer>& P, const TCHAR* Why)
{
	if (!bHost) { End(Why); return; }
	const TSharedPtr<FPeer> Keep = P;
	Peers.Remove(Keep);
	if (!Keep->bMet) return;                                     // no direct way was found: the others do not notice
	Gone(Keep->Seat);
	Tell(TEXT("gone"), { static_cast<float>(Keep->Seat) });
	if (Others()) return;
	if (bLive && Broker) { Now = EPhase::Waiting; Said = TEXT("Waiting for the other players"); } else End(Why);
}

void UJadeLink::Obey(int32 From, const FString& What, const TArray<float>& N)
{
	// whoever made the game takes everybody along into another one
	if (!From && (What == TEXT("last") || What == TEXT("race") || What == TEXT("battle"))) if (AJadeTennis* Match = AJadeTennis::Of(GetWorld())) Match->Leave();
	if (What == TEXT("car") && N.Num() >= 14) { if (AJadeCar* Car = AJadeCar::Find(GetWorld(), FMath::RoundToInt(N[0]))) Car->Hear(N); }
	else if (What == TEXT("hit") && N.Num() >= 1) { if (AJadeCharacter* Me = Own()) Me->Hurt(FMath::Clamp(N[0], 0.f, 140.f), From, N.Num() >= 4 ? FVector(FMath::Clamp(N[1], -1.f, 1.f), FMath::Clamp(N[2], -1.f, 1.f), 0.f) * FMath::Clamp(N[3], 0.f, 6.f) * 100.f : FVector::ZeroVector); }
	else if (What == TEXT("mine")) AJadeMine::Hear(*GetWorld(), From, N);
	else if (What.StartsWith(TEXT("arc_"))) { if (AJadeArcade* Hall = AJadeArcade::Of(this)) Hall->Hear(From, What, N); }
	else if (What.StartsWith(TEXT("ten_"))) AJadeTennis::Hear(*GetWorld(), From, What, N);
	else if (What == TEXT("clean") && N.Num() == 1) { if (AJadeCar* Car = AJadeCar::Find(GetWorld(), FMath::RoundToInt(N[0]))) Car->Washed(); }
	else if (What == TEXT("down")) ++Points;
	else if (What == TEXT("last")) { if (!From && N.Num() == 1) AJadeLast::Open(*GetWorld(), FMath::RoundToInt(FMath::Clamp(N[0], 0.f, 2.f)), true); }
	else if (What == TEXT("race")) { if (!From && N.Num() >= 5) AJadeRace::Open(*GetWorld(), FJadeRules(), N); }
	else if (What == TEXT("battle")) { if (!From && N.Num() >= 28) { if (AJadeRace* Race = AJadeRace::Of(GetWorld())) Race->Leave(true); AJadeBattle::Open(*GetWorld(), FJadeFight(), N); } }
	else if (AJadeBattle* Battle = AJadeBattle::Of(GetWorld())) Battle->Hear(From, What, N);
	else if (AJadeLast* Game = AJadeLast::Of(GetWorld())) Game->Hear(From, What, N);
	else if (AJadeRace* Race = AJadeRace::Of(GetWorld())) Race->Hear(From, What, N);
}

void UJadeLink::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Now == EPhase::Alone) return;
	Dt = static_cast<float>(FMath::Min(FApp::GetDeltaTime(), .25));        // also while the game stands still behind the menu
	Since += Dt; Clock += Dt;
	for (const TSharedPtr<FPeer>& P : TArray<TSharedPtr<FPeer>>(Peers)) { Hear(P); if (Now == EPhase::Alone) return; }
	if (Broker && bLive && (Beat -= Dt) <= 0.f) { Broker->Send(TEXT("{\"type\":\"HEARTBEAT\"}")); Beat = 5.f; }
	if (Now == EPhase::Asking && Since > 12.f) { End(TEXT("Could not reach the service that matches codes. Check the internet connection.")); return; }
	if (Now == EPhase::Joining && Since > 14.f) { End(TEXT("No game is waiting with that code.")); return; }
	for (const TSharedPtr<FPeer>& P : TArray<TSharedPtr<FPeer>>(Peers))
	{
		P->Since += Dt; P->Quiet += Dt;
		if (!P->bMet && P->Since > (bHost ? 20.f : 36.f)) Lose(P, TEXT("Found the game, but the two networks would not connect directly. Try another network."));
		else if (P->bMet && P->Quiet > 9.f) Lose(P, TEXT("The connection to the other player was lost."));
		if (Now == EPhase::Alone) return;
	}
	if (Now != EPhase::Together) return;
	const auto Everybody = [this](const TArray<uint8>& Data) { for (const TSharedPtr<FPeer>& P : Peers) if (P->bMet) P->Rtc->Send(false, Data); };
	if ((NextState -= Dt) <= 0.f)
	{
		NextState = FMath::Max(0.f, NextState + 1.f / 30.f);
		if (const AJadeCharacter* Me = Own())
		{
			FJadeState S = Me->Shown();
			S.Count = ++Sent;
			TArray<uint8> Data;
			FMemoryWriter W(Data);
			uint8 Sort = 0, From = static_cast<uint8>(Mine);
			W << Sort << From;
			S.Pass(W);
			Everybody(Data);
		}
	}
	if (AJadeLast* Game = AJadeLast::Of(GetWorld()); Game && bHost && (NextHorde -= Dt) <= 0.f)
	{
		NextHorde = 1.f / 15.f;
		TArray<uint8> Data;
		FMemoryWriter W(Data);
		uint8 Sort = 1, From = 0;
		uint32 Count = ++HordeSent;
		W << Sort << From << Count;
		Game->TellHorde(W);
		Everybody(Data);
	}
	if (AJadeRace* Race = AJadeRace::Of(GetWorld()); Race && bHost && (NextRace -= Dt) <= 0.f)
	{
		NextRace = 1.f / 15.f;
		TArray<uint8> Data;
		FMemoryWriter W(Data);
		uint8 Sort = 2, From = 0;
		uint32 Count = ++RaceSent;
		W << Sort << From << Count;
		Race->TellCars(W);
		Everybody(Data);
	}
	if (AJadeBattle* Battle = AJadeBattle::Of(GetWorld()); Battle && bHost && (NextFight -= Dt) <= 0.f)
	{
		NextFight = 1.f / 15.f;
		TArray<uint8> Data;
		FMemoryWriter W(Data);
		uint8 Sort = 3, From = 0;
		uint32 Count = ++FightSent;
		W << Sort << From << Count;
		Battle->TellBots(W);
		Everybody(Data);
	}
	if (bHost && (NextCars -= Dt) <= 0.f) { NextCars = 1.f; for (TActorIterator<AJadeCar> It(GetWorld()); It; ++It) if (It->Moved()) Tell(TEXT("car"), It->Tale()); }   // cars that were pushed
	if ((NextPing -= Dt) <= 0.f) { NextPing = 1.f; for (const TSharedPtr<FPeer>& P : Peers) if (P->bMet) Post(*P, Mine, P->Seat, TEXT("ping"), { Clock }); }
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
	for (const TSharedPtr<FPeer>& P : Peers) if (P->bMet) Post(*P, Mine, All, TEXT("bye"), {});
	DropBroker();
	Peers.Reset();
	for (int32 I = 0; I < Seats; ++I) { Gone(I); Heard[I] = 0; Away[I] = 0.f; }
	Now = EPhase::Alone; Said.Reset(); bLive = bHost = false; Points = 0; Mine = 0; Sent = HordeSent = HordeHeard = RaceSent = RaceHeard = FightSent = FightHeard = 0;
}
