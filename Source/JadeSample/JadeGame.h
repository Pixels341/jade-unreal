// Which person is played and what is written on the screen.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "JadeBattle.h"
#include "JadeRace.h"
#include "JadeTennis.h"
#include "JadeGame.generated.h"

UCLASS()
class JADESAMPLE_API AJadeGame : public AGameModeBase
{
	GENERATED_BODY()
public:
	AJadeGame();
};

class UJadeLink;

UCLASS()
class JADESAMPLE_API AJadeHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;
	/** The graphics card is still being made ready; on the very first start this takes minutes. */
	bool Busy() const { return bBusy; }
	/** The menu is open. With two players the game goes on behind it. */
	bool Menu() const { return bPaused || bDress || bFight; }
private:
	float Told = 0.f, Waited = 0.f, Calm = 0.f, Bar = 0.f;
	uint32 Most = 0;
	bool bResting = false, bPaused = false, bBusy = true, bTyping = false;
	bool bDress = false, bLast = false;
	void Last(class AJadeLast& Game, float W, float H, float K);
	void LastMenu(float W, float H, float K);
	void Race(AJadeRace& Game, float W, float H, float K);
	void RaceMenu(float W, float H, float K);
	void Fight(AJadeBattle& Game, float W, float H, float K);
	void FightMenu(class AJadeCharacter& Me, float W, float H, float K);
	FJadeFight Brawl;
	bool bFight = false;
	void TennisMenu(float W, float H, float K);
	void Tennis(AJadeTennis& Game, float W, float H, float K);
	void Invited(float W, float H, float K);
	FJadeMatch Court;
	bool bCourt = false;
	FJadeRules Rules;
	int32 Row = 0, Soon = 0;                               // the line of the menu, and how many pictures until the track is made ready
	bool bRace = false;
	void Middle(const TArray<TPair<FString, FLinearColor>>& Parts, float X, float Y, float Size);
	FString Typed;
	void Trip(const class AJadeCar& Car, float W, float H, float K);
	void Wardrobe(class AJadeCharacter& Me, float W, float H, float K);
	void Two(float W, float H, float K);
	void Beside(const UJadeLink& Link, float W, float H, float K);
	void Armed(const class AJadeCharacter& Me, float W, float H, float K);
	FString Heard;
	float Fresh = 0.f;
	void Prepare(float W, float H, float K);
	void Arcade(AJadeCharacter& Me, float W, float H, float K);
	void Salon(AJadeCharacter& Me, float W, float H, float K);
	void Swatches(const AJadeCharacter& Me, int32 On, float X, float Y, float K);
	void Pause(bool bOn);
	void Say(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bMiddle = false);
};
