#include "ScrapSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapBalance.h"

FString UScrapSave::SlotName()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) return TEXT("Scrapheart");
	FString Name;
	FParse::Value(FCommandLine::Get(), TEXT("ScrapBotSlot="), Name);
	return TEXT("ScrapheartBot") + Name;
}

UScrapSave& UScrapSave::Get()
{
	static TWeakObjectPtr<UScrapSave> Loaded;
	if (!Loaded.IsValid())
	{
		UScrapSave* Save = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
		if (!Save)
		{
			Save = NewObject<UScrapSave>();
			Save->ResetSettings();
		}
		if (Save->Version < 1) { Save->Version = 1; Save->bStartFirstPerson = true; }
		Save->AddToRoot();
		Loaded = Save;
	}
	return *Loaded;
}

void UScrapSave::ResetSettings()
{
	const UScrapBalance& B = UScrapBalance::Get();
	MouseSensitivity = B.MouseSensitivity;
	FieldOfView = B.FirstPersonFOV;
	RenderHeight = B.TargetRenderHeight;
	bFullscreen = true;
	bInvertY = false;
	bDamageNumbers = true;
	bStartFirstPerson = true;
	bAutoFire = true;
	StickSpeed = 1.f;
	bCameraShake = true;
	EffectsVolume = 0.8f;
	MusicVolume = 0.6f;
}

// Only the loaded save may be written, so tests can use throwaway ones.
void UScrapSave::Store() { if (IsRooted()) UGameplayStatics::SaveGameToSlot(this, SlotName(), 0); }

FString UScrapSave::RecordKey(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson)
{
	return FString::Printf(TEXT("%s|%s|%s"), RunMode == EScrapMode::Rounds ? TEXT("Rounds") : TEXT("NeverEnding"), *RunDifficulty.ToString(), bFirstPerson ? TEXT("First") : TEXT("Overhead"));
}

FScrapRecord UScrapSave::GetRecord(EScrapMode RunMode, FName RunDifficulty) const
{
	FScrapRecord All = GetRecord(RunMode, RunDifficulty, true);
	const FScrapRecord O = GetRecord(RunMode, RunDifficulty, false);
	All.Runs += O.Runs;
	All.Wins += O.Wins;
	All.BestRound = FMath::Max(All.BestRound, O.BestRound);
	All.Longest = FMath::Max(All.Longest, O.Longest);
	All.HighScore = FMath::Max(All.HighScore, O.HighScore);
	All.MostKills = FMath::Max(All.MostKills, O.MostKills);
	All.HighestLevel = FMath::Max(All.HighestLevel, O.HighestLevel);
	All.MostDamage = FMath::Max(All.MostDamage, O.MostDamage);
	for (const TPair<FName, int32>& P : O.RoundBy) { int32& V = All.RoundBy.FindOrAdd(P.Key); V = FMath::Max(V, P.Value); }
	for (const TPair<FName, int32>& P : O.WinsBy) All.WinsBy.FindOrAdd(P.Key) += P.Value;
	for (const TPair<FName, float>& P : O.LongestBy) { float& V = All.LongestBy.FindOrAdd(P.Key); V = FMath::Max(V, P.Value); }
	if (RunMode == EScrapMode::Rounds && RunDifficulty == "Normal")
	{
		// Older saves only have these.
		for (const TPair<FName, int32>& P : BestRound)
		{
			int32& V = All.RoundBy.FindOrAdd(P.Key);
			V = FMath::Max(V, P.Value);
			All.BestRound = FMath::Max(All.BestRound, P.Value);
		}
		int32 Sum = 0;
		for (const TPair<FName, int32>& P : Wins) { int32& V = All.WinsBy.FindOrAdd(P.Key); V = FMath::Max(V, P.Value); Sum += P.Value; }
		All.Wins = FMath::Max(All.Wins, Sum);
	}
	All.Top.Append(O.Top);
	All.Top.StableSort([](const FScrapBestRun& A, const FScrapBestRun& B) { return A.Score > B.Score; });
	if (All.Top.Num() > 5) All.Top.SetNum(5);
	return All;
}

/** A run that goes on after a win is recorded twice, and the second time only improves on the first. */
bool UScrapSave::RecordRun(EScrapMode RunMode, bool bFirstPerson, const FScrapBestRun& Run, FName RunDifficulty)
{
	const int32 BestBefore = GetRecord(RunMode, RunDifficulty).RoundBy.FindRef(Run.Character);
	FScrapRecord& R = Records.FindOrAdd(RecordKey(RunMode, RunDifficulty, bFirstPerson));
	const FScrapBestRun* Before = R.Top.FindByPredicate([&Run](const FScrapBestRun& T) { return T.RunId == Run.RunId; });
	const bool bAgain = LastRunId == Run.RunId;
	const bool bWonNow = Run.bWon && !bAgain;
	LastRunId = Run.RunId;
	if (Before) R.Top.RemoveAt(static_cast<int32>(Before - R.Top.GetData()));

	bool bBetter = Run.Time > 0.f && Run.Time > R.Longest;
	if (RunMode == EScrapMode::Rounds)
	{
		bBetter |= Run.Round > BestBefore;
		if (RunDifficulty == "Normal") // these two are older than the difficulties
		{
			int32& Best = BestRound.FindOrAdd(Run.Character);
			Best = FMath::Max(Best, Run.Round);
			if (bWonNow) Wins.FindOrAdd(Run.Character)++;
		}
		R.BestRound = FMath::Max(R.BestRound, Run.Round);
	}
	else
	{
		float& Best = LongestBy.FindOrAdd(Run.Character);
		Best = FMath::Max(Best, Run.Time);
	}
	if (!bAgain) ++R.Runs;
	if (bWonNow) ++R.Wins;
	R.Longest = FMath::Max(R.Longest, Run.Time);
	int32& RoundOf = R.RoundBy.FindOrAdd(Run.Character);
	RoundOf = FMath::Max(RoundOf, Run.Round);
	if (bWonNow) R.WinsBy.FindOrAdd(Run.Character)++;
	float& TimeOf = R.LongestBy.FindOrAdd(Run.Character);
	TimeOf = FMath::Max(TimeOf, Run.Time);
	R.HighScore = FMath::Max(R.HighScore, Run.Score);
	R.MostKills = FMath::Max(R.MostKills, Run.Kills);
	R.HighestLevel = FMath::Max(R.HighestLevel, Run.Level);
	R.MostDamage = FMath::Max(R.MostDamage, Run.Damage);
	R.Top.Add(Run);
	R.Top.StableSort([](const FScrapBestRun& A, const FScrapBestRun& B) { return A.Score > B.Score; });
	if (R.Top.Num() > 5) R.Top.SetNum(5);
	Store();
	return bBetter;
}
