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
	Melee,       // points added to each hit, as far as the weapon uses them. The same goes for the next three
	Ranged,
	Fire,
	Engineering, // turrets and mines grow with nothing else
	AttackSpeed, // %
	CritChance,  // %
	Range,       // %
	Armor,
	Dodge,       // %
	Speed,       // %
	Magnet,      // % pickup radius
	Luck,        // % better shop tiers
	Salvage,     // bolts at the end of each round
	Harvest,     // % of the bolts still on the floor that you get when a round ends
	Volatile,    // % chance a scrapped enemy explodes
	Explosive,   // % on all your explosions, on top of Damage
	Pierce,      // extra enemies each shot passes through
	ExtraLives,
	EnemyDamage, // % on everything that hurts you. Lower is better
	Count UMETA(Hidden)
};

UENUM()
enum class EScrapPhase : uint8 { MainMenu, Combat, RoundClear, Shop, GameOver, Victory, LevelUp, Loot, Special };

/** Added to the save file, so only add new ones at the end. */
UENUM()
enum class EScrapMode : uint8 { Rounds, NeverEnding };

UENUM()
enum class EScrapOfferKind : uint8 { Weapon, Item, Special };
/** Kinds of turrets, in the order of UScrapBalance::Turrets. */
enum class EScrapSentry : uint8 { Gun, Fire, Medic, Laser, Rocket };

/** What a special does once it is charged. */
UENUM()
enum class EScrapSpecial : uint8 { Bomb, Shield, Speed, Stun, Overclock };

UENUM()
enum class EScrapBuyResult : uint8 { Bought, Combined, NotEnoughBolts, WeaponsFull, Unavailable };

UENUM()
enum class EScrapHitResult : uint8 { Ignored, Dodged, Hurt, Revived, Killed, Blocked };

/** How a hand weapon hits. None is a gun. */
UENUM()
enum class EScrapMelee : uint8 { None, Swing, Thrust, Slam, Spin };

/** Things an item can do besides changing stats. PerkAmount says how much, and copies add up. */
UENUM()
enum class EScrapPerk : uint8
{
	None,
	Bandits,    // % more Bolt Bandits
	StartHurt,  // the next round starts at 1 HP
	Interest,   // % of your bolts paid at the end of a round
	Sentry,     // turrets in the arena
	Mines,      // mines dropped behind you
	Orbit,      // blades that circle you
	Rage,       // % damage below half health
	Steady,     // % damage while standing still
	Bubble,     // hits blocked each round
	Kits,       // % more repair kits
	Ignite,     // % chance for a hit to start a fire
	FreeReroll, // free rerolls in each shop
	Discount,   // % off in the shop
	Learning,   // % more experience
	BigGame,    // % damage to elites and mini bosses, but not to the boss
	Chicken,       // robot chickens that fight with you
	ChickenDamage, // % more chicken damage, and a bigger chicken
	ChickenSpeed,  // % faster running and pecking
	ChickenEggs,   // exploding eggs
	ChickenFire,   // pecks set things on fire
	ChickenLaser,  // laser eyes
	ChickenBolts,  // % chance of an extra bolt from its kills
	ChickenHeal,   // % chance its kills repair 1 HP
	KillHP,     // Max HP for every so many kills
	KitPower,   // % more from repair kits
	Execute,    // scraps weak enemies outright below this % of health
	BoltZap,    // % chance a picked up bolt zaps something
	Hoard,      // % damage for bolts held, up to this much
	Loner,      // % damage for each empty weapon slot
	Momentum,   // % damage while moving
	FirstBlood, // % damage to undamaged enemies, but not to bosses and mini bosses
	SlowHit,    // % chance to slow
	DoubleBolt, // % chance a bolt counts twice
	CritBlast,  // % chance a critical hit explodes
	RerollPower, // % damage next round for each paid reroll
	Airstrike,  // shells from above
	Aura,       // slows enemies near you
	DataCenters,  // % more data centers
	ServerTurret, // broken data centers become turrets
	Boxes,        // % more mystery boxes
	HazardProof,  // % less damage from traps and burning or toxic ground
	BurnPower,    // % stronger fires on enemies
	TrapPower,    // % more damage from traps to enemies
	Glow,         // hurts everything near you
	BlastPower,   // % bigger and harder explosions of your own
	Trail,        // burning footprints that hurt enemies
	Crowd,        // % damage for each enemy near you
	ChickenGold,  // a golden chicken that drops this many bolts a second
	Unplug,       // data centers break in one hit
	Medic,        // turrets that repair you when you are near
	FireSentry,   // turrets with a short reach that set fires
	LaserSentry,  // turrets with a beam that goes through everything
	RocketSentry, // turrets with slow rockets
	TurretCrit,   // % chance for a turret or a mine to hit twice as hard
	TurretSpeed,  // % faster turrets
	PierceKeep,   // piercing shots lose this many % less of their damage
	Bounce,       // shots jump on to this many more enemies
	Mixed,        // % damage while holding melee and ranged weapons
	Count UMETA(Hidden)
};

UENUM()
enum class EScrapGunShape : uint8 { Rifle, Smg, Shotgun, Sniper, Launcher, Welder, Saw, Flame, Fist, Needle,
	Revolver, Minigun, Laser, Cooler, Bow, Hubcap, Rocket,
	Wrench, Blade, Snips, Sledge, Chainsaw, Prod, Poker, Pan, Flail, Mallet, Drill,
	Eruptor, Ladle, Nuke, Gamma, FuelRod, Spanner, Plunger };

UENUM()
enum class EScrapBrain : uint8 { Chase, Shooter, Charger, Bomber, Flyer, Healer, Lobber, Boss, Magnet, Saw, Siren, Boiler, Runner, Cloaker, Guard, Oiler, Sniper, Spawner, Roller, DataCenter };

UENUM()
enum class EScrapLook : uint8 { Crab, Mite, Brute, Turret, Ram, Bomb, Drone, Medic, Mortar, Nest, Boss, Magnet, Saw, Siren, Boiler, Bandit, Slinker, Riot, Oiler, Longshot, Hatch, Pinball, Carousel, Dredger, Rex, Landlord, DataCenter };

/** Something an evil clanker does on top of its brain. These make the same job feel different on another map. */
UENUM()
enum class EScrapTrick : uint8
{
	None,
	Pounce,    // crouches, then leaps at you
	DeathPool, // leaves burning or toxic ground where it is scrapped
	Fan,       // three shots side by side
	Trail,     // leaves burning or toxic ground behind it while it charges or rolls
	BlastPool, // its explosions do the same
	Bombs,     // drops bombs instead of shooting
	Haste,     // its repairs also hurry friends along
	Breath,    // breathes a short cone when you are close
	Triple,    // three shots in a row
	Revive,    // gets back up once
	Zigzag,
	Halve,     // breaks into two smaller copies
	Homing,    // its shots follow you for a while
	Ricochet,  // its shots bounce off the walls
	Mutate,    // its repairs make one friend bigger and tougher
	Accelerate, // faster with every bounce
	Blink      // jumps through space to reach you
};

/** What pops out of the floor on a map. */
UENUM()
enum class EScrapTrap : uint8 { None, Fire, Toxic };

USTRUCT()
struct FScrapStatMod
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Stat") EScrapStat Stat = EScrapStat::MaxHP;
	UPROPERTY(EditAnywhere, Category = "Stat") float Amount = 0.f;
};

/** What winning builds have of a stat in each round: the middle half of them lies between Low and High. */
USTRUCT()
struct FScrapStatGoal
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Stat") EScrapStat Stat = EScrapStat::MaxHP;
	UPROPERTY(EditAnywhere, Category = "Stat") TArray<float> Low;
	UPROPERTY(EditAnywhere, Category = "Stat") TArray<float> High;
};

USTRUCT()
struct FScrapPerkMod
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Stat") EScrapPerk Perk = EScrapPerk::None;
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
	/** How much of Melee, Ranged, Fire and Engineering each hit gets, in percent. */
	UPROPERTY(EditAnywhere, Category = "Weapon") TArray<FScrapStatMod> Shares;
	/** % of its damage a shot loses with every enemy it goes through. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float PierceLoss = 50.f;
	/** From this tier on every blow also pushes and slows everyone around you. 0 is never. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 WaveTier = 0;
	/** Every second hit on the same enemy does this many times the damage. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float SecondHit = 1.f;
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
	/** Hand weapons hit everything in reach. Range is that reach, and Arc is how wide a swing is, in degrees. */
	UPROPERTY(EditAnywhere, Category = "Weapon") EScrapMelee Melee = EScrapMelee::None;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Arc = 120.f;
	/** Seconds a hit slows its target. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float Slow = 0.f;
	/** Times a shot jumps on to another enemy. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Bounces = 0;
	/** The sets it belongs to. */
	UPROPERTY(EditAnywhere, Category = "Weapon") TArray<FName> Sets;
	bool IsMelee() const { return Melee != EScrapMelee::None; }
	/** A weapon for close up. The Pneumatic Fist is one too, although its punch flies like a shot. */
	bool IsHand() const { return IsMelee() || Shape == EScrapGunShape::Fist; }
	/** First shop that may sell it. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 MinRound = 1;
	/** Only sold on this map. Empty is everywhere. */
	UPROPERTY(EditAnywhere, Category = "Weapon") FName Map;
	/** Below 1 it turns up less often than other weapons. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float Weight = 1.f;
	/** Never sold below this tier. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 MinTier = 1;
	/** 0 is no limit. */
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 MaxOwned = 0;
	/** Seconds an explosion keeps burning the ground. Only enemies are hurt. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float GroundFire = 0.f;
	/** Above 0 it leaves a mine behind you every so many seconds, quicker at higher tiers. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float MineSeconds = 0.f;
	/** Above 0 it also puts a turret in the arena, of another kind at each tier. 1 is as strong as one from an item. */
	UPROPERTY(EditAnywhere, Category = "Weapon") float Turret = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") FLinearColor Color = FLinearColor::White;
};

/** A theme shared by several weapons. */
USTRUCT()
struct FScrapSetDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Set") FName Id;
	UPROPERTY(EditAnywhere, Category = "Set") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Set") FString Description;
	/** Gained for the second weapon of the set and each one after it, up to six. */
	UPROPERTY(EditAnywhere, Category = "Set") TArray<FScrapStatMod> Mods;
};

USTRUCT()
struct FScrapItemDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Item") FName Id;
	UPROPERTY(EditAnywhere, Category = "Item") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Item") FString Description;
	UPROPERTY(EditAnywhere, Category = "Item") int32 Price = 10;
	UPROPERTY(EditAnywhere, Category = "Item") int32 Tier = 1;
	UPROPERTY(EditAnywhere, Category = "Item") int32 MaxOwned = 0;
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> Mods;
	/** Its own picture. Empty uses the one for what it does. */
	UPROPERTY(EditAnywhere, Category = "Item") FString Picture;
	/** Build items: ForMods is gained for each weapon held of this kind: Melee, Gun or the Id of a set. */
	UPROPERTY(EditAnywhere, Category = "Item") FName ForEach;
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> ForMods;
	/** Build items: FromMods is gained for every FromPer of this stat. */
	UPROPERTY(EditAnywhere, Category = "Item") EScrapStat FromStat = EScrapStat::Count;
	UPROPERTY(EditAnywhere, Category = "Item") float FromPer = 0.f;
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> FromMods;
	/** No more than this many times. 0 is no limit. */
	UPROPERTY(EditAnywhere, Category = "Item") int32 FromMost = 0;
	bool IsBuild() const { return !ForMods.IsEmpty() || !FromMods.IsEmpty(); }
	/** Lucky items: cards that raise this stat turn up this many percent more often. */
	UPROPERTY(EditAnywhere, Category = "Item") EScrapStat LuckStat = EScrapStat::Count;
	UPROPERTY(EditAnywhere, Category = "Item") float LuckAmount = 0.f;
	UPROPERTY(EditAnywhere, Category = "Item") EScrapPerk Perk = EScrapPerk::None;
	UPROPERTY(EditAnywhere, Category = "Item") float PerkAmount = 0.f;
	/** Below 1 it turns up less often than others of its tier. */
	UPROPERTY(EditAnywhere, Category = "Item") float Weight = 1.f;
	/** Only offered to those who have a chicken. */
	UPROPERTY(EditAnywhere, Category = "Item") bool bNeedsChicken = false;
	/** Never found in a mystery box. */
	UPROPERTY(EditAnywhere, Category = "Item") bool bShopOnly = false;
	/** Only sold on this map. Empty is everywhere. */
	UPROPERTY(EditAnywhere, Category = "Item") FName Map;
	/** Gained again at the end of every round. */
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> RoundMods;
	bool GivesLife() const { return Mods.ContainsByPredicate([](const FScrapStatMod& M) { return M.Stat == EScrapStat::ExtraLives && M.Amount > 0.f; }); }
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

USTRUCT()
struct FScrapNewcomer
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Difficulty") int32 FromRound = 5;
	UPROPERTY(EditAnywhere, Category = "Difficulty") FName Enemy;
};

/** Something to be proud of. There is no reward. Done when what Key counts reaches Target. See UScrapSave::Progress. */
USTRUCT()
struct FScrapAchievementDef
{
	GENERATED_BODY()
	/** Saved under this, so never rename it. */
	UPROPERTY(EditAnywhere, Category = "Achievement") FName Id;
	UPROPERTY(EditAnywhere, Category = "Achievement") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Achievement") FString Description;
	UPROPERTY(EditAnywhere, Category = "Achievement") FName Key;
	UPROPERTY(EditAnywhere, Category = "Achievement") float Target = 1.f;
	UPROPERTY(EditAnywhere, Category = "Achievement") FString Picture;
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
	/** Enemies only this level has, mixed into its rounds. NewcomerChance is how often a group is one of these. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") TArray<FScrapNewcomer> Newcomers;
	UPROPERTY(EditAnywhere, Category = "Difficulty") float NewcomerChance = 0.f;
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
	/** The final boss of this level. */
	UPROPERTY(EditAnywhere, Category = "Difficulty") FName Boss;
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
	/** The most Dodge that counts. 0 is the same as for everyone. */
	UPROPERTY(EditAnywhere, Category = "Character") float MaxDodge = 0.f;
	UPROPERTY(EditAnywhere, Category = "Character") int32 StartingBolts = 0;
	UPROPERTY(EditAnywhere, Category = "Character") TArray<FName> StartingItems;
	/** Things it can do without owning an item for them. */
	UPROPERTY(EditAnywhere, Category = "Character") TArray<FScrapPerkMod> Perks;
	/** The map it comes from, for show. It can be played on every map. */
	UPROPERTY(EditAnywhere, Category = "Character") FName Home;
	/** Counted once for every weapon held. */
	UPROPERTY(EditAnywhere, Category = "Character") TArray<FScrapStatMod> WeaponMods;
	/** Multiplies weapon set bonuses. */
	UPROPERTY(EditAnywhere, Category = "Character") float SetScale = 1.f;
	/** Things for chickens turn up this many times as often. */
	UPROPERTY(EditAnywhere, Category = "Character") float ChickenFavor = 1.f;
	/** Multiplies the length of each side of the arena. */
	UPROPERTY(EditAnywhere, Category = "Character") float ArenaScale = 1.f;
	/** The shop only offers hand weapons. */
	UPROPERTY(EditAnywhere, Category = "Character") bool bMeleeOnly = false;
	/** Multiplies how far its turrets stand apart. */
	UPROPERTY(EditAnywhere, Category = "Character") float TurretSpread = 1.f;
	/** Never holds a weapon, and is never offered one. */
	UPROPERTY(EditAnywhere, Category = "Character") bool bNoWeapons = false;
	/** Its weapons only work while it stands still. */
	UPROPERTY(EditAnywhere, Category = "Character") bool bStandToAttack = false;
	/** Multiplies every gain in HP regen from items and level ups. */
	UPROPERTY(EditAnywhere, Category = "Character") float RegenScale = 1.f;
	/** Explodes for this much whenever it loses health, plus HurtBlastPerDamage for every 1% Damage. Only enemies feel it. */
	UPROPERTY(EditAnywhere, Category = "Character") float HurtBlast = 0.f;
	UPROPERTY(EditAnywhere, Category = "Character") float HurtBlastPerDamage = 3.f;
	/** At least this long between two of them. Hits in between still hurt. */
	UPROPERTY(EditAnywhere, Category = "Character") float HurtBlastSeconds = 0.8f;
	/** Its model is the whole body instead of parts on the normal one. Its feet are called Foot_ and its Id. */
	UPROPERTY(EditAnywhere, Category = "Character") bool bOwnBody = false;
	UPROPERTY(EditAnywhere, Category = "Character") TArray<FScrapStatMod> Mods;
	UPROPERTY(EditAnywhere, Category = "Character") FLinearColor Shell = FLinearColor::White;
	UPROPERTY(EditAnywhere, Category = "Character") FLinearColor Trim = FLinearColor::White;
};

/** What a turret does. They come in the order of EScrapSentry. */
USTRUCT()
struct FScrapTurretDef
{
	GENERATED_BODY()
	/** One hit, or what one repair gives back. */
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Damage = 10.f;
	/** How much of Engineering and of Fire is added to it, in percent. */
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Share = 100.f;
	UPROPERTY(EditAnywhere, Category = "Gadgets") float FireShare = 0.f;
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Cooldown = 0.7f;
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Range = 1000.f;
	/** Fire each second, for every point of damage. */
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Burn = 0.f;
	UPROPERTY(EditAnywhere, Category = "Gadgets") float Explosion = 0.f;
	UPROPERTY(EditAnywhere, Category = "Gadgets") int32 Pierce = 0;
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
	/** Shown on the victory screen. Final bosses only. */
	UPROPERTY(EditAnywhere, Category = "Enemy") FString Outro;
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
	/** Stands in the arena to be broken. Harmless, and not counted as an enemy. */
	bool IsProp() const { return Brain == EScrapBrain::DataCenter; }
	UPROPERTY(EditAnywhere, Category = "Enemy") int32 SpawnOnDeathCount = 0;
	/** The map it lives on. Empty is the first one. */
	UPROPERTY(EditAnywhere, Category = "Enemy") FName Map;
	UPROPERTY(EditAnywhere, Category = "Enemy") EScrapTrick Trick = EScrapTrick::None;
	UPROPERTY(EditAnywhere, Category = "Enemy") FLinearColor Color = FLinearColor::Red;
};

/** One evil clanker standing in for another. */
USTRUCT()
struct FScrapSwap
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Map") FName From;
	UPROPERTY(EditAnywhere, Category = "Map") FName To;
};

/** A place to fight in. Rounds and difficulties name the first map's enemies, and Swaps turns them into the ones that live here. */
USTRUCT()
struct FScrapMapDef
{
	GENERATED_BODY()
	/** Records are saved under this, so never rename it. */
	UPROPERTY(EditAnywhere, Category = "Map") FName Id;
	UPROPERTY(EditAnywhere, Category = "Map") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Map") FString Tagline;
	UPROPERTY(EditAnywhere, Category = "Map") FString Description;
	/** In front of the name of a model that has been remade for this map. */
	UPROPERTY(EditAnywhere, Category = "Map") FString Prefix;
	UPROPERTY(EditAnywhere, Category = "Map") FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, Category = "Map") TArray<FScrapSwap> Swaps;
	/** On top of the difficulty and the view. */
	UPROPERTY(EditAnywhere, Category = "Map") FScrapDifficulty Enemies;
	/** Traps: what comes out of the floor, how often, how many at once and how hard it hits. */
	UPROPERTY(EditAnywhere, Category = "Map") EScrapTrap Trap = EScrapTrap::None;
	UPROPERTY(EditAnywhere, Category = "Map") float TrapSeconds = 7.f;
	UPROPERTY(EditAnywhere, Category = "Map") int32 Traps = 2;
	UPROPERTY(EditAnywhere, Category = "Map") int32 TrapFromRound = 1;
	UPROPERTY(EditAnywhere, Category = "Map") float TrapRadius = 125.f;
	UPROPERTY(EditAnywhere, Category = "Map") float TrapDamage = 4.f;
	UPROPERTY(EditAnywhere, Category = "Map") float TrapDamagePerRound = 0.5f;
	/** Once a round from this one on, the sky falls: lava from the volcano or debris from the reactor. 0 is never. */
	UPROPERTY(EditAnywhere, Category = "Map") int32 EventFromRound = 0;
	UPROPERTY(EditAnywhere, Category = "Map") int32 EventRocks = 10;
	UPROPERTY(EditAnywhere, Category = "Map") FString EventText;
	/** Share of the damage of the source that burning or toxic ground does, and how long it lasts. */
	UPROPERTY(EditAnywhere, Category = "Map") float PoolDamage = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Map") float PoolSeconds = 4.f;
	/** Weapons of these sets, and items with these perks, turn up FavorScale times as often. */
	UPROPERTY(EditAnywhere, Category = "Map") TArray<FName> Favors;
	UPROPERTY(EditAnywhere, Category = "Map") float FavorScale = 1.f;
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
	/** On top of the growth per round. The boss counts too. */
	UPROPERTY(EditAnywhere, Category = "Round") float EnemyHP = 1.f;
	UPROPERTY(EditAnywhere, Category = "Round") float EnemyDamage = 1.f;
	/** An easier round to catch your breath. */
	UPROPERTY(EditAnywhere, Category = "Round") bool bBreak = false;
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
	float FullPrice = 0.f; // before the shop discount
	int32 Tier = 1;
	bool bSold = false;
	bool bLocked = false;
};

struct FScrapOwnedWeapon
{
	FName Id;
	int32 Tier = 1;
	/** What it did in the round just played. */
	float RoundDamage = 0.f;
	int32 RoundKills = 0;
	bool bFought = false; // false for one bought since
	bool operator==(const FScrapOwnedWeapon& Other) const { return Id == Other.Id && Tier == Other.Tier; }
};
