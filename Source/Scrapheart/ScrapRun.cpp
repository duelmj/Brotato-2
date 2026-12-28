#include "ScrapRun.h"
#include "ScrapBalance.h"

void UScrapRun::StartRun(int32 Seed)
{
	const UScrapBalance& B = UScrapBalance::Get();
	Rng.Initialize(Seed);
	for (float& S : Stats) S = 0.f;
	Stats[static_cast<int32>(EScrapStat::MaxHP)] = B.BaseMaxHP;
	HP = GetMaxHP();
	Bolts = B.StartingBolts;
	Kills = 0;
	BoltsEarned = 0;
	DamageDealt = 0.f;
	Weapons = { B.StartingWeapon };
	Items.Reset();
	Offers.Reset();
	InvulnerableUntil = -1.f;
	ShopRound = 1;
	RerollsThisShop = 0;
}

void UScrapRun::AddStat(EScrapStat Stat, float Amount)
{
	const float OldMax = GetMaxHP();
	Stats[static_cast<int32>(Stat)] += Amount;
	if (Stat == EScrapStat::MaxHP)
	{
		// Gaining max HP also heals that much; losing it never kills.
		HP = FMath::Clamp(HP + FMath::Max(0.f, GetMaxHP() - OldMax), 1.f, GetMaxHP());
	}
}

float UScrapRun::GetMaxHP() const { return FMath::Max(1.f, GetStat(EScrapStat::MaxHP)); }
float UScrapRun::GetMoveSpeed() const { return UScrapBalance::Get().BaseMoveSpeed * FMath::Clamp(1.f + GetStat(EScrapStat::Speed) / 100.f, 0.4f, 2.5f); }
float UScrapRun::GetPickupRadius() const { return UScrapBalance::Get().PickupRadius * FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Magnet) / 100.f); }
float UScrapRun::GetDamageMultiplier() const { return FMath::Max(0.1f, 1.f + GetStat(EScrapStat::Damage) / 100.f); }
float UScrapRun::GetRangeMultiplier() const { return FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Range) / 100.f); }

float UScrapRun::GetCooldownMultiplier() const
{
	return 1.f / FMath::Max(0.25f, 1.f + GetStat(EScrapStat::AttackSpeed) / 100.f);
}

float UScrapRun::GetDamageTakenMultiplier() const
{
	const float Half = FMath::Max(1.f, UScrapBalance::Get().ArmorHalfPoint);
	const float Armor = GetStat(EScrapStat::Armor);
	// Positive armor shrinks damage towards zero; negative armor grows it towards double.
	return Armor >= 0.f ? Half / (Half + Armor) : 2.f - Half / (Half - Armor);
}

EScrapHitResult UScrapRun::TakeHit(float RawDamage, float Now, float* OutDamage)
{
	if (HP <= 0.f || Now < InvulnerableUntil) return EScrapHitResult::Ignored;

	const UScrapBalance& B = UScrapBalance::Get();
	InvulnerableUntil = Now + B.InvulnerableSeconds;
	if (Rng.FRand() * 100.f < FMath::Min(GetStat(EScrapStat::Dodge), B.MaxDodge)) return EScrapHitResult::Dodged;

	const float Damage = FMath::Max(1.f, FMath::RoundToFloat(RawDamage * GetDamageTakenMultiplier()));
	if (OutDamage) *OutDamage = Damage;
	HP = FMath::Max(0.f, HP - Damage);
	return HP <= 0.f ? EScrapHitResult::Killed : EScrapHitResult::Hurt;
}

void UScrapRun::Heal(float Amount)
{
	if (HP > 0.f) HP = FMath::Min(GetMaxHP(), HP + FMath::Max(0.f, Amount));
}

void UScrapRun::TickRegen(float DeltaSeconds)
{
	Heal(FMath::Max(0.f, GetStat(EScrapStat::Regen)) * DeltaSeconds / 10.f);
}

void UScrapRun::OnHitLanded()
{
	if (Rng.FRand() * 100.f < GetStat(EScrapStat::LifeSteal)) Heal(1.f);
}

int32 UScrapRun::ScalePrice(int32 Base) const
{
	return FMath::Max(1, FMath::RoundToInt(Base * (1.f + UScrapBalance::Get().PriceGrowthPerRound * (ShopRound - 1))));
}

void UScrapRun::OpenShop(int32 Round)
{
	ShopRound = FMath::Max(1, Round);
	RerollsThisShop = 0;
	RollOffers();
}

int32 UScrapRun::GetRerollCost() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	return B.RerollBaseCost + B.RerollCostStep * RerollsThisShop + (ShopRound - 1);
}

bool UScrapRun::TryReroll()
{
	const int32 Cost = GetRerollCost();
	if (Bolts < Cost) return false;
	Bolts -= Cost;
	++RerollsThisShop;
	RollOffers();
	return true;
}

void UScrapRun::RollOffers()
{
	const UScrapBalance& B = UScrapBalance::Get();
	Offers.Reset();
	TArray<FName> Used;
	for (int32 Slot = 0; Slot < B.ShopSlots; ++Slot)
	{
		FScrapOffer Offer;
		const float Roll = Rng.FRand();
		if (Roll < B.ShopWeaponChance && !B.Weapons.IsEmpty())
		{
			const FScrapWeaponDef& W = B.Weapons[Rng.RandHelper(B.Weapons.Num())];
			Offer.Kind = EScrapOfferKind::Weapon;
			Offer.Id = W.Id;
			Offer.Price = ScalePrice(W.Price);
		}
		else
		{
			const bool bUpgrade = Roll < B.ShopWeaponChance + B.ShopUpgradeChance;
			TArray<const FScrapItemDef*> Pool;
			for (const FScrapItemDef& I : B.Items)
				if (I.bUpgrade == bUpgrade && !Used.Contains(I.Id)) Pool.Add(&I);
			if (Pool.IsEmpty()) continue;
			const FScrapItemDef& I = *Pool[Rng.RandHelper(Pool.Num())];
			Used.Add(I.Id);
			Offer.Kind = bUpgrade ? EScrapOfferKind::Upgrade : EScrapOfferKind::Item;
			Offer.Id = I.Id;
			Offer.Price = ScalePrice(I.Price);
		}
		Offers.Add(Offer);
	}
}

EScrapBuyResult UScrapRun::TryBuy(int32 OfferIndex)
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (!Offers.IsValidIndex(OfferIndex) || Offers[OfferIndex].bSold) return EScrapBuyResult::Unavailable;
	FScrapOffer& Offer = Offers[OfferIndex];
	if (Bolts < Offer.Price) return EScrapBuyResult::NotEnoughBolts;

	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		if (Weapons.Num() >= B.MaxWeapons) return EScrapBuyResult::WeaponsFull;
		Weapons.Add(Offer.Id);
	}
	else
	{
		const FScrapItemDef* Item = B.FindItem(Offer.Id);
		if (!Item) return EScrapBuyResult::Unavailable;
		for (const FScrapStatMod& M : Item->Mods) AddStat(M.Stat, M.Amount);
		Items.FindOrAdd(Offer.Id)++;
	}
	Bolts -= Offer.Price;
	Offer.bSold = true;
	return EScrapBuyResult::Bought;
}

int32 UScrapRun::GetSellValue(int32 WeaponIndex) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapWeaponDef* W = Weapons.IsValidIndex(WeaponIndex) ? B.FindWeapon(Weapons[WeaponIndex]) : nullptr;
	return W ? FMath::Max(1, FMath::FloorToInt(W->Price * B.WeaponSellFraction)) : 0;
}

bool UScrapRun::SellWeapon(int32 WeaponIndex)
{
	// The last weapon cannot be sold, or the run would be unwinnable.
	if (!Weapons.IsValidIndex(WeaponIndex) || Weapons.Num() <= 1) return false;
	Bolts += GetSellValue(WeaponIndex);
	Weapons.RemoveAt(WeaponIndex);
	return true;
}

FString UScrapRun::StatName(EScrapStat Stat)
{
	switch (Stat)
	{
	case EScrapStat::MaxHP: return TEXT("Max HP");
	case EScrapStat::Regen: return TEXT("HP per 10 sec");
	case EScrapStat::LifeSteal: return TEXT("% Life Steal");
	case EScrapStat::Damage: return TEXT("% Damage");
	case EScrapStat::AttackSpeed: return TEXT("% Attack Speed");
	case EScrapStat::CritChance: return TEXT("% Crit Chance");
	case EScrapStat::Range: return TEXT("% Range");
	case EScrapStat::Armor: return TEXT("Armor");
	case EScrapStat::Dodge: return TEXT("% Dodge");
	case EScrapStat::Speed: return TEXT("% Speed");
	case EScrapStat::Magnet: return TEXT("% Pickup Range");
	default: return TEXT("?");
	}
}

FString UScrapRun::DescribeMods(const TArray<FScrapStatMod>& Mods)
{
	FString Out;
	for (const FScrapStatMod& M : Mods)
	{
		const FString Name = StatName(M.Stat);
		Out += FString::Printf(TEXT("%s%+d%s%s"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), FMath::RoundToInt(M.Amount),
			Name.StartsWith(TEXT("%")) ? TEXT("") : TEXT(" "), *Name);
	}
	return Out;
}
