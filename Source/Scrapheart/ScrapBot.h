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
	/** Whether now is the moment for a charged special. */
	bool WantsSpecial(float Dt);
	int32 WantsWhichSpecial() const;
	/** Whether what was in the mystery box is worth more to it than the bolts. */
	bool WantsLoot() const;
	/** Just before a shockwave arrives. */
	bool ShouldJump() const;

	void Hold(const FKey& Key, bool bDown);
	void Tap(const FKey& Key);
	/** Clicks a button by its label. False when it is not on screen. */
	/** Without bUp, the mouse button stays down. */
	bool Click(const FString& Label, bool bDown = true, bool bUp = true);
	void MoveMouse(float X);
	void Shot(const FString& Name);
	void Check(bool bOk, const FString& What);
	void ReleaseAll();
	void TabClick(const FString& Tab);
	void Finish(const FString& Why);

	void TickMenus();
	void TickWatch(EScrapPhase Phase);
	/** Opens every card and the longest screens, and measures whether all text fits. */
	void TickScreens();
	/** Notes anything in a menu that moves while nobody touches it. */
	void LookForShaking();
	TMap<const SWidget*, TPair<FString, FSlateRect>> Spots;
	void LookForFlash();
	TMap<const SWidget*, TPair<FString, FSlateRect>> FlashSpots;
	int32 FlashBuilds = -1, FlashLooks = 0, SellPart = 0, GunPart = 0, SearchPart = 0, LootTip = 0;
	bool bFlashDue = false, bPadAtBox = false;
	FString FlashTip;
	FVector2D FlashTipAt = FVector2D::ZeroVector;
	TMap<FString, int32> Moves; // how many frames in a row each thing on this screen has moved
	TSet<FString> Shakes;
	int32 HomeFrames = 0;
	bool bScreens = false;
	/** Every enemy that bites, one at a time: it must warn, hit whoever stands still and miss whoever steps aside. */
	void TickBites();
	bool bBites = false;
	int32 BiteCase = -1, BiteHit = 0, BiteDodged = 0;
	float BiteTime = 0.f, BiteReady = 0.f, BiteFrom = 0.f;
	TArray<int32> Biters;
	/** See ScrapBotRules.cpp. */
	void TickRules();
	bool bRules = false;
	int32 RuleCase = 0, RuleRings = 0;
	float RuleTime = 0.f, RuleNumber = 0.f;
	TArray<float> RuleTimes;
	int32 ScreenWait = 0, ScreenAt = 0, LevelUpAt = 0;
	TSet<FString> Misfits;
	bool bWatch = false;
	int32 WatchStep = 0;
	FVector WatchFrom = FVector::ZeroVector;
	int32 SpeedBefore = 0;
	int32 GameSpeed = 1; // plays at 2x or 4x, the way a player can
	void TickTourShop();
	void TickPlainShop();
	void TickLevelUp();
	void TickLoot();
	void TickSpecialPick();
	int32 BoxesOpened = 0;
	void Play(float Dt);
	bool PlayPauseMenu();
	FVector ChooseDirection();
	float Spin = 0.f; // which way round it leads the crowd: 1 or -1, 0 when there is none
	/** Where on the floor it is: 2 in a corner, 1 along a wall, 0 in the open. */
	int32 GetPlace() const;
	float PlaceTime[3] = {};
	void ReportRound();
	/** Starts the next line of the queue. False when there is none left. */
	bool NextInQueue();

	/** Lines of "tag character level view round full|trial gifts". A trial has no shops or level ups, so it shows what the gifts do. */
	int32 MapsSeen = 0, StartMap = -1;
	TArray<FString> Queue;
	int32 QueueAt = 0;
	bool bQueue = false, bTrial = false;
	/** What a very experienced player does better. Each can be tried by itself. */
	enum EHabit { Quick = 1, Plans = 2, Patient = 4, Boxes = 8, Saves = 16, Adapts = 32, Circles = 64, AllHabits = 127 };
	int32 Skill = 0;
	bool Has(EHabit Habit) const { return (Skill & Habit) != 0; }
	/** How it fights: 1 is aggressive, -1 defensive. The bot in the game is always 0, in between. Only the tests use the others. */
	float Nerve = 0.f;
	static float Care, Saver; // how much more it likes safety and income
	/** A plan it sticks to for the whole run, to find out which plans suit which clanker. */
	static FName Style;
	static FName OnlySpecial; // a test run gets this special after round 10, or "no" for none
	float ReadyFor = 0.f;
	FString QueueTag;
	float Survived = 0.f;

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
	int32 PadStep = 0, PadRest = 0;
	FVector PadFrom = FVector::ZeroVector;
	int32 CheatBolts = 0;
	float PostcardYaw = -999.f; // pictures for the map menu
	UPROPERTY()
	TObjectPtr<class ACameraActor> PostcardCamera;
	void Postcard();
	bool bPictures = false; // screenshots outside the tour
	int32 ShotsBefore = 0;
	float FireFrom = 0.f;
	TArray<FScrapOwnedWeapon> GunsBefore;
	bool bSurvive = false; // unarmed, to test outlasting the boss
	int32 Failures = 0;
	int32 MovedInRound = 0;
	// For clankers that cannot attack while moving.
	int32 LastFired = 0, FiredStanding = 0, FiredMoving = 0;
	float LastPace = 0.f;
	int32 MoveCheckedRound = 0;
	float LookYaw = 0.f;
	float LookPitch = 0.f;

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
	bool bRerolledLevelUp = false;
	double HeldSince = 0.0; // Y, to reroll
	int32 HeldBolts = 0, HeldCost = 0;
	bool bPausedLevelUp = false;
	float PadDoneAt = 0.f;
	int32 HelpFrames = 0;
	int32 LevelsPicked = 0;
	float TimeAtLevelUp = 0.f;
	bool bDie = false;
	bool bDone = false;
};
