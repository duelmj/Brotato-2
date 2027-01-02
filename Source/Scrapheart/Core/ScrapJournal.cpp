#include "ScrapJournal.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"

namespace
{
	struct FCostTimer
	{
		double& Sum;
		double From = FPlatformTime::Seconds();
		~FCostTimer() { Sum += FPlatformTime::Seconds() - From; }
	};

	template <typename T> FString JsonMap(const TMap<FName, T>& Map)
	{
		FString Out;
		for (const TPair<FName, T>& P : Map)
			Out += FString::Printf(TEXT("%s\"%s\":%.1f"), Out.IsEmpty() ? TEXT("") : TEXT(","), *P.Key.ToString(), static_cast<double>(P.Value));
		return TEXT("{") + Out + TEXT("}");
	}
}

/** Evil clankers within a few steps, which says how crowded the player is. */
static int32 CountNear(const AScrapGameMode& Game)
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(&Game, 0);
	const AScrapSwarm* Swarm = Game.GetSwarm();
	int32 Near = 0;
	if (P && Swarm)
		for (const FScrapEnemy& E : Swarm->GetEnemies()) Near += !Swarm->IsProp(E) && FVector::Dist2D(E.Pos, P->GetActorLocation()) < 480.f;
	return Near;
}

FString FScrapJournal::Folder()
{
	// Test bots keep theirs apart from the player's.
	return FPaths::ProjectSavedDir() / (FParse::Param(FCommandLine::Get(), TEXT("ScrapBot")) ? TEXT("PlayLogBot") : TEXT("PlayLog"));
}

void FScrapJournal::Begin(const AScrapGameMode& Game, bool bWatched)
{
	File.Reset();
	Lines.Reset();
	if (FString Queue; FParse::Value(FCommandLine::Get(), TEXT("ScrapBotQueue="), Queue)) return; // hundreds of balance runs
	const UScrapRun& Run = *Game.GetRun();
	const UScrapSave& Save = UScrapSave::Get();
	const FDateTime Now = FDateTime::Now();
	FString Slot;
	FParse::Value(FCommandLine::Get(), TEXT("ScrapBotSlot="), Slot);
	// The newest thousand are plenty, and the names sort by date.
	TArray<FString> Old;
	IFileManager::Get().FindFiles(Old, *(Folder() / TEXT("*.jsonl")), true, false);
	Old.Sort();
	for (int32 i = 0; i <= Old.Num() - 1000; ++i) IFileManager::Get().Delete(*(Folder() / Old[i]));
	File = Folder() /
		FString::Printf(TEXT("%s_%s%s.jsonl"), *Now.ToString(TEXT("%Y%m%d-%H%M%S-%s")), *Run.CharacterId.ToString(),
			Slot.IsEmpty() ? TEXT("") : *(TEXT("_") + Slot));
	Started = FPlatformTime::Seconds();
	bFighting = bEnded = false;
	Counted.Reset();
	HurtBefore.Reset();
	Note(TEXT("start"),
		FString::Printf(
			TEXT(
				"\"v\":1,\"version\":\"%s\",\"date\":\"%s\",\"who\":\"%s\",\"mode\":\"%s\",\"level\":\"%s\",\"levelIndex\":%d,\"map\":\"%s\",\"view\":\"%s\",\"watched\":%s,\"autofire\":%s"),
			*UScrapBalance::GetVersion(), *Now.ToString(TEXT("%Y-%m-%d %H:%M:%S")), *Run.CharacterId.ToString(),
			Game.GetMode() == EScrapMode::NeverEnding ? TEXT("never") : TEXT("rounds"), *Game.GetLevel().Id.ToString(), Game.GetLevelIndex() + 1,
			*Game.GetMap().Id.ToString(), Save.bStartFirstPerson ? TEXT("first") : TEXT("top"), bWatched ? TEXT("true") : TEXT("false"),
			Save.bAutoFire ? TEXT("true") : TEXT("false")));
}

void FScrapJournal::Note(const TCHAR* Event, const FString& Fields)
{
	if (!IsOpen()) return;
	Lines += FString::Printf(
		TEXT("{\"t\":%.2f,\"e\":\"%s\"%s%s}\n"), FPlatformTime::Seconds() - Started, Event, Fields.IsEmpty() ? TEXT("") : TEXT(","), *Fields);
}

void FScrapJournal::Save()
{
	if (!IsOpen() || Lines.IsEmpty()) return;
	FFileHelper::SaveStringToFile(Lines, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	Lines.Reset();
}

/** Everything owned and every stat, so any moment of a run can be compared with another. */
void FScrapJournal::Build(const AScrapGameMode& Game)
{
	const UScrapRun& Run = *Game.GetRun();
	FString Guns, Stats;
	for (const FScrapOwnedWeapon& W : Run.Weapons)
		Guns += FString::Printf(TEXT("%s[\"%s\",%d]"), Guns.IsEmpty() ? TEXT("") : TEXT(","), *W.Id.ToString(), W.Tier);
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i)
		if (const float V = Run.GetStat(static_cast<EScrapStat>(i)); V != 0.f)
			Stats +=
				FString::Printf(TEXT("%s\"%s\":%.1f"), Stats.IsEmpty() ? TEXT("") : TEXT(","), *StaticEnum<EScrapStat>()->GetNameStringByValue(i), V);
	Note(TEXT("build"),
		FString::Printf(TEXT("\"round\":%d,\"level\":%d,\"bolts\":%d,\"weapons\":[%s],\"items\":%s,\"special\":\"%s\",\"stats\":{%s}"),
			Game.GetRound(), Run.Level, Run.Bolts, *Guns, *JsonMap(Run.Items), *Run.Special.ToString(), *Stats));
}

void FScrapJournal::RoundEnd(const AScrapGameMode& Game, const TCHAR* How)
{
	if (!bFighting) return;
	bFighting = false;
	const UScrapRun& Run = *Game.GetRun();
	LowestHP = FMath::Min(LowestHP, Run.HP / Run.GetMaxHP()); // the last hit ends the fight before the next frame
	FString Guns;
	for (const FScrapOwnedWeapon& W : Run.Weapons)
		Guns += FString::Printf(
			TEXT("%s[\"%s\",%d,%.0f,%d]"), Guns.IsEmpty() ? TEXT("") : TEXT(","), *W.Id.ToString(), W.Tier, W.RoundDamage, W.RoundKills);
	TMap<FName, float> Hurt;
	for (const TPair<FName, float>& H : Game.HurtBy)
		if (const float Part = H.Value - HurtBefore.FindRef(H.Key); Part > 0.f) Hurt.Add(H.Key, Part);
	const AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(&Game, 0));
	Note(TEXT("round_end"),
		FString::Printf(
			TEXT(
				"\"round\":%d,\"how\":\"%s\",\"seconds\":%.1f,\"endless\":%.1f,\"hp\":%.1f,\"maxhp\":%.0f,\"lowest\":%.3f,\"hits\":%d,\"hurt\":%s,\"dealt\":%.0f,\"kills\":%d,\"earned\":%d,\"left\":%d,\"harvested\":%d,\"weapons\":[%s],\"other\":[%.0f,%d],\"most_enemies\":%d,\"frame_ms\":%.1f,\"worst_ms\":%.0f,\"slow_frames\":%d,\"pad\":%s,\"count\":%s"),
			Game.GetRound(), How, FightTime, Game.GetEndlessTime(), Run.HP, Run.GetMaxHP(), LowestHP, Run.RoundHits, *JsonMap(Hurt),
			Run.DamageDealt - DealtBefore, Run.Kills - KillsBefore, Run.BoltsEarned - EarnedBefore, Game.GetHarvestLeft(), Game.GetHarvested(), *Guns,
			Run.OtherDamage, Run.OtherKills, MostEnemies, Frames ? FrameSum / Frames * 1000.f : 0.f, WorstFrame * 1000.f, SlowFrames,
			PC && PC->IsUsingPad() ? TEXT("true") : TEXT("false"), *JsonMap(Counted)));
}

void FScrapJournal::PhaseChanged(const AScrapGameMode& Game)
{
	if (!IsOpen()) return;
	const FCostTimer Timer{ Cost };
	const UScrapRun& Run = *Game.GetRun();
	switch (Game.GetPhase())
	{
	case EScrapPhase::Combat:
		RoundEnd(Game, TEXT("restarted"));
		Build(Game);
		Note(TEXT("round"),
			FString::Printf(TEXT("\"round\":%d,\"endless\":%s,\"counts\":%s"), Game.GetRound(), Game.IsEndless() ? TEXT("true") : TEXT("false"),
				Game.CountsForStats() ? TEXT("true") : TEXT("false")));
		bFighting = bSkipFrame = true;
		bEnded = false;
		SampleIn = FightTime = FrameSum = WorstFrame = 0.f;
		LowestHP = 1.f;
		Frames = SlowFrames = MostEnemies = 0;
		Counted.Reset();
		HurtBefore = Game.HurtBy;
		DealtBefore = Run.DamageDealt;
		KillsBefore = Run.Kills;
		EarnedBefore = Run.BoltsEarned;
		break;
	case EScrapPhase::RoundClear: RoundEnd(Game, TEXT("survived")); break;
	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
	{
		const bool bWon = Game.GetPhase() == EScrapPhase::Victory;
		RoundEnd(Game, bWon ? TEXT("survived") : TEXT("died"));
		Build(Game);
		Note(TEXT("end"),
			FString::Printf(
				TEXT(
					"\"result\":\"%s\",\"round\":%d,\"by\":\"%s\",\"boss_killed\":%s,\"score\":%d,\"kills\":%d,\"dealt\":%.0f,\"earned\":%d,\"counts\":%s"),
				bWon ? TEXT("won") : TEXT("died"), Game.GetRound(), bWon ? TEXT("") : *Game.GetKilledBy().Replace(TEXT("\""), TEXT("'")),
				Game.WasBossKilled() ? TEXT("true") : TEXT("false"), Game.GetScore(), Run.Kills, Run.DamageDealt, Run.BoltsEarned,
				Game.CountsForStats() ? TEXT("true") : TEXT("false")));
		bEnded = true;
		break;
	}
	default: break;
	}
	Save();
}

void FScrapJournal::Tick(const AScrapGameMode& Game, float Dt)
{
	if (!IsOpen() || !bFighting) return;
	const FCostTimer Timer{ Cost };
	const UScrapRun& Run = *Game.GetRun();
	++Ticks;
	FightTime += Dt;
	LowestHP = FMath::Min(LowestHP, Run.HP / Run.GetMaxHP());
	// Real time, not game time. The first frame of a fight includes the loading before it.
	if (const float Real = FApp::GetDeltaTime(); !bSkipFrame)
	{
		++Frames;
		FrameSum += Real;
		WorstFrame = FMath::Max(WorstFrame, Real);
		if (Real > 0.05f) ++SlowFrames;
	}
	bSkipFrame = false;
	if ((SampleIn -= Dt) > 0.f) return;
	SampleIn = FMath::Max(0.f, SampleIn + 1.f); // keeps to one a second when frames are long
	const APawn* P = UGameplayStatics::GetPlayerPawn(&Game, 0);
	const FVector At = P ? P->GetActorLocation() : FVector::ZeroVector;
	const int32 Enemies = Game.GetSwarm()->NumThreats();
	MostEnemies = FMath::Max(MostEnemies, Enemies);
	float Boss = -1.f;
	if (const FScrapEnemyDef* B = Game.IsBossRound() ? Game.GetBoss() : nullptr)
	{
		const int32 Type = UScrapBalance::Get().FindEnemyIndex(B->Id);
		for (const FScrapEnemy& E : Game.GetSwarm()->GetEnemies())
			if (E.Type == Type) Boss = FMath::Max(Boss, E.HP / E.MaxHP);
	}
	// Short, as there is one a second.
	Note(TEXT("s"),
		FString::Printf(TEXT("\"f\":%.1f,\"hp\":%.0f,\"x\":%.0f,\"y\":%.0f,\"n\":%d,\"near\":%d,\"still\":%d%s"), FightTime, Run.HP, At.X, At.Y,
			Enemies, CountNear(Game), Run.bStandingStill ? 1 : 0, Boss >= 0.f ? *FString::Printf(TEXT(",\"boss\":%.2f"), Boss) : TEXT("")));
}

void FScrapJournal::Hit(const AScrapGameMode& Game, FName Source, float Damage, float Distance)
{
	if (!IsOpen()) return;
	const FCostTimer Timer{ Cost };
	Note(TEXT("hit"),
		FString::Printf(TEXT("\"f\":%.1f,\"by\":\"%s\",\"d\":%.0f,\"hp\":%.0f,\"from\":%.0f,\"near\":%d"), FightTime, *Source.ToString(), Damage,
			Game.GetRun()->HP, Distance, CountNear(Game)));
}

void FScrapJournal::Tally(const TMap<FName, double>& New)
{
	if (!IsOpen()) return;
	const FCostTimer Timer{ Cost };
	for (const TPair<FName, double>& C : New)
		if (!C.Key.ToString().StartsWith(TEXT("Best"))) Counted.FindOrAdd(C.Key) += C.Value;
}

void FScrapJournal::Close(const AScrapGameMode& Game)
{
	if (!IsOpen()) return;
	if (!bEnded)
	{
		RoundEnd(Game, TEXT("quit"));
		Build(Game);
		Note(TEXT("end"),
			FString::Printf(
				TEXT("\"result\":\"quit\",\"round\":%d,\"counts\":%s"), Game.GetRound(), Game.CountsForStats() ? TEXT("true") : TEXT("false")));
	}
	Save();
	File.Reset();
}
