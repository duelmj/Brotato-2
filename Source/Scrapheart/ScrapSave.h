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
	static FString RecordKey(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson);
	FScrapRecord GetRecord(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson) const { return Records.FindRef(RecordKey(RunMode, RunDifficulty, bFirstPerson)); }
	/** One view, or both views together, which also covers runs from before records were kept apart. */
	FScrapRecord GetRecord(EScrapMode RunMode, FName RunDifficulty) const;
	void ResetSettings();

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
	UPROPERTY() FName LastCharacter;
	UPROPERTY() TMap<FName, int32> BestRound;
	UPROPERTY() TMap<FName, int32> Wins;
	/** Never ending mode, in seconds. */
	UPROPERTY() TMap<FName, float> LongestBy;
	UPROPERTY() TMap<FString, FScrapRecord> Records;
	UPROPERTY() EScrapMode Mode = EScrapMode::Rounds;
	/** There is only one for now. */
	/** The level picked for the 20 round mode. */
	UPROPERTY() FName PickedDifficulty = "Normal";
	/** Only the ones that were changed. See ScrapKeys. */
	UPROPERTY() TMap<FName, FKey> Keys;

private:
	int64 LastRunId = 0;
};
