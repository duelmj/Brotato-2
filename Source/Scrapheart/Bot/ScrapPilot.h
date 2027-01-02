#pragma once

#include "ScrapBot.h"
#include "ScrapPilot.generated.h"

/**
 * Plays a run while you watch. It thinks like the test bot, but takes its time over every purchase so it can be followed.
 * Chosen on the character screen. You can still pause, look around the menus and change the speed.
 */
UCLASS()
class AScrapPilot : public AScrapBot
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** A new run starts. 1 is a good player, 2 is an expert. */
	void Begin(int32 Level);

private:
	void Fight(float Dt);
	void Think(const FString& Thought);

	float Quiet = 0.f; // real seconds since it last did something in a menu
	FVector Heading = FVector::ZeroVector;
	bool bShopDone = false;
	int32 Jumps = 0;
};
