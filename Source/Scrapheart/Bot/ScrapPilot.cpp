#include "ScrapPilot.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarm.h"
#include "SScrapRoot.h"

void AScrapPilot::BeginPlay() { AActor::BeginPlay(); } // none of the test bot's set-up

void AScrapPilot::Begin(int32 Level)
{
	Skill = Level >= 2 ? AllHabits : 0;
	Nerve = 0.f;
	Care = Saver = 1.f;
	Style = NAME_None;
	Shopper = EShopper::Best;
	Space = 0.f;
	LastPhase = EScrapPhase::MainMenu;
	LowestHP = 1.f;
	Quiet = 0.f;
}

void AScrapPilot::Think(const FString& Thought)
{
	Quiet = 0.f;
	if (PC->GetInterface()) PC->GetInterface()->ShowNotice(Thought);
}

void AScrapPilot::Tick(float Dt)
{
	AActor::Tick(Dt);
	Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	Player = PC ? Cast<AScrapPlayer>(PC->GetPawn()) : nullptr;
	if (!Game || !Player || !Game->IsWatching() || PC->IsPauseMenuOpen()) return;
	Run = Game->GetRun();

	const EScrapPhase Phase = Game->GetPhase();
	if (Phase != LastPhase)
	{
		LastPhase = Phase;
		Quiet = 0.f;
		bShopDone = false;
		if (Phase == EScrapPhase::Combat && !Game->IsEndless()) LowestHP = 1.f;
		if (Phase == EScrapPhase::Shop)
		{
			if (Has(Adapts)) Care = LowestHP < 0.3f ? 1.4f : LowestHP > 0.7f ? 0.8f : 1.f;
			Saver = Has(Saves) ? 1.4f : 1.f;
		}
	}
	Quiet += FApp::GetDeltaTime() * Game->GetWatchSpeed();
	const int32 RoundsLeft = FMath::Max(1, Game->GetRoundCount() - Game->GetRound());

	switch (Phase)
	{
	case EScrapPhase::Combat:
	case EScrapPhase::RoundClear: Fight(Dt); break;

	case EScrapPhase::LevelUp:
	{
		if (Quiet < 1.6f || Run->LevelChoices.IsEmpty()) break;
		int32 Pick = 0;
		auto Gain = [this, RoundsLeft](int32 i) { return WorthOfMod(*Run, Run->LevelChoices[i].Mod, RoundsLeft); };
		for (int32 i = 1; i < Run->LevelChoices.Num(); ++i)
			if (Gain(i) > Gain(Pick)) Pick = i;
		Quiet = 0.f;
		Game->PickLevelUp(Pick);
		break;
	}

	case EScrapPhase::Special:
		if (Quiet < 2.2f) break;
		Quiet = 0.f;
		Game->PickSpecial(WantsWhichSpecial());
		break;

	case EScrapPhase::Loot:
	{
		if (Quiet < 1.8f) break;
		Quiet = 0.f;
		Game->TakeLoot(WantsLoot());
		break;
	}

	case EScrapPhase::Shop:
	{
		if (Quiet < (bShopDone ? 1.6f : 0.9f)) break;
		if (bShopDone)
		{
			Game->LeaveShop();
			break;
		}
		FString Told;
		bShopDone = !SpendWisely(*Run, 1, &Told);
		Think(bShopDone ? FString(TEXT("The bot is done shopping.")) : TEXT("The bot ") + Told);
		break;
	}

	default: // you choose what happens after the run
		break;
	}
}

void AScrapPilot::Fight(float Dt)
{
	const AScrapSwarm* Swarm = Game->GetSwarm();
	const FVector Me = Player->GetActorLocation();
	const bool bFirst = Player->IsFirstPerson();
	LowestHP = FMath::Min(LowestHP, Run->HP / Run->GetMaxHP());

	if (WantsSpecial(Dt)) Game->UseSpecial();
	if (ShouldJump()) Player->Jump();

	const FScrapEnemy* Target = Swarm->FindNearest(Me, 2600.f);
	if (bFirst && Target)
	{
		// A little softer than the test bot, which is easier on the eyes.
		const FRotator Aim = (Swarm->EnemyCenter(*Target) - Player->GetEyeLocation()).Rotation();
		PC->SetControlRotation(
			FMath::RInterpTo(PC->GetControlRotation(), FMath::RInterpConstantTo(PC->GetControlRotation(), Aim, Dt, 420.f), Dt, 16.f));
	}
	Player->SetFireHeld(bFirst && Target);

	if ((ReactIn -= Dt) <= 0.f)
	{
		ReactIn = Has(Quick) ? 0.12f : 0.22f;
		Chosen = ChooseDirection();
	}
	Heading = FMath::VInterpTo(Heading, Chosen, Dt, Run->GetCharacter().bStandToAttack ? 40.f : 14.f);
	const FVector Want = bFirst ? FRotator(0, -PC->GetControlRotation().Yaw, 0).RotateVector(Heading) : Heading;
	if (Want.SizeSquared() > 0.02f) Player->Move(FVector2D(Want.Y, Want.X));
}
