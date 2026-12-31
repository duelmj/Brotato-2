#pragma once

#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "ScrapTypes.h"
#include "ScrapSave.generated.h"

/** One finished run, for the best runs list. */
USTRUCT()
struct FScrapBestRun
{
	GENERATED_BODY()
	UPROPERTY() int64 RunId = 0;
	UPROPERTY() FName Character;
	UPROPERTY() bool bWon = false;
	UPROPERTY() int32 Round = 0;
	/** Seconds survived with no end in sight: after round 20, or in the never ending mode. */
	UPROPERTY() float Time = 0.f;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 Level = 0;
	UPROPERTY() float Damage = 0.f;
	UPROPERTY() int32 Score = 0;
};

/** The records for one mode, difficulty and view. */
USTRUCT()
struct FScrapRecord
{
	GENERATED_BODY()
	UPROPERTY() int32 Runs = 0;
	UPROPERTY() int32 Wins = 0;
	UPROPERTY() int32 BestRound = 0;
	UPROPERTY() float Longest = 0.f;
	UPROPERTY() int32 HighScore = 0;
	UPROPERTY() int32 MostKills = 0;
	UPROPERTY() int32 HighestLevel = 0;
	UPROPERTY() float MostDamage = 0.f;
	UPROPERTY() TMap<FName, int32> RoundBy;
	UPROPERTY() TMap<FName, int32> WinsBy;
	UPROPERTY() TMap<FName, float> LongestBy;
	/** Highest score first. */
	UPROPERTY() TArray<FScrapBestRun> Top;
};

/** Settings and records that outlive a run. */
UCLASS()
class SCRAPHEART_API UScrapSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Loads the file on first use. The test bot gets its own file, so it never touches the player's. */
	static UScrapSave& Get();
	void Store();
	static FString SlotName();
	/** Returns true when this beats the character's old best. */
	bool RecordRun(EScrapMode RunMode, bool bFirstPerson, const FScrapBestRun& Run, FName RunDifficulty = "Normal");
	/** Records of other maps than the first are kept under names such as "Normal@Hellforge". */
	static FName LevelKey(FName RunDifficulty, FName Map);
	static FString RecordKey(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson);
	FScrapRecord GetRecord(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson) const { return Records.FindRef(RecordKey(RunMode, RunDifficulty, bFirstPerson)); }
	/** One view, or both views together, which also covers runs from before records were kept apart. */
	FScrapRecord GetRecord(EScrapMode RunMode, FName RunDifficulty) const;
	void ResetSettings();

	/** Adds what a run counted to the lifetime stats. Names that start with "Best" keep the highest. */
	void AddTally(const TMap<FName, double>& Tally);
	double GetTotal(FName What) const { return Totals.FindRef(What); }
	/** Wins at one difficulty with one clanker, in either view. */
	int32 GetWins(FName RunDifficulty, FName Character) const { return GetRecord(EScrapMode::Rounds, RunDifficulty).WinsBy.FindRef(Character); }
	/** How many different things were counted with this in front of their name, such as "Item:". */
	int32 CountKinds(const TCHAR* Prefix) const;
	/** The one counted most, without the prefix. */
	FString Favourite(const TCHAR* Prefix, double* OutCount = nullptr) const;
	/** Where a lifetime total or achievement key stands: a counter, or one of Runs, Wins, Badges, Clankers, WinsAt:<difficulty>, Found:Items, Found:Weapons, Found:Enemies. */
	double Progress(FName Key) const;
	bool IsCompleted(FName Achievement) const { return Completed.Contains(Achievement); }
	int32 NumCompleted() const;
	/** Marks everything that has just been reached, and returns it. */
	TArray<FName> CheckAchievements(bool bRecords = true);

	UPROPERTY() float MouseSensitivity = 1.f;
	UPROPERTY() float FieldOfView = 95.f;
	UPROPERTY() int32 RenderHeight = 1080;
	UPROPERTY() bool bFullscreen = true;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bDamageNumbers = true;
	/** Saves from before version 1 started runs from above. */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() bool bStartFirstPerson = true;
	UPROPERTY() bool bAutoFire = true;
	UPROPERTY() float StickSpeed = 1.f;
	UPROPERTY() bool bCameraShake = true;
	UPROPERTY() float EffectsVolume = 0.8f;
	UPROPERTY() float MusicVolume = 0.6f;
	/** Off keeps the volume for when it is switched back on. */
	UPROPERTY() bool bEffects = true;
	UPROPERTY() bool bMusic = true;
	float GetEffectsLevel() const { return bEffects ? EffectsVolume : 0.f; }
	float GetMusicLevel() const { return bMusic ? MusicVolume : 0.f; }
	UPROPERTY() FName LastCharacter;
	UPROPERTY() TMap<FName, int32> BestRound;
	UPROPERTY() TMap<FName, int32> Wins;
	/** Never ending mode, in seconds. */
	UPROPERTY() TMap<FName, float> LongestBy;
	UPROPERTY() TMap<FString, FScrapRecord> Records;
	/** Lifetime counters. */
	UPROPERTY() TMap<FName, double> Totals;
	/** Achievements, with the day they were completed. */
	UPROPERTY() TMap<FName, int64> Completed;
	UPROPERTY() EScrapMode Mode = EScrapMode::Rounds;
	/** There is only one for now. */
	/** The level picked for the 20 round mode. */
	UPROPERTY() FName PickedDifficulty = "Normal";
	UPROPERTY() FName PickedMap = "Yard";
	/** Maps that have been looked at, so the others can say they are new. */
	UPROPERTY() TArray<FName> SeenMaps;
	/** Only the ones that were changed. See ScrapKeys. */
	UPROPERTY() TMap<FName, FKey> Keys;

private:
	int64 LastRunId = 0;
};
