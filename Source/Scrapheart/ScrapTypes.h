#pragma once

#include "CoreMinimal.h"
#include "ScrapTypes.generated.h"

UENUM()
enum class EScrapStat : uint8
{
	MaxHP,
	Regen,       // HP per 10 seconds
	LifeSteal,   // % chance per hit to heal 1
	Damage,      // %
	AttackSpeed, // %
	CritChance,  // %
	Range,       // %
	Armor,
	Dodge,       // %
	Speed,       // %
	Magnet,      // % pickup radius
	Luck,        // % better shop tiers
	Salvage,     // bolts at the end of each round
	Thorns,      // damage to whatever hits you
	Volatile,    // % chance a scrapped enemy explodes
	Pierce,      // extra enemies each shot passes through
	ExtraLives,
	Count UMETA(Hidden)
};

UENUM()
enum class EScrapPhase : uint8 { MainMenu, Combat, RoundClear, Shop, GameOver, Victory, LevelUp };

/** Added to the save file, so only add new ones at the end. */
UENUM()
enum class EScrapMode : uint8 { Rounds, NeverEnding };

UENUM()
enum class EScrapOfferKind : uint8 { Weapon, Item, Upgrade, Special };

/** What a special does once it is charged. */
UENUM()
enum class EScrapSpecial : uint8 { Bomb, Shield, Speed, Stun, Overclock };

UENUM()
enum class EScrapBuyResult : uint8 { Bought, Combined, NotEnoughBolts, WeaponsFull, Unavailable };

UENUM()
enum class EScrapHitResult : uint8 { Ignored, Dodged, Hurt, Revived, Killed };

UENUM()
enum class EScrapGunShape : uint8 { Rifle, Smg, Shotgun, Sniper, Launcher, Welder, Saw, Flame, Fist, Needle };

UENUM()
enum class EScrapBrain : uint8 { Chase, Shooter, Charger, Bomber, Flyer, Healer, Lobber, Boss, Magnet, Saw, Siren, Boiler };

UENUM()
enum class EScrapLook : uint8 { Crab, Mite, Brute, Turret, Ram, Bomb, Drone, Medic, Mortar, Nest, Boss, Magnet, Saw, Siren, Boiler };

USTRUCT()
struct FScrapStatMod
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Stat") EScrapStat Stat = EScrapStat::MaxHP;
	UPROPERTY(EditAnywhere, Category = "Stat") float Amount = 0.f;
};

USTRUCT()
struct FScrapWeaponDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Weapon") FName Id;
	UPROPERTY(EditAnywhere, Category = "Weapon") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Weapon") FString Description;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Damage = 5.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Cooldown = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Range = 900.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float ProjectileSpeed = 3000.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float SpreadDegrees = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float CritChance = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float CritMultiplier = 2.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Pellets = 1;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Pierce = 0;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Knockback = 200.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Price = 10;
	UPROPERTY(EditAnywhere, Category = "Weapon") EScrapGunShape Shape = EScrapGunShape::Rifle;
	UPROPERTY(EditAnywhere, Category = "Weapon") float ShotRadius = 10.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float ExplosionRadius = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Chains = 0;
	UPROPERTY(EditAnywhere, Category = "Weapon") float BurnPerSecond = 0.f;
	/** Degrees a second a shot may turn towards a target. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float Homing = 0.f;
	/** First shop that may sell it. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 MinRound = 1;
	UPROPERTY(EditAnywhere, Category = "Weapon") FLinearColor Color = FLinearColor::White;
};

USTRUCT()
struct FScrapItemDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Item") FName Id;
	UPROPERTY(EditAnywhere, Category = "Item") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Item") FString Description;
	UPROPERTY(EditAnywhere, Category = "Item") bool bUpgrade = false;
	UPROPERTY(EditAnywhere, Category = "Item") int32 Price = 10;
	UPROPERTY(EditAnywhere, Category = "Item") int32 Tier = 1;
	UPROPERTY(EditAnywhere, Category = "Item") int32 MaxOwned = 0;
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> Mods;
	/** Lucky items: cards that raise this stat turn up this many percent more often. */
	UPROPERTY(EditAnywhere, Category = "Item") EScrapStat LuckStat = EScrapStat::Count;
	UPROPERTY(EditAnywhere, Category = "Item") float LuckAmount = 0.f;
	bool IsLucky() const { return LuckAmount > 0.f && LuckStat != EScrapStat::Count; }
};

/** One of the three things on offer after a level up. */
struct FScrapLevelChoice
{
	FScrapStatMod Mod;
	int32 Tier = 1;
};

/** A power that charges as you deal damage. A run can own one. */
USTRUCT()
struct FScrapSpecialDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Special") FName Id;
	UPROPERTY(EditAnywhere, Category = "Special") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Special") FString Description;
	UPROPERTY(EditAnywhere, Category = "Special") EScrapSpecial Kind = EScrapSpecial::Bomb;
	/** Seconds it lasts. */
	UPROPERTY(EditAnywhere, Category = "Special") float Duration = 0.f;
	/** Extra move or attack speed, in percent. */
	UPROPERTY(EditAnywhere, Category = "Special") float Power = 0.f;
	/** Multiplies the damage each round asks for. */
	UPROPERTY(EditAnywhere, Category = "Special") float ChargeScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Special") int32 Price = 40;
	UPROPERTY(EditAnywhere, Category = "Special") FString Picture;
	UPROPERTY(EditAnywhere, Category = "Special") FLinearColor Color = FLinearColor::White;
};

/** Multipliers for everything the enemies do. 1 leaves them alone. */
USTRUCT()
struct FScrapDifficulty
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Difficulty") float EnemyHP = 1.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float EnemyDamage = 1.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float EnemySpeed = 1.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float EnemyCount = 1.f;
};

USTRUCT()
struct FScrapMiniBoss
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 Round = 10;
	UPROPERTY(EditAnywhere, Category = "Difficulty") FName Enemy;
};

/** One of the levels you pick before a 20 round run. */
USTRUCT()
struct FScrapLevelDef
{
	GENERATED_BODY()
	/** Records are saved under this, so never rename it. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") FName Id;
	UPROPERTY(EditAnywhere, Category = "Difficulty") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Difficulty") FString Description;
	/** On top of the numbers for each view. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") FScrapDifficulty Enemies;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float Score = 1.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") TArray<FScrapMiniBoss> MiniBosses;
	/** Added to later rounds that already have pink elites. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 ExtraElites = 0;
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 ExtraElitesFromRound = 9;
	/** Seconds between showers of falling scrap. 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") float ScrapfallSeconds = 0.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 ScrapfallFromRound = 5;
	/** In the last seconds of a round, enemies arrive this many times faster. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") float RushSeconds = 0.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float RushScale = 2.f;
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 RushFromRound = 7;
	/** The boss fights as if it were already below half health. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") bool bAngryBoss = false;
};

USTRUCT()
struct FScrapCharacterDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Character") FName Id;
	UPROPERTY(EditAnywhere, Category = "Character") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Character") FString Description;
	UPROPERTY(EditAnywhere, Category = "Character") FName StartingWeapon;
	/** 0 uses the normal limit. */
	UPROPERTY(EditAnywhere, Category = "Character") int32 MaxWeapons = 0;
	UPROPERTY(EditAnywhere, Category = "Character") int32 StartingBolts = 0;
	UPROPERTY(EditAnywhere, Category = "Character") TArray<FScrapStatMod> Mods;
	UPROPERTY(EditAnywhere, Category = "Character") FLinearColor Shell = FLinearColor::White;
	UPROPERTY(EditAnywhere, Category = "Character") FLinearColor Trim = FLinearColor::White;
};

USTRUCT()
struct FScrapTierChance
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Shop") int32 StartRound = 1;
	UPROPERTY(EditAnywhere, Category = "Shop") float PerRound = 0.f;
	UPROPERTY(EditAnywhere, Category = "Shop") float Max = 0.f;
};

USTRUCT()
struct FScrapEnemyDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Enemy") FName Id;
	UPROPERTY(EditAnywhere, Category = "Enemy") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Enemy") FString Description;
	/** Has its own name, health bar and reward, and only comes on harder difficulties. */
	UPROPERTY(EditAnywhere, Category = "Enemy") bool bMiniBoss = false;
	/** Below 1, another enemy from the round often comes instead. */
	UPROPERTY(EditAnywhere, Category = "Enemy") float SpawnChance = 1.f;
	/** Most of this kind in the arena at once. 0 = no limit. */
	UPROPERTY(EditAnywhere, Category = "Enemy") int32 MaxAlive = 0;
	/** Healers only: share of its health each friend gets back, and how far it reaches. */
	UPROPERTY(EditAnywhere, Category = "Enemy") float HealFraction = 0.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float HealRadius = 450.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float HP = 10.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float HPPerRound = 2.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Damage = 1.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float DamagePerRound = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Speed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Radius = 45.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Height = 90.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") int32 Bolts = 1;
	UPROPERTY(EditAnywhere, Category = "Enemy") float KnockbackTaken = 1.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") EScrapBrain Brain = EScrapBrain::Chase;
	UPROPERTY(EditAnywhere, Category = "Enemy") EScrapLook Look = EScrapLook::Crab;
	UPROPERTY(EditAnywhere, Category = "Enemy") float GroupScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float AttackInterval = 2.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float PreferredRange = 700.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float ShotSpeed = 700.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float BlastRadius = 0.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Hover = 0.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") FName SpawnOnDeath;
	UPROPERTY(EditAnywhere, Category = "Enemy") int32 SpawnOnDeathCount = 0;
	UPROPERTY(EditAnywhere, Category = "Enemy") FLinearColor Color = FLinearColor::Red;
};

USTRUCT()
struct FScrapRoundDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Round") float Duration = 30.f;
	UPROPERTY(EditAnywhere, Category = "Round") float SpawnInterval = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Round") int32 GroupMin = 1;
	UPROPERTY(EditAnywhere, Category = "Round") int32 GroupMax = 3;
	UPROPERTY(EditAnywhere, Category = "Round") int32 MaxAlive = 40;
	UPROPERTY(EditAnywhere, Category = "Round") TArray<FName> Enemies;
	UPROPERTY(EditAnywhere, Category = "Round") int32 Elites = 0;
	UPROPERTY(EditAnywhere, Category = "Round") FName Boss;
	/** Damage that charges a special once. */
	UPROPERTY(EditAnywhere, Category = "Round") float SpecialDamage = 1000.f;
};

struct FScrapOffer
{
	EScrapOfferKind Kind = EScrapOfferKind::Item;
	FName Id;
	int32 Price = 0;
	int32 Tier = 1;
	bool bSold = false;
	bool bLocked = false;
};

struct FScrapOwnedWeapon
{
	FName Id;
	int32 Tier = 1;
	bool operator==(const FScrapOwnedWeapon& Other) const { return Id == Other.Id && Tier == Other.Tier; }
};
