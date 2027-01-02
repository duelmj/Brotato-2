// Checks of how the menus look: whether text fits, and whether anything shakes or flashes. Also screenshots.
#include "ScrapBot.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "SScrapRoot.h"
#include "UnrealClient.h"

void AScrapBot::Shot(const FString& Name)
{
	if ((!bTour && !bPictures) || Shots.Contains(Name)) return;
	LastShot = FPlatformTime::Seconds();
	Shots.Add(Name);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bot") /
				(Game->GetMapIndex() > 0 && Game->GetPhase() != EScrapPhase::MainMenu ? Game->GetMap().Id.ToString() + TEXT("_") : FString()) +
			Name + TEXT(".png"),
		true, false);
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
	PostcardCamera->SetActorLocationAndRotation(
		Player->GetActorLocation() - Forward * 520.f + FRotator(0, PostcardYaw + 90.f, 0).Vector() * 170.f + FVector(0, 0, 40.f),
		FRotator(9.f, PostcardYaw - 7.f, 0));
	if (PC->GetViewTarget() != PostcardCamera) PC->SetViewTarget(PostcardCamera);
	const FString Name = FString::Printf(TEXT("postcard_%s_%02d"), *Game->GetMap().Id.ToString(), FMath::FloorToInt32(PhaseTime / 4.f));
	if (PhaseTime < 6.f || Shots.Contains(Name)) return;
	Shots.Add(Name);
	LastShot = FPlatformTime::Seconds();
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bot") / Name + TEXT(".png"), false, false);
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
			if (FMath::Abs(A.Left - B.Left) + FMath::Abs(A.Top - B.Top) + FMath::Abs(A.Right - B.Right) + FMath::Abs(A.Bottom - B.Bottom) > 4.f)
				Wrong.Add(Spot.Key);
		}
		++FlashLooks;
		if (Wrong.Num() > 0)
			Check(false,
				FString::Printf(TEXT("the first frame of a new screen is right (%d of %d things were elsewhere, such as %s)"), Wrong.Num(), Now.Num(),
					*Wrong[0]));
	}
	bFlashDue = false;
	if (UI->GetBuilds() != FlashBuilds)
	{
		if (!UI->IsDrawn()) return; // the game made it just now
		FlashBuilds = UI->GetBuilds();
		FlashSpots.Reset();
		UI->FindSpots(FlashSpots);
		bFlashDue = true;
		if (!FlashTip.IsEmpty() && FlashTip == UI->GetTip() && !FlashTipAt.Equals(UI->GetTipAt(), 2.0))
			Check(false,
				FString::Printf(
					TEXT("the popup stays in place (%s went from %s to %s)"), *FlashTip, *FlashTipAt.ToString(), *UI->GetTipAt().ToString()));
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
		const float Moved = FMath::Max(FMath::Max(FMath::Abs(A.Left - B.Left), FMath::Abs(A.Top - B.Top)),
			FMath::Max(FMath::Abs(A.Right - B.Right), FMath::Abs(A.Bottom - B.Bottom)));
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
	if (++ScreenWait == 3)
	{
		Spots.Reset();
		Moves.Reset();
	}
	if (ScreenWait >= 3) LookForShaking();
	if (ScreenWait < 7) return; // a new screen has to be drawn first
	ScreenWait = 0;
	const UScrapBalance& B = UScrapBalance::Get();
	const TSharedPtr<SScrapRoot> UI = PC->GetInterface();
	const int32 Clankers = B.Characters.Num();
	TArray<FScrapOffer> All;
	for (int32 Tier = UScrapRun::MaxTier; Tier > 0; --Tier)
		for (const FScrapWeaponDef& W : B.Weapons)
		{
			FScrapOffer O;
			O.Kind = EScrapOfferKind::Weapon;
			O.Id = W.Id;
			O.Tier = Tier;
			O.Price = Tier == UScrapRun::MaxTier ? 1234 : 17 * Tier;
			All.Add(O);
		}
	for (const FScrapItemDef& I : B.Items)
	{
		FScrapOffer O;
		O.Id = I.Id;
		O.Tier = I.Tier;
		O.Price = 1234;
		All.Add(O);
	}
	const int32 Pages = FMath::DivideAndRoundUp(All.Num(), 5), Bosses = B.Maps.Num() * B.DifficultyLevels.Num();
	const int32 AtShop = Clankers + 2, AtLoot = AtShop + Pages, AtBoss = AtLoot + B.Items.Num(), AtEnd = AtBoss + Bosses;
	// Checks the screen that is open. True when it takes a picture of it: that happens at the end of this frame, so the screen has to stay until the next.
	auto Look = [&](const FString& Where, const FString& Picture)
	{
		bool bNew = false;
		for (const FString& M : UI->FindMisfits())
			if (!Misfits.Contains(M))
			{
				Misfits.Add(M);
				bNew = true;
				UE_LOG(LogScrap, Display, TEXT("BOT note: %s: %s"), *Where, *M);
			}
		// Here every stat has to be in sight without scrolling.
		if (Where.StartsWith(TEXT("box_")) || Where.StartsWith(TEXT("levelup_")))
			if (!UI->AreStatsWhole() && !Misfits.Contains(TEXT("stats")))
			{
				Misfits.Add(TEXT("stats"));
				UE_LOG(LogScrap, Display, TEXT("BOT note: %s: not all stats are in sight"), *Where);
			}
		if (!bNew && Picture.IsEmpty()) return false;
		const FString Name = TEXT("fit_") + (Picture.IsEmpty() ? Where : Picture);
		if (Shots.Contains(Name)) return false;
		Shot(Name);
		--ScreenAt;
		ScreenWait = 6;
		return Shots.Contains(Name);
	};
	auto Shelf = [&](int32 Page)
	{
		Run->Offers.Reset();
		for (int32 i = Page * 5; i < FMath::Min(All.Num(), Page * 5 + 5); ++i) Run->Offers.Add(All[i]);
		Run->Bolts = 99999;
		UI->ShowNotice(FString());
	};
	const int32 Now = ScreenAt++;
	if (Now == 0)
		UI->OpenPage(EScrapPage::Characters);
	else if (Now <= Clankers)
	{
		if (Now > 1 && Look(TEXT("clanker_") + UI->GetChosen().ToString(), FString())) return;
		if (UI->GetChosen() == "Cooper" && !Shots.Contains(TEXT("fit_clanker_Cooper")))
		{
			Shot(TEXT("fit_clanker_Cooper"));
			--ScreenAt;
			return;
		}
		Tap(EKeys::D);
	}
	else if (Now == Clankers + 1)
	{
		if (Look(TEXT("clanker_last"), FString())) return;
		Game->StartRunAt(19, "Octave");
		for (const FScrapItemDef& I : B.Items)
			if (I.Perk != EScrapPerk::StartHurt)
			{
				FScrapOffer O;
				O.Id = I.Id;
				O.Tier = I.Tier;
				Run->Grant(O);
			}
		Run->Special = B.Specials[0].Id;
		Run->bHurtNext = true;
		Game->ShowForTest(19, EScrapPhase::Shop);
		Tap(EKeys::Gamepad_DPad_Up);
		Shelf(0);
	}
	else if (Now < AtLoot)
	{
		const int32 Page = Now - AtShop;
		if (Look(FString::Printf(TEXT("shop_%02d"), Page), Page == 0 || Page == Pages - 1 ? FString::Printf(TEXT("shop_%02d"), Page) : FString()))
			return;
		if (Page + 1 < Pages)
			Shelf(Page + 1);
		else
		{
			Run->PendingBoxes = 9;
			Run->LootItem = B.Items[0].Id;
			Game->ShowForTest(19, EScrapPhase::Loot);
		}
	}
	else if (Now < AtBoss)
	{
		const int32 i = Now - AtLoot;
		if (Look(TEXT("box_") + B.Items[i].Id.ToString(), FString())) return;
		if (i + 1 < B.Items.Num())
		{
			Run->LootItem = B.Items[i + 1].Id;
			UI->Rebuild();
		}
	}
	else if (Now <= AtEnd)
	{
		// The button that leads to the boss, with every name it can have.
		const int32 i = Now - AtBoss;
		if (i > 0)
			if (Look(FString::Printf(TEXT("boss_%02d"), i - 1),
					i == Bosses ? FString()
						: i == 1 || Game->GetBoss()->DisplayName.Len() > 18
						? TEXT("boss_") + Game->GetBoss()->DisplayName.Replace(TEXT(" "), TEXT(""))
						: FString()))
				return;
		if (i > 0)
			Check(Game->GetBossesOf(20).Num() ==
					1 + Game->GetLevel().MiniBosses.FilterByPredicate([](const FScrapMiniBoss& M) { return M.Round == 20; }).Num(),
				TEXT("the shop knows who comes in round 20"));
		if (i == Bosses)
		{
			Game->ShowForTest(20, EScrapPhase::Victory);
			return;
		}
		UScrapSave::Get().PickedMap = B.Maps[i / B.DifficultyLevels.Num()].Id;
		UScrapSave::Get().PickedDifficulty = B.DifficultyLevels[i % B.DifficultyLevels.Num()].Id;
		Game->StartRunAt(19, "Octave");
		for (const FScrapItemDef& I : B.Items)
		{
			FScrapOffer O;
			O.Id = I.Id;
			O.Tier = I.Tier;
			Run->Grant(O);
			if (I.MaxOwned != 1) Run->Grant(O);
		}
		Run->Special = B.Specials[0].Id;
		Game->ShowForTest(19, EScrapPhase::Shop);
	}
	else
		switch (Now - AtEnd)
		{
		case 1:
			if (Look(TEXT("victory"), TEXT("victory"))) return;
			break;
		case 2: Tap(EKeys::Down); break; // from the controller to the keyboard, which draws the screen again
		case 3:
		{
			const float Was = UI->GetItemScroll();
			for (int32 i = 0; i < 8; ++i) Tap(EKeys::Down);
			Check(UI->GetItemScroll() > Was + 100.f,
				FString::Printf(TEXT("the arrow keys scroll the table on the last screen (%.0f to %.0f)"), Was, UI->GetItemScroll()));
			break;
		}
		case 4:
			Shot(TEXT("fit_victory_down"));
			Game->ShowForTest(13, EScrapPhase::GameOver);
			break;
		case 5:
			if (Look(TEXT("gameover"), TEXT("gameover"))) return;
			Game->ShowForTest(19, EScrapPhase::Shop);
			break;
		case 6: UI->OpenPage(EScrapPage::Items); break;
		case 7:
			if (Look(TEXT("owned"), TEXT("owned"))) return;
			UI->ClosePage();
			PC->SetPauseMenu(true);
			break;
		case 8:
		{
			// Level ups with every stat there is, three at a time, in every rarity.
			if (LevelUpAt == 0)
			{
				if (Look(TEXT("pause"), TEXT("pause"))) return;
				PC->SetPauseMenu(false);
			}
			else if (LevelUpAt < 50)
				if (Look(FString::Printf(TEXT("levelup_%d"), LevelUpAt), LevelUpAt == 2 ? TEXT("levelup") : FString())) return;
			const int32 Stats = static_cast<int32>(EScrapStat::Count);
			if (LevelUpAt * 3 >= Stats)
			{
				const int32 Kinds = B.Specials.Num();
				if (LevelUpAt == 200)
				{
					if (Look(TEXT("special_b"), TEXT("special"))) return;
					LevelUpAt = 201;
					--ScreenAt;
					break;
				}
				if (LevelUpAt == 201)
				{
					Game->StartRunAt(3, "Pip");
					break;
				}
				Run->SpecialChoices.Reset();
				for (int32 i = 0; i < 3; ++i) Run->SpecialChoices.Add(B.Specials[(i + (LevelUpAt < 50 ? 0 : 2)) % Kinds].Id);
				if (LevelUpAt < 50)
				{
					Game->ShowForTest(10, EScrapPhase::Special);
					LevelUpAt = 50;
				}
				else
				{
					if (Look(TEXT("special_a"), FString())) return;
					UI->Rebuild();
					LevelUpAt = 200;
				}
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
			if (++LevelUpAt == 1)
				Game->ShowForTest(19, EScrapPhase::LevelUp);
			else
				UI->Rebuild();
			--ScreenAt;
			break;
		}
		// The red edges: a hit at full health, a hit when nearly scrapped, and the glow that stays.
		case 9:
			Run->HP = Run->GetMaxHP();
			Player->HurtFlash = 1.f;
			Shot(TEXT("hurt_1_healthy"));
			break;
		case 10:
			Run->HP = Run->GetMaxHP() * 0.15f;
			Player->HurtFlash = 1.f;
			Shot(TEXT("hurt_2_low"));
			break;
		case 11:
			Run->HP = Run->GetMaxHP() * 0.15f;
			Player->HurtFlash = 0.f;
			Shot(TEXT("hurt_3_glow"));
			break;
		case 12:
			Run->HP = Run->GetMaxHP();
			PC->SetPauseMenu(true);
			UI->OpenPage(EScrapPage::Help);
			break;
		default:
		{
			// Every tab of the help, with every page in it.
			static const TCHAR* const Tabs[] = { TEXT("weapons"), TEXT("items"), TEXT("specials"), TEXT("sets"), TEXT("enemies"), TEXT("clankers"),
				TEXT("guide") };
			const int32 Tab = UI->GetHelpTab();
			if (Look(FString::Printf(TEXT("help_%s"), Tabs[Tab]), FString())) return;
			if (Now - AtEnd < 21)
			{
				Tap(EKeys::D);
				break;
			}
			PC->SetPauseMenu(false);
			Check(Shakes.IsEmpty(), FString::Printf(TEXT("nothing in the menus shakes (%d things do, see the notes)"), Shakes.Num()));
			Check(Misfits.IsEmpty(), FString::Printf(TEXT("all text fits (%d problems, see the notes)"), Misfits.Num()));
			Finish(TEXT("SCREENS DONE"));
		}
		}
}
