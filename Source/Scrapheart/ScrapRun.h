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
	static constexpr int32 MaxLeechPerSecond = 7; // health from life steal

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
	bool HoldsBoth() const;
	int32 GetShopRound() const { return ShopRound; }
	/** The kind of turret a weapon builds at this tier: gun, fire, laser, then rocket. */
	static EScrapSentry TurretOfTier(int32 Tier);
	/** Seconds between two mines of a weapon that leaves them. */
	static float MineWait(const FScrapWeaponDef& Weapon, int32 Tier);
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
	TOptional<float> GetStatCap(EScrapStat Stat) const;
	/** The most Dodge that counts for this clanker. */
	float GetMaxDodge() const;
	bool IsCapped(EScrapStat Stat) const;
	/** What part of an item or a level up would be wasted, or nothing. */
	FString CapWarning(const TArray<FScrapStatMod>& Mods, float Scale = 1.f) const;
	FString CapWarning(const FScrapItemDef& Item) const;
	/** Melee, Ranged, Fire and Engineering: points that weapons and gadgets add to their hits. */
	static bool IsPoints(EScrapStat Stat) { return Stat == EScrapStat::Melee || Stat == EScrapStat::Ranged || Stat == EScrapStat::Fire || Stat == EScrapStat::Engineering; }
	/** Turrets, mines and everything else that Engineering makes stronger. */
	static bool IsGadget(EScrapPerk Perk);
	/** False when nothing you have would get stronger from it. */
	bool UsesStat(EScrapStat Stat) const;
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
	/** A random item that may be offered now, or null. */
	const FScrapItemDef* PickItem(int32 Tier, bool bSkipShelf);
	bool PickLevelChoice(int32 Index);

	// Special: charges with damage, starts empty each round, and can be used again and again.
	const FScrapSpecialDef* GetSpecial() const;
	void BeginRound(int32 Round);
	/** Makes the special need more damage as endless goes on, without losing the charge. */
	void SetFightRound(int32 Round) { FightRound = Round; }
	int32 GetFreeRerolls() const { return FreeRerolls; }
	void GiveGrace(float Now, float Seconds) { InvulnerableUntil = FMath::Max(InvulnerableUntil, Now + Seconds); }
	/** Damage that fills it this round. */
	float GetChargeNeeded() const;
	/** However much damage you do, charging takes at least this many seconds. */
	float GetChargeSeconds() const;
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
	void TickSpecial(float DeltaSeconds) { if (SpecialLeft > 0.f) SpecialLeft = FMath::Max(0.f, SpecialLeft - DeltaSeconds); else ChargeTime += DeltaSeconds; }
	bool IsSpecialActive(EScrapSpecial Kind) const;

	// Shop. Round is 1-based and is the round just finished.
	void OpenShop(int32 Round);
	int32 GetRerollCost() const;
	bool TryReroll();
	EScrapBuyResult TryBuy(int32 OfferIndex);
	/** Whether TryBuy would work: enough bolts, and room for it. */
	bool CanBuy(int32 OfferIndex) const;
	/** The card closest to this one that can be bought, the right one when two are as close, or INDEX_NONE. */
	int32 FindNextCard(int32 From) const;
	/** Hands over what a card shows, without paying. Forced, it swaps out the weakest weapon or the current special when there is no room. */
	EScrapBuyResult Grant(const FScrapOffer& Offer, bool bForce = false);
	/** Percent more often that cards raising this stat turn up. */
	float GetFavor(EScrapStat Stat) const;
	void ToggleLock(int32 OfferIndex);
	/** Writes the shelf to the play log. */
	void TellShelf() const;
	bool SellWeapon(int32 WeaponIndex);
	int32 GetSellValue(int32 WeaponIndex) const;
	/** Two of the same weapon at the same tier become one of the next tier. */
	bool CanCombine(int32 WeaponIndex) const;
	bool TryCombine(int32 WeaponIndex);
	/** Chance that a card is at least this tier. Weapons have odds of their own. */
	float GetTierChance(int32 Tier, bool bWeapon = false) const;

	static FString FormatTime(float Seconds);
	static FString StatName(EScrapStat Stat);
	/** RegenScale is the clanker's own, for cards shown during a run. */
	/** How much of a stat winning builds have in a round. False if there is nothing to say about it, such as for a stat you cannot use. */
	bool GetGoal(EScrapStat Stat, int32 Round, float& Low, float& High) const;
	/** -1 is less than winning builds have, 0 about as much, 1 more. */
	static int32 CompareGoal(float Has, float Low, float High) { return Has < Low ? -1 : Has > High ? 1 : 0; }
	/** A stat as the stats panel shows it: without what is behind the point. The game itself keeps counting with all of it. */
	static int32 Shown(float Amount) { return FMath::TruncToInt(Amount + (Amount < 0.f ? -0.001f : 0.001f)); }
	static FString DescribeMods(const TArray<FScrapStatMod>& Mods, float Scale = 1.f, float RegenScale = 1.f);
	static FString DescribeItem(const FScrapItemDef& Item, float RegenScale = 1.f);
	/** The same for this clanker, with how many weapons count for it right now. */
	FString DescribeForMe(const FScrapItemDef& Item) const;
	/** What else would change if you took this, because of items that turn one stat into another. An item that would give nothing right now is listed with 0. */
	TArray<FScrapStatMod> GetLinked(const TArray<FScrapStatMod>& Mods, const FScrapItemDef* Item = nullptr) const;
	static FString DescribePerk(EScrapPerk Perk, float Amount);
	static float WeaponDamage(const FScrapWeaponDef& Weapon, int32 Tier);
	/** Percent of a stat that one hit of it gets. */
	static float WeaponShare(const FScrapWeaponDef& Weapon, int32 Tier, EScrapStat Stat);
	/** One hit before % Damage: the weapon and its share of your points. Plus asks what more of a stat would do. */
	float GetBaseHit(const FScrapWeaponDef& Weapon, int32 Tier, EScrapStat Plus = EScrapStat::Count, float Amount = 0.f) const;
	/** Fire each second on whoever it hits, also before % Damage. */
	float GetBaseBurn(const FScrapWeaponDef& Weapon, int32 Tier, EScrapStat Plus = EScrapStat::Count, float Amount = 0.f) const;
	/** One hit, or one repair, of a turret. Only Engineering and Fire count. */
	float GetTurretHit(const FScrapTurretDef& Turret, float Strength = 1.f, EScrapStat Plus = EScrapStat::Count, float Amount = 0.f) const;
	float GetMineHit(EScrapStat Plus = EScrapStat::Count, float Amount = 0.f) const;
	/** % of its damage a shot loses with every enemy it goes through. */
	float GetPierceLoss(const FScrapWeaponDef& Weapon) const { return FMath::Clamp(Weapon.PierceLoss * (1.f - GetPerk(EScrapPerk::PierceKeep) / 100.f), 0.f, 100.f); }
	/** What one hit of it does with your stats, before crits. */
	float GetWeaponDamage(const FScrapWeaponDef& Weapon, int32 Tier) const;
	/** How far it reaches with your stats. The Range stat counts half for hand weapons. */
	float GetWeaponReach(const FScrapWeaponDef& Weapon) const { return Weapon.Range * (Weapon.IsMelee() ? FMath::Lerp(1.f, GetRangeMultiplier(), 0.5f) : GetRangeMultiplier()); }
	/** Attacks a second with your stats. */
	float GetWeaponRate(const FScrapWeaponDef& Weapon) const { return 1.f / FMath::Max(0.01f, Weapon.Cooldown * GetCooldownMultiplier()); }

	FName CharacterId;
	/** Decides which map-only things are for sale. */
	FName MapId;
	float HP = 0.f;
	int32 Bolts = 0;
	int32 Kills = 0;
	int32 Level = 0;
	float XP = 0.f; // towards the next level
	int32 PendingLevels = 0;
	bool bNoPauses = false; // in endless after a win: no level ups and no mystery boxes. Never Ending mode keeps both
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
	/** The same items, the one you got last at the end. Another copy moves its item to the end. */
	TArray<FName> ItemOrder;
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
	/** Takes back the bolts, experience and health that this round brought in, for when it is played again. */
	void UndoRound();
	int32 RunRerolls = 0; // paid ones, this run
	int32 GetEmptySlots() const { return FMath::Max(0, GetMaxWeapons() - Weapons.Num()); }
	/** Told about every choice in the shop and between rounds, for the play log. Gets a name and the inside of a JSON object. */
	TFunction<void(const TCHAR*, const FString&)> OnNote;
	int32 Bubbles = 0; // hits that will still be blocked this round

private:
	void Tell(const TCHAR* What, const FString& Fields = FString()) const { if (OnNote) OnNote(What, Fields); }
	void RefreshSets() const;
	mutable float SetStats[static_cast<int32>(EScrapStat::Count)] = {};
	mutable float Unlinked[static_cast<int32>(EScrapStat::Count)] = {}; // every stat before items that turn one into another
	mutable TArray<FScrapOwnedWeapon> SetsFor;
	mutable FName SetsForCharacter;
	mutable bool bSetsOld = true;
	float Perks[static_cast<int32>(EScrapPerk::Count)] = {};
	int32 FreeRerolls = 0;
	int32 LevelRerolls = 0; // on this visit to the level up screen
	void PayReroll(int32 Cost);
	float RerollBonus = 0.f; // % damage until the end of the next round
	int32 KillsTowardsHP = 0;
	struct FRoundStart { int32 Bolts = 0, BoltsEarned = 0, Level = 0, PendingLevels = 0, KillsTowardsHP = 0; float XP = 0.f; };
	FRoundStart Before; // as it was when the round began
	float RoundKillHP = 0.f; // max health from kills this round
	void RollOffers();
	int32 RollTier(bool bWeapon = false);
	/** Adds up every owned item that turns one thing into another. Base is every stat without them. */
	void AddBuilds(const TMap<FName, int32>& Owned, const float* Base, float* Out) const;
	int32 CountBuild(const FScrapItemDef& Item, const float* Base) const;
	float CardWeight(const FScrapItemDef& Item) const;
	float FullPrice(float Base) const;
	int32 Discounted(float Full) const;
	int32 ScalePrice(float Base) const { return Discounted(FullPrice(Base)); }
	int32 FindPartner(const FScrapOwnedWeapon& Weapon, int32 Ignore) const;

	float Stats[static_cast<int32>(EScrapStat::Count)] = {};
	float Charge = 0.f;
	float ChargeTime = 0.f; // seconds it has been charging, which starts once the last use is over
	int32 FightRound = 1;
	float InvulnerableUntil = -1.f;
	float HurtBlastAt = -1.f; // not before this time
	float LeechWindow = -1.f;
	int32 LeechCount = 0;
	int32 ShopRound = 1;
	int32 RerollsThisShop = 0;
};
