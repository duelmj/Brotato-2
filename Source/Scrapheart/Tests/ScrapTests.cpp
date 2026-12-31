#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ScrapBalance.h"
#include "ScrapModels.h"
#include "ScrapPad.h"
#include "ScrapRun.h"
#include "ScrapSave.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ScrapFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	UScrapRun* NewRun(int32 Seed = 1)
	{
		UScrapRun* Run = NewObject<UScrapRun>();
		Run->StartRun(Seed);
		return Run;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapBalanceTest, "Scrapheart.Balance.DataIsValid", ScrapFlags)
bool FScrapBalanceTest::RunTest(const FString&)
{
	for (const FString& Problem : UScrapBalance::Get().Validate()) AddError(Problem);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapDamageTest, "Scrapheart.Run.DamageAndDeath", ScrapFlags)
bool FScrapDamageTest::RunTest(const FString&)
{
	UScrapRun* Run = NewRun();
	const float Max = Run->GetMaxHP();
	TestEqual("Starts at full HP", Run->HP, Max);
	TestEqual("First hit hurts", Run->TakeHit(3.f, 0.f), EScrapHitResult::Hurt);
	TestEqual("HP drops by the damage", Run->HP, Max - 3.f);
	TestEqual("Second hit inside the grace window is ignored", Run->TakeHit(3.f, 0.1f), EScrapHitResult::Ignored);
	TestEqual("A huge hit kills", Run->TakeHit(9999.f, 5.f), EScrapHitResult::Killed);
	TestEqual("HP stops at zero", Run->HP, 0.f);
	Run->Heal(10.f);
	TestEqual("The dead cannot heal", Run->HP, 0.f);

	Run->StartRun(1);
	Run->AddStat(EScrapStat::Armor, UScrapBalance::Get().ArmorHalfPoint);
	TestEqual("Armor at the half point halves damage", Run->GetDamageTakenMultiplier(), 0.5f);
	Run->AddStat(EScrapStat::MaxHP, -9999.f);
	TestTrue("Losing max HP never kills", Run->HP >= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapShopTest, "Scrapheart.Run.Shop", ScrapFlags)
bool FScrapShopTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewRun(7);
	Run->Bolts = 0;
	Run->OpenShop(1);
	TestEqual("The shop fills every slot", Run->Offers.Num(), B.ShopSlots);
	TestFalse("Cannot reroll without bolts", Run->TryReroll());
	TestEqual("Cannot buy without bolts", Run->TryBuy(0), EScrapBuyResult::NotEnoughBolts);

	Run->Bolts = 100000;
	const int32 FirstCost = Run->GetRerollCost();
	TestTrue("Reroll works", Run->TryReroll());
	TestEqual("Reroll charges its price", Run->Bolts, 100000 - FirstCost);
	TestTrue("Rerolls get dearer", Run->GetRerollCost() > FirstCost);

	// Buy everything over many shops and check each purchase does what the card says.
	int32 Weapons = 0, Upgrades = 0, Items = 0;
	for (int32 Pass = 0; Pass < 60; ++Pass)
	{
		Run->OpenShop(1 + Pass % 20);
		TestEqual("Every shop is full", Run->Offers.Num(), B.ShopSlots);
		if (1 + Pass % 20 <= B.EarlyShops) TestTrue("Early shops sell weapons", Run->Offers.FilterByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Weapon; }).Num() >= B.EarlyShopWeapons);
		for (int32 i = 0; i < Run->Offers.Num(); ++i)
		{
			const FScrapOffer Offer = Run->Offers[i];
			const int32 Before = Run->Bolts, Guns = Run->Weapons.Num();
			TArray<float> Expected;
			for (int32 S = 0; S < static_cast<int32>(EScrapStat::Count); ++S) Expected.Add(Run->GetOwnStat(static_cast<EScrapStat>(S)));
			if (const FScrapItemDef* Def = B.FindItem(Offer.Id))
				for (const FScrapStatMod& M : Def->Mods) Expected[static_cast<int32>(M.Stat)] += FMath::RoundToFloat(M.Amount * UScrapRun::UpgradeScale(*Def, Offer.Tier));

			const EScrapBuyResult Result = Run->TryBuy(i);
			if (Offer.Kind == EScrapOfferKind::Weapon && Guns >= Run->GetMaxWeapons())
			{
				TestEqual("No weapon is added past the limit", Run->Weapons.Num(), Guns);
				if (Result == EScrapBuyResult::Combined) TestEqual("Combining on purchase charges the price", Run->Bolts, Before - Offer.Price);
				else
				{
					TestEqual("Full weapon slots refuse", Result, EScrapBuyResult::WeaponsFull);
					TestEqual("A refusal is free", Run->Bolts, Before);
				}
				continue;
			}
			TestEqual("Purchase succeeds", Result, EScrapBuyResult::Bought);
			TestEqual("Purchase charges the price", Run->Bolts, Before - Offer.Price);
			TestEqual("Cannot buy the same card twice", Run->TryBuy(i), EScrapBuyResult::Unavailable);
			for (int32 S = 0; S < Expected.Num(); ++S) TestEqual("Stats change as described", Run->GetOwnStat(static_cast<EScrapStat>(S)), Expected[S], 0.01f);
			Weapons += Offer.Kind == EScrapOfferKind::Weapon;
			Upgrades += Offer.Kind == EScrapOfferKind::Upgrade;
			Items += Offer.Kind == EScrapOfferKind::Item;
		}
	}
	for (const FScrapItemDef& I : B.Items) TestTrue("Item limits hold", I.MaxOwned == 0 || Run->Items.FindRef(I.Id) <= I.MaxOwned);
	TestTrue("Shop sells weapons", Weapons > 0);
	TestTrue("Shop sells upgrades", Upgrades > 0);
	TestTrue("Shop sells items", Items > 0);

	while (Run->Weapons.Num() > 1) TestTrue("Extra weapons can be sold", Run->SellWeapon(0));
	TestFalse("The last weapon cannot be sold", Run->SellWeapon(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapCombineTest, "Scrapheart.Run.TiersAndCombining", ScrapFlags)
bool FScrapCombineTest::RunTest(const FString&)
{
	UScrapRun* Run = NewRun(3);
	Run->Weapons = { { "RivetGun", 1 }, { "SawSlinger", 1 }, { "RivetGun", 2 } };
	TestFalse("Different tiers do not combine", Run->TryCombine(0));
	Run->Weapons.Add({ "RivetGun", 1 });
	TestTrue("A matching pair combines", Run->TryCombine(3));
	TestEqual("Combining frees a slot", Run->Weapons.Num(), 3);
	TestEqual("The result is one tier up, making a new pair", Run->Weapons.FilterByPredicate([](const FScrapOwnedWeapon& W) { return W == FScrapOwnedWeapon{ "RivetGun", 2 }; }).Num(), 2);
	Run->Weapons = { { "RivetGun", 4 }, { "RivetGun", 4 } };
	TestFalse("The top tier does not combine", Run->TryCombine(0));

	const FScrapWeaponDef& W = *UScrapBalance::Get().FindWeapon("RivetGun");
	for (int32 T = 2; T <= UScrapRun::MaxTier; ++T) TestTrue("Each tier hits harder", UScrapRun::WeaponDamage(W, T) > UScrapRun::WeaponDamage(W, T - 1));

	Run->OpenShop(1);
	TestEqual("The first shop has no high tiers", Run->GetTierChance(2), 0.f);
	Run->OpenShop(10);
	const float Plain = Run->GetTierChance(3);
	Run->AddStat(EScrapStat::Luck, 50.f);
	TestTrue("Luck improves tiers", Run->GetTierChance(3) > Plain);

	Run->ToggleLock(2);
	const FName Kept = Run->Offers[2].Id;
	Run->OpenShop(11);
	TestEqual("A locked card stays for the next shop", Run->Offers[0].Id, Kept);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapCharacterTest, "Scrapheart.Run.Characters", ScrapFlags)
bool FScrapCharacterTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewObject<UScrapRun>();
	for (const FScrapCharacterDef& C : B.Characters)
	{
		Run->StartRun(1, C.Id);
		TestEqual("Plays the chosen character", Run->CharacterId, C.Id);
		if (C.bNoWeapons) TestEqual("Starts unarmed", Run->Weapons.Num(), 0);
		else TestEqual("Starts with their weapon", Run->Weapons[0].Id, C.StartingWeapon);
		TestEqual("Starts with their bolts", Run->Bolts, C.StartingBolts);
		TestTrue("Starts healthy", Run->HP == Run->GetMaxHP() && Run->HP >= 8.f);
		for (const FScrapStatMod& M : C.Mods) TestEqual("Has their stats", Run->GetOwnStat(M.Stat), M.Amount + (M.Stat == EScrapStat::MaxHP ? B.BaseMaxHP : M.Stat == EScrapStat::Harvest ? B.BaseHarvest : 0.f));
	}
	Run->StartRun(1, "Nobody");
	TestEqual("An unknown character falls back to the first", Run->CharacterId, B.Characters[0].Id);

	Run->AddStat(EScrapStat::ExtraLives, 1.f);
	TestEqual("A backup battery saves you", Run->TakeHit(9999.f, 1.f), EScrapHitResult::Revived);
	TestTrue("You come back with half health", Run->HP >= Run->GetMaxHP() * 0.5f);
	TestEqual("It only works once", Run->TakeHit(9999.f, 10.f), EScrapHitResult::Killed);

	Run->StartRun(1);
	Run->AddStat(EScrapStat::Salvage, 7.f);
	const int32 Before = Run->Bolts;
	TestEqual("Salvage pays each round", Run->EndRound(), 7);
	TestEqual("Salvage reaches your bolts", Run->Bolts, Before + 7);

	Run->StartRun(1);
	TestEqual("Everyone harvests a share of what is left", Run->GetHarvestPart(), B.BaseHarvest / 100.f, 0.001f);
	Run->AddStat(EScrapStat::Harvest, 500.f);
	TestEqual("But never more than all of it", Run->GetHarvestPart(), 1.f);
	TestTrue("Which counts as its max", Run->IsCapped(EScrapStat::Harvest));
	TestTrue("And more of it is a waste", Run->CapWarning({ { EScrapStat::Harvest, 5.f } }).Contains(TEXT("is at its max")));
	TestTrue("But not less of it", Run->CapWarning({ { EScrapStat::Harvest, -5.f } }).IsEmpty());
	Run->AddStat(EScrapStat::Dodge, B.MaxDodge - 5.f - Run->GetStat(EScrapStat::Dodge));
	TestTrue("Below the max nothing is wasted", Run->CapWarning({ { EScrapStat::Dodge, 5.f } }).IsEmpty() && !Run->IsCapped(EScrapStat::Dodge));
	TestTrue("Going over it wastes a part", Run->CapWarning({ { EScrapStat::Dodge, 9.f } }).Contains(TEXT("Only +5%")));
	Run->AddStat(EScrapStat::EnemyDamage, -200.f);
	TestTrue("Enemy damage is capped from below", Run->IsCapped(EScrapStat::EnemyDamage) && !Run->CapWarning({ { EScrapStat::EnemyDamage, -5.f } }).IsEmpty());
	TestTrue("Damage has no max", !UScrapRun::GetStatCap(EScrapStat::Damage).IsSet());
	Run->AddStat(EScrapStat::Harvest, -900.f);
	TestEqual("Or less than nothing", Run->GetHarvestPart(), 0.f);

	// Each weapon keeps its own score for the round.
	Run->StartRun(1);
	Run->Weapons = { { "RivetGun", 1 }, { "RivetGun", 1 }, { "SawSlinger", 1 } };
	Run->BeginRound(2);
	Run->NoteDamage(0, 30.f, false);
	Run->NoteDamage(0, 10.f, true);
	Run->NoteDamage(1, 5.f, true);
	Run->NoteDamage(INDEX_NONE, 7.f, true);
	TestTrue("Damage and kills go to the weapon that did it", Run->Weapons[0].RoundDamage == 40.f && Run->Weapons[0].RoundKills == 1 && Run->Weapons[2].RoundDamage == 0.f && Run->OtherDamage == 7.f);
	TestTrue("Combining adds them up", Run->TryCombine(0) && Run->Weapons[0].RoundDamage == 45.f && Run->Weapons[0].RoundKills == 2 && Run->Weapons[0].bFought);
	TestTrue("Nothing gets lost", Run->GetRoundDamage() == 52.f && Run->GetRoundKills() == 3);
	Run->BeginRound(3);
	TestTrue("And the next round starts from zero", Run->GetRoundDamage() == 0.f && Run->GetRoundKills() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapSpecialTest, "Scrapheart.Run.Specials", ScrapFlags)
bool FScrapSpecialTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewRun(11);
	TestFalse("A run starts without a special", Run->IsSpecialReady() || Run->UseSpecial() || Run->ChargeSpecial(1e9f));

	TSet<FName> Seen;
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % 19);
		TestFalse("The shop never sells specials", Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; }));
		Run->RollSpecials();
		TestTrue("Three different ones to choose from", Run->SpecialChoices.Num() == 3 && TSet<FName>(Run->SpecialChoices).Num() == 3);
		Seen.Append(Run->SpecialChoices);
	}
	TestEqual("Every special turns up", Seen.Num(), B.Specials.Num());
	const FName Second = Run->SpecialChoices[1];
	TestFalse("There is no fourth", Run->PickSpecial(3));
	TestTrue("The one you choose is yours", Run->PickSpecial(1) && Run->Special == Second);
	TestFalse("And only one", Run->PickSpecial(0));

	for (const FScrapSpecialDef& S : B.Specials)
	{
		Run->StartRun(1);
		Run->Special = S.Id;
		Run->BeginRound(5);
		const float Speed = Run->GetMoveSpeed(), Wait = Run->GetCooldownMultiplier();
		TestFalse("Not ready too early", Run->ChargeSpecial(Run->GetChargeNeeded() * 0.5f) || Run->UseSpecial());
		TestTrue("Damage charges it", Run->ChargeSpecial(Run->GetChargeNeeded() * 0.6f));
		TestTrue("It can be used", Run->UseSpecial());
		TestEqual("Using it restarts the charge", Run->GetChargePart(), 0.f);
		TestEqual("Speed special", Run->GetMoveSpeed() > Speed, S.Kind == EScrapSpecial::Speed);
		TestEqual("Overclock special", Run->GetCooldownMultiplier() < Wait, S.Kind == EScrapSpecial::Overclock);
		TestEqual("Shield special", Run->TakeHit(1.f, 50.f) == EScrapHitResult::Ignored, S.Kind == EScrapSpecial::Shield);
		Run->TickSpecial(S.Duration + 1.f);
		TestTrue("It wears off", Run->GetMoveSpeed() == Speed && Run->GetCooldownMultiplier() == Wait && Run->TakeHit(1.f, 60.f) != EScrapHitResult::Ignored);
		Run->ChargeSpecial(1e9f);
		Run->BeginRound(6);
		TestEqual("Each round starts empty", Run->GetChargePart(), 0.f);
	}
	Run->StartRun(1);
	TestTrue("A new run starts without one", Run->Special.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapLuckyTest, "Scrapheart.Run.LuckyItems", ScrapFlags)
bool FScrapLuckyTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Raises = [&B](FName Id, EScrapStat Stat)
	{
		const FScrapItemDef* I = B.FindItem(Id);
		return I && I->Mods.ContainsByPredicate([Stat](const FScrapStatMod& M) { return M.Stat == Stat && UScrapRun::IsGood(Stat, M.Amount); });
	};
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i)
	{
		const EScrapStat Stat = static_cast<EScrapStat>(i);
		const FString Name = UScrapRun::StatName(Stat);
		const TArray<FScrapItemDef> Lucky = B.Items.FilterByPredicate([Stat](const FScrapItemDef& I) { return I.IsLucky() && I.LuckStat == Stat; });
		if (!TestEqual(TEXT("One lucky item for ") + Name, Lucky.Num(), 1)) continue;

		// Compare many shops with and without it.
		int32 Found[2] = {};
		for (int32 With = 0; With < 2; ++With)
		{
			UScrapRun* Run = NewRun(100 + i);
			if (With) for (int32 n = 0; n < 3; ++n) { FScrapOffer O; O.Kind = EScrapOfferKind::Item; O.Id = Lucky[0].Id; Run->Grant(O); }
			for (int32 Shop = 0; Shop < 3000; ++Shop)
			{
				Run->OpenShop(12);
				for (const FScrapOffer& O : Run->Offers) Found[With] += Raises(O.Id, Stat);
			}
		}
		TestTrue(FString::Printf(TEXT("%s turns up more often (%d, then %d)"), *Name, Found[0], Found[1]), Found[0] > 0 && Found[1] > Found[0] * 1.15f);
		AddInfo(FString::Printf(TEXT("%s: %d, then %d with three %s"), *Name, Found[0], Found[1], *Lucky[0].DisplayName));
	}

	// The cheat that gives things never runs out of room.
	UScrapRun* Run = NewRun(5);
	const int32 Bolts = Run->Bolts;
	FScrapOffer Gun;
	Gun.Kind = EScrapOfferKind::Weapon; Gun.Id = "RailSpike"; Gun.Tier = 4;
	for (int32 i = 0; i < 12; ++i) TestEqual("A weapon is always given", Run->Grant(Gun, true), EScrapBuyResult::Bought);
	TestEqual("Slots stay within the limit", Run->Weapons.Num(), Run->GetMaxWeapons());
	TestEqual("Without the cheat a full rack refuses", Run->Grant(Gun), EScrapBuyResult::WeaponsFull);
	for (const FScrapSpecialDef& S : B.Specials)
	{
		FScrapOffer O; O.Kind = EScrapOfferKind::Special; O.Id = S.Id;
		TestTrue("Any special can be given", Run->Grant(O, true) == EScrapBuyResult::Bought && Run->Special == S.Id);
	}
	TestEqual("Gifts are free", Run->Bolts, Bolts);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapLevelTest, "Scrapheart.Run.Levels", ScrapFlags)
bool FScrapLevelTest::RunTest(const FString&)
{
	UScrapRun* Run = NewObject<UScrapRun>();
	Run->StartRun(5, UScrapBalance::Get().Characters[0].Id);
	const int32 First = FMath::CeilToInt(Run->GetXPNeeded());
	for (int32 i = 1; i < First; ++i) TestFalse("Not yet", Run->AddKill(false));
	TestTrue("The last kill levels up", Run->AddKill(false));
	TestTrue("One level waits", Run->Level == 1 && Run->PendingLevels == 1 && Run->GetXPNeeded() > First);
	for (int32 i = 0; i < 60; ++i)
	{
		Run->RollLevelChoices(i % 2 == 1);
		TestEqual("Three choices", Run->LevelChoices.Num(), 3);
		TSet<EScrapStat> Seen;
		for (const FScrapLevelChoice& C : Run->LevelChoices)
		{
			Seen.Add(C.Mod.Stat);
			TestTrue("Always a gain", C.Mod.Amount >= 1.f);
			TestFalse("No bolts on offer in endless", i % 2 == 1 && C.Mod.Stat == EScrapStat::Salvage);
		}
		TestEqual("All different", Seen.Num(), 3);
	}
	// Rerolls are priced like the shop's, and free ones do not work here.
	FScrapOffer Card;
	Card.Id = "LoyaltyCard";
	Run->Grant(Card);
	Run->OpenLevelUps(false);
	Run->OpenShop(1);
	TestEqual("The shop has a free reroll", Run->GetRerollCost(), 0);
	const int32 Cost = Run->GetLevelRerollCost();
	TestTrue("A level up reroll costs bolts", Cost > 0);
	Run->Bolts = Cost - 1;
	TestFalse("Not without enough bolts", Run->TryLevelReroll(false));
	Run->Bolts = 100;
	TestTrue("It can be paid for", Run->TryLevelReroll(false) && Run->Bolts == 100 - Cost && Run->LevelChoices.Num() == 3 && Run->PendingLevels == 1);
	TestEqual("The next one costs more", Run->GetLevelRerollCost(), Cost + UScrapBalance::Get().RerollCostStep);
	TestEqual("The shop's free one is still there", Run->GetRerollCost(), 0);
	TestEqual("It counts as a paid reroll", Run->RunRerolls, 1);
	Run->TryReroll();
	TestEqual("Without it, the shop asks the same first price", Run->GetRerollCost(), Cost);
	Run->OpenLevelUps(false);
	TestEqual("The next visit starts at the first price", Run->GetLevelRerollCost(), Cost);

	const FScrapStatMod Mod = Run->LevelChoices[1].Mod;
	const float Before = Run->GetStat(Mod.Stat);
	TestTrue("It can be picked", Run->PickLevelChoice(1));
	TestEqual("The stat goes up", Run->GetStat(Mod.Stat), Before + Mod.Amount);
	TestFalse("Only once", Run->PickLevelChoice(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapRecordTest, "Scrapheart.Save.Records", ScrapFlags)
bool FScrapRecordTest::RunTest(const FString&)
{
	UScrapSave* Save = NewObject<UScrapSave>(); // never written to disk
	Save->BestRound.Add("Pip", 20);
	Save->Wins.Add("Pip", 2);
	TestTrue("Old records still show", Save->GetRecord(EScrapMode::Rounds, "Normal").Wins == 2 && Save->GetRecord(EScrapMode::Rounds, "Normal").BestRound == 20);
	FScrapBestRun Run;
	Run.RunId = 1; Run.Character = "Pip"; Run.bWon = true; Run.Round = 20; Run.Score = 100;
	Save->RecordRun(EScrapMode::Rounds, true, Run);
	Run.Time = 75.f; Run.Score = 300;
	TestTrue("A first endless time is a best", Save->RecordRun(EScrapMode::Rounds, true, Run));
	const FScrapRecord R = Save->GetRecord(EScrapMode::Rounds, "Normal", true);
	TestTrue("One run that went on is one win", R.Runs == 1 && R.Wins == 1 && R.Top.Num() == 1 && R.Top[0].Score == 300 && R.Longest == 75.f);
	TestEqual("Wins add up", Save->GetRecord(EScrapMode::Rounds, "Normal").Wins, 3);
	for (int32 i = 2; i < 10; ++i) { Run.RunId = i; Run.Score = i; Run.bWon = false; Run.Time = 10.f * i; Save->RecordRun(EScrapMode::NeverEnding, false, Run); }
	const FScrapRecord N = Save->GetRecord(EScrapMode::NeverEnding, "Normal");
	TestTrue("The best five are kept in order", N.Top.Num() == 5 && N.Top[0].Score == 9 && N.Top[4].Score == 5 && N.Runs == 8 && N.Longest == 90.f && N.Wins == 0);
	TestEqual("Views are kept apart", Save->GetRecord(EScrapMode::NeverEnding, "Normal", true).Runs, 0);
	TestEqual("Difficulties are kept apart", Save->GetRecord(EScrapMode::NeverEnding, "Hard").Runs, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapDifficultyTest, "Scrapheart.Difficulty.Levels", ScrapFlags)
bool FScrapDifficultyTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const TArray<FScrapLevelDef>& All = B.DifficultyLevels;
	if (!TestEqual("Five levels", All.Num(), 5)) return false;
	TestTrue("The first is the easiest", All[0].Id == "Normal" && All[0].MiniBosses.IsEmpty() && All[0].Enemies.EnemyHP <= 1.f && All[0].Enemies.EnemyDamage <= 1.f && All[0].Score == 1.f);
	for (int32 i = 1; i < All.Num(); ++i)
	{
		const FScrapLevelDef& L = All[i];
		TestTrue(L.DisplayName + TEXT(" is harder than the one before"), L.Enemies.EnemyHP > All[i - 1].Enemies.EnemyHP && L.Enemies.EnemyDamage > All[i - 1].Enemies.EnemyDamage && L.Score > All[i - 1].Score && L.MiniBosses.Num() > All[i - 1].MiniBosses.Num());
		for (const FScrapMiniBoss& M : L.MiniBosses)
		{
			const int32 Type = B.FindEnemyIndex(M.Enemy);
			TestTrue(M.Enemy.ToString() + TEXT(" is a mini boss in a real round"), Type != INDEX_NONE && B.Enemies[Type].bMiniBoss && B.Rounds.IsValidIndex(M.Round - 1));
		}
	}
	for (const FScrapEnemyDef& E : B.Enemies) if (E.bMiniBoss && E.Map.IsNone()) TestTrue(E.DisplayName + TEXT(" is met by the hardest level"), All.Last().MiniBosses.ContainsByPredicate([&E](const FScrapMiniBoss& M) { return M.Enemy == E.Id; }));
	for (const FScrapRoundDef& R : B.Rounds) for (const FName& Id : R.Enemies) TestFalse("Mini bosses never come as normal enemies", B.Enemies[B.FindEnemyIndex(Id)].bMiniBoss);

	UScrapSave* Save = NewObject<UScrapSave>(); // never written to disk
	FScrapBestRun Run;
	Run.RunId = 1; Run.Character = "Pip"; Run.bWon = true; Run.Round = 20; Run.Score = 100;
	TestTrue("A first run on a level is a best", Save->RecordRun(EScrapMode::Rounds, true, Run, All[2].Id));
	TestTrue("It is saved under its own level", Save->GetRecord(EScrapMode::Rounds, All[2].Id).WinsBy.FindRef("Pip") == 1);
	TestTrue("Other levels are untouched", Save->GetRecord(EScrapMode::Rounds, All[0].Id).Wins == 0 && Save->GetRecord(EScrapMode::Rounds, All[0].Id).BestRound == 0 && Save->GetRecord(EScrapMode::Rounds, All[3].Id).Runs == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapSetTest, "Scrapheart.Run.WeaponSets", ScrapFlags)
bool FScrapSetTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewRun();
	int32 Hands = 0;
	for (const FScrapWeaponDef& W : B.Weapons)
	{
		Hands += W.IsMelee();
		Run->Weapons = { { W.Id, 1 } };
		for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i) TestEqual("One weapon gives no bonus", Run->GetStat(static_cast<EScrapStat>(i)), Run->GetOwnStat(static_cast<EScrapStat>(i)));
	}
	TestTrue("Several hand weapons", Hands >= 8);
	for (const FScrapSetDef& Set : B.Sets)
	{
		const FScrapWeaponDef* W = B.Weapons.FindByPredicate([&](const FScrapWeaponDef& D) { return D.Sets.Contains(Set.Id); });
		const FScrapStatMod Mod = Set.Mods[0];
		Run->Weapons.Reset();
		for (int32 Count = 1; Count <= 6; ++Count)
		{
			Run->Weapons.Add({ W->Id, 1 });
			TestEqual(Set.DisplayName + TEXT(" grows with each weapon"), Run->GetStat(Mod.Stat) - Run->GetOwnStat(Mod.Stat), Mod.Amount * (Count - 1));
		}
		Run->Weapons.SetNum(1);
		TestEqual("The bonus goes away again", Run->GetStat(Mod.Stat), Run->GetOwnStat(Mod.Stat));
	}

	// Twelve weapons, each at a price.
	Run->StartRun(1, "Octave");
	TestEqual("Twelve slots", Run->GetMaxWeapons(), 12);
	const FScrapStatMod Cost = Run->GetCharacter().WeaponMods[0];
	FScrapOffer Gun;
	Gun.Kind = EScrapOfferKind::Weapon;
	for (int32 i = 1; i < 12; ++i) { Gun.Id = B.Weapons[i].Id; TestEqual("There is room", Run->Grant(Gun), EScrapBuyResult::Bought); }
	Gun.Id = "RailSpike"; Gun.Tier = 3;
	TestEqual("Thirteen is too many", Run->Grant(Gun), EScrapBuyResult::WeaponsFull);
	float Sets = 0.f;
	for (const FScrapSetDef& S : B.Sets) for (const FScrapStatMod& M : S.Mods) if (M.Stat == Cost.Stat) Sets += M.Amount * FMath::Clamp(Run->GetSetCount(S.Id) - 1, 0, 5);
	TestEqual("Every weapon costs a little", Run->GetStat(Cost.Stat), Run->GetOwnStat(Cost.Stat) + Cost.Amount * 12 + Sets);

	Run->StartRun(1, "Knuckles");
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % 19);
		for (const FScrapOffer& O : Run->Offers) if (O.Kind == EScrapOfferKind::Weapon) TestTrue("Only hand weapons for a brawler", B.FindWeapon(O.Id)->IsMelee());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapSoldierTest, "Scrapheart.Run.Soldier", ScrapFlags)
bool FScrapSoldierTest::RunTest(const FString&)
{
	UScrapRun* Run = NewObject<UScrapRun>();
	Run->StartRun(1, "Soldier");
	TestEqual("80% more damage", Run->GetStat(EScrapStat::Damage), 80.f);
	TestEqual("60% more attack speed", Run->GetStat(EScrapStat::AttackSpeed), 60.f);
	TestEqual("10% more speed", Run->GetStat(EScrapStat::Speed), 10.f);
	TestEqual("Three times the pickup range", Run->GetPickupRadius(), UScrapBalance::Get().PickupRadius * 3.f, 0.1f);
	TestFalse("Cannot attack on the move", Run->CanAttack());
	Run->bStandingStill = true;
	TestTrue("Attacks when standing still", Run->CanAttack());
	Run->bWalking = true;
	TestFalse("Pushing against a wall does not count", Run->CanAttack());
	Run->StartRun(1, "Pip");
	TestTrue("Everyone else attacks on the move", Run->CanAttack());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapChungusTest, "Scrapheart.Run.BigChungus", ScrapFlags)
bool FScrapChungusTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewObject<UScrapRun>();
	Run->StartRun(1, "Chungus");
	TestEqual("20 more HP", Run->GetMaxHP(), B.BaseMaxHP + 20.f);
	TestEqual("15 regen, not scaled", Run->GetStat(EScrapStat::Regen), 15.f);
	TestEqual("10 armor", Run->GetStat(EScrapStat::Armor), 10.f);
	TestEqual("Explodes for 50", Run->GetHurtBlast(), 50.f, 0.01f);
	Run->AddStat(EScrapStat::Damage, 20.f);
	TestEqual("And 5 more for each 1% Damage", Run->GetHurtBlast(), 150.f, 0.01f);
	Run->AddStat(EScrapStat::Damage, -80.f);
	TestEqual("But never fizzles out", Run->GetHurtBlast(), 50.f / 3.f, 0.01f);
	Run->AddStat(EScrapStat::Damage, 60.f);
	Run->AddStat(EScrapStat::Explosive, 50.f);
	TestEqual("Explosive Damage multiplies", Run->GetExplosiveMultiplier(), 1.5f, 0.01f);
	{
		// He can be hurt without exploding, but never waits long.
		UScrapRun* Hurt = NewObject<UScrapRun>();
		Hurt->StartRun(3, "Chungus");
		const float Wait = Hurt->GetCharacter().HurtBlastSeconds, Safe = B.InvulnerableSeconds + 0.01f;
		TestTrue("The wait is longer than the time he cannot be hurt", Wait > Safe);
		TestTrue("The first hit sets him off", Hurt->TakeHit(5.f, 10.f) == EScrapHitResult::Hurt && Hurt->TakeHurtBlast(10.f));
		const float Before = Hurt->HP;
		TestTrue("The next one only hurts", Hurt->TakeHit(5.f, 10.f + Safe) == EScrapHitResult::Hurt && Hurt->HP < Before && !Hurt->TakeHurtBlast(10.f + Safe));
		TestTrue("Then he is ready again", Hurt->TakeHurtBlast(10.f + Wait + 0.01f));
	}
	Run->AddStat(EScrapStat::Explosive, -50.f);
	TestEqual("And does nothing at 0", Run->GetExplosiveMultiplier(), 1.f, 0.01f);
	FScrapOffer Gun;
	Gun.Kind = EScrapOfferKind::Weapon; Gun.Id = "RivetGun";
	TestTrue("Refuses weapons, even from the cheats", Run->Grant(Gun) != EScrapBuyResult::Bought && Run->Grant(Gun, true) != EScrapBuyResult::Bought && Run->Weapons.IsEmpty());

	{
		// Nothing that only helps weapons is offered to him, but others still see it.
		UScrapRun* Shopper = NewObject<UScrapRun>();
		Shopper->StartRun(5, "Chungus");
		TestTrue("Range, pierce and attack speed do nothing for him", Shopper->IsWasted(EScrapStat::AttackSpeed) && Shopper->IsWasted(EScrapStat::Range) && Shopper->IsWasted(EScrapStat::Pierce) && !Shopper->IsWasted(EScrapStat::Damage));
		TestTrue("So an item with only range is wasted", Shopper->IsWasted(*B.FindItem("UpRange")) && !Shopper->IsWasted(*B.FindItem("UpDamage")) && !Shopper->IsWasted(*B.FindItem("PocketTurret")));
		bool bWaste = false;
		for (int32 i = 0; i < 200; ++i)
		{
			Shopper->Bolts = 9999;
			Shopper->TryReroll();
			for (const FScrapOffer& O : Shopper->Offers) if (const FScrapItemDef* I = B.FindItem(O.Id)) bWaste |= Shopper->IsWasted(*I);
		}
		TestFalse("The shop never shows him any", bWaste);
		UScrapRun* Pip = NewObject<UScrapRun>();
		Pip->StartRun(5, "Pip");
		TestTrue("Pip can use all of it", !Pip->IsWasted(*B.FindItem("UpRange")) && !Pip->IsWasted(*B.FindItem("Whetstone")));
	}

	FScrapOffer Boots;
	Boots.Id = "MarchingBoots"; // +2 regen
	Run->Grant(Boots);
	TestEqual("+2 regen from an item becomes +3", Run->GetStat(EScrapStat::Regen), 18.f);
	TestTrue("And the card says so", UScrapRun::DescribeItem(*B.FindItem("MarchingBoots"), 1, Run->GetCharacter().RegenScale).Contains(TEXT("+3 HP per 10 sec")));
	Run->PendingLevels = 1;
	Run->LevelChoices.Reset();
	FScrapLevelChoice Choice;
	Choice.Mod.Stat = EScrapStat::Regen; Choice.Mod.Amount = 2.f;
	Run->LevelChoices.Add(Choice);
	Run->PickLevelChoice(0);
	TestEqual("So does +2 from a level up", Run->GetStat(EScrapStat::Regen), 21.f);
	Run->AddStat(EScrapStat::Regen, -2.f);
	TestEqual("Losses are not made worse", Run->GetStat(EScrapStat::Regen), 19.f);
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % 19);
		TestEqual("His shop is full", Run->Offers.Num(), B.ShopSlots);
		TestFalse("And sells no weapons", Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Weapon; }));
	}

	// The golden chicken: only in the shop, and only for those who own a chicken.
	auto Offered = [&]() { int32 N = 0; for (int32 i = 0; i < 3000; ++i) { Run->OpenShop(19); N += Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Id == "GoldenCock"; }); } return N; };
	Run->StartRun(2, "Pip");
	TestEqual("Nobody else explodes", Run->GetHurtBlast(), 0.f);
	TestEqual("No chicken, no golden chicken", Offered(), 0);
	FScrapOffer Hen;
	Hen.Id = "RoboChicken";
	Run->Grant(Hen);
	TestTrue("With a chicken it is sold", Offered() > 0);
	for (int32 i = 0; i < 3000; ++i) { Run->PendingBoxes = 1; Run->RollLoot(19); TestTrue("Never in a mystery box", Run->LootItem != "GoldenCock"); }
	FScrapOffer Gold;
	Gold.Id = "GoldenCock";
	Run->OpenShop(19);
	Gold.Price = 0;
	Run->Offers[0] = Gold;
	Run->Tally.Reset();
	TestEqual("It can be bought", Run->TryBuy(0), EScrapBuyResult::Bought);
	UScrapSave* Proud = NewObject<UScrapSave>();
	TestFalse("No achievement before that", Proud->CheckAchievements().Contains("GoldenCock"));
	Proud->AddTally(Run->Tally);
	TestTrue("Buying it is an achievement", Proud->CheckAchievements().Contains("GoldenCock"));
	TestEqual("It drops one bolt a second", Run->GetPerk(EScrapPerk::ChickenGold), 1.f);
	TestEqual("One is the limit", Offered(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapPerkTest, "Scrapheart.Run.Perks", ScrapFlags)
bool FScrapPerkTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Get = [&B](UScrapRun* Run, EScrapPerk Perk)
	{
		FScrapOffer O;
		const FScrapItemDef* I = B.Items.FindByPredicate([Perk](const FScrapItemDef& D) { return D.Perk == Perk; });
		if (!I) return 0.f;
		O.Id = I->Id;
		Run->Grant(O);
		return I->PerkAmount;
	};
	for (int32 i = 1; i < static_cast<int32>(EScrapPerk::Count); ++i)
	{
		const FScrapItemDef* I = B.Items.FindByPredicate([i](const FScrapItemDef& D) { return static_cast<int32>(D.Perk) == i; });
		if (TestNotNull("Every effect has an item", I)) TestFalse(I->DisplayName + TEXT(" explains itself"), UScrapRun::DescribeItem(*I).IsEmpty());
	}

	UScrapRun* Run = NewRun();
	Get(Run, EScrapPerk::StartHurt);
	TestTrue("The sign pays at once", Run->GetOwnStat(EScrapStat::Damage) >= 10.f && Run->HP == Run->GetMaxHP());
	Run->BeginRound(2);
	TestEqual("The next round starts at 1 HP", Run->HP, 1.f);
	Run->HP = Run->GetMaxHP();
	Run->BeginRound(3);
	TestEqual("Only the next one", Run->HP, Run->GetMaxHP());

	const int32 Blocks = FMath::RoundToInt(Get(Run, EScrapPerk::Bubble));
	TestTrue("It blocks something", Blocks > 0);
	Run->BeginRound(4);
	for (int32 i = 0; i < Blocks; ++i) TestEqual("The first hits are blocked", Run->TakeHit(5.f, 10.f * (i + 1)), EScrapHitResult::Blocked);
	TestTrue("The next is not", Run->TakeHit(5.f, 10.f * (Blocks + 1)) != EScrapHitResult::Blocked);

	Run->StartRun(1);
	Run->Bolts = 100;
	const float Rate = Get(Run, EScrapPerk::Interest);
	TestEqual("Savings pay interest", Run->EndRound(), FMath::FloorToInt(Rate));
	Run->Bolts = 1000000;
	TestEqual("But not without limit", Run->EndRound(), B.InterestMax);

	Run->StartRun(1);
	Run->Bolts = 100000;
	Run->OpenShop(3);
	TestTrue("A reroll costs something", Run->GetRerollCost() > 0);
	for (FScrapOffer& O : Run->Offers) O.bSold = true;
	Run->Bolts = 0;
	TestTrue("An empty shelf rerolls for free", Run->GetRerollCost() == 0 && Run->TryReroll() && Run->Bolts == 0);
	TestTrue("And only then", !Run->IsShelfEmpty() && Run->GetRerollCost() > 0);
	Get(Run, EScrapPerk::FreeReroll);
	TestTrue("A free reroll works once", Run->TryReroll() && !Run->TryReroll());
	{
		UScrapRun* Free = NewRun(9);
		FScrapOffer Card; Card.Id = "LoyaltyCard";
		TestTrue("Takes the Loyalty Card", Free->Grant(Card) == EScrapBuyResult::Bought);
		for (int32 Round = 1; Round <= 3; ++Round)
		{
			Free->OpenShop(Round);
			Free->Bolts = 0;
			TestTrue("Loyalty Card: one free reroll every round, then they cost again", Free->GetRerollCost() == 0 && Free->TryReroll() && Free->GetRerollCost() > 0 && !Free->TryReroll());
		}
	}

	Run->StartRun(1);
	const float Plain = Run->GetDamageMultiplier();
	const float Rage = Get(Run, EScrapPerk::Rage), Steady = Get(Run, EScrapPerk::Steady);
	TestEqual("Healthy and moving: nothing extra", Run->GetDamageMultiplier(), Plain, 0.001f);
	Run->bStandingStill = true;
	TestEqual("Standing still hits harder", Run->GetDamageMultiplier(), Plain + Steady / 100.f, 0.001f);
	Run->HP = 1.f;
	TestEqual("Hurt hits harder still", Run->GetDamageMultiplier(), Plain + (Steady + Rage) / 100.f, 0.001f);

	Run->Level = 7; Run->PendingLevels = 2;
	const float Damage = Run->GetStat(EScrapStat::Damage);
	Run->SetLevel(30);
	TestTrue("The level cheat gives no upgrades", Run->Level == 30 && Run->PendingLevels == 2 && Run->GetStat(EScrapStat::Damage) == Damage);

	for (const FScrapItemDef& I : B.Items)
	{
		if (I.RoundMods.IsEmpty()) continue;
		Run->StartRun(1);
		FScrapOffer O; O.Id = I.Id;
		Run->Grant(O);
		const float Before = Run->GetOwnStat(I.RoundMods[0].Stat);
		Run->EndRound();
		TestEqual(I.DisplayName + TEXT(" grows every round"), Run->GetOwnStat(I.RoundMods[0].Stat), Before + I.RoundMods[0].Amount);
	}

	for (const FScrapEnemyDef& E : B.Enemies)
	{
		if (!E.Map.IsNone()) continue; // those stand in for these, see the map tests
		if (E.IsProp()) { TestTrue("The data center is the one that is used", E.Id == B.DataCenterEnemy && E.Damage == 0.f); continue; }
		const bool bInRounds = B.Rounds.ContainsByPredicate([&E](const FScrapRoundDef& R) { return R.Boss == E.Id || R.Enemies.Contains(E.Id); });
		TestTrue(E.DisplayName + TEXT(" can be met"), bInRounds || E.bMiniBoss || B.DifficultyLevels.ContainsByPredicate([&E](const FScrapLevelDef& L) { return L.Boss == E.Id; }) || E.Id == B.BanditEnemy || B.DifficultyLevels.Last().Newcomers.ContainsByPredicate([&E](const FScrapNewcomer& N) { return N.Enemy == E.Id; }));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapMapTest, "Scrapheart.Maps.Rules", ScrapFlags)
bool FScrapMapTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (!TestEqual("Three maps", B.Maps.Num(), 3)) return false;
	TestTrue("The first map is the game as it was", B.Maps[0].Id == "Yard" && B.Maps[0].Swaps.IsEmpty() && B.Maps[0].Trap == EScrapTrap::None && B.Maps[0].Enemies.EnemyHP == 1.f && B.Maps[0].EventFromRound == 0);
	TestEqual("It keeps the old records", UScrapSave::LevelKey("Rust", "Yard"), FName("Rust"));
	TSet<FString> Names;
	for (const FScrapEnemyDef& E : B.Enemies) TestTrue(E.DisplayName + TEXT(" has a name of its own"), !Names.Contains(E.DisplayName) && (Names.Add(E.DisplayName), true));
	for (int32 i = 1; i < B.Maps.Num(); ++i)
	{
		const FScrapMapDef& M = B.Maps[i];
		TSet<EScrapTrick> Tricks;
		TSet<EScrapLook> Looks;
		int32 Guns = 0, Things = 0;
		for (const FScrapEnemyDef& E : B.Enemies)
		{
			if (E.Map != M.Id) continue;
			Tricks.Add(E.Trick);
			Looks.Add(E.Look);
			TestTrue(E.DisplayName + TEXT(" stands in for exactly one"), M.Swaps.FilterByPredicate([&E](const FScrapSwap& S) { return S.To == E.Id; }).Num() == 1);
			TestTrue(E.DisplayName + TEXT(" is described"), !E.Description.IsEmpty() && (E.Brain != EScrapBrain::Boss || !E.Outro.IsEmpty()));
			TestNotNull(E.DisplayName + TEXT(" has a picture"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Enemy_%s.T_Enemy_%s"), *E.Id.ToString(), *E.Id.ToString())));
		}
		TestTrue(M.DisplayName + TEXT(" has many different tricks"), Tricks.Num() >= 9 && Looks.Num() == 27);
		// Every part of every machine was made again.
		for (const TCHAR* Part : { TEXT("CrabBody"), TEXT("CrabLeg"), TEXT("Claw"), TEXT("MiteBody"), TEXT("MiteLeg"), TEXT("BruteBody"), TEXT("BruteArm"), TEXT("BruteLeg"), TEXT("TurretBody"), TEXT("RamBody"), TEXT("Wheel"), TEXT("BombBody"), TEXT("DroneBody"),
			TEXT("Rotor"), TEXT("MedicBody"), TEXT("MortarBody"), TEXT("MortarBarrel"), TEXT("NestBody"), TEXT("BossBody"), TEXT("BossJaw"), TEXT("BossArm"), TEXT("BossTread"), TEXT("CaroBase"), TEXT("CaroTop"), TEXT("CaroHorse"), TEXT("DredgeBody"), TEXT("DredgeArm"),
			TEXT("DredgeBucket"), TEXT("RexBody"), TEXT("RexHead"), TEXT("RexJaw"), TEXT("RexLeg"), TEXT("RexTail"), TEXT("LordBody"), TEXT("LordHead"), TEXT("LordArm"), TEXT("LordLeg"), TEXT("LordCane"), TEXT("LordCase"), TEXT("MagnetBody"), TEXT("MagnetHead"),
			TEXT("SawWheel"), TEXT("SawYoke"), TEXT("SirenBody"), TEXT("SirenLamp"), TEXT("BoilerBody"), TEXT("BoilerCrown"), TEXT("BanditBody"), TEXT("SlinkerBody"), TEXT("RiotBody"), TEXT("RiotShield"), TEXT("OilerBody"), TEXT("LongshotBody"), TEXT("HatchBody"),
			TEXT("PinballBody"), TEXT("DataCenterBody"), TEXT("WallPanel") })
			TestNotNull(M.Prefix + Part, ScrapModels::Load(*(M.Prefix + Part)));
		TestNotNull(M.DisplayName + TEXT(" has a postcard"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Map_%s.T_Map_%s"), *M.Id.ToString(), *M.Id.ToString())));

		// What is for sale.
		for (const FScrapWeaponDef& W : B.Weapons) Guns += W.Map == M.Id;
		for (const FScrapItemDef& I : B.Items) Things += I.Map == M.Id;
		TestTrue(M.DisplayName + TEXT(" sells things of its own"), Guns >= 2 && Things >= 6);
		int32 Own = 0;
		for (int32 Seed = 1; Seed <= 60; ++Seed)
		{
			UScrapRun* Run = NewObject<UScrapRun>();
			Run->MapId = M.Id;
			Run->StartRun(Seed);
			for (int32 Round = 1; Round <= 20; ++Round)
			{
				Run->OpenShop(Round);
				for (const FScrapOffer& O : Run->Offers)
				{
					const FScrapWeaponDef* W = B.FindWeapon(O.Id);
					const FScrapItemDef* I = B.FindItem(O.Id);
					const FName From = W ? W->Map : I ? I->Map : FName();
					if (!From.IsNone()) { ++Own; if (From != M.Id) AddError(O.Id.ToString() + TEXT(" is sold on the wrong map")); }
					if (W && O.Tier < W->MinTier) AddError(O.Id.ToString() + TEXT(" is sold below its tier"));
				}
			}
		}
		TestTrue(M.DisplayName + TEXT(" offers them now and then"), Own > 60 && Own < 1600);
	}
	UScrapRun* Yard = NewObject<UScrapRun>();
	Yard->MapId = "Yard";
	Yard->StartRun(3);
	for (int32 Round = 1; Round <= 200; ++Round)
	{
		Yard->OpenShop(FMath::Min(20, Round));
		for (const FScrapOffer& O : Yard->Offers) if ((B.FindWeapon(O.Id) && !B.FindWeapon(O.Id)->Map.IsNone()) || (B.FindItem(O.Id) && !B.FindItem(O.Id)->Map.IsNone())) AddError(O.Id.ToString() + TEXT(" does not belong in the Scrapyard"));
	}

	UScrapSave* Save = NewObject<UScrapSave>();
	FScrapBestRun Win;
	Win.RunId = 1; Win.Character = "Pip"; Win.bWon = true; Win.Round = 20;
	Save->RecordRun(EScrapMode::Rounds, false, Win, UScrapSave::LevelKey("Rust", "Hellforge"));
	TestTrue("Maps keep their own badges", Save->GetWins("Rust", "Pip") == 0 && Save->GetWins(UScrapSave::LevelKey("Rust", "Hellforge"), "Pip") == 1 && Save->Progress("Badges") == 1.0);
	TestTrue("A win counts for the difficulty and for the map", Save->Progress("WinsAt:Rust") == 1.0 && Save->Progress("WinsOn:Hellforge") == 1.0 && Save->Progress("WinsOn:Reactor") == 0.0 && Save->Progress("MapsWon") == 1.0);
	Save->RecordRun(EScrapMode::Rounds, false, Win, UScrapSave::LevelKey("Normal", "Reactor"));
	TestEqual("The first map stays untouched", Save->GetRecord(EScrapMode::Rounds, "Normal").Wins, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapBossTest, "Scrapheart.Difficulty.Bosses", ScrapFlags)
bool FScrapBossTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	TSet<FName> Bosses;
	TSet<EScrapLook> Looks;
	for (const FScrapLevelDef& L : B.DifficultyLevels)
	{
		const int32 Type = B.FindEnemyIndex(L.Boss);
		if (!TestTrue(L.DisplayName + TEXT(" has a final boss"), Type != INDEX_NONE && B.Enemies[Type].Brain == EScrapBrain::Boss)) continue;
		Bosses.Add(L.Boss);
		Looks.Add(B.Enemies[Type].Look);
		TestTrue(B.Enemies[Type].DisplayName + TEXT(" has parting words"), !B.Enemies[Type].Outro.IsEmpty() && !B.Enemies[Type].Description.IsEmpty());
	}
	TestTrue("No two difficulties share a boss, or its looks", Bosses.Num() == B.DifficultyLevels.Num() && Looks.Num() == Bosses.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapChickenTest, "Scrapheart.Run.ChickenAndLaterItems", ScrapFlags)
bool FScrapChickenTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Give = [&B](UScrapRun* Run, EScrapPerk Perk)
	{
		const FScrapItemDef* I = B.Items.FindByPredicate([Perk](const FScrapItemDef& D) { return D.Perk == Perk; });
		FScrapOffer O;
		O.Id = I->Id;
		Run->Grant(O);
		return I->PerkAmount;
	};
	// Chicken upgrades are only for chicken owners, and a chicken stays a rare find.
	int32 Upgrades = 0, Chickens = 0, Cards = 0, CooperCards = 0, CooperAll = 0;
	UScrapRun* Run = NewRun(7);
	for (int32 i = 0; i < 1500; ++i)
	{
		Run->OpenShop(12);
		for (const FScrapOffer& O : Run->Offers) if (const FScrapItemDef* I = B.FindItem(O.Id); I && !I->bUpgrade) { ++Cards; Upgrades += I->bNeedsChicken; Chickens += I->Perk == EScrapPerk::Chicken; }
	}
	TestEqual("No chicken upgrades without a chicken", Upgrades, 0);
	TestTrue("A chicken can turn up, but rarely", Chickens > 0 && Chickens < Cards / 40);
	Run->StartRun(7, "Cooper");
	TestTrue("Cooper brings a chicken", Run->CharacterId == "Cooper" && Run->GetPerk(EScrapPerk::Chicken) == 1.f);
	for (int32 i = 0; i < 1500; ++i)
	{
		Run->OpenShop(12);
		for (const FScrapOffer& O : Run->Offers) if (const FScrapItemDef* I = B.FindItem(O.Id); I && !I->bUpgrade) { ++CooperAll; CooperCards += I->bNeedsChicken; }
	}
	TestTrue("Cooper sees plenty of chicken upgrades", CooperCards > CooperAll / 10);

	Run->StartRun(1);
	const float Plain = Run->GetDamageMultiplier();
	const float Moving = Give(Run, EScrapPerk::Momentum);
	TestEqual("Moving hits harder", Run->GetDamageMultiplier(), Plain + Moving / 100.f, 0.001f);
	Run->bStandingStill = true;
	TestEqual("Not while standing", Run->GetDamageMultiplier(), Plain, 0.001f);
	const float Slot = Give(Run, EScrapPerk::Loner);
	TestEqual("Empty slots help", Run->GetDamageMultiplier(), Plain + Slot * Run->GetEmptySlots() / 100.f, 0.001f);

	Run->StartRun(1);
	const float Hoard = Give(Run, EScrapPerk::Hoard);
	Run->Bolts = 100;
	TestEqual("Bolts in the pocket help", Run->GetDamageMultiplier(), Plain + 0.1f, 0.001f);
	Run->Bolts = 100000;
	TestEqual("Up to a limit", Run->GetDamageMultiplier(), Plain + Hoard / 100.f, 0.001f);

	Run->StartRun(1);
	const float Dice = Give(Run, EScrapPerk::RerollPower);
	Run->Bolts = 100000;
	Run->OpenShop(3);
	Run->TryReroll();
	TestEqual("A paid reroll powers the next round", Run->GetDamageMultiplier(), Plain + Dice / 100.f, 0.001f);
	Run->EndRound();
	TestEqual("And only that one", Run->GetDamageMultiplier(), Plain, 0.001f);

	Run->StartRun(1);
	const float Max = Run->GetMaxHP(), Trophy = Give(Run, EScrapPerk::KillHP);
	for (int32 i = 0; i < B.KillsPerHP * 2; ++i) Run->AddKill(false);
	TestEqual("Kills build Max HP", Run->GetMaxHP(), Max + 2.f * Trophy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapEnemyDamageTest, "Scrapheart.Run.EnemyDamage", ScrapFlags)
bool FScrapEnemyDamageTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Hit = [](UScrapRun* Run)
	{
		// Armor and dodge would blur the sum, and the damage has to fit inside the health bar.
		Run->AddStat(EScrapStat::MaxHP, 1000.f);
		Run->AddStat(EScrapStat::Armor, -Run->GetStat(EScrapStat::Armor));
		Run->AddStat(EScrapStat::Dodge, -Run->GetStat(EScrapStat::Dodge));
		Run->HP = Run->GetMaxHP();
		Run->TakeHit(100.f, 1000.f);
		return FMath::RoundToInt(Run->GetMaxHP() - Run->HP);
	};
	UScrapRun* Run = NewRun();
	TestEqual("A normal hit", Hit(Run), 100);

	Run->StartRun(1);
	FScrapOffer Cross;
	Cross.Id = "Cross";
	TestEqual("The Cross can be owned", Run->Grant(Cross), EScrapBuyResult::Bought);
	TestEqual("It lowers the stat by 5", Run->GetStat(EScrapStat::EnemyDamage), -5.f);
	TestEqual("Enemies hit 5% softer", Hit(Run), 95);

	Run->StartRun(1, "Carter");
	TestTrue("Carter has hot feet", Run->GetPerk(EScrapPerk::Trail) > 0.f && Run->GetPerk(EScrapPerk::HazardProof) > 0.f);
	Run->StartRun(1, "Sievert");
	const float Alone = Run->GetDamageMultiplier();
	Run->Nearby = 5;
	TestEqual("Sievert hits harder in a crowd", Run->GetDamageMultiplier(), Alone + 0.05f * Run->GetPerk(EScrapPerk::Crowd), 0.001f);
	Run->Nearby = 50;
	TestEqual("The crowd counts up to a limit", Run->GetDamageMultiplier(), Alone + 0.01f * UScrapRun::MostNearby * Run->GetPerk(EScrapPerk::Crowd), 0.001f);
	Run->StartRun(1, "Leo");
	TestTrue("Leo is here", Run->CharacterId == "Leo");
	TestEqual("Enemies hit Leo 25% softer", Hit(Run), 75);
	TestEqual("Leo deals 42% less damage", Run->GetDamageMultiplier(), 0.58f, 0.001f);

	Run->StartRun(1);
	Run->AddStat(EScrapStat::EnemyDamage, -500.f);
	TestEqual("It never goes to nothing", Hit(Run), FMath::RoundToInt(100.f * B.EnemyDamageFloor));
	Run->StartRun(1);
	Run->AddStat(EScrapStat::EnemyDamage, 10.f);
	TestEqual("Some items make it worse", Hit(Run), 110);

	for (const FScrapItemDef& I : B.Items)
		if (!I.Picture.IsEmpty()) TestNotNull(I.DisplayName + TEXT(" has its picture"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *I.Picture, *I.Picture)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapBuildTest, "Scrapheart.Run.BuildItems", ScrapFlags)
bool FScrapBuildTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Give = [](UScrapRun* Run, FName Id) { FScrapOffer O; O.Id = Id; return Run->Grant(O); };
	UScrapRun* Run = NewRun();

	// Counting weapons: it follows what is held, also when a weapon is sold.
	Run->Weapons = { { "BigWrench", 1 }, { "Cleaver", 1 }, { "RivetGun", 1 } };
	float Before = Run->GetStat(EScrapStat::Damage);
	Give(Run, "Whetstone");
	const float Each = B.FindItem("Whetstone")->ForMods[0].Amount;
	TestEqual("Two hand weapons count twice", Run->GetStat(EScrapStat::Damage) - Before, Each * 2.f);
	Run->SellWeapon(1);
	TestEqual("Selling one takes its bonus away", Run->GetStat(EScrapStat::Damage) - Before, Each);

	// One stat from another: it grows as that stat grows, and never goes below nothing.
	Run->StartRun(1);
	Before = Run->GetStat(EScrapStat::Damage);
	Give(Run, "RammingSpeed");
	const FScrapItemDef& Ram = *B.FindItem("RammingSpeed");
	Run->AddStat(EScrapStat::Armor, 6.f - Run->GetStat(EScrapStat::Armor));
	TestEqual("Armor becomes damage", Run->GetStat(EScrapStat::Damage) - Before, FMath::FloorToFloat(6.f / Ram.FromPer) * Ram.FromMods[0].Amount);
	Run->AddStat(EScrapStat::Armor, -20.f);
	TestEqual("Bad armor takes nothing", Run->GetStat(EScrapStat::Damage), Before);

	int32 Builds = 0;
	for (const FScrapItemDef& I : B.Items) if (I.IsBuild()) { ++Builds; TestTrue(I.DisplayName + TEXT(" explains itself"), UScrapRun::DescribeItem(I).Contains(TEXT("for e"))); }
	TestTrue("There are plenty of build items", Builds >= 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapLootTest, "Scrapheart.Run.MysteryBoxesAndRarity", ScrapFlags)
bool FScrapLootTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewRun(3);
	TestFalse("No box, nothing to open", Run->RollLoot(5) || Run->TakeLoot(true));
	int32 Rare[2] = { 0, 0 };
	for (int32 i = 0; i < 400; ++i)
	{
		const int32 Round = i < 200 ? 2 : 18;
		if (i % 200 == 0) Run->StartRun(3);
		Run->PendingBoxes = 1;
		if (!TestTrue("A box has something in it", Run->RollLoot(Round))) return false;
		const FScrapItemDef* I = B.FindItem(Run->LootItem);
		TestTrue("It is an item that may be owned", I && !I->bUpgrade && !I->bNeedsChicken);
		Rare[i / 200] += I->Tier >= 3;
		const int32 Bolts = Run->Bolts, Value = Run->GetRecycleValue();
		TestTrue("Recycling pays less than the shop asks", Value > 0 && Value < I->Price * 2 && Run->TakeLoot(false) && Run->Bolts == Bolts + Value && Run->PendingBoxes == 0 && Run->Items.IsEmpty());
	}
	TestTrue("Later boxes hold rarer things", Rare[1] > Rare[0] + 20);
	Run->PendingBoxes = 1;
	Run->RollLoot(10);
	const FName Id = Run->LootItem;
	TestTrue("Keeping it is free", Run->TakeLoot(true) && Run->Items.FindRef(Id) == 1);

	// Rarity says how good an item is, so rarer always costs more on average, and each rarity has a good choice.
	float Last = 0.f;
	for (int32 Tier = 1; Tier <= UScrapRun::MaxTier; ++Tier)
	{
		float Sum = 0.f;
		int32 Many = 0;
		for (const FScrapItemDef& I : B.Items) if (!I.bUpgrade && I.Tier == Tier) { Sum += I.Price; ++Many; }
		TestTrue(FString::Printf(TEXT("%s has plenty of items (%d)"), UScrapRun::RarityName(Tier), Many), Many >= 8);
		TestTrue("And costs more than the one below", Sum / Many > Last * 1.3f);
		Last = Sum / FMath::Max(1, Many);
	}

	int32 Bigger = 0, Smaller = 0;
	for (const FScrapCharacterDef& C : B.Characters)
	{
		Bigger += C.ArenaScale == 1.25f;
		Smaller += C.ArenaScale < 1.f;
		TestTrue(C.DisplayName + TEXT(" has room to spawn enemies"), B.ArenaHalfSize * C.ArenaScale > B.SpawnMinPlayerDistance + 400.f);
	}
	TestTrue("One clanker with a bigger yard and one with a smaller", Bigger == 1 && Smaller == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapAwardTest, "Scrapheart.Save.AchievementsAndStats", ScrapFlags)
bool FScrapAwardTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapSave* Save = NewObject<UScrapSave>();
	TestEqual("Nothing to begin with", Save->CheckAchievements().Num(), 0);
	Save->AddTally({ { FName("Kills"), 60.0 }, { FName("BestHit"), 900.0 }, { FName("Item:A"), 2.0 }, { FName("Item:B"), 1.0 } });
	Save->AddTally({ { FName("Kills"), 60.0 }, { FName("BestHit"), 400.0 } });
	TestEqual("Counters add up", Save->GetTotal("Kills"), 120.0);
	TestEqual("Bests keep the highest", Save->GetTotal("BestHit"), 900.0);
	TestEqual("Different things are counted once", Save->Progress("Found:Items"), 2.0);
	TestEqual("The favourite is the most common", Save->Favourite(TEXT("Item:")), FString(TEXT("A")));
	const TArray<FName> New = Save->CheckAchievements();
	TestTrue("Reaching a number completes it", New.Contains("FirstScrap") && New.Contains("SpringCleaning") && !New.Contains("HeavyIndustry"));
	TestEqual("Only once", Save->CheckAchievements().Num(), 0);

	FScrapBestRun Win;
	Win.RunId = 1; Win.Character = "Pip"; Win.bWon = true; Win.Round = 20;
	Save->RecordRun(EScrapMode::Rounds, true, Win, "Rust");
	TestTrue("A win gives that badge and no other", Save->GetWins("Rust", "Pip") == 1 && Save->GetWins("Normal", "Pip") == 0 && Save->Progress("Badges") == 1.0);
	TestTrue("And its achievement", Save->CheckAchievements().Contains("WinRust"));

	// A key with a typing mistake would never complete, so every key must be one the game counts.
	static const TCHAR* const Counted[] = { TEXT("Kills"), TEXT("Rounds"), TEXT("Wins"), TEXT("Badges"), TEXT("Clankers"), TEXT("BossOutlasted"), TEXT("BossClean"), TEXT("MiniBosses"), TEXT("Elites"), TEXT("Bandits"), TEXT("CleanRounds"),
		TEXT("CloseShaves"), TEXT("WinMelee"), TEXT("WinFewWeapons"), TEXT("WinNoSpecial"), TEXT("WinNoRerolls"), TEXT("WinFirstPerson"), TEXT("WinOverhead"), TEXT("BestWeapons"), TEXT("BestTier"), TEXT("BestSet"), TEXT("BestBoltsHeld"), TEXT("BoltsEarned"),
		TEXT("BestLevel"), TEXT("BestHit"), TEXT("BestEndless"), TEXT("BestNever"), TEXT("ChickenKills"), TEXT("BestChickens"), TEXT("Found:Items"), TEXT("Found:Weapons"), TEXT("Specials"), TEXT("Deaths"), TEXT("Metres"), TEXT("DataCenters"), TEXT("Boxes") };
	int32 Items = 0;
	for (const FScrapItemDef& I : B.Items) Items += !I.bUpgrade;
	for (const FScrapAchievementDef& A : B.Achievements)
	{
		const FString Key = A.Key.ToString();
		bool bKnown = false;
		for (const TCHAR* C : Counted) bKnown |= Key == C;
		if (Key.StartsWith(TEXT("Item:"))) bKnown = B.FindItem(FName(Key.RightChop(5))) != nullptr;
		if (Key.StartsWith(TEXT("Kill:"))) bKnown = B.FindEnemyIndex(FName(Key.RightChop(5))) != INDEX_NONE;
		if (Key.StartsWith(TEXT("WinsAt:"))) bKnown = B.DifficultyLevels.ContainsByPredicate([&Key](const FScrapLevelDef& L) { return L.Id.ToString() == Key.RightChop(7); });
		if (Key.StartsWith(TEXT("WinsOn:"))) bKnown = B.Maps.ContainsByPredicate([&Key](const FScrapMapDef& M) { return M.Id.ToString() == Key.RightChop(7); });
		bKnown |= Key == TEXT("MapsWon");
		TestTrue(A.DisplayName + TEXT(" counts something real"), bKnown);
		const float Most = Key == TEXT("Found:Items") ? Items : Key == TEXT("Found:Weapons") ? B.Weapons.Num() : Key == TEXT("Clankers") ? B.Characters.Num() : Key == TEXT("MapsWon") ? B.Maps.Num() : Key == TEXT("Badges") ? B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num() : MAX_flt;
		TestTrue(A.DisplayName + TEXT(" can be reached"), A.Target <= Most);
		TestNotNull(A.DisplayName + TEXT(" has a picture"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *A.Picture, *A.Picture)));
	}
	for (const FScrapLevelDef& L : B.DifficultyLevels) TestNotNull(L.DisplayName + TEXT(" has a badge"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Badge_%s.T_Badge_%s"), *L.Id.ToString(), *L.Id.ToString())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapArtTest, "Scrapheart.Art.NothingMissing", ScrapFlags)
bool FScrapArtTest::RunTest(const FString&)
{
	for (int32 i = 0; i < static_cast<int32>(EScrapModel::Count); ++i)
	{
		const TCHAR* Name = ScrapModels::Name(static_cast<EScrapModel>(i));
		const UStaticMesh* Mesh = ScrapModels::Load(Name);
		if (!TestNotNull(FString::Printf(TEXT("Model %s exists"), Name), Mesh)) continue;
		TestTrue(FString::Printf(TEXT("Model %s has a sensible size"), Name), Mesh->GetBounds().SphereRadius > 3.f && Mesh->GetBounds().SphereRadius < 600.f);
	}
	for (const TCHAR* Name : { TEXT("WallPanel"), TEXT("LampTower"), TEXT("Heap"), TEXT("Container"), TEXT("Car"), TEXT("Bale"), TEXT("Tyres"), TEXT("Barrel"), TEXT("Crane"), TEXT("Smokestack") })
		TestNotNull(FString::Printf(TEXT("Model %s exists"), Name), ScrapModels::Load(Name));

	auto Picture = [this](const FString& Name) { TestNotNull(TEXT("Picture ") + Name, LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *Name, *Name))); };
	const UScrapBalance& B = UScrapBalance::Get();
	Picture(TEXT("Title"));
	Picture(TEXT("Lock_Chain"));
	Picture(TEXT("Lock_Open"));
	for (const FScrapEnemyDef& E : B.Enemies) Picture(TEXT("Enemy_") + E.Id.ToString());
	for (const FScrapSpecialDef& S : B.Specials) Picture(S.Picture);
	for (const FScrapWeaponDef& W : B.Weapons) Picture(TEXT("Gun_") + W.Id.ToString());
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i) Picture(TEXT("Stat_") + StaticEnum<EScrapStat>()->GetNameStringByValue(i));
	for (int32 i = 1; i < static_cast<int32>(EScrapPerk::Count); ++i) Picture(TEXT("Stat_") + StaticEnum<EScrapPerk>()->GetNameStringByValue(i));
	for (const FScrapCharacterDef& C : B.Characters)
	{
		Picture(TEXT("Char_") + C.Id.ToString());
		TestTrue(TEXT("Character model for ") + C.Id.ToString(), ScrapModels::Find(TEXT("Char_") + C.Id.ToString()) != EScrapModel::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapPadTest, "Scrapheart.Logic.Controller", ScrapFlags)
bool FScrapPadTest::RunTest(const FString&)
{
	TArray<FString> Problems;
	const bool bFound = ScrapPad::SelfTest(Problems);
	AddInfo(bFound ? TEXT("Checked every button of the connected controller.") : TEXT("SKIPPED: no controller needs the direct route."));
	for (const FString& P : Problems) AddError(P);
	return Problems.IsEmpty();
}

#endif
