#pragma once

#include "GameFramework/GameModeBase.h"
#include "ScrapJournal.h"
#include "ScrapTypes.h"
#include "ScrapGameMode.generated.h"

class AScrapAudio;
class AScrapController;
class AScrapPlayer;
class AScrapSwarm;
class UScrapRun;

/** Owns the flow: menu, timed rounds, shop, victory and defeat. */
UCLASS()
class SCRAPHEART_API AScrapGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScrapGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	/** Starts a run with the given character, or the last one played. */
	void StartRun(FName Character = NAME_None);
	/** Test helper: begins at a later round with gear a normal run would have by then. */
	void StartRunAt(int32 FirstRound, FName Character);
	/** Test helper: shows a screen as it would be at this round. */
	void ShowForTest(int32 AtRound, EScrapPhase What);
	void LeaveShop();
	/** From the victory screen: one last wave that only ends when you do. */
	void ContinueToEndless();
	void PickLevelUp(int32 Index);
	/** Pays for three other choices. */
	bool RerollLevelUp();
	/** Keep what was in the mystery box, or recycle it. */
	void TakeLoot(bool bKeep);
	/** Half the length of a side. Some clankers change it. */
	float GetArenaHalf() const;
	EScrapMode GetMode() const { return Mode; }
	/** The round the stats panel compares with: the one being played, or the next one in between. 0 when there is nothing to compare with. */
	int32 GetGoalRound() const;
	bool IsEndless() const { return bEndless; }
	/** Seconds survived since the clock started counting up. */
	float GetEndlessTime() const { return EndlessTime; }
	/** How strong enemies are, as a round number. */
	float GetThreat() const;
	/** The spawning rules in force right now. */
	const FScrapRoundDef& GetWave() const;
	int32 GetScore() const;
	void GoToMainMenu();
	void HitPlayer(float Damage, const FVector& From, int32 Source = INDEX_NONE);
	void OnBossKilled();
	void UseSpecial();
	void PickSpecial(int32 Index);
	/** The multipliers for this run: its view and its level together. */
	FScrapDifficulty GetDifficulty() const;
	/** The level this run is played on. Never Ending always uses the first. */
	const FScrapLevelDef& GetLevel() const;
	int32 GetLevelIndex() const { return RunLevel; }
	/** Where this run is played, or the map picked on the menu. */
	const FScrapMapDef& GetMap() const;
	int32 GetMapIndex() const { return RunMap; }
	/** The kind of enemy that does this one's job on this map. */
	int32 Local(FName Enemy) const;
	/** Shows this map behind the menus. */
	void PreviewMap();
	class AScrapArena* GetArena() const { return Arena; }

	/** Fights the round you just lost again, with everything you own. The rest of the run sets no records. */
	void ContinueRun();
	bool IsRetry() const { return bRetry; }
	/** False once cheats were enabled or a lost round was tried again. Only a new run counts again. */
	bool CountsForStats() const { return !bCheats && !bContinued && WatchSkill == 0; }
	/** Who plays the next run: 0 is you, 1 a good bot, 2 an expert bot. */
	int32 NextPilot = 0;
	/** True while a bot plays and you watch. */
	bool IsWatching() const { return WatchSkill > 0 && Phase != EScrapPhase::MainMenu; }
	bool IsExpertPilot() const { return WatchSkill > 1; }
	float GetWatchSpeed() const { return WatchSpeed; }
	/** 1, 2 or 4 times normal speed, for watching a bot and for your own runs. */
	void CycleWatchSpeed();
	void SetGameSpeed(float Speed);
	/** Faster speeds take this many normal steps in each frame, so that weapons and evil clankers work just as they do at normal speed. */
	int32 GetSteps() const { return Phase == EScrapPhase::MainMenu ? 1 : FMath::Max(1, FMath::RoundToInt(WatchSpeed)); }
	/** Moves what the run has counted to the lifetime stats, or throws it away if the run does not count. */
	void Bank(bool bStore);
	/** The achievement being announced, or none. Several take turns. */
	FName GetToast() const { return Toasts.IsEmpty() ? NAME_None : Toasts[0]; }
	/** What ended the run. */
	const FString& GetKilledBy() const { return KilledBy; }
	/** Damage taken this run from each kind of enemy, for balancing. */
	TMap<FName, float> HurtBy;
	/** The first win with this clanker on this difficulty. */
	bool IsNewBadge() const { return bNewBadge; }

	// Cheats must be enabled first, which cannot be undone for that run. A new run starts without them.
	void EnableCheats();
	bool HasCheats() const { return bCheats; }
	void SetRapidFire(bool bOn) { bRapidFire = bOn && bCheats; }
	bool HasRapidFire() const { return bRapidFire; }
	void JumpToRound(int32 NewRound);
	EScrapBuyResult Give(const FScrapOffer& Offer);
	void SetFreeMoney(bool bOn);
	void SetNoDamage(bool bOn);
	/** Raises or lowers one stat for the rest of the run. */
	void NudgeStat(EScrapStat Stat, int32 Steps);
	void SetStat(EScrapStat Stat, float Value);
	void UndoStatCheats();
	/** Moves your level without giving or taking any upgrades. */
	void SetLevel(int32 NewLevel);
	bool HasFreeMoney() const { return bFreeMoney; }
	bool HasNoDamage() const { return bNoDamage; }

	/** Writes down how the run goes. */
	FScrapJournal Journal;

	EScrapPhase GetPhase() const { return Phase; }
	int32 GetRound() const { return Round; } // 1-based
	int32 GetRoundCount() const;
	/** Seconds left in the round. */
	float GetTimeLeft() const { return TimeLeft; }
	bool IsBossRound() const;
	bool IsBreakRound() const { return !IsEndless() && GetWave().bBreak; }
	/** The final boss of the chosen difficulty. */
	const struct FScrapEnemyDef* GetBoss() const;
	/** The bosses and mini bosses of a round, in the order they come. */
	TArray<const struct FScrapEnemyDef*> GetBossesOf(int32 InRound) const;
	/** A boss round is also won by outlasting the clock. */
	bool WasBossKilled() const { return bBossKilled; }
	bool IsNewBest() const { return bNewBest; }
	int32 GetSalvagePaid() const { return SalvagePaid; }
	/** Bolts still on the floor when the last round ended, and how many of them Harvest brought in. */
	int32 GetHarvestLeft() const { return HarvestLeft; }
	int32 GetHarvested() const { return Harvested; }
	/** The share used at the end of the round, before any level ups since. */
	float GetHarvestedPart() const { return HarvestedPart; }
	/** True once when the next evil clanker to be scrapped has to drop a mystery box. */
	bool TakeBoxDue();
	float GetPhaseTime() const { return PhaseTime; }
	UScrapRun* GetRun() const { return Run; }
	AScrapSwarm* GetSwarm() const { return Swarm; }
	AScrapAudio* GetAudio() const { return Audio; }
	/** Shows this character on the menu before a run starts. */
	void PreviewCharacter(FName Character);

private:
	void SetPhase(EScrapPhase NewPhase);
	void ClearCheats();
	void PlanBandits();
	void PlanDataCenters();
	void SpawnDataCenter();
	void FitArena();
	void PlanMap();
	/** Level ups first, then mystery boxes, then the shop or the fight. */
	void NextStep();
	bool StartLoot();
	void StartRound(int32 NewRound);
	void SpawnGroup();
	void SpawnElite();
	void SpawnBoss();
	void SpawnMiniBoss(FName Id);
	void EndRound();
	void StartEndless();
	void UpdateEndlessWave();
	void StartSpecialPick();
	void StartLevelUps();
	void OpenRoundShop();
	/** Saves an endless run that is being abandoned. */
	void RecordAbandoned();
	bool Record(bool bWon);
	FVector PickSpawnPoint(float MinDistance) const;
	AScrapPlayer* GetScrapPlayer() const;

	UPROPERTY() TObjectPtr<UScrapRun> Run;
	UPROPERTY() TObjectPtr<AScrapSwarm> Swarm;
	UPROPERTY() TObjectPtr<AScrapAudio> Audio;
	EScrapPhase Phase = EScrapPhase::MainMenu;
	EScrapMode Mode = EScrapMode::Rounds;
	bool bEndless = false;
	bool bWonRun = false;
	bool bRunFirstPerson = true;
	int64 RunId = 0;
	float EndlessTime = 0.f;
	float EliteIn = 0.f;
	float TimeBeforeLevelUp = 0.f;
	FScrapRoundDef EndlessWave;
	int32 Round = 1;
	float TimeLeft = 0.f;
	float PhaseTime = 0.f;
	float SpawnTimer = 0.f;
	int32 RunLevel = 0;
	int32 RunMap = 0;
	float TrapIn = 0.f;
	float EventIn = -1.f; // seconds until the sky falls, or below 0 when it will not
	void TickMap(float Dt);
	TArray<FName> MiniBosses; // still to come this round
	int32 MiniBossesSent = 0;
	float ScrapfallIn = 0.f;
	int32 ElitesTotal = 0;
	int32 ElitesLeft = 0;
	int32 SalvagePaid = 0;
	int32 HarvestLeft = 0, Harvested = 0;
	float HarvestedPart = 0.f;
	void PlanBoxes();
	TArray<float> BoxTimes; // seconds into the round
	float BoxIn = 0.f; // the same for endless
	int32 BoxesDue = 0;
	bool bBossSent = false;
	bool bBossKilled = false;
	bool bNewBest = false;
	bool bFreeMoney = false;
	bool bNoDamage = false;
	bool bRapidFire = false;
	bool bCheats = false;
	void NoteRound();
	void NoteWin();
	TArray<FName> Toasts;
	float ToastTime = 0.f;
	float BankIn = 1.f;
	FString KilledBy;
	bool bNewBadge = false;
	bool bContinued = false;
	bool bRetry = false; // in the shop before a lost round is played again
	int32 WatchSkill = 0;
	float WatchSpeed = 1.f;
	bool bSpeedUsed = false;
	UPROPERTY() TObjectPtr<class AScrapPilot> Pilot;
	void ApplyWatchSpeed(bool bInRun = true);
	TMap<EScrapStat, float> StatCheats; // how far each stat has been moved this run
	TArray<float> BanditTimes; // seconds into the round
	TArray<float> DataCenterTimes;
	float DataCenterIn = 0.f;
	UPROPERTY() TObjectPtr<class AScrapArena> Arena;
	int32 HonestBolts = 0; // given back when free money is switched off
	int32 LastTick = 0;
	float HeartIn = 0.f;
};
