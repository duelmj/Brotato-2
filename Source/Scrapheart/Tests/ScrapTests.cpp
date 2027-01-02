#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ScrapBalance.h"
#include "ScrapModels.h"
#include "ScrapPad.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapUpdate.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ScrapFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** What the settings say a clanker starts with, so that these checks still hold after a change in balance. */
	float StartsWith(const UScrapRun* Run, EScrapStat Stat)
	{
		for (const FScrapStatMod& M : Run->GetCharacter().Mods)
			if (M.Stat == Stat) return M.Amount;
		return 0.f;
	}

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
	TestTrue("The game knows its version", UScrapBalance::GetVersion().Contains(TEXT(".")));
	TestTrue("A higher number is newer",
		ScrapUpdate::IsNewer("1.0", "0.2.3") && ScrapUpdate::IsNewer("0.10", "0.9") && ScrapUpdate::IsNewer("1.0.1", "1.0"));
	TestFalse("The same or an older one is not",
		ScrapUpdate::IsNewer("1.0", "1.0.0") || ScrapUpdate::IsNewer("0.2.9", "1.0") || ScrapUpdate::IsNewer("", "1.0"));
	UScrapSave* Fresh = NewObject<UScrapSave>();
	Fresh->bStartFirstPerson = true;
	Fresh->ResetSettings();
	TestFalse("Overhead is the normal view", Fresh->bStartFirstPerson);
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
	TestEqual("Another hit at the same moment hurts too", Run->TakeHit(3.f, 0.f), EScrapHitResult::Hurt);
	TestEqual("Both take HP", Run->HP, Max - 6.f);
	Run->GiveGrace(0.f, 1.f);
	TestEqual("Only the grace after a level up in endless stops hits", Run->TakeHit(3.f, 0.5f), EScrapHitResult::Ignored);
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
	int32 Weapons = 0, Items = 0;
	for (int32 Pass = 0; Pass < 60; ++Pass)
	{
		Run->OpenShop(1 + Pass % 20);
		TestEqual("Every shop is full", Run->Offers.Num(), B.ShopSlots);
		if (1 + Pass % 20 <= B.EarlyShops)
			TestTrue("Early shops sell weapons",
				Run->Offers.FilterByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Weapon; }).Num() >= B.EarlyShopWeapons);
		for (int32 i = 0; i < Run->Offers.Num(); ++i)
		{
			const FScrapOffer Offer = Run->Offers[i];
			const int32 Before = Run->Bolts, Guns = Run->Weapons.Num();
			TArray<float> Expected;
			for (int32 S = 0; S < static_cast<int32>(EScrapStat::Count); ++S) Expected.Add(Run->GetOwnStat(static_cast<EScrapStat>(S)));
			if (const FScrapItemDef* Def = B.FindItem(Offer.Id))
				for (const FScrapStatMod& M : Def->Mods) Expected[static_cast<int32>(M.Stat)] += M.Amount;

			const EScrapBuyResult Result = Run->TryBuy(i);
			if (Offer.Kind == EScrapOfferKind::Weapon && Guns >= Run->GetMaxWeapons())
			{
				TestEqual("No weapon is added past the limit", Run->Weapons.Num(), Guns);
				if (Result == EScrapBuyResult::Combined)
					TestEqual("Combining on purchase charges the price", Run->Bolts, Before - Offer.Price);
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
			for (int32 S = 0; S < Expected.Num(); ++S)
				TestEqual("Stats change as described", Run->GetOwnStat(static_cast<EScrapStat>(S)), Expected[S], 0.01f);
			Weapons += Offer.Kind == EScrapOfferKind::Weapon;
			Items += Offer.Kind == EScrapOfferKind::Item;
		}
	}
	for (const FScrapItemDef& I : B.Items) TestTrue("Item limits hold", I.MaxOwned == 0 || Run->Items.FindRef(I.Id) <= I.MaxOwned);
	TestTrue("Shop sells weapons", Weapons > 0);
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
	TestEqual("The result is one tier up, making a new pair",
		Run->Weapons.FilterByPredicate([](const FScrapOwnedWeapon& W) { return W == FScrapOwnedWeapon{ "RivetGun", 2 }; }).Num(), 2);
	Run->Weapons = { { "RivetGun", 4 }, { "RivetGun", 4 } };
	TestFalse("The top tier does not combine", Run->TryCombine(0));

	const FScrapWeaponDef& W = *UScrapBalance::Get().FindWeapon("RivetGun");
	for (int32 T = 2; T <= UScrapRun::MaxTier; ++T)
		TestTrue("Each tier hits harder", UScrapRun::WeaponDamage(W, T) > UScrapRun::WeaponDamage(W, T - 1));

	Run->OpenShop(1);
	TestEqual("The first shop has no high tiers", Run->GetTierChance(2), 0.f);
	Run->OpenShop(10);
	const float Plain = Run->GetTierChance(3);
	Run->AddStat(EScrapStat::Luck, 50.f);
	TestTrue("Luck improves tiers", Run->GetTierChance(3) > Plain);
	{
		// Weapons have better odds than items, and hardly any of the last ones are tier I.
		UScrapRun* Late = NewRun(4);
		int32 Guns = 0, Low = 0;
		for (int32 i = 0; i < 1500; ++i)
		{
			Late->OpenShop(18 + i % 2);
			for (const FScrapOffer& O : Late->Offers)
				if (O.Kind == EScrapOfferKind::Weapon)
				{
					++Guns;
					Low += O.Tier == 1;
				}
		}
		TestTrue(FString::Printf(TEXT("Tier I weapons are rare in the last shops (%d of %d)"), Low, Guns), Guns > 500 && Low < Guns / 10);
		for (int32 T = 2; T <= UScrapRun::MaxTier; ++T)
			TestTrue("And better tiers keep getting likelier", Late->GetTierChance(T, true) > Late->GetTierChance(T));
	}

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
		if (C.bNoWeapons)
			TestEqual("Starts unarmed", Run->Weapons.Num(), 0);
		else
			TestEqual("Starts with their weapon", Run->Weapons[0].Id, C.StartingWeapon);
		TestEqual("Starts with their bolts", Run->Bolts, C.StartingBolts);
		TestTrue("Starts healthy", Run->HP == Run->GetMaxHP() && Run->HP >= 8.f);
		// The items they start with have stats of their own.
		auto FromItems = [&](EScrapStat Stat)
		{
			float Sum = 0.f;
			for (const TPair<FName, int32>& I : Run->Items)
				for (const FScrapStatMod& X : B.FindItem(I.Key)->Mods)
					if (X.Stat == Stat) Sum += X.Amount * I.Value;
			return Sum;
		};
		for (const FScrapStatMod& M : C.Mods)
			TestEqual("Has their stats", Run->GetOwnStat(M.Stat),
				FromItems(M.Stat) + M.Amount +
					(M.Stat == EScrapStat::MaxHP			? B.BaseMaxHP
							: M.Stat == EScrapStat::Harvest ? B.BaseHarvest
															: 0.f));
	}
	Run->StartRun(1, "Nobody");
	TestEqual("An unknown character falls back to the first", Run->CharacterId, B.Characters[0].Id);

	for (const FScrapItemDef& I : UScrapBalance::Get().Items)
		if (I.GivesLife()) TestTrue("The card says that it works once", UScrapRun::DescribeItem(I).Contains(TEXT("once a run")));
	Run->AddStat(EScrapStat::ExtraLives, 1.f);
	TestEqual("A backup battery saves you", Run->TakeHit(9999.f, 1.f), EScrapHitResult::Revived);
	TestTrue("You come back with full health and one life less", Run->HP == Run->GetMaxHP() && Run->GetStat(EScrapStat::ExtraLives) == 0.f);
	TestEqual("Nothing hurts for a second", Run->TakeHit(9999.f, 1.9f), EScrapHitResult::Ignored);
	TestEqual("It only works once, and the second ends", Run->TakeHit(9999.f, 2.1f), EScrapHitResult::Killed);
	Run->StartRun(1);
	const int32 Gifts = Run->ItemOrder.Num();
	for (const TCHAR* Id : { TEXT("OldBlanket"), TEXT("MarchingBoots"), TEXT("OldBlanket") })
	{
		FScrapOffer O;
		O.Id = Id;
		Run->Grant(O);
	}
	TestTrue("Another copy moves an item to the newest end of the list",
		Run->ItemOrder.Num() == Gifts + 2 && Run->ItemOrder.Last() == "OldBlanket" && Run->Items.FindRef("OldBlanket") == 2);
	Run->StartRun(1);
	TestEqual("A new run starts with a new list", Run->ItemOrder.Num(), Gifts);
	for (const TCHAR* First : { TEXT("BackupBattery"), TEXT("PhoenixFeather") })
	{
		Run->StartRun(1);
		Run->MapId = "Hellforge"; // sells both
		int32 Lives[2] = {};
		for (int32 Owned = 0; Owned < 2; ++Owned)
		{
			if (Owned)
			{
				FScrapOffer Life;
				Life.Id = First;
				Run->Grant(Life);
			}
			for (int32 Shop = 0; Shop < 3000; ++Shop)
			{
				Run->OpenShop(19);
				for (const FScrapOffer& O : Run->Offers)
					if (const FScrapItemDef* I = B.FindItem(O.Id)) Lives[Owned] += I->GivesLife();
			}
		}
		TestTrue(FString::Printf(TEXT("Extra lives are sold until you own one (%d, then %d)"), Lives[0], Lives[1]), Lives[0] > 0 && Lives[1] == 0);
	}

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
	TestTrue("Zipper can dodge more than the others",
		NewRun()->GetMaxDodge() == B.MaxDodge &&
			B.Characters.ContainsByPredicate([&B](const FScrapCharacterDef& C) { return C.Id == "Zipper" && C.MaxDodge > B.MaxDodge; }));
	Run->AddStat(EScrapStat::Dodge, Run->GetMaxDodge() - 5.f - Run->GetStat(EScrapStat::Dodge));
	TestTrue("Below the max nothing is wasted", Run->CapWarning({ { EScrapStat::Dodge, 5.f } }).IsEmpty() && !Run->IsCapped(EScrapStat::Dodge));
	// However much dodge is stacked, this is how often it works.
	for (const TCHAR* Who : { TEXT("Pip"), TEXT("Zipper") })
	{
		UScrapRun* Fast = NewObject<UScrapRun>();
		Fast->StartRun(77, Who);
		Fast->AddStat(EScrapStat::Dodge, 400.f);
		int32 Dodged = 0;
		for (int32 i = 0; i < 4000; ++i)
		{
			Fast->HP = Fast->GetMaxHP();
			Dodged += Fast->TakeHit(1.f, static_cast<float>(i)) == EScrapHitResult::Dodged;
		}
		TestEqual(FString::Printf(TEXT("%s dodges no more often than the max"), Who), Dodged / 40.f, Fast->GetMaxDodge(), 3.f);
	}
	TestTrue("Going over it wastes a part", Run->CapWarning({ { EScrapStat::Dodge, 9.f } }).Contains(TEXT("Only +5%")));
	Run->AddStat(EScrapStat::EnemyDamage, -200.f);
	TestTrue("Enemy damage is capped from below",
		Run->IsCapped(EScrapStat::EnemyDamage) && !Run->CapWarning({ { EScrapStat::EnemyDamage, -5.f } }).IsEmpty());
	TestTrue("Damage has no max", !Run->GetStatCap(EScrapStat::Damage).IsSet());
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
	TestTrue("Damage and kills go to the weapon that did it",
		Run->Weapons[0].RoundDamage == 40.f && Run->Weapons[0].RoundKills == 1 && Run->Weapons[2].RoundDamage == 0.f && Run->OtherDamage == 7.f);
	TestTrue("Combining adds them up",
		Run->TryCombine(0) && Run->Weapons[0].RoundDamage == 45.f && Run->Weapons[0].RoundKills == 2 && Run->Weapons[0].bFought);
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
		TestFalse("The shop never sells specials",
			Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; }));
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
		TestFalse("All the damage in the world does not charge it at once", Run->ChargeSpecial(1e9f) || Run->UseSpecial());
		Run->TickSpecial(Run->GetChargeSeconds() * 0.5f);
		Run->ChargeSpecial(1e9f);
		TestEqual("Half the time is half the charge at most", Run->GetChargePart(), 0.5f, 0.01f);
		Run->BeginRound(5);
		Run->TickSpecial(Run->GetChargeSeconds());
		TestFalse("Not ready too early", Run->ChargeSpecial(Run->GetChargeNeeded() * 0.5f) || Run->UseSpecial());
		TestTrue("Damage charges it", Run->ChargeSpecial(Run->GetChargeNeeded() * 0.6f));
		TestTrue("It can be used", Run->UseSpecial());
		TestEqual("Using it restarts the charge", Run->GetChargePart(), 0.f);
		TestEqual("Speed special", Run->GetMoveSpeed() > Speed, S.Kind == EScrapSpecial::Speed);
		TestEqual("Overclock special", Run->GetCooldownMultiplier() < Wait, S.Kind == EScrapSpecial::Overclock);
		TestEqual("Shield special", Run->TakeHit(1.f, 50.f) == EScrapHitResult::Ignored, S.Kind == EScrapSpecial::Shield);
		if (S.Duration > 0.f)
		{
			Run->TickSpecial(S.Duration * 0.5f);
			Run->ChargeSpecial(1e9f);
			TestEqual("It does not charge while it is working", Run->GetChargePart(), 0.f);
			Run->TickSpecial(S.Duration);
			Run->ChargeSpecial(1e9f);
			TestEqual("The clock starts once it is over", Run->GetChargePart(), 0.f);
		}
		TestTrue("It wears off",
			Run->GetMoveSpeed() == Speed && Run->GetCooldownMultiplier() == Wait && Run->TakeHit(1.f, 60.f) != EScrapHitResult::Ignored);
		Run->TickSpecial(Run->GetChargeSeconds());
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
		if (Stat == EScrapStat::ExtraLives)
		{
			TestEqual("Nothing makes extra lives easier to find", Lucky.Num(), 0);
			continue;
		}
		if (Stat == EScrapStat::Volatile)
		{
			TestEqual("Exploding enemies stay a rare sight", Lucky.Num(), 0);
			continue;
		}
		if (!TestEqual(TEXT("One lucky item for ") + Name, Lucky.Num(), 1)) continue;

		// Compare many shops with and without it.
		int32 Found[2] = {};
		for (int32 With = 0; With < 2; ++With)
		{
			UScrapRun* Run = NewRun(100 + i);
			if (With)
				for (int32 n = 0; n < 2; ++n)
				{
					FScrapOffer O;
					O.Kind = EScrapOfferKind::Item;
					O.Id = Lucky[0].Id;
					Run->Grant(O);
				}
			for (int32 Shop = 0; Shop < 3000; ++Shop)
			{
				Run->OpenShop(12);
				for (const FScrapOffer& O : Run->Offers) Found[With] += Raises(O.Id, Stat);
			}
		}
		TestTrue(
			FString::Printf(TEXT("%s turns up more often (%d, then %d)"), *Name, Found[0], Found[1]), Found[0] > 0 && Found[1] > Found[0] * 1.15f);
		AddInfo(FString::Printf(TEXT("%s: %d, then %d with two %s"), *Name, Found[0], Found[1], *Lucky[0].DisplayName));
	}

	// The cheat that gives things never runs out of room.
	UScrapRun* Run = NewRun(5);
	const int32 Bolts = Run->Bolts;
	FScrapOffer Gun;
	Gun.Kind = EScrapOfferKind::Weapon;
	Gun.Id = "RailSpike";
	Gun.Tier = 4;
	for (int32 i = 0; i < 12; ++i) TestEqual("A weapon is always given", Run->Grant(Gun, true), EScrapBuyResult::Bought);
	TestEqual("Slots stay within the limit", Run->Weapons.Num(), Run->GetMaxWeapons());
	TestEqual("Without the cheat a full rack refuses", Run->Grant(Gun), EScrapBuyResult::WeaponsFull);
	for (const FScrapSpecialDef& S : B.Specials)
	{
		FScrapOffer O;
		O.Kind = EScrapOfferKind::Special;
		O.Id = S.Id;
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
	{
		UScrapRun* Over = NewObject<UScrapRun>();
		Over->StartRun(5, UScrapBalance::Get().Characters[0].Id);
		Over->bNoPauses = true;
		for (int32 i = 0; i < First * 2; ++i) Over->AddKill(false);
		TestTrue("No level ups in endless after a win", Over->Level == 0 && Over->PendingLevels == 0 && Over->Kills == First * 2);
		Over->StartRun(5, UScrapBalance::Get().Characters[0].Id);
		TestFalse("A new run has them again", Over->bNoPauses);
	}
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
	TestTrue("Old records still show",
		Save->GetRecord(EScrapMode::Rounds, "Normal").Wins == 2 && Save->GetRecord(EScrapMode::Rounds, "Normal").BestRound == 20);
	FScrapBestRun Run;
	Run.RunId = 1;
	Run.Character = "Pip";
	Run.bWon = true;
	Run.Round = 20;
	Run.Score = 100;
	Save->RecordRun(EScrapMode::Rounds, true, Run);
	Run.Time = 75.f;
	Run.Score = 300;
	TestTrue("A first endless time is a best", Save->RecordRun(EScrapMode::Rounds, true, Run));
	const FScrapRecord R = Save->GetRecord(EScrapMode::Rounds, "Normal", true);
	TestTrue("One run that went on is one win", R.Runs == 1 && R.Wins == 1 && R.Top.Num() == 1 && R.Top[0].Score == 300 && R.Longest == 75.f);
	TestEqual("Wins add up", Save->GetRecord(EScrapMode::Rounds, "Normal").Wins, 3);
	for (int32 i = 2; i < 10; ++i)
	{
		Run.RunId = i;
		Run.Score = i;
		Run.bWon = false;
		Run.Time = 10.f * i;
		Save->RecordRun(EScrapMode::NeverEnding, false, Run);
	}
	const FScrapRecord N = Save->GetRecord(EScrapMode::NeverEnding, "Normal");
	TestTrue("The best five are kept in order",
		N.Top.Num() == 5 && N.Top[0].Score == 9 && N.Top[4].Score == 5 && N.Runs == 8 && N.Longest == 90.f && N.Wins == 0);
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
	TestTrue("The first is the easiest",
		All[0].Id == "Normal" && All[0].MiniBosses.IsEmpty() && All[0].Enemies.EnemyHP <= 1.f && All[0].Enemies.EnemyDamage <= 1.f &&
			All[0].Score == 1.f);
	for (int32 i = 1; i < All.Num(); ++i)
	{
		const FScrapLevelDef& L = All[i];
		TestTrue(L.DisplayName + TEXT(" is harder than the one before"),
			L.Enemies.EnemyHP > All[i - 1].Enemies.EnemyHP && L.Enemies.EnemyDamage > All[i - 1].Enemies.EnemyDamage && L.Score > All[i - 1].Score &&
				L.MiniBosses.Num() > All[i - 1].MiniBosses.Num());
		for (const FScrapMiniBoss& M : L.MiniBosses)
		{
			const int32 Type = B.FindEnemyIndex(M.Enemy);
			TestTrue(M.Enemy.ToString() + TEXT(" is a mini boss in a real round"),
				Type != INDEX_NONE && B.Enemies[Type].bMiniBoss && B.Rounds.IsValidIndex(M.Round - 1));
		}
	}
	for (const FScrapEnemyDef& E : B.Enemies)
		if (E.bMiniBoss && E.Map.IsNone())
			TestTrue(E.DisplayName + TEXT(" is met by the hardest level"),
				All.Last().MiniBosses.ContainsByPredicate([&E](const FScrapMiniBoss& M) { return M.Enemy == E.Id; }));
	for (const FScrapRoundDef& R : B.Rounds)
		for (const FName& Id : R.Enemies) TestFalse("Mini bosses never come as normal enemies", B.Enemies[B.FindEnemyIndex(Id)].bMiniBoss);

	UScrapSave* Save = NewObject<UScrapSave>(); // never written to disk
	FScrapBestRun Run;
	Run.RunId = 1;
	Run.Character = "Pip";
	Run.bWon = true;
	Run.Round = 20;
	Run.Score = 100;
	TestTrue("A first run on a level is a best", Save->RecordRun(EScrapMode::Rounds, true, Run, All[2].Id));
	TestTrue("It is saved under its own level", Save->GetRecord(EScrapMode::Rounds, All[2].Id).WinsBy.FindRef("Pip") == 1);
	TestTrue("Other levels are untouched",
		Save->GetRecord(EScrapMode::Rounds, All[0].Id).Wins == 0 && Save->GetRecord(EScrapMode::Rounds, All[0].Id).BestRound == 0 &&
			Save->GetRecord(EScrapMode::Rounds, All[3].Id).Runs == 0);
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
		for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i)
			TestEqual("One weapon gives no bonus", Run->GetStat(static_cast<EScrapStat>(i)), Run->GetOwnStat(static_cast<EScrapStat>(i)));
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
			TestEqual(
				Set.DisplayName + TEXT(" grows with each weapon"), Run->GetStat(Mod.Stat) - Run->GetOwnStat(Mod.Stat), Mod.Amount * (Count - 1));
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
	for (int32 i = 1; i < 12; ++i)
	{
		Gun.Id = B.Weapons[i].Id;
		TestEqual("There is room", Run->Grant(Gun), EScrapBuyResult::Bought);
	}
	Gun.Id = "RailSpike";
	Gun.Tier = 3;
	TestEqual("Thirteen is too many", Run->Grant(Gun), EScrapBuyResult::WeaponsFull);
	float Sets = 0.f;
	for (const FScrapSetDef& S : B.Sets)
		for (const FScrapStatMod& M : S.Mods)
			if (M.Stat == Cost.Stat) Sets += M.Amount * FMath::Clamp(Run->GetSetCount(S.Id) - 1, 0, 5);
	TestEqual("Every weapon costs a little", Run->GetStat(Cost.Stat), Run->GetOwnStat(Cost.Stat) + Cost.Amount * 12 + Sets);

	Run->StartRun(1, "Knuckles");
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % 19);
		for (const FScrapOffer& O : Run->Offers)
			if (O.Kind == EScrapOfferKind::Weapon) TestTrue("Only hand weapons for a brawler", B.FindWeapon(O.Id)->IsHand());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapSoldierTest, "Scrapheart.Run.Soldier", ScrapFlags)
bool FScrapSoldierTest::RunTest(const FString&)
{
	UScrapRun* Run = NewObject<UScrapRun>();
	Run->StartRun(1, "Soldier");
	TestTrue("Hits much harder than others",
		Run->GetStat(EScrapStat::Damage) >= 60.f && Run->GetStat(EScrapStat::Damage) == StartsWith(Run, EScrapStat::Damage));
	TestTrue("And much faster",
		Run->GetStat(EScrapStat::AttackSpeed) >= 50.f && Run->GetStat(EScrapStat::AttackSpeed) == StartsWith(Run, EScrapStat::AttackSpeed));
	TestEqual("10% more speed", Run->GetStat(EScrapStat::Speed), 10.f);
	TestEqual("40% more pickup range", Run->GetPickupRadius(), UScrapBalance::Get().PickupRadius * 1.4f, 0.1f);
	Run->AddStat(EScrapStat::Magnet, 60.f);
	TestTrue("Which stops at 100%, when every bolt comes by itself", Run->IsCapped(EScrapStat::Magnet));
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
	const float Regen = StartsWith(Run, EScrapStat::Regen);
	TestEqual("More HP", Run->GetMaxHP(), B.BaseMaxHP + StartsWith(Run, EScrapStat::MaxHP));
	TestTrue("Regen, not scaled", Regen >= 8.f && Run->GetStat(EScrapStat::Regen) == Regen);
	TestEqual("Armor", Run->GetStat(EScrapStat::Armor), StartsWith(Run, EScrapStat::Armor));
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
		const float Wait = Hurt->GetCharacter().HurtBlastSeconds, Soon = Wait * 0.5f;
		TestTrue("The first hit sets him off", Hurt->TakeHit(5.f, 10.f) == EScrapHitResult::Hurt && Hurt->TakeHurtBlast(10.f));
		const float Before = Hurt->HP;
		TestTrue("The next one only hurts",
			Hurt->TakeHit(5.f, 10.f + Soon) == EScrapHitResult::Hurt && Hurt->HP < Before && !Hurt->TakeHurtBlast(10.f + Soon));
		TestTrue("Then he is ready again", Hurt->TakeHurtBlast(10.f + Wait + 0.01f));
	}
	Run->AddStat(EScrapStat::Explosive, -50.f);
	TestEqual("And does nothing at 0", Run->GetExplosiveMultiplier(), 1.f, 0.01f);
	FScrapOffer Gun;
	Gun.Kind = EScrapOfferKind::Weapon;
	Gun.Id = "RivetGun";
	TestTrue("Refuses weapons, even from the cheats",
		Run->Grant(Gun) != EScrapBuyResult::Bought && Run->Grant(Gun, true) != EScrapBuyResult::Bought && Run->Weapons.IsEmpty());

	{
		// Nothing that only helps weapons is offered to him, but others still see it.
		UScrapRun* Shopper = NewObject<UScrapRun>();
		Shopper->StartRun(5, "Chungus");
		TestTrue("Range, pierce and attack speed do nothing for him",
			Shopper->IsWasted(EScrapStat::AttackSpeed) && Shopper->IsWasted(EScrapStat::Range) && Shopper->IsWasted(EScrapStat::Pierce) &&
				!Shopper->IsWasted(EScrapStat::Damage));
		TestTrue("So do Melee and Ranged Damage, as he holds nothing",
			Shopper->IsWasted(EScrapStat::Melee) && Shopper->IsWasted(EScrapStat::Ranged) && !Shopper->IsWasted(EScrapStat::Fire) &&
				!Shopper->IsWasted(EScrapStat::Engineering));
		TestTrue("So an item with only range is wasted",
			Shopper->IsWasted(*B.FindItem("UpRange")) && Shopper->IsWasted(*B.FindItem("UpDamage")) &&
				!Shopper->IsWasted(*B.FindItem("PocketTurret")));
		bool bWaste = false;
		for (int32 i = 0; i < 200; ++i)
		{
			Shopper->Bolts = 9999;
			Shopper->TryReroll();
			for (const FScrapOffer& O : Shopper->Offers)
				if (const FScrapItemDef* I = B.FindItem(O.Id)) bWaste |= Shopper->IsWasted(*I);
		}
		TestFalse("The shop never shows him any", bWaste);
		UScrapRun* Pip = NewObject<UScrapRun>();
		Pip->StartRun(5, "Pip");
		TestTrue("Pip can use all of it", !Pip->IsWasted(*B.FindItem("UpRange")) && !Pip->IsWasted(*B.FindItem("Whetstone")));
	}

	FScrapOffer Boots;
	Boots.Id = "MarchingBoots"; // +2 regen
	Run->Grant(Boots);
	TestEqual("+2 regen from an item becomes +3", Run->GetStat(EScrapStat::Regen), Regen + 3.f);
	TestTrue(
		"And the card says so", UScrapRun::DescribeItem(*B.FindItem("MarchingBoots"), Run->GetCharacter().RegenScale).Contains(TEXT("+3 HP Regen")));
	Run->PendingLevels = 1;
	Run->LevelChoices.Reset();
	FScrapLevelChoice Choice;
	Choice.Mod.Stat = EScrapStat::Regen;
	Choice.Mod.Amount = 2.f;
	Run->LevelChoices.Add(Choice);
	Run->PickLevelChoice(0);
	TestEqual("So does +2 from a level up", Run->GetStat(EScrapStat::Regen), Regen + 6.f);
	Run->AddStat(EScrapStat::Regen, -2.f);
	TestEqual("Losses are not made worse", Run->GetStat(EScrapStat::Regen), Regen + 4.f);
	for (int32 i = 0; i < 300; ++i)
	{
		Run->OpenShop(1 + i % 19);
		TestEqual("His shop is full", Run->Offers.Num(), B.ShopSlots);
		TestFalse("And sells no weapons", Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Weapon; }));
	}

	// The golden chicken: only in the shop, and only for those who own a chicken.
	auto Offered = [&]()
	{
		int32 N = 0;
		for (int32 i = 0; i < 3000; ++i)
		{
			Run->OpenShop(19);
			N += Run->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Id == "GoldenCock"; });
		}
		return N;
	};
	Run->StartRun(2, "Pip");
	TestEqual("Nobody else explodes", Run->GetHurtBlast(), 0.f);
	TestEqual("No chicken, no golden chicken", Offered(), 0);
	FScrapOffer Hen;
	Hen.Id = "RoboChicken";
	Run->Grant(Hen);
	TestTrue("With a chicken it is sold", Offered() > 0);
	for (int32 i = 0; i < 3000; ++i)
	{
		Run->PendingBoxes = 1;
		Run->RollLoot(19);
		TestTrue("Never in a mystery box", Run->LootItem != "GoldenCock");
	}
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
	// After buying, the selection goes to the closest card that can be bought.
	auto Next = [Run](const TArray<int32>& Sold, int32 From)
	{
		for (int32 i = 0; i < Run->Offers.Num(); ++i) Run->Offers[i].bSold = Sold.Contains(i);
		return Run->FindNextCard(From);
	};
	if (TestEqual("Five cards", Run->Offers.Num(), 5))
	{
		TestEqual("With a card on each side, the right one", Next({ 2 }, 2), 3);
		TestEqual("The closest one, also to the left", Next({ 2, 3 }, 2), 1);
		TestEqual("Two away on both sides, the right one", Next({ 1, 2, 3 }, 2), 4);
		TestEqual("From the last card to the left", Next({ 4 }, 4), 3);
		TestEqual("With none left, none", Next({ 0, 1, 2, 3, 4 }, 2), static_cast<int32>(INDEX_NONE));
	}
	for (FScrapOffer& O : Run->Offers) O.bSold = true;
	Run->Bolts = 0;
	TestTrue("An empty shelf rerolls for free", Run->GetRerollCost() == 0 && Run->TryReroll() && Run->Bolts == 0);
	TestTrue("And only then", !Run->IsShelfEmpty() && Run->GetRerollCost() > 0);
	Get(Run, EScrapPerk::FreeReroll);
	TestTrue("A free reroll works once", Run->TryReroll() && !Run->TryReroll());
	{
		UScrapRun* Free = NewRun(9);
		FScrapOffer Card;
		Card.Id = "LoyaltyCard";
		TestTrue("Takes the Loyalty Card", Free->Grant(Card) == EScrapBuyResult::Bought);
		for (int32 Round = 1; Round <= 3; ++Round)
		{
			Free->OpenShop(Round);
			Free->Bolts = 0;
			TestTrue("Loyalty Card: one free reroll every round, then they cost again",
				Free->GetRerollCost() == 0 && Free->TryReroll() && Free->GetRerollCost() > 0 && !Free->TryReroll());
		}
		TestTrue("Takes a second Loyalty Card", Free->Grant(Card) == EScrapBuyResult::Bought);
		Free->OpenShop(4);
		Free->Bolts = 0;
		TestEqual("Two cards give two free rerolls", Free->GetFreeRerolls(), 2);
		TestTrue("Both work, and then they cost again", Free->TryReroll() && Free->TryReroll() && Free->GetRerollCost() > 0 && !Free->TryReroll());
	}
	{
		// A coupon makes what is already on the shelf cheaper too, locked or not.
		UScrapRun* Saver = NewRun(9);
		Saver->OpenShop(10);
		Saver->Offers.Reset();
		FScrapOffer Coupon;
		Coupon.Id = "CrumpledCoupon";
		Coupon.Price = 18;
		FScrapOffer Dear;
		Dear.Id = "TinSoldier";
		Dear.FullPrice = 200.f;
		Dear.Price = 200;
		Dear.bLocked = true;
		Saver->Offers = { Coupon, Dear };
		Saver->Bolts = 100;
		const float Off = UScrapBalance::Get().FindItem("CrumpledCoupon")->PerkAmount;
		TestTrue("Buys the coupon at the price shown", Saver->TryBuy(0) == EScrapBuyResult::Bought && Saver->Bolts == 82);
		TestEqual("The shelf is cheaper right away", Saver->Offers[1].Price, FMath::RoundToInt(200.f * (1.f - Off / 100.f)));
	}

	Run->StartRun(1);
	const float Plain = Run->GetDamageMultiplier();
	const float Rage = Get(Run, EScrapPerk::Rage), Steady = Get(Run, EScrapPerk::Steady);
	TestEqual("Healthy and moving: nothing extra", Run->GetDamageMultiplier(), Plain, 0.001f);
	Run->bStandingStill = true;
	TestEqual("Standing still hits harder", Run->GetDamageMultiplier(), Plain + Steady / 100.f, 0.001f);
	Run->HP = 1.f;
	TestEqual("Hurt hits harder still", Run->GetDamageMultiplier(), Plain + (Steady + Rage) / 100.f, 0.001f);

	Run->Level = 7;
	Run->PendingLevels = 2;
	const float Damage = Run->GetStat(EScrapStat::Damage);
	Run->SetLevel(30);
	TestTrue("The level cheat gives no upgrades", Run->Level == 30 && Run->PendingLevels == 2 && Run->GetStat(EScrapStat::Damage) == Damage);

	for (const FScrapItemDef& I : B.Items)
	{
		if (I.RoundMods.IsEmpty()) continue;
		Run->StartRun(1);
		FScrapOffer O;
		O.Id = I.Id;
		Run->Grant(O);
		const float Before = Run->GetOwnStat(I.RoundMods[0].Stat);
		Run->EndRound();
		TestEqual(I.DisplayName + TEXT(" grows every round"), Run->GetOwnStat(I.RoundMods[0].Stat), Before + I.RoundMods[0].Amount);
	}

	for (const FScrapEnemyDef& E : B.Enemies)
	{
		if (!E.Map.IsNone()) continue; // those stand in for these, see the map tests
		if (E.IsProp())
		{
			TestTrue("The data center is the one that is used", E.Id == B.DataCenterEnemy && E.Damage == 0.f);
			continue;
		}
		const bool bInRounds = B.Rounds.ContainsByPredicate([&E](const FScrapRoundDef& R) { return R.Boss == E.Id || R.Enemies.Contains(E.Id); });
		TestTrue(E.DisplayName + TEXT(" can be met"),
			bInRounds || E.bMiniBoss || B.DifficultyLevels.ContainsByPredicate([&E](const FScrapLevelDef& L) { return L.Boss == E.Id; }) ||
				E.Id == B.BanditEnemy ||
				B.DifficultyLevels.Last().Newcomers.ContainsByPredicate([&E](const FScrapNewcomer& N) { return N.Enemy == E.Id; }));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapMapTest, "Scrapheart.Maps.Rules", ScrapFlags)
bool FScrapMapTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (!TestEqual("Three maps", B.Maps.Num(), 3)) return false;
	TestTrue("The first map is the game as it was",
		B.Maps[0].Id == "Yard" && B.Maps[0].Swaps.IsEmpty() && B.Maps[0].Trap == EScrapTrap::None && B.Maps[0].Enemies.EnemyHP == 1.f &&
			B.Maps[0].EventFromRound == 0);
	TestEqual("It keeps the old records", UScrapSave::LevelKey("Rust", "Yard"), FName("Rust"));
	TSet<FString> Names;
	for (const FScrapEnemyDef& E : B.Enemies)
		TestTrue(E.DisplayName + TEXT(" has a name of its own"), !Names.Contains(E.DisplayName) && (Names.Add(E.DisplayName), true));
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
			TestTrue(E.DisplayName + TEXT(" stands in for exactly one"),
				M.Swaps.FilterByPredicate([&E](const FScrapSwap& S) { return S.To == E.Id; }).Num() == 1);
			TestTrue(E.DisplayName + TEXT(" is described"), !E.Description.IsEmpty() && (E.Brain != EScrapBrain::Boss || !E.Outro.IsEmpty()));
			TestNotNull(E.DisplayName + TEXT(" has a picture"),
				LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Enemy_%s.T_Enemy_%s"), *E.Id.ToString(), *E.Id.ToString())));
		}
		TestTrue(M.DisplayName + TEXT(" has many different tricks"), Tricks.Num() >= 9 && Looks.Num() == 27);
		// Every part of every machine was made again.
		for (const TCHAR* Part : { TEXT("CrabBody"), TEXT("CrabLeg"), TEXT("Claw"), TEXT("MiteBody"), TEXT("MiteLeg"), TEXT("BruteBody"),
				 TEXT("BruteArm"), TEXT("BruteLeg"), TEXT("TurretBody"), TEXT("RamBody"), TEXT("Wheel"), TEXT("BombBody"), TEXT("DroneBody"),
				 TEXT("Rotor"), TEXT("MedicBody"), TEXT("MortarBody"), TEXT("MortarBarrel"), TEXT("NestBody"), TEXT("BossBody"), TEXT("BossJaw"),
				 TEXT("BossArm"), TEXT("BossTread"), TEXT("CaroBase"), TEXT("CaroTop"), TEXT("CaroHorse"), TEXT("DredgeBody"), TEXT("DredgeArm"),
				 TEXT("DredgeBucket"), TEXT("RexBody"), TEXT("RexHead"), TEXT("RexJaw"), TEXT("RexLeg"), TEXT("RexTail"), TEXT("LordBody"),
				 TEXT("LordHead"), TEXT("LordArm"), TEXT("LordLeg"), TEXT("LordCane"), TEXT("LordCase"), TEXT("MagnetBody"), TEXT("MagnetHead"),
				 TEXT("SawWheel"), TEXT("SawYoke"), TEXT("SirenBody"), TEXT("SirenLamp"), TEXT("BoilerBody"), TEXT("BoilerCrown"), TEXT("BanditBody"),
				 TEXT("SlinkerBody"), TEXT("RiotBody"), TEXT("RiotShield"), TEXT("OilerBody"), TEXT("LongshotBody"), TEXT("HatchBody"),
				 TEXT("PinballBody"), TEXT("DataCenterBody"), TEXT("WallPanel") })
			TestNotNull(M.Prefix + Part, ScrapModels::Load(*(M.Prefix + Part)));
		TestNotNull(M.DisplayName + TEXT(" has a postcard"),
			LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Map_%s.T_Map_%s"), *M.Id.ToString(), *M.Id.ToString())));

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
					if (!From.IsNone())
					{
						++Own;
						if (From != M.Id) AddError(O.Id.ToString() + TEXT(" is sold on the wrong map"));
					}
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
		for (const FScrapOffer& O : Yard->Offers)
			if ((B.FindWeapon(O.Id) && !B.FindWeapon(O.Id)->Map.IsNone()) || (B.FindItem(O.Id) && !B.FindItem(O.Id)->Map.IsNone()))
				AddError(O.Id.ToString() + TEXT(" does not belong in the Scrapyard"));
	}

	UScrapSave* Save = NewObject<UScrapSave>();
	FScrapBestRun Win;
	Win.RunId = 1;
	Win.Character = "Pip";
	Win.bWon = true;
	Win.Round = 20;
	Save->RecordRun(EScrapMode::Rounds, false, Win, UScrapSave::LevelKey("Rust", "Hellforge"));
	TestTrue("Maps keep their own badges",
		Save->GetWins("Rust", "Pip") == 0 && Save->GetWins(UScrapSave::LevelKey("Rust", "Hellforge"), "Pip") == 1 && Save->Progress("Badges") == 1.0);
	TestTrue("A win counts for the difficulty and for the map",
		Save->Progress("WinsAt:Rust") == 1.0 && Save->Progress("WinsOn:Hellforge") == 1.0 && Save->Progress("WinsOn:Reactor") == 0.0 &&
			Save->Progress("MapsWon") == 1.0);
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
		TestTrue(
			B.Enemies[Type].DisplayName + TEXT(" has parting words"), !B.Enemies[Type].Outro.IsEmpty() && !B.Enemies[Type].Description.IsEmpty());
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
		for (const FScrapOffer& O : Run->Offers)
			if (const FScrapItemDef* I = B.FindItem(O.Id); I)
			{
				++Cards;
				Upgrades += I->bNeedsChicken;
				Chickens += I->Perk == EScrapPerk::Chicken;
			}
	}
	TestEqual("No chicken upgrades without a chicken", Upgrades, 0);
	TestTrue("A chicken can turn up, but rarely", Chickens > 0 && Chickens < Cards / 40);
	Run->StartRun(7, "Cooper");
	TestTrue("Cooper brings a chicken", Run->CharacterId == "Cooper" && Run->GetPerk(EScrapPerk::Chicken) == 1.f);
	for (int32 i = 0; i < 1500; ++i)
	{
		Run->OpenShop(12);
		for (const FScrapOffer& O : Run->Offers)
			if (const FScrapItemDef* I = B.FindItem(O.Id); I)
			{
				++CooperAll;
				CooperCards += I->bNeedsChicken;
			}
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

	Run->EarnBolts(50);
	Run->BeginRound(4);
	const float Health = Run->GetMaxHP(), XP = Run->XP;
	const int32 Bolts = Run->Bolts, Level = Run->Level, Waiting = Run->PendingLevels;
	Run->EarnBolts(120);
	for (int32 i = 0; i < 500; ++i) Run->AddKill(true);
	TestTrue("A round brings in bolts, levels and health", Run->Bolts > Bolts && Run->Level > Level && Run->GetMaxHP() > Health);
	Run->UndoRound();
	TestTrue("Playing it again takes the bolts and levels back",
		Run->Bolts == Bolts && Run->Level == Level && Run->PendingLevels == Waiting && Run->XP == XP);
	TestEqual("And the health from kills", Run->GetMaxHP(), Health, 0.01f);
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
	TestEqual("The crowd counts up to a limit", Run->GetDamageMultiplier(), Alone + 0.01f * UScrapRun::MostNearby * Run->GetPerk(EScrapPerk::Crowd),
		0.001f);
	{
		UScrapRun* Still = NewRun(22);
		Still->StartRun(22, "Soldier");
		for (const FScrapItemDef& I : B.Items)
			if (I.Perk == EScrapPerk::Momentum) TestTrue("Soldier is never offered " + I.DisplayName, Still->IsWasted(I));
		TestFalse("But damage while standing still suits him", Still->IsWasted(*B.FindItem("ParkingBrake")));
		Still->StartRun(22, "Pip");
		TestFalse("Pip can use Roller Bearings", Still->IsWasted(*B.FindItem("RollerBearings")));
	}
	{
		// Sievert glows already, so nothing offers him more of it. Someone else on the same map does see it.
		auto SeesGlow = [this](const char* Who)
		{
			UScrapRun* Shopper = NewRun(21);
			Shopper->StartRun(21, Who);
			Shopper->MapId = "Reactor";
			for (int32 i = 0; i < 600; ++i)
			{
				Shopper->OpenShop(1 + i % 20);
				if (Shopper->Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Id == "GlowStickDiet"; })) return true;
			}
			return false;
		};
		TestFalse("Sievert is never offered the Glow Stick Diet", SeesGlow("Sievert"));
		TestTrue("Pip is", SeesGlow("Pip"));
	}
	Run->StartRun(1, "Leo");
	TestTrue("Leo is here", Run->CharacterId == "Leo");
	TestEqual("Enemies hit Leo 25% softer", Hit(Run), 75);
	TestTrue("Leo deals less damage", Run->GetDamageMultiplier() < 0.9f);
	TestEqual("As much less as the card says", Run->GetDamageMultiplier(), 1.f + StartsWith(Run, EScrapStat::Damage) / 100.f, 0.001f);

	Run->StartRun(1);
	Run->AddStat(EScrapStat::EnemyDamage, -500.f);
	TestEqual("It never goes to nothing", Hit(Run), FMath::RoundToInt(100.f * B.EnemyDamageFloor));
	Run->StartRun(1);
	Run->AddStat(EScrapStat::EnemyDamage, 10.f);
	TestEqual("Some items make it worse", Hit(Run), 110);

	for (const FScrapItemDef& I : B.Items)
		if (!I.Picture.IsEmpty())
			TestNotNull(I.DisplayName + TEXT(" has its picture"),
				LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *I.Picture, *I.Picture)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapBuildTest, "Scrapheart.Run.BuildItems", ScrapFlags)
bool FScrapBuildTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	auto Give = [](UScrapRun* Run, FName Id)
	{
		FScrapOffer O;
		O.Id = Id;
		return Run->Grant(O);
	};
	UScrapRun* Run = NewRun();

	// The marks in the stats panel: less than winning builds have, about as much, or more.
	float Low = 0.f, High = 0.f;
	TestTrue("Max HP has a goal in round 10", Run->GetGoal(EScrapStat::MaxHP, 10, Low, High) && Low > 0.f && High > Low);
	TestEqual("Too little", UScrapRun::CompareGoal(Low - 1.f, Low, High), -1);
	TestEqual("About right", UScrapRun::CompareGoal((Low + High) / 2.f, Low, High), 0);
	TestEqual("More than enough", UScrapRun::CompareGoal(High + 1.f, Low, High), 1);
	const float Early = Low;
	TestTrue("It asks for more later", Run->GetGoal(EScrapStat::MaxHP, 20, Low, High) && Low > Early);
	TestFalse("Luck has none, as it depends on the build", Run->GetGoal(EScrapStat::Luck, 10, Low, High));
	TestFalse("There is none after the last round", Run->GetGoal(EScrapStat::MaxHP, 21, Low, High));

	// The stats panel shows stats without what is behind the point.
	TestEqual("7.9 shows as 7", UScrapRun::Shown(7.9f), 7);
	TestEqual("-2.5 shows as -2", UScrapRun::Shown(-2.5f), -2);
	TestEqual("A whole number stays", UScrapRun::Shown(0.1f * 30.f), 3);

	// Counting weapons: it follows what is held, also when a weapon is sold.
	Run->Weapons = { { "BigWrench", 1 }, { "Cleaver", 1 }, { "RivetGun", 1 } };
	float Before = Run->GetStat(EScrapStat::Melee);
	Give(Run, "Whetstone");
	const float Each = B.FindItem("Whetstone")->ForMods[0].Amount;
	TestEqual("Two hand weapons count twice", Run->GetStat(EScrapStat::Melee) - Before, Each * 2.f);
	Run->SellWeapon(1);
	TestEqual("Selling one takes its bonus away", Run->GetStat(EScrapStat::Melee) - Before, Each);

	// One stat from another: it grows as that stat grows, and never goes below nothing.
	Run->StartRun(1);
	Before = Run->GetStat(EScrapStat::Damage);
	Give(Run, "RammingSpeed");
	const FScrapItemDef& Ram = *B.FindItem("RammingSpeed");
	Run->AddStat(EScrapStat::Armor, 6.f - Run->GetStat(EScrapStat::Armor));
	TestEqual("Armor becomes damage", Run->GetStat(EScrapStat::Damage) - Before, FMath::FloorToFloat(6.f / Ram.FromPer) * Ram.FromMods[0].Amount);
	Run->AddStat(EScrapStat::Armor, -20.f);
	TestEqual("Bad armor takes nothing", Run->GetStat(EScrapStat::Damage), Before);
	{
		// There is a limit, and every card shows what a link would change before you buy.
		UScrapRun* Link = NewRun(6);
		Link->AddStat(EScrapStat::Armor, 500.f);
		const float Was = Link->GetStat(EScrapStat::Damage);
		const TArray<FScrapStatMod> Own = Link->GetLinked(Ram.Mods, &Ram);
		Give(Link, "RammingSpeed");
		TestEqual("A link has a limit", Link->GetStat(EScrapStat::Damage) - Was, Ram.FromMost * Ram.FromMods[0].Amount);
		TestTrue("Its own card shows the amount",
			Own.Num() == 1 && Own[0].Stat == EScrapStat::Damage && Own[0].Amount == Link->GetStat(EScrapStat::Damage) - Was);
		TestTrue("At the limit more armor changes nothing", Link->GetLinked({ { EScrapStat::Armor, 5.f } }).IsEmpty());
		Link->AddStat(EScrapStat::Armor, 5.f - Link->GetStat(EScrapStat::Armor));
		const TArray<FScrapStatMod> More = Link->GetLinked({ { EScrapStat::Armor, 3.f } });
		const float Now = Link->GetStat(EScrapStat::Damage);
		Link->AddStat(EScrapStat::Armor, 3.f);
		TestTrue("Below it the card shows exactly what you get",
			More.Num() == 1 && More[0].Amount == Link->GetStat(EScrapStat::Damage) - Now && More[0].Amount > 0.f);
		int32 Links = 0;
		for (const FScrapItemDef& I : B.Items)
			if (!I.FromMods.IsEmpty())
			{
				++Links;
				TestTrue(I.DisplayName + TEXT(" has a limit and says so"), I.FromMost > 0 && UScrapRun::DescribeItem(I).Contains(TEXT("(Max ")));
			}
		TestTrue("All of them are checked", Links >= 8);
	}

	int32 Builds = 0;
	{
		UScrapRun* Holder = NewRun(3);
		Holder->Weapons = { { "ArcWelder", 1 }, { "FlameVent", 1 }, { "RivetGun", 1 } };
		const FScrapWeaponDef& Rivet = *B.FindWeapon("RivetGun");
		const float Hit = Holder->GetWeaponDamage(Rivet, 1), Rate = Holder->GetWeaponRate(Rivet);
		Holder->AddStat(EScrapStat::Damage, 50.f);
		Holder->AddStat(EScrapStat::AttackSpeed, 50.f);
		TestTrue("The numbers of a weapon you hold count your stats", Holder->GetWeaponDamage(Rivet, 1) > Hit && Holder->GetWeaponRate(Rivet) > Rate);
		const FScrapWeaponDef& Snips = *B.FindWeapon("Snips");
		Holder->AddStat(EScrapStat::Range, 40.f - Holder->GetStat(EScrapStat::Range));
		TestEqual("Range counts in full for guns", Holder->GetWeaponReach(Rivet), Rivet.Range * 1.4f, 0.1f);
		TestEqual("And half for hand weapons", Holder->GetWeaponReach(Snips), Snips.Range * 1.2f, 0.1f);
		const FScrapItemDef& SuitItem = *B.FindItem("HazmatSuit");
		const FString Suit = Holder->DescribeForMe(SuitItem);
		const TArray<FScrapStatMod> Worth = Holder->GetLinked(SuitItem.Mods, &SuitItem);
		TestTrue("Build items name the badge: " + Suit, Suit.Contains(TEXT("the Hazards badge")));
		for (const FScrapItemDef& I : B.Items)
		{
			if (!I.IsBuild()) continue;
			const TArray<FScrapStatMod> Shown = NewRun(8)->GetLinked(I.Mods, &I);
			for (const TArray<FScrapStatMod>* Own : { &I.ForMods, &I.FromMods })
				for (const FScrapStatMod& M : *Own)
					TestTrue(I.DisplayName + TEXT(" shows what it gives now, also when that is nothing"),
						Shown.ContainsByPredicate([&M](const FScrapStatMod& S) { return S.Stat == M.Stat; }));
		}
		TestTrue("And count what you hold",
			Worth.Num() == SuitItem.ForMods.Num() &&
				Worth.ContainsByPredicate(
					[&](const FScrapStatMod& M) { return M.Stat == SuitItem.ForMods[0].Stat && M.Amount == SuitItem.ForMods[0].Amount * 2.f; }));
	}
	for (const FScrapItemDef& I : B.Items)
		if (I.IsBuild())
		{
			++Builds;
			TestTrue(I.DisplayName + TEXT(" explains itself"), UScrapRun::DescribeItem(I).Contains(TEXT("for e")));
		}
	TestTrue("There are plenty of build items", Builds >= 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScrapPointsTest, "Scrapheart.Run.MeleeRangedFireEngineering", ScrapFlags)
bool FScrapPointsTest::RunTest(const FString&)
{
	const UScrapBalance& B = UScrapBalance::Get();
	for (const EScrapStat Stat : { EScrapStat::Melee, EScrapStat::Ranged, EScrapStat::Fire, EScrapStat::Engineering })
	{
		const FString Name = UScrapRun::StatName(Stat);
		int32 Users = 0;
		for (const FScrapWeaponDef& W : B.Weapons)
		{
			UScrapRun* Run = NewRun(2);
			Run->Weapons = { { W.Id, 1 } };
			const float Share = UScrapRun::WeaponShare(W, 1, Stat), Plain = Run->GetBaseHit(W, 1), Asked = Run->GetBaseHit(W, 1, Stat, 10.f);
			Run->AddStat(Stat, 10.f);
			const float Got = Run->GetBaseHit(W, 1);
			TestEqual(W.DisplayName + TEXT(" gets its share of ") + Name, Got - Plain, Share / 10.f, 0.01f);
			TestEqual("Asking first gives the same answer", Asked, Got, 0.01f);
			if (Share > 0.f)
			{
				++Users;
				TestTrue("A better tier uses more of it", UScrapRun::WeaponShare(W, 4, Stat) > Share && Run->UsesStat(Stat));
			}
			Run->AddStat(Stat, -500.f);
			TestTrue("And it never falls to nothing", Run->GetBaseHit(W, 1) > 0.f);
		}
		TestTrue(Name + FString::Printf(TEXT(" is used by several weapons (%d)"), Users), Users >= 7);
		for (int32 Tier = 1; Tier <= UScrapRun::MaxTier; ++Tier)
			TestTrue(Name + FString::Printf(TEXT(" can be bought at rarity %d"), Tier),
				B.Items.ContainsByPredicate([&](const FScrapItemDef& I)
			{
				return I.Tier == Tier && I.Map.IsNone() &&
					I.Mods.ContainsByPredicate([&](const FScrapStatMod& M) { return M.Stat == Stat && M.Amount > 0.f; }) ||
					(Stat == EScrapStat::Engineering && I.Tier == Tier && I.Map.IsNone() && UScrapRun::IsGadget(I.Perk));
			})); // turrets give nothing else
		TestTrue(Name + TEXT(" comes at level ups"), B.LevelUps.ContainsByPredicate([&](const FScrapStatMod& M) { return M.Stat == Stat; }));
	}
	for (const FScrapWeaponDef& W : B.Weapons)
	{
		TestTrue(W.DisplayName + TEXT(" uses at least one of them"), W.Shares.Num() > 0);
		TestTrue(W.DisplayName + TEXT(" uses the kind it is"), !W.IsMelee() || UScrapRun::WeaponShare(W, 1, EScrapStat::Melee) > 0.f);
	}

	// Turrets and mines grow with Engineering and nothing else.
	UScrapRun* Run = NewRun(2);
	const FScrapTurretDef& Gun = B.Turrets[static_cast<int32>(EScrapSentry::Gun)];
	const float Hit = Run->GetTurretHit(Gun), Mine = Run->GetMineHit();
	Run->AddStat(EScrapStat::Damage, 100.f);
	Run->AddStat(EScrapStat::AttackSpeed, 100.f);
	TestTrue("Damage does nothing for turrets and mines", Run->GetTurretHit(Gun) == Hit && Run->GetMineHit() == Mine);
	Run->AddStat(EScrapStat::Engineering, 10.f);
	TestEqual("Engineering does", Run->GetTurretHit(Gun) - Hit, Gun.Share / 10.f, 0.01f);
	TestTrue("For mines too", Run->GetMineHit() > Mine);

	// Level ups show more of what you can use.
	int32 Seen[2] = {};
	UScrapRun* Brawler = NewRun(8);
	Brawler->Weapons = { { "Sledge", 1 } };
	for (int32 i = 0; i < 2000; ++i)
	{
		Brawler->RollLevelChoices(false);
		for (const FScrapLevelChoice& C : Brawler->LevelChoices)
		{
			Seen[0] += C.Mod.Stat == EScrapStat::Melee;
			Seen[1] += C.Mod.Stat == EScrapStat::Ranged;
		}
	}
	TestTrue(
		FString::Printf(TEXT("A brawler is offered Melee more than Ranged (%d and %d)"), Seen[0], Seen[1]), Seen[0] > Seen[1] * 2 && Seen[1] > 0);

	// A mix pays off only when it is one.
	const FScrapItemDef& Odd = *B.Items.FindByPredicate([](const FScrapItemDef& I) { return I.Perk == EScrapPerk::Mixed; });
	UScrapRun* Mix = NewRun(2);
	Mix->Weapons = { { "RivetGun", 1 }, { "RivetGun", 1 }, { "Cleaver", 1 } };
	const float Alone = Mix->GetDamageMultiplier();
	FScrapOffer O;
	O.Id = Odd.Id;
	Mix->Grant(O);
	TestEqual("One melee weapon is not enough", Mix->GetDamageMultiplier(), Alone, 0.001f);
	Mix->Weapons.Add({ "Cleaver", 1 });
	TestEqual("Two of each are", Mix->GetDamageMultiplier(), Alone + Odd.PerkAmount / 100.f, 0.001f);

	// Some items cost you something, but not most of them: 30 to 50%.
	int32 Bad = 0;
	for (const FScrapItemDef& I : B.Items)
		Bad += I.Perk == EScrapPerk::StartHurt ||
			I.Mods.ContainsByPredicate([](const FScrapStatMod& M) { return !UScrapRun::IsGood(M.Stat, M.Amount); }) ||
			I.FromMods.ContainsByPredicate([](const FScrapStatMod& M) { return !UScrapRun::IsGood(M.Stat, M.Amount); }) ||
			I.ForMods.ContainsByPredicate([](const FScrapStatMod& M) { return !UScrapRun::IsGood(M.Stat, M.Amount); }) ||
			I.RoundMods.ContainsByPredicate([](const FScrapStatMod& M) { return !UScrapRun::IsGood(M.Stat, M.Amount); });
	TestTrue(FString::Printf(TEXT("30 to 50%% of all items have a drawback (%d of %d)"), Bad, B.Items.Num()),
		Bad > B.Items.Num() * 0.3f && Bad < B.Items.Num() * 0.5f);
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
		TestTrue("It is an item that may be owned", I && !I->bNeedsChicken);
		Rare[i / 200] += I->Tier >= 3;
		const int32 Bolts = Run->Bolts, Value = Run->GetRecycleValue();
		TestTrue("Recycling pays less than the shop asks",
			Value > 0 && Value < I->Price * 2 && Run->TakeLoot(false) && Run->Bolts == Bolts + Value && Run->PendingBoxes == 0 &&
				Run->Items.IsEmpty());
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
		for (const FScrapItemDef& I : B.Items)
			if (I.Tier == Tier)
			{
				Sum += I.Price;
				++Many;
			}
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
	Win.RunId = 1;
	Win.Character = "Pip";
	Win.bWon = true;
	Win.Round = 20;
	Save->RecordRun(EScrapMode::Rounds, true, Win, "Rust");
	TestTrue("A win gives that badge and no other",
		Save->GetWins("Rust", "Pip") == 1 && Save->GetWins("Normal", "Pip") == 0 && Save->Progress("Badges") == 1.0);
	TestTrue("And its achievement", Save->CheckAchievements().Contains("WinRust"));

	// A key with a typing mistake would never complete, so every key must be one the game counts.
	static const TCHAR* const Counted[] = { TEXT("Kills"), TEXT("Rounds"), TEXT("Wins"), TEXT("Badges"), TEXT("Clankers"), TEXT("BossOutlasted"),
		TEXT("BossClean"), TEXT("MiniBosses"), TEXT("Elites"), TEXT("Bandits"), TEXT("CleanRounds"), TEXT("CloseShaves"), TEXT("WinMelee"),
		TEXT("WinFewWeapons"), TEXT("WinNoSpecial"), TEXT("WinNoRerolls"), TEXT("WinFirstPerson"), TEXT("WinOverhead"), TEXT("BestWeapons"),
		TEXT("BestTier"), TEXT("BestSet"), TEXT("BestBoltsHeld"), TEXT("BoltsEarned"), TEXT("BestLevel"), TEXT("BestHit"), TEXT("BestEndless"),
		TEXT("BestNever"), TEXT("ChickenKills"), TEXT("BestChickens"), TEXT("Found:Items"), TEXT("Found:Weapons"), TEXT("Specials"), TEXT("Deaths"),
		TEXT("Metres"), TEXT("DataCenters"), TEXT("Boxes") };
	const int32 Items = B.Items.Num();
	for (const FScrapAchievementDef& A : B.Achievements)
	{
		const FString Key = A.Key.ToString();
		bool bKnown = false;
		for (const TCHAR* C : Counted) bKnown |= Key == C;
		if (Key.StartsWith(TEXT("Item:"))) bKnown = B.FindItem(FName(Key.RightChop(5))) != nullptr;
		if (Key.StartsWith(TEXT("Kill:"))) bKnown = B.FindEnemyIndex(FName(Key.RightChop(5))) != INDEX_NONE;
		if (Key.StartsWith(TEXT("WinsAt:")))
			bKnown = B.DifficultyLevels.ContainsByPredicate([&Key](const FScrapLevelDef& L) { return L.Id.ToString() == Key.RightChop(7); });
		if (Key.StartsWith(TEXT("WinsOn:")))
			bKnown = B.Maps.ContainsByPredicate([&Key](const FScrapMapDef& M) { return M.Id.ToString() == Key.RightChop(7); });
		bKnown |= Key == TEXT("MapsWon");
		TestTrue(A.DisplayName + TEXT(" counts something real"), bKnown);
		const float Most = Key == TEXT("Found:Items") ? Items
			: Key == TEXT("Found:Weapons")			  ? B.Weapons.Num()
			: Key == TEXT("Clankers")				  ? B.Characters.Num()
			: Key == TEXT("MapsWon")				  ? B.Maps.Num()
			: Key == TEXT("Badges")					  ? B.Characters.Num() * B.DifficultyLevels.Num() * B.Maps.Num()
													  : MAX_flt;
		TestTrue(A.DisplayName + TEXT(" can be reached"), A.Target <= Most);
		TestNotNull(A.DisplayName + TEXT(" has a picture"),
			LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *A.Picture, *A.Picture)));
	}
	for (const FScrapLevelDef& L : B.DifficultyLevels)
		TestNotNull(L.DisplayName + TEXT(" has a badge"),
			LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_Badge_%s.T_Badge_%s"), *L.Id.ToString(), *L.Id.ToString())));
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
		TestTrue(FString::Printf(TEXT("Model %s has a sensible size"), Name),
			Mesh->GetBounds().SphereRadius > 3.f && Mesh->GetBounds().SphereRadius < 600.f);
	}
	for (const TCHAR* Name : { TEXT("WallPanel"), TEXT("LampTower"), TEXT("Heap"), TEXT("Container"), TEXT("Car"), TEXT("Bale"), TEXT("Tyres"),
			 TEXT("Barrel"), TEXT("Crane"), TEXT("Smokestack") })
		TestNotNull(FString::Printf(TEXT("Model %s exists"), Name), ScrapModels::Load(Name));

	auto Picture = [this](const FString& Name)
	{ TestNotNull(TEXT("Picture ") + Name, LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Pictures/T_%s.T_%s"), *Name, *Name))); };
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
