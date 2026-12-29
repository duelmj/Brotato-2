#pragma once

#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "ScrapTypes.h"
#include "ScrapBot.generated.h"

class AScrapController;
class AScrapGameMode;
class AScrapPlayer;
class UScrapRun;

/**
 * Plays the game by itself to test it. Development builds only, started with -ScrapBot.
 * It presses real keys and clicks real buttons, so menus, input, combat and the shop are all exercised.
 *   -ScrapBotTour           click through every menu, then visit a spread of rounds without dying, taking screenshots
 *   -ScrapBotDie            stand still and never shoot, to test losing
 *   -ScrapBotEndless        beat round 20 with help, then play endless until it dies
 *   -ScrapBotNever          play the never ending mode until it dies
 *   -ScrapBotSpeed=3        run faster than real time
 *   -ScrapBotCharacter=Fuse play this character
 *   -ScrapBotRuns=8         play this many runs, moving on to the next character each time
 *   -ScrapBotRound=20       begin at this round with gear a normal run would have
 *   -ScrapBotView=first     stay in one view (first or top) instead of switching
 *   -ScrapBotSlot=2         use a separate save file, so several bots can run at once
 */
UCLASS()
class AScrapBot : public AActor
{
	GENERATED_BODY()

public:
	AScrapBot();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spends bolts the way a sensible player might. */
	static void SpendWisely(UScrapRun& Run);

private:
	void Hold(const FKey& Key, bool bDown);
	void Tap(const FKey& Key);
	/** Clicks a button by its label. False when it is not on screen. */
	bool Click(const FString& Label);
	void MoveMouse(float X);
	void Shot(const FString& Name);
	void Check(bool bOk, const FString& What);
	void ReleaseAll();
	void TabClick(const FString& Tab);
	void Finish(const FString& Why);

	void TickMenus();
	void TickTourShop();
	void TickPlainShop();
	void TickLevelUp();
	void TickLoot();
	int32 BoxesOpened = 0;
	void Play(float Dt);
	bool PlayPauseMenu();
	FVector ChooseDirection() const;
	void ReportRound();

	AScrapGameMode* Game = nullptr;
	AScrapController* PC = nullptr;
	AScrapPlayer* Player = nullptr;
	UScrapRun* Run = nullptr;

	TSet<FKey> Held;
	TSet<FString> Shots;
	EScrapPhase LastPhase = EScrapPhase::MainMenu;
	FString View;
	FName Character;
	int32 FirstRound = 1;
	/** Seconds of sound to record, and seconds of play before stopping early. 0 = off. */
	float RecordFor = 0.f;
	float StopAfter = 0.f;
	float Played = 0.f;
	bool bRecording = false;
	FString Slot;
	double GameSum = 0.0, RenderSum = 0.0, GpuSum = 0.0;
	int32 RunsLeft = 1;
	int32 SpecialTaps = 0;
	int32 SpecialsUsed = 0;
	float SpecialShotIn = 0.f;
	FVector Chosen = FVector::ZeroVector;
	float ReactIn = 0.f;
	float PhaseTime = 0.f;
	float ViewTimer = 0.f;
	float RealTime = 0.f;
	int32 Step = 0;
	float StepTime = 0.f;
	int32 PauseStep = 0;
	int32 PauseRetries = 0;
	int32 LookStep = 0;
	int32 PadStep = 0;
	FVector PadFrom = FVector::ZeroVector;
	int32 CheatBolts = 0;
	bool bPictures = false; // screenshots outside the tour
	int32 ShotsBefore = 0;
	float FireFrom = 0.f;
	TArray<FScrapOwnedWeapon> GunsBefore;
	bool bSurvive = false; // unarmed, to test outlasting the boss
	int32 Failures = 0;
	int32 MovedInRound = 0;
	int32 MoveCheckedRound = 0;
	float LookYaw = 0.f;

	// For the per-round report.
	float LowestHP = 1.f;
	float LastHP = 0.f;
	float DamageTaken = 0.f;
	int32 KillsBefore = 0;
	int32 EarnedBefore = 0;
	float DealtBefore = 0.f;
	int32 MostEnemies = 0;
	int32 Frames = 0;
	double FrameSum = 0.0;
	double WorstFrame = 0.0;
	double LastStamp = 0.0;
	double LastShot = -10.0;

	bool bTour = false;
	bool bTourWon = false;
	bool bTourNew = false;
	bool bTourEnd = false;
	bool bEndless = false; // win, then carry on
	bool bNever = false; // the never ending mode
	int32 LevelsPicked = 0;
	float TimeAtLevelUp = 0.f;
	bool bDie = false;
	bool bDone = false;
};
