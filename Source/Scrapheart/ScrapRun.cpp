#include "ScrapRun.h"
#include "ScrapBalance.h"

namespace { constexpr int32 MaxLeechPerSecond = 4; }

void UScrapRun::StartRun(int32 Seed, FName InCharacterId)
{
	const UScrapBalance& B = UScrapBalance::Get();
	Rng.Initialize(Seed);
	CharacterId = B.FindCharacter(InCharacterId) || B.Characters.IsEmpty() ? InCharacterId : B.Characters[0].Id;
	const FScrapCharacterDef& C = GetCharacter();

	for (float& S : Stats) S = 0.f;
	Stats[static_cast<int32>(EScrapStat::MaxHP)] = B.BaseMaxHP;
	for (const FScrapStatMod& M : C.Mods) Stats[static_cast<int32>(M.Stat)] += M.Amount;
	HP = GetMaxHP();
	Bolts = C.StartingBolts;
	Kills = 0;
	Level = PendingLevels = 0;
	XP = 0.f;
	LevelChoices.Reset();
	BoltsEarned = 0;
	DamageDealt = 0.f;
	Weapons = { { C.StartingWeapon, 1 } };
	Items.Reset();
	Offers.Reset();
	Special = NAME_None;
	BeginRound(1);
	InvulnerableUntil = -1.f;
	LeechWindow = -1.f;
	LeechCount = 0;
	ShopRound = 1;
	RerollsThisShop = 0;
}

const FScrapCharacterDef& UScrapRun::GetCharacter() const
{
	static const FScrapCharacterDef Nobody;
	const FScrapCharacterDef* C = UScrapBalance::Get().FindCharacter(CharacterId);
	return C ? *C : Nobody;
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
float UScrapRun::GetMoveSpeed() const
{
	const float Boost = IsSpecialActive(EScrapSpecial::Speed) ? 1.f + GetSpecial()->Power / 100.f : 1.f;
	return UScrapBalance::Get().BaseMoveSpeed * FMath::Clamp(1.f + GetStat(EScrapStat::Speed) / 100.f, 0.4f, 1.9f) * Boost;
}
float UScrapRun::GetPickupRadius() const { return UScrapBalance::Get().PickupRadius * FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Magnet) / 100.f); }
float UScrapRun::GetDamageMultiplier() const { return FMath::Max(0.1f, 1.f + GetStat(EScrapStat::Damage) / 100.f); }
float UScrapRun::GetRangeMultiplier() const { return FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Range) / 100.f); }

float UScrapRun::GetCooldownMultiplier() const
{
	const float Boost = IsSpecialActive(EScrapSpecial::Overclock) ? 1.f + GetSpecial()->Power / 100.f : 1.f;
	return 1.f / (FMath::Max(0.25f, 1.f + GetStat(EScrapStat::AttackSpeed) / 100.f) * Boost);
}

float UScrapRun::GetXPNeeded() const { return FMath::Square(Level + 1 + UScrapBalance::Get().LevelBase); }

bool UScrapRun::AddKill(bool bElite)
{
	++Kills;
	XP += bElite ? UScrapBalance::Get().EliteXP : 1.f;
	bool bUp = false;
	while (XP >= GetXPNeeded())
	{
		XP -= GetXPNeeded();
		++Level;
		++PendingLevels;
		bUp = true;
	}
	return bUp;
}

void UScrapRun::RollLevelChoices(bool bEndless)
{
	TArray<FScrapStatMod> Pool = UScrapBalance::Get().LevelUps;
	// Bolts are worthless once there are no more shops.
	if (bEndless) Pool.RemoveAll([](const FScrapStatMod& M) { return M.Stat == EScrapStat::Salvage || M.Stat == EScrapStat::Magnet; });
	LevelChoices.Reset();
	while (LevelChoices.Num() < 3 && !Pool.IsEmpty())
	{
		const int32 Pick = Rng.RandHelper(Pool.Num());
		FScrapLevelChoice C;
		C.Mod = Pool[Pick];
		C.Tier = RollTier();
		C.Mod.Amount = FMath::Max(1.f, FMath::RoundToFloat(C.Mod.Amount * UScrapBalance::ForTier(UScrapBalance::Get().UpgradeTierScale, C.Tier)));
		LevelChoices.Add(C);
		Pool.RemoveAt(Pick);
	}
}

bool UScrapRun::PickLevelChoice(int32 Index)
{
	if (PendingLevels <= 0 || !LevelChoices.IsValidIndex(Index)) return false;
	AddStat(LevelChoices[Index].Mod.Stat, LevelChoices[Index].Mod.Amount);
	--PendingLevels;
	LevelChoices.Reset();
	return true;
}

FString UScrapRun::FormatTime(float Seconds)
{
	const int32 S = FMath::FloorToInt(FMath::Max(0.f, Seconds));
	return S >= 3600 ? FString::Printf(TEXT("%d:%02d:%02d"), S / 3600, S / 60 % 60, S % 60) : FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
}

const FScrapSpecialDef* UScrapRun::GetSpecial() const { return Special.IsNone() ? nullptr : UScrapBalance::Get().FindSpecial(Special); }

void UScrapRun::BeginRound(int32 Round)
{
	FightRound = Round;
	Charge = 0.f;
	SpecialLeft = 0.f;
}

float UScrapRun::GetChargeNeeded() const
{
	const TArray<FScrapRoundDef>& Rounds = UScrapBalance::Get().Rounds;
	const FScrapSpecialDef* S = GetSpecial();
	if (Rounds.IsEmpty()) return 1.f;
	// Past the last round it follows the enemies, starting from the last normal round.
	const float Base = FightRound > Rounds.Num() && Rounds.Num() > 1 ? Rounds[Rounds.Num() - 2].SpecialDamage * FMath::Pow(1.12f, static_cast<float>(FightRound - Rounds.Num())) : Rounds[FMath::Clamp(FightRound, 1, Rounds.Num()) - 1].SpecialDamage;
	return FMath::Max(1.f, Base * (S ? S->ChargeScale : 1.f));
}

float UScrapRun::GetChargePart() const { return FMath::Clamp(Charge / GetChargeNeeded(), 0.f, 1.f); }

bool UScrapRun::ChargeSpecial(float Damage)
{
	if (Special.IsNone() || IsSpecialReady()) return false;
	Charge += FMath::Max(0.f, Damage);
	return IsSpecialReady();
}

bool UScrapRun::UseSpecial()
{
	const FScrapSpecialDef* S = GetSpecial();
	if (!S || !IsSpecialReady()) return false;
	Charge = 0.f;
	SpecialLeft = S->Duration;
	return true;
}

bool UScrapRun::IsSpecialActive(EScrapSpecial Kind) const
{
	if (SpecialLeft <= 0.f) return false;
	const FScrapSpecialDef* S = GetSpecial();
	return S && S->Kind == Kind;
}

float UScrapRun::GetDamageTakenMultiplier() const
{
	const float Half = FMath::Max(1.f, UScrapBalance::Get().ArmorHalfPoint);
	const float Armor = GetStat(EScrapStat::Armor);
	// Positive armor shrinks damage towards zero; negative armor grows it towards double.
	return Armor >= 0.f ? Half / (Half + Armor) : 2.f - Half / (Half - Armor);
}

int32 UScrapRun::GetMaxWeapons() const
{
	const int32 Own = GetCharacter().MaxWeapons;
	return Own > 0 ? Own : UScrapBalance::Get().MaxWeapons;
}

float UScrapRun::WeaponDamage(const FScrapWeaponDef& W, int32 Tier) { return W.Damage * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierDamage, Tier); }
float UScrapRun::UpgradeScale(const FScrapItemDef& Item, int32 Tier) { return Item.bUpgrade ? UScrapBalance::ForTier(UScrapBalance::Get().UpgradeTierScale, Tier) : 1.f; }

EScrapHitResult UScrapRun::TakeHit(float RawDamage, float Now, float* OutDamage)
{
	if (HP <= 0.f || Now < InvulnerableUntil || IsSpecialActive(EScrapSpecial::Shield)) return EScrapHitResult::Ignored;

	const UScrapBalance& B = UScrapBalance::Get();
	InvulnerableUntil = Now + B.InvulnerableSeconds;
	if (Rng.FRand() * 100.f < FMath::Min(GetStat(EScrapStat::Dodge), B.MaxDodge)) return EScrapHitResult::Dodged;

	const float Damage = FMath::Max(1.f, FMath::RoundToFloat(RawDamage * GetDamageTakenMultiplier()));
	if (OutDamage) *OutDamage = Damage;
	HP = FMath::Max(0.f, HP - Damage);
	if (HP > 0.f) return EScrapHitResult::Hurt;
	if (GetStat(EScrapStat::ExtraLives) >= 1.f)
	{
		AddStat(EScrapStat::ExtraLives, -1.f);
		HP = FMath::CeilToFloat(GetMaxHP() * 0.5f);
		InvulnerableUntil = Now + 2.f;
		return EScrapHitResult::Revived;
	}
	return EScrapHitResult::Killed;
}

void UScrapRun::Heal(float Amount)
{
	if (HP > 0.f) HP = FMath::Min(GetMaxHP(), HP + FMath::Max(0.f, Amount));
}

void UScrapRun::TickRegen(float DeltaSeconds)
{
	Heal(FMath::Max(0.f, GetStat(EScrapStat::Regen)) * DeltaSeconds / 10.f);
}

void UScrapRun::OnHitLanded(float Now)
{
	if (Rng.FRand() * 100.f >= GetStat(EScrapStat::LifeSteal)) return;
	if (Now > LeechWindow + 1.f || Now < LeechWindow) { LeechWindow = Now; LeechCount = 0; }
	if (LeechCount++ < MaxLeechPerSecond) Heal(1.f);
}

void UScrapRun::EarnBolts(int32 Amount)
{
	Bolts += Amount;
	BoltsEarned += Amount;
}

int32 UScrapRun::EndRound()
{
	const int32 Paid = FMath::Max(0, FMath::RoundToInt(GetStat(EScrapStat::Salvage)));
	EarnBolts(Paid);
	return Paid;
}

int32 UScrapRun::ScalePrice(float Base) const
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

float UScrapRun::GetTierChance(int32 Tier) const
{
	const TArray<FScrapTierChance>& Chances = UScrapBalance::Get().TierChances;
	if (Tier <= 1) return 1.f;
	if (!Chances.IsValidIndex(Tier - 2)) return 0.f;
	const FScrapTierChance& C = Chances[Tier - 2];
	if (ShopRound < C.StartRound) return 0.f;
	const float Luck = FMath::Max(0.f, 1.f + GetStat(EScrapStat::Luck) / 100.f);
	return FMath::Min(C.Max, C.PerRound * (ShopRound - C.StartRound + 1) * Luck);
}

int32 UScrapRun::RollTier()
{
	const float Roll = Rng.FRand();
	for (int32 Tier = MaxTier; Tier > 1; --Tier)
		if (Roll < GetTierChance(Tier)) return Tier;
	return 1;
}

void UScrapRun::RollOffers()
{
	const UScrapBalance& B = UScrapBalance::Get();
	TArray<FScrapOffer> Kept = Offers.FilterByPredicate([this](const FScrapOffer& O) { return O.bLocked && !O.bSold && (O.Kind != EScrapOfferKind::Special || Special.IsNone()); });
	Offers = MoveTemp(Kept);

	auto IsOffered = [this](FName Id) { return Offers.ContainsByPredicate([Id](const FScrapOffer& O) { return O.Id == Id; }); };
	for (int32 Guard = 0; Offers.Num() < B.ShopSlots && Guard < 100; ++Guard)
	{
		FScrapOffer Offer;
		// One special a run, and never two on the same shelf.
		if (Special.IsNone() && ShopRound >= B.ShopSpecialMinRound && !B.Specials.IsEmpty() && !Offers.ContainsByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Special; }) && Rng.FRand() < B.ShopSpecialChance)
		{
			const FScrapSpecialDef& S = B.Specials[Rng.RandHelper(B.Specials.Num())];
			Offer.Kind = EScrapOfferKind::Special;
			Offer.Id = S.Id;
			Offer.Price = ScalePrice(S.Price);
			Offers.Add(Offer);
			continue;
		}
		Offer.Tier = RollTier();
		const float Roll = Rng.FRand();
		if (Roll < B.ShopWeaponChance)
		{
			// Lean towards weapons already owned, so sets can be combined.
			FName Id;
			if (Rng.FRand() < 0.35f && !Weapons.IsEmpty()) Id = Weapons[Rng.RandHelper(Weapons.Num())].Id;
			else
			{
				TArray<FName> Pool;
				for (const FScrapWeaponDef& W : B.Weapons) if (W.MinRound <= ShopRound) Pool.Add(W.Id);
				if (Pool.IsEmpty()) continue;
				Id = Pool[Rng.RandHelper(Pool.Num())];
			}
			const FScrapWeaponDef* W = B.FindWeapon(Id);
			if (!W) continue;
			Offer.Kind = EScrapOfferKind::Weapon;
			Offer.Id = Id;
			Offer.Price = ScalePrice(W->Price * UScrapBalance::ForTier(B.WeaponTierPrice, Offer.Tier));
		}
		else
		{
			const bool bUpgrade = Roll < B.ShopWeaponChance + B.ShopUpgradeChance;
			TArray<const FScrapItemDef*> Pool;
			for (const FScrapItemDef& I : B.Items)
			{
				if (I.bUpgrade != bUpgrade || IsOffered(I.Id)) continue;
				if (!bUpgrade && I.Tier != Offer.Tier) continue;
				if (I.MaxOwned > 0 && Items.FindRef(I.Id) >= I.MaxOwned) continue;
				Pool.Add(&I);
			}
			if (Pool.IsEmpty()) continue;
			// Lucky items tilt the odds towards the stat they like.
			float Total = 0.f;
			for (const FScrapItemDef* P : Pool) Total += CardWeight(*P);
			float Pick = Rng.FRand() * Total;
			int32 Chosen = 0;
			while (Chosen < Pool.Num() - 1 && (Pick -= CardWeight(*Pool[Chosen])) > 0.f) ++Chosen;
			const FScrapItemDef& I = *Pool[Chosen];
			Offer.Kind = bUpgrade ? EScrapOfferKind::Upgrade : EScrapOfferKind::Item;
			Offer.Id = I.Id;
			Offer.Price = ScalePrice(I.Price * UpgradeScale(I, Offer.Tier));
		}
		Offers.Add(Offer);
	}
}

void UScrapRun::ToggleLock(int32 Index)
{
	if (Offers.IsValidIndex(Index) && !Offers[Index].bSold) Offers[Index].bLocked = !Offers[Index].bLocked;
}

int32 UScrapRun::FindPartner(const FScrapOwnedWeapon& Weapon, int32 Ignore) const
{
	for (int32 i = 0; i < Weapons.Num(); ++i)
		if (i != Ignore && Weapons[i] == Weapon) return i;
	return INDEX_NONE;
}

EScrapBuyResult UScrapRun::TryBuy(int32 OfferIndex)
{
	if (!Offers.IsValidIndex(OfferIndex) || Offers[OfferIndex].bSold) return EScrapBuyResult::Unavailable;
	FScrapOffer& Offer = Offers[OfferIndex];
	if (Bolts < Offer.Price) return EScrapBuyResult::NotEnoughBolts;
	const EScrapBuyResult Result = Grant(Offer);
	if (Result != EScrapBuyResult::Bought && Result != EScrapBuyResult::Combined) return Result;
	Bolts -= Offer.Price;
	Offer.bSold = true;
	Offer.bLocked = false;
	return Result;
}

EScrapBuyResult UScrapRun::Grant(const FScrapOffer& Offer, bool bForce)
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		if (!B.FindWeapon(Offer.Id)) return EScrapBuyResult::Unavailable;
		const FScrapOwnedWeapon New{ Offer.Id, Offer.Tier };
		if (Weapons.Num() < GetMaxWeapons()) { Weapons.Add(New); return EScrapBuyResult::Bought; }
		// No free slot, but a matching weapon can absorb it.
		const int32 Partner = New.Tier < MaxTier ? FindPartner(New, INDEX_NONE) : INDEX_NONE;
		if (Partner != INDEX_NONE) { ++Weapons[Partner].Tier; return EScrapBuyResult::Combined; }
		if (!bForce || Weapons.IsEmpty()) return EScrapBuyResult::WeaponsFull;
		int32 Weakest = 0;
		for (int32 i = 1; i < Weapons.Num(); ++i) if (Weapons[i].Tier < Weapons[Weakest].Tier) Weakest = i;
		// The new one goes last, so asking again swaps out a different one.
		Weapons.RemoveAt(Weakest);
		Weapons.Add(New);
		return EScrapBuyResult::Bought;
	}
	if (Offer.Kind == EScrapOfferKind::Special)
	{
		if ((!Special.IsNone() && !bForce) || !B.FindSpecial(Offer.Id)) return EScrapBuyResult::Unavailable;
		Special = Offer.Id;
		Charge = SpecialLeft = 0.f;
		return EScrapBuyResult::Bought;
	}
	const FScrapItemDef* Item = B.FindItem(Offer.Id);
	if (!Item) return EScrapBuyResult::Unavailable;
	const float Scale = UpgradeScale(*Item, Offer.Tier);
	for (const FScrapStatMod& M : Item->Mods) AddStat(M.Stat, FMath::RoundToFloat(M.Amount * Scale));
	Items.FindOrAdd(Offer.Id)++;
	return EScrapBuyResult::Bought;
}

float UScrapRun::GetFavor(EScrapStat Stat) const
{
	float Sum = 0.f;
	for (const TPair<FName, int32>& Owned : Items)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Owned.Key); I && I->IsLucky() && I->LuckStat == Stat) Sum += I->LuckAmount * Owned.Value;
	return Sum;
}

float UScrapRun::CardWeight(const FScrapItemDef& Item) const
{
	if (Item.IsLucky()) return UScrapBalance::Get().LuckyItemWeight;
	float Favor = 0.f;
	for (const FScrapStatMod& M : Item.Mods) if (M.Amount > 0.f) Favor += GetFavor(M.Stat);
	return 1.f + Favor / 100.f;
}

bool UScrapRun::CanCombine(int32 Index) const
{
	return Weapons.IsValidIndex(Index) && Weapons[Index].Tier < MaxTier && FindPartner(Weapons[Index], Index) != INDEX_NONE;
}

bool UScrapRun::TryCombine(int32 Index)
{
	if (!CanCombine(Index)) return false;
	const int32 Partner = FindPartner(Weapons[Index], Index);
	++Weapons[Index].Tier;
	Weapons.RemoveAt(Partner);
	return true;
}

int32 UScrapRun::GetSellValue(int32 WeaponIndex) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapWeaponDef* W = Weapons.IsValidIndex(WeaponIndex) ? B.FindWeapon(Weapons[WeaponIndex].Id) : nullptr;
	return W ? FMath::Max(1, FMath::FloorToInt(W->Price * UScrapBalance::ForTier(B.WeaponTierPrice, Weapons[WeaponIndex].Tier) * B.WeaponSellFraction)) : 0;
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
	case EScrapStat::Luck: return TEXT("% Luck");
	case EScrapStat::Salvage: return TEXT("Bolts per round");
	case EScrapStat::Thorns: return TEXT("Thorns damage");
	case EScrapStat::Volatile: return TEXT("% Enemies explode");
	case EScrapStat::Pierce: return TEXT("Piercing");
	case EScrapStat::ExtraLives: return TEXT("Extra life");
	default: return TEXT("?");
	}
}

FString UScrapRun::DescribeMods(const TArray<FScrapStatMod>& Mods, float Scale)
{
	FString Out;
	for (const FScrapStatMod& M : Mods)
	{
		const FString Name = StatName(M.Stat);
		Out += FString::Printf(TEXT("%s%+d%s%s"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), FMath::RoundToInt(M.Amount * Scale),
			Name.StartsWith(TEXT("%")) ? TEXT("") : TEXT(" "), *Name);
	}
	return Out;
}

FString UScrapRun::DescribeItem(const FScrapItemDef& Item, int32 Tier)
{
	FString Out = DescribeMods(Item.Mods, UpgradeScale(Item, Tier));
	if (!Item.IsLucky()) return Out;
	FString Name = StatName(Item.LuckStat);
	Name.RemoveFromStart(TEXT("% "));
	return Out + FString::Printf(TEXT("%sShop offers %s\n%.0f%% more often"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), *Name, Item.LuckAmount);
}
