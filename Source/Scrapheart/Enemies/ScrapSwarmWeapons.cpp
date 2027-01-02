// The player's weapons: shots, blows, explosions, burning and the special that drops a bomb.
#include "ScrapSwarm.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

void AScrapSwarm::Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& W, int32 Tier, float RangeScale, int32 Slot)
{
	if (!Game.IsValid()) return;
	++TimesFired;
	UScrapRun* Run = Game->GetRun();
	struct FFireSound
	{
		FName Name;
		float Pitch;
	};
	static const FFireSound FireSounds[] = { { "Fire_Rifle", 1 }, { "Fire_Smg", 1 }, { "Fire_Shotgun", 1 }, { "Fire_Sniper", 1 },
		{ "Fire_Launcher", 1 }, { "Fire_Welder", 1 }, { "Fire_Saw", 1 }, { "Fire_Flame", 1 }, { "Fire_Fist", 1 }, { "Fire_Needle", 1 },
		{ "Fire_Sniper", 1.35f }, { "Fire_Smg", 0.8f }, { "Fire_Welder", 1.6f }, { "Fire_Flame", 1.7f }, { "Fire_Needle", 0.7f },
		{ "Fire_Saw", 1.4f }, { "Fire_Launcher", 1.3f } };
	static const FFireSound Deep = { "Fire_Launcher", 0.6f }, Hum = { "Fire_Welder", 0.7f };
	const FFireSound& Bang = W.Shape == EScrapGunShape::Nuke || W.Shape == EScrapGunShape::Eruptor ? Deep
		: W.Shape == EScrapGunShape::Gamma														   ? Hum
										   : FireSounds[FMath::Min(static_cast<int32>(W.Shape), static_cast<int32>(UE_ARRAY_COUNT(FireSounds)) - 1)];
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
	if (Burn <= 0.f && Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::Ignite))
		Burn = FMath::Max(1.f, 2.f + Damage * 0.35f + Run->GetStat(EScrapStat::Fire) * UScrapBalance::Get().BurnPerFire);
	if (Burn > 0.f)
	{
		Burn *= 1.f + Run->GetPerk(EScrapPerk::BurnPower) / 100.f;
		E.BurnTime = 3.f;
		if (Burn >= E.BurnPerSecond)
		{
			E.BurnPerSecond = Burn;
			E.BurnWeapon = Shooter;
		}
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
	AScrapAudio::PlayAt(
		this, bMotor ? FName("Fire_Saw") : FName("Fire_Fist"), Pos, bMotor ? 0.6f : 0.9f, FMath::Clamp(1.5f - Heavy * 0.55f, 0.65f, 1.4f));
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
		if (bSlam)
			bHit = Gap < Reach * 0.6f;
		else if (W.Melee == EScrapMelee::Thrust)
		{
			const float Along = To | Flat;
			bHit = Along > -Size && Along - Size < Reach && FMath::Abs(FVector::CrossProduct(To, Flat).Z) < Size + 34.f + W.ShotRadius;
		}
		else
			bHit = Gap < Reach && (W.Melee == EScrapMelee::Spin || Gap < 25.f || (To.GetSafeNormal() | Flat) > Wide);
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
			if (Enemies[Index].Tapped & Bit)
			{
				Damage *= W.SecondHit;
				Burst(EnemyCenter(Enemies[Index]), FLinearColor(1.f, 0.85f, 0.3f), 5, 420.f, 2.5f);
			}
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
				if (Sq < Best && !E.bHidden && !S.AlreadyHit.Contains(E.Uid))
				{
					Best = Sq;
					Target = &E;
				}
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
			if (Still != INDEX_NONE)
				HurtEnemy(Still, S.Damage, S.bCrit, Dir * FVector(1, 1, 0) * S.Knockback, S.Color, S.Shape == EScrapGunShape::Flame);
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
					if (Sq < Best && !E.bHidden && !S.AlreadyHit.Contains(E.Uid))
					{
						Best = Sq;
						Next = &E;
					}
				}
				if (Next)
				{
					if (S.BouncesLeft-- <= S.WeakBounces)
					{
						S.Damage *= 1.f - S.PierceLoss;
						S.Burn *= 1.f - S.PierceLoss;
					}
					S.Pos = Here;
					S.Vel = (EnemyCenter(*Next) - Here).GetSafeNormal() * S.Speed;
					S.Life = FMath::Max(S.Life, 900.f / FMath::Max(1.f, S.Speed));
					bTurned = true;
					break;
				}
			}
			if (S.PierceLeft-- <= 0)
			{
				bGone = true;
				break;
			}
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
			else if (S.Life <= 0.f)
				bGone = true;
		}
		if (!bGone) continue;
		if (S.Explosion > 0.f)
		{
			if (FScrapBlast* B = AddBlast(S.Pos, S.Explosion, S.Damage, 0.f, false))
			{
				B->bNuke = S.Shape == EScrapGunShape::Nuke;
				B->PoolSeconds = S.GroundFire;
				if (S.GroundFire > 0.f) B->Pool = B->bNuke ? EScrapPool::Toxic : EScrapPool::Fire;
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
			if (Sq < BestSq && !Enemies[i].bHidden && !Done.Contains(Enemies[i].Uid))
			{
				BestSq = Sq;
				Best = i;
			}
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
	AScrapAudio::PlayAt(
		this, "Explode", Blast.Pos, FMath::Clamp(Blast.Radius / 220.f, 0.6f, 1.2f), FMath::Clamp(1.25f - Blast.Radius / 900.f, 0.8f, 1.15f));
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
			if (Blast.Source < 0)
				HazardHit(Blast.Damage, Blast.Pos, Blast.Source);
			else
				Game->HitPlayer(Blast.Damage, Blast.Pos, Blast.Source);
		}
		if (Blast.Pool == EScrapPool::Oil)
			AddPool(Blast.Pos, Blast.Radius * 0.75f, EScrapPool::Oil, 0.f, Blast.Source, 7.f);
		else if (Blast.Pool != EScrapPool::None)
			AddPool(Blast.Pos, Blast.Radius * 0.62f, Blast.Pool, Blast.Damage * Game->GetMap().PoolDamage, Blast.Source, Game->GetMap().PoolSeconds);
		return;
	}
	TGuardValue<int32> Credit(Shooter, Blast.Weapon);
	if (Blast.Pool != EScrapPool::None)
		AddPool(Blast.Pos, Blast.Radius * 0.7f, Blast.Pool, Blast.Damage * 0.12f, INDEX_NONE, Blast.PoolSeconds, true);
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

/** Big Chungus explodes when he is hurt. Nobody else does, and no item gives it. */
void AScrapSwarm::HurtBlast(const FVector& Pos)
{
	UScrapRun* Run = Game->GetRun();
	const float Damage = Run->GetHurtBlast();
	if (Damage <= 0.f || !Run->TakeHurtBlast(GetWorld()->GetTimeSeconds())) return;
	if (FScrapBlast* Mine = AddBlast(FVector(Pos.X, Pos.Y, 0), 300.f, Damage, 0.05f, false)) Mine->bBody = true;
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

float AScrapSwarm::GetNukeDamage() const
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FScrapSpecialDef* Nuke = B.Specials.FindByPredicate([](const FScrapSpecialDef& S) { return S.Kind == EScrapSpecial::Bomb; });
	return (Nuke ? Nuke->Power : 0.f) * FullHealth(B.Enemies[0], Game->GetThreat(), false);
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
	for (const FScrapEnemy& E : Enemies)
		if (IsOnScreen(E)) Caught.Add(E.Uid);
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
