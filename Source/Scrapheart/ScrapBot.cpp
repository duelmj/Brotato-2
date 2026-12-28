#include "ScrapBot.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarm.h"
#include "Scrapheart.h"
#include "UI/SScrapRoot.h"
#include "UnrealClient.h"

AScrapBot::AScrapBot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AScrapBot::BeginPlay()
{
	Super::BeginPlay();
	bDie = FParse::Param(FCommandLine::Get(), TEXT("ScrapBotDie"));
	bRich = FParse::Param(FCommandLine::Get(), TEXT("ScrapBotRich"));
	bNoShots = FParse::Param(FCommandLine::Get(), TEXT("ScrapBotNoShots"));
	float Speed = 1.f;
	FParse::Value(FCommandLine::Get(), TEXT("ScrapBotSpeed="), Speed);
	UGameplayStatics::SetGlobalTimeDilation(this, FMath::Clamp(Speed, 0.1f, 10.f));
	UE_LOG(LogScrap, Display, TEXT("BOT start (%s, speed %.1f)"), bDie ? TEXT("lose") : TEXT("win"), Speed);
}

void AScrapBot::Hold(const FKey& Key, bool bDown)
{
	if (Held.Contains(Key) == bDown) return;
	if (bDown) Held.Add(Key); else Held.Remove(Key);

	// Without graphics the viewport has no size and the engine drops its keys, so play keys go straight to the player.
	AScrapController* PC = CastChecked<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	const EScrapPhase Phase = GetWorld()->GetAuthGameMode<AScrapGameMode>()->GetPhase();
	int32 ViewX = 0, ViewY = 0;
	PC->GetViewportSize(ViewX, ViewY);
	const bool bViewportDeaf = ViewY == 0 && Phase == EScrapPhase::Combat && !PC->IsPauseMenuOpen();
	if (Key.IsMouseButton() || bViewportDeaf)
	{
		PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		return;
	}
	const uint32* KeyCode = nullptr;
	const uint32* CharCode = nullptr;
	FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
	const FKeyEvent Event(Key, FModifierKeysState(), FSlateApplication::Get().GetUserIndexForKeyboard(), false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
	if (bDown) FSlateApplication::Get().ProcessKeyDownEvent(Event);
	else FSlateApplication::Get().ProcessKeyUpEvent(Event);
}

void AScrapBot::Tap(const FKey& Key) { Hold(Key, true); Hold(Key, false); }

bool AScrapBot::ClickPrimaryButton()
{
	const AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	const TSharedPtr<SWidget> Button = PC && PC->GetInterface() ? PC->GetInterface()->GetPrimaryButton() : nullptr;
	if (!Button) return false;
	const FGeometry& Geo = Button->GetCachedGeometry();
	if (Geo.GetLocalSize().IsNearlyZero()) return false; // never drawn, as when running without graphics
	const FVector2D At = FVector2D(Geo.LocalToAbsolute(Geo.GetLocalSize() * 0.5f));
	FSlateApplication& App = FSlateApplication::Get();
	const FPointerEvent Down(0, At, At, { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0, FModifierKeysState());
	const FPointerEvent Up(0, At, At, {}, EKeys::LeftMouseButton, 0, FModifierKeysState());
	App.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 3), {}, EKeys::Invalid, 0, FModifierKeysState()));
	App.ProcessMouseButtonDownEvent(nullptr, Down);
	App.ProcessMouseButtonUpEvent(Up);
	return true;
}

void AScrapBot::MoveMouse(float X)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), EKeys::MouseX, IE_Axis, X, false, FPlatformTime::Cycles64()));
}

void AScrapBot::ReleaseAll()
{
	for (const FKey& Key : Held.Array()) Hold(Key, false);
}

void AScrapBot::Shot(const FString& Name)
{
	if (bNoShots || Shots.Contains(Name)) return;
	LastShot = FPlatformTime::Seconds();
	Shots.Add(Name);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bot") / (bDie ? TEXT("lose_") : bRich ? TEXT("rich_") : TEXT("win_")) + Name + TEXT(".png"), true, false);
}

void AScrapBot::Check(bool bOk, const FString& What)
{
	if (!bOk) ++Failures;
	UE_LOG(LogScrap, Display, TEXT("BOT %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
}

void AScrapBot::Finish(const FString& Why)
{
	if (bDone) return;
	bDone = true;
	ReleaseAll();
	const double Average = Frames > 0 ? FrameSum / Frames : 0.0;
	UE_LOG(LogScrap, Display, TEXT("BOT RESULT: %s, %d failed checks, average frame %.1f ms, worst %.1f ms over %d combat frames"),
		*Why, Failures, Average * 1000.0, WorstFrame * 1000.0, Frames);
	CastChecked<AScrapController>(UGameplayStatics::GetPlayerController(this, 0))->QuitGame();
}

void AScrapBot::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bDone) return;
	const double Now = FPlatformTime::Seconds();
	const double Frame = LastStamp > 0.0 ? Now - LastStamp : 0.0;
	LastStamp = Now;
	RealTime += Frame;
	if (RealTime > 240.f) { Check(false, TEXT("finished in time")); Finish(TEXT("TIMEOUT")); return; }

	AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	AScrapPlayer* Player = PC ? Cast<AScrapPlayer>(PC->GetPawn()) : nullptr;
	if (!Game || !Player) return;
	UScrapRun* Run = Game->GetRun();

	const EScrapPhase Phase = Game->GetPhase();
	if (Phase != LastPhase) { LastPhase = Phase; PhaseTime = 0.f; ShopStep = 0; ReleaseAll(); }
	PhaseTime += Frame * GetWorld()->GetWorldSettings()->TimeDilation;

	switch (Phase)
	{
	case EScrapPhase::MainMenu:
		if (PhaseTime > 6.f) Shot(TEXT("01_menu"));
		if (PhaseTime > 9.f)
		{
			if (!FParse::Param(FCommandLine::Get(), TEXT("ScrapBotEnter")) && ClickPrimaryButton())
			{
				Check(Game->GetPhase() == EScrapPhase::Combat, TEXT("clicking Play starts a run"));
			}
			else
			{
				UE_LOG(LogScrap, Display, TEXT("BOT note: starting with Enter"));
				Tap(EKeys::Enter);
				Check(Game->GetPhase() == EScrapPhase::Combat, TEXT("Enter starts a run"));
			}
			if (Game->GetPhase() != EScrapPhase::Combat) Game->StartRun();
		}
		break;

	case EScrapPhase::Combat:
		if (!PC->IsPauseMenuOpen())
		{
			++Frames;
			FrameSum += Frame;
			WorstFrame = FMath::Max(WorstFrame, Frame);
			if (Frame > 0.08) UE_LOG(LogScrap, Display, TEXT("BOT slow frame: %.0f ms, %.1f s into round %d, %.2f s after a screenshot"), Frame * 1000.0, PhaseTime, Game->GetRound(), Now - LastShot);
		}
		Play(Dt);
		break;

	case EScrapPhase::Shop:
	{
		const FString Tag = FString::Printf(TEXT("shop%d"), Game->GetRound());
		if (ShopStep == 0 && PhaseTime > 1.f)
		{
			Check(Run->Bolts > 0, FString::Printf(TEXT("earned bolts by shop %d (%d)"), Game->GetRound(), Run->Bolts));
			Shot(Tag + TEXT("_a"));
			ShopStep = 1;
		}
		else if (ShopStep == 1 && PhaseTime > 3.f)
		{
			if (bRich)
			{
				// Buy guns through the real shop until every slot is taken.
				for (int32 Try = 0; Try < 200 && Run->Weapons.Num() < UScrapBalance::Get().MaxWeapons; ++Try)
				{
					Run->Bolts = 5000;
					for (int32 i = 0; i < Run->Offers.Num(); ++i)
						if (Run->Offers[i].Kind == EScrapOfferKind::Weapon) Run->TryBuy(i);
					Run->TryReroll();
				}
				Run->Bolts = 60;
				Check(Run->Weapons.Num() == UScrapBalance::Get().MaxWeapons, TEXT("every weapon slot can be filled"));
			}
			const int32 Before = Run->Bolts, Cost = Run->GetRerollCost();
			if (Before >= Cost + 8)
			{
				Tap(EKeys::R);
				Check(Run->Bolts == Before - Cost, TEXT("R rerolls and charges"));
			}
			static const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
			for (int32 i = 0; i < Run->Offers.Num() && i < 5; ++i)
			{
				const FScrapOffer Offer = Run->Offers[i];
				const int32 Bolts = Run->Bolts;
				if (Offer.Price > Bolts || (Offer.Kind == EScrapOfferKind::Weapon && Run->Weapons.Num() >= UScrapBalance::Get().MaxWeapons)) continue;
				Tap(Keys[i]);
				Check(Run->Offers[i].bSold && Run->Bolts == Bolts - Offer.Price, FString::Printf(TEXT("bought %s for %d"), *Offer.Id.ToString(), Offer.Price));
			}
			ShopStep = 2;
		}
		else if (ShopStep == 2 && PhaseTime > 5.f) { Shot(Tag + TEXT("_b")); ShopStep = 3; }
		else if (ShopStep == 3 && PhaseTime > 7.f)
		{
			const int32 Round = Game->GetRound();
			Tap(EKeys::Enter);
			Check(Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == Round + 1, TEXT("Enter starts the next round"));
			Check(Run->HP == Run->GetMaxHP(), TEXT("health refills each round"));
			ShopStep = 4;
		}
		break;
	}

	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
		if (PhaseTime > 3.f) Shot(Phase == EScrapPhase::Victory ? TEXT("90_victory") : TEXT("90_gameover"));
		if (PhaseTime > 6.f)
		{
			if (bDie) Check(Phase == EScrapPhase::GameOver && Run->HP <= 0.f, TEXT("standing still loses the run"));
			else UE_LOG(LogScrap, Display, TEXT("BOT ended on round %d with %d kills"), Game->GetRound(), Run->Kills);
			const FString Why = Phase == EScrapPhase::Victory ? TEXT("VICTORY") : TEXT("DEFEAT");
			Tap(EKeys::Enter);
			Check(Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == 1 && Run->Kills == 0, TEXT("a new run starts clean"));
			Finish(Why);
		}
		break;

	default:
		break;
	}
}

void AScrapBot::Play(float Dt)
{
	AScrapGameMode* Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	AScrapController* PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	AScrapPlayer* Player = Cast<AScrapPlayer>(PC->GetPawn());
	const AScrapSwarm* Swarm = Game->GetSwarm();
	const FVector Me = Player->GetActorLocation();

	// Test the pause menu once, early in the first round.
	if (PauseStep == 0 && !bDie && PhaseTime > 4.f)
	{
		ReleaseAll();
		Tap(EKeys::Escape);
		PauseStep = 1;
		return;
	}
	if (PauseStep >= 1 && PauseStep < 60)
	{
		if (PauseStep == 20 && !PC->IsPauseMenuOpen())
		{
			const TSharedPtr<SWidget> Focus = FSlateApplication::Get().GetKeyboardFocusedWidget();
			UE_LOG(LogScrap, Display, TEXT("BOT note: Escape was lost. Focus is on %s, phase time %.2f"), Focus ? *Focus->GetTypeAsString() : TEXT("nothing"), PhaseTime);
		}
		if (PauseStep == 20) { Check(PC->IsPauseMenuOpen() && PC->IsPaused(), TEXT("Escape pauses")); Shot(TEXT("02_pause")); }
		if (PauseStep == 50) Tap(EKeys::Escape);
		if (PauseStep == 59) Check(!PC->IsPauseMenuOpen() && !PC->IsPaused(), TEXT("Escape resumes"));
		++PauseStep;
		return;
	}

	const FString Tag = FString::Printf(TEXT("round%d_"), Game->GetRound());
	const bool bFirst = Player->IsFirstPerson();
	ViewTimer += Dt;
	if (ViewTimer > (bDie ? 5.f : 7.f))
	{
		ViewTimer = 0.f;
		Hold(EKeys::LeftMouseButton, false);
		Tap(EKeys::V);
		return;
	}
	if (ViewTimer > 4.f && PhaseTime > 6.f && Swarm->GetEnemies().Num() >= 3) Shot(Tag + (bFirst ? TEXT("first") : TEXT("top")));
	if (bDie) return;

	// Move the mouse once in first person and see that the view turns, at a sane speed.
	if (bFirst && LookStep < 6 && ViewTimer > 0.5f)
	{
		if (LookStep == 0) LookYaw = PC->GetControlRotation().Yaw;
		if (LookStep < 4) MoveMouse(100.f);
		if (LookStep == 5)
		{
			const float Turned = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - LookYaw);
			Check(Turned > 5.f && Turned < 175.f, FString::Printf(TEXT("mouse turns the view (%.0f degrees for 400 pixels)"), Turned));
		}
		++LookStep;
		return;
	}

	// Held keys must really move the robot, in every round.
	if (Player->GetVelocity().Size2D() > 200.f) MovedInRound = Game->GetRound();
	if (PhaseTime > 9.f && MoveCheckedRound != Game->GetRound())
	{
		MoveCheckedRound = Game->GetRound();
		Check(MovedInRound == MoveCheckedRound, FString::Printf(TEXT("keys move the robot in round %d"), MoveCheckedRound));
	}

	// Steer away from nearby machines and the walls, towards loose bolts.
	FVector Want = -Me * FVector(1, 1, 0) / 2600.f;
	for (const FScrapEnemy& E : Swarm->GetEnemies())
	{
		const FVector Away = (Me - E.Pos) * FVector(1, 1, 0);
		const float Dist = FMath::Max(1.f, Away.Size());
		if (Dist < 620.f) Want += Away / Dist * FMath::Square(320.f / Dist);
	}
	float Closest = 1100.f;
	FVector ToBolt = FVector::ZeroVector;
	for (const FScrapDrop& D : Swarm->GetDrops())
	{
		const FVector To = (D.Pos - Me) * FVector(1, 1, 0);
		if (To.Size() < Closest) { Closest = To.Size(); ToBolt = To.GetSafeNormal(); }
	}
	Want += ToBolt * 0.6f;

	const FScrapEnemy* Target = Swarm->FindNearest(Me, 2600.f);
	if (bFirst && Target)
	{
		const FRotator Aim = (Swarm->EnemyCenter(*Target) - Player->GetEyeLocation()).Rotation();
		PC->SetControlRotation(FMath::RInterpConstantTo(PC->GetControlRotation(), Aim, Dt, 260.f));
	}
	Hold(EKeys::LeftMouseButton, bFirst && Target != nullptr);

	if (bFirst) Want = FRotator(0, -PC->GetControlRotation().Yaw, 0).RotateVector(Want);
	const float Dead = 0.12f;
	Hold(EKeys::W, Want.X > Dead);
	Hold(EKeys::S, Want.X < -Dead);
	Hold(EKeys::D, Want.Y > Dead);
	Hold(EKeys::A, Want.Y < -Dead);
}
