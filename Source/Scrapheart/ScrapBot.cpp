#include "ScrapBot.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/FileHelper.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "AudioMixerBlueprintLibrary.h"
#include "RHIStats.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "DynamicRHI.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapPad.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "Scrapheart.h"
#include "UI/SScrapRoot.h"
#include "UnrealClient.h"

namespace
{
	/** Rounds the tour visits. */
	const int32 TourStops[] = { 1, 5, 9, 13, 17, 20 };
}

int32 AScrapBot::NextSeed = 0;

AScrapBot::AScrapBot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AScrapBot::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Cmd = FCommandLine::Get();
	bTour = FParse::Param(Cmd, TEXT("ScrapBotTour"));
	bPictures = FParse::Param(Cmd, TEXT("ScrapBotPictures"));
	FParse::Value(Cmd, TEXT("ScrapBotPostcard="), PostcardYaw);
	bDie = FParse::Param(Cmd, TEXT("ScrapBotDie"));
	if (FString File; FParse::Value(Cmd, TEXT("ScrapBotCatalog="), File))
	{
		// What everything does, in the words of the shop. The strategy guide is made from it.
		FString Out;
		for (const FScrapItemDef& I : UScrapBalance::Get().Items) Out += I.Id.ToString() + TEXT("\t") + SScrapRoot::PictureOfItem(I) + TEXT("\t") + UScrapRun::DescribeItem(I).Replace(TEXT("\n"), TEXT(" / ")) + TEXT("\n");
		FFileHelper::SaveStringToFile(Out, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FPlatformMisc::RequestExit(false);
	}
	bSurvive = FParse::Param(Cmd, TEXT("ScrapBotSurvive"));
	bEndless = FParse::Param(Cmd, TEXT("ScrapBotEndless"));
	bNever = FParse::Param(Cmd, TEXT("ScrapBotNever"));
	bWatch = FParse::Param(Cmd, TEXT("ScrapBotWatch"));
	bScreens = FParse::Param(Cmd, TEXT("ScrapBotScreens"));
	bBites = FParse::Param(Cmd, TEXT("ScrapBotBites"));
	bRules = FParse::Param(Cmd, TEXT("ScrapBotRules"));
	bPictures |= bScreens;
	int32 Level = 0;
	if (FParse::Value(Cmd, TEXT("ScrapBotLevel="), Level)) UScrapSave::Get().PickedDifficulty = UScrapBalance::Get().DifficultyLevels[FMath::Clamp(Level, 1, UScrapBalance::Get().DifficultyLevels.Num()) - 1].Id;
	FString Map;
	if (FParse::Value(Cmd, TEXT("ScrapBotMap="), Map)) { StartMap = UScrapBalance::Get().FindMapIndex(FName(*Map)); UScrapSave::Get().PickedMap = UScrapBalance::Get().Maps[StartMap].Id; }
	if (bNever) UScrapSave::Get().Mode = EScrapMode::NeverEnding;
	FParse::Value(Cmd, TEXT("ScrapBotView="), View);
	if (!bTour) UScrapSave::Get().bStartFirstPerson = View != TEXT("top");
	FParse::Value(Cmd, TEXT("ScrapBotRound="), FirstRound);
	FParse::Value(Cmd, TEXT("ScrapBotRuns="), RunsLeft);
	FParse::Value(Cmd, TEXT("ScrapBotStop="), StopAfter);
	FParse::Value(Cmd, TEXT("ScrapBotRecord="), RecordFor);
	FParse::Value(Cmd, TEXT("ScrapBotSlot="), Slot);
	FParse::Value(Cmd, TEXT("ScrapBotGameSpeed="), GameSpeed);
	FString QueueFile;
	if (FParse::Value(Cmd, TEXT("ScrapBotQueue="), QueueFile)) bQueue = FFileHelper::LoadFileToStringArray(Queue, *QueueFile);
	FString Name;
	if (FParse::Value(Cmd, TEXT("ScrapBotCharacter="), Name)) Character = FName(*Name);
	float Speed = 1.f;
	FParse::Value(Cmd, TEXT("ScrapBotSpeed="), Speed);
	UGameplayStatics::SetGlobalTimeDilation(this, FMath::Clamp(Speed, 0.1f, 10.f));
	UE_LOG(LogScrap, Display, TEXT("BOT start (%s, speed %.1f)"), bTour ? TEXT("tour") : bDie ? TEXT("lose") : TEXT("play"), Speed);
}

void AScrapBot::Hold(const FKey& Key, bool bDown)
{
	if (Held.Contains(Key) == bDown) return;
	if (bDown) Held.Add(Key); else Held.Remove(Key);

	// Without graphics the viewport has no size and the engine drops its keys, so play keys go straight to the player.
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

bool AScrapBot::Click(const FString& Label, bool bDown, bool bUp)
{
	const TSharedPtr<SWidget> Button = PC->GetInterface() ? PC->GetInterface()->FindButton(Label) : nullptr;
	const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("ScrapBotClicks"));
	if (bTrace) UE_LOG(LogScrap, Display, TEXT("BOT looks for %s: %s, %s"), *Label, Button ? *Button->GetCachedGeometry().ToString() : TEXT("no such button"), *PC->GetInterface()->GetSelected());
	if (!Button) return false;
	const FGeometry& Geo = Button->GetCachedGeometry();
	if (Geo.GetLocalSize().IsNearlyZero()) return false; // never drawn, as when running without graphics
	const FVector2D At = FVector2D(Geo.LocalToAbsolute(Geo.GetLocalSize() * 0.5f));
	FSlateApplication& App = FSlateApplication::Get();
	const FPointerEvent Down(0, At, At, { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0, FModifierKeysState());
	const FPointerEvent Up(0, At, At, {}, EKeys::LeftMouseButton, 0, FModifierKeysState());
	App.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 3), {}, EKeys::Invalid, 0, FModifierKeysState()));
	if (bDown) App.ProcessMouseButtonDownEvent(nullptr, Down);
	if (bTrace)
		UE_LOG(LogScrap, Display, TEXT("BOT click %s at %.0f, %.0f: %s"), *Label, At.X, At.Y, *App.LocateWindowUnderMouse(At, App.GetInteractiveTopLevelWindows(), false).ToString());
	if (bUp) App.ProcessMouseButtonUpEvent(Up);
	return true;
}

void AScrapBot::MoveMouse(float X)
{
	PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), EKeys::MouseX, IE_Axis, X, false, FPlatformTime::Cycles64()));
}

void AScrapBot::TabClick(const FString& Tab) { Check(Click(Tab), Tab + TEXT(" can be given")); }

void AScrapBot::ReleaseAll()
{
	for (const FKey& Key : Held.Array()) Hold(Key, false);
}

void AScrapBot::Shot(const FString& Name)
{
	if ((!bTour && !bPictures) || Shots.Contains(Name)) return;
	LastShot = FPlatformTime::Seconds();
	Shots.Add(Name);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bot") / (Game->GetMapIndex() > 0 && Game->GetPhase() != EScrapPhase::MainMenu ? Game->GetMap().Id.ToString() + TEXT("_") : FString()) + Name + TEXT(".png"), true, false);
}

/** Follows the clanker from behind and below, looking towards the landmark of the map, without any menus in the way. */
void AScrapBot::Postcard()
{
	if (!PostcardCamera)
	{
		PostcardCamera = GetWorld()->SpawnActor<ACameraActor>();
		PostcardCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		PostcardCamera->GetCameraComponent()->SetFieldOfView(80.f);
	}
	const FVector Forward = FRotator(0, PostcardYaw, 0).Vector();
	PostcardCamera->SetActorLocationAndRotation(Player->GetActorLocation() - Forward * 520.f + FRotator(0, PostcardYaw + 90.f, 0).Vector() * 170.f + FVector(0, 0, 40.f), FRotator(9.f, PostcardYaw - 7.f, 0));
	if (PC->GetViewTarget() != PostcardCamera) PC->SetViewTarget(PostcardCamera);
	const FString Name = FString::Printf(TEXT("postcard_%s_%02d"), *Game->GetMap().Id.ToString(), FMath::FloorToInt32(PhaseTime / 4.f));
	if (PhaseTime < 6.f || Shots.Contains(Name)) return;
	Shots.Add(Name);
	LastShot = FPlatformTime::Seconds();
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bot") / Name + TEXT(".png"), false, false);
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
	const AScrapAudio* Audio = Game->GetAudio();
	FString Heard, Missing;
	for (const TPair<FName, int32>& C : Audio->GetCounts()) Heard += FString::Printf(TEXT(" %s=%d"), *C.Key.ToString(), C.Value);
	for (const FName& M : Audio->FindMissing()) Missing += TEXT(" ") + M.ToString();
	UE_LOG(LogScrap, Display, TEXT("BOT sounds:%s"), *Heard);
	Check(Missing.IsEmpty(), TEXT("every sound file exists") + Missing);
	if (const FScrapJournal& J = Game->Journal; J.IsOpen())
	{
		FString Written;
		FFileHelper::LoadFileToString(Written, *J.GetFile());
		Check(Written.Contains(TEXT("\"e\":\"start\"")) && Written.Contains(TEXT("\"e\":\"round\"")) && (Game->GetPhase() != EScrapPhase::GameOver && Game->GetPhase() != EScrapPhase::Victory || Written.Contains(TEXT("\"e\":\"end\""))), TEXT("the run is written to the play log"));
		// Saving included. A frame lasts 16 ms at 60 frames a second.
		const double Each = J.Cost / FMath::Max(1, J.Ticks) * 1000.0;
		// A short run is mostly the saving at the start and the end, which says nothing about a frame.
		if (!bScreens && J.Ticks > 3000) Check(Each < 0.25, FString::Printf(TEXT("the play log costs next to nothing (%.4f ms a frame, %d characters)"), Each, Written.Len()));
	}
	UE_LOG(LogScrap, Display, TEXT("BOT RESULT: %s, %s, round %d, %d failed checks, %.0f s real time"), *Why, *Run->CharacterId.ToString(), Game->GetRound(), Failures, RealTime);
	PC->QuitGame();
}

void AScrapBot::ReportRound()
{
	FString Guns;
	for (const FScrapOwnedWeapon& W : Run->Weapons) Guns += FString::Printf(TEXT(" %s%d"), *W.Id.ToString(), W.Tier);
	if (!Game->IsEndless() && !bTrial)
	{
		FString Shares;
		for (const FScrapOwnedWeapon& W : Run->Weapons) Shares += FString::Printf(TEXT(" %s:%.0f/%d"), *W.Id.ToString(), W.RoundDamage, W.RoundKills);
		UE_LOG(LogScrap, Display, TEXT("BOT HARVEST %d: %d of %d, boxes waiting %d, earned %d | other:%.0f/%d%s"), Game->GetRound(), Game->GetHarvested(), Game->GetHarvestLeft(), Run->PendingBoxes, Run->BoltsEarned - EarnedBefore, Run->OtherDamage, Run->OtherKills, *Shares);
		const float Dealt = Run->DamageDealt - DealtBefore;
		if (FMath::Abs(Run->GetRoundDamage() - Dealt) > 2.f + Dealt * 0.01f || Run->GetRoundKills() != Run->Kills - KillsBefore)
			Check(false, FString::Printf(TEXT("damage and kills per weapon add up (%.0f of %.0f, %d of %d)"), Run->GetRoundDamage(), Dealt, Run->GetRoundKills(), Run->Kills - KillsBefore));
	}
	static const TCHAR* const Places[] = { TEXT("open"), TEXT("wall"), TEXT("corner") };
	UE_LOG(LogScrap, Display, TEXT("BOT PLACE open:%.0f wall:%.0f corner:%.0f died:%s"), PlaceTime[0], PlaceTime[1], PlaceTime[2], Game->GetPhase() == EScrapPhase::GameOver ? Places[GetPlace()] : TEXT("no"));
	if (Run->GetCharacter().bStandToAttack) Check(FiredMoving == 0, FString::Printf(TEXT("only attacks while standing still (%d standing, %d moving)"), FiredStanding, FiredMoving));
	FiredStanding = FiredMoving = 0;
	UE_LOG(LogScrap, Display, TEXT("BOT ROUND %d: %.0f s, lowest HP %.0f%%, took %.0f of %.0f, killed %d, earned %d, dealt %.0f, peak %d enemies, frame %.1f ms avg %.0f worst (game %.1f, draw %.1f, gpu %.1f) |%s"),
		Game->GetRound(), PhaseTime, LowestHP * 100.f, DamageTaken, Run->GetMaxHP(), Run->Kills - KillsBefore, Run->BoltsEarned - EarnedBefore, Run->DamageDealt - DealtBefore,
		MostEnemies, Frames ? FrameSum / Frames * 1000.0 : 0.0, WorstFrame * 1000.0,
		GameSum / FMath::Max(1, Frames), RenderSum / FMath::Max(1, Frames), GpuSum / FMath::Max(1, Frames), *Guns);
	if (Run->GetPerk(EScrapPerk::ChickenGold) > 0.f && Run->GetPerk(EScrapPerk::Chicken) > 0.f && !Game->IsEndless())
	{
		// Pausing stops the chicken, but not PhaseTime, which starts a frame or two late. On a sped up tour those are long.
		const int32 Gold = Game->GetSwarm()->GoldBolts;
		Check(Gold >= PhaseTime - 7.f && Gold <= PhaseTime + 3.f, FString::Printf(TEXT("the golden chicken drops a bolt a second (%d in %.0f s)"), Gold, PhaseTime));
	}
	// How strong it was at this point, so the strategy guide can say what a winning run looks like.
	if (bQueue && !bTrial)
	{
		int32 Tiers = 0;
		for (const FScrapOwnedWeapon& W : Run->Weapons) Tiers += W.Tier;
		FString Bench = FString::Printf(TEXT("%d Weapons:%d Tiers:%d Level:%d"), Game->GetRound(), Run->Weapons.Num(), Tiers, Run->Level);
		for (const EScrapStat Stat : { EScrapStat::Damage, EScrapStat::Melee, EScrapStat::Ranged, EScrapStat::Fire, EScrapStat::Engineering, EScrapStat::AttackSpeed, EScrapStat::CritChance, EScrapStat::MaxHP, EScrapStat::Armor, EScrapStat::Dodge, EScrapStat::Regen, EScrapStat::LifeSteal, EScrapStat::Speed, EScrapStat::Luck, EScrapStat::EnemyDamage })
			Bench += FString::Printf(TEXT(" %s:%.0f"), *StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Stat)), Run->GetStat(Stat));
		UE_LOG(LogScrap, Display, TEXT("BOT BENCH %s"), *Bench);
	}
}

void AScrapBot::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bDone) return;
	if (GameSpeed > 1 && Game && Game->GetPhase() == EScrapPhase::Combat && Game->GetSteps() != GameSpeed) Game->SetGameSpeed(GameSpeed);
	if (RecordFor > 0.f)
	{
		if (!bRecording)
		{
			// Only ever record from the silent renderer, never through the speakers.
			if (UAudioMixerBlueprintLibrary::GetAudioDeviceRenderMode(this) != EAudioDeviceRenderMode::Deterministic)
			{
				Check(false, TEXT("sound is rendered silently"));
				FPlatformMisc::RequestExit(false);
				return;
			}
			bRecording = true;
			UAudioMixerBlueprintLibrary::StartRecordingOutput(this, RecordFor);
		}
		else if ((RecordFor -= Dt) <= 0.f)
		{
			UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Slot, FString());
			UE_LOG(LogScrap, Display, TEXT("BOT note: sound recorded"));
		}
	}
	const double Now = FPlatformTime::Seconds();
	const double Frame = LastStamp > 0.0 ? Now - LastStamp : 0.0;
	LastStamp = Now;
	RealTime += Frame;

	Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	PC = Cast<AScrapController>(UGameplayStatics::GetPlayerController(this, 0));
	Player = PC ? Cast<AScrapPlayer>(PC->GetPawn()) : nullptr;
	if (!Game || !Player) return;
	Run = Game->GetRun();
	const EScrapPhase Phase0 = Game->GetPhase();
	if (bTrial && Phase0 == EScrapPhase::Combat) Run->PendingLevels = Run->PendingBoxes = 0;
	if (RealTime > 420.f) { Check(false, TEXT("finished in time")); Finish(TEXT("TIMEOUT")); return; }

	const EScrapPhase Phase = Game->GetPhase();
	if (Phase != LastPhase)
	{
		if (LastPhase == EScrapPhase::Combat) ReportRound();
		LastPhase = Phase;
		PhaseTime = StepTime = 0.f;
		Step = 0;
		ReleaseAll();
		if (Phase == EScrapPhase::Combat)
		{
			LowestHP = 1.f; LastHP = Run->HP; DamageTaken = 0.f;
			KillsBefore = Run->Kills; EarnedBefore = Run->BoltsEarned; DealtBefore = Run->DamageDealt;
			MostEnemies = Frames = 0;
			for (float& T : PlaceTime) T = 0.f;
			Spin = 0.f;
			FrameSum = WorstFrame = GameSum = RenderSum = GpuSum = 0.0;
			ViewTimer = 0.f;
			if (bSurvive) Run->Weapons.Reset();
			if (Game->IsEndless()) Run->AddStat(EScrapStat::ExtraLives, -Run->GetStat(EScrapStat::ExtraLives));
			else if (bTour || bSurvive || bEndless || (bPictures && !bDie)) Run->AddStat(EScrapStat::ExtraLives, 99.f); // the tour must see every stop
		}
	}
	PhaseTime += Dt;
	StepTime += Dt;
	if (bScreens) { if (PhaseTime > 1.f || ScreenAt > 0) TickScreens(); return; }
	if (bWatch) { TickWatch(Phase); return; }
	if (bBites) { if (PhaseTime > 1.f || BiteCase >= 0) TickBites(); return; }
	if (bRules) { if (PhaseTime > 1.f || RuleTime > 0.f || RuleCase > 0) TickRules(); return; }
	if (Phase == EScrapPhase::Combat && StopAfter > 0.f && (Played += Dt) > StopAfter)
	{
		ReportRound();
		Finish(TEXT("STOPPED EARLY"));
		return;
	}

	if (bTour && (Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot || Phase == EScrapPhase::Shop)) LookForFlash();
	switch (Phase)
	{
	case EScrapPhase::MainMenu:
		TickMenus();
		break;

	case EScrapPhase::Combat:
		Survived += Dt;
		if (PostcardYaw > -900.f) Postcard();
		if (!PC->IsPauseMenuOpen())
		{
			// Screenshots stall the game, so those frames are left out.
			if (Now - LastShot > 1.0) {
				GameSum += FPlatformTime::ToMilliseconds(GGameThreadTime);
				RenderSum += FPlatformTime::ToMilliseconds(GRenderThreadTime);
				GpuSum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
				++Frames; FrameSum += Frame; WorstFrame = FMath::Max(WorstFrame, Frame); }
			DamageTaken += FMath::Max(0.f, LastHP - Run->HP);
			LowestHP = FMath::Min(LowestHP, Run->HP / Run->GetMaxHP());
			if ((bTour || bSurvive || (bEndless && !Game->IsEndless())) && Run->HP < Run->GetMaxHP() * 0.7f) Run->Heal(9999.f);
			LastHP = Run->HP;
			PlaceTime[GetPlace()] += Dt;
			MostEnemies = FMath::Max(MostEnemies, Game->GetSwarm()->GetEnemies().Num());
		}
		if (Game->IsEndless() && Game->GetEndlessTime() > (bTour ? 14.f : 600.f) && !PC->IsPauseMenuOpen())
		{
			Shot(TEXT("11_endless"));
			if (!bTour || Game->GetEndlessTime() > 16.f) Game->HitPlayer(99999.f, FVector::ZeroVector); // long enough
			if (Game->GetPhase() != EScrapPhase::Combat) break;
		}
		if (bTour && BoxesOpened == 0 && Run->PendingBoxes == 0 && PhaseTime > 5.f) Run->PendingBoxes = 2;
		Play(Dt);
		break;

	case EScrapPhase::LevelUp:
		TickLevelUp();
		break;

	case EScrapPhase::Loot:
		TickLoot();
		break;

	case EScrapPhase::Special:
		TickSpecialPick();
		break;

	case EScrapPhase::Shop:
		if (bTour) TickTourShop(); else TickPlainShop();
		break;

	case EScrapPhase::GameOver:
	case EScrapPhase::Victory:
		if (PhaseTime > 2.5f) Shot(Phase == EScrapPhase::Victory ? TEXT("90_victory") : TEXT("91_gameover"));
		if (PhaseTime < 4.f) break;
		if (!bTour && !bDie)
		{
			if (bEndless && Phase == EScrapPhase::Victory)
			{
				const int32 Wins = UScrapSave::Get().Wins.FindRef(Run->CharacterId);
				Tap(EKeys::C);
				Run->AddStat(EScrapStat::MaxHP, 400.f); // it has to last a little, as the records are what is checked
				Run->Heal(9999.f);
				Check(Wins == 1 && Game->IsEndless() && Run->bNoPauses && Run->PendingLevels == 0 && Run->PendingBoxes == 0, TEXT("the win is saved and endless begins, without level ups and boxes"));
				break;
			}
			if (bEndless || bNever)
			{
				const FScrapRecord R = UScrapSave::Get().GetRecord(Game->GetMode(), UScrapSave::LevelKey("Normal", Game->GetMap().Id));
				Check(Game->IsEndless() && R.Longest == Game->GetEndlessTime() && R.Longest > 5.f && R.Runs == 1 && R.Wins == (bEndless ? 1 : 0), FString::Printf(TEXT("the time survived is recorded once (%s, threat %.1f)"), *UScrapRun::FormatTime(R.Longest), Game->GetThreat()));
				Check(R.Top.Num() == 1 && R.Top[0].Score == Game->GetScore() && R.HighScore > 0, FString::Printf(TEXT("the score is recorded (%d)"), R.HighScore));
				// After round 20 nothing stops the fight any more. Never Ending keeps its level ups.
				if (bNever) Check(LevelsPicked > 0 && Run->Level >= LevelsPicked, FString::Printf(TEXT("levels were gained and picked (%d)"), LevelsPicked));
				else Check(Run->PendingLevels == 0 && Run->PendingBoxes == 0, TEXT("endless brings no level ups or boxes"));
				Tap(EKeys::C);
				Check(Game->GetPhase() == EScrapPhase::GameOver, TEXT("endless cannot be continued"));
				Finish(bNever ? TEXT("NEVER ENDING DONE") : TEXT("ENDLESS DONE"));
				return;
			}
			if (Game->GetMapIndex() > 0 && Game->GetRound() >= 6 && !bQueue)
			{
				const AScrapSwarm* W = Game->GetSwarm();
				Check(W->TrapsOpened > 0 && W->PoolsMade > 0 && W->TricksDone > 0, FString::Printf(TEXT("this map fights back (%d traps, %d burning or toxic pools, %d tricks)"), W->TrapsOpened, W->PoolsMade, W->TricksDone));
			}
			if (Game->GetRound() >= 6 && FirstRound == 1 && !bQueue) Check(UScrapSave::Get().GetTotal("DataCenters") > 0, FString::Printf(TEXT("data centers were found and broken (%.0f, with %.0f boxes)"), UScrapSave::Get().GetTotal("DataCenters"), UScrapSave::Get().GetTotal("Boxes")));
			FString Owned;
			for (const FScrapOwnedWeapon& W : Run->Weapons) Owned += FString::Printf(TEXT(" #%s:%d"), *W.Id.ToString(), W.Tier);
			if (!Run->Special.IsNone()) Owned += TEXT(" $") + Run->Special.ToString();
			for (const TPair<FName, int32>& I : Run->Items) Owned += FString::Printf(TEXT(" %s*%d"), *I.Key.ToString(), I.Value);
			FString Hurt;
			for (const TPair<FName, float>& H : Game->HurtBy) Hurt += FString::Printf(TEXT(" %s:%.0f"), *H.Key.ToString(), H.Value);
			UE_LOG(LogScrap, Display, TEXT("BOT HURT by=%s |%s"), Phase == EScrapPhase::GameOver ? *Game->GetKilledBy().Replace(TEXT(" "), TEXT("_")) : TEXT("-"), *Hurt);
			UE_LOG(LogScrap, Display, TEXT("BOT FINAL character=%s round=%d won=%d level=%s map=%s view=%s tag=%s alive=%.0f dealt=%.0f earned=%d |%s"), *Run->CharacterId.ToString(), Game->GetRound(), Phase == EScrapPhase::Victory ? 1 : 0,
				*UScrapSave::Get().PickedDifficulty.ToString(), *Game->GetMap().Id.ToString(), Player->IsFirstPerson() ? TEXT("first") : TEXT("top"), QueueTag.IsEmpty() ? TEXT("-") : *QueueTag, Survived, Run->DamageDealt, Run->BoltsEarned, *Owned);
			if (bQueue)
			{
				if (!NextInQueue()) { ReportShops(); Finish(TEXT("QUEUE DONE")); }
				return;
			}
			if (bSurvive)
			{
				Check(Phase == EScrapPhase::Victory && !Game->WasBossKilled(), TEXT("outlasting the boss clock wins"));
				Tap(EKeys::Enter);
				Check(Game->GetPhase() == EScrapPhase::MainMenu && PC->GetInterface()->GetPage() == EScrapPage::Characters, TEXT("New run after a win goes to choosing a clanker"));
				Finish(TEXT("SURVIVED"));
				return;
			}
			if (--RunsLeft > 0)
			{
				if (View.IsEmpty()) UScrapSave::Get().bStartFirstPerson = !UScrapSave::Get().bStartFirstPerson;
				const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
				const int32 Who = All.IndexOfByPredicate([this](const FScrapCharacterDef& C) { return C.Id == Run->CharacterId; });
				Game->StartRunAt(FirstRound, All[(Who + 1) % All.Num()].Id);
				break;
			}
		}
		if (bDie) Check(Phase == EScrapPhase::GameOver && Run->HP <= 0.f, TEXT("standing still loses the run"));
		if (bDie)
		{
			UScrapSave& Save = UScrapSave::Get();
			if (Game->CountsForStats())
			{
				Check(Save.BestRound.Contains(Run->CharacterId), TEXT("an honest loss is recorded"));
				Save.BestRound.Remove(Run->CharacterId);
				const int32 Round = Game->GetRound();
				if (PC->GetInterface()->GetPage() == EScrapPage::None) Tap(EKeys::C);
				Check(PC->GetInterface()->GetPage() == EScrapPage::ContinueWarning && Game->GetPhase() == EScrapPhase::GameOver && Game->CountsForStats(), TEXT("continuing asks first"));
				if (bPictures && !Shots.Contains(TEXT("15_continue"))) { Shot(TEXT("15_continue")); Save.BestRound.Add(Run->CharacterId, 1); break; }
				Tap(EKeys::Escape);
				Check(PC->GetInterface()->GetPage() == EScrapPage::None && Game->GetPhase() == EScrapPhase::GameOver, TEXT("saying no goes back"));
				Tap(EKeys::C);
				Tap(EKeys::Enter);
				Check((Game->GetPhase() == EScrapPhase::Shop || Game->GetPhase() == EScrapPhase::LevelUp) && Game->IsRetry() && Game->GetRound() == Round - 1 && Run->PendingLevels == 0 && Run->HP == Run->GetMaxHP() && !Game->CountsForStats(), TEXT("continuing goes to the shop, with the lost round next"));
				break;
			}
			Check(!Save.BestRound.Contains(Run->CharacterId), TEXT("a continued run is not recorded"));
		}
		if (bTour && Phase == EScrapPhase::Victory)
		{
			bTourWon = true;
			Check(UScrapSave::Get().GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(Game->GetLevel().Id, Game->GetMap().Id)).WinsBy.FindRef(Run->CharacterId) > 0, TEXT("the win is recorded under its difficulty"));
			Check(Click(TEXT("Endless")), TEXT("endless can be chosen after a win"));
			break;
		}
		if (bTour && !bTourNew)
		{
			bTourNew = true;
			Check(Game->IsEndless() && UScrapSave::Get().GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(UScrapSave::Get().PickedDifficulty, Game->GetMap().Id)).Longest > 1.f, TEXT("endless time is recorded"));
			// Now lose on purpose, to see that screen again.
			bTour = false;
			const FName Who = Run->CharacterId;
			const int32 Map = Game->GetMapIndex();
			Check(Click(TEXT("Restart run")) && Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == 1 && Run->Kills == 0, TEXT("clicking Restart run starts clean"));
			Check(Run->CharacterId == Who && Game->GetMapIndex() == Map, TEXT("with the same clanker and map"));
			bTour = true;
			Run->TakeHit(0.f, GetWorld()->GetTimeSeconds() - 100.f);
			Game->HitPlayer(99999.f, FVector::ZeroVector);
			if (Game->GetPhase() == EScrapPhase::Combat) Game->HitPlayer(99999.f, FVector::ZeroVector);
			break;
		}
		{
			const FString Why = Phase == EScrapPhase::Victory ? TEXT("VICTORY") : bTour ? TEXT("TOUR DONE") : TEXT("DEFEAT");
			const int32 Round = Game->GetRound();
			UE_LOG(LogScrap, Display, TEXT("BOT ended on round %d of %d with %d kills"), Round, Game->GetRoundCount(), Run->Kills);
			if (bTour) Check(SpecialsUsed >= 3, FString::Printf(TEXT("specials charge and fire (%d times)"), SpecialsUsed));
			if (bTour) Check(FlashLooks > 20, FString::Printf(TEXT("new screens were looked at in their first frame (%d)"), FlashLooks));
			if (bTour) Check(bTourWon, TEXT("the tour reached the boss and won"));
			if (bTour) Check(Click(TEXT("Main menu")) && Game->GetPhase() == EScrapPhase::MainMenu, TEXT("clicking Main menu goes back"));
			if (bTour) { bTourEnd = true; break; } // one last look at the records
			else if (Phase == EScrapPhase::Victory)
			{
				Tap(EKeys::Enter);
				Check(Game->GetPhase() == EScrapPhase::MainMenu && PC->GetInterface()->GetPage() == EScrapPage::Characters, TEXT("New run after a win goes to choosing a clanker"));
			}
			else { Tap(EKeys::Enter); Check(Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == 1 && Run->Kills == 0 && Game->CountsForStats(), TEXT("a new run starts clean")); }
			Finish(Why);
		}
		break;

	default:
		break;
	}
}

/** A screen that was just made has to look right in its very first frame, and the popup of a weapon or stat must not jump. */
void AScrapBot::LookForFlash()
{
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	TMap<const SWidget*, TPair<FString, FSlateRect>> Now;
	if (bFlashDue && UI->GetBuilds() == FlashBuilds)
	{
		UI->FindSpots(Now);
		TArray<FString> Wrong;
		for (const auto& [Widget, Spot] : Now)
		{
			const TPair<FString, FSlateRect>* Was = FlashSpots.Find(Widget);
			const FSlateRect A = Was ? Was->Value : FSlateRect(), &B = Spot.Value;
			if (FMath::Abs(A.Left - B.Left) + FMath::Abs(A.Top - B.Top) + FMath::Abs(A.Right - B.Right) + FMath::Abs(A.Bottom - B.Bottom) > 4.f) Wrong.Add(Spot.Key);
		}
		++FlashLooks;
		if (Wrong.Num() > 0) Check(false, FString::Printf(TEXT("the first frame of a new screen is right (%d of %d things were elsewhere, such as %s)"), Wrong.Num(), Now.Num(), *Wrong[0]));
	}
	bFlashDue = false;
	if (UI->GetBuilds() != FlashBuilds)
	{
		if (!UI->IsDrawn()) return; // the game made it just now
		FlashBuilds = UI->GetBuilds();
		FlashSpots.Reset();
		UI->FindSpots(FlashSpots);
		bFlashDue = true;
		if (!FlashTip.IsEmpty() && FlashTip == UI->GetTip() && !FlashTipAt.Equals(UI->GetTipAt(), 2.0)) Check(false, FString::Printf(TEXT("the popup stays in place (%s went from %s to %s)"), *FlashTip, *FlashTipAt.ToString(), *UI->GetTipAt().ToString()));
	}
	FlashTip = UI->GetTip();
	FlashTipAt = UI->GetTipAt();
}

void AScrapBot::LookForShaking()
{
	TMap<const SWidget*, TPair<FString, FSlateRect>> Now;
	PC->GetInterface()->FindSpots(Now);
	for (const auto& [Widget, Spot] : Now)
	{
		const TPair<FString, FSlateRect>* Was = Spots.Find(Widget);
		if (!Was || Was->Key != Spot.Key) continue;
		const FSlateRect &A = Was->Value, &B = Spot.Value;
		if (A.GetSize().IsNearlyZero() || B.GetSize().IsNearlyZero()) continue; // not drawn yet
		const float Moved = FMath::Max(FMath::Max(FMath::Abs(A.Left - B.Left), FMath::Abs(A.Top - B.Top)), FMath::Max(FMath::Abs(A.Right - B.Right), FMath::Abs(A.Bottom - B.Bottom)));
		const FString Name = FString::Printf(TEXT("%d %s"), ScreenAt, *Spot.Key);
		int32& Times = Moves.FindOrAdd(Name);
		Times = Moved < 0.02f ? 0 : Times + 1;
		if (Times < 3 || Shakes.Contains(Name)) continue; // text may still settle once, when a screen has just opened
		Shakes.Add(Name);
		UE_LOG(LogScrap, Display, TEXT("BOT note: shakes by %.2f (screen %d): %s"), Moved, ScreenAt, *Spot.Key);
	}
	Spots = MoveTemp(Now);
}

void AScrapBot::TickScreens()
{
	// Watch the home screen for a moment first, then every other screen once it has been drawn.
	if (ScreenAt == 0 && HomeFrames < 90)
	{
		const TSharedPtr<SScrapRoot> UI0 = PC->GetInterface();
		if (++HomeFrames > 10) LookForShaking();
		if (HomeFrames == 90) Check(UI0->FindButton(TEXT("Download")).IsValid(), TEXT("the main menu says when a newer version is out"));
		if (HomeFrames > 40 && HomeFrames <= 56) Shot(FString::Printf(TEXT("home_%02d"), HomeFrames - 40));
		return;
	}
	if (++ScreenWait == 3) { Spots.Reset(); Moves.Reset(); }
	if (ScreenWait >= 3) LookForShaking();
	if (ScreenWait < 7) return; // a new screen has to be drawn first
	ScreenWait = 0;
	const UScrapBalance& B = UScrapBalance::Get();
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	const int32 Clankers = B.Characters.Num();
	TArray<FScrapOffer> All;
	for (int32 Tier = UScrapRun::MaxTier; Tier > 0; --Tier) for (const FScrapWeaponDef& W : B.Weapons) { FScrapOffer O; O.Kind = EScrapOfferKind::Weapon; O.Id = W.Id; O.Tier = Tier; O.Price = Tier == UScrapRun::MaxTier ? 1234 : 17 * Tier; All.Add(O); }
	for (const FScrapItemDef& I : B.Items) { FScrapOffer O; O.Id = I.Id; O.Tier = I.Tier; O.Price = 1234; All.Add(O); }
	const int32 Pages = FMath::DivideAndRoundUp(All.Num(), 5), Bosses = B.Maps.Num() * B.DifficultyLevels.Num();
	const int32 AtShop = Clankers + 2, AtLoot = AtShop + Pages, AtBoss = AtLoot + B.Items.Num(), AtEnd = AtBoss + Bosses;
	auto Look = [&](const FString& Where, const FString& Picture)
	{
		bool bNew = false;
		for (const FString& M : UI->FindMisfits()) if (!Misfits.Contains(M)) { Misfits.Add(M); bNew = true; UE_LOG(LogScrap, Display, TEXT("BOT note: %s: %s"), *Where, *M); }
		// Here every stat has to be in sight without scrolling.
		if (Where.StartsWith(TEXT("box_")) || Where.StartsWith(TEXT("levelup_")))
			if (!UI->AreStatsWhole() && !Misfits.Contains(TEXT("stats"))) { Misfits.Add(TEXT("stats")); UE_LOG(LogScrap, Display, TEXT("BOT note: %s: not all stats are in sight"), *Where); }
		if (bNew || !Picture.IsEmpty()) Shot(TEXT("fit_") + (Picture.IsEmpty() ? Where : Picture));
	};
	auto Shelf = [&](int32 Page)
	{
		Run->Offers.Reset();
		for (int32 i = Page * 5; i < FMath::Min(All.Num(), Page * 5 + 5); ++i) Run->Offers.Add(All[i]);
		Run->Bolts = 99999;
		UI->ShowNotice(FString());
	};
	const int32 Now = ScreenAt++;
	if (Now == 0) UI->OpenPage(EScrapPage::Characters);
	else if (Now <= Clankers)
	{
		if (Now > 1) Look(TEXT("clanker_") + UI->GetChosen().ToString(), FString());
		if (UI->GetChosen() == "Cooper" && !Shots.Contains(TEXT("fit_clanker_Cooper"))) { Shot(TEXT("fit_clanker_Cooper")); --ScreenAt; return; }
		Tap(EKeys::D);
	}
	else if (Now == Clankers + 1)
	{
		Look(TEXT("clanker_last"), FString());
		Game->StartRunAt(19, "Octave");
		for (const FScrapItemDef& I : B.Items) if (I.Perk != EScrapPerk::StartHurt) { FScrapOffer O; O.Id = I.Id; O.Tier = I.Tier; Run->Grant(O); }
		Run->Special = B.Specials[0].Id;
		Run->bHurtNext = true;
		Game->ShowForTest(19, EScrapPhase::Shop);
		Tap(EKeys::Gamepad_DPad_Up);
		Shelf(0);
	}
	else if (Now < AtLoot)
	{
		const int32 Page = Now - AtShop;
		Look(FString::Printf(TEXT("shop_%02d"), Page), Page == 0 || Page == Pages - 1 ? FString::Printf(TEXT("shop_%02d"), Page) : FString());
		if (Page + 1 < Pages) Shelf(Page + 1);
		else { Run->PendingBoxes = 9; Run->LootItem = B.Items[0].Id; Game->ShowForTest(19, EScrapPhase::Loot); }
	}
	else if (Now < AtBoss)
	{
		const int32 i = Now - AtLoot;
		Look(TEXT("box_") + B.Items[i].Id.ToString(), FString());
		if (i + 1 < B.Items.Num()) { Run->LootItem = B.Items[i + 1].Id; UI->Rebuild(); }
	}
	else if (Now <= AtEnd)
	{
		// The button that leads to the boss, with every name it can have.
		const int32 i = Now - AtBoss;
		if (i == 1 && HomeFrames < 110) { ++HomeFrames; --ScreenAt; return; } // pictures load in the background the first time
		if (i > 0) Look(FString::Printf(TEXT("boss_%02d"), i - 1), i == Bosses ? FString() : i == 1 || Game->GetBoss()->DisplayName.Len() > 18 ? TEXT("boss_") + Game->GetBoss()->DisplayName.Replace(TEXT(" "), TEXT("")) : FString());
		if (i > 0) Check(Game->GetBossesOf(20).Num() == 1 + Game->GetLevel().MiniBosses.FilterByPredicate([](const FScrapMiniBoss& M) { return M.Round == 20; }).Num(), TEXT("the shop knows who comes in round 20"));
		if (i == Bosses) { Game->ShowForTest(20, EScrapPhase::Victory); return; }
		UScrapSave::Get().PickedMap = B.Maps[i / B.DifficultyLevels.Num()].Id;
		UScrapSave::Get().PickedDifficulty = B.DifficultyLevels[i % B.DifficultyLevels.Num()].Id;
		Game->StartRunAt(19, "Octave");
		for (const FScrapItemDef& I : B.Items) { FScrapOffer O; O.Id = I.Id; O.Tier = I.Tier; Run->Grant(O); if (I.MaxOwned != 1) Run->Grant(O); }
		Run->Special = B.Specials[0].Id;
		Game->ShowForTest(19, EScrapPhase::Shop);
	}
	else switch (Now - AtEnd)
	{
	case 1: Look(TEXT("victory"), TEXT("victory")); break;
	case 2: Tap(EKeys::Down); break; // from the controller to the keyboard, which draws the screen again
	case 3: { const float Was = UI->GetItemScroll(); for (int32 i = 0; i < 8; ++i) Tap(EKeys::Down); Check(UI->GetItemScroll() > Was + 100.f, FString::Printf(TEXT("the arrow keys scroll the table on the last screen (%.0f to %.0f)"), Was, UI->GetItemScroll())); break; }
	case 4: Shot(TEXT("fit_victory_down")); Game->ShowForTest(13, EScrapPhase::GameOver); break;
	case 5: Look(TEXT("gameover"), TEXT("gameover")); Game->ShowForTest(19, EScrapPhase::Shop); break;
	case 6: UI->OpenPage(EScrapPage::Items); break;
	case 7: Look(TEXT("owned"), TEXT("owned")); UI->ClosePage(); PC->SetPauseMenu(true); break;
	case 8:
	{
		// Level ups with every stat there is, three at a time, in every rarity.
		if (LevelUpAt == 0) { Look(TEXT("pause"), TEXT("pause")); PC->SetPauseMenu(false); }
		else if (LevelUpAt < 50) Look(FString::Printf(TEXT("levelup_%d"), LevelUpAt), LevelUpAt == 2 ? TEXT("levelup") : FString());
		const int32 Stats = static_cast<int32>(EScrapStat::Count);
		if (LevelUpAt * 3 >= Stats)
		{
			const int32 Kinds = B.Specials.Num();
			if (LevelUpAt == 200) { Look(TEXT("special_b"), TEXT("special")); LevelUpAt = 201; --ScreenAt; break; }
			if (LevelUpAt == 201) { Game->StartRunAt(3, "Pip"); break; }
			Run->SpecialChoices.Reset();
			for (int32 i = 0; i < 3; ++i) Run->SpecialChoices.Add(B.Specials[(i + (LevelUpAt < 50 ? 0 : 2)) % Kinds].Id);
			if (LevelUpAt < 50) { Game->ShowForTest(10, EScrapPhase::Special); LevelUpAt = 50; } else { Look(TEXT("special_a"), FString()); UI->Rebuild(); LevelUpAt = 200; }
			--ScreenAt;
			break;
		}
		Run->PendingLevels = 3;
		Run->LevelChoices.Reset();
		for (int32 i = 0; i < 3; ++i)
		{
			FScrapLevelChoice& C = Run->LevelChoices.AddDefaulted_GetRef();
			C.Mod.Stat = static_cast<EScrapStat>((LevelUpAt * 3 + i) % Stats);
			C.Mod.Amount = 12.f;
			C.Tier = 1 + (LevelUpAt + i) % 4;
		}
		if (++LevelUpAt == 1) Game->ShowForTest(19, EScrapPhase::LevelUp); else UI->Rebuild();
		--ScreenAt;
		break;
	}
	// The red edges: a hit at full health, a hit when nearly scrapped, and the glow that stays.
	case 9: Run->HP = Run->GetMaxHP(); Player->HurtFlash = 1.f; Shot(TEXT("hurt_1_healthy")); break;
	case 10: Run->HP = Run->GetMaxHP() * 0.15f; Player->HurtFlash = 1.f; Shot(TEXT("hurt_2_low")); break;
	case 11: Run->HP = Run->GetMaxHP() * 0.15f; Player->HurtFlash = 0.f; Shot(TEXT("hurt_3_glow")); break;
	case 12: Run->HP = Run->GetMaxHP(); PC->SetPauseMenu(true); UI->OpenPage(EScrapPage::Help); break;
	default:
	{
		// Every tab of the help, with every page in it.
		static const TCHAR* const Tabs[] = { TEXT("weapons"), TEXT("items"), TEXT("specials"), TEXT("sets"), TEXT("enemies"), TEXT("clankers"), TEXT("guide") };
		const int32 Tab = UI->GetHelpTab();
		Look(FString::Printf(TEXT("help_%s"), Tabs[Tab]), FString());
		if (Now - AtEnd < 21) { Tap(EKeys::D); break; }
		PC->SetPauseMenu(false);
		Check(Shakes.IsEmpty(), FString::Printf(TEXT("nothing in the menus shakes (%d things do, see the notes)"), Shakes.Num()));
		Check(Misfits.IsEmpty(), FString::Printf(TEXT("all text fits (%d problems, see the notes)"), Misfits.Num()));
		Finish(TEXT("SCREENS DONE"));
	}
	}
}

void AScrapBot::TickBites()
{
	const UScrapBalance& B = UScrapBalance::Get();
	AScrapSwarm* Swarm = Game->GetSwarm();
	auto Next = [&]()
	{
		++BiteCase;
		BiteTime = BiteReady = 0.f;
		if (BiteCase >= Biters.Num() * 2) return;
		Game->StartRunAt(1, "Pip");
		Run = Game->GetRun();
		Run->Weapons.Reset();
		Run->AddStat(EScrapStat::MaxHP, 500.f);
		Run->Heal(9999.f);
		Swarm->Clear();
		Swarm->bNoSpawns = true;
		BiteFrom = Run->HP;
	};
	if (BiteCase < 0)
	{
		// Those that walk up to you. The rest prefer to keep their distance.
		for (int32 i = 0; i < B.Enemies.Num(); ++i)
		{
			const FScrapEnemyDef& D = B.Enemies[i];
			if (D.Brain == EScrapBrain::Chase || D.Brain == EScrapBrain::Guard || D.Brain == EScrapBrain::Cloaker) Biters.Add(i);
		}
		Next();
		return;
	}
	if (BiteCase >= Biters.Num() * 2)
	{
		Check(BiteHit == Biters.Num(), FString::Printf(TEXT("every biting enemy warns, then hits whoever stands still (%d of %d)"), BiteHit, Biters.Num()));
		Check(BiteDodged == Biters.Num(), FString::Printf(TEXT("stepping aside makes every bite miss (%d of %d)"), BiteDodged, Biters.Num()));
		Finish(TEXT("BITES DONE"));
		return;
	}
	const bool bDodge = BiteCase % 2 == 1;
	const FScrapEnemyDef& D = B.Enemies[Biters[BiteCase / 2]];
	const float Before = BiteTime;
	BiteTime += GetWorld()->GetDeltaSeconds();
	// The grace at the start of a round has to run out first.
	if (Before < 1.2f && BiteTime >= 1.2f) Swarm->SpawnEnemy(Biters[BiteCase / 2], Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, D.Radius + 150.f, 0), 1.f, false);
	// Data centers may stand around as well.
	const FScrapEnemy* Subject = Swarm->GetEnemies().FindByPredicate([&](const FScrapEnemy& Any) { return Any.Type == Biters[BiteCase / 2]; });
	if (!Subject) { if (BiteTime > 9.f) Next(); return; }
	const FScrapEnemy& E = *Subject;
	const FString Id = D.Id.ToString();
	if (E.Bite == EScrapBite::Ready && BiteReady <= 0.f) BiteReady = BiteTime;
	if (!bDodge)
	{
		if (E.Rear > 0.7f) Shot(TEXT("bite_") + Id + TEXT("_1"));
		if (Run->HP < BiteFrom)
		{
			Shot(TEXT("bite_") + Id + TEXT("_2"));
			const float Warned = BiteReady > 0.f ? BiteTime - BiteReady : 0.f;
			const bool bOk = Warned > Swarm->BiteWindup(E) * 0.9f || D.Trick == EScrapTrick::Breath;
			if (bOk) ++BiteHit;
			BiteFrom = -1.f; // done, but stay for the picture
			BiteReady = BiteTime;
			UE_LOG(LogScrap, Display, TEXT("BOT note: %s hit %.2f s after rearing back, from %.0f away (touching is %.0f)"), *Id, Warned, FVector::Dist2D(E.Pos, Player->GetActorLocation()), Swarm->RadiusOf(E) + Player->GetRadius());
		}
		else if (BiteFrom < 0.f) { if (BiteTime > BiteReady + 0.06f) Next(); }
		else if (BiteTime > 9.f) { UE_LOG(LogScrap, Display, TEXT("BOT note: %s never hit"), *Id); Next(); }
		return;
	}
	if (BiteReady <= 0.f) { if (BiteTime > 9.f) { UE_LOG(LogScrap, Display, TEXT("BOT note: %s never tried"), *Id); Next(); } return; }
	// Somebody who is watching for it.
	const float Gone = BiteTime - BiteReady;
	if (Gone > 0.12f && Gone < 0.7f) Player->Move(FVector2D(-1.f, 0.f));
	if (Gone < 0.6f) return;
	if (Run->HP >= BiteFrom) ++BiteDodged; else UE_LOG(LogScrap, Display, TEXT("BOT note: could not dodge %s"), *Id);
	Next();
}

/** Clicks through every menu on the tour. Other bots just press Enter twice. */
void AScrapBot::TickMenus()
{
	if (PhaseTime < 6.f || StepTime < 1.5f) return;
	StepTime = 0.f;
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	UScrapSave& Save = UScrapSave::Get();
	if (!bTour)
	{
		if (bNever)
		{
			Game->StartRun(Character);
			Check(Game->GetPhase() == EScrapPhase::Special && Run->Bolts >= UScrapBalance::Get().NeverEndingBolts, TEXT("never ending starts with a special to choose, and money for the shop"));
			return;
		}
		if (bQueue) { if (!NextInQueue()) Finish(TEXT("QUEUE EMPTY")); return; }
		if (!Character.IsNone() || FirstRound > 1) { Game->StartRunAt(FirstRound, Character); return; }
		Tap(EKeys::Enter);
		Check(UI->GetPage() == EScrapPage::Maps, TEXT("Enter opens the maps"));
		Tap(EKeys::Enter);
		Check(UI->GetPage() == EScrapPage::Characters, TEXT("Enter opens character select"));
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::MainMenu, TEXT("Enter waits for a clanker"));
		Tap(EKeys::Right); // chooses the one on the screen
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::Combat, TEXT("Enter starts a run"));
		if (Game->GetPhase() != EScrapPhase::Combat) Game->StartRun();
		return;
	}
	if (bTourEnd)
	{
		switch (Step++)
		{
		case 0: Check(Click(TEXT("Achievements")) && Save.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(Save.PickedDifficulty, Save.PickedMap)).Top.Num() > 0, TEXT("the finished run is on the achievements screen")); break;
		case 1: Shot(TEXT("16_awards")); break;
		case 2: Check(Save.GetTotal("Kills") > 0 && Save.GetTotal("Rounds") > 0 && Save.GetTotal("Deaths") > 0 && Save.IsCompleted("FirstScrap"), TEXT("the run was added to the lifetime stats and achievements")); break;
		case 3: Check(Click(TEXT("Tab Lifetime stats")), TEXT("the stats tab opens")); break;
		case 4: Shot(TEXT("17_stats")); break;
		case 5: Check(Click(TEXT("Tab Win badges")), TEXT("the badges tab opens")); break;
		case 6: Shot(TEXT("18_badges")); break;
		case 7: Click(TEXT("Tab Records")); break;
		case 8: Click(TEXT("Record 20 rounds")); break;
		case 9: Check(Click(TEXT("Record ") + UScrapBalance::Get().DifficultyLevels.Last().DisplayName), TEXT("each difficulty has its own records")); break;
		case 10: Shot(TEXT("14_achievements")); break;
		case 11: Finish(TEXT("TOUR DONE")); break;
		default: break;
		}
		return;
	}
	switch (Step++)
	{
	case 0: Shot(TEXT("01_menu")); break;
	case 1: Check(Click(TEXT("How to play")) && UI->GetPage() == EScrapPage::HowToPlay, TEXT("How to play opens")); break;
	case 2: Shot(TEXT("02_howto")); break;
	case 3: Check(Click(TEXT("Got it")) && UI->GetPage() == EScrapPage::None, TEXT("How to play closes")); break;
	case 4: Check(Click(TEXT("Settings")) && UI->GetPage() == EScrapPage::Settings, TEXT("Settings opens")); break;
	case 5:
	{
		const float Before = Save.MouseSensitivity;
		Check(Click(TEXT("Mouse sensitivity +")) && Save.MouseSensitivity > Before, TEXT("sensitivity goes up"));
		break;
	}
	case 6:
	{
		const float Loud = Save.MusicVolume;
		Check(Click(TEXT("Music -")) && Save.MusicVolume < Loud, TEXT("music gets quieter"));
		break;
	}
	case 7:
	{
		const float Kept = Save.MusicVolume;
		Check(Click(TEXT("Music switch")) && !Save.bMusic && Save.MusicVolume == Kept && Save.GetMusicLevel() == 0.f && Save.GetEffectsLevel() > 0.f, TEXT("music switches off by itself and keeps its volume"));
		break;
	}
	case 8: Check(Click(TEXT("Sound effects switch")) && !Save.bEffects && Save.GetEffectsLevel() == 0.f, TEXT("sound effects switch off")); break;
	case 9: Check(Click(TEXT("Damage numbers")) && !Save.bDamageNumbers, TEXT("damage numbers turn off")); break;
	case 10: Check(Click(TEXT("Picture detail -")) && Save.RenderHeight == 900, TEXT("picture detail goes down")); break;
	case 11:
	{
		const UScrapSave* OnDisk = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(UScrapSave::SlotName(), 0));
		Check(OnDisk && !OnDisk->bDamageNumbers && !OnDisk->bMusic && !OnDisk->bEffects && OnDisk->MouseSensitivity == Save.MouseSensitivity, TEXT("settings are saved to disk"));
		Shot(TEXT("03_settings"));
		break;
	}
	case 12: Check(Click(TEXT("Reset to normal")) && Save.bDamageNumbers && Save.bMusic && Save.bEffects && Save.MusicVolume == 0.6f && Save.RenderHeight == UScrapBalance::Get().TargetRenderHeight, TEXT("settings reset")); break;
	case 13: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::None, TEXT("Settings closes")); break;
	// The same menus with a controller.
	case 14: Tap(EKeys::Gamepad_DPad_Down); break; // the first push only shows the selection
	case 15:
		Check(PC->IsUsingPad() && UI->GetSelected() == TEXT("Settings"), TEXT("a controller starts on the button used last"));
		Tap(EKeys::Gamepad_DPad_Down);
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Play"), TEXT("down from the last button goes to the first"));
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Achievements"), TEXT("the d-pad moves down"));
		break;
	case 16: Shot(TEXT("06_controller_menu")); break;
	case 17:
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(UI->GetPage() == EScrapPage::Achievements, TEXT("A presses the button"));
		break;
	case 18: Shot(TEXT("07_controller_achievements")); break;
	case 19:
		Tap(EKeys::Gamepad_FaceButton_Right);
		Check(UI->GetPage() == EScrapPage::None, TEXT("B goes back"));
		break;
	case 20: Check(Click(TEXT("Achievements")) && UI->GetPage() == EScrapPage::Achievements, TEXT("Achievements opens")); break;
	case 21: Check(Click(TEXT("Tab Records")), TEXT("the records tab opens")); break;
	case 22: Check(Click(TEXT("Record Never ending")), TEXT("each mode has its own records")); break;
	case 23: Check(Click(TEXT("Close")) && UI->GetPage() == EScrapPage::None, TEXT("Achievements closes")); break;
	case 24: Check(Click(TEXT("Settings")), TEXT("Settings opens again")); break;
	case 25: Check(Click(TEXT("Change controls")) && UI->GetPage() == EScrapPage::Keys, TEXT("Controls opens")); break;
	case 26: Check(Click(TEXT("Jump 1")), TEXT("a control can be clicked")); break;
	case 27: Tap(EKeys::J); Check(ScrapKeys::Get("Jump", 0) == EKeys::J, TEXT("a new key is taken")); break;
	case 28: Click(TEXT("Fire 1")); break;
	case 29: Tap(EKeys::Q); Check(ScrapKeys::Get("Fire", 0) == EKeys::Q && ScrapKeys::Get("Special", 0) == EKeys::LeftMouseButton, TEXT("a key in use swaps over")); break;
	case 30: Click(TEXT("Fire 1")); break;
	case 31: Click(TEXT("Done")); Check(UI->GetPage() == EScrapPage::Keys && ScrapKeys::Get("Fire", 0) == EKeys::LeftMouseButton && ScrapKeys::Get("Special", 0) == EKeys::Q, TEXT("a mouse button is taken, not clicked")); break;
	case 32: Click(TEXT("Jump 3")); break;
	case 33:
	{
		Tap(EKeys::Gamepad_FaceButton_Left);
		const UScrapSave* OnDisk = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(UScrapSave::SlotName(), 0));
		Check(ScrapKeys::Get("Jump", 2) == EKeys::Gamepad_FaceButton_Left && ScrapKeys::Get("AutoFire", 2) == EKeys::Gamepad_FaceButton_Bottom && OnDisk && OnDisk->Keys.Num() == Save.Keys.Num() && Save.Keys.Num() > 0, TEXT("controller buttons swap and are saved"));
		break;
	}
	case 34: Shot(TEXT("13_controls")); break;
	case 35: Check(Click(TEXT("Reset controls")) && ScrapKeys::Get("Jump", 0) == EKeys::SpaceBar && ScrapKeys::Get("Jump", 2) == EKeys::Gamepad_FaceButton_Bottom, TEXT("controls reset")); break;
	case 36: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::Settings, TEXT("Controls goes back to Settings")); break;
	case 37: Check(Click(TEXT("Done")) && UI->GetPage() == EScrapPage::None, TEXT("Settings closes again")); break;
	case 38:
		if (MapsSeen == 0) { ++MapsSeen; --Step; Check(Click(TEXT("Play")) && UI->GetPage() == EScrapPage::Maps, TEXT("Play opens the maps")); break; }
		if (const TArray<FScrapMapDef>& Maps = UScrapBalance::Get().Maps; MapsSeen < 99 && MapsSeen <= Maps.Num() * 2)
		{
			// Every map has its picture taken, from the menu and the last one back to the first.
			const int32 i = (MapsSeen - 1) / 2;
			if (MapsSeen++ % 2 == 1) { Tap(i == 0 ? EKeys::One : i == 1 ? EKeys::Two : EKeys::Three); Check(Save.PickedMap == Maps[i].Id && Game->GetMapIndex() == i, Maps[i].DisplayName + TEXT(" can be chosen")); }
			else Shot(FString::Printf(TEXT("03_map%d"), i + 1));
			--Step;
			break;
		}
		if (MapsSeen < 99) { MapsSeen = 99; --Step; Tap(StartMap == 1 ? EKeys::Two : StartMap == 2 ? EKeys::Three : EKeys::One); break; }
		// And once with a controller, for the border around the selected map.
		if (MapsSeen < 101) { if (MapsSeen++ == 99) Tap(EKeys::Gamepad_DPad_Right); else Shot(TEXT("03_map_pad")); --Step; break; }
		Check(Click(TEXT("Choose map")) && UI->GetPage() == EScrapPage::Characters, TEXT("choosing a map opens character select"));
		break;
	// Nothing starts a run until a clanker is chosen.
	case 39:
		Check(UI->GetChosen().IsNone() && !UI->FindButton(TEXT("Start run")), TEXT("Start run waits for a clanker"));
		Tap(EKeys::Enter);
		Tap(EKeys::Gamepad_Special_Right);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && UI->GetPage() == EScrapPage::Characters, TEXT("Enter and Menu do not start without a clanker"));
		Shot(TEXT("04_unselected"));
		break;
	case 40:
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && UI->GetChosen() == "Pip" && UI->FindButton(TEXT("Start run")), TEXT("A selects a clanker and does not start"));
		{
			const FName Was = Save.PickedMap;
			const EScrapMode Mode = Save.Mode;
			const FString At = UI->GetSelected();
			Tap(EKeys::Gamepad_FaceButton_Left);
			Check(Save.PickedMap != Was && Save.Mode == Mode && UI->GetSelected() == At && UI->GetPage() == EScrapPage::Characters, TEXT("X changes the map and nothing else"));
			Tap(EKeys::Gamepad_FaceButton_Left);
			Tap(EKeys::Gamepad_FaceButton_Left);
			Check(Save.PickedMap == Was, TEXT("and goes round all three"));
		}
		break;
	case 41:
		Tap(EKeys::Gamepad_DPad_Right);
		Check(UI->GetSelected() == TEXT("Bulwark") && UI->GetChosen() == "Pip", TEXT("moving on does not change the selected clanker"));
		Shot(TEXT("04_selected_pad"));
		break;
	case 42: Check(Click(TEXT("Hoarder")) && UI->GetChosen() == "Hoarder" && Game->GetPhase() == EScrapPhase::MainMenu, TEXT("a character can be clicked")); break;
	case 43: Check(Click(TEXT("Overhead")) && !Save.bStartFirstPerson, TEXT("overhead can be chosen")); break;
	case 44: Check(Click(TEXT("First person")) && Save.bStartFirstPerson, TEXT("first person can be chosen")); break;
	case 45: Check(Click(TEXT("Never ending")) && Save.Mode == EScrapMode::NeverEnding, TEXT("never ending can be chosen")); break;
	case 46: 
	{
		const TSharedPtr<SWidget> Start = UI->FindButton(TEXT("Start run"));
		const FGeometry& Whole = UI->GetCachedGeometry();
		const float Low = Start ? Whole.AbsoluteToLocal(Start->GetCachedGeometry().LocalToAbsolute(Start->GetCachedGeometry().GetLocalSize())).Y : 0.f;
		Check(Start && Low > 0.f && Low <= Whole.GetLocalSize().Y, FString::Printf(TEXT("the start button is on the screen (%.0f of %.0f)"), Low, Whole.GetLocalSize().Y));
		Shot(TEXT("04_characters"));
		break;
	}
	case 47: Check(Click(TEXT("20 rounds")) && Save.Mode == EScrapMode::Rounds, TEXT("20 rounds can be chosen")); break;
	case 48: Check(Click(TEXT("Difficulty 3")) && UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 2, TEXT("a difficulty can be clicked")); break;
	case 49:
		Shot(TEXT("04_difficulty"));
		Check(Click(TEXT("Map ") + UScrapBalance::Get().Maps[(FMath::Max(0, StartMap) + 1) % 3].DisplayName) && Game->GetMapIndex() == (FMath::Max(0, StartMap) + 1) % 3 && UI->GetPage() == EScrapPage::Characters, TEXT("a map can be clicked on the clanker screen"));
		break;
	case 50:
		Check(Click(TEXT("Map ") + UScrapBalance::Get().Maps[FMath::Max(0, StartMap)].DisplayName) && Game->GetMapIndex() == FMath::Max(0, StartMap), TEXT("and changed back"));
		Tap(EKeys::Gamepad_RightShoulder); Check(UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 3, TEXT("RB raises the difficulty")); break;
	case 51: Tap(EKeys::One); Check(UScrapBalance::Get().FindLevelIndex(Save.PickedDifficulty) == 0, TEXT("number keys pick a difficulty")); break;
	// Left and right with a controller follow the rows on the screen, also across a wide gap.
	case 52: Click(TEXT("First person")); break;
	case 53: Tap(EKeys::Gamepad_DPad_Right); break; // this push only shows where you are
	case 54:
	{
		auto Goes = [&](const FKey& Key, const TCHAR* To) { Tap(Key); Check(UI->GetSelected() == To, FString::Printf(TEXT("%s goes to %s (%s)"), *Key.ToString(), To, *UI->GetSelected())); };
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Overhead"));
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Me"));
		Goes(EKeys::Gamepad_DPad_Left, TEXT("Overhead"));
		Tap(EKeys::Gamepad_DPad_Down);
		if (UI->GetSelected() != TEXT("Back")) Goes(EKeys::Gamepad_DPad_Left, TEXT("Back"));
		Goes(EKeys::Gamepad_DPad_Right, TEXT("Start run"));
		Goes(EKeys::Gamepad_DPad_Left, TEXT("Back"));
		break;
	}
	case 55: Tap(EKeys::One); break; // back to the keyboard
	case 56:
		Check(Click(TEXT("Start run")) && Game->GetPhase() == EScrapPhase::Combat && Run->CharacterId == "Hoarder", TEXT("Start run plays the chosen character"));
		Check(Player->IsFirstPerson(), TEXT("the view that was chosen is used"));
		if (Game->GetPhase() != EScrapPhase::Combat) Game->StartRun();
		break;
	default: break;
	}
}

/** Takes the first choice, and checks that the fight really waits. */
void AScrapBot::TickLevelUp()
{
	if (Step == 0) { TimeAtLevelUp = Game->GetEndlessTime(); ++Step; Check(PC->IsPaused() || LevelsPicked > 0, TEXT("a level up stops the clock"));
	}
	if (!PC->IsPaused()) Check(false, TEXT("the game stays paused while picking"));
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	if (bTour && Step == 1) { Shot(Game->IsEndless() ? TEXT("10_levelup_endless") : TEXT("10_levelup")); Step = 2; StepTime = 0.f; return; }
	StepTime = 0.f;
	if (LevelsPicked == 0 && !bPausedLevelUp)
	{
		bPausedLevelUp = true;
		Tap(EKeys::Escape);
		Check(PC->IsPauseMenuOpen(), TEXT("Escape pauses the level up screen"));
		Tap(EKeys::Escape);
		Check(!PC->IsPauseMenuOpen() && PC->IsPaused() && Game->GetPhase() == EScrapPhase::LevelUp, TEXT("and goes back to it"));
		return;
	}
	if (!bRerolledLevelUp)
	{
		int32 Cost = Run->GetLevelRerollCost();
		Run->Bolts = FMath::Max(Run->Bolts, Cost);
		int32 Had = Run->Bolts;
		if (bTour)
		{
			// One press of Y, and keeping it down does not reroll again.
			if (HeldSince == 0.0) { HeldBolts = Had; HeldCost = Cost; HeldSince = FPlatformTime::Seconds(); Hold(EKeys::Gamepad_FaceButton_Top, true); return; }
			if (FPlatformTime::Seconds() - HeldSince < 1.3) return;
			Hold(EKeys::Gamepad_FaceButton_Top, false);
			HeldSince = 0.0;
			Had = HeldBolts;
			Cost = HeldCost;
		}
		else Tap(EKeys::R);
		if (Run->Bolts == Had) return; // the screen ignores input for a moment
		bRerolledLevelUp = true;
		Check(Run->Bolts == Had - Cost && Run->LevelChoices.Num() == 3 && Run->GetLevelRerollCost() > Cost && Game->GetPhase() == EScrapPhase::LevelUp, TEXT("a level up can be rerolled for bolts"));
		return;
	}
	if (Run->LevelChoices.Num() != 3) { Check(false, TEXT("three choices are offered")); return; }
	int32 Pick = 0;
	auto Gain = [this](int32 i) { return WorthOfMod(*Run, Run->LevelChoices[i].Mod, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())); };
	if (!bTour) for (int32 i = 1; i < 3; ++i) if (Gain(i) > Gain(Pick)) Pick = i;
	const FScrapStatMod Mod = Run->LevelChoices[Pick].Mod;
	const float Before = Run->GetStat(Mod.Stat);
	const int32 Pending = Run->PendingLevels;
	if (bTour) Click(TEXT("Pick 1")); else Tap(Pick == 0 ? EKeys::One : Pick == 1 ? EKeys::Two : EKeys::Three);
	if (Run->PendingLevels == Pending) return; // the screen ignores input for a moment
	if (LevelsPicked++ == 0) Check(Run->GetStat(Mod.Stat) == Before + Mod.Amount && Run->PendingLevels == Pending - 1, TEXT("picking a level up raises that stat"));
	if (Game->GetEndlessTime() != TimeAtLevelUp) Check(false, TEXT("the clock waits"));
}

/** A careful player knows which special helps most. Others just take one. */
int32 AScrapBot::WantsWhichSpecial() const
{
	static const EScrapSpecial Best[] = { EScrapSpecial::Shield, EScrapSpecial::Bomb, EScrapSpecial::Stun, EScrapSpecial::Overclock, EScrapSpecial::Speed };
	if (Has(Patient))
		for (const EScrapSpecial Kind : Best)
			for (int32 i = 0; i < Run->SpecialChoices.Num(); ++i)
				if (const FScrapSpecialDef* S = UScrapBalance::Get().FindSpecial(Run->SpecialChoices[i]); S && S->Kind == Kind) return i;
	return 0;
}

void AScrapBot::TickSpecialPick()
{
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	StepTime = 0.f;
	if (Step == 0)
	{
		Step = 1;
		const TArray<FName>& C = Run->SpecialChoices;
		Check(Run->Special.IsNone() && C.Num() == 3 && TSet<FName>(C).Num() == 3 && (Game->GetRound() == UScrapBalance::Get().SpecialRound || Game->GetMode() == EScrapMode::NeverEnding), TEXT("three different specials to choose from after round 10"));
	}
	const int32 Pick = WantsWhichSpecial();
	const FName Want = Run->SpecialChoices[Pick];
	if (Pick == 0 && !Has(Patient)) Tap(EKeys::Gamepad_FaceButton_Bottom); else Tap(Pick == 0 ? EKeys::One : Pick == 1 ? EKeys::Two : EKeys::Three);
	if (Game->GetPhase() == EScrapPhase::Special) return; // the screen ignores input for a moment
	Check(Run->Special == Want, TEXT("the special you choose is yours"));
	if (!OnlySpecial.IsNone()) Run->Special = OnlySpecial == "no" ? NAME_None : OnlySpecial;
}

/** Keeps the first box, recycles the second, and so on. */
void AScrapBot::TickLoot()
{
	if (!PC->IsPaused()) Check(false, TEXT("the game stays paused while a box is open"));
	if (StepTime < (bTour ? 1.5f : 0.05f)) return;
	StepTime = 0.f;
	if (bTour && Step == 0) { Shot(BoxesOpened == 0 ? TEXT("19_mystery_box") : TEXT("19_mystery_box2")); Step = 1; return; }
	if (Run->bNoPauses) Check(false, TEXT("no box stops the fight in endless after a win"));
	if (constexpr int32 Num = static_cast<int32>(EScrapStat::Count); bTour && BoxesOpened == 0 && LootTip <= Num + 1)
	{
		// The popup of every stat has to be in sight, beside the item.
		const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
		auto Row = [](int32 i) { return TEXT("Stat ") + StaticEnum<EScrapStat>()->GetNameStringByValue(i); };
		if (LootTip == 0) Tap(EKeys::Gamepad_DPad_Down); // only shows where you are
		if (LootTip >= 2)
		{
			const FString Name = Row(LootTip - 2);
			if (UI->FindButton(Name)) Check(UI->GetTip() == Name && UI->IsTipInSight(), TEXT("the popup at a mystery box is in sight: ") + Name);
			if (LootTip == 2 || LootTip == Num / 2 || LootTip == Num + 1) Shot(FString::Printf(TEXT("19_mystery_box_tip%d"), LootTip));
		}
		if (LootTip >= 1 && LootTip <= Num) UI->SelectForTest(Row(LootTip - 1));
		++LootTip;
		StepTime = 1.f;
		return;
	}
	if (bTour && HeldSince > 0.0)
	{
		// Recycling takes a moment of holding Y.
		if (FPlatformTime::Seconds() - HeldSince < 0.8) { if (FPlatformTime::Seconds() - HeldSince > 0.1) Shot(TEXT("19_mystery_box_hold")); return; }
		Hold(EKeys::Gamepad_FaceButton_Top, false);
		HeldSince = 0.0;
		Check(Run->PendingBoxes == HeldCost - 1 && Run->Bolts > HeldBolts, TEXT("a mystery box is recycled by holding Y"));
		++BoxesOpened;
		return;
	}
	const int32 Pending = Run->PendingBoxes, Bolts = Run->Bolts, Value = Run->GetRecycleValue();
	const FName Item = Run->LootItem;
	const int32 Have = Run->Items.FindRef(Item);
	bool bKeep = BoxesOpened % 2 == 0;
	if (Has(Boxes))
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Item))
			bKeep = WorthOfItem(*Run, *I, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())) * (1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run->ShopRound - 1)) > 0.45f * Value;
	if (bTour && !bKeep && BoxesOpened < 2)
	{
		Tap(EKeys::Gamepad_FaceButton_Top);
		if (!bPadAtBox) { bPadAtBox = true; return; } // the first press only takes over from the mouse
		Check(Run->PendingBoxes == Pending, TEXT("a short press of Y does not recycle"));
		HeldCost = Pending;
		HeldBolts = Bolts;
		HeldSince = FPlatformTime::Seconds();
		// The last box ends this screen, so that is checked in the shop.
		PC->GetInterface()->SelectForTest(TEXT("Stat MaxHP")); // it works from a stat as well
		Hold(EKeys::Gamepad_FaceButton_Top, true);
		return;
	}
	if (bTour && bKeep && BoxesOpened == 0) { PC->GetInterface()->SelectForTest(TEXT("Stat MaxHP")); Tap(EKeys::Gamepad_FaceButton_Bottom); } // A on a stat takes the item
	else if (bTour && !bKeep) Tap(EKeys::Two); else if (bTour) Click(TEXT("Take it")); else Tap(bKeep ? EKeys::One : EKeys::Two);
	if (Run->PendingBoxes == Pending) return; // the screen ignores input for a moment
	if (BoxesOpened++ < 2) Check(bKeep ? Run->Items.FindRef(Item) >= Have + 1 : Run->Bolts == Bolts + Value && Value > 0, bKeep ? TEXT("the item in a mystery box can be kept") : TEXT("or recycled for bolts"));
}

/** Uses every shop button once, then jumps to the next stop. */
void AScrapBot::TickTourShop()
{
	if (Step == 0 && HeldSince > 0.0)
	{
		HeldSince = 0.0;
		++BoxesOpened;
		Check(Run->PendingBoxes == HeldCost - 1, TEXT("the last mystery box is recycled by holding Y"));
	}
	if (StepTime < 1.2f) return;
	StepTime = 0.f;
	const int32 Round = Game->GetRound();
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	auto Stick = [](float Up) { FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_RightY, FModifierKeysState(), 0, false, 0, 0, Up)); };
	if (Round > 1 && Step > 0 && Step < 40) Step = 40;
	switch (Step++)
	{
	case 0:
		Check(Run->Bolts > 0, FString::Printf(TEXT("earned bolts by shop %d (%d)"), Round, Run->Bolts));
		Shot(FString::Printf(TEXT("shop%02d"), Round));
		break;
	case 1:
		Run->Bolts = 5000;
		Check(Run->GetRoundDamage() > 0.f && Run->Weapons[0].bFought, TEXT("the shop knows what each weapon did"));
		Run->Weapons = { { "RivetGun", 1, 812.f, 14, true }, { "RivetGun", 1, 655.f, 9, true }, { "SawSlinger", 2 } };
		Check(Click(TEXT("Lock 1")) && Run->Offers[0].bLocked, TEXT("a card can be locked"));
		break;
	case 2:
	{
		const FName Kept = Run->Offers[0].Id;
		const int32 Before = Run->Bolts, Cost = Run->GetRerollCost();
		Check(Click(TEXT("Reroll")) && Run->Bolts == Before - Cost && Run->Offers[0].Id == Kept, TEXT("Reroll charges and keeps the locked card"));
		break;
	}
	case 3:
		if (HeldSince == 0.0)
		{
			Shot(TEXT("shop01_locked"));
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (FPlatformTime::Seconds() - HeldSince < 1.0)
		{
			// Pointing at a weapon you hold shows its numbers.
			if (const TSharedPtr<SWidget> Sell = PC->GetInterface()->FindButton(TEXT("Sell 1")))
			{
				const FVector2D At = FVector2D(Sell->GetCachedGeometry().LocalToAbsolute(Sell->GetCachedGeometry().GetLocalSize() * 0.5f));
				for (int32 i = 0; i < 6; ++i) FSlateApplication::Get().ProcessMouseMoveEvent(FPointerEvent(0, At + FVector2D(i % 2 * 4, 0), At + FVector2D((i + 1) % 2 * 4, 0), {}, EKeys::Invalid, 0, FModifierKeysState()));
			}
			--Step;
			break;
		}
		HeldSince = 0.0;
		Check(PC->GetInterface()->GetTip().StartsWith(TEXT("Gun 1 ")), TEXT("pointing at a weapon shows its numbers: ") + PC->GetInterface()->GetTip());
		Shot(TEXT("shop01_weapon"));
		break;
	case 4:
		// Left and right stay in the row of weapons, whichever of the two can be combined.
		if (GunPart < 3)
		{
			const FScrapOwnedWeapon Gun = Run->Weapons[GunPart == 2 ? 1 : 0], Saw = Run->Weapons[GunPart == 0 ? 2 : GunPart == 1 ? 1 : 0];
			auto Goes = [this, &UI](const TCHAR* From, const FKey& Key, const TCHAR* Number)
			{
				UI->SelectForTest(From);
				Tap(Key);
				Check(UI->GetSelected() == FString(TEXT("Sell ")) + Number || UI->GetSelected() == FString(TEXT("Combine ")) + Number, FString::Printf(TEXT("from %s to the weapon beside it (%s)"), From, *UI->GetSelected()));
			};
			if (GunPart == 0) { Run->Weapons = { Gun, Saw, Gun }; Tap(EKeys::Gamepad_DPad_Right); }
			else if (GunPart == 1)
			{
				Goes(TEXT("Combine 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Goes(TEXT("Sell 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Goes(TEXT("Sell 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Run->Weapons = { Saw, Gun, Gun };
			}
			else
			{
				Goes(TEXT("Combine 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Goes(TEXT("Sell 2"), EKeys::Gamepad_DPad_Left, TEXT("1"));
				Goes(TEXT("Sell 1"), EKeys::Gamepad_DPad_Right, TEXT("2"));
				Run->Weapons = { Gun, Gun, Saw };
			}
			UI->Rebuild();
			++GunPart;
			--Step;
			break;
		}
		Check(Click(TEXT("Combine 1")) && Run->Weapons.Num() == 2 && Run->Weapons[0].Tier == 2, TEXT("two weapons combine"));
		break;
	case 5: // selling takes 0.3 seconds of holding the button
		if (SellPart < 12)
		{
			// With a controller first: letting go too soon sells nothing, and the popup of the weapon stays where it is.
			if (SellPart == 0) Tap(EKeys::Gamepad_DPad_Down); // only shows where you are
			else if (SellPart < 8) { if (!UI->GetSelected().StartsWith(TEXT("Sell "))) Tap(UI->GetSelected().StartsWith(TEXT("Buy")) ? EKeys::Gamepad_DPad_Down : EKeys::Gamepad_DPad_Left); }
			else if (SellPart == 8) { Check(UI->GetSelected().StartsWith(TEXT("Sell ")) && UI->GetTip().StartsWith(TEXT("Gun ")), TEXT("a controller gets to a weapon: ") + UI->GetSelected() + TEXT(", ") + UI->GetTip()); Hold(EKeys::Gamepad_FaceButton_Bottom, true); HeldSince = FPlatformTime::Seconds(); }
			else if (SellPart == 9)
			{
				// Long enough to reroll, but not to sell, also on a slow frame.
				if (FPlatformTime::Seconds() - HeldSince > 0.08) Shot(TEXT("shop01_hold"));
				if (FPlatformTime::Seconds() - HeldSince < 0.17) { StepTime = 1.15f; --Step; break; }
				HeldSince = 0.0;
				Hold(EKeys::Gamepad_FaceButton_Bottom, false);
				Check(Run->Weapons.Num() == 2, TEXT("letting go of A too soon does not sell"));
			}
			else if (SellPart == 11) { Check(UI->GetTip().StartsWith(TEXT("Gun ")) && Run->Weapons.Num() == 2, TEXT("and the popup is still there")); Shot(TEXT("shop01_sell_pad")); }
			++SellPart;
			StepTime = SellPart < 12 ? 0.6f : 0.f; // quickly
			--Step;
			break;
		}
		if (HeldSince == 0.0) // the controller is still on the Sell button
		{
			Hold(EKeys::Gamepad_FaceButton_Bottom, true);
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (HeldSince > 1.0)
		{
			if (FPlatformTime::Seconds() - HeldSince < 0.8) { --Step; break; }
			Hold(EKeys::Gamepad_FaceButton_Bottom, false);
			Check(Run->Weapons.Num() == 1, TEXT("a weapon can be sold by holding A"));
			Run->Weapons.Add(FScrapOwnedWeapon(Run->Weapons[0])); // another one for the mouse
			PC->SetUsingPad(false);
			HeldSince = 1.0;
			--Step;
			break;
		}
		HeldSince = 0.0;
		Check(Click(TEXT("Sell 2")) && Run->Weapons.Num() == 1, TEXT("one click with the mouse sells a weapon"));
		break;
	case 6:
	{
		const int32 Before = Run->Bolts, Price = Run->Offers[0].Price;
		Check(Click(TEXT("Buy 1")) && Run->Offers[0].bSold && Run->Bolts == Before - Price, TEXT("a card can be bought"));
		break;
	}
	case 7: Shot(TEXT("shop01_bought")); break;
	case 8: Tap(EKeys::Gamepad_DPad_Right); break;
	case 9:
	{
		const FString Before = PC->GetInterface()->GetSelected();
		Tap(EKeys::Gamepad_DPad_Right);
		Check(!Before.IsEmpty() && PC->GetInterface()->GetSelected() != Before, TEXT("the d-pad moves through the shop"));
		Shot(TEXT("shop01_controller"));
		break;
	}
	case 10:
	{
		FString What, Number;
		UI->GetSelected().Split(TEXT(" "), &What, &Number);
		const int32 Card = FCString::Atoi(*Number) - 1;
		if (!Run->Offers.IsValidIndex(Card)) { Check(false, TEXT("a card is selected: ") + UI->GetSelected()); break; }
		const int32 Had = Run->Bolts;
		const bool bWas = Run->Offers[Card].bLocked;
		Tap(EKeys::Gamepad_FaceButton_Left);
		Check(Run->Offers[Card].bLocked != bWas && Run->Bolts == Had, TEXT("X locks the card you are on"));
		Tap(EKeys::Gamepad_FaceButton_Left);
		Check(Run->Offers[Card].bLocked == bWas, TEXT("and unlocks it"));
		Tap(EKeys::Gamepad_FaceButton_Left);
		break;
	}
	case 11: Shot(TEXT("shop01_locked_pad")); break;
	case 12:
	{
		if (HeldSince == 0.0)
		{
			HeldBolts = Run->Bolts;
			HeldCost = Run->GetRerollCost();
			Tap(EKeys::Gamepad_FaceButton_Top);
			Hold(EKeys::Gamepad_FaceButton_Top, true);
			HeldSince = FPlatformTime::Seconds();
			Check(Run->Bolts == HeldBolts, TEXT("a short press of Y does not reroll"));
			StepTime = 0.95f; // look again halfway
			--Step;
			break;
		}
		if (const double For = FPlatformTime::Seconds() - HeldSince; For < 1.3)
		{
			if (For < 0.07) Check(Run->Bolts == HeldBolts, TEXT("a moment of Y does not reroll either"));
			--Step;
			break;
		}
		Hold(EKeys::Gamepad_FaceButton_Top, false);
		HeldSince = 0.0;
		Check(HeldCost > 0 && Run->Bolts == HeldBolts - HeldCost, TEXT("holding Y rerolls once"));
		const TArray<FScrapOffer> Shelf = Run->Offers;
		Tap(EKeys::Escape);
		Check(PC->IsPauseMenuOpen() && PC->IsPaused(), TEXT("Escape pauses the shop"));
		Tap(EKeys::Escape);
		Check(!PC->IsPauseMenuOpen() && !PC->IsPaused() && Game->GetPhase() == EScrapPhase::Shop && Run->Offers.Num() == Shelf.Num() && Run->Offers[0].Id == Shelf[0].Id, TEXT("and the shop is the same after"));
		break;
	}
	case 13: Tap(EKeys::Gamepad_DPad_Up); break; // Escape was the keyboard, so this push only shows where you are
	case 14: Check(!UI->GetSelected().StartsWith(TEXT("Lock")), TEXT("the controller never stops on a lock")); break;
	case 15:
	case 16:
	{
		// The first time there is more to buy, the second time everything else is too dear.
		const bool bLast = Step == 17;
		if (!bLast) UI->SelectForTest(TEXT("Buy 5")); // the last card, so the closest one is to its left
		const int32 Card = FCString::Atoi(*UI->GetSelected().RightChop(4)) - 1, Num = Run->Offers.Num();
		// The shop ignores a second purchase for a quarter of a second.
		if (bLast && FPlatformTime::Seconds() - HeldSince < 0.3) { --Step; break; }
		if (!UI->GetSelected().StartsWith(TEXT("Buy")) || !Run->Offers.IsValidIndex(Card)) { HeldSince = 0.0; Check(false, TEXT("Buy is selected: ") + UI->GetSelected()); break; }
		if (bLast)
		{
			for (int32 i = 0; i < Num; ++i) if (i != Card) Run->Offers[i].Price = 9999;
			Run->Bolts = Run->Offers[Card].Price + Run->GetRerollCost();
		}
		FString Want = TEXT("Reroll");
		if (!bLast) for (int32 i = Card - 1; i >= 0; --i) if (!Run->Offers[i].bSold) { Want = FString::Printf(TEXT("Buy %d"), i + 1); break; }
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Check(Run->Offers[Card].bSold && UI->GetSelected() == Want, FString::Printf(TEXT("after buying, the selection goes to %s (%s)"), *Want, *UI->GetSelected()));
		if (UI->GetSelected().StartsWith(TEXT("Buy")))
		{
			const int32 Left = Run->Bolts;
			Tap(EKeys::Gamepad_FaceButton_Bottom);
			Check(Run->Bolts == Left, TEXT("a second press right after buying does nothing"));
		}
		HeldSince = bLast ? 0.0 : FPlatformTime::Seconds();
		break;
	}
	case 17:
	{
		// The selection is on Reroll now, where A has to be held as well.
		if (HeldSince == 0.0)
		{
			Run->Bolts += 1000;
			HeldBolts = Run->Bolts;
			HeldCost = Run->GetRerollCost();
			Tap(EKeys::Gamepad_FaceButton_Bottom);
			Check(UI->GetSelected() == TEXT("Reroll") && Run->Bolts == HeldBolts, TEXT("one press of A on Reroll does nothing"));
			Hold(EKeys::Gamepad_FaceButton_Bottom, true);
			HeldSince = FPlatformTime::Seconds();
			--Step;
			break;
		}
		if (FPlatformTime::Seconds() - HeldSince < 1.3) { --Step; break; }
		Hold(EKeys::Gamepad_FaceButton_Bottom, false);
		HeldSince = 0.0;
		Check(HeldCost > 0 && Run->Bolts == HeldBolts - HeldCost, TEXT("holding A on Reroll rerolls once"));
		int32 Given = 0;
		for (const FScrapItemDef& I : UScrapBalance::Get().Items)
		{
			if (!I.Map.IsNone() || I.bNeedsChicken || I.Perk == EScrapPerk::StartHurt || Given >= 14) continue;
			FScrapOffer O;
			O.Id = I.Id; O.Tier = I.Tier;
			for (int32 n = Given++ < 2 ? 0 : 1; n < 2; ++n) Run->Grant(O);
		}
		UI->ShowNotice(FString());
		break;
	}
	case 18: Stick(-1.f); break;
	case 19:
	{
		Stick(0.f);
		const float Was = UI->GetStatScroll();
		Check(Was > 20.f && !UI->GetSelected().StartsWith(TEXT("Stat ")), FString::Printf(TEXT("the right stick scrolls the stats from anywhere in the shop (%.0f, on %s)"), Was, *UI->GetSelected()));
		// The mouse wheel does too, here over the button that starts the round.
		const TSharedPtr<SWidget> Over = UI->FindButton(TEXT("Next round"));
		const FVector2D At = FVector2D(Over->GetCachedGeometry().LocalToAbsolute(Over->GetCachedGeometry().GetLocalSize() * 0.5f));
		FSlateApplication::Get().ProcessMouseWheelOrGestureEvent(FPointerEvent(0, At, At, {}, EKeys::Invalid, 1.f, FModifierKeysState()), nullptr);
		Check(UI->GetStatScroll() < Was, FString::Printf(TEXT("and so does the mouse wheel (%.0f to %.0f)"), Was, UI->GetStatScroll()));
		Shot(TEXT("shop01_items"));
		break;
	}
	case 20:
	{
		// An empty spot in the corner. The game behind the menu gets the keys, until the menu takes them back.
		FSlateApplication& App = FSlateApplication::Get();
		const FVector2D At = FVector2D(UI->GetCachedGeometry().LocalToAbsolute(FVector2D(12, UI->GetCachedGeometry().GetLocalSize().Y - 12)));
		App.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 3), {}, EKeys::Invalid, 0, FModifierKeysState()));
		App.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, At, At, { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		App.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, {}, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		Check(App.GetUserFocusedWidget(0) != UI, TEXT("a click on an empty spot takes the keys from the menu"));
		break;
	}
	case 21: Check(FSlateApplication::Get().GetUserFocusedWidget(0) == UI, TEXT("and the menu takes them back")); Tap(EKeys::Gamepad_DPad_Up); break; // this push only shows where you are
	case 22:
	{
		const FString Before = UI->GetSelected();
		Tap(EKeys::Gamepad_DPad_Left);
		Check(PC->IsUsingPad() && !Before.IsEmpty() && UI->GetSelected() != Before, TEXT("so the controller still works after that click"));
		break;
	}
	case 23: Check(Click(TEXT("Items")) && UI->GetPage() == EScrapPage::Items, TEXT("a click on the items opens the big list")); break;
	case 24: Shot(TEXT("shop01_all_items")); break;
	case 25: Tap(EKeys::Gamepad_FaceButton_Right); Check(UI->GetPage() == EScrapPage::None && Game->GetPhase() == EScrapPhase::Shop && UI->GetSelected() == TEXT("Items"), TEXT("B goes back to the shop")); break;
	case 26: break; // a screen ignores presses for its first moment
	case 27: Tap(EKeys::Gamepad_FaceButton_Right); Check(UI->GetPage() == EScrapPage::Items, TEXT("B opens the items too")); break;
	case 28: Tap(EKeys::Escape); Check(UI->GetPage() == EScrapPage::None && !PC->IsPauseMenuOpen(), TEXT("Escape closes them")); break;
	// A stat at its max, a card with more of it, and the stats list.
	case 29:
	{
		Run->AddStat(EScrapStat::Harvest, 100.f);
		FScrapOffer& O = Run->Offers[1];
		O = FScrapOffer();
		O.Id = "UpHarvest"; O.Price = 25;
		UI->ShowNotice(FString());
		Tap(EKeys::Gamepad_DPad_Up); // only shows where you are
		break;
	}
	case 30:
		for (int32 i = 0; i < 4 && !UI->GetSelected().StartsWith(TEXT("Stat ")); ++i) Tap(UI->GetSelected().StartsWith(TEXT("Buy")) ? EKeys::Gamepad_DPad_Down : EKeys::Gamepad_DPad_Left);
		Check(UI->GetSelected().StartsWith(TEXT("Stat ")), TEXT("a controller gets to the stats: ") + UI->GetSelected());
		for (int32 i = 0; i < 25 && UI->GetSelected() != TEXT("Stat Harvest"); ++i) Tap(EKeys::Gamepad_DPad_Down);
		break;
	case 31:
		Check(UI->GetTip() == TEXT("Stat Harvest") && UI->GetStatScroll() > 20.f, FString::Printf(TEXT("the list follows and explains the stat (%s, %.0f)"), *UI->GetTip(), UI->GetStatScroll()));
		Shot(TEXT("shop01_stats"));
		break;
	case 32: // the first move only takes over from the controller, which draws the screen again
	case 33:
	{
		const TSharedPtr<SWidget> Row = UI->FindButton(TEXT("Stat Salvage"));
		const FVector2D At = FVector2D(Row->GetCachedGeometry().LocalToAbsolute(Row->GetCachedGeometry().GetLocalSize() * 0.5f));
		for (int32 i = 0; i < 6; ++i) FSlateApplication::Get().ProcessMouseMoveEvent(FPointerEvent(0, At + FVector2D(i % 2 * 4, 0), At + FVector2D((i + 1) % 2 * 4, 0), {}, EKeys::Invalid, 0, FModifierKeysState()));
		break;
	}
	case 34: Check(!PC->IsUsingPad() && UI->GetTip() == TEXT("Stat Salvage"), TEXT("pointing at a stat explains it: ") + UI->GetTip()); break;
	case 35:
		// Buying the last card fills the shop up again for free.
		if (HeldSince == 0.0)
		{
			for (FScrapOffer& O : Run->Offers) { O.bSold = true; O.bLocked = false; }
			Run->Offers[0] = FScrapOffer();
			Run->Offers[0].Id = "UpDamage"; Run->Offers[0].Price = 5;
			Run->TellShelf();
			Run->Bolts = 5;
			UI->ShowNotice(FString());
			HeldSince = 1.0;
			--Step;
			break;
		}
		if (HeldSince == 1.0)
		{
			Check(Click(TEXT("Buy 1")) && Run->Bolts == 0 && !Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.bSold; }), TEXT("buying the last card brings new ones for free"));
			HeldSince = 2.0;
			--Step;
			break;
		}
		HeldSince = 0.0;
		if (FParse::Param(FCommandLine::Get(), TEXT("ScrapBotQuick"))) { Finish(TEXT("QUICK TOUR DONE")); return; }
		Check(Click(TEXT("Next round")) && Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == Round + 1, TEXT("the next round starts")); // then jump ahead
	// fall through
	default:
	{
		int32 Next = 20;
		for (const int32 Stop : TourStops) if (Stop > Round) { Next = Stop; break; }
		const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
		UScrapSave::Get().bStartFirstPerson = Next != 5 && Next != 13;
		UScrapSave::Get().PickedDifficulty = UScrapBalance::Get().DifficultyLevels.Last().Id; // to see everything
		Game->StartRunAt(Next, All[Next % All.Num()].Id);
		Check(Game->GetLevelIndex() == UScrapBalance::Get().DifficultyLevels.Num() - 1, TEXT("the run uses the chosen difficulty"));
		Run->Special = UScrapBalance::Get().Specials[Next / 4 % UScrapBalance::Get().Specials.Num()].Id; // 5, 9, 13, 17 and 20 each show another
		break;
	}
	}
}

bool AScrapBot::NextInQueue()
{
	while (Queue.IsValidIndex(QueueAt))
	{
		TArray<FString> Part;
		Queue[QueueAt++].ParseIntoArrayWS(Part);
		if (Part.Num() < 7) continue;
		const UScrapBalance& B = UScrapBalance::Get();
		QueueTag = Part[0];
		// The level can name a map too, such as 3@Hellforge.
		FString Where;
		if (FString Number; Part[2].Split(TEXT("@"), &Number, &Where)) Part[2] = Number;
		UScrapSave& Save = UScrapSave::Get();
		Save.PickedDifficulty = B.DifficultyLevels[FMath::Clamp(FCString::Atoi(*Part[2]), 1, B.DifficultyLevels.Num()) - 1].Id;
		Save.PickedMap = B.FindMap(FName(*Where)).Id;
		Save.bStartFirstPerson = Part[3] == TEXT("first");
		bTrial = Part[5] == TEXT("trial");
		// expert has every good habit; s5 and so on try them one by one.
		Care = 1.f;
		// A plan can follow, such as expert:tank.
		Style = OnlySpecial = NAME_None;
		if (FString Mode, Plan; Part[5].Split(TEXT(":"), &Mode, &Plan)) { Part[5] = Mode; Style = FName(*Plan); }
		// aggressive and defensive are the expert too, and only fight differently.
		Nerve = Part[5] == TEXT("aggressive") ? 1.f : Part[5] == TEXT("defensive") ? -1.f : 0.f;
		Skill = Part[5] == TEXT("expert") || Nerve != 0.f ? AllHabits : Part[5].StartsWith(TEXT("s")) ? FCString::Atoi(*Part[5].RightChop(1)) : 0;
		NextSeed = FMath::Max(1, FCString::Atoi(*Part[6]));
		FMath::RandInit(NextSeed);
		FMath::SRandInit(NextSeed);
		RealTime = Survived = PhaseTime = StepTime = 0.f;
		Step = 0;
		Game->StartRunAt(FCString::Atoi(*Part[4]), FName(*Part[1]));
		// Gifts: Item*2, @Stat=5, #Weapon:Tier*6 (replaces the weapons held).
		bool bCleared = false;
		for (int32 i = 7; i < Part.Num(); ++i)
		{
			FString Name = Part[i], Count;
			if (Name.StartsWith(TEXT("$"))) { OnlySpecial = FName(*Name.RightChop(1)); if (!Run->Special.IsNone()) Run->Special = OnlySpecial == "no" ? NAME_None : OnlySpecial; continue; }
			if (Name.StartsWith(TEXT("@")))
			{
				FString Stat, Amount;
				Name.RightChop(1).Split(TEXT("="), &Stat, &Amount);
				const int64 Which = StaticEnum<EScrapStat>()->GetValueByNameString(Stat);
				if (Which == INDEX_NONE) Check(false, TEXT("unknown stat ") + Name); else Run->AddStat(static_cast<EScrapStat>(Which), FCString::Atof(*Amount));
				continue;
			}
			int32 Times = 1;
			if (FString Left; Name.Split(TEXT("*"), &Left, &Count)) { Name = Left; Times = FCString::Atoi(*Count); }
			FScrapOffer Offer;
			if (Name.StartsWith(TEXT("#")))
			{
				FString Id, Tier;
				Name.RightChop(1).Split(TEXT(":"), &Id, &Tier);
				Offer.Kind = EScrapOfferKind::Weapon;
				Offer.Id = FName(*Id);
				Offer.Tier = FMath::Clamp(FCString::Atoi(*Tier), 1, UScrapRun::MaxTier);
				if (!bCleared) Run->Weapons.Reset();
				bCleared = true;
			}
			else
			{
				Offer.Kind = EScrapOfferKind::Item;
				Offer.Id = FName(*Name);
				if (const FScrapItemDef* I = B.FindItem(Offer.Id)) Offer.Tier = FMath::Max(1, I->Tier); else { Check(false, TEXT("unknown item ") + Name); continue; }
			}
			for (int32 n = 0; n < Times; ++n) if (Run->Grant(Offer, true) != EScrapBuyResult::Bought) Check(false, TEXT("could not give ") + Name);
		}
		Run->HP = Run->GetMaxHP();
		return true;
	}
	return false;
}

void AScrapBot::TickPlainShop()
{
	if (StepTime < 0.3f) return;
	StepTime = 0.f;
	if (Step++ == 0)
	{
		// Hurt badly last round: buy safety. Hardly touched: buy damage.
		if (Has(Adapts)) Care = LowestHP < 0.3f ? 1.4f : LowestHP > 0.7f ? 0.8f : 1.f;
		Saver = Has(Saves) ? 1.4f : 1.f;
		if (!bTrial) SpendWisely(*Run);
		return;
	}
	if (bPictures && Step < 6) { Shot(FString::Printf(TEXT("shop%02d"), Game->GetRound())); return; }
	const int32 Round = Game->GetRound();
	Tap(EKeys::Enter);
	if (bNever) Check(Game->GetPhase() == EScrapPhase::Combat && Game->IsEndless(), TEXT("leaving the only shop starts the fight"));
	else if (Game->GetPhase() != EScrapPhase::Combat || Game->GetRound() != Round + 1) Check(false, TEXT("Enter starts the next round"));
}

/** Opens and uses the pause menu once. True while it is busy doing so. */
bool AScrapBot::PlayPauseMenu()
{
	if (PauseStep >= (bTour ? 160 : 100) || bDie || (PauseStep == 0 && PhaseTime < 4.f)) return false;
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	switch (PauseStep++)
	{
	case 0: ReleaseAll(); Tap(EKeys::Escape); break;
	// A level up can come in the very same frame and win. Then try again, but not forever.
	case 10: if (!PC->IsPauseMenuOpen() && ++PauseRetries <= 3) PauseStep = 0; break;
	// With a controller, up from the first button is the last one. A few frames apart, as the menu has to be drawn in between.
	case 12: if (bTour && !PC->IsUsingPad()) Tap(EKeys::Gamepad_DPad_Up); break; // this push only shows where you are
	case 14: if (bTour) { Check(UI->GetSelected().IsEmpty() || UI->GetSelected() == TEXT("Resume"), TEXT("the pause menu starts on Resume")); Tap(EKeys::Gamepad_DPad_Up); } break;
	case 16: if (bTour) { Check(UI->GetSelected() == TEXT("Main menu") && !UI->FindButton(TEXT("Quit game")), FString::Printf(TEXT("up from the top goes to the bottom (%s, controller %d)"), *UI->GetSelected(), PC->IsUsingPad())); Tap(EKeys::Gamepad_DPad_Down); } break;
	case 18: if (bTour) Check(UI->GetSelected() == TEXT("Resume"), TEXT("down from the bottom goes back to the top")); break;
	case 20: Check(PC->IsPauseMenuOpen() && PC->IsPaused(), TEXT("Escape pauses")); Check(!UI->FindButton(TEXT("Items")), TEXT("the items are only a button in the shop")); Shot(TEXT("05_pause")); break;
	case 22: if (bTour) Check(Click(TEXT("Help")) && UI->GetPage() == EScrapPage::Help, TEXT("Help opens from the pause menu")); break;
	case 24: if (bTour) Shot(TEXT("09_help_weapons")); break;
	case 26: if (bTour) Check(Click(TEXT("Items")), TEXT("Help shows items")); break;
	case 28: if (bTour) Shot(TEXT("09_help_items")); break;
	case 30: if (bTour) Check(Click(TEXT("Specials")), TEXT("Help shows specials")); break;
	case 32: if (bTour) Shot(TEXT("09_help_specials")); break;
	case 33: if (bTour) Check(Click(TEXT("Weapon sets")), TEXT("Help shows weapon sets")); break;
	case 35: if (bTour) Shot(TEXT("09_help_sets")); break;
	case 37: if (bTour) Check(Click(TEXT("Evil clankers")), TEXT("Help shows evil clankers")); break;
	case 39: if (bTour) Shot(TEXT("09_help_enemies")); break;
	case 40: if (bTour) Check(Click(TEXT("Clankers")), TEXT("Help shows the playable clankers")); break;
	case 42: if (bTour) Shot(TEXT("09_help_clankers")); break;
	case 44: if (bTour) Check(Click(TEXT("Strategy guide")), TEXT("Help shows the strategy guide")); break;
	case 45: if (bTour)
	{
		// Every page of the guide with a controller, and back around to the first.
		bool bAll = true;
		for (int32 i = 1; i <= 7; ++i)
		{
			Tap(EKeys::Gamepad_DPad_Right);
			bAll &= UI->GetHelpTab() == 6 && UI->GetGuidePage() == i % 7;
		}
		Check(bAll, TEXT("right turns the pages of the strategy guide"));
		Tap(EKeys::Gamepad_DPad_Left);
		Check(UI->GetHelpTab() == 6 && UI->GetGuidePage() == 6, TEXT("left turns them back"));
		Tap(EKeys::Gamepad_LeftShoulder);
		const int32 Before = UI->GetHelpTab();
		Tap(EKeys::Gamepad_RightShoulder);
		Check(Before == 5 && UI->GetHelpTab() == 6, TEXT("LB and RB switch the Help tabs"));
	}
	break;
	// The stick pushed down and a little sideways: it scrolls, and stays on the page.
	case 46: if (bTour)
	{
		if (HelpFrames == 0) Shot(TEXT("09_help_guide"));
		ScrapPad::FState S;
		const bool bPush = HelpFrames > 20 && HelpFrames < 60;
		if (bPush) { S.LY = -0.8f; S.LX = 0.4f; }
		ScrapPad::Feed(S);
		if (++HelpFrames < 64) { --PauseStep; break; }
		Check(UI->GetScroll() > 60.f && UI->GetHelpTab() == 6 && UI->GetGuidePage() == 6, FString::Printf(TEXT("a slanted stick only scrolls the guide (%.0f)"), UI->GetScroll()));
	}
	break;
	// The last Rare items are the ones whose text depends on the build.
	case 47: if (bTour) Check(Click(TEXT("Items")), TEXT("Help goes back to items")); break;
	case 48: if (bTour) UI->SetRarity(3); break;
	case 50: if (bTour) UI->ScrollHelp(100000.f); break;
	case 51: if (bTour) Shot(TEXT("09_help_rare")); break;
	case 53: if (bTour) { UI->SetRarity(0); Tap(EKeys::Escape); Check(UI->GetPage() == EScrapPage::None && PC->IsPauseMenuOpen(), TEXT("Help closes")); } break;
	case 54: if (bTour) Check(Click(TEXT("Settings")) && UI->GetPage() == EScrapPage::Settings, TEXT("Settings opens while paused")); break;
	case 56: if (bTour) { Tap(EKeys::Escape); Check(UI->GetPage() == EScrapPage::None && PC->IsPauseMenuOpen(), TEXT("Escape goes back one screen")); Check(UI->GetSelected() == TEXT("Settings"), TEXT("and lands on the button it left by")); } break;
	case 57: if (bTour) Check(Click(TEXT("Cheats")) && UI->GetPage() == EScrapPage::CheatWarning, TEXT("Cheats asks first")); break;
	case 58: if (bTour) Shot(TEXT("08_cheat_warning")); break;
	case 59: if (bTour) Check(Click(TEXT("Cancel")) && UI->GetPage() == EScrapPage::None && Game->CountsForStats(), TEXT("saying no keeps the run normal")); break;
	case 60: if (bTour) Check(Click(TEXT("Cheats")), TEXT("Cheats asks again")); break;
	case 61: if (bTour) Check(Click(TEXT("Enable cheats")) && UI->GetPage() == EScrapPage::Cheats && !Game->CountsForStats(), TEXT("enabling cheats opens them and stops the run counting")); break;
	case 62: if (bTour) { CheatBolts = Run->Bolts; Check(Click(TEXT("Unlimited money")) && Run->Bolts > 100000, TEXT("unlimited money fills your pocket")); } break;
	case 64:
		if (!bTour) break;
		Check(Click(TEXT("Unlimited health")) && Game->HasNoDamage(), TEXT("unlimited health turns on"));
		Game->HitPlayer(99999.f, FVector::ZeroVector);
		Check(Game->GetPhase() == EScrapPhase::Combat && Run->HP == Run->GetMaxHP(), TEXT("a huge hit does nothing"));
		break;
	case 66: Shot(TEXT("08_cheats")); break;
	case 68:
		if (!bTour) break;
		Click(TEXT("Unlimited health"));
		Check(!Game->HasNoDamage(), TEXT("unlimited health turns off"));
		break;
	case 69: if (bTour) Tap(EKeys::Gamepad_DPad_Down); break; // only shows where you are
	case 70:
		if (!bTour) break;
		UI->SelectForTest(TEXT("Unlimited health"));
		Tap(EKeys::Gamepad_DPad_Down);
		Check(UI->GetSelected() == TEXT("Give items"), TEXT("down from Unlimited health goes to Give items: ") + UI->GetSelected());
		Check(Click(TEXT("Unlimited money")) && Run->Bolts == CheatBolts, TEXT("your own bolts come back"));
		break;
	case 71:
	{
		if (!bTour) break;
		const float Before = Run->GetStat(EScrapStat::Damage);
		Check(Click(UScrapRun::StatName(EScrapStat::Damage) + TEXT(" +")) && Run->GetStat(EScrapStat::Damage) == Before + 10.f, TEXT("a stat can be raised"));
		Game->UndoStatCheats();
		Check(Run->GetStat(EScrapStat::Damage) == Before, TEXT("stat changes can be undone"));
		PC->SetUsingPad(false); // the next click would do this, and the screen it draws again would take the typing away
		break;
	}
	case 72: if (bTour) Check(Click(UScrapRun::StatName(EScrapStat::Armor) + TEXT(" value")), TEXT("a stat box can be clicked")); break;
	case 73:
		if (!bTour) break;
		for (const TCHAR C : FString(TEXT("77"))) FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
		Tap(EKeys::Enter);
		Check(Run->GetStat(EScrapStat::Armor) == 77.f, FString::Printf(TEXT("a stat can be typed in (armor is %.0f)"), Run->GetStat(EScrapStat::Armor)));
		Game->UndoStatCheats();
		break;
	case 63:
	{
		if (!bTour) break;
		const int32 Level = Run->Level, Waiting = Run->PendingLevels;
		const float Damage = Run->GetStat(EScrapStat::Damage);
		Check(Click(TEXT("Clanker level +")) && Run->Level == Level + 1 && Run->PendingLevels == Waiting && Run->GetStat(EScrapStat::Damage) == Damage, TEXT("the clanker level can be raised without upgrades"));
		break;
	}
	case 65: if (bTour) Check(Click(TEXT("Clanker level value")), TEXT("the level box can be clicked")); break;
	case 67:
		if (!bTour) break;
		for (const TCHAR C : FString(TEXT("25"))) FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
		Tap(EKeys::Enter);
		Check(Run->Level == 25 && Run->PendingLevels == 0, FString::Printf(TEXT("a level can be typed in (level is %d)"), Run->Level));
		Game->SetLevel(0);
		break;
	case 74: if (bTour) Check(Click(TEXT("Infinite ammo")) && Game->HasRapidFire(), TEXT("rapid fire turns on")); break;
	case 75: if (bTour) Check(Click(TEXT("Give items")) && UI->GetPage() == EScrapPage::Give, TEXT("Give items opens")); else Tap(EKeys::Escape); break;
	case 76: if (bTour) { TabClick(TEXT("Weapons")); GunsBefore = Run->Weapons; } break;
	case 77: if (bTour) Check(Click(TEXT("Tier IV")), TEXT("a tier can be picked")); break;
	case 78:
	{
		if (!bTour) break;
		const int32 Had = Run->Bolts;
		Check(Click(TEXT("Get Rivet Gun")) && Run->Weapons.Contains(FScrapOwnedWeapon{ "RivetGun", 4 }) && Run->Bolts == Had, TEXT("a weapon is given for free"));
		break;
	}
	case 79: if (bTour) Shot(TEXT("08_give")); break;
	case 80: if (bTour) TabClick(TEXT("Items")); break;
	case 81: if (bTour) Check(Click(TEXT("Get Thicker Plating")) && Run->Items.FindRef("UpPlating") > 0, TEXT("an item is given")); break;
	case 82: if (bTour) { Tap(EKeys::Gamepad_DPad_Down); Tap(EKeys::Gamepad_DPad_Down); Tap(EKeys::Gamepad_DPad_Down); Tap(EKeys::Gamepad_DPad_Down); Tap(EKeys::Gamepad_DPad_Down); } break;
	case 88:
		if (!bTour) break;
		Shot(TEXT("08_give_controller"));
		Check(!UI->GetSelected().IsEmpty() && UI->GetSelected() != TEXT("Get Ferrous Heart"), TEXT("a controller moves through the list"));
		break;
	case 89: if (bTour) TabClick(TEXT("Specials")); break;
	case 90: if (bTour) { Check(Click(TEXT("Get Scrap Nuke")) && Run->Special == "ScrapNuke", TEXT("a special is given")); PC->SetUsingPad(false); } break;
	case 91:
		// The search finds weapons, items and specials from any tab, and letters in it are not shortcuts.
		if (bTour && SearchPart < 6)
		{
			auto Type = [this](const TCHAR* Word)
			{
				for (const TCHAR* C = Word; *C; ++C)
				{
					const FKey Key(*FString::Chr(FChar::ToUpper(*C)));
					Hold(Key, true);
					FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(*C, FModifierKeysState(), 0, false));
					Hold(Key, false);
				}
			};
			if (SearchPart == 0) Check(Click(TEXT("Search")), TEXT("the search box can be clicked"));
			else if (SearchPart == 1) Type(TEXT("catchers"));
			else if (SearchPart == 2)
			{
				Check(UI->GetPage() == EScrapPage::Give && UI->FindButton(TEXT("Get Catcher's Mitt")) && !UI->FindButton(TEXT("Get Scrap Nuke")) && !UI->FindButton(TEXT("Get Thicker Plating")), TEXT("the search finds an item from the specials, and only that"));
				Shot(TEXT("08_give_search"));
			}
			else if (SearchPart == 3) Check(Click(TEXT("Search")), TEXT("the search box can be clicked again"));
			else if (SearchPart == 4) { FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::A, FModifierKeysState(false, false, true, false, false, false, false, false, false), 0, false, 0, 0)); Type(TEXT("rivet")); }
			else Check(UI->FindButton(TEXT("Get Rivet Gun")) && !UI->FindButton(TEXT("Get Catcher's Mitt")) && !UI->FindButton(TEXT("Get Staple Sprayer")), TEXT("the search finds a weapon"));
			++SearchPart;
			--PauseStep;
			break;
		}
		if (bTour) { Tap(EKeys::Escape); Check(UI->GetPage() == EScrapPage::Cheats, TEXT("Escape goes back to Cheats")); }
		break;
	case 92:
		if (!bTour) break;
		Check(Click(TEXT("Level 5")) && Game->GetRound() == 5 && Game->GetPhase() == EScrapPhase::Combat && !PC->IsPauseMenuOpen() && !Game->CountsForStats(), TEXT("jumping to a level starts it"));
		Run->Weapons = GunsBefore;
		Run->Special = NAME_None;
		Game->JumpToRound(1); // the tour goes on from here
		KillsBefore = Run->Kills; EarnedBefore = Run->BoltsEarned; DealtBefore = Run->DamageDealt; // the round starts over, so its totals do too
		break;
	case 96: if (bTour) { ShotsBefore = Game->GetSwarm()->TimesFired; FireFrom = GetWorld()->GetTimeSeconds(); Hold(EKeys::LeftMouseButton, true); } break;
	case 156:
	{
		if (!bTour) break;
		Hold(EKeys::LeftMouseButton, false);
		const float Rate = (Game->GetSwarm()->TimesFired - ShotsBefore) / FMath::Max(0.1f, GetWorld()->GetTimeSeconds() - FireFrom);
		// It cannot fire more than once a frame, and a sped up tour on a busy computer has few of them.
		Check(Rate > 2.5f, FString::Printf(TEXT("infinite ammo fires fast (%.1f shots a second over %.1f s, normally about 1)"), Rate, GetWorld()->GetTimeSeconds() - FireFrom));
		Game->SetRapidFire(false);
		break;
	}
	case 95: Check(!PC->IsPauseMenuOpen() && !PC->IsPaused(), TEXT("the game resumes")); break;
	default: break;
	}
	return true;
}

int32 AScrapBot::GetPlace() const
{
	const FVector Me = Player->GetActorLocation();
	const float Wall = Game->GetArenaHalf(), X = Wall - FMath::Abs(Me.X), Y = Wall - FMath::Abs(Me.Y);
	return X < 550.f && Y < 550.f ? 2 : FMath::Min(X, Y) < 350.f ? 1 : 0;
}

/** Looks a moment ahead in every direction and picks the safest one, with a taste for bolts. */
FVector AScrapBot::ChooseDirection()
{
	const AScrapSwarm& Swarm = *Game->GetSwarm();
	const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0);
	// With mostly hand weapons it goes up to things while it is healthy, just inside its own reach.
	int32 Hands = 0;
	float Reach = 0.f;
	for (const FScrapOwnedWeapon& W : Run->Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id); D && D->IsHand()) { ++Hands; Reach += D->Range; }
	const bool bBrawl = Hands * 2 > Run->Weapons.Num();
	Reach = Hands > 0 ? Reach / Hands * 0.8f : 0.f;
	// Whoever explodes when hurt walks right into the crowd, and backs off to heal when it gets low.
	// An aggressive one calms down when it gets low, as a person would.
	const float Bold = Nerve > 0.f && Run->HP < Run->GetMaxHP() * 0.35f ? 0.f : Nerve;
	const float Fear = FMath::Pow(1.7f, -Bold);
	const bool bBull = Run->GetHurtBlast() > 0.f && Run->HP > Run->GetMaxHP() * (0.5f - 0.2f * Bold);
	const bool bHunt = Bold > 0.f && !bBrawl && !Run->Weapons.IsEmpty(); // goes after things with ranged weapons as well
	if (bHunt)
	{
		Reach = 0.f;
		for (const FScrapOwnedWeapon& W : Run->Weapons) if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Reach += D->Range;
		Reach *= 0.5f / Run->Weapons.Num();
	}
	const FScrapEnemy* Prey = bBrawl || bBull || bHunt ? Swarm.FindNearest(Me, 4000.f) : nullptr;
	const float Speed = Run->GetMoveSpeed(), Body = Player->GetRadius();
	const float Wall = Game->GetArenaHalf();

	FVector Bolt = FVector::ZeroVector;
	float Closest = 1400.f;
	for (const FScrapDrop& D : Swarm.GetDrops())
	{
		const FVector To = (D.Pos - Me) * FVector(1, 1, 0);
		const float Dist = To.Size() * (D.bRepair && Run->HP < Run->GetMaxHP() * 0.6f ? 0.3f : 1.f);
		if (Dist < Closest) { Closest = Dist; Bolt = To.GetSafeNormal(); }
	}

	// Data centers are worth a detour, up to shooting distance.
	for (const FScrapEnemy& E : Swarm.GetEnemies())
	{
		const FVector To = (E.Pos - Me) * FVector(1, 1, 0);
		if (Swarm.IsProp(E) && To.Size() * 1.4f < Closest && To.Size() > (bBrawl ? 130.f : 450.f)) { Closest = To.Size() * 1.4f; Bolt = To.GetSafeNormal(); }
	}

	// Whoever has to stand still to attack stops when something is in reach, and lets it come closer before moving on.
	bool bPlant = false;
	if (Run->GetCharacter().bStandToAttack)
	{
		float Longest = 0.f;
		for (const FScrapOwnedWeapon& W : Run->Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Longest = FMath::Max(Longest, D->Range * (D->IsMelee() ? 0.9f : Run->GetRangeMultiplier()));
		bPlant = Swarm.FindNearest(Me, Longest) != nullptr;
	}
	const float Worry = (bPlant ? 120.f : 420.f) * (1.f - 0.3f * Bold);

	// Runs in a big circle round the middle with the crowd behind it, as people do, and only turns round when the way is clearly better.
	FVector Lead = FVector::ZeroVector;
	float Pull = 0.f;
	if (Has(Circles) && !bPlant && !bBull)
	{
		int32 Crowd = 0;
		float Ahead = 0.f;
		const FVector Out = Me.SizeSquared() > 1.f ? Me.GetSafeNormal() : FVector(1, 0, 0), Left(-Out.Y, Out.X, 0);
		for (const FScrapEnemy& E : Swarm.GetEnemies())
		{
			const FVector To = (E.Pos - Me) * FVector(1, 1, 0);
			const float Dist = To.Size();
			if (Swarm.IsProp(E) || Dist > 1300.f) continue;
			++Crowd;
			Ahead += FVector::DotProduct(To, Left) / FMath::Max(Dist, 1.f) * (1.f - Dist / 1300.f);
		}
		if (Crowd < 3) Spin = 0.f;
		else
		{
			if (Spin == 0.f) Spin = Ahead > 0.f ? -1.f : 1.f;
			else if (Ahead * Spin > 2.f + Crowd * 0.25f) Spin = -Spin;
			const float Ring = Wall * 0.55f;
			Lead = (Left * Spin + Out * FMath::Clamp((Ring - Me.Size()) / (Ring * 0.5f), -1.2f, 0.8f)).GetSafeNormal();
			Pull = FMath::Min(1.f, Crowd / 8.f) * (bBrawl ? 1.2f : 3.f) * (Bold > 0.f ? 0.5f : 1.f);
		}
	}

	FVector Best = FVector::ZeroVector;
	float BestCost = MAX_flt;
	for (int32 i = 0; i <= 16; ++i)
	{
		const FVector Dir = i == 16 ? FVector::ZeroVector : FRotator(0, 22.5f * i, 0).Vector();
		float Cost = i < 16 ? 0.f : bPlant ? -14.f : 0.3f;
		Cost -= FVector::DotProduct(Dir, Bolt) * 1.2f + FVector::DotProduct(Dir, Lead) * Pull;
		for (const float T : { 0.15f, 0.4f, 0.8f })
		{
			const FVector At = Me + Dir * Speed * T;
			const float Weight = 1.2f - T;
			for (const FScrapEnemy& E : Swarm.GetEnemies())
			{
				if (bBull || (bPlant && T > 0.5f) || Swarm.IsProp(E)) continue; // holds its ground until something is about to touch it
				const float Gap = FVector::Dist2D(At, E.Pos + E.Vel * T) - Swarm.RadiusOf(E) - Body;
				if (bBrawl) Cost += Weight * (Gap < 20.f ? 25.f : Gap < 170.f ? Fear * 60.f / (Gap + 20.f) : 0.f);
				else if (Gap < Worry) Cost += Weight * (Gap < 20.f ? 25.f : Fear * 160.f / (Gap + 20.f));
			}
			for (const FScrapHostileShot& S : Swarm.GetHostileShots())
				if (FVector::Dist2D(At, S.Pos + S.Vel * T) < S.Radius + Body + 45.f) Cost += 14.f * Weight;
			for (const FScrapBlast& S : Swarm.GetBlasts())
				if (S.bHostile && FVector::Dist2D(At, S.Pos) < S.Radius + Body + 20.f) Cost += 12.f * (S.Delay - S.Age < 0.9f ? 1.f : 0.4f);
			// The floor can be the enemy as well.
			for (const FScrapPuddle& P : Swarm.GetPuddles())
				if (!P.bMine && P.Kind != EScrapPool::Oil && P.Age + T < P.Seconds && FVector::Dist2D(At, P.Pos) < P.Radius + 25.f) Cost += 7.f * Weight;
			for (const FScrapTrap& P : Swarm.GetTraps())
				if (P.Age + T > P.Warn - 0.35f && P.Age + T < P.Warn + P.Lasts() + 0.1f && FVector::Dist2D(At, P.Pos) < P.Radius + Body + 20.f) Cost += 12.f * Weight;
			if (Prey) Cost += Weight * FMath::Max(0.f, FVector::Dist2D(At, Prey->Pos) - Swarm.RadiusOf(*Prey) - Reach) * 0.012f;
			const float Edge = Wall - FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y));
			const float Near = Pull > 0.f ? 750.f : 420.f; // with a crowd near, a wall is half a trap
			if (Edge < Near) Cost += (Near - Edge) / Near * (Pull > 0.f ? 11.f : 5.f) * Weight;
		}
		if (Has(Plans) && !bPlant)
		{
			// Where would this lead? Away from the thick of it, and never into a dead end.
			const FVector Far = Me + Dir * Speed * 1.4f;
			for (const FScrapEnemy& E : Swarm.GetEnemies())
			{
				if (bBull || Swarm.IsProp(E)) continue;
				const float Gap = FVector::Dist2D(Far, E.Pos + E.Vel * 0.7f) - Swarm.RadiusOf(E);
				if (Gap < (bBrawl ? 260.f : 620.f)) Cost += Fear * (bBrawl ? 0.25f : 0.9f * (1.f - Gap / 620.f));
			}
			const float X = FMath::Max(0.f, FMath::Abs(Far.X) - Wall + 520.f), Y = FMath::Max(0.f, FMath::Abs(Far.Y) - Wall + 520.f);
			Cost += X * Y / (520.f * 520.f) * 5.f;
		}
		if (Cost < BestCost) { BestCost = Cost; Best = Dir; }
	}
	return Best;
}

/** Plays the part of someone who watches the in-game bot. */
void AScrapBot::TickWatch(EScrapPhase Phase)
{
	auto Next = [this]() { ++WatchStep; StepTime = 0.f; };
	switch (WatchStep)
	{
	case 0:
		if (PhaseTime < 6.f) return;
		Tap(EKeys::Enter);
		Tap(EKeys::Enter);
		Tap(EKeys::Right); // chooses the clanker on the screen
		Tap(EKeys::B);
		Check(Game->NextPilot == 1, TEXT("B picks the good bot"));
		Tap(EKeys::B);
		Check(Game->NextPilot == 2, TEXT("B again picks the expert bot"));
		return Next();
	case 1:
		if (StepTime < 1.f) return;
		Shot(TEXT("40_watch_menu"));
		return Next();
	case 2:
		if (StepTime < 1.f) return;
		Tap(EKeys::Enter);
		Check(Phase != Game->GetPhase() && Game->IsWatching() && Game->IsExpertPilot() && !Game->CountsForStats(), TEXT("the bot's run starts and does not count"));
		WatchFrom = Player->GetActorLocation();
		return Next();
	case 3:
		if (StepTime < 8.f) return;
		Shot(TEXT("41_watch_fight"));
		Check(Run->Kills > 0 && FVector::Dist2D(WatchFrom, Player->GetActorLocation()) > 50.f, FString::Printf(TEXT("the bot moves and fights (%d kills)"), Run->Kills));
		return Next();
	case 4:
		if (StepTime < 1.f) return;
		Tap(EKeys::F);
		Check(Game->GetWatchSpeed() == 2.f && UGameplayStatics::GetGlobalTimeDilation(this) == 2.f, TEXT("F doubles the speed"));
		Tap(EKeys::Escape);
		return Next();
	case 5:
		if (StepTime < 0.5f) return;
		Check(PC->IsPauseMenuOpen(), TEXT("you can pause the bot"));
		WatchFrom = Player->GetActorLocation();
		return Next();
	case 6:
		if (StepTime < 2.f) return;
		Shot(TEXT("42_watch_pause"));
		Check(FVector::Dist2D(WatchFrom, Player->GetActorLocation()) < 1.f, TEXT("the bot waits while paused"));
		return Next();
	case 7:
		if (StepTime < 1.f) return;
		Tap(EKeys::Enter);
		Check(!PC->IsPauseMenuOpen(), TEXT("the bot carries on after a pause"));
		return Next();
	case 8:
		if (Phase != EScrapPhase::Shop || PhaseTime < 1.2f) return;
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::Shop, TEXT("your keys do not shop for the bot"));
		Shot(TEXT("43_watch_shop"));
		return Next();
	case 9:
		if (StepTime < 0.5f) return;
		if (Phase == EScrapPhase::Shop)
		{
			Tap(EKeys::Escape);
			Check(PC->IsPauseMenuOpen(), TEXT("you can pause the bot in the shop"));
			Tap(EKeys::Enter);
			Check(!PC->IsPauseMenuOpen() && Game->GetPhase() == EScrapPhase::Shop, TEXT("the shop is still there after a pause"));
		}
		return Next();
	case 10:
		if (Phase == EScrapPhase::GameOver) { Check(false, TEXT("the bot survives three rounds")); return Finish(TEXT("WATCH ENDED")); }
		if (Phase != EScrapPhase::Combat || Game->GetRound() < 4) return;
		Check(Run->Weapons.Num() + Run->Items.Num() > 2, FString::Printf(TEXT("the bot shops (%d weapons, %d items)"), Run->Weapons.Num(), Run->Items.Num()));
		Game->GoToMainMenu();
		Check(!Game->IsWatching() && UGameplayStatics::GetGlobalTimeDilation(this) == 1.f, TEXT("leaving hands the controls back"));
		Check(UScrapSave::Get().GetTotal("Kills") == 0.f && UScrapSave::Get().BestRound.IsEmpty(), TEXT("the bot's run left no records"));
		Game->NextPilot = 0;
		Game->StartRun();
		Check(!Game->IsWatching() && Game->CountsForStats(), TEXT("your own runs still count"));
		Check(Game->GetWatchSpeed() == 1.f && Game->GetSteps() == 1, TEXT("your own run starts at normal speed"));
		return Next();
	case 11: case 12: case 13:
	{
		if (StepTime < 1.f) return;
		if (SpeedBefore == 0) { SpeedBefore = FMath::RoundToInt(Game->GetWatchSpeed()); Tap(EKeys::F); return; }
		if (StepTime < 2.f) return;
		const float Want = SpeedBefore >= 4 ? 1.f : SpeedBefore * 2.f;
		SpeedBefore = 0;
		Check(Game->GetWatchSpeed() == Want && UGameplayStatics::GetGlobalTimeDilation(this) == Want, FString::Printf(TEXT("F plays your own run at %.0fx"), Want));
		if (WatchStep < 13) return Next();
		Check(Game->CountsForStats(), TEXT("a faster run still counts"));
		return Finish(TEXT("WATCH DONE"));
	}
	default:
		return;
	}
}

bool AScrapBot::WantsSpecial(float Dt)
{
	if (!Run->IsSpecialReady()) { ReadyFor = 0.f; return false; }
	if (!Has(Patient)) return true;
	const AScrapSwarm* Swarm = Game->GetSwarm();
	int32 Near = 0;
	for (const FScrapEnemy& E : Swarm->GetEnemies()) Near += !Swarm->IsProp(E) && FVector::Dist2D(E.Pos, Player->GetActorLocation()) < 520.f;
	return Near >= 6 || Run->HP < Run->GetMaxHP() * 0.6f || Swarm->FindBoss() || (ReadyFor += Dt) > 6.f;
}

bool AScrapBot::WantsLoot() const
{
	const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run->LootItem);
	if (!I) return true;
	const float Dear = 1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run->ShopRound - 1);
	return WorthOfItem(*Run, *I, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())) * Dear > 0.45f * Run->GetRecycleValue();
}

bool AScrapBot::ShouldJump() const
{
	for (const FScrapRing& R : Game->GetSwarm()->GetRings())
		if (const float Eta = (FVector::Dist2D(R.Pos, Player->GetActorLocation()) - R.Radius) / R.Speed; !R.bHit && Eta > 0.f && Eta < 0.22f) return true;
	return false;
}

void AScrapBot::Play(float Dt)
{
	const AScrapSwarm* Swarm = Game->GetSwarm();
	const FVector Me = Player->GetActorLocation();
	if (PlayPauseMenu()) return;

	const bool bFirst = Player->IsFirstPerson();
	ViewTimer += Dt;
	const FScrapEnemy* Boss = Swarm->FindBoss();
	const FString Tag = FString::Printf(TEXT("%s%02d_%s"), Game->IsEndless() ? TEXT("endless") : TEXT("round"), Game->GetRound(), bFirst ? TEXT("first") : TEXT("top"));
	if (Boss) { if (ViewTimer > 1.5f && Boss->Age > 3.f && Boss->StateTime > 0.3f) Shot(FString::Printf(TEXT("%s_boss%d"), *Tag, Boss->State)); }
	else if (ViewTimer > 4.f && PhaseTime > 12.f && Swarm->GetEnemies().Num() >= 6) Shot(Tag);
	for (const FScrapEnemy& E : Swarm->GetEnemies())
	{
		// A mini boss in the middle of its trick, close enough to see.
		const float Away = FVector::Dist2D(E.Pos, Me);
		if (Swarm->DefOf(E).bMiniBoss && E.Age > 3.f && Away > 350.f && Away < 1000.f && (E.State == 2 || E.Charge > 0.5f)) Shot(FString::Printf(TEXT("mini_%s_%s"), *Swarm->DefOf(E).Id.ToString(), bFirst ? TEXT("first") : TEXT("top")));
	}
	if (bPictures)
	{
		// One picture of every enemy, close and in front.
		for (const FScrapEnemy& E : Swarm->GetEnemies())
		{
			const FVector To = E.Pos - Me;
			const float Away = To.Size2D();
			if (E.Age > 1.5f && Away > 250.f && Away < 750.f && (!bFirst || FVector::DotProduct(To.GetSafeNormal2D(), PC->GetControlRotation().Vector()) > 0.9f)) Shot(FString::Printf(TEXT("enemy_%s%s"), *Swarm->DefOf(E).Id.ToString(), E.bHidden ? TEXT("_hidden") : TEXT("")));
		}
		if (Swarm->BanditsCaught > 0 && !Shots.Contains(TEXT("bandit_caught"))) { UE_LOG(LogScrap, Display, TEXT("BOT note: caught a Bolt Bandit")); Shot(TEXT("bandit_caught")); }
	}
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

	// The same with a controller, and the auto-fire switch.
	if (bFirst && LookStep >= 6 && PadStep < 41 && ViewTimer > 1.f)
	{
		auto Stick = [this](const FKey& Axis, float Amount) { PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Axis, IE_Axis, Amount, false, FPlatformTime::Cycles64())); };
		const bool bAuto = UScrapSave::Get().bAutoFire;
		// After letting go of the right stick, wait until the last push is over: a long frame can still turn the view.
		if ((PadStep == 37 || PadStep == 40) && ++PadRest < 5) return;
		PadRest = 0;
		switch (PadStep++)
		{
		case 0: ReleaseAll(); LookYaw = PC->GetControlRotation().Yaw; PadFrom = Me; // fall through
		case 1: case 2: case 3: case 4: case 5: Stick(EKeys::Gamepad_RightX, 1.f); Stick(EKeys::Gamepad_LeftY, 1.f); break;
		case 6: Stick(EKeys::Gamepad_RightX, 0.f); Stick(EKeys::Gamepad_LeftY, 0.f); break;
		case 7:
			Check(PC->IsUsingPad(), TEXT("the controller is noticed"));
			// Slow frames can turn it past half way round, or stop it again before this.
			Check(FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - LookYaw)) > 3.f, TEXT("the right stick turns the view"));
			Check(FVector::Dist2D(Me, PadFrom) > 20.f, TEXT("the left stick moves"));
			Check(bAuto, TEXT("auto-fire starts on"));
			Tap(EKeys::Gamepad_FaceButton_Left);
			break;
		case 9: Check(!bAuto, TEXT("X turns auto-fire off")); Tap(EKeys::LeftShift); Tap(EKeys::V); break;
		case 11:
			Check(bFirst, TEXT("the view stays locked during a run"));
			Check(bAuto && !PC->IsUsingPad(), TEXT("Shift turns auto-fire back on")); break;
		// Move auto-fire to another key and back.
		case 12: ScrapKeys::Set("AutoFire", 0, EKeys::K); PC->ApplyKeys(); break;
		case 15: Tap(EKeys::K); break;
		case 17: Check(!bAuto, TEXT("a changed key works in the game")); ScrapKeys::Reset(); PC->ApplyKeys(); break;
		case 19: Tap(EKeys::LeftShift); break;
		case 21: Check(bAuto, TEXT("the normal key works again after a reset")); break;
		// The D-pad, sent the way a Bluetooth controller sends it.
		case 22: ReleaseAll(); PadFrom = Me; // fall through
		case 23: case 24: case 25: case 26:
		{
			ScrapPad::FState S;
			S.Buttons[ScrapPad::Up] = true;
			ScrapPad::Feed(S);
			if (!bTour) Hold(EKeys::Gamepad_DPad_Up, true); // without graphics the engine drops button presses
			break;
		}
		case 27: ScrapPad::Feed(ScrapPad::FState()); ReleaseAll(); break;
		case 28: Check(PC->IsUsingPad() && FVector::Dist2D(Me, PadFrom) > 20.f, FString::Printf(TEXT("the D-pad moves (%.0f)"), FVector::Dist2D(Me, PadFrom))); PadFrom = Me; // fall through
		case 29: case 30: case 31: { ScrapPad::FState S; S.LX = 1.f; ScrapPad::Feed(S); break; }
		case 32: ScrapPad::Feed(ScrapPad::FState()); break;
		case 33: Check(FVector::Dist2D(Me, PadFrom) > 20.f, FString::Printf(TEXT("the direct route's left stick moves (%.0f)"), FVector::Dist2D(Me, PadFrom))); break;
		// Up on the right stick looks up, and down looks down.
		case 34: LookPitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch); // fall through
		case 35: { ScrapPad::FState S; S.RY = 1.f; ScrapPad::Feed(S); break; }
		case 36: ScrapPad::Feed(ScrapPad::FState()); break;
		case 37:
		{
			const float Now = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			Check(Now > LookPitch + 0.5f, FString::Printf(TEXT("pushing the right stick up looks up (%.1f to %.1f)"), LookPitch, Now));
			LookPitch = Now;
		} // fall through
		case 38: { ScrapPad::FState S; S.RY = -1.f; ScrapPad::Feed(S); break; }
		case 39: ScrapPad::Feed(ScrapPad::FState()); break;
		case 40:
		{
			const float Now = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			Check(Now < LookPitch - 0.5f, FString::Printf(TEXT("pushing it down looks down (%.1f to %.1f)"), LookPitch, Now));
			PadDoneAt = PhaseTime;
			break;
		}
		default: break;
		}
		return;
	}

	// Held keys must really move the robot, in every round.
	const float Pace = Player->GetVelocity().Size2D();
	if (Pace > 200.f) MovedInRound = Game->GetRound();
	// A shot between two moving frames was fired on the move.
	const int32 Fired = Swarm->TimesFired - LastFired;
	(Pace > 100.f && LastPace > 100.f ? FiredMoving : FiredStanding) += FMath::Max(0, Fired);
	LastFired = Swarm->TimesFired;
	LastPace = Pace;
	if (PhaseTime > FMath::Max(bTour ? 14.f : 9.f, MoveCheckedRound == 0 ? PadDoneAt + 4.f : 0.f) && MoveCheckedRound != Game->GetRound())
	{
		MoveCheckedRound = Game->GetRound();
		if (MovedInRound != MoveCheckedRound) Check(false, FString::Printf(TEXT("keys move the clanker in round %d"), MoveCheckedRound));
	}

	// Use the special the moment it is charged, and see that the charge starts over.
	if (SpecialShotIn > 0.f && (SpecialShotIn -= Dt) <= 0.f) Shot(TEXT("special_") + Run->Special.ToString());
	const bool bUseIt = WantsSpecial(Dt);
	if (Run->IsSpecialReady() && !bUseIt) {}
	else if (Run->IsSpecialReady())
	{
		if (SpecialTaps++ % 10 == 0) Tap(SpecialsUsed % 2 ? EKeys::Gamepad_RightShoulder : EKeys::Q);
		if (SpecialTaps == 60) Check(false, TEXT("a charged special can be used"));
	}
	else if (SpecialTaps > 0 && PhaseTime < 1.f) SpecialTaps = 0; // the round ended first
	else if (SpecialTaps > 0)
	{
		SpecialTaps = 0;
		SpecialShotIn = Run->SpecialLeft > 0.f ? 0.5f : 0.6f;
		if (SpecialsUsed++ == 0) Check(Run->GetChargePart() < 0.5f, TEXT("using a special restarts its charge"));
		UE_LOG(LogScrap, Display, TEXT("BOT note: used %s in round %d at %.0f s"), *Run->Special.ToString(), Game->GetRound(), PhaseTime);
	}

	Hold(EKeys::SpaceBar, ShouldJump());

	const FScrapEnemy* Target = Swarm->FindNearest(Me, 2600.f);
	if (bFirst && Target)
	{
		const FRotator Aim = (Swarm->EnemyCenter(*Target) - Player->GetEyeLocation()).Rotation();
		PC->SetControlRotation(FMath::RInterpConstantTo(PC->GetControlRotation(), Aim, Dt, 260.f));
	}
	Hold(EKeys::LeftMouseButton, bFirst && Target && !UScrapSave::Get().bAutoFire);

	// People do not change course thirty times a second.
	if ((ReactIn -= Dt) <= 0.f) { ReactIn = Has(Quick) ? 0.12f : 0.22f; Chosen = ChooseDirection(); }
	FVector Want = Chosen;
	if (bFirst) Want = FRotator(0, -PC->GetControlRotation().Yaw, 0).RotateVector(Want);
	const float Dead = 0.38f;
	Hold(EKeys::W, Want.X > Dead);
	Hold(EKeys::S, Want.X < -Dead);
	Hold(EKeys::D, Want.Y > Dead);
	Hold(EKeys::A, Want.Y < -Dead);
}
