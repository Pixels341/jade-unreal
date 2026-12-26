// The direct line between two computers: WebRTC with two data channels, one quick (what is lost is lost) and one sure. JadeLink.cpp introduces the computers to each other.
#pragma once
#include "CoreMinimal.h"

struct FJadeNews
{
	enum EKind : uint8 { None, Described, Candidate, Open, Closed, Failed, Quick, Sure };
	EKind Kind = None;
	FString A, B;                                      // Described: type and text; Candidate: its line's name and text
	int32 Index = 0;
	TArray<uint8> Data;
};

class FJadeRtc
{
public:
	FJadeRtc();
	~FJadeRtc();
	bool Works() const;
	/** The guest offers, the host answers. */
	void Offer();
	void Remote(bool bOffer, const FString& Text);
	void Candidate(const FString& Line, int32 Index, const FString& Text);
	void Send(bool bSure, const TArray<uint8>& Data);
	/** What has happened since; to be asked on the game's own thread. */
	bool News(FJadeNews& Out);

private:
	struct FInner;
	TUniquePtr<FInner> In;
};
