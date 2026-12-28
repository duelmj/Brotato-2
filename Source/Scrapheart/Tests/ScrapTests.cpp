#include "Misc/AutomationTest.h"
#include "ScrapBalance.h"
#include "ScrapRun.h"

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
		for (int32 i = 0; i < Run->Offers.Num(); ++i)
		{
			const FScrapOffer Offer = Run->Offers[i];
			const int32 Before = Run->Bolts, Guns = Run->Weapons.Num();
			TArray<float> Expected;
			for (int32 S = 0; S < static_cast<int32>(EScrapStat::Count); ++S) Expected.Add(Run->GetStat(static_cast<EScrapStat>(S)));
			if (const FScrapItemDef* Def = B.FindItem(Offer.Id))
				for (const FScrapStatMod& M : Def->Mods) Expected[static_cast<int32>(M.Stat)] += M.Amount;

			const EScrapBuyResult Result = Run->TryBuy(i);
			if (Offer.Kind == EScrapOfferKind::Weapon && Guns >= B.MaxWeapons)
			{
				TestEqual("Full weapon slots refuse", Result, EScrapBuyResult::WeaponsFull);
				TestEqual("A refusal is free", Run->Bolts, Before);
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
	TestTrue("Shop sells weapons", Weapons > 0);
	TestTrue("Shop sells upgrades", Upgrades > 0);
	TestTrue("Shop sells items", Items > 0);

	while (Run->Weapons.Num() > 1) TestTrue("Extra weapons can be sold", Run->SellWeapon(0));
	TestFalse("The last weapon cannot be sold", Run->SellWeapon(0));
	return true;
}

#endif
