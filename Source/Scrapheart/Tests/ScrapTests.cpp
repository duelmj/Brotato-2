#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ScrapBalance.h"
#include "ScrapModels.h"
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
		for (int32 i = 0; i < Run->Offers.Num(); ++i)
		{
			const FScrapOffer Offer = Run->Offers[i];
			const int32 Before = Run->Bolts, Guns = Run->Weapons.Num();
			TArray<float> Expected;
			for (int32 S = 0; S < static_cast<int32>(EScrapStat::Count); ++S) Expected.Add(Run->GetStat(static_cast<EScrapStat>(S)));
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
			for (int32 S = 0; S < Expected.Num(); ++S) TestEqual("Stats change as described", Run->GetStat(static_cast<EScrapStat>(S)), Expected[S], 0.01f);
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
		TestEqual("Starts with their weapon", Run->Weapons[0].Id, C.StartingWeapon);
		TestEqual("Starts with their bolts", Run->Bolts, C.StartingBolts);
		TestTrue("Starts healthy", Run->HP == Run->GetMaxHP() && Run->HP >= 8.f);
		for (const FScrapStatMod& M : C.Mods) TestEqual("Has their stats", Run->GetStat(M.Stat), M.Amount + (M.Stat == EScrapStat::MaxHP ? B.BaseMaxHP : 0.f));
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
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapSpecialTest, "Scrapheart.Run.Specials", ScrapFlags)
bool FScrapSpecialTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = NewRun(11);
	TestFalse("A run starts without a special", Run->IsSpecialReady() || Run->UseSpecial() || Run->ChargeSpecial(1e9f));

	const int32 From = B.ShopSpecialMinRound;
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % (From - 1));
		TestFalse("No specials in early shops", Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; }));
	}

	// Keep shopping until one turns up.
	int32 Slot = INDEX_NONE;
	for (int32 i = 0; i < 200 && Slot == INDEX_NONE; ++i)
	{
		Run->OpenShop(From);
		Slot = Run->Offers.IndexOfByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; });
	}
	if (!TestTrue("The shop sells specials", Slot != INDEX_NONE)) return false;
	Run->Bolts = 1000;
	const int32 Price = Run->Offers[Slot].Price;
	TestEqual("A special can be bought", Run->TryBuy(Slot), EScrapBuyResult::Bought);
	TestEqual("It charges its price", Run->Bolts, 1000 - Price);
	for (int32 i = 0; i < 200; ++i)
	{
		Run->OpenShop(From);
		TestFalse("Only one special a run", Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; }));
	}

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
		return I && I->Mods.ContainsByPredicate([Stat](const FScrapStatMod& M) { return M.Stat == Stat && M.Amount > 0.f; });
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
	TestTrue("The first is the original game", All[0].Id == "Normal" && All[0].MiniBosses.IsEmpty() && All[0].Enemies.EnemyHP == 1.f && All[0].Enemies.EnemyDamage == 1.f && All[0].Score == 1.f);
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
	for (const FScrapEnemyDef& E : B.Enemies) if (E.bMiniBoss) TestTrue(E.DisplayName + TEXT(" is met by the hardest level"), All.Last().MiniBosses.ContainsByPredicate([&E](const FScrapMiniBoss& M) { return M.Enemy == E.Id; }));
	for (const FScrapRoundDef& R : B.Rounds) for (const FName& Id : R.Enemies) TestFalse("Mini bosses never come as normal enemies", B.Enemies[B.FindEnemyIndex(Id)].bMiniBoss);

	UScrapSave* Save = NewObject<UScrapSave>(); // never written to disk
	FScrapBestRun Run;
	Run.RunId = 1; Run.Character = "Pip"; Run.bWon = true; Run.Round = 20; Run.Score = 100;
	TestTrue("A first run on a level is a best", Save->RecordRun(EScrapMode::Rounds, true, Run, All[2].Id));
	TestTrue("It is saved under its own level", Save->GetRecord(EScrapMode::Rounds, All[2].Id).WinsBy.FindRef("Pip") == 1);
	TestTrue("Other levels are untouched", Save->GetRecord(EScrapMode::Rounds, All[0].Id).Wins == 0 && Save->GetRecord(EScrapMode::Rounds, All[0].Id).BestRound == 0 && Save->GetRecord(EScrapMode::Rounds, All[3].Id).Runs == 0);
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
	for (const FScrapEnemyDef& E : B.Enemies) Picture(TEXT("Enemy_") + E.Id.ToString());
	for (const FScrapSpecialDef& S : B.Specials) Picture(S.Picture);
	for (const FScrapWeaponDef& W : B.Weapons) Picture(TEXT("Gun_") + W.Id.ToString());
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i) Picture(TEXT("Stat_") + StaticEnum<EScrapStat>()->GetNameStringByValue(i));
	for (const FScrapCharacterDef& C : B.Characters)
	{
		Picture(TEXT("Char_") + C.Id.ToString());
		TestTrue(TEXT("Character model for ") + C.Id.ToString(), ScrapModels::Find(TEXT("Char_") + C.Id.ToString()) != EScrapModel::None);
	}
	return true;
}

#endif
