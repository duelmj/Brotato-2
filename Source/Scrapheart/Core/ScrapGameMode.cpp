#include "ScrapGameMode.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapArena.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapBot.h"
#include "ScrapController.h"
#include "Scrapheart.h"
#include "ScrapPilot.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "ScrapUpdate.h"

AScrapGameMode::AScrapGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AScrapPlayer::StaticClass();
	PlayerControllerClass = AScrapController::StaticClass();
}

void AScrapGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	for (const FString& Problem : UScrapBalance::Get().Validate()) UE_LOG(LogScrap, Error, TEXT("Balance: %s"), *Problem);
	Run = NewObject<UScrapRun>(this);
	Run->OnNote = [this](const TCHAR* What, const FString& Fields) { Journal.Note(What, Fields); };
	RunMap = UScrapBalance::Get().FindMapIndex(UScrapSave::Get().PickedMap);
	Run->MapId = GetMap().Id;
	Run->StartRun(FMath::Rand(), UScrapSave::Get().LastCharacter);
	Arena = GetWorld()->SpawnActor<AScrapArena>();
	FitArena();
	Swarm = GetWorld()->SpawnActor<AScrapSwarm>();
	Swarm->SetTheme(GetMap().Prefix);
	Audio = GetWorld()->SpawnActor<AScrapAudio>();
}

void AScrapGameMode::BeginPlay()
{
	Super::BeginPlay();
	ScrapUpdate::Check();
	SetPhase(EScrapPhase::MainMenu);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) GetWorld()->SpawnActor<AScrapBot>();
#endif
}

void AScrapGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	RecordAbandoned();
	if (Run)
	{
		Bank(true);
		Journal.Close(*this);
	}
	Super::EndPlay(Reason);
}

APawn* AScrapGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<APawn>(DefaultPawnClass, FVector(0, 0, 90), FRotator::ZeroRotator, P);
}

int32 AScrapGameMode::GetRoundCount() const { return UScrapBalance::Get().Rounds.Num(); }
AScrapPlayer* AScrapGameMode::GetScrapPlayer() const { return Cast<AScrapPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)); }

void AScrapGameMode::SetPhase(EScrapPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.f;
	Bank(true);
	Journal.PhaseChanged(*this);
	UE_LOG(LogScrap, Display, TEXT("Phase: %s (round %d, HP %.0f, bolts %d)"), *UEnum::GetValueAsString(Phase), Round, Run->HP, Run->Bolts);
	if (AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0))) PC->OnPhaseChanged();
	if (Audio) Audio->OnPhaseChanged(Phase, IsBossRound());
}

void AScrapGameMode::PreviewCharacter(FName Character)
{
	if (Phase == EScrapPhase::MainMenu) Run->StartRun(FMath::Rand(), Character);
}

void AScrapGameMode::StartRun(FName Character)
{
	RecordAbandoned();
	Bank(false);
	Journal.Close(*this);
	KilledBy.Reset();
	HurtBy.Reset();
	bNewBadge = false;
	UScrapSave& Save = UScrapSave::Get();
	Mode = Save.Mode;
	RunMap = UScrapBalance::Get().FindMapIndex(Save.PickedMap);
	Run->MapId = GetMap().Id;
	RunLevel = Mode == EScrapMode::Rounds ? UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) : 0;
	bEndless = bWonRun = false;
	EndlessTime = 0.f;
	RunId = FDateTime::UtcNow().GetTicks();
	if (Character.IsNone()) Character = Save.LastCharacter;
	Run->StartRun(AScrapBot::NextSeed ? AScrapBot::NextSeed : static_cast<int32>(FDateTime::UtcNow().GetTicks() & 0x7fffffff), Character);
	FitArena();
	if (Save.LastCharacter != Run->CharacterId)
	{
		Save.LastCharacter = Run->CharacterId;
		Save.Store();
	}
	bNewBest = false;
	WatchSkill = NextPilot;
	if (WatchSkill == 0) WatchSpeed = 1.f; // your own runs always start at normal speed
	if (WatchSkill > 0 && !Pilot) Pilot = GetWorld()->SpawnActor<AScrapPilot>();
	if (Pilot) Pilot->Begin(WatchSkill);
	ApplyWatchSpeed();
	ClearCheats();
	Journal.Begin(*this, WatchSkill > 0);
	Run->Count("RunsStarted");
	Run->Count(FName(TEXT("As:") + Run->CharacterId.ToString()));
	bRunFirstPerson = Save.bStartFirstPerson;
	if (AScrapPlayer* P = GetScrapPlayer()) P->SetFirstPerson(bRunFirstPerson);
	if (Mode == EScrapMode::Rounds)
	{
		StartRound(1);
		return;
	}

	// Never ending: one big shop first, then no more.
	const UScrapBalance& B = UScrapBalance::Get();
	Round = 1;
	SalvagePaid = 0;
	Swarm->Clear();
	Run->Bolts += B.NeverEndingBolts;
	HonestBolts = Run->Bolts;
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	StartSpecialPick(); // there is no round 10 here, so it comes before the shop
}

float AScrapGameMode::GetThreat() const
{
	if (!bEndless) return Round;
	const UScrapBalance& B = UScrapBalance::Get();
	return Mode == EScrapMode::NeverEnding ? B.NeverEndingStartRound + EndlessTime / B.NeverEndingSecondsPerRound
										   : GetRoundCount() + EndlessTime / B.EndlessSecondsPerRound;
}

const FScrapRoundDef& AScrapGameMode::GetWave() const
{
	return bEndless ? EndlessWave : UScrapBalance::Get().Rounds[FMath::Max(0, Round - 1)];
} // 0 in the shop after losing round 1

int32 AScrapGameMode::GetScore() const
{
	const int32 Cleared = Mode == EScrapMode::NeverEnding ? 0 : bWonRun ? GetRoundCount() : Round - 1;
	return FMath::RoundToInt((Run->Kills * 10 + Cleared * 1000 + FMath::FloorToInt(EndlessTime) * 25) * GetLevel().Score);
}

/** Borrows the normal rounds as it climbs, then keeps going past the last one. */
void AScrapGameMode::UpdateEndlessWave()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const float Threat = GetThreat();
	const int32 Last = GetRoundCount() - 1; // the round before the boss has every enemy in it
	EndlessWave = B.Rounds[FMath::Clamp(FMath::FloorToInt(Threat), 1, Last) - 1];
	EndlessWave.Boss = NAME_None;
	const float Over = FMath::Max(0.f, Threat - Last);
	EndlessWave.SpawnInterval = FMath::Max(0.2f, EndlessWave.SpawnInterval / (1.f + B.EndlessSpawnGrowth * Over));
	EndlessWave.GroupMax += FMath::FloorToInt(Over / 5.f);
	EndlessWave.MaxAlive = FMath::Min(B.EndlessMaxAlive, EndlessWave.MaxAlive + FMath::FloorToInt(Over * 2.f));
	Run->SetFightRound(FMath::FloorToInt(Threat));
}

void AScrapGameMode::StartEndless()
{
	bEndless = true;
	bBossSent = bBossKilled = false;
	EndlessTime = 0.f;
	SpawnTimer = 0.6f;
	EliteIn = UScrapBalance::Get().EndlessEliteSeconds;
	BanditTimes.Reset();
	DataCenterTimes.Reset();
	DataCenterIn = 6.f;
	BoxTimes.Reset();
	BoxesDue = 0;
	BoxIn = UScrapBalance::Get().EnemyBoxEndlessSeconds * 0.5f;
	ElitesLeft = 0;
	PlanMap();
	Swarm->Clear();
	Run->HP = Run->GetMaxHP();
	Run->BeginRound(Round);
	UpdateEndlessWave();
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::Combat);
}

void AScrapGameMode::ContinueToEndless()
{
	if (Phase != EScrapPhase::Victory) return;
	bNewBest = false;
	Run->bNoPauses = true; // straight into the fight, also without the levels of the last round
	Run->PendingLevels = Run->PendingBoxes = 0;
	NextStep();
}

void AScrapGameMode::StartSpecialPick()
{
	Run->RollSpecials();
	SetPhase(EScrapPhase::Special);
}

void AScrapGameMode::PickSpecial(int32 Index)
{
	if (Phase != EScrapPhase::Special || !Run->PickSpecial(Index)) return;
	AScrapAudio::Play(this, "Buy");
	if (Mode == EScrapMode::NeverEnding)
		OpenRoundShop();
	else
		NextStep();
}

void AScrapGameMode::NextStep()
{
	// The special comes first, right after round 10 is won.
	if (!bEndless && Run->Special.IsNone() && Round >= UScrapBalance::Get().SpecialRound && Round < GetRoundCount())
	{
		StartSpecialPick();
		return;
	}
	if (Run->PendingLevels > 0)
	{
		StartLevelUps();
		return;
	}
	if (Run->PendingBoxes > 0 && StartLoot()) return;
	if (bEndless)
	{
		// Straight back into the fight, with a moment to find your feet.
		Phase = EScrapPhase::Combat;
		PhaseTime = FMath::Max(2.f, TimeBeforeLevelUp);
		Run->GiveGrace(GetWorld()->GetTimeSeconds(), 1.f);
		if (AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0))) PC->OnPhaseChanged();
	}
	else if (Round >= GetRoundCount())
		StartEndless();
	else
		OpenRoundShop();
}

bool AScrapGameMode::StartLoot()
{
	if (Phase == EScrapPhase::Combat) TimeBeforeLevelUp = PhaseTime;
	if (!Run->RollLoot(FMath::FloorToInt(GetThreat()))) return false;
	SetPhase(EScrapPhase::Loot);
	return true;
}

void AScrapGameMode::TakeLoot(bool bKeep)
{
	if (Phase != EScrapPhase::Loot || !Run->TakeLoot(bKeep)) return;
	AScrapAudio::Play(this, bKeep ? "Buy" : "Bolt");
	NextStep();
}

float AScrapGameMode::GetArenaHalf() const { return Arena && Arena->GetHalf() > 0.f ? Arena->GetHalf() : UScrapBalance::Get().ArenaHalfSize; }
void AScrapGameMode::FitArena()
{
	if (Arena) Arena->Fit(UScrapBalance::Get().ArenaHalfSize * Run->GetCharacter().ArenaScale, GetMap());
	if (Swarm) Swarm->SetTheme(GetMap().Prefix);
}

const FScrapMapDef& AScrapGameMode::GetMap() const
{
	static const FScrapMapDef Plain;
	const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps;
	return Maps.IsValidIndex(RunMap) ? Maps[RunMap] : Plain;
}

int32 AScrapGameMode::Local(FName Enemy) const { return UScrapBalance::Get().FindLocalEnemy(Enemy, GetMap()); }

void AScrapGameMode::PreviewMap()
{
	if (Phase != EScrapPhase::MainMenu) return;
	RunMap = UScrapBalance::Get().FindMapIndex(UScrapSave::Get().PickedMap);
	Run->MapId = GetMap().Id;
	FitArena();
}

void AScrapGameMode::PlanMap()
{
	const FScrapMapDef& M = GetMap();
	TrapIn = M.TrapSeconds * FMath::FRandRange(0.5f, 0.9f);
	EventIn = M.EventFromRound > 0 && GetThreat() >= M.EventFromRound ? (bEndless ? 20.f : TimeLeft * FMath::FRandRange(0.3f, 0.6f)) : -1.f;
}

/** Traps in the floor, and what falls out of the sky once a round. */
void AScrapGameMode::TickMap(float Dt)
{
	const FScrapMapDef& M = GetMap();
	if (M.Trap != EScrapTrap::None && GetThreat() >= M.TrapFromRound && (TrapIn -= Dt) <= 0.f)
	{
		TrapIn = M.TrapSeconds * FMath::FRandRange(0.8f, 1.25f);
		Swarm->AddTraps(M.Traps + (GetThreat() >= 10.f ? 1 : 0));
	}
	if (EventIn >= 0.f && (EventIn -= Dt) < 0.f)
	{
		if (bEndless) EventIn = 38.f;
		Arena->Erupt();
		if (AScrapPlayer* P = GetScrapPlayer())
		{
			P->AddShake(1.f);
			Swarm->Pop(P->GetActorLocation() + FVector(0, 0, 160), M.EventText, M.Color, 1.9f);
		}
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.8f, 0.6f);
		Swarm->DropScrap((3.5f + 0.5f * GetThreat()) * GetDifficulty().EnemyDamage, M.EventRocks, 1.6f);
	}
}

void AScrapGameMode::PlanDataCenters()
{
	DataCenterTimes.Reset();
	const float Expected = UScrapBalance::Get().DataCentersPerRound * (1.f + Run->GetPerk(EScrapPerk::DataCenters) / 100.f);
	const int32 Count = FMath::Min(14, FMath::FloorToInt(Expected) + (FMath::FRand() < FMath::Frac(Expected) ? 1 : 0));
	// Spread over the round, leaving time to reach the last one.
	for (int32 i = 0; i < Count; ++i) DataCenterTimes.Add(TimeLeft * 0.8f * (i + FMath::FRand()) / Count);
}

/** Boxes come at a time, not by a chance for each kill, so bigger crowds do not pay out more of them. */
void AScrapGameMode::PlanBoxes()
{
	BoxTimes.Reset();
	BoxesDue = 0;
	if (Round >= GetRoundCount()) return; // nobody opens boxes after the last round
	const float Luck = 1.f + FMath::Clamp(Run->GetStat(EScrapStat::Luck), -50.f, 200.f) / 200.f;
	const float Expected = UScrapBalance::Get().EnemyBoxesPerRound * Luck * (1.f + Run->GetPerk(EScrapPerk::Boxes) / 100.f);
	int32 Count = FMath::Min(3, FMath::FloorToInt(Expected) + (FMath::FRand() < FMath::Frac(Expected) ? 1 : 0));
	if (Run->DryRounds > 0) Count = FMath::Max(1, Count);
	++Run->DryRounds;
	for (int32 i = 0; i < Count; ++i) BoxTimes.Add(TimeLeft * (0.2f + 0.6f * (i + FMath::FRand()) / Count));
}

bool AScrapGameMode::TakeBoxDue()
{
	if (BoxesDue <= 0 || Phase != EScrapPhase::Combat) return false;
	--BoxesDue;
	Run->DryRounds = 0;
	return true;
}

void AScrapGameMode::SpawnDataCenter()
{
	if (Swarm->bNoSpawns) return;
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 Type = Local(B.DataCenterEnemy);
	if (Type != INDEX_NONE && Swarm->CountType(Type) < B.DataCentersAtOnce) Swarm->SpawnEnemy(Type, PickSpawnPoint(450.f), GetThreat(), false);
}

void AScrapGameMode::StartLevelUps()
{
	if (Phase == EScrapPhase::Combat) TimeBeforeLevelUp = PhaseTime;
	Run->OpenLevelUps(bEndless || Round >= GetRoundCount());
	SetPhase(EScrapPhase::LevelUp);
}

bool AScrapGameMode::RerollLevelUp() { return Phase == EScrapPhase::LevelUp && Run->TryLevelReroll(bEndless || Round >= GetRoundCount()); }

void AScrapGameMode::PickLevelUp(int32 Index)
{
	if (Phase != EScrapPhase::LevelUp || !Run->PickLevelChoice(Index)) return;
	AScrapAudio::Play(this, "Buy");
	AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	if (Run->PendingLevels > 0)
	{
		Run->RollLevelChoices(bEndless || Round >= GetRoundCount());
		if (PC) PC->OnPhaseChanged();
	}
	else
		NextStep();
}

void AScrapGameMode::OpenRoundShop()
{
	Run->OpenShop(Mode == EScrapMode::NeverEnding ? UScrapBalance::Get().NeverEndingShopRound : Round);
	SetPhase(EScrapPhase::Shop);
}

void AScrapGameMode::RecordAbandoned()
{
	// Never Ending stops for level ups and boxes, and leaving from there counts too.
	if (bEndless && (Phase == EScrapPhase::Combat || Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot)) Record(false);
}

void AScrapGameMode::StartRunAt(int32 FirstRound, FName Character)
{
	UScrapSave::Get().Mode = EScrapMode::Rounds;
	StartRun(Character);
	FirstRound = FMath::Clamp(FirstRound, 1, GetRoundCount());
	for (int32 R = 1; R < FirstRound; ++R)
	{
		Run->EarnBolts(28 + R * 13);
		Run->EndRound();
		if (R == UScrapBalance::Get().SpecialRound)
		{
			Run->RollSpecials();
			Run->PickSpecial(0);
		}
		Run->OpenShop(R);
		AScrapBot::SpendWisely(*Run);
	}
	StartRound(FirstRound);
}

void AScrapGameMode::ClearCheats()
{
	bCheats = bContinued = bRetry = bFreeMoney = bNoDamage = bRapidFire = false;
	HonestBolts = Run->Bolts;
	StatCheats.Reset();
}

void AScrapGameMode::ContinueRun()
{
	if (Phase != EScrapPhase::GameOver || bEndless) return;
	Bank(true);
	bContinued = true;
	Journal.Note(TEXT("continue"));
	bNewBest = false;
	// A lost round brings in nothing, or every try would make the next one easier.
	Run->UndoRound();
	if (bFreeMoney) Run->Bolts = 999999;
	// To the shop first, to spend what was left before the round. It counts as the shop of the round before.
	bRetry = true;
	Harvested = HarvestLeft = SalvagePaid = 0;
	Run->PendingBoxes = 0; // a level played again does not keep its boxes
	Run->HP = Run->GetMaxHP();
	Swarm->Clear();
	--Round;
	NextStep();
}

void AScrapGameMode::JumpToRound(int32 NewRound)
{
	if (bCheats && Phase != EScrapPhase::MainMenu && Mode == EScrapMode::Rounds) StartRound(NewRound);
}

EScrapBuyResult AScrapGameMode::Give(const FScrapOffer& Offer)
{
	return bCheats && Phase != EScrapPhase::MainMenu ? Run->Grant(Offer, true) : EScrapBuyResult::Unavailable;
}

void AScrapGameMode::SetFreeMoney(bool bOn)
{
	if (bFreeMoney == bOn || !bCheats) return;
	bFreeMoney = bOn;
	if (bOn) HonestBolts = Run->Bolts;
	Run->Bolts = bOn ? 999999 : HonestBolts;
}

void AScrapGameMode::SetNoDamage(bool bOn)
{
	if (!bCheats) return;
	bNoDamage = bOn;
	if (bOn) Run->HP = Run->GetMaxHP();
}

void AScrapGameMode::SetLevel(int32 NewLevel)
{
	if (bCheats) Run->SetLevel(NewLevel);
}
void AScrapGameMode::NudgeStat(EScrapStat Stat, int32 Steps)
{
	const bool bPercent = UScrapRun::StatName(Stat).StartsWith(TEXT("%"));
	const float Step = bPercent ? 10.f : Stat == EScrapStat::MaxHP ? 5.f : 1.f;
	SetStat(Stat, Run->GetStat(Stat) + Steps * Step);
}

void AScrapGameMode::SetStat(EScrapStat Stat, float Value)
{
	const bool bPercent = UScrapRun::StatName(Stat).StartsWith(TEXT("%"));
	const float Low = bPercent ? -90.f : Stat == EScrapStat::MaxHP ? 1.f : 0.f;
	const float Now = Run->GetStat(Stat);
	// Items may already have pushed a stat past the limits, so never snap it back.
	const float Change = FMath::Clamp(Value, FMath::Min(Low, Now), FMath::Max(9999.f, Now)) - Now;
	if (Change == 0.f || !bCheats) return;
	StatCheats.FindOrAdd(Stat) += Change;
	Run->AddStat(Stat, Change);
}

void AScrapGameMode::UndoStatCheats()
{
	for (const TPair<EScrapStat, float>& C : StatCheats) Run->AddStat(C.Key, -C.Value);
	StatCheats.Reset();
}

void AScrapGameMode::EnableCheats()
{
	Bank(true); // everything up to now was honest
	bCheats = true;
	Journal.Note(TEXT("cheats"));
}

void AScrapGameMode::Bank(bool bStore)
{
	UScrapSave& Save = UScrapSave::Get();
	if (CountsForStats() && !Run->Tally.IsEmpty()) Save.AddTally(Run->Tally);
	Journal.Tally(Run->Tally);
	Run->Tally.Reset();
	Toasts.Append(Save.CheckAchievements(bStore));
	if (bStore) Save.Store();
}

/** Called when a round has been survived. */
void AScrapGameMode::NoteRound()
{
	Run->Count("Rounds");
	Run->Best("BestRound", Round);
	if (Run->RoundHits == 0) Run->Count("CleanRounds");
	if (Run->HP > 0.f && Run->HP <= 3.f) Run->Count("CloseShaves");
	Run->Best("BestWeapons", Run->Weapons.Num());
	Run->Best("BestChickens", Run->GetPerk(EScrapPerk::Chicken));
	for (const FScrapOwnedWeapon& W : Run->Weapons) Run->Best("BestTier", W.Tier);
	for (const FScrapSetDef& S : UScrapBalance::Get().Sets) Run->Best("BestSet", Run->GetSetCount(S.Id));
	int32 Items = 0;
	for (const TPair<FName, int32>& I : Run->Items) Items += I.Value;
	Run->Best("BestItems", Items);
}

/** Notes how the 20 rounds were won, before the win itself is recorded. */
void AScrapGameMode::NoteWin()
{
	const UScrapBalance& B = UScrapBalance::Get();
	bNewBadge = CountsForStats() && UScrapSave::Get().GetWins(UScrapSave::LevelKey(GetLevel().Id, GetMap().Id), Run->CharacterId) == 0;
	if (!bBossKilled)
		Run->Count("BossOutlasted");
	else if (Run->RoundHits == 0)
		Run->Count("BossClean");
	if (Run->Weapons.Num() <= 2) Run->Count("WinFewWeapons");
	if (Run->SpecialUses == 0) Run->Count("WinNoSpecial");
	if (Run->RunRerolls == 0) Run->Count("WinNoRerolls");
	Run->Count(bRunFirstPerson ? "WinFirstPerson" : "WinOverhead");
	bool bMelee = !Run->Weapons.IsEmpty();
	for (const FScrapOwnedWeapon& O : Run->Weapons)
		if (const FScrapWeaponDef* W = B.FindWeapon(O.Id)) bMelee &= W->IsHand();
	if (bMelee) Run->Count("WinMelee");
}

bool AScrapGameMode::Record(bool bWon)
{
	bWonRun |= bWon;
	if (!CountsForStats()) return false;
	if (bEndless) Run->Best(Mode == EScrapMode::NeverEnding ? "BestNever" : "BestEndless", EndlessTime);
	FScrapBestRun Entry;
	Entry.RunId = RunId;
	Entry.Character = Run->CharacterId;
	Entry.bWon = bWonRun;
	Entry.Round = Round;
	Entry.Time = EndlessTime;
	Entry.Kills = Run->Kills;
	Entry.Level = Run->Level;
	Entry.Damage = Run->DamageDealt;
	Entry.Score = GetScore();
	return UScrapSave::Get().RecordRun(Mode, bRunFirstPerson, Entry, UScrapSave::LevelKey(GetLevel().Id, GetMap().Id));
}

bool AScrapGameMode::IsBossRound() const
{
	const TArray<FScrapRoundDef>& Rounds = UScrapBalance::Get().Rounds;
	return !bEndless && Mode == EScrapMode::Rounds && Rounds.IsValidIndex(Round - 1) && !Rounds[Round - 1].Boss.IsNone();
}

const FScrapEnemyDef* AScrapGameMode::GetBoss() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	int32 Type = Local(GetLevel().Boss);
	if (Type == INDEX_NONE) Type = Local(B.Rounds.Last().Boss);
	return B.Enemies.IsValidIndex(Type) ? &B.Enemies[Type] : nullptr;
}

TArray<const FScrapEnemyDef*> AScrapGameMode::GetBossesOf(int32 InRound) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	TArray<const FScrapEnemyDef*> Out;
	if (Mode != EScrapMode::Rounds || !B.Rounds.IsValidIndex(InRound - 1)) return Out;
	if (!B.Rounds[InRound - 1].Boss.IsNone())
		if (const FScrapEnemyDef* Boss = GetBoss()) Out.Add(Boss);
	for (const FScrapMiniBoss& M : GetLevel().MiniBosses)
		if (const int32 Type = M.Round == InRound ? Local(M.Enemy) : INDEX_NONE; Type != INDEX_NONE) Out.Add(&B.Enemies[Type]);
	return Out;
}

void AScrapGameMode::StartRound(int32 NewRound)
{
	if (NewRound < 1 || NewRound > GetRoundCount()) return;
	Round = NewRound;
	bRetry = bEndless = false;
	EndlessTime = 0.f;
	const FScrapRoundDef& R = UScrapBalance::Get().Rounds[Round - 1];
	TimeLeft = R.Duration;
	SpawnTimer = IsBossRound() ? 6.f : 0.4f;
	const FScrapLevelDef& L = GetLevel();
	ElitesTotal = ElitesLeft = R.Elites + (R.Elites > 0 && Round >= L.ExtraElitesFromRound ? L.ExtraElites : 0);
	MiniBosses.Reset();
	MiniBossesSent = 0;
	for (const FScrapMiniBoss& M : L.MiniBosses)
		if (M.Round == Round) MiniBosses.Add(M.Enemy);
	ScrapfallIn = L.ScrapfallSeconds;
	PlanBandits();
	PlanDataCenters();
	PlanBoxes();
	Harvested = HarvestLeft = 0;
	Run->PendingBoxes = 0; // a level played again does not keep its boxes
	bBossSent = bBossKilled = false;
	PlanMap();
	SalvagePaid = 0;
	LastTick = 0;
	Swarm->Clear();
	Run->HP = Run->GetMaxHP();
	Run->BeginRound(Round);
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::Combat);
}

/** Rare thieves with a sack of bolts. Items can bring more than one a round. */
int32 AScrapGameMode::GetGoalRound() const
{
	if (Mode != EScrapMode::Rounds || bEndless || Phase == EScrapPhase::MainMenu) return 0;
	const bool bBetween = Phase == EScrapPhase::RoundClear || Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot ||
		Phase == EScrapPhase::Special || Phase == EScrapPhase::Shop;
	const int32 Goal = Round + (bBetween ? 1 : 0); // a lost round that is played again has already been taken off
	// Everybody starts round 1 with what their clanker has.
	return Goal >= 2 && Goal <= GetRoundCount() ? Goal : 0;
}

void AScrapGameMode::PlanBandits()
{
	const UScrapBalance& B = UScrapBalance::Get();
	BanditTimes.Reset();
	if (Round < B.BanditFromRound || IsBossRound()) return;
	const float Expected = B.BanditChance * (1.f + Run->GetPerk(EScrapPerk::Bandits) / 100.f);
	const int32 Count = FMath::Min(4, FMath::FloorToInt(Expected) + (FMath::FRand() < FMath::Frac(Expected) ? 1 : 0));
	for (int32 i = 0; i < Count; ++i) BanditTimes.Add(TimeLeft * FMath::FRandRange(0.1f, 0.6f));
}

void AScrapGameMode::ShowForTest(int32 AtRound, EScrapPhase What)
{
	Round = AtRound;
	bBossKilled = true;
	Swarm->Clear();
	SetPhase(What);
}

void AScrapGameMode::LeaveShop()
{
	if (Phase != EScrapPhase::Shop) return;
	if (Mode == EScrapMode::NeverEnding)
		StartEndless();
	else
		StartRound(Round + 1);
}

void AScrapGameMode::CycleWatchSpeed()
{
	SetGameSpeed(WatchSpeed >= 4.f ? 1.f : WatchSpeed * 2.f);
	AScrapAudio::Play(this, "Lock", nullptr, 1.f, 0.8f + 0.2f * WatchSpeed);
}

void AScrapGameMode::SetGameSpeed(float Speed)
{
	WatchSpeed = Speed;
	bSpeedUsed = true;
	Journal.Note(TEXT("speed"), FString::Printf(TEXT("\"x\":%.0f"), Speed));
	ApplyWatchSpeed();
}

void AScrapGameMode::ApplyWatchSpeed(bool bInRun)
{
	// The test bot sets its own speed.
	if (Pilot || bSpeedUsed) UGameplayStatics::SetGlobalTimeDilation(this, bInRun ? WatchSpeed : 1.f);
}

void AScrapGameMode::GoToMainMenu()
{
	RecordAbandoned();
	Bank(false);
	Journal.Close(*this);
	WatchSkill = 0;
	ApplyWatchSpeed(false);
	bEndless = false;
	EndlessTime = 0.f;
	Mode = EScrapMode::Rounds;
	Swarm->Clear();
	Round = 1;
	Run->StartRun(FMath::Rand(), UScrapSave::Get().LastCharacter);
	FitArena();
	ClearCheats();
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::MainMenu);
}

const FScrapLevelDef& AScrapGameMode::GetLevel() const
{
	const TArray<FScrapLevelDef>& All = UScrapBalance::Get().DifficultyLevels;
	static const FScrapLevelDef Plain;
	return All.IsValidIndex(RunLevel) ? All[RunLevel] : Plain;
}

FScrapDifficulty AScrapGameMode::GetDifficulty() const
{
	const AScrapPlayer* P = GetScrapPlayer();
	FScrapDifficulty D = P && P->IsFirstPerson() ? UScrapBalance::Get().FirstPersonDifficulty : UScrapBalance::Get().OverheadDifficulty;
	const FScrapDifficulty& L = GetLevel().Enemies;
	// Harder levels build up, so there is time to buy something first.
	const UScrapBalance& B = UScrapBalance::Get();
	const float Ease = FMath::Lerp(B.DifficultyEaseStart, 1.f, FMath::Clamp((Round - 1.f) / (B.DifficultyFullRound - 1.f), 0.f, 1.f));
	D.EnemyHP *= FMath::Lerp(1.f, L.EnemyHP, Ease);
	D.EnemyDamage *= FMath::Lerp(1.f, L.EnemyDamage, Ease);
	D.EnemySpeed *= FMath::Lerp(1.f, L.EnemySpeed, Ease);
	D.EnemyCount *= FMath::Lerp(1.f, L.EnemyCount, Ease);
	const FScrapDifficulty& M = GetMap().Enemies;
	D.EnemyHP *= M.EnemyHP;
	D.EnemyDamage *= M.EnemyDamage;
	D.EnemySpeed *= M.EnemySpeed;
	D.EnemyCount *= M.EnemyCount;
	return D;
}

void AScrapGameMode::UseSpecial()
{
	const FScrapSpecialDef* S = Run->GetSpecial();
	AScrapPlayer* P = GetScrapPlayer();
	if (Phase != EScrapPhase::Combat || !P || !S) return;
	if (!Run->UseSpecial())
	{
		AScrapAudio::Play(this, "Deny");
		return;
	}
	const FVector Body = P->GetActorLocation();
	AScrapAudio::Play(this, "Revive");
	Swarm->Pop(Body + FVector(0, 0, 130), S->DisplayName.ToUpper(), S->Color, 1.8f);
	if (S->Kind == EScrapSpecial::Bomb)
	{
		const float Limit = GetArenaHalf() - 200.f;
		const FVector At = Body + (P->IsFirstPerson() ? FRotator(0, P->GetControlRotation().Yaw, 0).Vector() * 750.f : FVector::ZeroVector);
		Swarm->DropBomb(FVector(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), 0));
		return;
	}
	Swarm->Shockwave(Body, 700.f, S->Color);
	Swarm->Burst(Body, S->Color, 24, 650.f, 3.f);
	P->AddShake(0.4f);
}

void AScrapGameMode::HitPlayer(float Damage, const FVector& From, int32 Source)
{
	AScrapPlayer* P = GetScrapPlayer();
	if (Phase != EScrapPhase::Combat || !P || bNoDamage) return;
	float Taken = 0.f;
	const FVector Body = P->GetActorLocation();
	const FVector Above = Body + FVector(0, 0, 110);
	const EScrapHitResult Result = Run->TakeHit(Damage, GetWorld()->GetTimeSeconds(), &Taken);
	if (Result == EScrapHitResult::Ignored) return;
	if (Result == EScrapHitResult::Dodged)
	{
		AScrapAudio::PlayAt(this, "Dodge", Body);
		Swarm->Pop(Above, TEXT("DODGE"), FLinearColor(0.4f, 0.9f, 1.f), 1.2f);
		return;
	}

	if (Result == EScrapHitResult::Blocked)
	{
		AScrapAudio::PlayAt(this, "Dodge", Body, 1.f, 0.7f);
		Swarm->Pop(Above, TEXT("BLOCKED"), FLinearColor(0.7f, 0.8f, 1.f), 1.3f);
		Swarm->Shockwave(Body, 220.f, FLinearColor(0.5f, 0.7f, 1.f));
		return;
	}

	const TArray<FScrapEnemyDef>& Types = UScrapBalance::Get().Enemies;
	HurtBy.FindOrAdd(Types.IsValidIndex(Source) ? Types[Source].Id : ScrapHazard::Id(Source)) += Taken;
	Journal.Hit(*this, Types.IsValidIndex(Source) ? Types[Source].Id : ScrapHazard::Id(Source), Taken, FVector::Dist2D(From, Body));
	if (Result == EScrapHitResult::Revived) Journal.Note(TEXT("revive"));
	P->NotifyHurt(From, Taken / Run->GetMaxHP());
	Swarm->HurtBlast(Body);
	AScrapAudio::Play(this, "Hurt");
	P->AddShake(0.35f + 0.5f * FMath::Min(1.f, Taken / Run->GetMaxHP() * 3.f));
	Swarm->Pop(Above, FString::Printf(TEXT("-%d"), FMath::RoundToInt(Taken)), FLinearColor(1.f, 0.15f, 0.1f), 1.4f);
	Swarm->Burst(Body + (From - Body).GetSafeNormal2D() * 34.f, FLinearColor(1.f, 0.4f, 0.05f), 8, 400.f, 2.5f); // where it was hit

	if (Result == EScrapHitResult::Revived)
	{
		AScrapAudio::Play(this, "Revive");
		Swarm->Shockwave(Body, 420.f, FLinearColor(0.2f, 1.f, 0.35f));
		Swarm->Pop(Above + FVector(0, 0, 40), TEXT("EXTRA LIFE USED!"), FLinearColor(0.3f, 1.f, 0.4f), 1.8f);
		Swarm->Burst(Body, FLinearColor(0.3f, 1.f, 0.4f), 24, 600.f, 3.f);
	}
	else if (Result == EScrapHitResult::Killed)
	{
		Swarm->Burst(Body, Run->GetCharacter().Shell, 22, 650.f);
		Swarm->Puff(Body, 8, 150.f, 70.f);
		Swarm->Shockwave(Body, 380.f, FLinearColor(1.f, 0.35f, 0.05f));
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.7f);
		Swarm->Burst(Body, FLinearColor(1.f, 0.35f, 0.05f), 16, 520.f, 3.f);
		const TArray<FScrapEnemyDef>& Kinds = UScrapBalance::Get().Enemies;
		KilledBy = Kinds.IsValidIndex(Source) ? Kinds[Source].DisplayName : ScrapHazard::Name(ScrapHazard::Id(Source));
		Run->Count("Deaths");
		Run->Count(FName(TEXT("Death:") + (Kinds.IsValidIndex(Source) ? Kinds[Source].Id : ScrapHazard::Id(Source)).ToString()));
		bNewBest = Record(false);
		SetPhase(EScrapPhase::GameOver);
	}
}

FVector AScrapGameMode::PickSpawnPoint(float MinDistance) const
{
	const float Limit = GetArenaHalf() - 150.f;
	const AScrapPlayer* P = GetScrapPlayer();
	const FVector PlayerPos = P ? P->GetActorLocation() * FVector(1, 1, 0) : FVector::ZeroVector;
	FVector Best = FVector::ZeroVector;
	float BestDist = -1.f;
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const FVector At(FMath::FRandRange(-Limit, Limit), FMath::FRandRange(-Limit, Limit), 0);
		const float Dist = FVector::Dist(At, PlayerPos);
		if (Dist > MinDistance && Dist < 1900.f) return At;
		if (Dist > BestDist)
		{
			BestDist = Dist;
			Best = At;
		}
	}
	return Best;
}

void AScrapGameMode::SpawnGroup()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapRoundDef& R = GetWave();
	const float Limit = GetArenaHalf() - 120.f;
	// Some enemies are rare or limited. Something else from the same round comes in their place.
	int32 Type = INDEX_NONE;
	if (const FScrapLevelDef& L = GetLevel(); FMath::FRand() < L.NewcomerChance)
	{
		TArray<int32> Pool;
		for (const FScrapNewcomer& N : L.Newcomers)
		{
			const int32 New = Local(N.Enemy);
			if (GetThreat() >= N.FromRound && New != INDEX_NONE && (B.Enemies[New].MaxAlive == 0 || Swarm->CountType(New) < B.Enemies[New].MaxAlive))
				Pool.Add(New);
		}
		if (!Pool.IsEmpty()) Type = Pool[FMath::RandHelper(Pool.Num())];
	}
	for (int32 Try = 0; Try < 12 && Type == INDEX_NONE; ++Try)
	{
		const int32 Pick = Local(R.Enemies[FMath::RandHelper(R.Enemies.Num())]);
		if (Pick == INDEX_NONE || FMath::FRand() > B.Enemies[Pick].SpawnChance) continue;
		if (B.Enemies[Pick].MaxAlive > 0 && Swarm->CountType(Pick) >= B.Enemies[Pick].MaxAlive) continue;
		Type = Pick;
	}
	if (Type == INDEX_NONE) return;
	const FVector Center = PickSpawnPoint(B.SpawnMinPlayerDistance + 200.f);
	const float Wanted = FMath::RandRange(R.GroupMin, R.GroupMax) * B.Enemies[Type].GroupScale;
	int32 Count =
		FMath::Min(FMath::Max(1, FMath::RoundToInt(Wanted)), FMath::RoundToInt(R.MaxAlive * GetDifficulty().EnemyCount) - Swarm->NumThreats());
	if (B.Enemies[Type].MaxAlive > 0) Count = FMath::Min(Count, B.Enemies[Type].MaxAlive - Swarm->CountType(Type));
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Pos = Center + FVector(FMath::FRandRange(-190.f, 190.f), FMath::FRandRange(-190.f, 190.f), 0);
		Swarm->WarnThenSpawn(Type, FVector(FMath::Clamp(Pos.X, -Limit, Limit), FMath::Clamp(Pos.Y, -Limit, Limit), 0));
	}
}

void AScrapGameMode::SpawnElite()
{
	const UScrapBalance& B = UScrapBalance::Get();
	TArray<int32> Pool;
	for (const FName& Id : GetWave().Enemies)
	{
		const int32 Type = Local(Id);
		// Tiny enemies, walking bombs and healers make poor champions.
		if (Type != INDEX_NONE && B.Enemies[Type].Brain != EScrapBrain::Healer && B.Enemies[Type].Look != EScrapLook::Mite &&
			B.Enemies[Type].Brain != EScrapBrain::Bomber)
			Pool.AddUnique(Type);
	}
	if (!Pool.IsEmpty()) Swarm->WarnThenSpawn(Pool[FMath::RandHelper(Pool.Num())], PickSpawnPoint(B.SpawnMinPlayerDistance + 300.f), true);
}

void AScrapGameMode::SpawnBoss()
{
	const FScrapEnemyDef* Boss = GetBoss();
	const int32 Type = Boss ? UScrapBalance::Get().FindEnemyIndex(Boss->Id) : INDEX_NONE;
	if (Type != INDEX_NONE) Swarm->WarnThenSpawn(Type, FVector(1250, 0, 0));
}

void AScrapGameMode::SpawnMiniBoss(FName Id)
{
	const int32 Type = Local(Id);
	if (Type != INDEX_NONE) Swarm->WarnThenSpawn(Type, PickSpawnPoint(UScrapBalance::Get().SpawnMinPlayerDistance + 350.f));
}

void AScrapGameMode::OnBossKilled()
{
	if (Phase != EScrapPhase::Combat || !IsBossRound()) return;
	bBossKilled = true;
	EndRound();
}

void AScrapGameMode::EndRound()
{
	Phase = EScrapPhase::RoundClear; // so clearing the arena cannot count as killing the boss
	Swarm->DestroyAllEnemies();
	HarvestedPart = Run->GetHarvestPart();
	Swarm->Harvest(HarvestedPart, Harvested, HarvestLeft);
	if (AScrapPlayer* P = GetScrapPlayer(); P && Harvested > 0)
		Swarm->Pop(P->GetActorLocation() + FVector(0, 0, 150), FString::Printf(TEXT("HARVEST +%d"), Harvested), FLinearColor(1.f, 0.75f, 0.1f), 1.8f);
	SetPhase(EScrapPhase::RoundClear);
}

void AScrapGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	PhaseTime += Dt;
	if (Phase != EScrapPhase::MainMenu) Run->Count("Seconds", Dt);
	if (!Toasts.IsEmpty())
	{
		if (ToastTime == 0.f) AScrapAudio::Play(this, "Combine", nullptr, 0.8f, 1.25f);
		if ((ToastTime += Dt) > (Toasts.Num() > 4 ? 1.6f : 3.6f))
		{
			Toasts.RemoveAt(0);
			ToastTime = 0.f;
		}
	}
	if ((BankIn -= Dt) <= 0.f)
	{
		BankIn = 2.f;
		Bank(false);
	}
	if (bFreeMoney) Run->Bolts = 999999;
	if (bNoDamage) Run->HP = Run->GetMaxHP();
	if (Phase == EScrapPhase::Combat)
	{
		Journal.Tick(*this, Dt);
		if (bEndless)
		{
			EndlessTime += Dt;
			UpdateEndlessWave();
		}
		const FScrapRoundDef& R = GetWave();
		Run->TickRegen(Dt);
		Run->TickSpecial(Dt);
		HeartIn -= Dt;
		if (Run->HP < Run->GetMaxHP() * 0.3f && HeartIn <= 0.f)
		{
			HeartIn = 0.95f;
			AScrapAudio::Play(this, "Heartbeat");
		}
		SpawnTimer -= Dt;
		if (SpawnTimer <= 0.f)
		{
			const bool bRush =
				!bEndless && !IsBossRound() && !IsBreakRound() && Round >= GetLevel().RushFromRound && TimeLeft < GetLevel().RushSeconds;
			SpawnTimer += R.SpawnInterval / GetDifficulty().EnemyCount / (bRush ? GetLevel().RushScale : 1.f);
			SpawnGroup();
		}
		if (const FScrapLevelDef& L = GetLevel();
			L.ScrapfallSeconds > 0.f && !IsBreakRound() && Round >= L.ScrapfallFromRound && (ScrapfallIn -= Dt) <= 0.f)
		{
			ScrapfallIn = L.ScrapfallSeconds * FMath::FRandRange(0.8f, 1.2f);
			Swarm->DropScrap((4.f + 0.5f * Round) * GetDifficulty().EnemyDamage);
		}
		TickMap(Dt);
		if (bEndless)
		{
			if ((EliteIn -= Dt) <= 0.f)
			{
				// Mini bosses come faster and faster.
				EliteIn = FMath::Max(6.f, UScrapBalance::Get().EndlessEliteSeconds / (1.f + 0.06f * FMath::Max(0.f, GetThreat() - 10.f)));
				SpawnElite();
			}
			if ((DataCenterIn -= Dt) <= 0.f)
			{
				DataCenterIn = UScrapBalance::Get().DataCenterEndlessSeconds / (1.f + Run->GetPerk(EScrapPerk::DataCenters) / 100.f) *
					FMath::FRandRange(0.8f, 1.2f);
				SpawnDataCenter();
			}
			if (!Run->bNoPauses && (BoxIn -= Dt) <= 0.f)
			{
				BoxIn = UScrapBalance::Get().EnemyBoxEndlessSeconds / (1.f + Run->GetPerk(EScrapPerk::Boxes) / 100.f) * FMath::FRandRange(0.8f, 1.2f);
				BoxesDue = 1;
			}
			if (Run->PendingLevels > 0 || Run->PendingBoxes > 0) NextStep();
			return;
		}
		if (IsBossRound() && !bBossSent && PhaseTime > 1.5f)
		{
			bBossSent = true;
			SpawnBoss();
		}
		// Mini bosses come early, so there is time to beat them.
		if (MiniBosses.IsValidIndex(MiniBossesSent) && PhaseTime > R.Duration * (0.15f + 0.3f * MiniBossesSent))
			SpawnMiniBoss(MiniBosses[MiniBossesSent++]);
		for (int32 i = BanditTimes.Num() - 1; i >= 0; --i)
		{
			if (PhaseTime < BanditTimes[i]) continue;
			BanditTimes.RemoveAt(i);
			SpawnMiniBoss(UScrapBalance::Get().BanditEnemy);
		}
		for (int32 i = DataCenterTimes.Num() - 1; i >= 0; --i)
		{
			if (PhaseTime < DataCenterTimes[i]) continue;
			DataCenterTimes.RemoveAt(i);
			SpawnDataCenter();
		}
		for (int32 i = BoxTimes.Num() - 1; i >= 0; --i)
		{
			if (PhaseTime < BoxTimes[i]) continue;
			BoxTimes.RemoveAt(i);
			++BoxesDue;
		}
		// Elites are spread through the middle of the round.
		if (ElitesLeft > 0 && PhaseTime > R.Duration * 0.7f * (ElitesTotal - ElitesLeft + 1) / (ElitesTotal + 1))
		{
			--ElitesLeft;
			SpawnElite();
		}
		TimeLeft -= Dt;
		if (const int32 Left = FMath::CeilToInt(TimeLeft); Left > 0 && Left <= 5 && Left != LastTick)
		{
			LastTick = Left;
			AScrapAudio::Play(this, "Tick", nullptr, 1.f, Left == 1 ? 1.35f : 1.f);
		}
		if (TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			EndRound();
		}
	}
	else if (Phase == EScrapPhase::RoundClear && PhaseTime > (IsBossRound() ? 3.2f : 1.8f))
	{
		Run->EarnBolts(Swarm->TakeLeftoverBolts());
		NoteRound();
		if (Round >= GetRoundCount())
		{
			NoteWin();
			bNewBest = Record(true);
			SetPhase(EScrapPhase::Victory);
		}
		else
		{
			SalvagePaid = Run->EndRound();
			NextStep();
		}
	}
}
