#pragma once

#include "GameFramework/GameModeBase.h"
#include "ScrapTypes.h"
#include "ScrapGameMode.generated.h"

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
	virtual void Tick(float DeltaSeconds) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	void StartRun();
	void LeaveShop();
	void GoToMainMenu();
	void HitPlayer(float Damage, const FVector& From);

	EScrapPhase GetPhase() const { return Phase; }
	int32 GetRound() const { return Round; } // 1-based
	int32 GetRoundCount() const;
	float GetTimeLeft() const { return TimeLeft; }
	float GetPhaseTime() const { return PhaseTime; }
	UScrapRun* GetRun() const { return Run; }
	AScrapSwarm* GetSwarm() const { return Swarm; }

private:
	void SetPhase(EScrapPhase NewPhase);
	void StartRound(int32 NewRound);
	void SpawnGroup();
	AScrapPlayer* GetScrapPlayer() const;

	UPROPERTY() TObjectPtr<UScrapRun> Run;
	UPROPERTY() TObjectPtr<AScrapSwarm> Swarm;
	EScrapPhase Phase = EScrapPhase::MainMenu;
	int32 Round = 1;
	float TimeLeft = 0.f;
	float PhaseTime = 0.f;
	float SpawnTimer = 0.f;
};
