#pragma once

#include "CoreMinimal.h"
#include "ScrapTypes.h"

class AScrapGameMode;
class UScrapRun;

/**
 * Writes down how each run was played, so it can be looked at later with Tools/PlayLog.py. One small file per run in
 * Saved/PlayLog, one JSON object per line. It only watches. Lines are kept in memory during a fight and saved when the phase changes.
 */
class FScrapJournal
{
public:
	/** Starts a file for a new run. */
	void Begin(const AScrapGameMode& Game, bool bWatched);
	bool IsOpen() const { return !File.IsEmpty(); }
	/** Adds one line. Fields is the inside of a JSON object. */
	void Note(const TCHAR* Event, const FString& Fields = FString());
	void PhaseChanged(const AScrapGameMode& Game);
	/** Called every frame of a fight. */
	void Tick(const AScrapGameMode& Game, float Dt);
	void Hit(const AScrapGameMode& Game, FName Source, float Damage, float Distance);
	/** Things the run counted since the last call. */
	void Tally(const TMap<FName, double>& Counted);
	/** The player left. A run that already ended was closed by its last phase. */
	void Close(const AScrapGameMode& Game);

	static FString Folder();
	const FString& GetFile() const { return File; }
	/** Seconds this has taken since the game started, to prove it is cheap. */
	double Cost = 0.0;
	int32 Ticks = 0; // frames of fighting it was spread over

private:
	void Save();
	void Build(const AScrapGameMode& Game);
	void RoundEnd(const AScrapGameMode& Game, const TCHAR* How);

	FString File, Lines;
	double Started = 0.0;
	bool bFighting = false, bEnded = false, bSkipFrame = false;
	float SampleIn = 0.f, FightTime = 0.f, LowestHP = 1.f, FrameSum = 0.f, WorstFrame = 0.f;
	int32 Frames = 0, SlowFrames = 0, MostEnemies = 0;
	TMap<FName, double> Counted;
	TMap<FName, float> HurtBefore;
	float DealtBefore = 0.f;
	int32 KillsBefore = 0, EarnedBefore = 0;
};
