#include "JadeRtc.h"
#include "Containers/Queue.h"

THIRD_PARTY_INCLUDES_START
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#endif
#include "PreWebRTCApi.h"
#include "api/data_channel_interface.h"
#include "api/jsep.h"
#include "api/peer_connection_interface.h"
#include "api/set_local_description_observer_interface.h"
#include "api/set_remote_description_observer_interface.h"
#include "api/task_queue/default_task_queue_factory.h"
#include "rtc_base/ref_counted_object.h"
#include "rtc_base/ssl_adapter.h"
#include "rtc_base/thread.h"
#include "PostWebRTCApi.h"
#if PLATFORM_WINDOWS
#include "Windows/HideWindowsPlatformTypes.h"
#endif
THIRD_PARTY_INCLUDES_END

namespace
{
	std::string Plain(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
	FString Ours(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
}

struct FJadeRtc::FInner : public webrtc::PeerConnectionObserver
{
	/** Listens to one of the two channels. */
	struct FEar : public webrtc::DataChannelObserver
	{
		FInner* Of = nullptr;
		bool bSure = false;
		virtual void OnStateChange() override { Of->Changed(); }
		virtual void OnMessage(const webrtc::DataBuffer& B) override
		{
			if (B.size() > 6000) return;
			FJadeNews N;
			N.Kind = bSure ? FJadeNews::Sure : FJadeNews::Quick;
			N.Data.Append(B.data.data<uint8>(), static_cast<int32>(B.size()));
			Of->Tell(MoveTemp(N));
		}
	};
	struct FMade : public webrtc::CreateSessionDescriptionObserver
	{
		FInner* Of = nullptr;
		virtual void OnSuccess(webrtc::SessionDescriptionInterface* Desc) override { Of->Made(Desc); }
		virtual void OnFailure(webrtc::RTCError Error) override { Of->Trouble(Error.message()); }
	};
	struct FOwn : public webrtc::SetLocalDescriptionObserverInterface
	{
		FInner* Of = nullptr;
		virtual void OnSetLocalDescriptionComplete(webrtc::RTCError Error) override { if (!Error.ok()) Of->Trouble(Error.message()); }
	};
	struct FSet : public webrtc::SetRemoteDescriptionObserverInterface
	{
		FInner* Of = nullptr;
		bool bAnswer = false;
		virtual void OnSetRemoteDescriptionComplete(webrtc::RTCError Error) override { if (!Error.ok()) Of->Trouble(Error.message()); else Of->Known(bAnswer); }
	};

	TQueue<FJadeNews, EQueueMode::Mpsc> Box;
	std::unique_ptr<rtc::Thread> Net, Work, Sign;
	rtc::scoped_refptr<webrtc::PeerConnectionFactoryInterface> Factory;
	rtc::scoped_refptr<webrtc::PeerConnectionInterface> Line;
	rtc::scoped_refptr<webrtc::DataChannelInterface> Quick, Sure;
	FEar QuickEar, SureEar;
	std::vector<std::unique_ptr<webrtc::IceCandidateInterface>> Early;   // ways that came before the description
	bool bKnown = false, bOpen = false;

	void Tell(FJadeNews&& N) { Box.Enqueue(MoveTemp(N)); }
	void Trouble(const char* Why) { UE_LOG(LogTemp, Display, TEXT("Link: %s"), UTF8_TO_TCHAR(Why)); FJadeNews N; N.Kind = FJadeNews::Failed; Tell(MoveTemp(N)); }

	FInner()
	{
		rtc::InitializeSSL();
		Net = rtc::Thread::CreateWithSocketServer(); Work = rtc::Thread::Create(); Sign = rtc::Thread::Create();
		Net->SetName("JadeNet", nullptr); Work->SetName("JadeWork", nullptr); Sign->SetName("JadeSign", nullptr);
		if (!Net->Start() || !Work->Start() || !Sign->Start()) return;
		webrtc::PeerConnectionFactoryDependencies D;
		D.network_thread = Net.get(); D.worker_thread = Work.get(); D.signaling_thread = Sign.get();
		D.task_queue_factory = webrtc::CreateDefaultTaskQueueFactory();
		Factory = webrtc::CreateModularPeerConnectionFactory(std::move(D));
		if (!Factory) return;
		webrtc::PeerConnectionInterface::RTCConfiguration C;
		C.sdp_semantics = webrtc::SdpSemantics::kUnifiedPlan;
		webrtc::PeerConnectionInterface::IceServer S;
		S.urls = { "stun:stun.l.google.com:19302", "stun:stun.cloudflare.com:3478" };
		C.servers.push_back(S);
		auto Got = Factory->CreatePeerConnectionOrError(C, webrtc::PeerConnectionDependencies(this));
		if (!Got.ok()) return;
		Line = Got.MoveValue();
		webrtc::DataChannelInit Q;
		Q.negotiated = true; Q.id = 0; Q.ordered = false; Q.maxRetransmits = 0;
		auto A = Line->CreateDataChannelOrError("state", &Q);
		webrtc::DataChannelInit E;
		E.negotiated = true; E.id = 1;
		auto B = Line->CreateDataChannelOrError("event", &E);
		if (!A.ok() || !B.ok()) { Line->Close(); Line = nullptr; return; }
		Quick = A.MoveValue(); Sure = B.MoveValue();
		QuickEar.Of = SureEar.Of = this; SureEar.bSure = true;
		Quick->RegisterObserver(&QuickEar); Sure->RegisterObserver(&SureEar);
	}

	virtual ~FInner() override
	{
		if (Quick) Quick->UnregisterObserver();
		if (Sure) Sure->UnregisterObserver();
		if (Line) Line->Close();
		Quick = nullptr; Sure = nullptr; Line = nullptr; Factory = nullptr;
		Early.clear();
		if (Sign) Sign->Stop();
		if (Work) Work->Stop();
		if (Net) Net->Stop();
	}

	// these come from the line's own threads
	void Changed()
	{
		const bool bNow = Quick && Sure && Quick->state() == webrtc::DataChannelInterface::kOpen && Sure->state() == webrtc::DataChannelInterface::kOpen;
		if (bNow && !bOpen) { bOpen = true; FJadeNews N; N.Kind = FJadeNews::Open; Tell(MoveTemp(N)); }
		else if (bOpen && !bNow) { bOpen = false; FJadeNews N; N.Kind = FJadeNews::Closed; Tell(MoveTemp(N)); }
	}
	void Made(webrtc::SessionDescriptionInterface* Desc)
	{
		FJadeNews N;
		N.Kind = FJadeNews::Described;
		std::string Text;
		Desc->ToString(&Text);
		N.A = Ours(Desc->type()); N.B = Ours(Text);
		Tell(MoveTemp(N));
		rtc::scoped_refptr<FOwn> Told(new rtc::RefCountedObject<FOwn>());
		Told->Of = this;
		Line->SetLocalDescription(std::unique_ptr<webrtc::SessionDescriptionInterface>(Desc), rtc::scoped_refptr<webrtc::SetLocalDescriptionObserverInterface>(Told.get()));
	}
	void Known(bool bAnswer)
	{
		bKnown = true;
		for (std::unique_ptr<webrtc::IceCandidateInterface>& C : Early) Line->AddIceCandidate(C.get());
		Early.clear();
		if (!bAnswer) return;
		rtc::scoped_refptr<FMade> M(new rtc::RefCountedObject<FMade>());
		M->Of = this;
		Line->CreateAnswer(M.get(), webrtc::PeerConnectionInterface::RTCOfferAnswerOptions());
	}
	virtual void OnSignalingChange(webrtc::PeerConnectionInterface::SignalingState) override {}
	virtual void OnDataChannel(rtc::scoped_refptr<webrtc::DataChannelInterface>) override {}
	virtual void OnIceGatheringChange(webrtc::PeerConnectionInterface::IceGatheringState) override {}
	virtual void OnIceCandidate(const webrtc::IceCandidateInterface* C) override
	{
		FJadeNews N;
		N.Kind = FJadeNews::Candidate;
		std::string Text;
		C->ToString(&Text);
		N.A = Ours(C->sdp_mid()); N.B = Ours(Text); N.Index = C->sdp_mline_index();
		Tell(MoveTemp(N));
	}
	virtual void OnConnectionChange(webrtc::PeerConnectionInterface::PeerConnectionState S) override { if (S == webrtc::PeerConnectionInterface::PeerConnectionState::kFailed) Trouble("no direct way"); }
};

FJadeRtc::FJadeRtc() : In(MakeUnique<FInner>()) {}
FJadeRtc::~FJadeRtc() = default;
bool FJadeRtc::Works() const { return In->Line != nullptr; }
bool FJadeRtc::News(FJadeNews& Out) { return In->Box.Dequeue(Out); }

void FJadeRtc::Offer()
{
	rtc::scoped_refptr<FInner::FMade> M(new rtc::RefCountedObject<FInner::FMade>());
	M->Of = In.Get();
	In->Line->CreateOffer(M.get(), webrtc::PeerConnectionInterface::RTCOfferAnswerOptions());
}

void FJadeRtc::Remote(bool bOffer, const FString& Text)
{
	webrtc::SdpParseError Error;
	std::unique_ptr<webrtc::SessionDescriptionInterface> D = webrtc::CreateSessionDescription(bOffer ? webrtc::SdpType::kOffer : webrtc::SdpType::kAnswer, Plain(Text), &Error);
	if (!D) { In->Trouble(Error.description.c_str()); return; }
	rtc::scoped_refptr<FInner::FSet> Told(new rtc::RefCountedObject<FInner::FSet>());
	Told->Of = In.Get(); Told->bAnswer = bOffer;
	In->Line->SetRemoteDescription(std::move(D), rtc::scoped_refptr<webrtc::SetRemoteDescriptionObserverInterface>(Told.get()));
}

void FJadeRtc::Candidate(const FString& Mid, int32 Index, const FString& Text)
{
	webrtc::SdpParseError Error;
	webrtc::IceCandidateInterface* C = webrtc::CreateIceCandidate(Plain(Mid), Index, Plain(Text), &Error);
	if (!C) return;
	FInner* I = In.Get();
	In->Sign->PostTask([I, C]
	{
		std::unique_ptr<webrtc::IceCandidateInterface> Own(C);
		if (I->bKnown) I->Line->AddIceCandidate(Own.get()); else if (I->Early.size() < 60) I->Early.push_back(std::move(Own));
	});
}

void FJadeRtc::Send(bool bSure, const TArray<uint8>& Data)
{
	webrtc::DataChannelInterface* C = bSure ? In->Sure.get() : In->Quick.get();
	if (!C || C->state() != webrtc::DataChannelInterface::kOpen || (!bSure && C->buffered_amount() > 60000)) return;
	C->Send(webrtc::DataBuffer(rtc::CopyOnWriteBuffer(Data.GetData(), static_cast<size_t>(Data.Num())), true));
}
