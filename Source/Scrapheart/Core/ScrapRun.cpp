#include "ScrapRun.h"
#include "ScrapBalance.h"

void UScrapRun::StartRun(int32 Seed, FName InCharacterId)
{
	const UScrapBalance& B = UScrapBalance::Get();
	Rng.Initialize(Seed);
	CharacterId = B.FindCharacter(InCharacterId) || B.Characters.IsEmpty() ? InCharacterId : B.Characters[0].Id;
	const FScrapCharacterDef& C = GetCharacter();

	for (float& S : Stats) S = 0.f;
	for (float& P : Perks) P = 0.f;
	for (const FScrapPerkMod& P : C.Perks) Perks[static_cast<int32>(P.Perk)] += P.Amount;
	bHurtNext = bStandingStill = bWalking = false;
	Nearby = 0;
	Tally.Reset();
	RoundHits = RunRerolls = KillsTowardsHP = 0;
	RerollBonus = 0.f;
	Weapons.Reset();
	if (!C.bNoWeapons) Weapons.Add({ C.StartingWeapon, 1 });
	Stats[static_cast<int32>(EScrapStat::MaxHP)] = B.BaseMaxHP;
	Stats[static_cast<int32>(EScrapStat::Harvest)] = B.BaseHarvest;
	for (const FScrapStatMod& M : C.Mods) Stats[static_cast<int32>(M.Stat)] += M.Amount;
	Bolts = C.StartingBolts;
	Kills = 0;
	Level = PendingLevels = 0;
	bNoPauses = false;
	XP = 0.f;
	LevelChoices.Reset();
	PendingBoxes = 0;
	DryRounds = 1;
	LootItem = NAME_None;
	BoltsEarned = 0;
	DamageDealt = 0.f;
	Items.Reset();
	ItemOrder.Reset();
	bSetsOld = true;
	Offers.Reset();
	Special = NAME_None;
	SpecialChoices.Reset();
	SpecialUses = 0;
	for (const FName& Id : C.StartingItems)
	{
		FScrapOffer Gift;
		Gift.Id = Id;
		Grant(Gift);
	}
	HP = GetMaxHP();
	BeginRound(1);
	InvulnerableUntil = HurtBlastAt = -1.f;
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

/** Weapons change in many places, so this looks at what is held instead of being told. */
void UScrapRun::RefreshSets() const
{
	if (!bSetsOld && SetsFor == Weapons && SetsForCharacter == CharacterId) return;
	bSetsOld = false;
	SetsFor = Weapons;
	SetsForCharacter = CharacterId;
	for (float& S : SetStats) S = 0.f;
	const FScrapCharacterDef& C = GetCharacter();
	for (const FScrapSetDef& Set : UScrapBalance::Get().Sets)
	{
		const int32 Steps = FMath::Clamp(GetSetCount(Set.Id) - 1, 0, 5);
		for (const FScrapStatMod& M : Set.Mods) SetStats[static_cast<int32>(M.Stat)] += FMath::RoundToFloat(M.Amount * Steps * C.SetScale);
	}
	for (const FScrapStatMod& M : C.WeaponMods) SetStats[static_cast<int32>(M.Stat)] += M.Amount * Weapons.Num();

	// Build items come last and are worked out together, so they never feed each other.
	for (int32 i = 0; i < static_cast<int32>(EScrapStat::Count); ++i) Unlinked[i] = Stats[i] + SetStats[i];
	AddBuilds(Items, Unlinked, SetStats);
}

void UScrapRun::AddBuilds(const TMap<FName, int32>& Owned, const float* Base, float* Out) const
{
	for (const TPair<FName, int32>& Pair : Owned)
	{
		const FScrapItemDef* I = UScrapBalance::Get().FindItem(Pair.Key);
		if (!I || !I->IsBuild()) continue;
		const int32 N = CountBuild(*I, Base) * Pair.Value;
		for (const FScrapStatMod& M : I->ForMods) Out[static_cast<int32>(M.Stat)] += M.Amount * N;
		for (const FScrapStatMod& M : I->FromMods) Out[static_cast<int32>(M.Stat)] += M.Amount * N;
	}
}

TArray<FScrapStatMod> UScrapRun::GetLinked(const TArray<FScrapStatMod>& Mods, const FScrapItemDef* Item) const
{
	RefreshSets();
	constexpr int32 Num = static_cast<int32>(EScrapStat::Count);
	float Base[Num], Before[Num] = {}, After[Num] = {};
	for (int32 i = 0; i < Num; ++i) Base[i] = Unlinked[i];
	AddBuilds(Items, Base, Before);
	for (const FScrapStatMod& M : Mods)
		Base[static_cast<int32>(M.Stat)] += M.Stat == EScrapStat::Regen && M.Amount > 0.f ? M.Amount * GetCharacter().RegenScale : M.Amount;
	TMap<FName, int32> Owned = Items;
	if (Item) Owned.FindOrAdd(Item->Id)++;
	AddBuilds(Owned, Base, After);
	TArray<FScrapStatMod> Out;
	for (int32 i = 0; i < Num; ++i)
		if (FMath::Abs(After[i] - Before[i]) > 0.01f)
		{
			FScrapStatMod& M = Out.AddDefaulted_GetRef();
			M.Stat = static_cast<EScrapStat>(i);
			M.Amount = After[i] - Before[i];
		}
	// An item that gives you nothing right now says so, instead of leaving you guessing.
	if (Item)
		for (const TArray<FScrapStatMod>* Own : { &Item->ForMods, &Item->FromMods })
			for (const FScrapStatMod& M : *Own)
				if (!Out.ContainsByPredicate([&M](const FScrapStatMod& O) { return O.Stat == M.Stat; }))
				{
					FScrapStatMod& None = Out.AddDefaulted_GetRef();
					None.Stat = M.Stat;
					None.Amount = 0.f;
				}
	return Out;
}

int32 UScrapRun::GetBuildSteps(const FScrapItemDef& Item) const
{
	RefreshSets();
	return CountBuild(Item, Unlinked);
}

int32 UScrapRun::CountBuild(const FScrapItemDef& Item, const float* Base) const
{
	if (!Item.FromMods.IsEmpty())
	{
		const int32 Steps = FMath::Max(0, FMath::FloorToInt(Base[static_cast<int32>(Item.FromStat)] / FMath::Max(0.1f, Item.FromPer) + 0.001f));
		return Item.FromMost > 0 ? FMath::Min(Steps, Item.FromMost) : Steps;
	}
	if (Item.ForEach != "Melee" && Item.ForEach != "Gun") return GetSetCount(Item.ForEach);
	int32 Count = 0;
	for (const FScrapOwnedWeapon& W : Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Count += D->IsHand() == (Item.ForEach == "Melee");
	return Count;
}

int32 UScrapRun::GetSetCount(FName Set) const
{
	int32 Count = 0;
	for (const FScrapOwnedWeapon& W : Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Count += D->Sets.Contains(Set);
	return Count;
}

FString UScrapRun::DescribeSetBonus(const FScrapSetDef& Set, int32 Held) const
{
	return Held < 2 ? FString() : DescribeMods(Set.Mods, FMath::Min(Held - 1, 5) * GetCharacter().SetScale);
}

void UScrapRun::NoteDamage(int32 Weapon, float Damage, bool bKill)
{
	if (Weapons.IsValidIndex(Weapon))
	{
		Weapons[Weapon].RoundDamage += Damage;
		Weapons[Weapon].RoundKills += bKill;
		return;
	}
	OtherDamage += Damage;
	OtherKills += bKill;
}

FString UScrapRun::DescribeSets() const
{
	FString Out;
	for (const FScrapSetDef& Set : UScrapBalance::Get().Sets)
	{
		const int32 Count = GetSetCount(Set.Id);
		if (Count < 2) continue;
		Out += FString::Printf(TEXT("%s%s x%d:  %s"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), *Set.DisplayName, Count,
			*DescribeMods(Set.Mods, FMath::Min(Count - 1, 5) * GetCharacter().SetScale).Replace(TEXT("\n"), TEXT(", ")));
	}
	if (!GetCharacter().WeaponMods.IsEmpty())
		Out += FString::Printf(TEXT("%sHolding %d weapons:  %s"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), Weapons.Num(),
			*DescribeMods(GetCharacter().WeaponMods, Weapons.Num()).Replace(TEXT("\n"), TEXT(", ")));
	return Out;
}

FString UScrapRun::SetNames(const FScrapWeaponDef& W)
{
	FString Out;
	for (const FName& Id : W.Sets)
		if (const FScrapSetDef* S = UScrapBalance::Get().FindSet(Id)) Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + S->DisplayName;
	return Out;
}

/** What chickens get of your damage. */
float UScrapRun::GetGadgetMultiplier() const { return FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Damage) / 200.f); }

bool UScrapRun::IsGadget(EScrapPerk Perk)
{
	switch (Perk)
	{
	case EScrapPerk::Sentry:
	case EScrapPerk::FireSentry:
	case EScrapPerk::LaserSentry:
	case EScrapPerk::RocketSentry:
	case EScrapPerk::Medic:
	case EScrapPerk::ServerTurret:
	case EScrapPerk::TurretCrit:
	case EScrapPerk::TurretSpeed:
	case EScrapPerk::Mines:
	case EScrapPerk::Orbit:
	case EScrapPerk::Airstrike: return true;
	default: return false;
	}
}

bool UScrapRun::UsesStat(EScrapStat Stat) const
{
	if (!IsPoints(Stat)) return !IsWasted(Stat);
	for (const FScrapOwnedWeapon& Own : Weapons)
		if (const FScrapWeaponDef* W = UScrapBalance::Get().FindWeapon(Own.Id))
		{
			if (WeaponShare(*W, 1, Stat) > 0.f || (Stat == EScrapStat::Fire && W->BurnPerSecond > 0.f) ||
				(Stat == EScrapStat::Engineering && (W->Turret > 0.f || W->MineSeconds > 0.f)))
				return true;
		}
	if (Stat == EScrapStat::Fire)
		return GetPerk(EScrapPerk::Ignite) + GetPerk(EScrapPerk::FireSentry) + GetPerk(EScrapPerk::Trail) + GetPerk(EScrapPerk::Glow) > 0.f;
	if (Stat == EScrapStat::Engineering)
		for (int32 i = 0; i < static_cast<int32>(EScrapPerk::Count); ++i)
			if (Perks[i] > 0.f && IsGadget(static_cast<EScrapPerk>(i))) return true;
	return false;
}

void UScrapRun::SetLevel(int32 NewLevel)
{
	Level = FMath::Clamp(NewLevel, 0, 999);
	XP = 0.f;
	PendingLevels = FMath::Min(PendingLevels, Level);
}

bool UScrapRun::IsShelfEmpty() const
{
	return !Offers.IsEmpty() && !Offers.ContainsByPredicate([](const FScrapOffer& O) { return !O.bSold; });
}

void UScrapRun::AddStat(EScrapStat Stat, float Amount)
{
	const float OldMax = GetMaxHP();
	if (Stat == EScrapStat::Regen && Amount > 0.f) Amount *= GetCharacter().RegenScale;
	Stats[static_cast<int32>(Stat)] += Amount;
	bSetsOld = true;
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
	return UScrapBalance::Get().BaseMoveSpeed * FMath::Clamp(1.f + GetStat(EScrapStat::Speed) / 100.f, 0.4f, MaxSpeedScale) * Boost;
}
float UScrapRun::GetPickupRadius() const { return UScrapBalance::Get().PickupRadius * FMath::Max(0.3f, 1.f + GetStat(EScrapStat::Magnet) / 100.f); }
/** At least two melee and two ranged weapons. */
bool UScrapRun::HoldsBoth() const
{
	int32 Hands = 0, Guns = 0;
	for (const FScrapOwnedWeapon& W : Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) ++(D->IsHand() ? Hands : Guns);
	return Hands >= 2 && Guns >= 2;
}

float UScrapRun::GetDamageMultiplier() const
{
	const float Mood = (HP <= GetMaxHP() * 0.5f ? GetPerk(EScrapPerk::Rage) : 0.f) +
		GetPerk(bStandingStill ? EScrapPerk::Steady : EScrapPerk::Momentum) + FMath::Min(GetPerk(EScrapPerk::Hoard), Bolts / 10) +
		GetPerk(EScrapPerk::Loner) * GetEmptySlots() + RerollBonus + GetPerk(EScrapPerk::Crowd) * FMath::Min(Nearby, MostNearby) +
		(GetPerk(EScrapPerk::Mixed) > 0.f && HoldsBoth() ? GetPerk(EScrapPerk::Mixed) : 0.f);
	return FMath::Max(0.1f, 1.f + (GetStat(EScrapStat::Damage) + Mood) / 100.f);
}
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
	Count("Kills");
	if (GetPerk(EScrapPerk::KillHP) > 0.f && ++KillsTowardsHP >= UScrapBalance::Get().KillsPerHP)
	{
		KillsTowardsHP = 0;
		AddStat(EScrapStat::MaxHP, GetPerk(EScrapPerk::KillHP));
		RoundKillHP += GetPerk(EScrapPerk::KillHP);
		Heal(GetPerk(EScrapPerk::KillHP));
	}
	if (bNoPauses) return false;
	XP += (bElite ? UScrapBalance::Get().EliteXP : 1.f) * (1.f + GetPerk(EScrapPerk::Learning) / 100.f);
	bool bUp = false;
	while (XP >= GetXPNeeded())
	{
		XP -= GetXPNeeded();
		++Level;
		++PendingLevels;
		Count("Levels");
		Best("BestLevel", Level);
		bUp = true;
	}
	return bUp;
}

void UScrapRun::RollLevelChoices(bool bEndless)
{
	TArray<FScrapStatMod> Pool = UScrapBalance::Get().LevelUps;
	// Bolts are worthless once there are no more shops.
	if (Rng.FRand() < 0.5f || IsCapped(EScrapStat::Magnet))
		Pool.RemoveAll([](const FScrapStatMod& M) { return M.Stat == EScrapStat::Magnet; }); // half as common as the others, and never past its max
	if (bEndless)
		Pool.RemoveAll(
			[](const FScrapStatMod& M) { return M.Stat == EScrapStat::Salvage || M.Stat == EScrapStat::Harvest || M.Stat == EScrapStat::Magnet; });
	else if (GetStat(EScrapStat::Harvest) >= 100.f)
		Pool.RemoveAll([](const FScrapStatMod& M) { return M.Stat == EScrapStat::Harvest; }); // more would do nothing
	Pool.RemoveAll([this](const FScrapStatMod& M) { return IsWasted(M.Stat); });
	LevelChoices.Reset();
	while (LevelChoices.Num() < 3 && !Pool.IsEmpty())
	{
		// Points that nothing you have would use turn up less often.
		auto Weight = [this](const FScrapStatMod& M) { return UsesStat(M.Stat) ? 1.f : 0.25f; };
		float Total = 0.f;
		for (const FScrapStatMod& M : Pool) Total += Weight(M);
		float Roll = Rng.FRand() * Total;
		int32 Pick = 0;
		while (Pick < Pool.Num() - 1 && (Roll -= Weight(Pool[Pick])) > 0.f) ++Pick;
		FScrapLevelChoice C;
		C.Mod = Pool[Pick];
		C.Tier = RollTier();
		C.Mod.Amount = FMath::Max(1.f, FMath::RoundToFloat(C.Mod.Amount * UScrapBalance::ForTier(UScrapBalance::Get().UpgradeTierScale, C.Tier)));
		LevelChoices.Add(C);
		Pool.RemoveAt(Pick);
	}
}

int32 UScrapRun::GetLevelRerollCost() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	return B.RerollBaseCost + B.RerollCostStep * LevelRerolls + (FMath::Max(1, FightRound) - 1);
}

bool UScrapRun::TryLevelReroll(bool bEndless)
{
	const int32 Cost = GetLevelRerollCost();
	if (PendingLevels <= 0 || Bolts < Cost) return false;
	PayReroll(Cost);
	++LevelRerolls;
	Tell(TEXT("level_reroll"), FString::Printf(TEXT("\"cost\":%d"), Cost));
	RollLevelChoices(bEndless);
	return true;
}

/** What every reroll that costs bolts does, wherever it is. */
void UScrapRun::PayReroll(int32 Cost)
{
	Bolts -= Cost;
	Count("Rerolls");
	Count("BoltsSpent", Cost);
	if (Cost <= 0) return;
	++RunRerolls;
	RerollBonus = FMath::Min(60.f, RerollBonus + GetPerk(EScrapPerk::RerollPower));
}

bool UScrapRun::PickLevelChoice(int32 Index)
{
	if (PendingLevels <= 0 || !LevelChoices.IsValidIndex(Index)) return false;
	if (OnNote)
	{
		FString Choices;
		for (const FScrapLevelChoice& C : LevelChoices)
			Choices += FString::Printf(TEXT("%s[\"%s\",%.0f,%d]"), Choices.IsEmpty() ? TEXT("") : TEXT(","),
				*StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(C.Mod.Stat)), C.Mod.Amount, C.Tier);
		Tell(TEXT("level_up"), FString::Printf(TEXT("\"pick\":%d,\"choices\":[%s]"), Index, *Choices));
	}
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

void UScrapRun::UndoRound()
{
	Bolts = FMath::Min(Bolts, Before.Bolts);
	BoltsEarned = Before.BoltsEarned;
	Level = Before.Level;
	PendingLevels = Before.PendingLevels;
	XP = Before.XP;
	KillsTowardsHP = Before.KillsTowardsHP;
	if (RoundKillHP > 0.f) AddStat(EScrapStat::MaxHP, -RoundKillHP);
	RoundKillHP = 0.f;
}

void UScrapRun::BeginRound(int32 Round)
{
	Before.Bolts = Bolts;
	Before.BoltsEarned = BoltsEarned;
	Before.Level = Level;
	Before.PendingLevels = PendingLevels;
	Before.XP = XP;
	Before.KillsTowardsHP = KillsTowardsHP;
	RoundKillHP = 0.f;
	FightRound = Round;
	RoundHits = 0;
	for (FScrapOwnedWeapon& W : Weapons)
	{
		W.RoundDamage = 0.f;
		W.RoundKills = 0;
		W.bFought = true;
	}
	OtherDamage = 0.f;
	OtherKills = 0;
	Bubbles = FMath::RoundToInt(GetPerk(EScrapPerk::Bubble));
	if (bHurtNext) HP = 1.f;
	bHurtNext = false;
	Charge = ChargeTime = 0.f;
	SpecialLeft = 0.f;
}

float UScrapRun::GetChargeNeeded() const
{
	const TArray<FScrapRoundDef>& Rounds = UScrapBalance::Get().Rounds;
	const FScrapSpecialDef* S = GetSpecial();
	if (Rounds.IsEmpty()) return 1.f;
	// Past the last round it follows the enemies, starting from the last normal round.
	const float Base = FightRound > Rounds.Num() && Rounds.Num() > 1
		? Rounds[Rounds.Num() - 2].SpecialDamage * FMath::Pow(1.12f, static_cast<float>(FightRound - Rounds.Num()))
		: Rounds[FMath::Clamp(FightRound, 1, Rounds.Num()) - 1].SpecialDamage;
	return FMath::Max(1.f, Base * (S ? S->ChargeScale : 1.f));
}

float UScrapRun::GetChargeSeconds() const
{
	const FScrapSpecialDef* S = GetSpecial();
	return FMath::Max(
		1.f, UScrapBalance::Get().SpecialMinSeconds * FMath::Max(1.f, S ? S->ChargeScale : 1.f)); // the strongest ones only once a round
}

float UScrapRun::GetChargePart() const { return FMath::Clamp(Charge / GetChargeNeeded(), 0.f, 1.f); }

bool UScrapRun::ChargeSpecial(float Damage)
{
	if (Special.IsNone() || IsSpecialReady() || SpecialLeft > 0.f) return false; // it only charges once the last use is over
	// Damage fills it, but never faster than the clock allows, or a strong build could use it all the time.
	const float Needed = GetChargeNeeded(), Seconds = GetChargeSeconds();
	const float Most = ChargeTime >= Seconds ? Needed : Needed * ChargeTime / Seconds;
	Charge = FMath::Max(Charge, FMath::Min(Charge + FMath::Max(0.f, Damage), Most));
	return IsSpecialReady();
}

bool UScrapRun::UseSpecial()
{
	const FScrapSpecialDef* S = GetSpecial();
	if (!S || !IsSpecialReady()) return false;
	Charge = ChargeTime = 0.f;
	Count("Specials");
	++SpecialUses;
	Tell(TEXT("special"), FString::Printf(TEXT("\"id\":\"%s\",\"hp\":%.0f"), *Special.ToString(), HP));
	SpecialLeft = S->Duration;
	return true;
}

void UScrapRun::RollSpecials()
{
	TArray<FName> Left;
	for (const FScrapSpecialDef& S : UScrapBalance::Get().Specials) Left.Add(S.Id);
	SpecialChoices.Reset();
	while (SpecialChoices.Num() < 3 && !Left.IsEmpty())
	{
		const int32 At = Rng.RandHelper(Left.Num());
		SpecialChoices.Add(Left[At]);
		Left.RemoveAt(At);
	}
}

bool UScrapRun::PickSpecial(int32 Index)
{
	if (!SpecialChoices.IsValidIndex(Index)) return false;
	FString Choices;
	for (const FName C : SpecialChoices) Choices += FString::Printf(TEXT("%s\"%s\""), Choices.IsEmpty() ? TEXT("") : TEXT(","), *C.ToString());
	Tell(TEXT("special_pick"), FString::Printf(TEXT("\"pick\":%d,\"choices\":[%s]"), Index, *Choices));
	Special = SpecialChoices[Index];
	Charge = ChargeTime = SpecialLeft = 0.f;
	SpecialChoices.Reset();
	return true;
}

bool UScrapRun::IsSpecialActive(EScrapSpecial Kind) const
{
	if (SpecialLeft <= 0.f) return false;
	const FScrapSpecialDef* S = GetSpecial();
	return S && S->Kind == Kind;
}

float UScrapRun::GetEnemyDamageMultiplier() const
{
	return FMath::Max(UScrapBalance::Get().EnemyDamageFloor, 1.f + GetStat(EScrapStat::EnemyDamage) / 100.f);
}

float UScrapRun::GetDamageTakenMultiplier() const
{
	const float Half = FMath::Max(1.f, UScrapBalance::Get().ArmorHalfPoint);
	const float Armor = GetStat(EScrapStat::Armor);
	// Positive armor shrinks damage towards zero; negative armor grows it towards double.
	return Armor >= 0.f ? Half / (Half + Armor) : 2.f - Half / (Half - Armor);
}

float UScrapRun::GetHurtBlast() const
{
	const FScrapCharacterDef& C = GetCharacter();
	// Never so weak that it stops working, as it may be the only thing that hurts.
	return C.HurtBlast <= 0.f ? 0.f : FMath::Max(C.HurtBlast / 3.f, C.HurtBlast + C.HurtBlastPerDamage * (GetDamageMultiplier() - 1.f) * 100.f);
}

bool UScrapRun::TakeHurtBlast(float Now)
{
	if (Now < HurtBlastAt) return false;
	HurtBlastAt = Now + GetCharacter().HurtBlastSeconds;
	return true;
}

bool UScrapRun::IsWasted(EScrapStat Stat) const
{
	return GetCharacter().bNoWeapons &&
		(Stat == EScrapStat::AttackSpeed || Stat == EScrapStat::Range || Stat == EScrapStat::Pierce || Stat == EScrapStat::Melee ||
			Stat == EScrapStat::Ranged);
}

bool UScrapRun::IsWasted(const FScrapItemDef& Item) const
{
	if (GetCharacter().bStandToAttack && Item.Perk == EScrapPerk::Momentum) return true; // more damage while moving, when he cannot attack
	if (!GetCharacter().bNoWeapons) return false;
	if (!Item.ForMods.IsEmpty() || Item.Perk == EScrapPerk::Loner || Item.Perk == EScrapPerk::Mixed || Item.Perk == EScrapPerk::PierceKeep ||
		Item.Perk == EScrapPerk::Bounce)
		return true; // counts weapons or slots, or changes shots
	if (Item.IsLucky()) return IsWasted(Item.LuckStat);
	if (!Item.FromMods.IsEmpty() && IsWasted(Item.FromStat)) return true;
	if (Item.Perk != EScrapPerk::None) return false;
	auto Helps = [this](const FScrapStatMod& M)
	{ return (M.Stat == EScrapStat::EnemyDamage ? M.Amount < 0.f : M.Amount > 0.f) && !IsWasted(M.Stat); };
	return !Item.Mods.ContainsByPredicate(Helps) && !Item.RoundMods.ContainsByPredicate(Helps) && !Item.FromMods.ContainsByPredicate(Helps);
}

int32 UScrapRun::GetMaxWeapons() const
{
	if (GetCharacter().bNoWeapons) return 0;
	const int32 Own = GetCharacter().MaxWeapons;
	return Own > 0 ? Own : UScrapBalance::Get().MaxWeapons;
}

float UScrapRun::WeaponDamage(const FScrapWeaponDef& W, int32 Tier)
{
	return W.Damage * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierDamage, Tier);
}

float UScrapRun::WeaponShare(const FScrapWeaponDef& W, int32 Tier, EScrapStat Stat)
{
	float Sum = 0.f;
	for (const FScrapStatMod& M : W.Shares)
		if (M.Stat == Stat) Sum += M.Amount;
	return Sum * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierShare, Tier);
}

float UScrapRun::GetBaseHit(const FScrapWeaponDef& W, int32 Tier, EScrapStat Plus, float Amount) const
{
	const float Own = WeaponDamage(W, Tier);
	float Points = 0.f;
	for (const FScrapStatMod& M : W.Shares) Points += (GetStat(M.Stat) + (M.Stat == Plus ? Amount : 0.f)) * M.Amount / 100.f;
	return FMath::Max(
		Own * 0.3f, Own + Points * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierShare, Tier)); // points below zero never make it useless
}

float UScrapRun::GetBaseBurn(const FScrapWeaponDef& W, int32 Tier, EScrapStat Plus, float Amount) const
{
	if (W.BurnPerSecond <= 0.f) return 0.f;
	const float Own = W.BurnPerSecond * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierDamage, Tier);
	return FMath::Max(Own * 0.3f, Own + (GetStat(EScrapStat::Fire) + (Plus == EScrapStat::Fire ? Amount : 0.f)) * UScrapBalance::Get().BurnPerFire);
}

float UScrapRun::GetTurretHit(const FScrapTurretDef& T, float Strength, EScrapStat Plus, float Amount) const
{
	const float Own = T.Damage * Strength;
	return FMath::Max(Own * 0.3f,
		Own + (GetStat(EScrapStat::Engineering) + (Plus == EScrapStat::Engineering ? Amount : 0.f)) * T.Share / 100.f +
			(GetStat(EScrapStat::Fire) + (Plus == EScrapStat::Fire ? Amount : 0.f)) * T.FireShare / 100.f);
}

EScrapSentry UScrapRun::TurretOfTier(int32 Tier)
{
	return Tier <= 1 ? EScrapSentry::Gun : Tier == 2 ? EScrapSentry::Fire : Tier == 3 ? EScrapSentry::Laser : EScrapSentry::Rocket;
}

float UScrapRun::MineWait(const FScrapWeaponDef& W, int32 Tier)
{
	return W.MineSeconds / UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierShare, Tier);
}

float UScrapRun::GetMineHit(EScrapStat Plus, float Amount) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	return FMath::Max(B.MineDamage * 0.3f,
		B.MineDamage + (GetStat(EScrapStat::Engineering) + (Plus == EScrapStat::Engineering ? Amount : 0.f)) * B.MineShare / 100.f);
}

float UScrapRun::GetWeaponDamage(const FScrapWeaponDef& W, int32 Tier) const
{
	return GetBaseHit(W, Tier) * GetDamageMultiplier() *
		(W.ExplosionRadius > 0.f ? (1.f + GetPerk(EScrapPerk::BlastPower) / 100.f) * GetExplosiveMultiplier() : 1.f);
}

EScrapHitResult UScrapRun::TakeHit(float RawDamage, float Now, float* OutDamage)
{
	if (HP <= 0.f || Now < InvulnerableUntil || IsSpecialActive(EScrapSpecial::Shield)) return EScrapHitResult::Ignored;

	if (Rng.FRand() * 100.f < FMath::Min(GetStat(EScrapStat::Dodge), GetMaxDodge()))
	{
		Count("Dodges");
		return EScrapHitResult::Dodged;
	}
	if (Bubbles > 0)
	{
		--Bubbles;
		Count("Blocks");
		return EScrapHitResult::Blocked;
	}

	const float Damage = FMath::Max(1.f, FMath::RoundToFloat(RawDamage * GetEnemyDamageMultiplier() * GetDamageTakenMultiplier()));
	if (OutDamage) *OutDamage = Damage;
	++RoundHits;
	Count("HitsTaken");
	Count("DamageTaken", FMath::Min(HP, Damage));
	HP = FMath::Max(0.f, HP - Damage);
	if (HP > 0.f) return EScrapHitResult::Hurt;
	if (GetStat(EScrapStat::ExtraLives) >= 1.f)
	{
		AddStat(EScrapStat::ExtraLives, -1.f);
		Count("Revives");
		HP = GetMaxHP();
		InvulnerableUntil = Now + 1.f; // a moment to get away
		return EScrapHitResult::Revived;
	}
	return EScrapHitResult::Killed;
}

void UScrapRun::Heal(float Amount)
{
	if (HP <= 0.f) return;
	const float Before = HP;
	HP = FMath::Min(GetMaxHP(), HP + FMath::Max(0.f, Amount));
	if (HP > Before) Count("Healed", HP - Before);
}

void UScrapRun::TickRegen(float DeltaSeconds)
{
	HP = FMath::Min(HP, GetMaxHP()); // a set bonus may have gone
	Heal(FMath::Max(0.f, GetStat(EScrapStat::Regen)) * DeltaSeconds / 10.f);
}

void UScrapRun::OnHitLanded(float Now)
{
	Count("HitsLanded");
	if (Rng.FRand() * 100.f >= GetStat(EScrapStat::LifeSteal)) return;
	if (Now > LeechWindow + 1.f || Now < LeechWindow)
	{
		LeechWindow = Now;
		LeechCount = 0;
	}
	if (LeechCount++ < MaxLeechPerSecond) Heal(1.f);
}

void UScrapRun::EarnBolts(int32 Amount)
{
	Bolts += Amount;
	BoltsEarned += Amount;
	Count("BoltsEarned", Amount);
	Best("BestBoltsHeld", Bolts);
}

int32 UScrapRun::EndRound()
{
	const int32 Interest = FMath::Min(UScrapBalance::Get().InterestMax, FMath::FloorToInt(Bolts * GetPerk(EScrapPerk::Interest) / 100.f));
	const int32 Paid = FMath::Max(0, FMath::RoundToInt(GetStat(EScrapStat::Salvage))) + FMath::Max(0, Interest);
	for (const TPair<FName, int32>& Owned : Items)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Owned.Key))
			for (const FScrapStatMod& M : I->RoundMods) AddStat(M.Stat, M.Amount * Owned.Value);
	EarnBolts(Paid);
	RerollBonus = 0.f;
	return Paid;
}

float UScrapRun::FullPrice(float Base) const { return Base * (1.f + UScrapBalance::Get().PriceGrowthPerRound * (ShopRound - 1)); }
int32 UScrapRun::Discounted(float Full) const
{
	return FMath::Max(1, FMath::RoundToInt(Full * (1.f - FMath::Clamp(GetPerk(EScrapPerk::Discount), 0.f, 50.f) / 100.f)));
}

void UScrapRun::OpenShop(int32 Round)
{
	ShopRound = FMath::Max(1, Round);
	RerollsThisShop = 0;
	FreeRerolls = FMath::RoundToInt(GetPerk(EScrapPerk::FreeReroll));
	RollOffers();
	TellShelf();
}

/** Everything on the shelf and what it costs, so what was passed over can be seen too. */
void UScrapRun::TellShelf() const
{
	if (!OnNote) return;
	FString Cards;
	for (const FScrapOffer& O : Offers)
		Cards += FString::Printf(TEXT("%s[\"%s\",\"%s\",%d,%d,%d]"), Cards.IsEmpty() ? TEXT("") : TEXT(","),
			*StaticEnum<EScrapOfferKind>()->GetNameStringByValue(static_cast<int64>(O.Kind)), *O.Id.ToString(), O.Tier, O.Price, O.bLocked ? 1 : 0);
	Tell(TEXT("shelf"), FString::Printf(TEXT("\"round\":%d,\"bolts\":%d,\"reroll\":%d,\"cards\":[%s]"), ShopRound, Bolts, GetRerollCost(), *Cards));
}

int32 UScrapRun::GetRerollCost() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (FreeRerolls > 0 || IsShelfEmpty()) return 0;
	return B.RerollBaseCost + B.RerollCostStep * RerollsThisShop + (ShopRound - 1);
}

bool UScrapRun::TryReroll()
{
	const int32 Cost = GetRerollCost();
	if (Bolts < Cost) return false;
	PayReroll(Cost);
	if (Cost > 0)
		++RerollsThisShop;
	else if (!IsShelfEmpty())
		--FreeRerolls;
	Tell(TEXT("reroll"), FString::Printf(TEXT("\"cost\":%d"), Cost));
	RollOffers();
	TellShelf();
	return true;
}

float UScrapRun::GetTierChance(int32 Tier, bool bWeapon) const
{
	const TArray<FScrapTierChance>& Chances = bWeapon ? UScrapBalance::Get().WeaponTierChances : UScrapBalance::Get().TierChances;
	if (Tier <= 1) return 1.f;
	if (!Chances.IsValidIndex(Tier - 2)) return 0.f;
	const FScrapTierChance& C = Chances[Tier - 2];
	if (ShopRound < C.StartRound) return 0.f;
	const float Luck = FMath::Max(0.f, 1.f + GetStat(EScrapStat::Luck) / 100.f);
	return FMath::Min(C.Max, C.PerRound * (ShopRound - C.StartRound + 1) * Luck);
}

int32 UScrapRun::RollTier(bool bWeapon)
{
	const float Roll = Rng.FRand();
	for (int32 Tier = MaxTier; Tier > 1; --Tier)
		if (Roll < GetTierChance(Tier, bWeapon)) return Tier;
	return 1;
}

const TCHAR* UScrapRun::RarityName(int32 Tier)
{
	static const TCHAR* const Names[] = { TEXT("Common"), TEXT("Uncommon"), TEXT("Rare"), TEXT("Legendary") };
	return Names[FMath::Clamp(Tier, 1, MaxTier) - 1];
}

const FScrapItemDef* UScrapRun::PickItem(int32 Tier, bool bSkipShelf)
{
	TArray<const FScrapItemDef*> Pool;
	float Total = 0.f;
	// One extra life a run, whichever item it comes from. After that, the lucky item for it is no use either.
	auto IsLife = [](FName Id)
	{
		const FScrapItemDef* I = UScrapBalance::Get().FindItem(Id);
		return I && I->GivesLife();
	};
	bool bLife = bSkipShelf && Offers.ContainsByPredicate([&](const FScrapOffer& O) { return IsLife(O.Id); });
	for (const TPair<FName, int32>& Owned : Items) bLife |= IsLife(Owned.Key);
	for (const FScrapItemDef& I : UScrapBalance::Get().Items)
	{
		if (bLife && I.GivesLife()) continue;
		if (I.Tier != Tier) continue;
		if (bSkipShelf && Offers.ContainsByPredicate([&I](const FScrapOffer& O) { return O.Id == I.Id; })) continue;
		if (I.bNeedsChicken && GetPerk(EScrapPerk::Chicken) < 1.f) continue;
		if (I.Perk == EScrapPerk::Glow && GetPerk(EScrapPerk::Glow) >= 1.f) continue; // glowing once is enough, and Sievert is born with it
		if (I.bShopOnly && !bSkipShelf) continue; // a mystery box
		if (IsWasted(I)) continue;
		if (!I.Map.IsNone() && I.Map != MapId) continue;
		if (I.MaxOwned > 0 && Items.FindRef(I.Id) >= I.MaxOwned) continue;
		Pool.Add(&I);
		Total += CardWeight(I);
	}
	if (Pool.IsEmpty()) return nullptr;
	// Lucky items tilt the odds towards the stat they like.
	float Pick = Rng.FRand() * Total;
	int32 Chosen = 0;
	while (Chosen < Pool.Num() - 1 && (Pick -= CardWeight(*Pool[Chosen])) > 0.f) ++Chosen;
	return Pool[Chosen];
}

bool UScrapRun::RollLoot(int32 Round)
{
	LootItem = NAME_None;
	if (PendingBoxes <= 0) return false;
	ShopRound = FMath::Max(ShopRound, Round);
	const FScrapItemDef* Found = nullptr;
	for (int32 Tier = RollTier(); Tier >= 1 && !Found; --Tier) Found = PickItem(Tier, false);
	if (Found)
		LootItem = Found->Id;
	else
		PendingBoxes = 0;
	return Found != nullptr;
}

int32 UScrapRun::GetRecycleValue() const
{
	const FScrapItemDef* I = UScrapBalance::Get().FindItem(LootItem);
	return I ? FMath::Max(1, FMath::RoundToInt(ScalePrice(I->Price) * UScrapBalance::Get().RecycleFraction)) : 0;
}

bool UScrapRun::TakeLoot(bool bKeep)
{
	if (LootItem.IsNone() || PendingBoxes <= 0) return false;
	if (bKeep)
	{
		FScrapOffer Gift;
		Gift.Id = LootItem;
		if (Grant(Gift) != EScrapBuyResult::Bought) return false;
		Count("BoxItems");
	}
	else
	{
		EarnBolts(GetRecycleValue());
		Count("BoxesRecycled");
	}
	Tell(TEXT("box"), FString::Printf(TEXT("\"id\":\"%s\",\"keep\":%s"), *LootItem.ToString(), bKeep ? TEXT("true") : TEXT("false")));
	--PendingBoxes;
	LootItem = NAME_None;
	return true;
}

void UScrapRun::RollOffers()
{
	const UScrapBalance& B = UScrapBalance::Get();
	TArray<FScrapOffer> Kept = Offers.FilterByPredicate([this](const FScrapOffer& O) { return O.bLocked && !O.bSold; });
	Offers = MoveTemp(Kept);
	const FScrapMapDef& Map = B.FindMap(MapId);

	for (int32 Guard = 0; Offers.Num() < B.ShopSlots && Guard < 100; ++Guard)
	{
		FScrapOffer Offer;
		// The first shops always have something to fight with.
		const int32 Guns = Offers.FilterByPredicate([](const FScrapOffer& O) { return O.Kind == EScrapOfferKind::Weapon; }).Num();
		const bool bNoGuns = GetCharacter().bNoWeapons;
		const bool bNeedGun = !bNoGuns && ShopRound <= B.EarlyShops && B.ShopSlots - Offers.Num() <= B.EarlyShopWeapons - Guns;
		const float Roll = bNeedGun ? 0.f : bNoGuns ? FMath::Lerp(B.ShopWeaponChance, 1.f, Rng.FRand()) : Rng.FRand();
		Offer.Tier = RollTier(Roll < B.ShopWeaponChance);
		if (Roll < B.ShopWeaponChance)
		{
			// Lean towards weapons already owned, so sets can be combined.
			FName Id;
			const float Lean = Rng.FRand();
			const FScrapWeaponDef* Like = Weapons.IsEmpty() ? nullptr : B.FindWeapon(Weapons[Rng.RandHelper(Weapons.Num())].Id);
			if (Lean < 0.3f && Like)
				Id = Like->Id;
			else
			{
				// Or something from a set already started.
				TArray<TPair<FName, float>> Pool;
				float Total = 0.f;
				for (const FScrapWeaponDef& W : B.Weapons)
				{
					if (W.MinRound > ShopRound || (GetCharacter().bMeleeOnly && !W.IsHand())) continue;
					if (Lean < 0.55f && Like && !W.Sets.ContainsByPredicate([Like](FName S) { return Like->Sets.Contains(S); })) continue;
					if (!W.Map.IsNone() && W.Map != MapId) continue;
					Pool.Emplace(W.Id,
						W.Weight * (W.Sets.ContainsByPredicate([&Map](FName S) { return Map.Favors.Contains(S); }) ? Map.FavorScale : 1.f) *
							(W.Turret > 0.f || W.MineSeconds > 0.f ? 1.f + GetFavor(EScrapStat::Engineering) / 100.f : 1.f));
					Total += Pool.Last().Value;
				}
				if (Pool.IsEmpty()) continue;
				float Pick = Rng.FRand() * Total;
				int32 Chosen = 0;
				while (Chosen < Pool.Num() - 1 && (Pick -= Pool[Chosen].Value) > 0.f) ++Chosen;
				Id = Pool[Chosen].Key;
			}
			const FScrapWeaponDef* W = B.FindWeapon(Id);
			if (W && W->MaxOwned > 0 &&
				Offers.FilterByPredicate([Id](const FScrapOffer& O) { return O.Id == Id; }).Num() +
						Weapons.FilterByPredicate([Id](const FScrapOwnedWeapon& O) { return O.Id == Id; }).Num() >=
					W->MaxOwned)
				continue;
			if (W) Offer.Tier = FMath::Max(Offer.Tier, W->MinTier);
			// Two of the same are handy to combine, more would be a dull shelf.
			if (!W || Offers.FilterByPredicate([Id](const FScrapOffer& O) { return O.Id == Id; }).Num() >= 2) continue;
			Offer.Kind = EScrapOfferKind::Weapon;
			Offer.Id = Id;
			Offer.FullPrice = FullPrice(W->Price * UScrapBalance::ForTier(B.WeaponTierPrice, Offer.Tier));
		}
		else
		{
			const FScrapItemDef* Found = PickItem(Offer.Tier, true);
			if (!Found) continue;
			const FScrapItemDef& I = *Found;
			Offer.Kind = EScrapOfferKind::Item;
			Offer.Id = I.Id;
			Offer.FullPrice = FullPrice(I.Price);
		}
		Offer.Price = Discounted(Offer.FullPrice);
		Offers.Add(Offer);
	}
}

void UScrapRun::ToggleLock(int32 Index)
{
	if (!Offers.IsValidIndex(Index) || Offers[Index].bSold) return;
	Offers[Index].bLocked = !Offers[Index].bLocked;
	Tell(Offers[Index].bLocked ? TEXT("lock") : TEXT("unlock"), FString::Printf(TEXT("\"id\":\"%s\""), *Offers[Index].Id.ToString()));
}

int32 UScrapRun::FindPartner(const FScrapOwnedWeapon& Weapon, int32 Ignore) const
{
	for (int32 i = 0; i < Weapons.Num(); ++i)
		if (i != Ignore && Weapons[i] == Weapon) return i;
	return INDEX_NONE;
}

int32 UScrapRun::FindNextCard(int32 From) const
{
	for (int32 i = 1; i <= Offers.Num(); ++i)
	{
		if (CanBuy(From + i)) return From + i;
		if (CanBuy(From - i)) return From - i;
	}
	return INDEX_NONE;
}

bool UScrapRun::CanBuy(int32 OfferIndex) const
{
	if (!Offers.IsValidIndex(OfferIndex) || Offers[OfferIndex].bSold || Bolts < Offers[OfferIndex].Price) return false;
	const FScrapOffer& O = Offers[OfferIndex];
	if (O.Kind != EScrapOfferKind::Weapon || Weapons.Num() < GetMaxWeapons()) return true;
	const FScrapWeaponDef* W = UScrapBalance::Get().FindWeapon(O.Id);
	const FScrapOwnedWeapon New{ O.Id, W ? FMath::Max(O.Tier, W->MinTier) : O.Tier };
	return New.Tier < MaxTier && FindPartner(New, INDEX_NONE) != INDEX_NONE;
}

EScrapBuyResult UScrapRun::TryBuy(int32 OfferIndex)
{
	if (!Offers.IsValidIndex(OfferIndex) || Offers[OfferIndex].bSold) return EScrapBuyResult::Unavailable;
	FScrapOffer& Offer = Offers[OfferIndex];
	auto Say = [this, &Offer](const TCHAR* What)
	{
		Tell(
			What, FString::Printf(TEXT("\"id\":\"%s\",\"tier\":%d,\"price\":%d,\"bolts\":%d"), *Offer.Id.ToString(), Offer.Tier, Offer.Price, Bolts));
	};
	if (Bolts < Offer.Price)
	{
		Say(TEXT("too_dear"));
		return EScrapBuyResult::NotEnoughBolts;
	}
	const float Discount = GetPerk(EScrapPerk::Discount);
	const EScrapBuyResult Result = Grant(Offer);
	if (Result != EScrapBuyResult::Bought && Result != EScrapBuyResult::Combined)
	{
		Say(TEXT("no_room"));
		return Result;
	}
	Say(TEXT("buy"));
	Bolts -= Offer.Price;
	Count("BoltsSpent", Offer.Price);
	const bool bGun = Offer.Kind == EScrapOfferKind::Weapon;
	Count(bGun ? "WeaponsBought" : "ItemsBought");
	Count(FName((bGun ? TEXT("Gun:") : TEXT("Item:")) + Offer.Id.ToString()));
	if (Result == EScrapBuyResult::Combined) Count("Combines");
	Offer.bSold = true;
	Offer.bLocked = false;
	// A new discount counts for the rest of the shelf right away.
	if (GetPerk(EScrapPerk::Discount) != Discount)
		for (FScrapOffer& O : Offers)
			if (!O.bSold && O.FullPrice > 0.f) O.Price = Discounted(O.FullPrice);
	return Result;
}

EScrapBuyResult UScrapRun::Grant(const FScrapOffer& Offer, bool bForce)
{
	const UScrapBalance& B = UScrapBalance::Get();
	if (Offer.Kind == EScrapOfferKind::Weapon)
	{
		const FScrapWeaponDef* Def = B.FindWeapon(Offer.Id);
		if (!Def) return EScrapBuyResult::Unavailable;
		const FScrapOwnedWeapon New{ Offer.Id, FMath::Max(Offer.Tier, Def->MinTier) };
		if (Weapons.Num() < GetMaxWeapons())
		{
			Weapons.Add(New);
			return EScrapBuyResult::Bought;
		}
		// No free slot, but a matching weapon can absorb it.
		const int32 Partner = New.Tier < MaxTier ? FindPartner(New, INDEX_NONE) : INDEX_NONE;
		if (Partner != INDEX_NONE)
		{
			++Weapons[Partner].Tier;
			return EScrapBuyResult::Combined;
		}
		if (!bForce || Weapons.IsEmpty()) return EScrapBuyResult::WeaponsFull;
		int32 Weakest = 0;
		for (int32 i = 1; i < Weapons.Num(); ++i)
			if (Weapons[i].Tier < Weapons[Weakest].Tier) Weakest = i;
		// The new one goes last, so asking again swaps out a different one.
		Weapons.RemoveAt(Weakest);
		Weapons.Add(New);
		return EScrapBuyResult::Bought;
	}
	if (Offer.Kind == EScrapOfferKind::Special)
	{
		if ((!Special.IsNone() && !bForce) || !B.FindSpecial(Offer.Id)) return EScrapBuyResult::Unavailable;
		Special = Offer.Id;
		Charge = ChargeTime = SpecialLeft = 0.f;
		return EScrapBuyResult::Bought;
	}
	const FScrapItemDef* Item = B.FindItem(Offer.Id);
	if (!Item) return EScrapBuyResult::Unavailable;
	for (const FScrapStatMod& M : Item->Mods) AddStat(M.Stat, M.Amount);
	if (Item->Perk == EScrapPerk::StartHurt)
		bHurtNext = true;
	else if (Item->Perk != EScrapPerk::None)
		Perks[static_cast<int32>(Item->Perk)] += Item->PerkAmount;
	if (Item->Perk == EScrapPerk::FreeReroll) FreeRerolls += FMath::RoundToInt(Item->PerkAmount); // works right away
	Items.FindOrAdd(Offer.Id)++;
	ItemOrder.Remove(Offer.Id);
	ItemOrder.Add(Offer.Id);
	bSetsOld = true;
	return EScrapBuyResult::Bought;
}

float UScrapRun::GetFavor(EScrapStat Stat) const
{
	float Sum = 0.f;
	for (const TPair<FName, int32>& Owned : Items)
		if (const FScrapItemDef* I = UScrapBalance::Get().FindItem(Owned.Key); I && I->IsLucky() && I->LuckStat == Stat)
			Sum += I->LuckAmount * Owned.Value;
	return Sum;
}

float UScrapRun::CardWeight(const FScrapItemDef& Item) const
{
	if (Item.IsLucky()) return UScrapBalance::Get().LuckyItemWeight;
	const FScrapMapDef& Map = UScrapBalance::Get().FindMap(MapId);
	const bool bLiked =
		Item.Perk != EScrapPerk::None && Map.Favors.Contains(FName(StaticEnum<EScrapPerk>()->GetNameStringByValue(static_cast<int64>(Item.Perk))));
	const float Own =
		Item.Weight * (bLiked ? Map.FavorScale : 1.f) * (Item.bNeedsChicken || Item.Perk == EScrapPerk::Chicken ? GetCharacter().ChickenFavor : 1.f);
	float Favor = 0.f;
	for (const FScrapStatMod& M : Item.Mods)
		if (IsGood(M.Stat, M.Amount)) Favor += GetFavor(M.Stat);
	if (IsGadget(Item.Perk)) Favor += GetFavor(EScrapStat::Engineering);
	// Points that nothing you have would use turn up less often.
	const FScrapStatMod* Main = Item.Mods.FindByPredicate([](const FScrapStatMod& M) { return IsGood(M.Stat, M.Amount); });
	if (Main && IsPoints(Main->Stat) && !UsesStat(Main->Stat)) Favor -= 55.f;
	// Build items lean towards those who can use them.
	if (!Item.ForMods.IsEmpty()) Favor += GetBuildSteps(Item) >= 2 ? 60.f : -40.f;
	return Own * (1.f + Favor / 100.f);
}

bool UScrapRun::CanCombine(int32 Index) const
{
	return Weapons.IsValidIndex(Index) && Weapons[Index].Tier < MaxTier && FindPartner(Weapons[Index], Index) != INDEX_NONE;
}

bool UScrapRun::TryCombine(int32 Index)
{
	if (!CanCombine(Index)) return false;
	const int32 Partner = FindPartner(Weapons[Index], Index);
	FScrapOwnedWeapon& Kept = Weapons[Index];
	++Kept.Tier;
	Kept.RoundDamage += Weapons[Partner].RoundDamage;
	Kept.RoundKills += Weapons[Partner].RoundKills;
	Kept.bFought |= Weapons[Partner].bFought;
	Count("Combines");
	Tell(TEXT("combine"), FString::Printf(TEXT("\"id\":\"%s\",\"tier\":%d"), *Kept.Id.ToString(), Kept.Tier));
	Weapons.RemoveAt(Partner);
	return true;
}

int32 UScrapRun::GetSellValue(int32 WeaponIndex) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapWeaponDef* W = Weapons.IsValidIndex(WeaponIndex) ? B.FindWeapon(Weapons[WeaponIndex].Id) : nullptr;
	return W
		? FMath::Max(1, FMath::FloorToInt(W->Price * UScrapBalance::ForTier(B.WeaponTierPrice, Weapons[WeaponIndex].Tier) * B.WeaponSellFraction))
		: 0;
}

bool UScrapRun::SellWeapon(int32 WeaponIndex)
{
	// The last weapon cannot be sold, or the run would be unwinnable.
	if (!Weapons.IsValidIndex(WeaponIndex) || Weapons.Num() <= 1) return false;
	Tell(TEXT("sell"),
		FString::Printf(
			TEXT("\"id\":\"%s\",\"tier\":%d,\"for\":%d"), *Weapons[WeaponIndex].Id.ToString(), Weapons[WeaponIndex].Tier, GetSellValue(WeaponIndex)));
	Bolts += GetSellValue(WeaponIndex);
	Weapons.RemoveAt(WeaponIndex);
	return true;
}

float UScrapRun::GetMaxDodge() const { return GetCharacter().MaxDodge > 0.f ? GetCharacter().MaxDodge : UScrapBalance::Get().MaxDodge; }

bool UScrapRun::GetGoal(EScrapStat Stat, int32 Round, float& Low, float& High) const
{
	const FScrapStatGoal* G = UScrapBalance::Get().StatGoals.FindByPredicate([Stat](const FScrapStatGoal& X) { return X.Stat == Stat; });
	if (!G || !G->Low.IsValidIndex(Round - 1) || !G->High.IsValidIndex(Round - 1) || IsWasted(Stat)) return false;
	Low = G->Low[Round - 1];
	High = G->High[Round - 1];
	// Nobody can have more than the cap.
	if (const TOptional<float> Cap = GetStatCap(Stat))
	{
		Low = FMath::Min(Low, *Cap);
		High = FMath::Min(High, *Cap);
	}
	return true;
}

TOptional<float> UScrapRun::GetStatCap(EScrapStat Stat) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	switch (Stat)
	{
	case EScrapStat::Harvest:
	case EScrapStat::Magnet:
	case EScrapStat::LifeSteal:
	case EScrapStat::CritChance:
	case EScrapStat::Volatile: return 100.f;
	case EScrapStat::Dodge: return GetMaxDodge();
	case EScrapStat::Speed: return (MaxSpeedScale - 1.f) * 100.f;
	case EScrapStat::EnemyDamage: return (B.EnemyDamageFloor - 1.f) * 100.f; // lower is better
	default: return TOptional<float>();
	}
}

bool UScrapRun::IsCapped(EScrapStat Stat) const
{
	const TOptional<float> Cap = GetStatCap(Stat);
	return Cap && (IsGood(Stat, 1.f) ? GetStat(Stat) >= *Cap : GetStat(Stat) <= *Cap);
}

FString UScrapRun::CapWarning(const TArray<FScrapStatMod>& Mods, float Scale) const
{
	FString Out;
	for (const FScrapStatMod& M : Mods)
	{
		const TOptional<float> Cap = GetStatCap(M.Stat);
		if (!Cap || !IsGood(M.Stat, M.Amount)) continue;
		FString Name = StatName(M.Stat);
		Name.RemoveFromStart(TEXT("% "));
		const float Adds = FMath::RoundToFloat(M.Amount * Scale), Room = *Cap - GetStat(M.Stat);
		if (IsCapped(M.Stat))
			Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + Name + TEXT(" is at its max");
		else if (FMath::Abs(Adds) > FMath::Abs(Room) + 0.5f)
			Out += FString::Printf(TEXT("%sOnly %+.0f%% %s would count"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), Room, *Name);
	}
	return Out;
}

FString UScrapRun::CapWarning(const FScrapItemDef& Item) const
{
	FString Out = CapWarning(Item.Mods);
	for (const TArray<FScrapStatMod>* Mods : { &Item.RoundMods, &Item.ForMods, &Item.FromMods })
		if (const FString More = CapWarning(*Mods); !More.IsEmpty() && !Out.Contains(More)) Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + More;
	if (Item.IsLucky() && IsCapped(Item.LuckStat))
		if (const FString More = CapWarning({ { Item.LuckStat, IsGood(Item.LuckStat, 1.f) ? 1.f : -1.f } }); !Out.Contains(More))
			Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + More;
	return Out;
}

FString UScrapRun::StatName(EScrapStat Stat)
{
	switch (Stat)
	{
	case EScrapStat::MaxHP: return TEXT("Max HP");
	case EScrapStat::Regen: return TEXT("HP Regen");
	case EScrapStat::LifeSteal: return TEXT("% Life Steal");
	case EScrapStat::Damage: return TEXT("% Damage");
	case EScrapStat::Melee: return TEXT("Melee Damage");
	case EScrapStat::Ranged: return TEXT("Ranged Damage");
	case EScrapStat::Fire: return TEXT("Fire Damage");
	case EScrapStat::Engineering: return TEXT("Engineering");
	case EScrapStat::AttackSpeed: return TEXT("% Attack Speed");
	case EScrapStat::CritChance: return TEXT("% Crit Chance");
	case EScrapStat::Range: return TEXT("% Range");
	case EScrapStat::Armor: return TEXT("Armor");
	case EScrapStat::Dodge: return TEXT("% Dodge");
	case EScrapStat::Speed: return TEXT("% Speed");
	case EScrapStat::Magnet: return TEXT("% Pickup Range");
	case EScrapStat::Luck: return TEXT("% Luck");
	case EScrapStat::Salvage: return TEXT("Bolts per round");
	case EScrapStat::Harvest: return TEXT("% Harvest");
	case EScrapStat::Volatile: return TEXT("% Enemies explode");
	case EScrapStat::Explosive: return TEXT("% Explosive Damage");
	case EScrapStat::Pierce: return TEXT("Piercing");
	case EScrapStat::ExtraLives: return TEXT("Extra life");
	case EScrapStat::EnemyDamage: return TEXT("% Enemy Damage");
	default: return TEXT("?");
	}
}

FString UScrapRun::DescribeMods(const TArray<FScrapStatMod>& Mods, float Scale, float RegenScale)
{
	FString Out;
	for (const FScrapStatMod& M : Mods)
	{
		const FString Name = StatName(M.Stat);
		const float Whole = FMath::RoundToFloat(M.Amount * Scale);
		Out += FString::Printf(TEXT("%s%+g%s%s"), Out.IsEmpty() ? TEXT("") : TEXT("\n"),
			M.Stat == EScrapStat::Regen && Whole > 0.f ? Whole * RegenScale : Whole, Name.StartsWith(TEXT("%")) ? TEXT("") : TEXT(" "), *Name);
	}
	return Out;
}

FString UScrapRun::DescribePerk(EScrapPerk Perk, float Amount)
{
	FScrapItemDef Item;
	Item.Perk = Perk;
	Item.PerkAmount = Amount;
	return DescribeItem(Item);
}

FString UScrapRun::DescribeForMe(const FScrapItemDef& Item) const { return DescribeItem(Item, GetCharacter().RegenScale); }

FString UScrapRun::DescribeItem(const FScrapItemDef& Item, float RegenScale)
{
	FString Out = DescribeMods(Item.Mods, 1.f, RegenScale);
	if (!Item.RoundMods.IsEmpty())
		Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + FString(TEXT("After every round:\n")) + DescribeMods(Item.RoundMods, 1.f, RegenScale);
	auto Add = [&Out](const FString& Line) { Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + Line; };
	if (Item.GivesLife()) Add(TEXT("Works once a run"));
	if (!Item.ForMods.IsEmpty())
	{
		const FScrapSetDef* Set = UScrapBalance::Get().FindSet(Item.ForEach);
		// What it counts comes first, so it is clear that every line under it is for each one.
		Add((Set							  ? FString::Printf(TEXT("For each weapon with\nthe %s badge:\n"), *Set->DisplayName)
					: Item.ForEach == "Melee" ? FString(TEXT("For each melee weapon\nyou hold:\n"))
											  : FString(TEXT("For each ranged weapon\nyou hold:\n"))) +
			DescribeMods(Item.ForMods));
	}
	if (!Item.FromMods.IsEmpty())
	{
		const FString Name = StatName(Item.FromStat);
		FString Most;
		if (Item.FromMost > 0)
			for (const FScrapStatMod& M : Item.FromMods)
				Most += FString::Printf(TEXT("%s%+g"), Most.IsEmpty() ? TEXT("") : TEXT(" and "), M.Amount * Item.FromMost);
		Add(FString::Printf(TEXT("For every %d%s%s:\n"), FMath::RoundToInt(Item.FromPer), Name.StartsWith(TEXT("%")) ? TEXT("") : TEXT(" "), *Name) +
			DescribeMods(Item.FromMods) + (Most.IsEmpty() ? TEXT("") : TEXT("\n(Max ") + Most + TEXT(")")));
	}
	const int32 N = FMath::RoundToInt(Item.PerkAmount);
	FString Perk;
	switch (Item.Perk)
	{
	case EScrapPerk::Bandits: Perk = FString::Printf(TEXT("Bolt Bandits visit\n%d%% more often"), N); break;
	case EScrapPerk::StartHurt: Perk = TEXT("You start the next\nround with 1 HP"); break;
	case EScrapPerk::Interest:
		Perk = FString::Printf(TEXT("Pays %d%% of your bolts\nafter each round (Max %d)"), N, UScrapBalance::Get().InterestMax);
		break;
	case EScrapPerk::DataCenters: Perk = FString::Printf(TEXT("+%d%% Data centers"), N); break;
	case EScrapPerk::Unplug: Perk = TEXT("Data centers break\nin one hit"); break;
	case EScrapPerk::ServerTurret: Perk = TEXT("Data centers you break\nbecome turrets until\nthe round ends"); break;
	case EScrapPerk::Boxes: Perk = FString::Printf(TEXT("+%d%% Mystery boxes"), N); break;
	case EScrapPerk::Sentry: Perk = FString::Printf(TEXT("+%d sentry that\nshoots by itself"), N); break;
	case EScrapPerk::FireSentry: Perk = FString::Printf(TEXT("+%d flame turret with\na short reach"), N); break;
	case EScrapPerk::Medic: Perk = FString::Printf(TEXT("+%d medic turret that\nrepairs you when near"), N); break;
	case EScrapPerk::LaserSentry: Perk = FString::Printf(TEXT("+%d laser turret that burns\nthrough a whole line"), N); break;
	case EScrapPerk::RocketSentry: Perk = FString::Printf(TEXT("+%d rocket turret whose\nrockets explode"), N); break;
	case EScrapPerk::TurretCrit: Perk = FString::Printf(TEXT("Turrets and mines have a %d%%\nchance to hit twice as hard"), N); break;
	case EScrapPerk::TurretSpeed: Perk = FString::Printf(TEXT("Turrets work %d%% faster"), N); break;
	case EScrapPerk::PierceKeep: Perk = FString::Printf(TEXT("Piercing shots lose\n%d%% less damage"), N); break;
	case EScrapPerk::Bounce: Perk = FString::Printf(TEXT("Shots bounce on to\n%d more %s"), N, N == 1 ? TEXT("enemy") : TEXT("enemies")); break;
	case EScrapPerk::Mixed: Perk = FString::Printf(TEXT("+%d%% Damage while you hold\n2 melee and 2 ranged weapons"), N); break;
	case EScrapPerk::Mines: Perk = FString::Printf(TEXT("Drops a mine behind you\nevery %.0f seconds"), UScrapBalance::Get().MineSeconds); break;
	case EScrapPerk::Orbit: Perk = FString::Printf(TEXT("+%d blade that\ncircles you"), N); break;
	case EScrapPerk::Rage: Perk = FString::Printf(TEXT("+%d%% Damage while\nat half health or less"), N); break;
	case EScrapPerk::Steady: Perk = FString::Printf(TEXT("+%d%% Damage while\nstanding still"), N); break;
	case EScrapPerk::Bubble:
		Perk = FString::Printf(TEXT("Blocks the first %s\nof every round"), N == 1 ? TEXT("hit") : *FString::Printf(TEXT("%d hits"), N));
		break;
	case EScrapPerk::Kits: Perk = FString::Printf(TEXT("%d%% more repair kits"), N); break;
	case EScrapPerk::Ignite: Perk = FString::Printf(TEXT("Hits have a %d%% chance\nto start a fire"), N); break;
	case EScrapPerk::FreeReroll: Perk = FString::Printf(TEXT("%d free reroll\nin every shop"), N); break;
	case EScrapPerk::Discount: Perk = FString::Printf(TEXT("Shop prices %d%% lower"), N); break;
	case EScrapPerk::Learning: Perk = FString::Printf(TEXT("+%d%% experience"), N); break;
	case EScrapPerk::BigGame: Perk = FString::Printf(TEXT("+%d%% damage to elites\nand mini bosses"), N); break;
	case EScrapPerk::Chicken: Perk = FString::Printf(TEXT("+%d robot chicken that\nfights by your side"), N); break;
	case EScrapPerk::ChickenDamage: Perk = FString::Printf(TEXT("Chickens deal +%d%%\ndamage and grow"), N); break;
	case EScrapPerk::ChickenSpeed: Perk = FString::Printf(TEXT("Chickens run and\npeck %d%% faster"), N); break;
	case EScrapPerk::ChickenEggs: Perk = TEXT("Chickens lay eggs\nthat explode"); break;
	case EScrapPerk::ChickenFire: Perk = TEXT("Chicken pecks set\nenemies on fire"); break;
	case EScrapPerk::ChickenLaser: Perk = TEXT("Chickens shoot lasers\nfrom their eyes"); break;
	case EScrapPerk::ChickenBolts: Perk = FString::Printf(TEXT("%d%% chance of an extra bolt\nfrom chicken kills"), N); break;
	case EScrapPerk::ChickenHeal: Perk = FString::Printf(TEXT("Chicken kills have a %d%%\nchance to repair 1 HP"), N); break;
	case EScrapPerk::ChickenGold: Perk = FString::Printf(TEXT("Turns your robot chicken gold.\nIt drops %d bolt every second"), N); break;
	case EScrapPerk::KillHP: Perk = FString::Printf(TEXT("+%d Max HP for every\n%d kills"), N, UScrapBalance::Get().KillsPerHP); break;
	case EScrapPerk::KitPower: Perk = FString::Printf(TEXT("Repair kits heal\n%d%% more"), N); break;
	case EScrapPerk::Execute: Perk = FString::Printf(TEXT("Hits finish off normal\nenemies below %d%% health"), N); break;
	case EScrapPerk::BoltZap: Perk = FString::Printf(TEXT("Picking up a bolt has a %d%%\nchance to zap an enemy"), N); break;
	case EScrapPerk::Hoard: Perk = FString::Printf(TEXT("+1%% Damage for every 10\nbolts you hold (Max %d%%)"), N); break;
	case EScrapPerk::Loner: Perk = FString::Printf(TEXT("+%d%% Damage for every\nempty weapon slot"), N); break;
	case EScrapPerk::Momentum: Perk = FString::Printf(TEXT("+%d%% Damage while\nmoving"), N); break;
	case EScrapPerk::FirstBlood: Perk = FString::Printf(TEXT("+%d%% damage to enemies\nat full health, except bosses"), N); break;
	case EScrapPerk::SlowHit: Perk = FString::Printf(TEXT("Hits have a %d%% chance\nto slow"), N); break;
	case EScrapPerk::DoubleBolt: Perk = FString::Printf(TEXT("%d%% chance that a bolt\ncounts twice"), N); break;
	case EScrapPerk::CritBlast: Perk = FString::Printf(TEXT("Critical hits have a %d%%\nchance to explode"), N); break;
	case EScrapPerk::RerollPower: Perk = FString::Printf(TEXT("Each paid reroll: +%d%% Damage\nnext round (Max 60%%)"), N); break;
	case EScrapPerk::Airstrike:
		Perk = FString::Printf(TEXT("Shells an enemy\nevery %.0f seconds"), UScrapBalance::Get().AirstrikeSeconds / FMath::Max(1, N));
		break;
	case EScrapPerk::HazardProof: Perk = FString::Printf(TEXT("%d%% less damage from traps\nand burning or toxic ground"), N); break;
	case EScrapPerk::BurnPower: Perk = FString::Printf(TEXT("Your fires burn\n%d%% hotter"), N); break;
	case EScrapPerk::TrapPower: Perk = FString::Printf(TEXT("Traps hurt enemies\n%d%% more"), N); break;
	case EScrapPerk::Glow:
		Perk = N == 1 ? FString(TEXT("You glow, which burns\nenemies near you"))
					  : FString::Printf(TEXT("You glow %d times\nas bright, which burns enemies"), N);
		break;
	case EScrapPerk::BlastPower: Perk = FString::Printf(TEXT("Your explosions deal +%d%%\nand reach further"), N); break;
	case EScrapPerk::Trail:
		Perk =
			N == 1 ? FString(TEXT("Your footprints burn.\nOnly enemies feel it")) : FString::Printf(TEXT("Your footprints burn\n%d times as hot"), N);
		break;
	case EScrapPerk::Crowd: Perk = FString::Printf(TEXT("+%d%% Damage for each enemy\nnear you (up to %d)"), N, MostNearby); break;
	case EScrapPerk::Aura: Perk = FString::Printf(TEXT("Enemies near you are\n%d%% slower"), N); break;
	default: break;
	}
	if (!Perk.IsEmpty()) Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + Perk;
	if (!Item.IsLucky()) return Out;
	FString Name = StatName(Item.LuckStat);
	Name.RemoveFromStart(TEXT("% "));
	if (Item.LuckStat == EScrapStat::Engineering) Name += TEXT(" and gadgets");
	return Out + FString::Printf(TEXT("%sShop offers %s\n%.0f%% more often"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), *Name, Item.LuckAmount);
}
