#pragma once

#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "ScrapTypes.h"
#include "ScrapBot.generated.h"

/**
 * Plays the game by itself to test it. Development builds only, started with -ScrapBot.
 * It presses real keys, so menus, input, combat and the shop are all exercised.
 *   -ScrapBotDie       stand still and never shoot, to test losing
 *   -ScrapBotSpeed=3   run faster than real time
 *   -ScrapBotRich      fill every weapon slot at the first shop, to test a full loadout
 *   -ScrapBotEnter     start with the Enter key instead of clicking Play
 *   -ScrapBotNoShots   skip screenshots, for clean speed measurements
 */
UCLASS()
class AScrapBot : public AActor
{
	GENERATED_BODY()

public:
	AScrapBot();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Hold(const FKey& Key, bool bDown);
	void Tap(const FKey& Key);
	bool ClickPrimaryButton();
	void MoveMouse(float X);
	void Shot(const FString& Name);
	void Check(bool bOk, const FString& What);
	void Play(float Dt);
	void ReleaseAll();
	void Finish(const FString& Why);

	TSet<FKey> Held;
	TSet<FString> Shots;
	EScrapPhase LastPhase = EScrapPhase::MainMenu;
	float PhaseTime = 0.f;
	float ViewTimer = 0.f;
	float RealTime = 0.f;
	int32 ShopStep = 0;
	int32 Failures = 0;
	int32 PauseStep = 0;
	int32 LookStep = 0;
	int32 MovedInRound = 0;
	int32 MoveCheckedRound = 0;
	float LookYaw = 0.f;
	int32 Frames = 0;
	double FrameSum = 0.0;
	double WorstFrame = 0.0;
	double LastStamp = 0.0;
	double LastShot = -10.0;
	bool bDie = false;
	bool bRich = false;
	bool bNoShots = false;
	bool bDone = false;
};
