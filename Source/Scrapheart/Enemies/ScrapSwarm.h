#pragma once

#include "GameFramework/Actor.h"
#include "ScrapModels.h"
#include "ScrapTypes.h"
#include "ScrapSwarm.generated.h"

class AScrapGameMode;
class AScrapPlayer;
class UInstancedStaticMeshComponent;

enum class EScrapShape : uint8 { Cube, Sphere, Cylinder, Cone, Count };

/** A blow at close range: it rears back where you can see it, then lunges. Step aside in time and it misses. */
enum class EScrapBite : uint8 { None, Ready, Strike };

struct FScrapEnemy
{
	uint32 Uid = 0;
	int32 Type = 0;
	FVector Pos = FVector::ZeroVector; // feet
	FVector Vel = FVector::ZeroVector;
	FVector Knock = FVector::ZeroVector;
	FVector Aim = FVector::ForwardVector;
	float Yaw = 0.f;
	float HP = 1.f;
	float MaxHP = 1.f;
	float Damage = 1.f;
	float Speed = 300.f;
	float Scale = 1.f;
	float AttackCooldown = 0.f;
	float Flash = 0.f;
	float HealFlash = 0.f;
	float Lunge = 0.f;
	float Age = 0.f;
	float Charge = 0.f; // 0 to 1 while winding up an attack
	float Timer = 0.f;
	int32 State = 0;
	float StateTime = 0.f;
	int32 Pattern = 0;
	int32 Count = 0;
	float BurnTime = 0.f;
	float BurnPerSecond = 0.f;
	float BurnTick = 0.f;
	int32 BurnWeapon = INDEX_NONE; // the weapon that lit it
	float BeepIn = 0.f;
	float HasteTime = 0.f; // hurried along by a Foreman
	float SlowTime = 0.f; // chilled or tripped by a weapon
	float BladeWait = 0.f; // until a circling blade can cut it again
	bool bHidden = false; // a Slinker you cannot see yet
	bool bAngered = false;
	bool bElite = false;
	bool bSpent = false; // removed itself, with no reward
	float TrickIn = 0.f; // until its trick can be used again
	bool bRevived = false;
	bool bHalf = false; // one of the two pieces of something bigger
	EScrapBite Bite = EScrapBite::None;
	float BiteTime = 0.f;
	float Rear = 0.f; // 0 to 1 while it rears back for a bite
	bool bBit = false; // this lunge has already hit
	uint32 Tapped = 0; // one bit for each weapon slot whose next hit counts for more
};

struct FScrapShot
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Life = 1.f;
	float Damage = 1.f;
	float Knockback = 0.f;
	float Radius = 10.f;
	float Explosion = 0.f;
	float Burn = 0.f;
	float Homing = 0.f;
	int32 Chains = 0;
	int32 PierceLeft = 0;
	float PierceLoss = 0.f; // share of its damage lost with every enemy it goes through
	int32 BouncesLeft = 0;
	int32 WeakBounces = 0; // the last of them, which come from an item, and lose as much as piercing does
	float Slow = 0.f;
	float Speed = 0.f; // kept, so a bounce can turn it
	float GroundFire = 0.f; // seconds its explosion keeps burning
	int32 Weapon = INDEX_NONE; // the slot it was fired from. None for gadgets
	bool bCrit = false;
	EScrapGunShape Shape = EScrapGunShape::Rifle;
	FLinearColor Color = FLinearColor::White;
	TArray<uint32, TInlineAllocator<4>> AlreadyHit;
};

struct FScrapHostileShot
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Life = 4.f;
	float Damage = 1.f;
	float Radius = 20.f;
	int32 Source = INDEX_NONE; // the kind of enemy it came from
	float Homing = 0.f; // degrees a second
	int32 Bounces = 0;
};

/** Things that hurt you without being an enemy. Used as a source in place of a kind of enemy. */
namespace ScrapHazard
{
	constexpr int32 Scrapfall = -1, FireVent = -2, Lava = -3, Geyser = -4, Fallout = -5;
	FName Id(int32 Source);
	FString Name(FName Id);
}

/** What lies on the floor. */
enum class EScrapPool : uint8 { None, Oil, Fire, Toxic };

/** An explosion that is about to happen. Hostile ones show a marker on the ground first. */
struct FScrapBlast
{
	FVector Pos = FVector::ZeroVector;
	FVector From = FVector::ZeroVector; // where a lobbed shell left from
	float Radius = 200.f;
	float Damage = 1.f;
	float Delay = 1.f;
	float Age = 0.f;
	bool bHostile = false;
	bool bLobbed = false;
	EScrapPool Pool = EScrapPool::None; // left behind on the floor
	float PoolSeconds = 0.f; // yours only
	bool bNuke = false;
	bool bChicken = false; // an egg
	bool bBody = false; // a clanker that explodes when hurt: can crit, but never steals life
	int32 Weapon = INDEX_NONE;
	int32 Source = INDEX_NONE;
};

/** A shockwave rolling outwards along the floor. Jump over it. */
struct FScrapRing
{
	FVector Pos = FVector::ZeroVector;
	float Radius = 100.f;
	float Speed = 850.f;
	float Damage = 1.f;
	bool bHit = false;
	int32 Source = INDEX_NONE;
};

struct FScrapFlash { FVector Pos; float Radius = 100.f; float Age = 0.f; FLinearColor Color; };
struct FScrapBeam { FVector A, B; float Age = 0.f; FLinearColor Color; };

struct FScrapDrop
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	int32 Value = 1;
	float Age = 0.f;
	float Pull = 0.f;
	bool bRepair = false;
	bool bBox = false; // a mystery box, opened after the round
	bool bRolled = false; // pickup range had its chance to call it
	bool bLost = false; // not harvested, so it stays behind when the round ends
};

struct FScrapDebris
{
	FVector Pos, Vel;
	FRotator Rot, Spin;
	float Size = 10.f;
	float Life = 1.f;
	FLinearColor Color;
	float Glow = 0.f;
	EScrapModel Model = EScrapModel::None; // a plain block or spark when None
};

/** A ball of smoke or dust. */
struct FScrapPuff { FVector Pos, Vel; float Size = 40.f; float Age = 0.f; float Life = 0.6f; FLinearColor Color; };
/** A ring of light on the floor. Only for show. */
struct FScrapWave { FVector Pos; float Radius = 200.f; float Age = 0.f; FLinearColor Color; };
struct FScrapScorch { FVector Pos; float Radius = 100.f; float Age = 0.f; float Turn = 0.f; };

/** The bright trail of a hand weapon. */
struct FScrapSlash
{
	FVector Pos;
	float Yaw = 0.f;
	float Reach = 200.f;
	float Arc = 120.f;
	float Age = 0.f;
	FLinearColor Color;
	EScrapMelee Kind = EScrapMelee::Swing;
	bool bLeft = false;
};
struct FScrapSentry
{
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0.f;
	float Wait = 0.f;
	float Recoil = 0.f;
	bool bServer = false; // was a data center
	EScrapSentry Kind = EScrapSentry::Gun;
	float Strength = 1.f; // 1 is one from an item
	int32 Weapon = INDEX_NONE; // the weapon slot that built it
	bool IsReady() const { return Wait <= 0.f; }
};
struct FScrapMine { FVector Pos; float Age = 0.f; int32 Weapon = INDEX_NONE; };
/** A robot chicken. Nothing can hurt it, and it knows. */
struct FScrapChicken
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Yaw = 0.f;
	float Wait = 0.f; // until the next peck
	float Peck = 0.f; // 1 at the moment of a peck
	float EggIn = 2.f;
	float ZapIn = 1.f;
	float GoldIn = 1.f; // until the golden one drops its next bolt
	float Step = 0.f;
	uint32 Target = 0;
};
struct FScrapEgg { FVector Pos; float Age = 0.f; };
/** Oil slows you, fire burns you and toxic waste does a bit of both. The machines do not mind, except for what your own weapons leave. */
struct FScrapPuddle
{
	FVector Pos = FVector::ZeroVector;
	float Radius = 120.f;
	float Age = 0.f;
	float Turn = 0.f;
	EScrapPool Kind = EScrapPool::Oil;
	float Seconds = 7.f;
	float Damage = 0.f;
	int32 Source = INDEX_NONE;
	bool bMine = false; // hurts enemies, never you
	bool bStep = false; // a burning footprint
	int32 Weapon = INDEX_NONE;
	float Tick = 0.f;
};

/** Pops out of the floor, warns, goes off and sinks away again. */
struct FScrapTrap
{
	FVector Pos = FVector::ZeroVector;
	float Age = 0.f;
	float Radius = 120.f;
	float Damage = 1.f;
	float Turn = 0.f;
	float Tick = 0.f;
	bool bToxic = false;
	bool bWent = false;
	static constexpr float Warn = 1.6f, FireSeconds = 1.5f, SteamSeconds = 0.6f, Sink = 0.5f;
	float Lasts() const { return bToxic ? SteamSeconds : FireSeconds; }
	bool IsOn() const { return Age > Warn && Age < Warn + Lasts(); }
};

/** The cloud of a very large explosion. Only for show. */
struct FScrapMushroom { FVector Pos; float Age = 0.f; float Size = 1.f; };

struct FScrapMarker
{
	FVector Pos;
	int32 Type = 0;
	float Age = 0.f;
	bool bElite = false;
};

struct FScrapPop
{
	FVector Pos;
	FString Text;
	FLinearColor Color;
	float Age = 0.f;
	float Scale = 1.f;
};

/**
 * Simulates and draws everything that comes in crowds: enemies, shots, bolts and debris.
 * They are plain structs drawn with instancing, so a hundred enemies cost a handful of draw calls.
 *   ScrapSwarm.cpp       shots, damage, drops and the main tick
 *   ScrapSwarmBrains.cpp how each enemy and The Compactor behaves
 *   ScrapSwarmBosses.cpp the other final bosses
 *   ScrapSwarmDraw.cpp   how everything looks
 */
UCLASS()
class SCRAPHEART_API AScrapSwarm : public AActor
{
	GENERATED_BODY()

public:
	AScrapSwarm();
	virtual void Tick(float DeltaSeconds) override;

	void Clear();
	void WarnThenSpawn(int32 Type, const FVector& Pos, bool bElite = false);
	/** The full health of an evil clanker that would arrive now. */
	float FullHealth(const struct FScrapEnemyDef& Def, float Round, bool bElite) const;
	/** What the Scrap Nuke does: a fixed number of times the health of the most ordinary evil clanker, so it keeps up with the rounds and not with your build. */
	float GetNukeDamage() const;
	void SpawnEnemy(int32 Type, const FVector& Pos, float Round, bool bElite);
	void DestroyAllEnemies();
	void Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& Weapon, int32 Tier, float RangeScale, int32 Slot = INDEX_NONE);
	/** One blow with a hand weapon. Hits everything in reach at once. */
	void Strike(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& Weapon, int32 Tier, float Reach, int32 Slot = INDEX_NONE);
	/** 1 normally, less while the player stands in oil. */
	float GetPlayerSlow() const;
	int32 BanditsCaught = 0; // for tests
	/** The explosion of an item that pays back damage. */
	void HurtBlast(const FVector& Pos);
	void Burst(const FVector& Pos, const FLinearColor& Color, int32 Count, float Force, float Glow = 0.f);
	void Puff(const FVector& Pos, int32 Count, float Force, float Size, const FLinearColor& Color = FLinearColor(0.085f, 0.075f, 0.075f));
	void Shockwave(const FVector& Pos, float Radius, const FLinearColor& Color);
	void Pop(const FVector& Pos, const FString& Text, const FLinearColor& Color, float Scale = 1.f);
	/** A bomb falls here, then scraps every enemy on screen except elites and the boss. */
	void DropBomb(const FVector& Pos);
	/** Junk falls from above, near the player. Circles on the floor show where. On other maps it is lava or fuel rods, and stays hot. */
	void DropScrap(float Damage, int32 Count = 4, float Spread = 1.f);
	/** Opens traps: one near the player, the rest anywhere. */
	void AddTraps(int32 Count);
	void AddPool(const FVector& Pos, float Radius, EScrapPool Kind, float Damage, int32 Source, float Seconds, bool bMine = false);
	/** Changes every machine to the versions made for a map. */
	void SetTheme(const FString& Prefix);
	const TArray<FScrapPuddle>& GetPuddles() const { return Puddles; }
	const TArray<FScrapTrap>& GetTraps() const { return Traps; }
	int32 TrapsOpened = 0, PoolsMade = 0, TricksDone = 0, GoldBolts = 0; // for tests
	/** Pink elites and named mini bosses. */
	bool IsBig(const FScrapEnemy& E) const { return E.bElite || DefOf(E).bMiniBoss; }
	/** How many of one kind are here or on their way. */
	int32 CountType(int32 Type) const;
	int32 TimesFired = 0; // for tests
	int32 BitesLanded = 0, BitesMissed = 0, BitesStopped = 0; // for tests
	static constexpr float RingGap = 1.6f; // seconds between two shockwaves of one attack, however angry the boss is
	bool bNoSpawns = false; // for tests: nothing arrives by itself
	int32 RingsMade = 0; // for tests
	void HurtBossTo(float Part) { for (FScrapEnemy& E : Enemies) if (DefOf(E).Brain == EScrapBrain::Boss) E.HP = E.MaxHP * Part; } // for tests
	const TArray<FScrapSentry>& GetSentries() const { return Sentries; }
	const TArray<FScrapMine>& GetMines() const { return Mines; }
	/** Seconds it rears back before a lunge. Bigger machines take longer. */
	float BiteWindup(const FScrapEnemy& E) const;
	/** Rolling, ramming and leaping machines, and the big bosses, hurt on touch. */
	bool HurtsOnTouch(const FScrapEnemy& E) const;

	/** The round is over: brings in every box and kit, and this share of the bolts nobody picked up. Out come the bolts found and the ones that were left. */
	void Harvest(float Part, int32& OutGot, int32& OutLeft);
	int32 TakeLeftoverBolts();

	/** Data centers come last, unless one is within PropNear and closer than every evil clanker. */
	const FScrapEnemy* FindNearest(const FVector& From, float Range, float PropNear = 0.f) const;
	const FScrapEnemy* FindBoss() const;
	/** Distance along the ray to the first enemy, or MaxDist. */
	float RayToEnemy(const FVector& Origin, const FVector& Dir, float MaxDist, bool& bHit) const;
	FVector EnemyCenter(const FScrapEnemy& E) const { return E.Pos + FVector(0, 0, HeightOf(E) * 0.5f); }
	float RadiusOf(const FScrapEnemy& E) const { return DefOf(E).Radius * E.Scale; }
	float HeightOf(const FScrapEnemy& E) const { return DefOf(E).Height * E.Scale; }
	const FScrapEnemyDef& DefOf(const FScrapEnemy& E) const;

	int32 NumThreats() const;
	/** Scenery that can be broken, not an enemy. */
	bool IsProp(const FScrapEnemy& E) const { return DefOf(E).IsProp(); }
	void BreakDataCenter(const FScrapEnemy& E);
	const TArray<FScrapEnemy>& GetEnemies() const { return Enemies; }
	const TArray<FScrapDrop>& GetDrops() const { return Drops; }
	const TArray<FScrapPop>& GetPops() const { return Pops; }
	const TArray<FScrapHostileShot>& GetHostileShots() const { return HostileShots; }
	const TArray<FScrapBlast>& GetBlasts() const { return Blasts; }
	const TArray<FScrapRing>& GetRings() const { return Rings; }

	/** Queues one shape for this frame. Size is in units. */
	void Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color,
		float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator, bool bShadow = true);
	/** Queues one Blender model for this frame. */
	void DrawModel(EScrapModel Model, const FTransform& At, const FScrapPaint& Paint, bool bShadow = true);
	/** A flat picture made of light. It faces the camera, or lies on the floor when bFlat. */
	void DrawLight(EScrapSprite Kind, const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Progress = 0.f, bool bFlat = false);
	/** A soft puff that faces the camera. */
	void DrawSmoke(const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Seed);
	/** Paint on the floor. */
	void DrawMark(EScrapSprite Kind, const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Progress = 0.f);
	/** A ring that shows how far something of yours reaches. It lies over every other mark and light on the floor, and the one that heals over the one that slows. */
	void DrawReach(const FVector& Pos, float Size, const FLinearColor& Color, float Strength, bool bHeals);
	void DrawGun(const FTransform& Base, const FScrapWeaponDef& Weapon, int32 Tier, float Recoil, bool bShadow);

private:
	struct FBatch
	{
		TArray<FTransform> Transforms;
		TArray<float> Data;
	};

	// Behaviour
	void TickEnemies(float Dt);
	void Think(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt);
	/** Whether it can bite right now, instead of being busy with something else. */
	bool CanBite(const FScrapEnemy& E) const;
	void StartBite(FScrapEnemy& E);
	/** Rears back, lunges and hits or misses. Takes over from its brain. */
	void TickBite(FScrapEnemy& E, float Dt);
	bool IsLevelWithPlayer(const FScrapEnemy& E) const;
	/** Where its shots leave the barrel. */
	FVector MuzzleOf(const FScrapEnemy& E, float Yaw) const;
	static constexpr float StrikeSeconds = 0.16f;
	static constexpr float LungeSeconds = 0.1f;
	float LungeLength(const FScrapEnemy& E) const { return 48.f + 0.35f * RadiusOf(E); }
	/** Straight at the player, until they touch. */
	FVector ChaseSpeed(const FScrapEnemy& E, const FVector& Dir, float Dist) const;
	/** Holds a distance: closes in when far, backs off when near, circles in between. */
	FVector KeepAway(const FScrapEnemy& E, float Range, const FVector& Dir, float Dist) const;
	/** Runs the wind-up. True on the moment of attack. */
	bool Windup(FScrapEnemy& E, const FScrapEnemyDef& D, float Seconds);

	// One for each kind of brain. Dir points at the player, Dist is how far that is.
	void ThinkShooter(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkFlyer(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkCharger(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkBomber(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkHealer(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkLobber(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkRunner(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkCloaker(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkOiler(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkSniper(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkSpawner(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkRoller(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkMiniBoss(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkBoss(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	void ThinkCompactor(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste);
	void ThinkCarousel(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste);
	void ThinkDredger(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste);
	void ThinkRex(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste);
	void ThinkLandlord(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste);
	/** A fan or circle of shots from the edge of a boss. */
	void BossShots(const FScrapEnemy& E, int32 Count, float FirstYaw, float Step, float Speed, float DamageScale);
	void BossHelpers(const FScrapEnemy& E, std::initializer_list<const TCHAR*> Names);
	void ShootAtPlayer(const FScrapEnemy& E, float Speed, float Spread, float Yaw = 0.f, float DamageScale = 1.f);
	/** The enemies of the first rounds play fair, since nobody has gear yet. */
	static constexpr float TricksFrom = 3.f;
	/** What it does besides its brain. True when the trick has taken over its movement. */
	bool DoTrick(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist);
	/** The burning or toxic ground of this map, or None. */
	EScrapPool MapPool() const;
	void TickPools(float Dt);
	void TickTraps(float Dt);
	/** A hit from the floor or the sky. Some items soften these. */
	void HazardHit(float Damage, const FVector& From, int32 Source);
	void DrawHazards();
	FString Theme; // in front of the names of models made for this map
	void DrawWeather();
	void DrawFlame(const FVector& Pos, float Wide, float Tall, float Strength, float Seed, bool bToxic = false);
	void AddHostileShot(const FVector& Pos, const FVector& Vel, float Damage, float Radius);
	/** Turns an enemy that runs into a wall around, leaning towards the player. Least keeps it from sliding along the wall. */
	bool BounceOffWalls(FScrapEnemy& E, const FVector& Dir, double Lean, double Least) const;
	/** Nothing when there are too many already. */
	FScrapBlast* AddBlast(const FVector& Pos, float Radius, float Damage, float Delay, bool bHostile, const FVector* LobbedFrom = nullptr);
	void AddRing(const FVector& Pos, float Damage, float Speed);

	// Simulation
	void TickShots(float Dt);
	void TickHazards(float Dt);
	void TickDrops(float Dt);
	void TickGadgets(float Dt);
	void PlanTurrets();
	void TickTurrets(float Dt);
	void TickMines(float Dt);
	void TickAirstrikes(float Dt);
	void TickFootprints();
	void CountCrowd();
	void TickGlow(float Dt);
	void TickBlades(float Dt);
	void TickChickens(float Dt);
	void DrawGadgets();
	void DrawChickens();
	/** Lightning to the nearest enemy. */
	void Zap(const FVector& From, float Range, float Damage, const FLinearColor& Color);
	/** What blades, shells, zaps, traps and glowing do. They grow a little each round, and the rest comes from Points. */
	float GadgetDamage(float Base, float PerRound, EScrapStat Points) const;
	void DropMine(int32 Weapon);
	TArray<float> WeaponMineIn;
	/** Fire, slowing and other things that come with a hit. */
	void AddHitEffects(FScrapEnemy& E, float Burn, float Slow, float Damage);
	void TickEffects(float Dt);
	int32 FindByUid(uint32 Uid) const;
	void Explode(const FScrapBlast& Blast);
	void CountKill(bool bElite);
	void DetonateBomb();
	bool IsOnScreen(const FScrapEnemy& E) const;
	void Chain(const FScrapShot& Shot, uint32 FirstUid);
	void HurtEnemy(int32 Index, float Damage, bool bCrit, const FVector& Push, const FLinearColor& Color, bool bQuiet = false);
	void KillEnemy(int32 Index, bool bReward);
	void ShowKill(const FScrapEnemy& E, const FScrapEnemyDef& D);
	void PayForKill(const FScrapEnemy& E, const FScrapEnemyDef& D);
	/** Some break into two small ones first. */
	void SplitInHalves(const FScrapEnemy& E);

	// Drawing
	void DrawEverything();
	void DrawSpecial();
	void DrawShot(const FScrapShot& S);
	void DrawThreats();
	void DrawFlashes();
	void DrawDrops();
	void DrawLeftovers();
	void DrawMarkers();

	/** Draws the moving parts of one machine in one set of colours. */
	struct FRig
	{
		AScrapSwarm& Swarm;
		const FTransform& Base;
		FScrapPaint Paint;

		void Part(EScrapModel Model, const FVector& At = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector) const
		{
			Swarm.DrawModel(Model, FTransform(Rot, At, Scale) * Base, Paint);
		}
	};
	/** How a machine holds itself this frame. */
	struct FPose
	{
		const FTransform& Base;
		float Pace = 0.f; // where it is in its step
		float Moving = 0.f; // 1 while it walks
		float Bob = 0.f;
		float Rear = 0.f; // leaning back before a bite, up to 1
		float Grow = 1.f;
	};
	void DrawEnemy(const FScrapEnemy& E);
	void DrawMachine(const FScrapEnemy& E, const FScrapEnemyDef& D, FRig& P, const FPose& Pose);
	void DrawEnemyLights(const FScrapEnemy& E, const FScrapEnemyDef& D, float Rear);
	void DrawBoss(const FScrapEnemy& E, const FTransform& Base);
	void DrawCompactor(const FScrapEnemy& E, const FTransform& Base);
	void FlushBatches();
	static int32 GetNumBatches();
	static constexpr float ScorchSeconds = 9.f;

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Instances;
	/** Every model of this map, loaded before the fight so that nothing stutters when it first appears. */
	UPROPERTY() TArray<TObjectPtr<UObject>> Loaded;
	void LoadModels();
	TArray<FBatch> Batches;

	TArray<FScrapEnemy> Enemies;
	TArray<FScrapShot> Shots;
	TArray<FScrapHostileShot> HostileShots;
	TArray<FScrapBlast> Blasts;
	TArray<FScrapRing> Rings;
	TArray<FScrapFlash> Flashes;
	TArray<FScrapBeam> Beams;
	TArray<FScrapDrop> Drops;
	TArray<FScrapDebris> Debris;
	TArray<FScrapMarker> Markers;
	TArray<FScrapPop> Pops;
	TArray<FScrapPuff> Puffs;
	TArray<FScrapWave> Waves;
	TArray<FScrapScorch> Scorches;
	TArray<FScrapSlash> Slashes;
	TArray<FScrapSentry> Sentries;
	TArray<FScrapMine> Mines;
	TArray<FScrapPuddle> Puddles;
	TArray<FScrapTrap> Traps;
	TArray<FScrapMushroom> Mushrooms;
	TArray<FScrapEnemy> Halves; // waiting to join, like SpawnQueue
	float PoolHitIn = 0.f;
	float GlowIn = 0.f;
	FVector LastStep = FVector::ZeroVector;
	TArray<FScrapChicken> Chickens;
	TArray<FScrapEgg> Eggs;
	bool bByChicken = false; // a chicken is dealing the damage right now
	bool bNoLeech = false; // while a clanker explodes, its hits do not steal life
	int32 Shooter = INDEX_NONE; // the weapon slot dealing the damage right now
	float AirstrikeIn = 2.f;
	float MineIn = 0.f;
	float OrbitTurn = 0.f;
	static constexpr float OrbitRadius = 185.f;
	static constexpr float AuraRadius = 430.f;
	static constexpr float GlowRadius = 300.f;
	static constexpr float CrowdRadius = 480.f;
	FVector CameraPos = FVector::ZeroVector;
	int32 BoltStreak = 0;
	float BoltStreakTime = 0.f;
	/** Enemies waiting to join, so nothing is added to the list while it is being walked. */
	TArray<TPair<int32, FVector>> SpawnQueue;
	/** The kind of enemy whose turn it is, so its attacks can be blamed on it. */
	int32 Acting = INDEX_NONE;
	uint32 NextUid = 1;
	FVector BombPos = FVector::ZeroVector;
	float BombFall = 0.f; // seconds until the bomb lands
	static constexpr float BombFallSeconds = 0.55f;
	bool bVacuum = false;

	TWeakObjectPtr<AScrapGameMode> Game;
	AScrapPlayer* Player = nullptr;
};
