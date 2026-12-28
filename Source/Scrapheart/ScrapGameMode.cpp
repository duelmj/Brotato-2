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
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "Scrapheart.h"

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
	Run->StartRun(FMath::Rand(), UScrapSave::Get().LastCharacter);
	GetWorld()->SpawnActor<AScrapArena>();
	Swarm = GetWorld()->SpawnActor<AScrapSwarm>();
	Audio = GetWorld()->SpawnActor<AScrapAudio>();
}

void AScrapGameMode::BeginPlay()
{
	Super::BeginPlay();
	SetPhase(EScrapPhase::MainMenu);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) GetWorld()->SpawnActor<AScrapBot>();
#endif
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
	UScrapSave& Save = UScrapSave::Get();
	if (Character.IsNone()) Character = Save.LastCharacter;
	Run->StartRun(static_cast<int32>(FDateTime::UtcNow().GetTicks() & 0x7fffffff), Character);
	if (Save.LastCharacter != Run->CharacterId) { Save.LastCharacter = Run->CharacterId; Save.Store(); }
	bNewBest = false;
	ClearCheats();
	if (AScrapPlayer* P = GetScrapPlayer()) P->SetFirstPerson(Save.bStartFirstPerson);
	StartRound(1);
}

void AScrapGameMode::StartRunAt(int32 FirstRound, FName Character)
{
	StartRun(Character);
	FirstRound = FMath::Clamp(FirstRound, 1, GetRoundCount());
	for (int32 R = 1; R < FirstRound; ++R)
	{
		Run->EarnBolts(28 + R * 13);
		Run->EndRound();
		Run->OpenShop(R);
		AScrapBot::SpendWisely(*Run);
	}
	StartRound(FirstRound);
}

void AScrapGameMode::ClearCheats()
{
	bCheats = bContinued = bFreeMoney = bNoDamage = bRapidFire = false;
	HonestBolts = Run->Bolts;
	StatCheats.Reset();
}

void AScrapGameMode::ContinueRun()
{
	if (Phase != EScrapPhase::GameOver) return;
	bContinued = true;
	bNewBest = false;
	StartRound(Round);
}

void AScrapGameMode::JumpToRound(int32 NewRound)
{
	if (bCheats && Phase != EScrapPhase::MainMenu) StartRound(NewRound);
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

bool AScrapGameMode::Record(bool bWon)
{
	return CountsForStats() && UScrapSave::Get().RecordRun(Run->CharacterId, Round, bWon);
}

bool AScrapGameMode::IsBossRound() const
{
	const TArray<FScrapRoundDef>& Rounds = UScrapBalance::Get().Rounds;
	return Rounds.IsValidIndex(Round - 1) && !Rounds[Round - 1].Boss.IsNone();
}

void AScrapGameMode::StartRound(int32 NewRound)
{
	if (NewRound < 1 || NewRound > GetRoundCount()) return;
	Round = NewRound;
	const FScrapRoundDef& R = UScrapBalance::Get().Rounds[Round - 1];
	TimeLeft = R.Duration;
	SpawnTimer = IsBossRound() ? 6.f : 0.4f;
	ElitesLeft = R.Elites;
	bBossSent = bBossKilled = false;
	SalvagePaid = 0;
	LastTick = 0;
	Swarm->Clear();
	Run->HP = Run->GetMaxHP();
	Run->BeginRound(Round);
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::Combat);
}

void AScrapGameMode::LeaveShop()
{
	if (Phase == EScrapPhase::Shop) StartRound(Round + 1);
}

void AScrapGameMode::GoToMainMenu()
{
	Swarm->Clear();
	Round = 1;
	Run->StartRun(FMath::Rand(), UScrapSave::Get().LastCharacter);
	ClearCheats();
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::MainMenu);
}

const FScrapDifficulty& AScrapGameMode::GetDifficulty() const
{
	const AScrapPlayer* P = GetScrapPlayer();
	return P && P->IsFirstPerson() ? UScrapBalance::Get().FirstPersonDifficulty : UScrapBalance::Get().OverheadDifficulty;
}

void AScrapGameMode::UseSpecial()
{
	const FScrapSpecialDef* S = Run->GetSpecial();
	AScrapPlayer* P = GetScrapPlayer();
	if (Phase != EScrapPhase::Combat || !P || !S) return;
	if (!Run->UseSpecial()) { AScrapAudio::Play(this, "Deny"); return; }
	const FVector Body = P->GetActorLocation();
	AScrapAudio::Play(this, "Revive");
	Swarm->Pop(Body + FVector(0, 0, 130), S->DisplayName.ToUpper(), S->Color, 1.8f);
	if (S->Kind == EScrapSpecial::Bomb)
	{
		const float Limit = UScrapBalance::Get().ArenaHalfSize - 200.f;
		const FVector At = Body + (P->IsFirstPerson() ? FRotator(0, P->GetControlRotation().Yaw, 0).Vector() * 750.f : FVector::ZeroVector);
		Swarm->DropBomb(FVector(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), 0));
		return;
	}
	Swarm->Shockwave(Body, 700.f, S->Color);
	Swarm->Burst(Body, S->Color, 24, 650.f, 3.f);
	P->AddShake(0.4f);
}

void AScrapGameMode::HitPlayer(float Damage, const FVector& From, uint32 AttackerUid)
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

	P->NotifyHurt(From);
	AScrapAudio::Play(this, "Hurt");
	P->AddShake(0.35f + 0.5f * FMath::Min(1.f, Taken / Run->GetMaxHP() * 3.f));
	Swarm->Pop(Above, FString::Printf(TEXT("-%d"), FMath::RoundToInt(Taken)), FLinearColor(1.f, 0.15f, 0.1f), 1.4f);
	Swarm->Burst(Body, FLinearColor(1.f, 0.4f, 0.05f), 7, 380.f, 2.5f);
	const float Thorns = Run->GetStat(EScrapStat::Thorns);
	if (AttackerUid && Thorns > 0.f) Swarm->QueueThorns(AttackerUid, Thorns * Run->GetDamageMultiplier());

	if (Result == EScrapHitResult::Revived)
	{
		AScrapAudio::Play(this, "Revive");
		Swarm->Shockwave(Body, 420.f, FLinearColor(0.2f, 1.f, 0.35f));
		Swarm->Pop(Above + FVector(0, 0, 40), TEXT("BACKUP BATTERY!"), FLinearColor(0.3f, 1.f, 0.4f), 1.8f);
		Swarm->Burst(Body, FLinearColor(0.3f, 1.f, 0.4f), 24, 600.f, 3.f);
	}
	else if (Result == EScrapHitResult::Killed)
	{
		Swarm->Burst(Body, Run->GetCharacter().Shell, 22, 650.f);
		Swarm->Puff(Body, 8, 150.f, 70.f);
		Swarm->Shockwave(Body, 380.f, FLinearColor(1.f, 0.35f, 0.05f));
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.7f);
		Swarm->Burst(Body, FLinearColor(1.f, 0.35f, 0.05f), 16, 520.f, 3.f);
		bNewBest = Record(false);
		SetPhase(EScrapPhase::GameOver);
	}
}

FVector AScrapGameMode::PickSpawnPoint(float MinDistance) const
{
	const float Limit = UScrapBalance::Get().ArenaHalfSize - 150.f;
	const AScrapPlayer* P = GetScrapPlayer();
	const FVector PlayerPos = P ? P->GetActorLocation() * FVector(1, 1, 0) : FVector::ZeroVector;
	FVector Best = FVector::ZeroVector;
	float BestDist = -1.f;
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const FVector At(FMath::FRandRange(-Limit, Limit), FMath::FRandRange(-Limit, Limit), 0);
		const float Dist = FVector::Dist(At, PlayerPos);
		if (Dist > MinDistance && Dist < 1900.f) return At;
		if (Dist > BestDist) { BestDist = Dist; Best = At; }
	}
	return Best;
}

void AScrapGameMode::SpawnGroup()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapRoundDef& R = B.Rounds[Round - 1];
	const float Limit = B.ArenaHalfSize - 120.f;
	// Some enemies are rare or limited. Something else from the same round comes in their place.
	int32 Type = INDEX_NONE;
	for (int32 Try = 0; Try < 12 && Type == INDEX_NONE; ++Try)
	{
		const int32 Pick = B.FindEnemyIndex(R.Enemies[FMath::RandHelper(R.Enemies.Num())]);
		if (Pick == INDEX_NONE || FMath::FRand() > B.Enemies[Pick].SpawnChance) continue;
		if (B.Enemies[Pick].MaxAlive > 0 && Swarm->CountType(Pick) >= B.Enemies[Pick].MaxAlive) continue;
		Type = Pick;
	}
	if (Type == INDEX_NONE) return;
	const FVector Center = PickSpawnPoint(B.SpawnMinPlayerDistance + 200.f);
	const float Wanted = FMath::RandRange(R.GroupMin, R.GroupMax) * B.Enemies[Type].GroupScale;
	int32 Count = FMath::Min(FMath::Max(1, FMath::RoundToInt(Wanted)), FMath::RoundToInt(R.MaxAlive * GetDifficulty().EnemyCount) - Swarm->NumThreats());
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
	for (const FName& Id : B.Rounds[Round - 1].Enemies)
	{
		const int32 Type = B.FindEnemyIndex(Id);
		// Tiny enemies, walking bombs and healers make poor champions.
		if (Type != INDEX_NONE && B.Enemies[Type].Brain != EScrapBrain::Healer && B.Enemies[Type].Look != EScrapLook::Mite && B.Enemies[Type].Brain != EScrapBrain::Bomber) Pool.AddUnique(Type);
	}
	if (!Pool.IsEmpty()) Swarm->WarnThenSpawn(Pool[FMath::RandHelper(Pool.Num())], PickSpawnPoint(B.SpawnMinPlayerDistance + 300.f), true);
}

void AScrapGameMode::SpawnBoss()
{
	const int32 Type = UScrapBalance::Get().FindEnemyIndex(UScrapBalance::Get().Rounds[Round - 1].Boss);
	if (Type != INDEX_NONE) Swarm->WarnThenSpawn(Type, FVector(1250, 0, 0));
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
	Swarm->SetVacuum(true);
	SetPhase(EScrapPhase::RoundClear);
}

void AScrapGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	PhaseTime += Dt;
	if (bFreeMoney) Run->Bolts = 999999;
	if (bNoDamage) Run->HP = Run->GetMaxHP();
	if (Phase == EScrapPhase::Combat)
	{
		const FScrapRoundDef& R = UScrapBalance::Get().Rounds[Round - 1];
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
			SpawnTimer += R.SpawnInterval / GetDifficulty().EnemyCount;
			SpawnGroup();
		}
		if (IsBossRound() && !bBossSent && PhaseTime > 1.5f) { bBossSent = true; SpawnBoss(); }
		// Elites are spread through the middle of the round.
		if (ElitesLeft > 0 && PhaseTime > R.Duration * 0.7f * (R.Elites - ElitesLeft + 1) / (R.Elites + 1))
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
		if (Round >= GetRoundCount())
		{
			bNewBest = Record(true);
			SetPhase(EScrapPhase::Victory);
		}
		else
		{
			SalvagePaid = Run->EndRound();
			Run->OpenShop(Round);
			SetPhase(EScrapPhase::Shop);
		}
	}
}
