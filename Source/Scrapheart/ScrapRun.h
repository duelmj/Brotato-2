#pragma once

#include "Math/RandomStream.h"
#include "ScrapTypes.h"
#include "UObject/Object.h"
#include "ScrapRun.generated.h"

/** One attempt at the game: health, bolts, gear, stats and the shop. No visuals, so it can be tested alone. */
UCLASS()
class SCRAPHEART_API UScrapRun : public UObject
{
	GENERATED_BODY()
	friend class AScrapBot; // it shops with the same numbers

public:
	static constexpr int32 MaxTier = 4;
	static constexpr float MaxSpeedScale = 1.9f;
	static constexpr int32 MaxLeechPerSecond = 4; // health from life steal

	void StartRun(int32 Seed, FName CharacterId = NAME_None);
	const FScrapCharacterDef& GetCharacter() const;

	// Stats
	/** Everything together, with the bonuses from weapon sets. */
	float GetStat(EScrapStat Stat) const { RefreshSets(); return Stats[static_cast<int32>(Stat)] + SetStats[static_cast<int32>(Stat)]; }
	/** Without the part that comes and goes with your weapons. */
	float GetOwnStat(EScrapStat Stat) const { return Stats[static_cast<int32>(Stat)]; }
	float GetPerk(EScrapPerk Perk) const { return Perks[static_cast<int32>(Perk)]; }
	/** Weapons held from one set. */
	int32 GetSetCount(FName Set) const;
	/** What the sets in use give right now, one line each. */
	FString DescribeSets() const;
	/** The bonus for holding this many of a set, one line each. */
	FString DescribeSetBonus(const FScrapSetDef& Set, int32 Held) const;
	static FString SetNames(const FScrapWeaponDef& Weapon);
	/** Damage scale for sentries, mines and blades. */
	float GetGadgetMultiplier() const;
	/** Changes the level without handing out any upgrades. */
	void SetLevel(int32 NewLevel);
	/** Everything on the shelf was bought. */
	bool IsShelfEmpty() const;
	void AddStat(EScrapStat Stat, float Amount);
	float GetMaxHP() const;
	float GetMoveSpeed() const;
	float GetPickupRadius() const;
	/** Share of the bolts left on the floor that you still get, 0 to 1. */
	float GetHarvestPart() const { return FMath::Clamp(GetStat(EScrapStat::Harvest), 0.f, 100.f) / 100.f; }
	float GetDamageMultiplier() const;
	/** Every explosion of yours is multiplied by this once more, so it compounds with Damage. */
	float GetExplosiveMultiplier() const { return FMath::Max(0.1f, 1.f + GetStat(EScrapStat::Explosive) / 100.f); }
	float GetCooldownMultiplier() const;
	float GetRangeMultiplier() const;
	float GetDamageTakenMultiplier() const;
	/** How many times over a build item counts right now. */
	int32 GetBuildSteps(const FScrapItemDef& Item) const;
	/** What the Enemy Damage stat does to every hit, before armor. */
	float GetEnemyDamageMultiplier() const;
	/** True when this much of a stat is a good thing. */
	static bool IsGood(EScrapStat Stat, float Amount) { return Stat == EScrapStat::EnemyDamage ? Amount < 0.f : Amount > 0.f; }
	/** Where more of a stat stops helping, if it ever does. */
	static TOptional<float> GetStatCap(EScrapStat Stat);
	bool IsCapped(EScrapStat Stat) const;
	/** What part of an item or a level up would be wasted, or nothing. */
	FString CapWarning(const TArray<FScrapStatMod>& Mods, float Scale = 1.f) const;
	FString CapWarning(const FScrapItemDef& Item, int32 Tier) const;
	/** True when more of this stat does nothing for this clanker, such as Range without any weapons. */
	bool IsWasted(EScrapStat Stat) const;
	/** True when nothing this item gives is of any use to this clanker. */
	bool IsWasted(const FScrapItemDef& Item) const;
	int32 GetMaxWeapons() const;
	/** Damage of the explosion some clankers answer a hit with, or 0. */
	float GetHurtBlast() const;
	/** True when a clanker that explodes may do so now, which starts the wait for the next one. */
	bool TakeHurtBlast(float Now);

	// Health
	EScrapHitResult TakeHit(float RawDamage, float Now, float* OutDamage = nullptr);
	void Heal(float Amount);
	void TickRegen(float DeltaSeconds);
	/** Rolls life steal for one landed hit. Healing is capped each second so fast guns do not make you immortal. */
	void OnHitLanded(float Now);
	/** Pays out salvage. Returns the amount. */
	int32 EndRound();
	void EarnBolts(int32 Amount);

	// Levels: kills fill a bar that lasts the whole run.
	/** Returns true when this kill reached a new level. */
	bool AddKill(bool bElite);
	float GetXPNeeded() const;
	/** Puts three different buffs on offer. */
	void RollLevelChoices(bool bEndless);
	/** Starts a visit to the level up screen, where rerolls begin at the lowest price again. */
	void OpenLevelUps(bool bEndless) { LevelRerolls = 0; RollLevelChoices(bEndless); }
	/** Priced like the shop's, but free rerolls are only for the shop. */
	int32 GetLevelRerollCost() const;
	bool TryLevelReroll(bool bEndless);
	/** Mystery boxes: picks the item inside, then either keeps it or turns it into bolts. */
	bool RollLoot(int32 Round);
	bool TakeLoot(bool bKeep);
	int32 GetRecycleValue() const;
	int32 PendingBoxes = 0;
	int32 DryRounds = 1; // rounds in a row without a box from an evil clanker. Starts at 1, so the first round has one
	FName LootItem;
	/** Common, Uncommon, Rare or Legendary. */
	static const TCHAR* RarityName(int32 Tier);
	/** A random item or upgrade that may be offered now, or null. */
	const FScrapItemDef* PickItem(bool bUpgrade, int32 Tier, bool bSkipShelf);
	bool PickLevelChoice(int32 Index);

	// Special: charges with damage, starts empty each round, and can be used again and again.
	const FScrapSpecialDef* GetSpecial() const;
	void BeginRound(int32 Round);
	/** Makes the special need more damage as endless goes on, without losing the charge. */
	void SetFightRound(int32 Round) { FightRound = Round; }
	void GiveGrace(float Now, float Seconds) { InvulnerableUntil = FMath::Max(InvulnerableUntil, Now + Seconds); }
	/** Damage that fills it this round. */
	float GetChargeNeeded() const;
	/** 0 to 1. */
	float GetChargePart() const;
	bool IsSpecialReady() const { return !Special.IsNone() && Charge >= GetChargeNeeded(); }
	/** Returns true at the moment it becomes ready. */
	bool ChargeSpecial(float Damage);
	/** Spends the charge and starts the effect. False when it is not ready. */
	bool UseSpecial();
	/** Three different ones, at random. There is no reroll. */
	void RollSpecials();
	bool PickSpecial(int32 Index);
	void TickSpecial(float DeltaSeconds) { SpecialLeft = FMath::Max(0.f, SpecialLeft - DeltaSeconds); }
	bool IsSpecialActive(EScrapSpecial Kind) const;

	// Shop. Round is 1-based and is the round just finished.
	void OpenShop(int32 Round);
	int32 GetRerollCost() const;
	bool TryReroll();
	EScrapBuyResult TryBuy(int32 OfferIndex);
	/** Whether TryBuy would work: enough bolts, and room for it. */
	bool CanBuy(int32 OfferIndex) const;
	/** Hands over what a card shows, without paying. Forced, it swaps out the weakest weapon or the current special when there is no room. */
	EScrapBuyResult Grant(const FScrapOffer& Offer, bool bForce = false);
	/** Percent more often that cards raising this stat turn up. */
	float GetFavor(EScrapStat Stat) const;
	void ToggleLock(int32 OfferIndex);
	bool SellWeapon(int32 WeaponIndex);
	int32 GetSellValue(int32 WeaponIndex) const;
	/** Two of the same weapon at the same tier become one of the next tier. */
	bool CanCombine(int32 WeaponIndex) const;
	bool TryCombine(int32 WeaponIndex);
	/** Chance that a card is at least this tier. */
	float GetTierChance(int32 Tier) const;

	static FString FormatTime(float Seconds);
	static FString StatName(EScrapStat Stat);
	/** RegenScale is the clanker's own, for cards shown during a run. */
	static FString DescribeMods(const TArray<FScrapStatMod>& Mods, float Scale = 1.f, float RegenScale = 1.f);
	static FString DescribeItem(const FScrapItemDef& Item, int32 Tier = 1, float RegenScale = 1.f);
	static FString DescribePerk(EScrapPerk Perk, float Amount);
	static float WeaponDamage(const FScrapWeaponDef& Weapon, int32 Tier);
	static float UpgradeScale(const FScrapItemDef& Item, int32 Tier);

	FName CharacterId;
	/** Decides which map-only things are for sale. */
	FName MapId;
	float HP = 0.f;
	int32 Bolts = 0;
	int32 Kills = 0;
	int32 Level = 0;
	float XP = 0.f; // towards the next level
	int32 PendingLevels = 0;
	TArray<FScrapLevelChoice> LevelChoices;
	int32 BoltsEarned = 0;
	float DamageDealt = 0.f;
	/** Credits damage to a weapon, or to everything else when Weapon is INDEX_NONE. */
	void NoteDamage(int32 Weapon, float Damage, bool bKill);
	float OtherDamage = 0.f; // this round, by turrets, chickens, explosions and so on
	int32 OtherKills = 0;
	float GetRoundDamage() const { float Sum = OtherDamage; for (const FScrapOwnedWeapon& W : Weapons) Sum += W.RoundDamage; return Sum; }
	int32 GetRoundKills() const { int32 Sum = OtherKills; for (const FScrapOwnedWeapon& W : Weapons) Sum += W.RoundKills; return Sum; }
	TArray<FScrapOwnedWeapon> Weapons;
	TMap<FName, int32> Items;
	TArray<FScrapOffer> Offers;
	FName Special;
	/** What the pick after round 10 offers. */
	TArray<FName> SpecialChoices;
	int32 SpecialUses = 0; // in this run
	float SpecialLeft = 0.f; // seconds the effect still lasts
	FRandomStream Rng;
	bool bStandingStill = false; // kept up to date by the player
	bool bWalking = false; // trying to move, even against a wall. Kept up to date by the player
	/** Whether weapons may be used right now. */
	bool CanAttack() const { return !GetCharacter().bStandToAttack || (bStandingStill && !bWalking); }
	int32 Nearby = 0; // enemies close by, kept up to date by the swarm
	static constexpr int32 MostNearby = 10;
	bool bHurtNext = false; // the next round starts at 1 HP
	/** Things done since they were last added to the lifetime stats. Names that start with "Best" keep the highest. */
	TMap<FName, double> Tally;
	void Count(FName What, double Amount = 1.0) { Tally.FindOrAdd(What) += Amount; }
	void Best(FName What, double Value) { double& V = Tally.FindOrAdd(What); V = FMath::Max(V, Value); }
	int32 RoundHits = 0; // times hurt this round
	int32 RunRerolls = 0; // paid ones, this run
	int32 GetEmptySlots() const { return FMath::Max(0, GetMaxWeapons() - Weapons.Num()); }
	/** Told about every choice in the shop and between rounds, for the play log. Gets a name and the inside of a JSON object. */
	TFunction<void(const TCHAR*, const FString&)> OnNote;
	int32 Bubbles = 0; // hits that will still be blocked this round

private:
	void Tell(const TCHAR* What, const FString& Fields = FString()) const { if (OnNote) OnNote(What, Fields); }
	void TellShelf() const;
	void RefreshSets() const;
	mutable float SetStats[static_cast<int32>(EScrapStat::Count)] = {};
	mutable TArray<FScrapOwnedWeapon> SetsFor;
	mutable FName SetsForCharacter;
	mutable bool bSetsOld = true;
	float Perks[static_cast<int32>(EScrapPerk::Count)] = {};
	int32 FreeRerolls = 0;
	int32 LevelRerolls = 0; // on this visit to the level up screen
	void PayReroll(int32 Cost);
	float RerollBonus = 0.f; // % damage until the end of the next round
	int32 KillsTowardsHP = 0;
	void RollOffers();
	int32 RollTier();
	float CardWeight(const FScrapItemDef& Item) const;
	int32 ScalePrice(float Base) const;
	int32 FindPartner(const FScrapOwnedWeapon& Weapon, int32 Ignore) const;

	float Stats[static_cast<int32>(EScrapStat::Count)] = {};
	float Charge = 0.f;
	int32 FightRound = 1;
	float InvulnerableUntil = -1.f;
	float HurtBlastAt = -1.f; // not before this time
	float LeechWindow = -1.f;
	int32 LeechCount = 0;
	int32 ShopRound = 1;
	int32 RerollsThisShop = 0;
};
