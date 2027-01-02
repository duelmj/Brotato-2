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
		// A crash or a power cut while saving can leave a broken file, so there is a copy from the last time the game was started.
		const FString Copy = SlotName() + TEXT("Backup");
		UScrapSave* Save = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
		if (Save)
			UGameplayStatics::SaveGameToSlot(Save, Copy, 0);
		else if (UGameplayStatics::DoesSaveGameExist(SlotName(), 0))
			Save = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(Copy, 0));
		if (!Save)
		{
			Save = NewObject<UScrapSave>();
			Save->ResetSettings();
		}
		if (Save->Version < 2)
		{
			// Lifetime stats are newer than the records, so start them from what the records know.
			Save->Version = 2;
			for (const TPair<FString, FScrapRecord>& R : Save->Records)
			{
				TMap<FName, double> Known;
				Known.Add("BestLevel", R.Value.HighestLevel);
				Known.Add("BestRound", R.Value.BestRound);
				Known.Add(R.Key.StartsWith(TEXT("Never")) ? "BestNever" : "BestEndless", R.Value.Longest);
				Save->AddTally(Known);
				for (const TPair<FName, int32>& W : R.Value.RoundBy) Save->Totals.FindOrAdd(FName(TEXT("As:") + W.Key.ToString())) += 1.0;
			}
		}
		if (Save->Version < 3)
		{
			Save->Version = 3;
			Save->bStartFirstPerson = false;
		} // overhead became the normal view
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
	bStartFirstPerson = false;
	bAutoFire = true;
	StickSpeed = 1.f;
	bCameraShake = true;
	EffectsVolume = 0.8f;
	MusicVolume = 0.6f;
	bEffects = bMusic = true;
}

// Only the loaded save may be written, so tests can use throwaway ones.
void UScrapSave::Store()
{
	if (IsRooted()) UGameplayStatics::SaveGameToSlot(this, SlotName(), 0);
}

FName UScrapSave::LevelKey(FName RunDifficulty, FName Map)
{
	const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps;
	return Map.IsNone() || Maps.IsEmpty() || Map == Maps[0].Id ? RunDifficulty : FName(RunDifficulty.ToString() + TEXT("@") + Map.ToString());
}

FString UScrapSave::RecordKey(EScrapMode RunMode, FName RunDifficulty, bool bFirstPerson)
{
	return FString::Printf(TEXT("%s|%s|%s"), RunMode == EScrapMode::Rounds ? TEXT("Rounds") : TEXT("NeverEnding"), *RunDifficulty.ToString(),
		bFirstPerson ? TEXT("First") : TEXT("Overhead"));
}

void UScrapSave::AddTally(const TMap<FName, double>& Tally)
{
	for (const TPair<FName, double>& T : Tally)
	{
		if (T.Value <= 0.0) continue;
		double& V = Totals.FindOrAdd(T.Key);
		V = T.Key.ToString().StartsWith(TEXT("Best")) ? FMath::Max(V, T.Value) : V + T.Value;
	}
}

int32 UScrapSave::CountKinds(const TCHAR* Prefix) const
{
	int32 Kinds = 0;
	for (const TPair<FName, double>& T : Totals)
		if (T.Key.ToString().StartsWith(Prefix)) ++Kinds;
	return Kinds;
}

FString UScrapSave::Favourite(const TCHAR* Prefix, double* OutCount) const
{
	FString Name;
	double Most = 0.0;
	for (const TPair<FName, double>& T : Totals)
		if (T.Value > Most && T.Key.ToString().StartsWith(Prefix))
		{
			Most = T.Value;
			Name = T.Key.ToString().RightChop(FCString::Strlen(Prefix));
		}
	if (OutCount) *OutCount = Most;
	return Name;
}

double UScrapSave::Progress(FName Key) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FString Name = Key.ToString();
	if (Name.StartsWith(TEXT("WinsAt:")))
	{
		// On any map, unless one is named: "WinsAt:Rust@Hellforge".
		const FName Level(Name.RightChop(7));
		if (Name.Contains(TEXT("@"))) return GetRecord(EScrapMode::Rounds, Level).Wins;
		int32 Sum = 0;
		for (const FScrapMapDef& M : B.Maps) Sum += GetRecord(EScrapMode::Rounds, LevelKey(Level, M.Id)).Wins;
		return Sum;
	}
	if (Name.StartsWith(TEXT("WinsOn:")))
	{
		int32 Sum = 0;
		for (const FScrapLevelDef& L : B.DifficultyLevels) Sum += GetRecord(EScrapMode::Rounds, LevelKey(L.Id, FName(Name.RightChop(7)))).Wins;
		return Sum;
	}
	if (Name == TEXT("MapsWon"))
	{
		int32 Won = 0;
		for (const FScrapMapDef& M : B.Maps) Won += Progress(FName(TEXT("WinsOn:") + M.Id.ToString())) > 0.0;
		return Won;
	}
	if (Name == TEXT("Found:Items")) return CountKinds(TEXT("Item:"));
	if (Name == TEXT("Found:Weapons")) return CountKinds(TEXT("Gun:"));
	if (Name == TEXT("Found:Enemies")) return CountKinds(TEXT("Kill:"));
	if (Name == TEXT("Runs"))
	{
		double Runs = 0.0;
		for (const TPair<FString, FScrapRecord>& R : Records) Runs += R.Value.Runs;
		return Runs;
	}
	if (Name == TEXT("Wins") || Name == TEXT("Badges") || Name == TEXT("Clankers"))
	{
		int32 Won = 0, Badges = 0;
		TSet<FName> Who;
		for (const FScrapMapDef& M : B.Maps)
			for (const FScrapLevelDef& L : B.DifficultyLevels)
			{
				const FScrapRecord R = GetRecord(EScrapMode::Rounds, LevelKey(L.Id, M.Id));
				Won += R.Wins;
				for (const TPair<FName, int32>& W : R.WinsBy)
					if (W.Value > 0)
					{
						++Badges;
						Who.Add(W.Key);
					}
			}
		return Name == TEXT("Wins") ? Won : Name == TEXT("Badges") ? Badges : Who.Num();
	}
	return GetTotal(Key);
}

int32 UScrapSave::NumCompleted() const
{
	int32 Done = 0;
	for (const FScrapAchievementDef& A : UScrapBalance::Get().Achievements)
		if (IsCompleted(A.Id)) ++Done;
	return Done;
}

/** Wins and badges are put together from every record, which is slow, and they only change when a run ends. */
static bool NeedsRecords(FName Key)
{
	const FString Name = Key.ToString();
	return Name.StartsWith(TEXT("Wins")) || Name == TEXT("MapsWon") || Name == TEXT("Badges") || Name == TEXT("Clankers") || Name == TEXT("Runs");
}

/** Without bRecords it skips those, which is quick enough for the middle of a fight. */
TArray<FName> UScrapSave::CheckAchievements(bool bRecords)
{
	TArray<FName> New;
	for (const FScrapAchievementDef& A : UScrapBalance::Get().Achievements)
	{
		if (IsCompleted(A.Id) || (!bRecords && NeedsRecords(A.Key)) || Progress(A.Key) < A.Target) continue;
		Completed.Add(A.Id, FDateTime::UtcNow().ToUnixTimestamp());
		New.Add(A.Id);
	}
	return New;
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
	for (const TPair<FName, int32>& P : O.RoundBy)
	{
		int32& V = All.RoundBy.FindOrAdd(P.Key);
		V = FMath::Max(V, P.Value);
	}
	for (const TPair<FName, int32>& P : O.WinsBy) All.WinsBy.FindOrAdd(P.Key) += P.Value;
	for (const TPair<FName, float>& P : O.LongestBy)
	{
		float& V = All.LongestBy.FindOrAdd(P.Key);
		V = FMath::Max(V, P.Value);
	}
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
		for (const TPair<FName, int32>& P : Wins)
		{
			int32& V = All.WinsBy.FindOrAdd(P.Key);
			V = FMath::Max(V, P.Value);
			Sum += P.Value;
		}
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
