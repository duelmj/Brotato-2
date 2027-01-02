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
 *   -ScrapBotWatch          let the in-game bot play three rounds and check that watching works
 *   -ScrapBotScreens        open every card and the longest screens, and measure whether all text fits
 *   -ScrapBotBites          stand still for every biting enemy, then step aside, and check that they hit and miss
 *   -ScrapBotRules          small staged fights, each for one rule that only shows while playing
 *   -ScrapBotSpeed=3        run faster than real time
 *   -ScrapBotCharacter=Fuse play this character
 *   -ScrapBotRuns=8         play this many runs, moving on to the next character each time
 *   -ScrapBotRound=20       begin at this round with gear a normal run would have
 *   -ScrapBotView=first     stay in one view (first or top) instead of switching
 *   -ScrapBotQueue=file    play every line of a text file, see Tools/Playtest.py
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

	/** Spends bolts the way a sensible player might. Stops after this many actions; false when there is nothing left worth doing. */
	static bool SpendWisely(UScrapRun& Run, int32 Actions = 1000, FString* Told = nullptr);
	/** Not 0: the next run uses this for its luck, so two runs can be compared fairly. */
	static int32 NextSeed;
	/** How much stronger something makes this clanker, where 1 is about one percent. */
	static float WorthOfStat(const UScrapRun& Run, EScrapStat Stat, float Amount, int32 RoundsLeft);
	static float WorthOfMod(const UScrapRun& Run, const FScrapStatMod& Mod, int32 RoundsLeft);
	static float PlainWorth(const UScrapRun& Run, EScrapStat Stat, float Amount, int32 RoundsLeft);
	static float WorthOfItem(const UScrapRun& Run, const FScrapItemDef& Item, int32 RoundsLeft);
	static void ReportShops();

protected:
	// ---- Hands: real keys and real clicks (ScrapBot.cpp)
	void Hold(const FKey& Key, bool bDown);
	void Tap(const FKey& Key);
	void ReleaseAll();
	void MoveMouse(float X);
	/** Clicks a button by its label. False when it is not on screen. Without bUp, the mouse button stays down. */
	bool Click(const FString& Label, bool bDown = true, bool bUp = true);
	TSet<FKey> Held;

	// ---- Reports (ScrapBot.cpp)
	/** Writes BOT PASS or BOT FAIL to the log. Tools/Test.ps1 looks for these. */
	void Check(bool bOk, const FString& What);
	void ReportRound();
	void Finish(const FString& Why);
	int32 Failures = 0;
	bool bDone = false;

	// ---- The run it is playing (ScrapBot.cpp)
	/** The last screen: looks at it, then goes on with whatever this test needs next. */
	void TickEnd(EScrapPhase Phase);
	bool EndRun(EScrapPhase Phase);
	bool EndEndless(EScrapPhase Phase);
	void LogResult(EScrapPhase Phase) const;
	bool EndLostOnPurpose(EScrapPhase Phase);
	bool EndTourRun(EScrapPhase Phase);
	void LeaveEnd(EScrapPhase Phase);
	/** Starts the next line of the queue. False when there is none left. */
	bool NextInQueue();
	/** Lines of "tag character level view round full|trial gifts". A trial has no shops or level ups, so it shows what the gifts do. */
	TArray<FString> Queue;
	FString QueueTag;
	int32 QueueAt = 0;
	bool bQueue = false, bTrial = false;
	int32 RunsLeft = 1;
	FName Character;
	FString View;
	FString Slot;
	int32 FirstRound = 1;
	int32 MapsSeen = 0, StartMap = -1;
	int32 GameSpeed = 1; // plays at 2x or 4x, the way a player can
	float Survived = 0.f;
	AScrapGameMode* Game = nullptr;
	AScrapController* PC = nullptr;
	AScrapPlayer* Player = nullptr;
	UScrapRun* Run = nullptr;
	EScrapPhase LastPhase = EScrapPhase::MainMenu;
	float PhaseTime = 0.f, StepTime = 0.f, RealTime = 0.f;
	int32 Step = 0;

	// ---- What kind of test this is. Each is a word on the command line, see above.
	bool bTour = false;
	bool bDie = false;
	bool bEndless = false; // win, then carry on
	bool bNever = false; // the never ending mode
	bool bSurvive = false; // unarmed, to test outlasting the boss
	bool bWatch = false;
	bool bScreens = false;
	bool bBites = false;
	bool bRules = false;
	bool bPictures = false; // screenshots outside the tour
	/** Seconds of sound to record, and seconds of play before stopping early. 0 = off. */
	float RecordFor = 0.f, StopAfter = 0.f;
	float Played = 0.f;
	bool bRecording = false;

	// ---- How well it plays
	/** What a very experienced player does better. Each can be tried by itself. */
	enum EHabit { Quick = 1, Plans = 2, Patient = 4, Boxes = 8, Saves = 16, Adapts = 32, Circles = 64, Foresees = 128, AllHabits = 255 };
	int32 Skill = 0;
	bool Has(EHabit Habit) const { return (Skill & Habit) != 0; }
	/** How it fights: 1 is aggressive, -1 defensive. The bot in the game is always 0, in between. Only the tests use the others. */
	float Nerve = 0.f;
	static float Care, Saver; // how much more it likes safety and income
	/** A plan it sticks to for the whole run, to find out which plans suit which clanker. */
	static FName Style;
	/** How it picks from what the shop offers. Everything but Best is for finding out what is possible: a taste of its own for everything
		(Wild), the second or third best card (Second), or a few things it buys whenever it sees them, whatever they are (Curious). */
	enum class EShopper { Best, Wild, Second, Curious };
	static EShopper Shopper;
	/** How far it stays from things: 1 is as far as it can, -1 right up close, 0 as it likes. */
	float Space = 0.f;
	static FName OnlySpecial; // a test run gets this special after round 10, or "no" for none

	// ---- Fighting (ScrapBotFight.cpp)
	void Play(float Dt);
	FVector ChooseDirection();
	/** Something that is after the clanker, for looking ahead. */
	struct FChaser
	{
		FVector2D Pos;
		float Speed, Reach;
	};
	/** How badly the next two seconds go when it runs this way, straight on or in a bend, with everything on its heels. */
	float Foresee(const FVector2D& Dir, const TArray<FChaser>& Chasers) const;
	/** Where on the floor it is: 2 in a corner, 1 along a wall, 0 in the open. */
	int32 GetPlace() const;
	/** Whether now is the moment for a charged special. */
	bool WantsSpecial(float Dt);
	/** Just before a shockwave arrives. */
	bool ShouldJump() const;
	FVector Chosen = FVector::ZeroVector;
	float Spin = 0.f; // which way round it leads the crowd: 1 or -1, 0 when there is none
	float ReactIn = 0.f;
	float ReadyFor = 0.f;
	float LookYaw = 0.f, LookPitch = 0.f;
	float ViewTimer = 0.f;
	int32 SpecialTaps = 0, SpecialsUsed = 0;
	float SpecialShotIn = 0.f;

	// ---- Choosing between rounds (ScrapBotFight.cpp and ScrapShopper.cpp)
	int32 WantsWhichSpecial() const;
	/** Whether what was in the mystery box is worth more to it than the bolts. */
	bool WantsLoot() const;

	// ---- Going through the menus (ScrapBotTour.cpp)
	void TickMenus();
	void StartFromMenu();
	void TourMenus();
	void TourRecords();
	void TickTourShop();
	void TourShopCards(int32 Part);
	void TourShopPad(int32 Part);
	void TourShopLists(int32 Part);
	void TourShopLeave(int32 Part);
	void TickPlainShop();
	void TickLevelUp();
	void TickLoot();
	void TickSpecialPick();
	void TickWatch(EScrapPhase Phase);
	bool PlayPauseMenu();
	void TabClick(const FString& Tab);
	// How far each part of the tour has come.
	int32 WatchStep = 0, SpeedBefore = 0;
	FVector WatchFrom = FVector::ZeroVector;
	int32 PauseStep = 0, PauseRetries = 0;
	int32 LookStep = 0, PadStep = 0, PadRest = 0, MovedInRound = 0, MoveCheckedRound = 0;
	FVector PadFrom = FVector::ZeroVector;
	float PadDoneAt = 0.f;
	int32 SellPart = 0, GunPart = 0, SearchPart = 0, LootTip = 0, HelpFrames = 0;
	int32 BoxesOpened = 0, LevelsPicked = 0;
	bool bPadAtBox = false, bRerolledLevelUp = false, bPausedLevelUp = false;
	bool bTourWon = false, bTourNew = false, bTourEnd = false;
	double HeldSince = 0.0; // Y, to reroll
	int32 HeldBolts = 0, HeldCost = 0;
	int32 CheatBolts = 0;
	float FireFrom = 0.f, TimeAtLevelUp = 0.f;
	int32 ShotsBefore = 0;
	TArray<FScrapOwnedWeapon> GunsBefore;
	// For clankers that cannot attack while moving.
	int32 LastFired = 0, FiredStanding = 0, FiredMoving = 0;
	float LastPace = 0.f;

	// ---- How the menus look (ScrapBotScreens.cpp)
	void Shot(const FString& Name);
	TSet<FString> Shots;
	double LastShot = -10.0;
	/** Pictures for the map menu. */
	void Postcard();
	float PostcardYaw = -999.f;
	UPROPERTY()
	TObjectPtr<class ACameraActor> PostcardCamera;
	/** Opens every card and the longest screens, and measures whether all text fits. */
	void TickScreens();
	int32 ScreenWait = 0, ScreenAt = 0, LevelUpAt = 0, HomeFrames = 0;
	TSet<FString> Misfits;
	/** Notes anything in a menu that moves while nobody touches it. */
	void LookForShaking();
	TMap<const SWidget*, TPair<FString, FSlateRect>> Spots;
	TMap<FString, int32> Moves; // how many frames in a row each thing on this screen has moved
	TSet<FString> Shakes;
	/** A new screen has to look right in its very first frame. */
	void LookForFlash();
	TMap<const SWidget*, TPair<FString, FSlateRect>> FlashSpots;
	int32 FlashBuilds = -1, FlashLooks = 0;
	bool bFlashDue = false;
	FString FlashTip;
	FVector2D FlashTipAt = FVector2D::ZeroVector;

	// ---- Every enemy that bites, one at a time (ScrapBotBites.cpp)
	/** It must warn, hit whoever stands still and miss whoever steps aside. */
	void TickBites();
	TArray<int32> Biters;
	int32 BiteCase = -1, BiteHit = 0, BiteDodged = 0;
	float BiteTime = 0.f, BiteReady = 0.f, BiteFrom = 0.f;

	// ---- Staged fights, each for one rule (ScrapBotRules.cpp)
	void TickRules();
	int32 RuleCase = 0, RuleRings = 0;
	float RuleTime = 0.f, RuleNumber = 0.f;
	TArray<float> RuleTimes;

	// ---- Counted for the report of a round
	float PlaceTime[3] = {}; // seconds in the open, along a wall and in a corner
	float LowestHP = 1.f, LastHP = 0.f, DamageTaken = 0.f, DealtBefore = 0.f;
	int32 KillsBefore = 0, EarnedBefore = 0, MostEnemies = 0;
	int32 Frames = 0;
	double FrameSum = 0.0, WorstFrame = 0.0, LastStamp = 0.0;
	double GameSum = 0.0, RenderSum = 0.0, GpuSum = 0.0;
};
