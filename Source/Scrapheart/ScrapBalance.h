#pragma once

#include "Engine/DeveloperSettings.h"
#include "ScrapTypes.h"
#include "ScrapBalance.generated.h"

/** Every tunable number. Values live in Config/DefaultGame.ini. */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Scrapheart Balance"))
class SCRAPHEART_API UScrapBalance : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UScrapBalance& Get() { return *GetDefault<UScrapBalance>(); }

	const FScrapWeaponDef* FindWeapon(FName Id) const;
	const FScrapItemDef* FindItem(FName Id) const;
	const FScrapCharacterDef* FindCharacter(FName Id) const;
	const FScrapSpecialDef* FindSpecial(FName Id) const;
	int32 FindEnemyIndex(FName Id) const;
	/** Of the game, such as 0.2. */
	static FString GetVersion();
	/** The first map when the name is unknown. */
	int32 FindMapIndex(FName Id) const;
	const FScrapMapDef& FindMap(FName Id) const;
	/** The enemy that does this one's job on a map. */
	int32 FindLocalEnemy(FName Id, const FScrapMapDef& Map) const;
	/** The easiest level when the name is unknown. */
	int32 FindLevelIndex(FName Id) const;
	/** Reads a per-tier list, repeating the last value if it is short. */
	static float ForTier(const TArray<float>& Values, int32 Tier);

	/** Problems that would break a run; empty when the data is sound. */
	TArray<FString> Validate() const;

	UPROPERTY(config, EditAnywhere, Category = "Player") float BaseMaxHP = 20.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") float BaseMoveSpeed = 620.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") float JumpSpeed = 520.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") float PickupRadius = 260.f;
	/** Harvest every clanker starts with, in percent. */
	UPROPERTY(config, EditAnywhere, Category = "Player") float BaseHarvest = 40.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") float ArmorHalfPoint = 15.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") float MaxDodge = 50.f;
	UPROPERTY(config, EditAnywhere, Category = "Player") int32 MaxWeapons = 6;

	UPROPERTY(config, EditAnywhere, Category = "View") float ArenaHalfSize = 2200.f;
	UPROPERTY(config, EditAnywhere, Category = "View") float TopDownDistance = 1900.f;
	UPROPERTY(config, EditAnywhere, Category = "View") float TopDownPitch = -62.f;
	UPROPERTY(config, EditAnywhere, Category = "View") float FirstPersonFOV = 95.f;
	UPROPERTY(config, EditAnywhere, Category = "View") float MouseSensitivity = 1.f;
	UPROPERTY(config, EditAnywhere, Category = "View") float FirstPersonRangeMultiplier = 1.8f;
	UPROPERTY(config, EditAnywhere, Category = "View") int32 TargetRenderHeight = 1080;

	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 ShopSlots = 5;
	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 RerollBaseCost = 2;
	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 RerollCostStep = 2;
	UPROPERTY(config, EditAnywhere, Category = "Shop") float PriceGrowthPerRound = 0.12f;
	UPROPERTY(config, EditAnywhere, Category = "Shop") float WeaponSellFraction = 0.4f;
	UPROPERTY(config, EditAnywhere, Category = "Shop") float ShopWeaponChance = 0.25f;
	/** The shops after the first few rounds always show at least this many weapons. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 EarlyShops = 3;
	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 EarlyShopWeapons = 2;
	/** After this round you pick one of three random specials. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") int32 SpecialRound = 10;
	UPROPERTY(config, EditAnywhere, Category = "Shop") float SpecialMinSeconds = 28.f;
	/** How often a lucky item turns up compared with a normal one. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") float LuckyItemWeight = 0.35f;
	/** Seconds between shots with the rapid fire cheat. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") float RapidFireCooldown = 0.07f;
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<FScrapTierChance> TierChances;
	/** Weapons have odds of their own, which keep growing to the last round. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<FScrapTierChance> WeaponTierChances;
	/** How much more of Melee, Ranged, Fire and Engineering a weapon uses at each tier. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<float> WeaponTierShare;
	/** Fire each second for every point of Fire, for everything of yours that burns. */
	UPROPERTY(config, EditAnywhere, Category = "Shop") float BurnPerFire = 0.4f;
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<float> WeaponTierDamage;
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<float> WeaponTierPrice;
	UPROPERTY(config, EditAnywhere, Category = "Shop") TArray<float> UpgradeTierScale;

	/** The view is fixed for a whole run, so each can have its own difficulty. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") FScrapDifficulty FirstPersonDifficulty;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") FScrapDifficulty OverheadDifficulty;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float SpawnWarningSeconds = 0.9f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float SpawnMinPlayerDistance = 650.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyAttackCooldown = 0.8f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyBiteWindup = 0.28f;
	/** Shockwaves are hard to jump, so one that hits only costs this share of the attack. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float ShockwaveDamage = 0.6f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EliteHPMultiplier = 9.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EliteDamageMultiplier = 1.4f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EliteScale = 1.7f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") int32 EliteBolts = 14;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float BossEnrageSeconds = 110.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float RepairKitChance = 0.02f;
	/** Mystery boxes dropped by evil clankers in a round, on average. A round with none is always followed by one with. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyBoxesPerRound = 0.4f;
	/** Seconds between them once the clock counts up. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyBoxEndlessSeconds = 75.f;
	/** Compounding growth per round, on top of each enemy's own per-round numbers. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyHPGrowth = 0.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float EnemyDamageGrowth = 0.f;
	/** Extra growth for every round after this one, up to the last, so a strong build is still tested late on. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") int32 LateFromRound = 10;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float LateHPGrowth = 0.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float LateDamageGrowth = 0.f;
	/** Break rounds have fewer enemies, so each pays out more often. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float BreakBoltChance = 1.f;
	/** Later crowds are bigger, so each enemy pays out less often. */
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float BoltChanceLostPerRound = 0.f;
	UPROPERTY(config, EditAnywhere, Category = "Enemies") float BoltChanceMin = 1.f;

	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapWeaponDef> Weapons;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapSetDef> Sets;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapAchievementDef> Achievements;
	const FScrapSetDef* FindSet(FName Id) const { return Sets.FindByPredicate([Id](const FScrapSetDef& D) { return D.Id == Id; }); }

	/** Bolt Bandits: chance for one to visit a round, from this round on. */
	UPROPERTY(config, EditAnywhere, Category = "Bandits") FName BanditEnemy = "Bandit";
	UPROPERTY(config, EditAnywhere, Category = "Bandits") float BanditChance = 0.15f;
	UPROPERTY(config, EditAnywhere, Category = "Bandits") int32 BanditFromRound = 2;
	UPROPERTY(config, EditAnywhere, Category = "Bandits") float BanditBoltsPerRound = 1.5f;

	/** Enemy Damage never goes below this share of normal. */
	UPROPERTY(config, EditAnywhere, Category = "Player") float EnemyDamageFloor = 0.25f;

	/** Data centers: how many a round, and what is inside. */
	UPROPERTY(config, EditAnywhere, Category = "Data centers") FName DataCenterEnemy = "DataCenter";
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float DataCentersPerRound = 3.f;
	UPROPERTY(config, EditAnywhere, Category = "Data centers") int32 DataCentersAtOnce = 6;
	/** Seconds between them once the clock counts up. */
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float DataCenterEndlessSeconds = 22.f;
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float DataCenterBoltsPerRound = 0.35f;
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float DataCenterBoxChance = 0.12f;
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float DataCenterRepairChance = 0.3f;
	UPROPERTY(config, EditAnywhere, Category = "Data centers") int32 ServerTurretsMax = 8;
	/** Share of an item's shop price paid for recycling it. */
	UPROPERTY(config, EditAnywhere, Category = "Data centers") float RecycleFraction = 0.4f;
	/** Real enemies, without the scenery. */
	int32 CountEnemyKinds() const { int32 N = 0; for (const FScrapEnemyDef& E : Enemies) N += !E.IsProp(); return N; }

	/** Gun, fire, medic, laser and rocket, in that order. They only grow with Engineering. */
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") TArray<FScrapTurretDef> Turrets;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float MineDamage = 18.f;
	/** % of Engineering added to each mine. */
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float MineShare = 200.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float MineSeconds = 5.f;
	/** Damage in round 1, and what each round adds. */
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float ChickenDamage = 9.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float ChickenDamagePerRound = 3.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float ChickenCooldown = 0.5f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float ChickenRunSpeed = 760.f;
	/** It never chases things further from you than this. */
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float ChickenRange = 1150.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float AirstrikeSeconds = 6.f;
	/** Blades, shells, traps and zaps also get this much of Engineering, in percent. Footprints and glowing get it of Fire. */
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float GadgetShare = 100.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") int32 KillsPerHP = 40;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float OrbitDamage = 5.f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") float OrbitDamagePerRound = 2.2f;
	UPROPERTY(config, EditAnywhere, Category = "Gadgets") int32 InterestMax = 40;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapItemDef> Items;
	/** For the marks in the stats panel. Tools/Goals.py writes them. */
	UPROPERTY(config, EditAnywhere, Category = "Levels") TArray<FScrapStatGoal> StatGoals;
	/** Small buffs offered on a level up. */
	UPROPERTY(config, EditAnywhere, Category = "Levels") TArray<FScrapStatMod> LevelUps;
	/** Level N takes (N + LevelBase) squared points. A kill is worth 1. */
	UPROPERTY(config, EditAnywhere, Category = "Levels") float LevelBase = 2.f;
	UPROPERTY(config, EditAnywhere, Category = "Levels") float EliteXP = 10.f;

	/** Records are kept apart for each of these. */
	UPROPERTY(config, EditAnywhere, Category = "Endless") TArray<FScrapLevelDef> DifficultyLevels;
	/** Share of a level's extra strength felt in round 1, and the round where all of it is. */
	UPROPERTY(config, EditAnywhere, Category = "Endless") float DifficultyEaseStart = 0.2f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") int32 DifficultyFullRound = 12;
	/** After round 20: seconds until enemies are one round stronger. */
	UPROPERTY(config, EditAnywhere, Category = "Endless") float EndlessSecondsPerRound = 30.f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") int32 NeverEndingBolts = 1000;
	UPROPERTY(config, EditAnywhere, Category = "Endless") int32 NeverEndingShopRound = 10;
	UPROPERTY(config, EditAnywhere, Category = "Endless") float NeverEndingStartRound = 5.f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") float NeverEndingSecondsPerRound = 25.f;
	/** Extra growth for each round of strength past 20. */
	UPROPERTY(config, EditAnywhere, Category = "Endless") float EndlessHPGrowth = 0.06f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") float EndlessDamageGrowth = 0.06f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") float EndlessSpawnGrowth = 0.05f;
	UPROPERTY(config, EditAnywhere, Category = "Endless") int32 EndlessMaxAlive = 130;
	UPROPERTY(config, EditAnywhere, Category = "Endless") float EndlessEliteSeconds = 30.f;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapSpecialDef> Specials;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapCharacterDef> Characters;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapEnemyDef> Enemies;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapRoundDef> Rounds;
	UPROPERTY(config, EditAnywhere, Category = "Content") TArray<FScrapMapDef> Maps;
};
