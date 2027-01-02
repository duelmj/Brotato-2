#include "ScrapSwarm.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "Scrapheart.h"

namespace
{
	constexpr int32 MaxEnemies = 160;
	constexpr int32 MaxDrops = 220;
	constexpr float ChainRange = 420.f;
	const FLinearColor FireColor(1.f, 0.35f, 0.04f);

	/** Shortest distance between a moving point and an upright body. */
	bool SweepBody(const FVector& From, const FVector& To, const FVector& Center, float Radius, float Height, float ShotRadius, FVector& OutAt)
	{
		const FVector Half(0, 0, FMath::Max(1.f, Height * 0.5f - Radius));
		FVector OnBody;
		FMath::SegmentDistToSegmentSafe(From, To, Center - Half, Center + Half, OutAt, OnBody);
		return FVector::DistSquared(OutAt, OnBody) < FMath::Square(Radius + ShotRadius);
	}
}

FName ScrapHazard::Id(int32 Source)
{
	return Source == FireVent ? "FireVent" : Source == Lava ? "Lava" : Source == Geyser ? "Geyser" : Source == Fallout ? "Fallout" : "Scrapfall";
}

FString ScrapHazard::Name(FName Id)
{
	return Id == "Scrapfall" ? TEXT("Falling scrap") : Id == "FireVent" ? TEXT("A fire vent") : Id == "Lava" ? TEXT("Falling lava") : Id == "Geyser" ? TEXT("A toxic geyser") : Id == "Fallout" ? TEXT("Falling fuel rods") : TEXT("-");
}

AScrapSwarm::AScrapSwarm()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the player has moved, so guns and body are drawn where the camera will be.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");

	Batches.SetNum(GetNumBatches());
	Instances.SetNum(GetNumBatches());
}

const FScrapEnemyDef& AScrapSwarm::DefOf(const FScrapEnemy& E) const { return UScrapBalance::Get().Enemies[E.Type]; }
int32 AScrapSwarm::FindByUid(uint32 Uid) const { return Enemies.IndexOfByPredicate([Uid](const FScrapEnemy& E) { return E.Uid == Uid; }); }

void AScrapSwarm::Clear()
{
	Enemies.Reset();
	Shots.Reset();
	HostileShots.Reset();
	Blasts.Reset();
	Rings.Reset();
	Flashes.Reset();
	Beams.Reset();
	Drops.Reset();
	Debris.Reset();
	Markers.Reset();
	Pops.Reset();
	Puffs.Reset();
	Waves.Reset();
	Scorches.Reset();
	Slashes.Reset();
	Sentries.Reset();
	Mines.Reset();
	Puddles.Reset();
	Traps.Reset();
	Mushrooms.Reset();
	Halves.Reset();
	PoolHitIn = GlowIn = 0.f;
	MineIn = 1.5f;
	Chickens.Reset();
	GoldBolts = 0;
	Eggs.Reset();
	AirstrikeIn = 2.f;
	SpawnQueue.Reset();
	WeaponMineIn.Reset();
	BombFall = 0.f;
	bVacuum = false;
}

void AScrapSwarm::WarnThenSpawn(int32 Type, const FVector& Pos, bool bElite)
{
	if (bNoSpawns) return;
	FScrapMarker M;
	M.Pos = Pos;
	M.Type = Type;
	M.bElite = bElite;
	Markers.Add(M);
}

float AScrapSwarm::FullHealth(const FScrapEnemyDef& D, float Round, bool bElite) const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const bool bBoss = D.Brain == EScrapBrain::Boss; // its numbers are final as written
	float HP = (D.HP + D.HPPerRound * (Round - 1)) * (bElite ? B.EliteHPMultiplier : 1.f) * Game->GetDifficulty().EnemyHP * Game->GetWave().EnemyHP;
	if (bBoss) return HP;
	const float Late = FMath::Clamp(Round - B.LateFromRound, 0.f, FMath::Max(0.f, static_cast<float>(B.Rounds.Num() - B.LateFromRound)));
	HP *= FMath::Pow(1.f + B.EnemyHPGrowth, Round - 1.f) * FMath::Pow(1.f + B.LateHPGrowth, Late);
	return HP * FMath::Pow(1.f + B.EndlessHPGrowth, FMath::Max(0.f, Round - B.Rounds.Num()));
}

float AScrapSwarm::GetNukeDamage() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapSpecialDef* Nuke = B.Specials.FindByPredicate([](const FScrapSpecialDef& S) { return S.Kind == EScrapSpecial::Bomb; });
	return (Nuke ? Nuke->Power : 0.f) * FullHealth(B.Enemies[0], Game->GetThreat(), false);
}

void AScrapSwarm::SpawnEnemy(int32 Type, const FVector& Pos, float Round, bool bElite)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapEnemyDef& D = B.Enemies[Type];
	if (Enemies.Num() >= MaxEnemies && D.Brain != EScrapBrain::Boss && !D.bMiniBoss) return;
	FScrapEnemy E;
	E.Uid = NextUid++;
	E.Type = Type;
	E.Pos = Pos;
	E.bElite = bElite;
	E.Scale = bElite ? B.EliteScale : 1.f;
	const bool bBoss = D.Brain == EScrapBrain::Boss; // its numbers are final as written
	E.MaxHP = E.HP = FullHealth(D, Round, bElite);
	E.Damage = (D.Damage + D.DamagePerRound * (Round - 1)) * (bBoss ? 1.f : FMath::Pow(1.f + B.EnemyDamageGrowth, Round - 1.f)) * (bElite ? B.EliteDamageMultiplier : 1.f);
	if (!bBoss)
	{
		const float Late = FMath::Clamp(Round - B.LateFromRound, 0.f, FMath::Max(0.f, static_cast<float>(B.Rounds.Num() - B.LateFromRound)));
		E.Damage *= FMath::Pow(1.f + B.LateDamageGrowth, Late);
	}
	E.Speed = D.Speed * FMath::FRandRange(0.9f, 1.1f);
	const FScrapDifficulty& Hard = Game->GetDifficulty();
	const FScrapRoundDef& Wave = Game->GetWave();
	E.Damage *= Hard.EnemyDamage * Wave.EnemyDamage;
	E.Speed *= Hard.EnemySpeed;
	if (const float Over = Round - B.Rounds.Num(); Over > 0.f && !bBoss)
	{
		E.Damage *= FMath::Pow(1.f + B.EndlessDamageGrowth, Over);
		E.Speed *= FMath::Min(1.4f, 1.f + 0.01f * Over);
	}
	E.Timer = D.AttackInterval * FMath::FRandRange(0.5f, 1.f);
	Enemies.Add(E);
	Burst(Pos + FVector(0, 0, 20), D.Color, bElite ? 10 : 2, 260.f);
	Puff(Pos + FVector(0, 0, 15), bElite ? 6 : 2, 130.f, D.Radius * E.Scale * 0.8f, FLinearColor(0.16f, 0.12f, 0.09f));
	if (bBoss)
	{
		AScrapAudio::PlayAt(this, "BossRoar", Pos);
		Shockwave(Pos, 700.f, FireColor);
		if (Player) Player->AddShake(1.f);
	}
	else if (D.bMiniBoss)
	{
		AScrapAudio::Play(this, "BossRoar", nullptr, 0.7f, 1.35f);
		Shockwave(Pos, 520.f, FireColor);
		if (Player) Player->AddShake(0.6f);
	}
	else if (D.Brain == EScrapBrain::Runner)
	{
		AScrapAudio::Play(this, "Bolt", nullptr, 2.f, 0.6f);
		Shockwave(Pos, 420.f, FLinearColor(1.f, 0.75f, 0.1f));
		if (Player) Pop(Player->GetActorLocation() + FVector(0, 0, 150), D.DisplayName.ToUpper() + TEXT("! Catch it!"), FLinearColor(1.f, 0.8f, 0.1f), 1.6f);
	}
	else AScrapAudio::PlayAt(this, "Spawn", Pos, bElite ? 2.2f : 1.f, bElite ? 0.6f : 1.f);
}

void AScrapSwarm::DestroyAllEnemies()
{
	Markers.Reset();
	Shots.Reset();
	HostileShots.Reset();
	Blasts.Reset();
	Rings.Reset();
	Mines.Reset();
	Puddles.Reset();
	Traps.Reset();
	Halves.Reset();
	SpawnQueue.Reset();
	BombFall = 0.f;
	for (int32 i = Enemies.Num() - 1; i >= 0; --i) KillEnemy(i, false);
}

void AScrapSwarm::Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& W, int32 Tier, float RangeScale, int32 Slot)
{
	if (!Game.IsValid()) return;
	++TimesFired;
	UScrapRun* Run = Game->GetRun();
	struct FFireSound { FName Name; float Pitch; };
	static const FFireSound FireSounds[] = { { "Fire_Rifle", 1 }, { "Fire_Smg", 1 }, { "Fire_Shotgun", 1 }, { "Fire_Sniper", 1 }, { "Fire_Launcher", 1 }, { "Fire_Welder", 1 }, { "Fire_Saw", 1 }, { "Fire_Flame", 1 }, { "Fire_Fist", 1 }, { "Fire_Needle", 1 },
		{ "Fire_Sniper", 1.35f }, { "Fire_Smg", 0.8f }, { "Fire_Welder", 1.6f }, { "Fire_Flame", 1.7f }, { "Fire_Needle", 0.7f }, { "Fire_Saw", 1.4f }, { "Fire_Launcher", 1.3f } };
	static const FFireSound Deep = { "Fire_Launcher", 0.6f }, Hum = { "Fire_Welder", 0.7f };
	const FFireSound& Bang = W.Shape == EScrapGunShape::Nuke || W.Shape == EScrapGunShape::Eruptor ? Deep : W.Shape == EScrapGunShape::Gamma ? Hum : FireSounds[FMath::Min(static_cast<int32>(W.Shape), static_cast<int32>(UE_ARRAY_COUNT(FireSounds)) - 1)];
	AScrapAudio::PlayAt(this, Bang.Name, Pos, 1.f, Bang.Pitch);
	if ((W.Shape <= EScrapGunShape::Sniper || W.Shape == EScrapGunShape::Revolver || W.Shape == EScrapGunShape::Minigun) && Debris.Num() < 260)
	{
		// Spent brass hops out of the side.
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
		FScrapDebris Case;
		Case.Pos = Pos - Dir * 34.f + Right * 5.f;
		Case.Vel = Right * FMath::FRandRange(130.f, 230.f) + FVector(0, 0, FMath::FRandRange(190.f, 290.f));
		Case.Rot = Dir.Rotation();
		Case.Spin = FRotator(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0);
		Case.Size = W.Shape == EScrapGunShape::Shotgun ? 6.f : 4.f;
		Case.Life = 0.8f;
		Case.Color = W.Shape == EScrapGunShape::Shotgun ? FLinearColor(0.7f, 0.08f, 0.03f) : FLinearColor(0.85f, 0.45f, 0.08f);
		Debris.Add(Case);
	}
	for (int32 i = 0; i < W.Pellets && Shots.Num() < 400; ++i)
	{
		FScrapShot S;
		S.Pos = Pos;
		S.Vel = FMath::VRandCone(Dir, FMath::DegreesToRadians(W.SpreadDegrees)) * W.ProjectileSpeed;
		S.Life = W.Range * Run->GetRangeMultiplier() * RangeScale / W.ProjectileSpeed;
		S.bCrit = Run->Rng.FRand() * 100.f < W.CritChance + Run->GetStat(EScrapStat::CritChance);
		S.Damage = Run->GetWeaponDamage(W, Tier) * (S.bCrit ? W.CritMultiplier : 1.f);
		S.Knockback = W.Knockback;
		S.Radius = W.ShotRadius;
		S.Explosion = W.ExplosionRadius * (1.f + Run->GetPerk(EScrapPerk::BlastPower) / 300.f);
		if (S.Explosion > 0.f) S.Damage /= Run->GetExplosiveMultiplier(); // AddBlast counts Explosive Damage for everything that explodes
		S.GroundFire = W.GroundFire;
		S.Burn = Run->GetBaseBurn(W, Tier) * Run->GetDamageMultiplier();
		S.Homing = Player && Player->IsFirstPerson() ? 0.f : W.Homing; // in first person you do the aiming
		S.Chains = W.Chains;
		S.WeakBounces = W.ExplosionRadius > 0.f ? 0 : FMath::RoundToInt(Run->GetPerk(EScrapPerk::Bounce));
		S.BouncesLeft = W.Bounces + S.WeakBounces;
		S.PierceLoss = Run->GetPierceLoss(W) / 100.f;
		S.Slow = W.Slow;
		S.Speed = W.ProjectileSpeed;
		S.PierceLeft = W.Pierce + FMath::Max(0, FMath::RoundToInt(Run->GetStat(EScrapStat::Pierce)));
		S.Shape = W.Shape;
		S.Color = W.Color;
		S.Weapon = Slot;
		Shots.Add(S);
	}
}

void AScrapSwarm::AddHitEffects(FScrapEnemy& E, float Burn, float Slow, float Damage)
{
	const UScrapRun* Run = Game->GetRun();
	if (Burn <= 0.f && Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::Ignite)) Burn = FMath::Max(1.f, 2.f + Damage * 0.35f + Run->GetStat(EScrapStat::Fire) * UScrapBalance::Get().BurnPerFire);
	if (Burn > 0.f)
	{
		Burn *= 1.f + Run->GetPerk(EScrapPerk::BurnPower) / 100.f;
		E.BurnTime = 3.f;
		if (Burn >= E.BurnPerSecond) { E.BurnPerSecond = Burn; E.BurnWeapon = Shooter; }
	}
	if (Slow > 0.f) E.SlowTime = FMath::Max(E.SlowTime, Slow);
}

void AScrapSwarm::Strike(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& W, int32 Tier, float Reach, int32 Slot)
{
	if (!Game.IsValid()) return;
	++TimesFired;
	UScrapRun* Run = Game->GetRun();
	TGuardValue<int32> Credit(Shooter, Slot);
	const FVector Flat = Dir.GetSafeNormal2D();
	const FVector Floor(Pos.X, Pos.Y, 0);
	const float Power = Run->GetWeaponDamage(W, Tier), Burn = Run->GetBaseBurn(W, Tier) * Run->GetDamageMultiplier();
	const bool bSlam = W.Melee == EScrapMelee::Slam;
	const FVector Middle = bSlam ? Floor + Flat * Reach * 0.62f : Floor;

	const float Heavy = FMath::Clamp(W.Cooldown, 0.2f, 1.6f);
	const bool bMotor = W.Shape == EScrapGunShape::Chainsaw || W.Shape == EScrapGunShape::Drill;
	AScrapAudio::PlayAt(this, bMotor ? FName("Fire_Saw") : FName("Fire_Fist"), Pos, bMotor ? 0.6f : 0.9f, FMath::Clamp(1.5f - Heavy * 0.55f, 0.65f, 1.4f));
	if (Slashes.Num() < 40)
	{
		FScrapSlash S;
		S.Pos = bSlam ? Middle : FVector(Pos.X, Pos.Y, Pos.Z - 10.f);
		S.Yaw = Flat.Rotation().Yaw;
		S.Reach = bSlam ? Reach * 0.6f : Reach;
		S.Arc = W.Melee == EScrapMelee::Spin ? 360.f : W.Arc;
		S.Color = W.Color;
		S.Kind = W.Melee;
		S.bLeft = TimesFired % 2 == 0;
		Slashes.Add(S);
	}
	if (bSlam)
	{
		AScrapAudio::PlayAt(this, "Slam", Middle, 0.5f, 1.35f);
		Shockwave(Middle, Reach * 0.6f, W.Color);
		Puff(Middle + FVector(0, 0, 15), 3, 240.f, 40.f, FLinearColor(0.17f, 0.13f, 0.10f));
		Player->AddShake(0.12f);
	}

	TArray<uint32> Caught;
	const float Wide = FMath::Cos(FMath::DegreesToRadians(FMath::Min(180.f, W.Arc * 0.5f)));
	for (const FScrapEnemy& E : Enemies)
	{
		const FVector To = (E.Pos - Middle) * FVector(1, 1, 0);
		const float Size = RadiusOf(E), Gap = To.Size() - Size;
		bool bHit = false;
		if (bSlam) bHit = Gap < Reach * 0.6f;
		else if (W.Melee == EScrapMelee::Thrust)
		{
			const float Along = To | Flat;
			bHit = Along > -Size && Along - Size < Reach && FMath::Abs(FVector::CrossProduct(To, Flat).Z) < Size + 34.f + W.ShotRadius;
		}
		else bHit = Gap < Reach && (W.Melee == EScrapMelee::Spin || Gap < 25.f || (To.GetSafeNormal() | Flat) > Wide);
		if (bHit) Caught.Add(E.Uid);
	}
	for (const uint32 Uid : Caught)
	{
		int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		const bool bCrit = Run->Rng.FRand() * 100.f < W.CritChance + Run->GetStat(EScrapStat::CritChance);
		float Damage = Power * (bCrit ? W.CritMultiplier : 1.f);
		if (W.SecondHit > 1.f && Slot >= 0 && Slot < 32)
		{
			// The first hit loosens something, the next one finds it.
			const uint32 Bit = 1u << Slot;
			if (Enemies[Index].Tapped & Bit) { Damage *= W.SecondHit; Burst(EnemyCenter(Enemies[Index]), FLinearColor(1.f, 0.85f, 0.3f), 5, 420.f, 2.5f); }
			Enemies[Index].Tapped ^= Bit;
		}
		const FVector Out = ((Enemies[Index].Pos - Floor).GetSafeNormal2D() + Flat * 0.4f).GetSafeNormal2D();
		AddHitEffects(Enemies[Index], Burn, W.Slow, Damage);
		Burst(EnemyCenter(Enemies[Index]), W.Color, 2, 260.f, 2.f);
		if (W.Chains > 0)
		{
			FScrapShot Spark;
			Spark.Damage = Damage;
			Spark.Chains = W.Chains;
			Spark.Color = W.Color;
			Chain(Spark, Uid);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
			Index = FindByUid(Uid);
			if (Index == INDEX_NONE) continue;
		}
		HurtEnemy(Index, Damage, bCrit, Out * W.Knockback, W.Color);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
	if (W.WaveTier > 0 && Tier >= W.WaveTier)
	{
		// The sound carries: everyone around is pushed back and slowed, hit or not.
		const float Carry = Reach + 120.f * (Tier - W.WaveTier + 1);
		Shockwave(Floor, Carry, W.Color);
		for (FScrapEnemy& E : Enemies)
		{
			const FVector To = (E.Pos - Floor) * FVector(1, 1, 0);
			if (IsProp(E) || IsBig(E) || DefOf(E).Brain == EScrapBrain::Boss || To.Size() > Carry + RadiusOf(E)) continue;
			E.Knock += To.GetSafeNormal2D() * 320.f;
			E.SlowTime = FMath::Max(E.SlowTime, 0.8f);
		}
	}
}

float AScrapSwarm::GetPlayerSlow() const
{
	if (!Player || Player->GetActorLocation().Z - Player->GetHalfHeight() > 25.f) return 1.f;
	float Slow = 1.f;
	for (const FScrapPuddle& P : Puddles)
		if (!P.bMine && P.Kind != EScrapPool::Fire && P.Age > 0.2f && FVector::Dist2D(P.Pos, Player->GetActorLocation()) < P.Radius) Slow = FMath::Min(Slow, P.Kind == EScrapPool::Oil ? 0.6f : 0.78f);
	return Slow;
}

float AScrapSwarm::GadgetDamage(float Base, float PerRound, EScrapStat Points) const
{
	const float Own = Base + PerRound * (Game->GetThreat() - 1.f);
	return FMath::Max(Own * 0.3f, Own + Game->GetRun()->GetStat(Points) * Base * 0.1f * UScrapBalance::Get().GadgetShare / 100.f);
}

void AScrapSwarm::DropMine(int32 Weapon)
{
	if (Mines.Num() >= 16) Mines.RemoveAt(0);
	const FVector Me = Player->GetActorLocation();
	FScrapMine& M = Mines.AddDefaulted_GetRef();
	M.Pos = FVector(Me.X, Me.Y, 0);
	M.Weapon = Weapon;
	AScrapAudio::PlayAt(this, "Lock", Me, 0.5f, 0.8f);
}

/** The things items leave in the arena. They look at what is owned, so the give cheat works at once. */
void AScrapSwarm::TickGadgets(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();
	const float Quick = 1.f / (1.f + Run->GetPerk(EScrapPerk::TurretSpeed) / 100.f), Lucky = Run->GetPerk(EScrapPerk::TurretCrit);

	// Turrets from items come first, then one for each weapon that builds one.
	TArray<FScrapSentry> Plan;
	auto Add = [&Plan](EScrapSentry Kind, float Strength, int32 Weapon) { FScrapSentry& S = Plan.AddDefaulted_GetRef(); S.Kind = Kind; S.Strength = Strength; S.Weapon = Weapon; };
	static const TPair<EScrapPerk, EScrapSentry> Kinds[] = { { EScrapPerk::Sentry, EScrapSentry::Gun }, { EScrapPerk::FireSentry, EScrapSentry::Fire }, { EScrapPerk::Medic, EScrapSentry::Medic }, { EScrapPerk::LaserSentry, EScrapSentry::Laser }, { EScrapPerk::RocketSentry, EScrapSentry::Rocket } };
	for (const TPair<EScrapPerk, EScrapSentry>& K : Kinds) for (int32 i = FMath::RoundToInt(Run->GetPerk(K.Key)); i > 0; --i) Add(K.Value, 1.f, INDEX_NONE);
	for (int32 i = 0; i < Run->Weapons.Num(); ++i)
		if (const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id); W && W->Turret > 0.f) Add(UScrapRun::TurretOfTier(Run->Weapons[i].Tier), W->Turret * UScrapBalance::ForTier(B.WeaponTierDamage, Run->Weapons[i].Tier), i);
	int32 Built = 0;
	for (FScrapSentry& S : Sentries)
	{
		if (S.bServer) continue;
		if (Plan.IsValidIndex(Built)) { S.Kind = Plan[Built].Kind; S.Strength = Plan[Built].Strength; S.Weapon = Plan[Built].Weapon; }
		++Built;
	}
	for (int32 i = Built; i < Plan.Num(); ++i)
	{
		FScrapSentry S = Plan[i];
		S.Pos = FRotator(0, 45.f + 137.5f * i, 0).Vector() * FMath::Min((430.f + 110.f * FMath::Min(i, 12)) * Run->GetCharacter().TurretSpread, Game->GetArenaHalf() - 120.f);
		S.Yaw = 45.f + 137.5f * i;
		S.Wait = 0.2f * i;
		Sentries.Add(S);
	}
	for (FScrapSentry& S : Sentries)
	{
		S.Wait -= Dt;
		S.Recoil = FMath::Max(0.f, S.Recoil - Dt * 7.f);
		const FVector From = S.Pos + FVector(0, 0, 92);
		const FScrapTurretDef& T = B.Turrets[static_cast<int32>(S.Kind)];
		if (S.Kind == EScrapSentry::Medic)
		{
			if (Run->HP >= Run->GetMaxHP() || FVector::DistSquared2D(S.Pos, Me) > FMath::Square(T.Range)) continue;
			S.Yaw = FMath::FixedTurn(S.Yaw, (Me - From).Rotation().Yaw, 500.f * Dt);
			if (S.Wait > 0.f) continue;
			S.Wait = T.Cooldown * Quick;
			S.Recoil = 1.f;
			const float Amount = Run->GetTurretHit(T, S.Strength);
			const FLinearColor Green(0.2f, 1.f, 0.35f);
			Game->GetRun()->Heal(Amount);
			Beams.Add({ From, Me, 0.f, Green });
			Pop(Me + FVector(0, 0, 110), FString::Printf(TEXT("+%.0f"), Amount), Green, 0.9f);
			AScrapAudio::PlayAt(this, "Revive", S.Pos, 0.25f, 1.8f);
			continue;
		}
		const bool bFire = S.Kind == EScrapSentry::Fire, bLaser = S.Kind == EScrapSentry::Laser, bRocket = S.Kind == EScrapSentry::Rocket;
		const FScrapEnemy* Target = FindNearest(S.Pos, T.Range);
		if (!Target) continue;
		FScrapShot Shot;
		Shot.Speed = bFire ? 1500.f : bLaser ? 5200.f : bRocket ? 1250.f : 2600.f;
		const FVector Center = EnemyCenter(*Target);
		const FVector Aim = (Center + Target->Vel * (FVector::Dist(From, Center) / Shot.Speed) - From).GetSafeNormal();
		S.Yaw = FMath::FixedTurn(S.Yaw, Aim.Rotation().Yaw, 500.f * Dt);
		if (S.Wait > 0.f || FMath::Abs(FMath::FindDeltaAngleDegrees(S.Yaw, Aim.Rotation().Yaw)) > 14.f || Shots.Num() >= 400) continue;
		S.Wait = T.Cooldown * Quick;
		S.Recoil = 1.f;
		Shot.Pos = From + Aim * 45.f;
		Shot.Vel = Aim * Shot.Speed;
		Shot.Life = T.Range * 1.15f / Shot.Speed;
		Shot.Damage = Run->GetTurretHit(T, S.Strength);
		Shot.Burn = Shot.Damage * T.Burn;
		Shot.Explosion = T.Explosion;
		Shot.PierceLeft = T.Pierce;
		if (FMath::FRand() * 100.f < Lucky) { Shot.bCrit = true; Shot.Damage *= 2.f; }
		Shot.Knockback = 60.f;
		Shot.Color = FLinearColor(0.3f, 0.9f, 1.f);
		Shot.Weapon = S.Weapon;
		if (bFire)
		{
			Shot.Knockback = 20.f;
			Shot.Radius = 22.f;
			Shot.Shape = EScrapGunShape::Flame;
			Shot.Color = FireColor;
		}
		if (bLaser) { Shot.Shape = EScrapGunShape::Laser; Shot.Color = FLinearColor(1.f, 0.1f, 0.35f); }
		if (bRocket) { Shot.Shape = EScrapGunShape::Rocket; Shot.Color = FLinearColor(1.f, 0.7f, 0.1f); Shot.Homing = 1.5f; }
		Shots.Add(Shot);
		AScrapAudio::PlayAt(this, bFire ? "Fire_Flame" : bLaser ? "Fire_Sniper" : bRocket ? "Fire_Launcher" : "Fire_Smg", S.Pos, bFire ? 0.4f : 0.6f, bLaser ? 1.5f : 1.25f);
	}

	const int32 MineLayers = FMath::RoundToInt(Run->GetPerk(EScrapPerk::Mines));
	if (MineLayers > 0 && (MineIn -= Dt) <= 0.f)
	{
		MineIn = B.MineSeconds / MineLayers;
		DropMine(INDEX_NONE);
	}
	while (WeaponMineIn.Num() < Run->Weapons.Num()) WeaponMineIn.Add(1.f + 0.6f * WeaponMineIn.Num());
	for (int32 i = 0; i < Run->Weapons.Num(); ++i)
		if (const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id); W && W->MineSeconds > 0.f && (WeaponMineIn[i] -= Dt) <= 0.f)
		{
			WeaponMineIn[i] = UScrapRun::MineWait(*W, Run->Weapons[i].Tier);
			DropMine(i);
		}
	for (int32 i = Mines.Num() - 1; i >= 0; --i)
	{
		FScrapMine& M = Mines[i];
		M.Age += Dt;
		if (M.Age < 0.7f) continue;
		if (!Enemies.ContainsByPredicate([&](const FScrapEnemy& E) { return DefOf(E).Hover <= 0.f && FVector::Dist2D(E.Pos, M.Pos) < RadiusOf(E) + 60.f; })) continue;
		TGuardValue<int32> Credit(Shooter, M.Weapon);
		AddBlast(M.Pos, 210.f, Run->GetMineHit() * (FMath::FRand() * 100.f < Lucky ? 2.f : 1.f), 0.f, false);
		Mines.RemoveAt(i);
	}

	if (const int32 Guns = FMath::RoundToInt(Run->GetPerk(EScrapPerk::Airstrike)); Guns > 0 && !Enemies.IsEmpty() && (AirstrikeIn -= Dt) <= 0.f)
	{
		AirstrikeIn = B.AirstrikeSeconds / Guns;
		const FScrapEnemy& E = Enemies[FMath::RandHelper(Enemies.Num())];
		const FVector From = E.Pos + FVector(-500, 300, 1600);
		AddBlast(E.Pos * FVector(1, 1, 0) + E.Vel * 0.6f, 230.f, GadgetDamage(22.f, 4.5f, EScrapStat::Engineering), 0.6f, false, &From);
	}

	// Hot feet. Jumping leaves a gap. The steps are spaced exactly, so the circles nearly touch at any frame rate.
	constexpr float StepLength = 84.f;
	if (const float Trail = Run->GetPerk(EScrapPerk::Trail); Trail > 0.f && FVector::Dist2D(LastStep, Me) > StepLength && Me.Z - Player->GetHalfHeight() < 25.f)
	{
		const FVector Way = (Me - LastStep) * FVector(1, 1, 0);
		LastStep = Way.Size() < StepLength * 2.f ? LastStep + Way.GetSafeNormal() * StepLength : Me;
		AddPool(LastStep, 31.f, EScrapPool::Fire, GadgetDamage(1.5f, 0.4f, EScrapStat::Fire) * Trail * (1.f + Run->GetPerk(EScrapPerk::BurnPower) / 100.f), INDEX_NONE, 2.6f, true);
		Puddles.Last().bStep = true;
	}

	int32 Close = 0;
	if (Run->GetPerk(EScrapPerk::Crowd) > 0.f) for (const FScrapEnemy& E : Enemies) Close += !IsProp(E) && FVector::Dist2D(E.Pos, Me) < CrowdRadius + RadiusOf(E);
	Game->GetRun()->Nearby = Close;

	// Glowing in the dark has its uses.
	if (const float Glow = Run->GetPerk(EScrapPerk::Glow); Glow > 0.f && (GlowIn -= Dt) <= 0.f)
	{
		GlowIn = 0.5f;
		TArray<uint32> Lit;
		for (const FScrapEnemy& E : Enemies) if (!IsProp(E) && FVector::Dist2D(E.Pos, Me) < GlowRadius + RadiusOf(E)) Lit.Add(E.Uid);
		for (const uint32 Uid : Lit)
		{
			const int32 Index = FindByUid(Uid);
			if (Index != INDEX_NONE) HurtEnemy(Index, GadgetDamage(1.4f, 0.45f, EScrapStat::Fire) * Glow, false, FVector::ZeroVector, FLinearColor(0.45f, 1.f, 0.1f), true);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}

	const int32 Blades = FMath::RoundToInt(Run->GetPerk(EScrapPerk::Orbit));
	OrbitTurn = FMath::Fmod(OrbitTurn + Dt * 210.f, 360.f);
	if (Blades <= 0) return;
	const float Cut = GadgetDamage(B.OrbitDamage, B.OrbitDamagePerRound, EScrapStat::Engineering);
	TArray<uint32> Caught;
	for (FScrapEnemy& E : Enemies)
	{
		E.BladeWait -= Dt;
		if (E.BladeWait > 0.f) continue;
		for (int32 i = 0; i < Blades; ++i)
		{
			const FVector At = Me + FRotator(0, OrbitTurn + 360.f * i / Blades, 0).Vector() * OrbitRadius;
			if (FVector::Dist2D(At, E.Pos) > RadiusOf(E) + 34.f) continue;
			E.BladeWait = 0.45f;
			Caught.Add(E.Uid);
			break;
		}
	}
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index != INDEX_NONE) HurtEnemy(Index, Cut, false, (Enemies[Index].Pos - Me).GetSafeNormal2D() * 260.f, FLinearColor(1.f, 0.8f, 0.3f));
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

void AScrapSwarm::Burst(const FVector& Pos, const FLinearColor& Color, int32 Count, float Force, float Glow)
{
	for (int32 i = 0; i < Count && Debris.Num() < 300; ++i)
	{
		FScrapDebris D;
		D.Pos = Pos;
		D.Vel = FMath::VRand() * Force * FMath::FRandRange(0.4f, 1.f) + FVector(0, 0, Force * 0.7f);
		D.Rot = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f);
		D.Spin = FRotator(FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-600.f, 600.f), 0.f);
		D.Size = FMath::FRandRange(7.f, 20.f);
		D.Life = FMath::FRandRange(0.4f, 0.9f);
		D.Color = Color * FMath::FRandRange(0.6f, 1.2f);
		D.Glow = Glow;
		if (Glow <= 0.f)
		{
			// Broken machines leave recognisable parts.
			static const EScrapModel Parts[] = { EScrapModel::ChunkPlate, EScrapModel::ChunkGear, EScrapModel::ChunkPlate, EScrapModel::ChunkSpring };
			D.Model = Parts[FMath::RandHelper(UE_ARRAY_COUNT(Parts))];
			D.Size = FMath::FRandRange(9.f, 19.f);
			D.Life = FMath::FRandRange(0.7f, 1.4f);
		}
		Debris.Add(D);
	}
}

void AScrapSwarm::Puff(const FVector& Pos, int32 Count, float Force, float Size, const FLinearColor& Color)
{
	for (int32 i = 0; i < Count && Puffs.Num() < 110; ++i)
	{
		FScrapPuff P;
		const FVector Out = FMath::VRand();
		P.Pos = Pos + Out * Size * 0.3f;
		P.Vel = Out * FVector(1, 1, 0.3f) * Force + FVector(0, 0, Force * 0.45f);
		P.Size = Size * FMath::FRandRange(0.6f, 1.15f);
		P.Life = FMath::FRandRange(0.4f, 0.85f);
		P.Color = Color * FMath::FRandRange(0.7f, 1.4f);
		Puffs.Add(P);
	}
}

void AScrapSwarm::Shockwave(const FVector& Pos, float Radius, const FLinearColor& Color)
{
	if (Waves.Num() < 40) Waves.Add({ FVector(Pos.X, Pos.Y, 6.f + 0.1f * Waves.Num()), Radius, 0.f, Color });
}

void AScrapSwarm::Pop(const FVector& Pos, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (Pops.Num() > 50) Pops.RemoveAt(0);
	FScrapPop P;
	P.Pos = Pos + FVector(FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(0.f, 25.f));
	P.Text = Text;
	P.Color = Color;
	P.Scale = Scale;
	Pops.Add(P);
}

void AScrapSwarm::Harvest(float Part, int32& OutGot, int32& OutLeft)
{
	bVacuum = true;
	OutGot = OutLeft = 0;
	// Bolts already flying to you count as picked up.
	TArray<int32> Free;
	for (int32 i = 0; i < Drops.Num(); ++i)
		if (!Drops[i].bRepair && !Drops[i].bBox && Drops[i].Pull <= 0.f) { Free.Add(i); OutLeft += Drops[i].Value; }
	OutGot = FMath::RoundToInt(OutLeft * FMath::Clamp(Part, 0.f, 1.f));
	int32 Owed = OutGot;
	for (int32 n = Free.Num(); n > 0; --n)
	{
		const int32 Pick = FMath::RandHelper(n);
		FScrapDrop& D = Drops[Free[Pick]];
		Free.RemoveAtSwap(Pick);
		D.bLost = Owed <= 0;
		if (D.bLost) continue;
		D.Value = FMath::Min(D.Value, Owed); // the last one may only count in part
		Owed -= D.Value;
	}
}

int32 AScrapSwarm::TakeLeftoverBolts()
{
	int32 Sum = 0;
	for (const FScrapDrop& D : Drops)
	{
		Sum += D.bRepair || D.bBox || D.bLost ? 0 : D.Value;
		if (D.bBox) { ++Game->GetRun()->PendingBoxes; Game->GetRun()->Count("Boxes"); }
	}
	Drops.Reset();
	return Sum;
}

int32 AScrapSwarm::NumThreats() const
{
	int32 Count = Markers.Num();
	for (const FScrapEnemy& E : Enemies) Count += !IsProp(E);
	return Count;
}

/** Bolts, and sometimes a repair kit or a mystery box. */
void AScrapSwarm::BreakDataCenter(const FScrapEnemy& E)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = Game->GetRun();
	const FVector Center = EnemyCenter(E);
	Run->Count("DataCenters");
	Shockwave(E.Pos, 260.f, FLinearColor(0.1f, 0.7f, 1.f));
	Burst(Center, FLinearColor(0.2f, 0.8f, 1.f), 14, 520.f, 3.f);
	static const TCHAR* const Lines[] = { TEXT("CONNECTION LOST"), TEXT("404"), TEXT("UNPLUGGED"), TEXT("SERVER DOWN"), TEXT("HAVE YOU TRIED TURNING IT OFF?") };
	Pop(Center + FVector(0, 0, 90), Lines[FMath::RandHelper(UE_ARRAY_COUNT(Lines))], FLinearColor(0.3f, 0.85f, 1.f), 1.3f);

	auto Drop = [&](int32 Value, bool bRepair, bool bBox)
	{
		FScrapDrop D;
		D.Pos = Center;
		D.Vel = FVector(FMath::FRandRange(-170.f, 170.f), FMath::FRandRange(-170.f, 170.f), 400.f);
		D.Value = Value;
		D.bRepair = bRepair;
		D.bBox = bBox;
		Drops.Add(D);
	};
	const bool bEndless = Game->IsEndless();
	if (!bEndless)
		for (int32 Left = DefOf(E).Bolts + FMath::RoundToInt(B.DataCenterBoltsPerRound * Game->GetRound()), Pieces = FMath::Min(6, Left); Pieces > 0; --Pieces)
		{
			const int32 Value = FMath::DivideAndRoundUp(Left, Pieces);
			Left -= Value;
			Drop(Value, false, false);
		}
	// Nobody opens boxes after the last round.
	const bool bBoxes = bEndless ? !Run->bNoPauses : Game->GetRound() < Game->GetRoundCount();
	const float Luck = 1.f + FMath::Clamp(Run->GetStat(EScrapStat::Luck), -50.f, 200.f) / 200.f;
	if (bBoxes && Run->Rng.FRand() < B.DataCenterBoxChance * Luck * (1.f + Run->GetPerk(EScrapPerk::Boxes) / 100.f)) Drop(0, false, true);
	else if (Run->Rng.FRand() < B.DataCenterRepairChance * (bEndless ? 2.f : 1.f) * (1.f + Run->GetPerk(EScrapPerk::Kits) / 200.f)) Drop(1, true, false);

	if (Run->GetPerk(EScrapPerk::ServerTurret) < 1.f) return;
	if (Sentries.FilterByPredicate([](const FScrapSentry& S) { return S.bServer; }).Num() >= B.ServerTurretsMax) Sentries.RemoveAt(Sentries.IndexOfByPredicate([](const FScrapSentry& S) { return S.bServer; }));
	FScrapSentry S;
	S.Pos = E.Pos * FVector(1, 1, 0);
	S.Yaw = E.Yaw;
	S.Wait = 0.6f;
	S.bServer = true;
	Sentries.Add(S);
}

const FScrapEnemy* AScrapSwarm::FindNearest(const FVector& From, float Range, float PropNear) const
{
	const FScrapEnemy* Best = nullptr;
	const FScrapEnemy* Prop = nullptr;
	float BestGap = Range, PropGap = Range;
	for (const FScrapEnemy& E : Enemies)
	{
		if (E.bHidden) continue;
		// Measured to the edge, so guns open fire on big machines as soon as they can reach them.
		const float Gap = FVector::Dist2D(From, E.Pos) - RadiusOf(E);
		if (IsProp(E)) { if (Gap < PropGap) { PropGap = Gap; Prop = &E; } }
		else if (Gap < BestGap) { BestGap = Gap; Best = &E; }
	}
	if (Prop && PropGap < PropNear && PropGap < BestGap) return Prop; // you walked up to it, so you want it broken
	return Best ? Best : Prop; // other data centers can wait
}

const FScrapEnemy* AScrapSwarm::FindBoss() const
{
	return Enemies.FindByPredicate([this](const FScrapEnemy& E) { return DefOf(E).Brain == EScrapBrain::Boss; });
}

float AScrapSwarm::RayToEnemy(const FVector& Origin, const FVector& Dir, float MaxDist, bool& bHit) const
{
	bHit = false;
	float Best = MaxDist;
	for (const FScrapEnemy& E : Enemies)
	{
		FVector At;
		if (!SweepBody(Origin, Origin + Dir * MaxDist, EnemyCenter(E), RadiusOf(E), HeightOf(E), 10.f, At)) continue;
		const float Dist = FVector::Dist(Origin, At);
		if (Dist < Best) { Best = Dist; bHit = true; }
	}
	return Best;
}

void AScrapSwarm::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Game.IsValid()) Game = GetWorld()->GetAuthGameMode<AScrapGameMode>();
	Player = Cast<AScrapPlayer>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Game.IsValid() || !Player || UScrapBalance::Get().Enemies.IsEmpty()) return;

	const float Round = Game->GetThreat();
	for (int32 i = Markers.Num() - 1; i >= 0; --i)
	{
		Markers[i].Age += Dt;
		if (Markers[i].Age < UScrapBalance::Get().SpawnWarningSeconds) continue;
		const FScrapMarker M = Markers[i];
		Markers.RemoveAtSwap(i);
		SpawnEnemy(M.Type, M.Pos, Round, M.bElite);
	}
	for (const TPair<int32, FVector>& S : SpawnQueue) SpawnEnemy(S.Key, S.Value, Round, false);
	SpawnQueue.Reset();
	for (FScrapEnemy& H : Halves) if (Enemies.Num() < MaxEnemies) { H.Uid = NextUid++; Enemies.Add(H); }
	Halves.Reset();

	// Any of these can end the round, so the phase is checked before each.
	const int32 Steps = Game->GetSteps();
	for (int32 i = 0; i < Steps; ++i)
	{
		const float Step = Dt / Steps;
		if (Game->GetPhase() == EScrapPhase::Combat) TickEnemies(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickGadgets(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickChickens(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickShots(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickHazards(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickTraps(Step);
		if (Game->GetPhase() == EScrapPhase::Combat) TickPools(Step);
		TickDrops(Step);
		TickEffects(Step);
	}

	if (!FApp::CanEverRender()) return; // balance runs have no graphics
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()); PC && PC->PlayerCameraManager) CameraPos = PC->PlayerCameraManager->GetCameraLocation();
	DrawEverything();
	Player->DrawSelf(*this);
	FlushBatches();
}

void AScrapSwarm::TickEffects(float Dt)
{
	for (int32 i = Debris.Num() - 1; i >= 0; --i)
	{
		FScrapDebris& D = Debris[i];
		D.Life -= Dt;
		if (D.Life <= 0.f) { Debris.RemoveAtSwap(i); continue; }
		D.Vel.Z -= 1500.f * Dt;
		D.Pos += D.Vel * Dt;
		D.Rot += D.Spin * Dt;
		if (D.Pos.Z < D.Size * 0.5f) { D.Pos.Z = D.Size * 0.5f; D.Vel *= FVector(0.6f, 0.6f, -0.4f); }
	}
	for (int32 i = Pops.Num() - 1; i >= 0; --i)
	{
		Pops[i].Age += Dt;
		Pops[i].Pos.Z += 90.f * Dt;
		if (Pops[i].Age > 0.7f) Pops.RemoveAt(i);
	}
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FScrapPuff& P = Puffs[i];
		if ((P.Age += Dt) >= P.Life) { Puffs.RemoveAtSwap(i); continue; }
		P.Vel *= FMath::Exp(-2.5f * Dt);
		P.Pos += P.Vel * Dt;
	}
	BoltStreakTime -= Dt;
	for (int32 i = Slashes.Num() - 1; i >= 0; --i) if ((Slashes[i].Age += Dt) > 0.2f) Slashes.RemoveAtSwap(i);
	for (int32 i = Puddles.Num() - 1; i >= 0; --i) if ((Puddles[i].Age += Dt) > Puddles[i].Seconds) Puddles.RemoveAt(i);
	for (int32 i = Mushrooms.Num() - 1; i >= 0; --i) if ((Mushrooms[i].Age += Dt) > 3.2f) Mushrooms.RemoveAt(i);
	for (int32 i = Waves.Num() - 1; i >= 0; --i) if ((Waves[i].Age += Dt) > 0.35f) Waves.RemoveAtSwap(i);
	for (int32 i = Scorches.Num() - 1; i >= 0; --i) if ((Scorches[i].Age += Dt) > ScorchSeconds) Scorches.RemoveAt(i);
	for (int32 i = Flashes.Num() - 1; i >= 0; --i) if ((Flashes[i].Age += Dt) > 0.28f) Flashes.RemoveAtSwap(i);
	for (int32 i = Beams.Num() - 1; i >= 0; --i) if ((Beams[i].Age += Dt) > 0.12f) Beams.RemoveAtSwap(i);
}

void AScrapSwarm::TickShots(float Dt)
{
	const float Limit = Game->GetArenaHalf();
	for (int32 i = Shots.Num() - 1; i >= 0 && Shots.IsValidIndex(i); --i)
	{
		FScrapShot& S = Shots[i];
		TGuardValue<int32> Credit(Shooter, S.Weapon);
		if (S.Homing > 0.f)
		{
			const FScrapEnemy* Target = nullptr;
			float Best = FMath::Square(750.f);
			for (const FScrapEnemy& E : Enemies)
			{
				const float Sq = FVector::DistSquared(S.Pos, EnemyCenter(E));
				if (Sq < Best && !E.bHidden && !S.AlreadyHit.Contains(E.Uid)) { Best = Sq; Target = &E; }
			}
			if (Target)
			{
				const FVector Want = (EnemyCenter(*Target) - S.Pos).GetSafeNormal();
				S.Vel = FMath::VInterpNormalRotationTo(S.Vel.GetSafeNormal(), Want, Dt, S.Homing) * S.Vel.Size();
			}
		}

		const FVector From = S.Pos;
		const FVector To = S.Pos + S.Vel * FMath::Min(Dt, FMath::Max(0.f, S.Life));
		S.Life -= Dt;

		// Handle enemies in the order the shot meets them.
		TArray<TPair<float, uint32>, TInlineAllocator<8>> Met;
		for (const FScrapEnemy& E : Enemies)
		{
			FVector At;
			if (S.AlreadyHit.Contains(E.Uid) || !SweepBody(From, To, EnemyCenter(E), RadiusOf(E), HeightOf(E), S.Radius, At)) continue;
			Met.Emplace(FVector::Dist(From, At), E.Uid);
		}
		Met.Sort([](const TPair<float, uint32>& A, const TPair<float, uint32>& C) { return A.Key < C.Key; });

		bool bGone = false, bTurned = false;
		for (const TPair<float, uint32>& M : Met)
		{
			const int32 Index = FindByUid(M.Value);
			if (Index == INDEX_NONE) continue;
			S.AlreadyHit.Add(M.Value);
			const FVector Dir = S.Vel.GetSafeNormal();
			if (S.Explosion > 0.f)
			{
				S.Pos = From + Dir * M.Key;
				bGone = true;
				break;
			}
			AddHitEffects(Enemies[Index], S.Burn, S.Slow, S.Damage);
			Burst(From + Dir * M.Key, S.Color, 2, 220.f, 2.f);
			if (S.Chains > 0) Chain(S, M.Value);
			const int32 Still = FindByUid(M.Value);
			if (Still != INDEX_NONE) HurtEnemy(Still, S.Damage, S.bCrit, Dir * FVector(1, 1, 0) * S.Knockback, S.Color, S.Shape == EScrapGunShape::Flame);
			if (Game->GetPhase() != EScrapPhase::Combat) return; // that was the boss
			if (S.BouncesLeft > 0)
			{
				// Skips on to the closest one it has not touched yet.
				const FVector Here = From + Dir * M.Key;
				const FScrapEnemy* Next = nullptr;
				float Best = FMath::Square(750.f);
				for (const FScrapEnemy& E : Enemies)
				{
					const float Sq = FVector::DistSquared(Here, EnemyCenter(E));
					if (Sq < Best && !E.bHidden && !S.AlreadyHit.Contains(E.Uid)) { Best = Sq; Next = &E; }
				}
				if (Next)
				{
					if (S.BouncesLeft-- <= S.WeakBounces) { S.Damage *= 1.f - S.PierceLoss; S.Burn *= 1.f - S.PierceLoss; }
					S.Pos = Here;
					S.Vel = (EnemyCenter(*Next) - Here).GetSafeNormal() * S.Speed;
					S.Life = FMath::Max(S.Life, 900.f / FMath::Max(1.f, S.Speed));
					bTurned = true;
					break;
				}
			}
			if (S.PierceLeft-- <= 0) { bGone = true; break; }
			S.Damage *= 1.f - S.PierceLoss;
			S.Burn *= 1.f - S.PierceLoss;
		}

		if (!bGone && !bTurned)
		{
			S.Pos = To;
			if (S.Pos.Z < 4.f || FMath::Max(FMath::Abs(S.Pos.X), FMath::Abs(S.Pos.Y)) > Limit)
			{
				Burst(FVector(S.Pos.X, S.Pos.Y, FMath::Max(8.0, S.Pos.Z)), S.Color, 2, 160.f, 3.f);
				bGone = true;
			}
			else if (S.Life <= 0.f) bGone = true;
		}
		if (!bGone) continue;
		if (S.Explosion > 0.f)
		{
			const int32 Before = Blasts.Num();
			AddBlast(S.Pos, S.Explosion, S.Damage, 0.f, false);
			if (Blasts.Num() > Before)
			{
				FScrapBlast& B = Blasts.Last();
				B.bNuke = S.Shape == EScrapGunShape::Nuke;
				B.PoolSeconds = S.GroundFire;
				if (S.GroundFire > 0.f) B.Pool = B.bNuke ? EScrapPool::Toxic : EScrapPool::Fire;
			}
		}
		Shots.RemoveAtSwap(i);
	}
}

void AScrapSwarm::Chain(const FScrapShot& Shot, uint32 FirstUid)
{
	TArray<uint32, TInlineAllocator<8>> Done = { FirstUid };
	const int32 First = FindByUid(FirstUid);
	if (First == INDEX_NONE) return;
	FVector From = EnemyCenter(Enemies[First]);
	for (int32 Jump = 0; Jump < Shot.Chains; ++Jump)
	{
		int32 Best = INDEX_NONE;
		float BestSq = FMath::Square(ChainRange);
		for (int32 i = 0; i < Enemies.Num(); ++i)
		{
			const float Sq = FVector::DistSquared(From, EnemyCenter(Enemies[i]));
			if (Sq < BestSq && !Enemies[i].bHidden && !Done.Contains(Enemies[i].Uid)) { BestSq = Sq; Best = i; }
		}
		if (Best == INDEX_NONE) return;
		const FVector To = EnemyCenter(Enemies[Best]);
		Beams.Add({ From, To, 0.f, Shot.Color });
		Done.Add(Enemies[Best].Uid);
		From = To;
		HurtEnemy(Best, Shot.Damage * 0.7f, false, FVector::ZeroVector, Shot.Color);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

void AScrapSwarm::Explode(const FScrapBlast& Blast)
{
	Flashes.Add({ Blast.Pos + FVector(0, 0, 40), Blast.Radius, 0.f, FireColor });
	Burst(Blast.Pos + FVector(0, 0, 30), FireColor, 10, 620.f, 2.f);
	Puff(Blast.Pos + FVector(0, 0, 45), 5, Blast.Radius * 0.9f, Blast.Radius * 0.34f);
	Shockwave(Blast.Pos, Blast.Radius, FireColor);
	AScrapAudio::PlayAt(this, "Explode", Blast.Pos, FMath::Clamp(Blast.Radius / 220.f, 0.6f, 1.2f), FMath::Clamp(1.25f - Blast.Radius / 900.f, 0.8f, 1.15f));
	if (Blast.bNuke)
	{
		Mushrooms.Add({ FVector(Blast.Pos.X, Blast.Pos.Y, 0), 0.f, Blast.Radius / 480.f });
		for (const float Size : { 1.f, 1.7f, 2.6f }) Shockwave(Blast.Pos, Blast.Radius * Size, FLinearColor(0.7f, 1.f, 0.2f));
		Burst(Blast.Pos + FVector(0, 0, 60), FLinearColor(1.f, 0.8f, 0.2f), 26, 1200.f, 2.f);
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.9f, 0.85f);
		Player->AddShake(0.9f);
	}
	if (Scorches.Num() >= 28) Scorches.RemoveAt(0);
	Scorches.Add({ FVector(Blast.Pos.X, Blast.Pos.Y, 1.6f + 0.03f * FMath::RandHelper(30)), Blast.Radius * 0.62f, 0.f, FMath::FRand() });
	Player->AddShake(0.5f * FMath::Clamp(1.f - (FVector::Dist2D(Blast.Pos, Player->GetActorLocation()) - Blast.Radius) / 900.f, 0.f, 1.f));
	if (Blast.bHostile)
	{
		const float Feet = Player->GetActorLocation().Z - Player->GetHalfHeight();
		if (FVector::Dist2D(Blast.Pos, Player->GetActorLocation()) < Blast.Radius + Player->GetRadius() * 0.5f && Feet < 150.f)
		{
			if (Blast.Source < 0) HazardHit(Blast.Damage, Blast.Pos, Blast.Source); else Game->HitPlayer(Blast.Damage, Blast.Pos, Blast.Source);
		}
		if (Blast.Pool == EScrapPool::Oil) AddPool(Blast.Pos, Blast.Radius * 0.75f, EScrapPool::Oil, 0.f, Blast.Source, 7.f);
		else if (Blast.Pool != EScrapPool::None) AddPool(Blast.Pos, Blast.Radius * 0.62f, Blast.Pool, Blast.Damage * Game->GetMap().PoolDamage, Blast.Source, Game->GetMap().PoolSeconds);
		return;
	}
	TGuardValue<int32> Credit(Shooter, Blast.Weapon);
	if (Blast.Pool != EScrapPool::None) AddPool(Blast.Pos, Blast.Radius * 0.7f, Blast.Pool, Blast.Damage * 0.12f, INDEX_NONE, Blast.PoolSeconds, true);
	TGuardValue<bool> Hen(bByChicken, Blast.bChicken);
	TGuardValue<bool> NoLeech(bNoLeech, Blast.bBody);
	UScrapRun* Run = Game->GetRun();
	TArray<uint32> Caught;
	for (const FScrapEnemy& E : Enemies)
		if (FVector::Dist2D(E.Pos, Blast.Pos) < Blast.Radius + RadiusOf(E)) Caught.Add(E.Uid);
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		const bool bCrit = Blast.bBody && Run->Rng.FRand() * 100.f < Run->GetStat(EScrapStat::CritChance);
		HurtEnemy(Index, Blast.Damage * (bCrit ? 1.5f : 1.f), bCrit, (Enemies[Index].Pos - Blast.Pos).GetSafeNormal2D() * 420.f, FireColor);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

int32 AScrapSwarm::CountType(int32 Type) const
{
	int32 Count = 0;
	for (const FScrapEnemy& E : Enemies) Count += E.Type == Type;
	for (const FScrapMarker& M : Markers) Count += M.Type == Type;
	return Count;
}

void AScrapSwarm::DropBomb(const FVector& Pos)
{
	BombPos = Pos;
	BombFall = BombFallSeconds;
}

/** Worked out from the camera, so it also holds when nothing is being drawn. */
bool AScrapSwarm::IsOnScreen(const FScrapEnemy& E) const
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera) return false;
	const FVector At = Camera->GetCameraRotation().UnrotateVector(EnemyCenter(E) - Camera->GetCameraLocation());
	const float Reach = RadiusOf(E);
	if (At.X < -Reach) return false;
	int32 ViewX = 0, ViewY = 0;
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0)) PC->GetViewportSize(ViewX, ViewY);
	const float Wide = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	const float Tall = Wide * (ViewX > 0 && ViewY > 0 ? static_cast<float>(ViewY) / ViewX : 9.f / 16.f);
	const float Ahead = FMath::Max(0.f, static_cast<float>(At.X));
	return FMath::Abs(At.Y) < Ahead * Wide + Reach && FMath::Abs(At.Z) < Ahead * Tall + Reach;
}

void AScrapSwarm::DropScrap(float Damage, int32 Count, float Spread)
{
	const EScrapPool Pool = MapPool();
	const float Limit = Game->GetArenaHalf() - 100.f;
	const FVector Lead = Player->GetActorLocation() + Player->GetVelocity() * 0.5f;
	const float Turn = FMath::FRandRange(0.f, 360.f);
	for (int32 i = 0; i < Count; ++i)
	{
		// One where you are heading, the rest around it with room to run between.
		FVector At = i == 0 ? Lead : Lead + FRotator(0, Turn + 120.f * i, 0).Vector() * FMath::FRandRange(420.f, 700.f + 260.f * i * (Spread - 1.f));
		At = FVector(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), 0);
		const FVector Sky = At + FVector(250, 0, 2600);
		const int32 Before = Blasts.Num();
		AddBlast(At, 180.f, Damage, 1.5f + 0.12f * i, true, &Sky);
		if (Blasts.Num() == Before) return;
		Blasts.Last().Pool = Pool;
		Blasts.Last().Source = Pool == EScrapPool::Fire ? ScrapHazard::Lava : Pool == EScrapPool::Toxic ? ScrapHazard::Fallout : ScrapHazard::Scrapfall;
	}
}

void AScrapSwarm::DetonateBomb()
{
	const FVector Center = BombPos + FVector(0, 0, 120);
	for (int32 i = 0; i < 5; ++i) Flashes.Add({ Center + FMath::VRand() * 160.f * i, FMath::FRandRange(380.f, 620.f), 0.f, FireColor });
	Burst(Center, FireColor, 40, 1300.f, 2.f);
	Puff(Center, 14, 700.f, 230.f);
	for (const float Size : { 700.f, 1500.f, 2600.f }) Shockwave(BombPos, Size, FireColor);
	if (Scorches.Num() >= 28) Scorches.RemoveAt(0);
	Scorches.Add({ BombPos + FVector(0, 0, 2.6f), 420.f, 0.f, FMath::FRand() });
	AScrapAudio::Play(this, "BigExplode");
	Player->AddShake(1.2f);
	HostileShots.Reset();

	TArray<uint32> Caught;
	for (const FScrapEnemy& E : Enemies) if (IsOnScreen(E)) Caught.Add(E.Uid);
	UScrapRun* Run = Game->GetRun();
	const int32 Waiting = SpawnQueue.Num();
	const float Damage = GetNukeDamage();
	int32 Scrapped = 0;
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		// Counts for the score, but does not charge the next bomb.
		FScrapEnemy& E = Enemies[Index];
		const bool bTough = IsBig(E) || DefOf(E).Brain == EScrapBrain::Boss; // never finished off by it
		if (bTough || E.HP > Damage)
		{
			const float Took = FMath::Min(Damage, FMath::Max(0.f, E.HP - 1.f));
			E.HP -= Took;
			E.Flash = 1.f;
			Run->DamageDealt += Took;
			Run->NoteDamage(INDEX_NONE, Took, false);
			Pop(EnemyCenter(E) + FVector(0, 0, 50), FString::Printf(TEXT("%.0f"), Took), FireColor, 1.2f);
			continue;
		}
		++Scrapped;
		Run->DamageDealt += Enemies[Index].HP;
		Run->NoteDamage(INDEX_NONE, Enemies[Index].HP, !IsProp(Enemies[Index]));
		if (!IsProp(Enemies[Index])) CountKill(Enemies[Index].bElite);
		KillEnemy(Index, true);
	}
	SpawnQueue.SetNum(Waiting); // nothing crawls out of a nest that took a direct hit
	UE_LOG(LogScrap, Display, TEXT("Bomb hit %d for %.0f, scrapped %d, left %d"), Caught.Num(), Damage, Scrapped, Enemies.Num());
}

void AScrapSwarm::TickHazards(float Dt)
{
	if (BombFall > 0.f && (BombFall -= Dt) <= 0.f) DetonateBomb();
	const FVector Body = Player->GetActorLocation();
	const float Feet = Body.Z - Player->GetHalfHeight();
	const float Limit = Game->GetArenaHalf();

	for (int32 i = HostileShots.Num() - 1; i >= 0; --i)
	{
		FScrapHostileShot& S = HostileShots[i];
		if (S.Homing > 0.f)
		{
			// Follows for a while, then flies on. It never turns fast enough to catch somebody who keeps moving.
			S.Vel = FMath::VInterpNormalRotationTo(S.Vel.GetSafeNormal(), (Body - S.Pos).GetSafeNormal(), Dt, S.Homing) * S.Vel.Size();
			if (S.Life < 1.6f) S.Homing = 0.f;
		}
		const FVector To = S.Pos + S.Vel * Dt;
		FVector At;
		const bool bHit = SweepBody(S.Pos, To, Body, Player->GetRadius(), Player->GetHalfHeight() * 2.f, S.Radius, At);
		S.Pos = To;
		S.Life -= Dt;
		if (S.Bounces > 0 && !bHit && FMath::Max(FMath::Abs(S.Pos.X), FMath::Abs(S.Pos.Y)) > Limit)
		{
			--S.Bounces;
			if (FMath::Abs(S.Pos.X) > Limit) { S.Vel.X *= -1.f; S.Pos.X = FMath::Sign(S.Pos.X) * (Limit - 2.f); }
			if (FMath::Abs(S.Pos.Y) > Limit) { S.Vel.Y *= -1.f; S.Pos.Y = FMath::Sign(S.Pos.Y) * (Limit - 2.f); }
			S.Vel.Z = 0.f;
			S.Life = FMath::Max(S.Life, 2.2f);
			Burst(S.Pos, FLinearColor(0.5f, 1.f, 0.15f), 2, 200.f, 3.f);
		}
		const bool bGone = bHit || S.Life <= 0.f || S.Pos.Z < 5.f || FMath::Max(FMath::Abs(S.Pos.X), FMath::Abs(S.Pos.Y)) > Limit;
		const FVector From = S.Pos - S.Vel;
		const float Damage = S.Damage;
		const int32 Source = S.Source;
		if (bGone && !bHit && S.Life > 0.f) Burst(FVector(S.Pos.X, S.Pos.Y, FMath::Max(8.0, S.Pos.Z)), FLinearColor(1.f, 0.15f, 0.3f), 2, 190.f, 2.f);
		if (bGone) HostileShots.RemoveAtSwap(i);
		if (bHit) Game->HitPlayer(Damage, From, Source);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}

	for (int32 i = Rings.Num() - 1; i >= 0; --i)
	{
		FScrapRing& R = Rings[i];
		R.Radius += R.Speed * Dt;
		const float Dist = FVector::Dist2D(R.Pos, Body);
		if (!R.bHit && FMath::Abs(Dist - R.Radius) < 30.f + R.Speed * Dt * 0.5f && Feet < 40.f)
		{
			R.bHit = true;
			Game->HitPlayer(R.Damage, R.Pos, R.Source);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
		if (R.Radius > Limit * 1.5f) Rings.RemoveAtSwap(i);
	}

	// Explosions can set off more explosions, so take the ready ones out before running them.
	TArray<FScrapBlast> Ready;
	for (int32 i = Blasts.Num() - 1; i >= 0; --i)
	{
		Blasts[i].Age += Dt;
		if (Blasts[i].Age >= Blasts[i].Delay) { Ready.Add(Blasts[i]); Blasts.RemoveAtSwap(i); }
	}
	for (const FScrapBlast& B : Ready)
	{
		Explode(B);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

void AScrapSwarm::CountKill(bool bElite)
{
	if (!Game->GetRun()->AddKill(bElite)) return;
	const FVector Me = Player->GetActorLocation();
	Pop(Me + FVector(0, 0, 140), TEXT("LEVEL UP!"), FLinearColor(0.4f, 1.f, 0.35f), 1.7f);
	Shockwave(Me, 260.f, FLinearColor(0.3f, 1.f, 0.3f));
	AScrapAudio::Play(this, "Combine");
}

void AScrapSwarm::HurtEnemy(int32 Index, float Damage, bool bCrit, const FVector& Push, const FLinearColor& Color, bool bQuiet)
{
	FScrapEnemy& E = Enemies[Index];
	UScrapRun* Run = Game->GetRun();
	const FScrapEnemyDef& Def = DefOf(E);
	if (IsBig(E) && Def.Brain != EScrapBrain::Boss) Damage *= 1.f + Run->GetPerk(EScrapPerk::BigGame) / 100.f;
	// A riot shield stops most of what comes from the front. Fire, lightning and flanking get round it.
	if (Def.Brain == EScrapBrain::Guard && !Push.IsNearlyZero() && (Push.GetSafeNormal2D() | FRotator(0, E.Yaw, 0).Vector()) < -0.45f)
	{
		Damage *= 0.35f;
		E.Charge = 1.f; // the shield lights up
	}
	if (E.HP >= E.MaxHP && Def.Brain != EScrapBrain::Boss && !Def.bMiniBoss) Damage *= 1.f + Run->GetPerk(EScrapPerk::FirstBlood) / 100.f;
	Damage = FMath::Max(1.f, Damage);
	Run->DamageDealt += FMath::Min(E.HP, Damage);
	Run->Count("Damage", FMath::Min(E.HP, Damage));
	Run->NoteDamage(Shooter, FMath::Min(E.HP, Damage), false);
	Run->Best("BestHit", Damage);
	if (bCrit)
	{
		Run->Count("Crits");
		if (Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::CritBlast)) AddBlast(E.Pos, 150.f, Damage * 0.6f, 0.05f, false);
	}
	if (!bQuiet && Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::SlowHit)) E.SlowTime = FMath::Max(E.SlowTime, 1.5f);
	if (Run->ChargeSpecial(FMath::Min(E.HP, Damage)))
	{
		AScrapAudio::Play(this, "Combine");
		Shockwave(Player->GetActorLocation(), 320.f, Run->GetSpecial()->Color);
	}
	if (bNoLeech) Run->Count("HitsLanded"); else Run->OnHitLanded(GetWorld()->GetTimeSeconds());
	E.HP -= Damage;
	if (Def.Brain != EScrapBrain::Boss && !IsBig(E) && E.HP < E.MaxHP * Run->GetPerk(EScrapPerk::Execute) / 100.f) E.HP = 0.f;
	if (Def.IsProp() && Run->GetPerk(EScrapPerk::Unplug) > 0.f) E.HP = 0.f; // one hit is enough
	if (E.HP <= 0.f && Def.Trick == EScrapTrick::Revive && Game->GetThreat() >= TricksFrom && !E.bRevived && !E.bElite && FMath::FRand() < 0.35f)
	{
		// Some things survive anything, once.
		E.bRevived = true;
		E.HP = E.MaxHP * 0.4f;
		E.SlowTime = 0.8f;
		E.HealFlash = 1.f;
		++TricksDone;
		Pop(EnemyCenter(E) + FVector(0, 0, 60), TEXT("NOT DEAD YET"), FLinearColor(0.5f, 1.f, 0.2f), 1.1f);
		Puff(EnemyCenter(E), 3, 140.f, 40.f, FLinearColor(0.1f, 0.2f, 0.03f));
	}
	E.Flash = bQuiet ? FMath::Max(E.Flash, 0.35f) : 1.f;
	const FVector Thrown = Push * DefOf(E).KnockbackTaken * (E.bElite ? 0.3f : 1.f);
	E.Knock += Thrown;
	if (E.Bite == EScrapBite::Ready && Thrown.SizeSquared() > FMath::Square(320.f))
	{
		// A heavy blow knocks it out of its attack.
		E.Bite = EScrapBite::None;
		E.Rear = 0.f;
		E.AttackCooldown = 0.35f;
		++BitesStopped;
	}
	if (!bQuiet || FMath::FRand() < 0.2f)
	{
		Pop(E.Pos + FVector(0, 0, HeightOf(E) * 1.05f), FString::FromInt(FMath::RoundToInt(Damage)), bCrit ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor::White, bCrit ? 1.5f : 1.f);
	}
	Player->NotifyHitLanded(E.HP <= 0.f);
	if (!bQuiet)
	{
		static const FName Hits[] = { "Hit1", "Hit2", "Hit3" };
		AScrapAudio::PlayAt(this, bCrit ? FName("Crit") : Hits[FMath::RandHelper(3)], E.Pos, 1.f, FMath::Clamp(60.f / RadiusOf(E), 0.65f, 1.3f));
	}
	if (E.HP <= 0.f)
	{
		if (!Def.IsProp()) { Run->NoteDamage(Shooter, 0.f, true); CountKill(IsBig(E)); }
		KillEnemy(Index, true);
	}
}

void AScrapSwarm::KillEnemy(int32 Index, bool bReward)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapEnemy E = Enemies[Index];
	const FScrapEnemyDef& D = DefOf(E);
	const FVector Center = EnemyCenter(E);
	Enemies.RemoveAtSwap(Index);
	const bool bBig = E.bElite || D.bMiniBoss;
	Burst(Center, D.Color, bBig ? 22 : 6, 420.f * E.Scale);
	Burst(Center, FireColor, bBig ? 14 : 5, 460.f, 2.f);
	Puff(Center, bBig ? 7 : 2, 150.f, RadiusOf(E) * 0.95f);
	if (E.bElite) { Shockwave(E.Pos, RadiusOf(E) * 4.f, FLinearColor(1.f, 0.1f, 0.7f)); Player->AddShake(0.4f); }
	if (D.bMiniBoss)
	{
		Shockwave(E.Pos, 900.f, FireColor);
		Player->AddShake(0.8f);
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.7f, 1.15f);
		Pop(Center + FVector(0, 0, 120), D.DisplayName.ToUpper() + TEXT(" SCRAPPED!"), FLinearColor(1.f, 0.75f, 0.1f), 1.9f);
	}
	static const FName Kills[] = { "Kill1", "Kill2", "Kill3" };
	AScrapAudio::PlayAt(this, Kills[FMath::RandHelper(3)], Center, E.bElite ? 1.6f : 1.f, FMath::Clamp(60.f / RadiusOf(E), 0.6f, 1.35f));
	if (!bReward) return;
	if (D.bMiniBoss || D.Brain == EScrapBrain::Boss) UE_LOG(LogScrap, Display, TEXT("BOT BOSS %s lasted=%.0f angry=%d big=%d"), *D.Id.ToString(), E.Age, E.bAngered ? 1 : 0, D.Brain == EScrapBrain::Boss ? 1 : 0);
	if (const EScrapPool Pool = MapPool(); Pool != EScrapPool::None && (D.Trick == EScrapTrick::DeathPool || (D.Trick == EScrapTrick::Halve && E.bHalf)) && (D.Radius > 34.f || FMath::FRand() < 0.2f))
	{
		++TricksDone;
		AddPool(E.Pos, FMath::Clamp(RadiusOf(E) * 1.5f, 70.f, 175.f), Pool, E.Damage * Game->GetMap().PoolDamage, E.Type, Game->GetMap().PoolSeconds);
	}
	if (D.Trick == EScrapTrick::Halve && !E.bHalf)
	{
		++TricksDone;
		for (const float Side : { -1.f, 1.f })
		{
			FScrapEnemy H = E;
			H.bHalf = true;
			H.Bite = EScrapBite::None;
			H.Rear = 0.f;
			H.bElite = false;
			H.Scale = E.Scale * 0.68f;
			H.MaxHP = H.HP = E.MaxHP * (E.bElite ? 0.12f : 0.3f);
			H.Damage = E.Damage * 0.65f;
			H.Speed = E.Speed * 1.3f;
			H.Age = H.Charge = H.Lunge = H.Flash = H.BurnTime = H.BurnPerSecond = 0.f;
			H.Pos = FVector(E.Pos.X, E.Pos.Y, 0) + FRotator(0, E.Yaw + 90.f * Side, 0).Vector() * RadiusOf(E) * 0.6f;
			H.Knock = FRotator(0, E.Yaw + 90.f * Side, 0).Vector() * 650.f;
			Halves.Add(H);
		}
	}
	if (D.IsProp()) { BreakDataCenter(E); return; }
	if (D.Brain == EScrapBrain::Runner)
	{
		++BanditsCaught;
		Pop(Center + FVector(0, 0, 110), TEXT("JACKPOT!"), FLinearColor(1.f, 0.8f, 0.1f), 2.f);
		Shockwave(E.Pos, 420.f, FLinearColor(1.f, 0.75f, 0.1f));
		AScrapAudio::Play(this, "Combine");
	}

	UScrapRun* Run = Game->GetRun();
	Run->Count(FName(TEXT("Kill:") + D.Id.ToString()));
	if (E.bElite) Run->Count("Elites");
	if (D.Brain == EScrapBrain::Runner) Run->Count("Bandits");
	else if (D.bMiniBoss) Run->Count("MiniBosses");
	if (D.Brain == EScrapBrain::Boss) Run->Count("Bosses");
	int32 HenBolts = 0;
	if (bByChicken)
	{
		Run->Count("ChickenKills");
		if (Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::ChickenHeal)) Run->Heal(1.f);
		if (!Game->IsEndless() && Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::ChickenBolts)) HenBolts = 1;
	}
	const float PayChance = FMath::Max(B.BoltChanceMin, 1.f - B.BoltChanceLostPerRound * (Game->GetRound() - 1)) * (Game->IsBreakRound() ? B.BreakBoltChance : 1.f);
	int32 Left = Game->IsEndless() ? 0 : E.bElite ? B.EliteBolts : D.Brain == EScrapBrain::Runner ? D.Bolts + FMath::RoundToInt(B.BanditBoltsPerRound * Game->GetRound()) : D.bMiniBoss || Run->Rng.FRand() < PayChance ? D.Bolts : 0;
	if (E.bHalf) Left = FMath::Min(Left, 1);
	// Share big payouts between a few bolts, and fold into existing ones when the floor is full.
	Left += HenBolts;
	const int32 Pieces = FMath::Clamp(Left, 0, 8);
	for (int32 i = 0; i < Pieces; ++i)
	{
		const int32 Value = FMath::DivideAndRoundUp(Left, Pieces - i);
		Left -= Value;
		if (Drops.Num() >= MaxDrops) { Drops[FMath::RandHelper(Drops.Num())].Value += Value; continue; }
		FScrapDrop Drop;
		Drop.Pos = Center;
		Drop.Vel = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), 380.f) * E.Scale;
		Drop.Value = Value;
		Drops.Add(Drop);
	}
	if (bBig || FMath::FRand() < B.RepairKitChance * (1.f + Run->GetPerk(EScrapPerk::Kits) / 100.f))
	{
		FScrapDrop Kit;
		Kit.Pos = Center;
		Kit.Vel = FVector(0, 0, 420.f);
		Kit.bRepair = true;
		Drops.Add(Kit);
	}
	if (Game->TakeBoxDue())
	{
		FScrapDrop Box;
		Box.Pos = Center;
		Box.Vel = FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 460.f);
		Box.bBox = true;
		Drops.Add(Box);
		Shockwave(E.Pos, 260.f, FLinearColor(0.8f, 0.3f, 1.f));
		AScrapAudio::PlayAt(this, "Combine", Center, 0.8f, 0.8f);
	}

	const int32 Child = D.SpawnOnDeath.IsNone() ? INDEX_NONE : B.FindEnemyIndex(D.SpawnOnDeath);
	for (int32 i = 0; i < D.SpawnOnDeathCount && Child != INDEX_NONE; ++i)
		SpawnQueue.Emplace(Child, FVector(E.Pos.X, E.Pos.Y, 0) + FRotator(0, 360.f * i / D.SpawnOnDeathCount, 0).Vector() * 60.f);

	// Shooting a Ticker sets it off among its friends.
	if (D.Brain == EScrapBrain::Bomber) AddBlast(E.Pos, D.BlastRadius * E.Scale, E.Damage * 2.f, 0.08f, false);
	if (Run->Rng.FRand() * 100.f < Run->GetStat(EScrapStat::Volatile)) AddBlast(E.Pos, 190.f, 6.f + E.MaxHP * 0.25f * Run->GetDamageMultiplier(), 0.08f, false);
	if (D.Brain == EScrapBrain::Boss)
	{
		for (int32 i = 0; i < 6; ++i) Flashes.Add({ Center + FMath::VRand() * 200.f, FMath::FRandRange(200.f, 420.f), 0.f, FireColor });
		Burst(Center, D.Color, 50, 1100.f);
		Puff(Center, 16, 500.f, 210.f);
		Shockwave(E.Pos, 1500.f, FireColor);
		AScrapAudio::Play(this, "BigExplode");
		Player->AddShake(1.4f);
		Game->OnBossKilled();
	}
}

void AScrapSwarm::TickDrops(float Dt)
{
	UScrapRun* Run = Game->GetRun();
	const bool bAlive = Run && Run->HP > 0.f;
	const FVector Target = Player->GetActorLocation() - FVector(0, 0, 30);
	const float Radius = Run ? Run->GetPickupRadius() : 0.f;
	int32 Zaps = 0;
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FScrapDrop& D = Drops[i];
		D.Age += Dt;
		const float Dist = FVector::Dist(D.Pos, Target);
		if (!D.bRolled)
		{
			// Pickup range is also the chance that a bolt comes by itself, from anywhere. At 100% they all do.
			D.bRolled = true;
			if (Run && !D.bRepair && !D.bBox && FMath::FRand() * 100.f < Run->GetStat(EScrapStat::Magnet)) D.Pull = 1.f;
		}
		if (D.bLost) { D.Pull = 0.f; continue; }
		if (bAlive && D.Age > 0.25f && (D.Pull > 0.f || bVacuum || Dist < Radius))
		{
			D.Pull = FMath::Min(D.Pull + 3900.f * Dt, bVacuum ? 5200.f : 2200.f);
			const float Step = FMath::Max(D.Pull, 200.f) * Dt;
			if (Dist <= Step + 45.f)
			{
				if (D.bBox)
				{
					++Run->PendingBoxes;
					Run->Count("Boxes");
					AScrapAudio::Play(this, "Combine");
					Shockwave(Player->GetActorLocation(), 240.f, FLinearColor(0.8f, 0.3f, 1.f));
					Pop(Player->GetActorLocation() + FVector(0, 0, 130), TEXT("MYSTERY BOX!"), FLinearColor(0.85f, 0.5f, 1.f), 1.7f);
				}
				else if (D.bRepair)
				{
					const float Amount = (2.f + Run->GetMaxHP() * 0.12f) * (1.f + Run->GetPerk(EScrapPerk::KitPower) / 100.f);
					Run->Count("Kits");
					Run->Heal(Amount);
					AScrapAudio::Play(this, "Heal");
					Shockwave(Player->GetActorLocation(), 190.f, FLinearColor(0.2f, 1.f, 0.35f));
					Pop(Player->GetActorLocation() + FVector(0, 0, 110), FString::Printf(TEXT("+%d"), FMath::RoundToInt(Amount)), FLinearColor(0.3f, 1.f, 0.3f), 1.3f);
				}
				else
				{
					Run->EarnBolts(D.Value * (Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::DoubleBolt) ? 2 : 1));
					if (Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::BoltZap)) ++Zaps;
					// Each bolt in a streak rings a little higher.
					BoltStreak = BoltStreakTime > 0.f ? FMath::Min(BoltStreak + 1, 14) : 0;
					BoltStreakTime = 0.6f;
					AScrapAudio::Play(this, "Bolt", nullptr, 1.f, FMath::Pow(2.f, BoltStreak / 14.f) * 0.9f);
				}
				Drops.RemoveAtSwap(i);
				continue;
			}
			D.Pos += (Target - D.Pos) / Dist * Step;
			continue;
		}
		D.Vel.Z -= 1400.f * Dt;
		D.Pos += D.Vel * Dt;
		const float Wall = Game->GetArenaHalf() - 30.f;
		D.Pos.X = FMath::Clamp(D.Pos.X, -Wall, Wall);
		D.Pos.Y = FMath::Clamp(D.Pos.Y, -Wall, Wall);
		if (D.Pos.Z < 16.f) { D.Pos.Z = 16.f; D.Vel *= FVector(0.3f, 0.3f, -0.35f); }
	}
	// Zapping can drop more bolts, so it waits until the list has been walked.
	for (; Zaps > 0 && Game->GetPhase() == EScrapPhase::Combat; --Zaps) Zap(Player->GetActorLocation(), 1000.f, GadgetDamage(10.f, 2.f, EScrapStat::Engineering), FLinearColor(1.f, 0.8f, 0.2f));
}

/** Big Chungus explodes when he is hurt. Nobody else does, and no item gives it. */
void AScrapSwarm::HurtBlast(const FVector& Pos)
{
	UScrapRun* Run = Game->GetRun();
	const float Damage = Run->GetHurtBlast();
	if (Damage <= 0.f || !Run->TakeHurtBlast(GetWorld()->GetTimeSeconds())) return;
	const int32 Before = Blasts.Num();
	AddBlast(FVector(Pos.X, Pos.Y, 0), 300.f, Damage, 0.05f, false);
	if (Blasts.Num() > Before) Blasts.Last().bBody = true;
}

void AScrapSwarm::Zap(const FVector& From, float Range, float Damage, const FLinearColor& Color)
{
	const FScrapEnemy* Target = FindNearest(From, Range);
	if (!Target) return;
	const FVector To = EnemyCenter(*Target);
	Beams.Add({ From, To, 0.f, Color });
	AScrapAudio::PlayAt(this, "Fire_Smg", From, 0.45f, 1.8f);
	const int32 Index = FindByUid(Target->Uid);
	if (Index != INDEX_NONE) HurtEnemy(Index, Damage, false, FVector::ZeroVector, Color);
}

/** They run at the nearest enemy that is not too far from you, peck it, and trot back when there is nothing to do. */
void AScrapSwarm::TickChickens(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0);
	const int32 Count = FMath::Min(8, FMath::RoundToInt(Run->GetPerk(EScrapPerk::Chicken)));
	while (Chickens.Num() < Count)
	{
		FScrapChicken C;
		C.Pos = Me + FRotator(0, 70.f + 140.f * Chickens.Num(), 0).Vector() * 130.f;
		C.EggIn = 2.f + 0.7f * Chickens.Num();
		Chickens.Add(C);
		Puff(C.Pos + FVector(0, 0, 30), 3, 120.f, 40.f, FLinearColor(0.6f, 0.6f, 0.6f));
	}
	if (Chickens.Num() > Count) Chickens.SetNum(Count);

	const float Power = 1.f + Run->GetPerk(EScrapPerk::ChickenDamage) / 100.f, Quick = 1.f + Run->GetPerk(EScrapPerk::ChickenSpeed) / 100.f;
	const float Bite = (B.ChickenDamage + B.ChickenDamagePerRound * (Game->GetThreat() - 1.f)) * Run->GetGadgetMultiplier() * Power;
	const float Limit = Game->GetArenaHalf() - 30.f;
	const FLinearColor Feather(1.f, 0.85f, 0.4f);
	TGuardValue<bool> Hen(bByChicken, true);
	for (int32 i = 0; i < Chickens.Num(); ++i)
	{
		FScrapChicken& C = Chickens[i];
		C.Wait -= Dt;
		C.Peck = FMath::Max(0.f, C.Peck - Dt * 5.f);
		// The first one is the golden one. Bolts are worth nothing in endless, so nobody drops them there.
		if (const int32 Gold = FMath::RoundToInt(Run->GetPerk(EScrapPerk::ChickenGold)); i == 0 && Gold > 0 && !Game->IsEndless() && (C.GoldIn -= Dt) <= 0.f)
		{
			C.GoldIn += 1.f;
			GoldBolts += Gold;
			if (Drops.Num() >= MaxDrops) Drops[FMath::RandHelper(Drops.Num())].Value += Gold;
			else
			{
				FScrapDrop Drop;
				Drop.Pos = C.Pos + FVector(0, 0, 40);
				Drop.Vel = FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), 300.f);
				Drop.Value = Gold;
				Drops.Add(Drop);
			}
		}
		if (FVector::Dist2D(C.Pos, Me) > 2600.f) C.Pos = Me;

		const FScrapEnemy* Target = nullptr;
		float Best = MAX_flt;
		for (const FScrapEnemy& E : Enemies)
		{
			const float Away = FVector::Dist2D(E.Pos, Me);
			if (E.bHidden || Away > B.ChickenRange + RadiusOf(E)) continue;
			float Score = (IsProp(E) ? 5000.f : 0.f) + FVector::Dist2D(E.Pos, C.Pos) + 0.35f * Away - (E.Uid == C.Target ? 120.f : 0.f);
			for (int32 j = 0; j < Chickens.Num(); ++j) if (j != i && Chickens[j].Target == E.Uid) Score += 350.f; // spread out
			if (Score < Best) { Best = Score; Target = &E; }
		}
		C.Target = Target ? Target->Uid : 0;
		// Beside and behind you, so it does not stand in front of your eyes.
		const FVector Home = Me + FRotator(0, Player->GetControlRotation().Yaw + (i % 2 ? -115.f : 115.f) + 14.f * (i / 2), 0).Vector() * (170.f + 45.f * (i / 2));
		const FVector To = ((Target ? Target->Pos : Home) - C.Pos) * FVector(1, 1, 0);
		const float Reach = Target ? RadiusOf(*Target) + 48.f : 40.f, Dist = To.Size();
		const FVector Want = Dist > Reach ? To / Dist * FMath::Min(B.ChickenRunSpeed * Quick, (Dist - Reach) * 9.f + 60.f) : FVector::ZeroVector;
		C.Vel = FMath::Lerp(C.Vel, Want, FMath::Min(1.f, Dt * 11.f));
		C.Pos += C.Vel * Dt;
		if (const FVector Off = C.Pos - Me; Off.SizeSquared() < FMath::Square(125.f)) C.Pos += Off.GetSafeNormal2D() * 500.f * Dt; // and walks round you
		C.Pos.X = FMath::Clamp(C.Pos.X, -Limit, Limit);
		C.Pos.Y = FMath::Clamp(C.Pos.Y, -Limit, Limit);
		C.Step += C.Vel.Size() * Dt * 0.055f;
		if (Target || C.Vel.SizeSquared() > 900.f) C.Yaw = FMath::FixedTurn(C.Yaw, To.Rotation().Yaw, 900.f * Dt);

		if (Run->GetPerk(EScrapPerk::ChickenEggs) > 0.f && Target && (C.EggIn -= Dt * Quick) <= 0.f)
		{
			C.EggIn = 4.f / Run->GetPerk(EScrapPerk::ChickenEggs);
			Eggs.Add({ C.Pos });
			AScrapAudio::PlayAt(this, "Lock", C.Pos, 0.5f, 1.5f);
		}
		// Anything below may remove enemies, so Target is not used after it.
		if (Target && Dist <= Reach + 25.f && C.Wait <= 0.f)
		{
			C.Wait = B.ChickenCooldown / Quick;
			C.Peck = 1.f;
			const int32 Index = FindByUid(C.Target);
			AScrapAudio::PlayAt(this, "Hit2", C.Pos, 0.7f, 1.7f);
			Burst(EnemyCenter(Enemies[Index]), Feather, 2, 260.f, 1.f);
			if (Run->GetPerk(EScrapPerk::ChickenFire) > 0.f) AddHitEffects(Enemies[Index], Bite * 0.6f * Run->GetPerk(EScrapPerk::ChickenFire), 0.f, Bite);
			HurtEnemy(Index, Bite, false, To.GetSafeNormal2D() * 220.f, Feather);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
		if (Run->GetPerk(EScrapPerk::ChickenLaser) > 0.f && (C.ZapIn -= Dt * Quick) <= 0.f)
		{
			C.ZapIn = 1.6f / Run->GetPerk(EScrapPerk::ChickenLaser);
			Zap(C.Pos + FVector(0, 0, 75), 900.f, Bite * 1.5f, FLinearColor(1.f, 0.08f, 0.05f));
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}
	for (int32 i = Eggs.Num() - 1; i >= 0; --i)
	{
		if ((Eggs[i].Age += Dt) < 1.1f) continue;
		const int32 Before = Blasts.Num();
		AddBlast(Eggs[i].Pos, 190.f, Bite * 2.2f, 0.f, false);
		if (Blasts.Num() > Before) Blasts.Last().bChicken = true;
		Eggs.RemoveAtSwap(i);
	}
}
