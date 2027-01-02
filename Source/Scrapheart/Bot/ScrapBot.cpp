// The test bot itself: how it starts, what it does each frame, its reports and its queue of runs.
#include "ScrapBot.h"
#include "AudioMixerBlueprintLibrary.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "RHIStats.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "SScrapRoot.h"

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
		for (const FScrapItemDef& I : UScrapBalance::Get().Items)
			Out += I.Id.ToString() + TEXT("\t") + SScrapRoot::PictureOfItem(I) + TEXT("\t") +
				UScrapRun::DescribeItem(I).Replace(TEXT("\n"), TEXT(" / ")) + TEXT("\n");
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
	if (FParse::Value(Cmd, TEXT("ScrapBotLevel="), Level))
		UScrapSave::Get().PickedDifficulty =
			UScrapBalance::Get().DifficultyLevels[FMath::Clamp(Level, 1, UScrapBalance::Get().DifficultyLevels.Num()) - 1].Id;
	FString Map;
	if (FParse::Value(Cmd, TEXT("ScrapBotMap="), Map))
	{
		StartMap = UScrapBalance::Get().FindMapIndex(FName(*Map));
		UScrapSave::Get().PickedMap = UScrapBalance::Get().Maps[StartMap].Id;
	}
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
	if (bDown)
		Held.Add(Key);
	else
		Held.Remove(Key);

	// Without graphics the viewport has no size and the engine drops its keys, so play keys go straight to the player.
	const EScrapPhase Phase = GetWorld()->GetAuthGameMode<AScrapGameMode>()->GetPhase();
	int32 ViewX = 0, ViewY = 0;
	PC->GetViewportSize(ViewX, ViewY);
	const bool bViewportDeaf = ViewY == 0 && Phase == EScrapPhase::Combat && !PC->IsPauseMenuOpen();
	if (Key.IsMouseButton() || bViewportDeaf)
	{
		PC->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Key, bDown ? IE_Pressed : IE_Released,
			bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		return;
	}
	const uint32* KeyCode = nullptr;
	const uint32* CharCode = nullptr;
	FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
	const FKeyEvent Event(
		Key, FModifierKeysState(), FSlateApplication::Get().GetUserIndexForKeyboard(), false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
	if (bDown)
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
	else
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
}

void AScrapBot::Tap(const FKey& Key)
{
	Hold(Key, true);
	Hold(Key, false);
}

bool AScrapBot::Click(const FString& Label, bool bDown, bool bUp)
{
	const TSharedPtr<SWidget> Button = PC->GetInterface() ? PC->GetInterface()->FindButton(Label) : nullptr;
	const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("ScrapBotClicks"));
	if (bTrace)
		UE_LOG(LogScrap, Display, TEXT("BOT looks for %s: %s, %s"), *Label, Button ? *Button->GetCachedGeometry().ToString() : TEXT("no such button"),
			*PC->GetInterface()->GetSelected());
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
		UE_LOG(LogScrap, Display, TEXT("BOT click %s at %.0f, %.0f: %s"), *Label, At.X, At.Y,
			*App.LocateWindowUnderMouse(At, App.GetInteractiveTopLevelWindows(), false).ToString());
	if (bUp) App.ProcessMouseButtonUpEvent(Up);
	return true;
}

void AScrapBot::MoveMouse(float X)
{
	PC->InputKey(FInputKeyEventArgs(
		nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), EKeys::MouseX, IE_Axis, X, false, FPlatformTime::Cycles64()));
}

void AScrapBot::ReleaseAll()
{
	for (const FKey& Key : Held.Array()) Hold(Key, false);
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
		Check(Written.Contains(TEXT("\"e\":\"start\"")) && Written.Contains(TEXT("\"e\":\"round\"")) &&
				(Game->GetPhase() != EScrapPhase::GameOver && Game->GetPhase() != EScrapPhase::Victory || Written.Contains(TEXT("\"e\":\"end\""))),
			TEXT("the run is written to the play log"));
		// Saving included. A frame lasts 16 ms at 60 frames a second.
		const double Each = J.Cost / FMath::Max(1, J.Ticks) * 1000.0;
		// A short run is mostly the saving at the start and the end, which says nothing about a frame.
		if (!bScreens && J.Ticks > 3000)
			Check(Each < 0.25, FString::Printf(TEXT("the play log costs next to nothing (%.4f ms a frame, %d characters)"), Each, Written.Len()));
	}
	UE_LOG(LogScrap, Display, TEXT("BOT RESULT: %s, %s, round %d, %d failed checks, %.0f s real time"), *Why, *Run->CharacterId.ToString(),
		Game->GetRound(), Failures, RealTime);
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
		UE_LOG(LogScrap, Display, TEXT("BOT HARVEST %d: %d of %d, boxes waiting %d, earned %d | other:%.0f/%d%s"), Game->GetRound(),
			Game->GetHarvested(), Game->GetHarvestLeft(), Run->PendingBoxes, Run->BoltsEarned - EarnedBefore, Run->OtherDamage, Run->OtherKills,
			*Shares);
		const float Dealt = Run->DamageDealt - DealtBefore;
		if (FMath::Abs(Run->GetRoundDamage() - Dealt) > 2.f + Dealt * 0.01f || Run->GetRoundKills() != Run->Kills - KillsBefore)
			Check(false,
				FString::Printf(TEXT("damage and kills per weapon add up (%.0f of %.0f, %d of %d)"), Run->GetRoundDamage(), Dealt,
					Run->GetRoundKills(), Run->Kills - KillsBefore));
	}
	static const TCHAR* const Places[] = { TEXT("open"), TEXT("wall"), TEXT("corner") };
	UE_LOG(LogScrap, Display, TEXT("BOT PLACE open:%.0f wall:%.0f corner:%.0f died:%s"), PlaceTime[0], PlaceTime[1], PlaceTime[2],
		Game->GetPhase() == EScrapPhase::GameOver ? Places[GetPlace()] : TEXT("no"));
	if (Run->GetCharacter().bStandToAttack)
		Check(FiredMoving == 0, FString::Printf(TEXT("only attacks while standing still (%d standing, %d moving)"), FiredStanding, FiredMoving));
	FiredStanding = FiredMoving = 0;
	UE_LOG(LogScrap, Display,
		TEXT(
			"BOT ROUND %d: %.0f s, lowest HP %.0f%%, took %.0f of %.0f, killed %d, earned %d, dealt %.0f, peak %d enemies, frame %.1f ms avg %.0f worst (game %.1f, draw %.1f, gpu %.1f) |%s"),
		Game->GetRound(), PhaseTime, LowestHP * 100.f, DamageTaken, Run->GetMaxHP(), Run->Kills - KillsBefore, Run->BoltsEarned - EarnedBefore,
		Run->DamageDealt - DealtBefore, MostEnemies, Frames ? FrameSum / Frames * 1000.0 : 0.0, WorstFrame * 1000.0, GameSum / FMath::Max(1, Frames),
		RenderSum / FMath::Max(1, Frames), GpuSum / FMath::Max(1, Frames), *Guns);
	if (Run->GetPerk(EScrapPerk::ChickenGold) > 0.f && Run->GetPerk(EScrapPerk::Chicken) > 0.f && !Game->IsEndless())
	{
		// Pausing stops the chicken, but not PhaseTime, which starts a frame or two late. On a sped up tour those are long.
		const int32 Gold = Game->GetSwarm()->GoldBolts;
		Check(Gold >= PhaseTime - 7.f && Gold <= PhaseTime + 3.f,
			FString::Printf(TEXT("the golden chicken drops a bolt a second (%d in %.0f s)"), Gold, PhaseTime));
	}
	// How strong it was at this point, so the strategy guide can say what a winning run looks like.
	if (bQueue && !bTrial)
	{
		int32 Tiers = 0;
		for (const FScrapOwnedWeapon& W : Run->Weapons) Tiers += W.Tier;
		FString Bench = FString::Printf(TEXT("%d Weapons:%d Tiers:%d Level:%d"), Game->GetRound(), Run->Weapons.Num(), Tiers, Run->Level);
		for (const EScrapStat Stat : { EScrapStat::Damage, EScrapStat::Melee, EScrapStat::Ranged, EScrapStat::Fire, EScrapStat::Engineering,
				 EScrapStat::AttackSpeed, EScrapStat::CritChance, EScrapStat::MaxHP, EScrapStat::Armor, EScrapStat::Dodge, EScrapStat::Regen,
				 EScrapStat::LifeSteal, EScrapStat::Speed, EScrapStat::Luck, EScrapStat::EnemyDamage })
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
	const EScrapPhase Phase = Game->GetPhase();
	if (bTrial && Phase == EScrapPhase::Combat) Run->PendingLevels = Run->PendingBoxes = 0;
	if (RealTime > 420.f)
	{
		Check(false, TEXT("finished in time"));
		Finish(TEXT("TIMEOUT"));
		return;
	}

	if (Phase != LastPhase)
	{
		if (LastPhase == EScrapPhase::Combat) ReportRound();
		LastPhase = Phase;
		PhaseTime = StepTime = 0.f;
		Step = 0;
		ReleaseAll();
		if (Phase == EScrapPhase::Combat)
		{
			LowestHP = 1.f;
			LastHP = Run->HP;
			DamageTaken = 0.f;
			KillsBefore = Run->Kills;
			EarnedBefore = Run->BoltsEarned;
			DealtBefore = Run->DamageDealt;
			MostEnemies = Frames = 0;
			for (float& T : PlaceTime) T = 0.f;
			Spin = 0.f;
			FrameSum = WorstFrame = GameSum = RenderSum = GpuSum = 0.0;
			ViewTimer = 0.f;
			if (bSurvive) Run->Weapons.Reset();
			if (Game->IsEndless())
				Run->AddStat(EScrapStat::ExtraLives, -Run->GetStat(EScrapStat::ExtraLives));
			else if (bTour || bSurvive || bEndless || (bPictures && !bDie))
				Run->AddStat(EScrapStat::ExtraLives, 99.f); // the tour must see every stop
		}
	}
	PhaseTime += Dt;
	StepTime += Dt;
	if (bScreens)
	{
		if (PhaseTime > 1.f || ScreenAt > 0) TickScreens();
		return;
	}
	if (bWatch)
	{
		TickWatch(Phase);
		return;
	}
	if (bBites)
	{
		if (PhaseTime > 1.f || BiteCase >= 0) TickBites();
		return;
	}
	if (bRules)
	{
		if (PhaseTime > 1.f || RuleTime > 0.f || RuleCase > 0) TickRules();
		return;
	}
	if (Phase == EScrapPhase::Combat && StopAfter > 0.f && (Played += Dt) > StopAfter)
	{
		ReportRound();
		Finish(TEXT("STOPPED EARLY"));
		return;
	}

	if (bTour && (Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot || Phase == EScrapPhase::Shop)) LookForFlash();
	switch (Phase)
	{
	case EScrapPhase::MainMenu: TickMenus(); break;

	case EScrapPhase::Combat:
		Survived += Dt;
		if (PostcardYaw > -900.f) Postcard();
		if (!PC->IsPauseMenuOpen())
		{
			// Screenshots stall the game, so those frames are left out.
			if (Now - LastShot > 1.0)
			{
				GameSum += FPlatformTime::ToMilliseconds(GGameThreadTime);
				RenderSum += FPlatformTime::ToMilliseconds(GRenderThreadTime);
				GpuSum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
				++Frames;
				FrameSum += Frame;
				WorstFrame = FMath::Max(WorstFrame, Frame);
			}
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

	case EScrapPhase::LevelUp: TickLevelUp(); break;

	case EScrapPhase::Loot: TickLoot(); break;

	case EScrapPhase::Special: TickSpecialPick(); break;

	case EScrapPhase::Shop:
		if (bTour)
			TickTourShop();
		else
			TickPlainShop();
		break;

	case EScrapPhase::GameOver:
	case EScrapPhase::Victory: TickEnd(Phase); break;

	default: break;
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
		// A plan can follow, and how it shops and fights, such as expert:tank+wild+far.
		Style = OnlySpecial = NAME_None;
		Shopper = EShopper::Best;
		Space = 0.f;
		if (FString Mode, Rest; Part[5].Split(TEXT(":"), &Mode, &Rest))
		{
			Part[5] = Mode;
			TArray<FString> Words;
			Rest.ParseIntoArray(Words, TEXT("+"));
			for (const FString& Word : Words)
				if (Word == TEXT("wild"))
					Shopper = EShopper::Wild;
				else if (Word == TEXT("second"))
					Shopper = EShopper::Second;
				else if (Word == TEXT("curious"))
					Shopper = EShopper::Curious;
				else if (Word == TEXT("far") || Word == TEXT("close"))
					Space = Word == TEXT("far") ? 1.f : -1.f;
				else
					Style = FName(*Word);
		}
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
			if (Name.StartsWith(TEXT("$")))
			{
				OnlySpecial = FName(*Name.RightChop(1));
				if (!Run->Special.IsNone()) Run->Special = OnlySpecial == "no" ? NAME_None : OnlySpecial;
				continue;
			}
			if (Name.StartsWith(TEXT("@")))
			{
				FString Stat, Amount;
				Name.RightChop(1).Split(TEXT("="), &Stat, &Amount);
				const int64 Which = StaticEnum<EScrapStat>()->GetValueByNameString(Stat);
				if (Which == INDEX_NONE)
					Check(false, TEXT("unknown stat ") + Name);
				else
					Run->AddStat(static_cast<EScrapStat>(Which), FCString::Atof(*Amount));
				continue;
			}
			int32 Times = 1;
			if (FString Left; Name.Split(TEXT("*"), &Left, &Count))
			{
				Name = Left;
				Times = FCString::Atoi(*Count);
			}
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
				if (const FScrapItemDef* I = B.FindItem(Offer.Id))
					Offer.Tier = FMath::Max(1, I->Tier);
				else
				{
					Check(false, TEXT("unknown item ") + Name);
					continue;
				}
			}
			for (int32 n = 0; n < Times; ++n)
				if (Run->Grant(Offer, true) != EScrapBuyResult::Bought) Check(false, TEXT("could not give ") + Name);
		}
		Run->HP = Run->GetMaxHP();
		return true;
	}
	return false;
}

/** The last screen of a run. What is checked, and what comes next, depends on the kind of test. */
void AScrapBot::TickEnd(EScrapPhase Phase)
{
	if (PhaseTime > 2.5f) Shot(Phase == EScrapPhase::Victory ? TEXT("90_victory") : TEXT("91_gameover"));
	if (PhaseTime < 4.f) return;
	if (!bTour && !bDie && EndRun(Phase)) return;
	if (bDie && EndLostOnPurpose(Phase)) return;
	if (bTour && EndTourRun(Phase)) return;
	LeaveEnd(Phase);
}

/** Ordinary runs: checks and logs the result, and starts the next run of a queue. True when there is nothing more to do here now. */
bool AScrapBot::EndRun(EScrapPhase Phase)
{
	if (EndEndless(Phase)) return true;
	if (Game->GetMapIndex() > 0 && Game->GetRound() >= 6 && !bQueue)
	{
		const AScrapSwarm* W = Game->GetSwarm();
		Check(W->TrapsOpened > 0 && W->PoolsMade > 0 && W->TricksDone > 0,
			FString::Printf(
				TEXT("this map fights back (%d traps, %d burning or toxic pools, %d tricks)"), W->TrapsOpened, W->PoolsMade, W->TricksDone));
	}
	if (Game->GetRound() >= 6 && FirstRound == 1 && !bQueue)
		Check(UScrapSave::Get().GetTotal("DataCenters") > 0,
			FString::Printf(TEXT("data centers were found and broken (%.0f, with %.0f boxes)"), UScrapSave::Get().GetTotal("DataCenters"),
				UScrapSave::Get().GetTotal("Boxes")));
	LogResult(Phase);
	if (bQueue)
	{
		if (!NextInQueue())
		{
			ReportShops();
			Finish(TEXT("QUEUE DONE"));
		}
		return true;
	}
	if (bSurvive)
	{
		Check(Phase == EScrapPhase::Victory && !Game->WasBossKilled(), TEXT("outlasting the boss clock wins"));
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && PC->GetInterface()->GetPage() == EScrapPage::Characters,
			TEXT("New run after a win goes to choosing a clanker"));
		Finish(TEXT("SURVIVED"));
		return true;
	}
	if (--RunsLeft > 0)
	{
		if (View.IsEmpty()) UScrapSave::Get().bStartFirstPerson = !UScrapSave::Get().bStartFirstPerson;
		const TArray<FScrapCharacterDef>& All = UScrapBalance::Get().Characters;
		const int32 Who = All.IndexOfByPredicate([this](const FScrapCharacterDef& C) { return C.Id == Run->CharacterId; });
		Game->StartRunAt(FirstRound, All[(Who + 1) % All.Num()].Id);
		return true;
	}
	return false;
}

/** Endless and Never Ending: the win begins endless, and the time and score at its end are recorded. False for other runs. */
bool AScrapBot::EndEndless(EScrapPhase Phase)
{
	if (bEndless && Phase == EScrapPhase::Victory)
	{
		const int32 Wins = UScrapSave::Get().Wins.FindRef(Run->CharacterId);
		Tap(EKeys::C);
		Run->AddStat(EScrapStat::MaxHP, 400.f); // it has to last a little, as the records are what is checked
		Run->Heal(9999.f);
		Check(Wins == 1 && Game->IsEndless() && Run->bNoPauses && Run->PendingLevels == 0 && Run->PendingBoxes == 0,
			TEXT("the win is saved and endless begins, without level ups and boxes"));
		return true;
	}
	if (bEndless || bNever)
	{
		const FScrapRecord R = UScrapSave::Get().GetRecord(Game->GetMode(), UScrapSave::LevelKey("Normal", Game->GetMap().Id));
		Check(Game->IsEndless() && R.Longest == Game->GetEndlessTime() && R.Longest > 5.f && R.Runs == 1 && R.Wins == (bEndless ? 1 : 0),
			FString::Printf(TEXT("the time survived is recorded once (%s, threat %.1f)"), *UScrapRun::FormatTime(R.Longest), Game->GetThreat()));
		Check(R.Top.Num() == 1 && R.Top[0].Score == Game->GetScore() && R.HighScore > 0,
			FString::Printf(TEXT("the score is recorded (%d)"), R.HighScore));
		// After round 20 nothing stops the fight any more. Never Ending keeps its level ups.
		if (bNever)
			Check(LevelsPicked > 0 && Run->Level >= LevelsPicked, FString::Printf(TEXT("levels were gained and picked (%d)"), LevelsPicked));
		else
			Check(Run->PendingLevels == 0 && Run->PendingBoxes == 0, TEXT("endless brings no level ups or boxes"));
		Tap(EKeys::C);
		Check(Game->GetPhase() == EScrapPhase::GameOver, TEXT("endless cannot be continued"));
		Finish(bNever ? TEXT("NEVER ENDING DONE") : TEXT("ENDLESS DONE"));
		return true;
	}
	return false;
}

/** The lines that Playtest.py reads: what did the damage, and how the run went with which weapons and items. */
void AScrapBot::LogResult(EScrapPhase Phase) const
{
	FString Owned;
	for (const FScrapOwnedWeapon& W : Run->Weapons) Owned += FString::Printf(TEXT(" #%s:%d"), *W.Id.ToString(), W.Tier);
	if (!Run->Special.IsNone()) Owned += TEXT(" $") + Run->Special.ToString();
	for (const TPair<FName, int32>& I : Run->Items) Owned += FString::Printf(TEXT(" %s*%d"), *I.Key.ToString(), I.Value);
	FString Hurt;
	for (const TPair<FName, float>& H : Game->HurtBy) Hurt += FString::Printf(TEXT(" %s:%.0f"), *H.Key.ToString(), H.Value);
	UE_LOG(LogScrap, Display, TEXT("BOT HURT by=%s |%s"),
		Phase == EScrapPhase::GameOver ? *Game->GetKilledBy().Replace(TEXT(" "), TEXT("_")) : TEXT("-"), *Hurt);
	UE_LOG(LogScrap, Display, TEXT("BOT FINAL character=%s round=%d won=%d level=%s map=%s view=%s tag=%s alive=%.0f dealt=%.0f earned=%d |%s"),
		*Run->CharacterId.ToString(), Game->GetRound(), Phase == EScrapPhase::Victory ? 1 : 0, *UScrapSave::Get().PickedDifficulty.ToString(),
		*Game->GetMap().Id.ToString(), Player->IsFirstPerson() ? TEXT("first") : TEXT("top"), QueueTag.IsEmpty() ? TEXT("-") : *QueueTag, Survived,
		Run->DamageDealt, Run->BoltsEarned, *Owned);
}

/** The loss is recorded, and continuing asks first and goes to the shop. True until the continued run is lost as well. */
bool AScrapBot::EndLostOnPurpose(EScrapPhase Phase)
{
	Check(Phase == EScrapPhase::GameOver && Run->HP <= 0.f, TEXT("standing still loses the run"));
	UScrapSave& Save = UScrapSave::Get();
	if (Game->CountsForStats())
	{
		Check(Save.BestRound.Contains(Run->CharacterId), TEXT("an honest loss is recorded"));
		Save.BestRound.Remove(Run->CharacterId);
		const int32 Round = Game->GetRound();
		if (PC->GetInterface()->GetPage() == EScrapPage::None) Tap(EKeys::C);
		Check(PC->GetInterface()->GetPage() == EScrapPage::ContinueWarning && Game->GetPhase() == EScrapPhase::GameOver && Game->CountsForStats(),
			TEXT("continuing asks first"));
		if (bPictures && !Shots.Contains(TEXT("15_continue")))
		{
			Shot(TEXT("15_continue"));
			Save.BestRound.Add(Run->CharacterId, 1);
			return true;
		}
		Tap(EKeys::Escape);
		Check(PC->GetInterface()->GetPage() == EScrapPage::None && Game->GetPhase() == EScrapPhase::GameOver, TEXT("saying no goes back"));
		Tap(EKeys::C);
		Tap(EKeys::Enter);
		Check((Game->GetPhase() == EScrapPhase::Shop || Game->GetPhase() == EScrapPhase::LevelUp) && Game->IsRetry() &&
				Game->GetRound() == Round - 1 && Run->PendingLevels == 0 && Run->HP == Run->GetMaxHP() && !Game->CountsForStats(),
			TEXT("continuing goes to the shop, with the lost round next"));
		return true;
	}
	Check(!Save.BestRound.Contains(Run->CharacterId), TEXT("a continued run is not recorded"));
	return false;
}

/** The tour wins, plays on in endless, and then loses on purpose to see that screen again. True until that is done. */
bool AScrapBot::EndTourRun(EScrapPhase Phase)
{
	if (Phase == EScrapPhase::Victory)
	{
		bTourWon = true;
		Check(UScrapSave::Get()
					.GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(Game->GetLevel().Id, Game->GetMap().Id))
					.WinsBy.FindRef(Run->CharacterId) > 0,
			TEXT("the win is recorded under its difficulty"));
		Check(Click(TEXT("Endless")), TEXT("endless can be chosen after a win"));
		return true;
	}
	if (!bTourNew)
	{
		bTourNew = true;
		Check(Game->IsEndless() &&
				UScrapSave::Get().GetRecord(EScrapMode::Rounds, UScrapSave::LevelKey(UScrapSave::Get().PickedDifficulty, Game->GetMap().Id)).Longest >
					1.f,
			TEXT("endless time is recorded"));
		// Now lose on purpose, to see that screen again.
		bTour = false;
		const FName Who = Run->CharacterId;
		const int32 Map = Game->GetMapIndex();
		Check(Click(TEXT("Restart run")) && Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == 1 && Run->Kills == 0,
			TEXT("clicking Restart run starts clean"));
		Check(Run->CharacterId == Who && Game->GetMapIndex() == Map, TEXT("with the same clanker and map"));
		bTour = true;
		Run->TakeHit(0.f, GetWorld()->GetTimeSeconds() - 100.f);
		Game->HitPlayer(99999.f, FVector::ZeroVector);
		if (Game->GetPhase() == EScrapPhase::Combat) Game->HitPlayer(99999.f, FVector::ZeroVector);
		return true;
	}
	return false;
}

/** Leaves the last screen by its first button, and ends the test. */
void AScrapBot::LeaveEnd(EScrapPhase Phase)
{
	const FString Why = Phase == EScrapPhase::Victory ? TEXT("VICTORY") : bTour ? TEXT("TOUR DONE") : TEXT("DEFEAT");
	const int32 Round = Game->GetRound();
	UE_LOG(LogScrap, Display, TEXT("BOT ended on round %d of %d with %d kills"), Round, Game->GetRoundCount(), Run->Kills);
	if (bTour) Check(SpecialsUsed >= 3, FString::Printf(TEXT("specials charge and fire (%d times)"), SpecialsUsed));
	if (bTour) Check(FlashLooks > 20, FString::Printf(TEXT("new screens were looked at in their first frame (%d)"), FlashLooks));
	if (bTour) Check(bTourWon, TEXT("the tour reached the boss and won"));
	if (bTour) Check(Click(TEXT("Main menu")) && Game->GetPhase() == EScrapPhase::MainMenu, TEXT("clicking Main menu goes back"));
	if (bTour)
	{
		bTourEnd = true;
		return;
	} // one last look at the records
	else if (Phase == EScrapPhase::Victory)
	{
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::MainMenu && PC->GetInterface()->GetPage() == EScrapPage::Characters,
			TEXT("New run after a win goes to choosing a clanker"));
	}
	else
	{
		Tap(EKeys::Enter);
		Check(Game->GetPhase() == EScrapPhase::Combat && Game->GetRound() == 1 && Run->Kills == 0 && Game->CountsForStats(),
			TEXT("a new run starts clean"));
	}
	Finish(Why);
}
