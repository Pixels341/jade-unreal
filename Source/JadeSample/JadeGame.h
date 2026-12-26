// Which person is played and what is written on the screen.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "JadeGame.generated.h"

UCLASS()
class JADESAMPLE_API AJadeGame : public AGameModeBase
{
	GENERATED_BODY()
public:
	AJadeGame();
};

UCLASS()
class JADESAMPLE_API AJadeHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;
private:
	float Told = 0.f;
	bool bPaused = false;
	void Pause(bool bOn);
	void Say(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bMiddle = false);
};
