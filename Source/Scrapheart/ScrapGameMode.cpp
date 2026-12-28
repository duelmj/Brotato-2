#include "ScrapGameMode.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapArena.h"
#include "ScrapBalance.h"
#include "ScrapBot.h"
#include "ScrapController.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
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
	Run->StartRun(FMath::Rand());
	GetWorld()->SpawnActor<AScrapArena>();
	Swarm = GetWorld()->SpawnActor<AScrapSwarm>();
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
}

void AScrapGameMode::StartRun()
{
	Run->StartRun(static_cast<int32>(FDateTime::UtcNow().GetTicks() & 0x7fffffff));
	StartRound(1);
}

void AScrapGameMode::StartRound(int32 NewRound)
{
	if (NewRound < 1 || NewRound > GetRoundCount()) return;
	Round = NewRound;
	TimeLeft = UScrapBalance::Get().Rounds[Round - 1].Duration;
	SpawnTimer = 0.4f;
	Swarm->Clear();
	Run->HP = Run->GetMaxHP();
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
	Run->StartRun(FMath::Rand());
	if (AScrapPlayer* P = GetScrapPlayer()) P->ResetForRound();
	SetPhase(EScrapPhase::MainMenu);
}

void AScrapGameMode::HitPlayer(float Damage, const FVector& From)
{
	AScrapPlayer* P = GetScrapPlayer();
	if (Phase != EScrapPhase::Combat || !P) return;
	float Taken = 0.f;
	const FVector Above = P->GetActorLocation() + FVector(0, 0, 110);
	switch (Run->TakeHit(Damage, GetWorld()->GetTimeSeconds(), &Taken))
	{
	case EScrapHitResult::Ignored:
		break;
	case EScrapHitResult::Dodged:
		Swarm->Pop(Above, TEXT("DODGE"), FLinearColor(0.4f, 0.9f, 1.f), 1.2f);
		break;
	case EScrapHitResult::Hurt:
		P->NotifyHurt(From);
		Swarm->Pop(Above, FString::Printf(TEXT("-%d"), FMath::RoundToInt(Taken)), FLinearColor(1.f, 0.15f, 0.1f), 1.4f);
		Swarm->Burst(P->GetActorLocation(), FLinearColor(1.f, 0.5f, 0.1f), 5, 300.f, 5.f);
		break;
	case EScrapHitResult::Killed:
		P->NotifyHurt(From);
		Swarm->Burst(P->GetActorLocation(), FLinearColor(0.12f, 0.42f, 0.45f), 26, 650.f);
		Swarm->Burst(P->GetActorLocation(), FLinearColor(1.f, 0.35f, 0.05f), 16, 520.f, 8.f);
		SetPhase(EScrapPhase::GameOver);
		break;
	}
}

void AScrapGameMode::SpawnGroup()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapRoundDef& R = B.Rounds[Round - 1];
	const AScrapPlayer* P = GetScrapPlayer();
	const FVector PlayerPos = P ? P->GetActorLocation() * FVector(1, 1, 0) : FVector::ZeroVector;
	const float Limit = B.ArenaHalfSize - 150.f;

	FVector Center = FVector::ZeroVector;
	for (int32 Try = 0; Try < 30; ++Try)
	{
		Center = FVector(FMath::FRandRange(-Limit, Limit), FMath::FRandRange(-Limit, Limit), 0);
		const float Dist = FVector::Dist(Center, PlayerPos);
		if (Dist > B.SpawnMinPlayerDistance + 200.f && Dist < 1900.f) break;
	}
	const int32 Type = B.FindEnemyIndex(R.Enemies[FMath::RandHelper(R.Enemies.Num())]);
	const int32 Count = FMath::Min(FMath::RandRange(R.GroupMin, R.GroupMax), R.MaxAlive - Swarm->NumThreats());
	for (int32 i = 0; i < Count && Type != INDEX_NONE; ++i)
	{
		const FVector Pos = Center + FVector(FMath::FRandRange(-190.f, 190.f), FMath::FRandRange(-190.f, 190.f), 0);
		Swarm->WarnThenSpawn(Type, FVector(FMath::Clamp(Pos.X, -Limit, Limit), FMath::Clamp(Pos.Y, -Limit, Limit), 0));
	}
}

void AScrapGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	PhaseTime += Dt;
	if (Phase == EScrapPhase::Combat)
	{
		Run->TickRegen(Dt);
		SpawnTimer -= Dt;
		if (SpawnTimer <= 0.f)
		{
			SpawnTimer += UScrapBalance::Get().Rounds[Round - 1].SpawnInterval;
			SpawnGroup();
		}
		TimeLeft -= Dt;
		if (TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			Swarm->DestroyAllEnemies();
			Swarm->SetVacuum(true);
			SetPhase(EScrapPhase::RoundClear);
		}
	}
	else if (Phase == EScrapPhase::RoundClear && PhaseTime > 1.8f)
	{
		const int32 Left = Swarm->TakeLeftoverBolts();
		Run->Bolts += Left;
		Run->BoltsEarned += Left;
		if (Round >= GetRoundCount())
		{
			SetPhase(EScrapPhase::Victory);
		}
		else
		{
			Run->OpenShop(Round);
			SetPhase(EScrapPhase::Shop);
		}
	}
}
