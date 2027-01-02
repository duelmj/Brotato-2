// How ordinary evil clankers and mini bosses move and decide. Which brain and trick each has is in Config/DefaultGame.ini.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

namespace
{
	/** To the left of where it looks. */
	FVector SideOf(const FVector& Dir) { return FVector(-Dir.Y, Dir.X, 0); }

	/** Half of them circle one way, half the other. */
	float HandOf(const FScrapEnemy& E) { return E.Uid % 2 ? 1.f : -1.f; }
}

void AScrapSwarm::TickEnemies(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FVector PlayerPos = Player->GetActorLocation();
	const bool bStun = Game->GetRun()->IsSpecialActive(EScrapSpecial::Stun);
	const float Aura = FMath::Min(0.6f, Game->GetRun()->GetPerk(EScrapPerk::Aura) / 100.f);
	for (FScrapEnemy& E : Enemies)
	{
		const FScrapEnemyDef& D = DefOf(E);
		if (bStun && D.Brain != EScrapBrain::Boss)
		{
			// Frozen: it can be hit and pushed, but does nothing itself.
			E.Vel = FVector::ZeroVector;
			E.Flash = FMath::Max(0.f, E.Flash - Dt * 7.f);
			E.Knock *= FMath::Exp(-7.f * Dt);
			E.Pos += E.Knock * FVector(1, 1, 0) * Dt;
			continue;
		}
		E.Age += Dt;
		E.StateTime += Dt;
		E.Timer -= Dt;
		E.AttackCooldown -= Dt;
		E.Flash = FMath::Max(0.f, E.Flash - Dt * 7.f);
		E.HealFlash = FMath::Max(0.f, E.HealFlash - Dt * 2.f);
		E.Lunge = FMath::Max(0.f, E.Lunge - Dt * 4.f);

		Acting = E.Type;
		if (E.Bite == EScrapBite::None && CanBite(E)) StartBite(E);
		if (E.Bite != EScrapBite::None)
			TickBite(E, Dt);
		else
			Think(E, D, Dt);
		Acting = INDEX_NONE;
		if (E.SlowTime > 0.f)
		{
			E.SlowTime -= Dt;
			E.Vel *= D.Brain == EScrapBrain::Boss || IsBig(E) ? 0.8f : 0.5f;
		}
		if (Aura > 0.f && FVector::DistSquared2D(E.Pos, PlayerPos) < FMath::Square(AuraRadius + RadiusOf(E)))
			E.Vel *= 1.f - Aura * (D.Brain == EScrapBrain::Boss || IsBig(E) ? 0.4f : 1.f);
		if (E.HasteTime > 0.f)
		{
			E.HasteTime -= Dt;
			E.Vel *= 1.4f;
		}
		E.Knock *= FMath::Exp(-7.f * Dt);
		E.Pos += (E.Vel + E.Knock) * FVector(1, 1, 0) * Dt;
		if (D.Hover > 0.f) E.Pos.Z = D.Hover * FMath::Min(1.f, E.Age * 2.f) + FMath::Sin(E.Age * 3.f + E.Uid) * 14.f;

		const float Dist = FVector::Dist2D(E.Pos, PlayerPos);
		const bool bStrike = E.Bite == EScrapBite::Strike && !E.bBit;
		const bool bTouch = !E.bSpent && E.AttackCooldown <= 0.f && HurtsOnTouch(E);
		if ((bStrike || bTouch) && Dist < RadiusOf(E) + Player->GetRadius() + 12.f && IsLevelWithPlayer(E) &&
			(!bStrike || Dist < RadiusOf(E) * 0.6f || (E.Aim | (PlayerPos - E.Pos).GetSafeNormal2D()) > 0.4f))
		{
			if (bStrike)
			{
				E.bBit = true;
				++BitesLanded;
				E.Knock -= E.Aim * 240.f * FMath::Min(1.f, D.KnockbackTaken); // bounces off you
			}
			else
			{
				E.AttackCooldown = B.EnemyAttackCooldown;
				E.Lunge = 1.f;
			}
			Game->HitPlayer(E.Damage, E.Pos, E.Type);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}

	// Nobody stands inside you. The big ones do not budge.
	for (FScrapEnemy& E : Enemies)
	{
		if (HurtsOnTouch(E) || IsProp(E) || !IsLevelWithPlayer(E)) continue;
		const FVector Out = (E.Pos - PlayerPos) * FVector(1, 1, 0);
		const float Dist = Out.Size(), Min = (RadiusOf(E) + Player->GetRadius()) * 0.9f;
		if (Dist < Min && Dist > 0.1f) E.Pos += Out / Dist * (Min - Dist) * FMath::Min(1.f, 12.f * Dt);
	}

	// Keep the crowd from merging into one blob.
	for (int32 i = 0; i < Enemies.Num(); ++i)
	{
		for (int32 j = i + 1; j < Enemies.Num(); ++j)
		{
			FScrapEnemy& A = Enemies[i];
			FScrapEnemy& C = Enemies[j];
			const float Min = RadiusOf(A) + RadiusOf(C);
			FVector Gap = A.Pos - C.Pos;
			if (FMath::Abs(Gap.Z) > 90.f) continue; // flyers pass overhead
			Gap.Z = 0.f;
			const float Sq = Gap.SizeSquared();
			if (Sq >= Min * Min) continue;
			const float Len = FMath::Sqrt(Sq);
			const FVector Dir = Len > 0.1f ? Gap / Len : FVector(FMath::Cos(float(i)), FMath::Sin(float(i)), 0);
			const FVector Push = Dir * (Min - Len) * FMath::Min(0.5f, 8.f * Dt);
			// Bosses and data centers do not budge.
			if (DefOf(A).Brain != EScrapBrain::Boss && !IsProp(A)) A.Pos += Push;
			if (DefOf(C).Brain != EScrapBrain::Boss && !IsProp(C)) C.Pos -= Push;
		}
	}
	for (FScrapEnemy& E : Enemies)
	{
		const float Limit = Game->GetArenaHalf() - RadiusOf(E) * 0.8f;
		E.Pos.X = FMath::Clamp(E.Pos.X, -Limit, Limit);
		E.Pos.Y = FMath::Clamp(E.Pos.Y, -Limit, Limit);
	}

	// Things that can remove enemies happen last.
	for (int32 i = Enemies.Num() - 1; i >= 0; --i)
		if (Enemies[i].bSpent) KillEnemy(i, false);
	for (int32 i = Enemies.Num() - 1; i >= 0 && Enemies.IsValidIndex(i); --i)
	{
		FScrapEnemy& E = Enemies[i];
		if (E.BurnTime <= 0.f) continue;
		E.BurnTime -= Dt;
		E.BurnTick += Dt;
		if (E.BurnTick < 0.3f) continue;
		const float Damage = E.BurnPerSecond * E.BurnTick;
		E.BurnTick = 0.f;
		if (E.BurnTime <= 0.f) E.BurnPerSecond = 0.f;
		TGuardValue<int32> Credit(Shooter, E.BurnWeapon);
		Burst(EnemyCenter(E), FLinearColor(1.f, 0.35f, 0.04f), 1, 160.f, 3.f);
		HurtEnemy(i, Damage, false, FVector::ZeroVector, FLinearColor(1.f, 0.35f, 0.04f), true);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

/** One step of one enemy: looks at the player, then does what its kind does. */
void AScrapSwarm::Think(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt)
{
	const FVector To = (Player->GetActorLocation() - E.Pos) * FVector(1, 1, 0);
	const float Dist = To.Size();
	const FVector Dir = Dist > 1.f ? To / Dist : FVector::ForwardVector;
	if (D.Brain == EScrapBrain::DataCenter)
	{
		// Stands still, and is solid: walk round it or jump over it.
		E.Vel = E.Knock = FVector::ZeroVector;
		const float Reach = RadiusOf(E) + Player->GetRadius();
		const float Body = Player->GetActorLocation().Z - Player->GetHalfHeight();
		if (Dist < Reach && Body < HeightOf(E) * 0.8f) Player->AddActorWorldOffset(Dir * (Reach - Dist), true);
		return;
	}
	E.Yaw = FMath::FixedTurn(E.Yaw, Dir.Rotation().Yaw,
		(D.Brain == EScrapBrain::Guard											   ? 75.f
				: D.Brain == EScrapBrain::Runner || D.Brain == EScrapBrain::Roller ? 0.f
																				   : 540.f) *
			Dt);

	if ((D.Trick == EScrapTrick::Pounce || D.Trick == EScrapTrick::Breath || D.Trick == EScrapTrick::Blink) && DoTrick(E, D, Dt, Dir, Dist)) return;

	switch (D.Brain)
	{
	case EScrapBrain::Chase: E.Vel = ChaseSpeed(E, Dir, Dist); break;
	case EScrapBrain::Shooter: ThinkShooter(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Flyer: ThinkFlyer(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Charger: ThinkCharger(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Bomber: ThinkBomber(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Healer: ThinkHealer(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Lobber: ThinkLobber(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Guard: // slow to turn, so run round it
		E.Vel = ChaseSpeed(E, Dir, Dist);
		E.Charge = FMath::Max(0.f, E.Charge - Dt * 5.f);
		break;
	case EScrapBrain::Runner: ThinkRunner(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Cloaker: ThinkCloaker(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Oiler: ThinkOiler(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Sniper: ThinkSniper(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Spawner: ThinkSpawner(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Roller: ThinkRoller(E, D, Dt, Dir, Dist); break;
	case EScrapBrain::Boss: ThinkBoss(E, D, Dt, Dir, Dist); break;
	default: ThinkMiniBoss(E, D, Dt, Dir, Dist); break;
	}
	if (D.Trick == EScrapTrick::Zigzag || D.Trick == EScrapTrick::Trail) DoTrick(E, D, Dt, Dir, Dist);
}

FVector AScrapSwarm::ChaseSpeed(const FScrapEnemy& E, const FVector& Dir, float Dist) const
{
	return Dist > RadiusOf(E) + Player->GetRadius() + 4.f ? Dir * E.Speed : FVector::ZeroVector;
}

FVector AScrapSwarm::KeepAway(const FScrapEnemy& E, float Range, const FVector& Dir, float Dist) const
{
	if (Dist > Range) return Dir * E.Speed;
	if (Dist < Range * 0.6f) return Dir * -E.Speed * 0.8f;
	return SideOf(Dir) * HandOf(E) * E.Speed * 0.5f;
}

bool AScrapSwarm::Windup(FScrapEnemy& E, const FScrapEnemyDef& D, float Seconds)
{
	E.Charge = FMath::Clamp(1.f - E.Timer / Seconds, 0.f, 1.f);
	if (E.Timer > 0.f) return false;
	E.Timer = D.AttackInterval * FMath::FRandRange(0.9f, 1.15f);
	E.Charge = 0.f;
	return true;
}

bool AScrapSwarm::BounceOffWalls(FScrapEnemy& E, const FVector& Dir, double Lean, double Least) const
{
	const float Wall = Game->GetArenaHalf() - RadiusOf(E) * 0.8f - 2.f;
	const bool bX = FMath::Abs(E.Pos.X) >= Wall && E.Pos.X * E.Aim.X > 0.f, bY = FMath::Abs(E.Pos.Y) >= Wall && E.Pos.Y * E.Aim.Y > 0.f;
	if (!bX && !bY) return false;
	FVector Out(bX ? -E.Aim.X : E.Aim.X, bY ? -E.Aim.Y : E.Aim.Y, 0);
	Out = (Out + Dir * Lean).GetSafeNormal2D();
	if (bX) Out.X = -FMath::Sign(E.Pos.X) * FMath::Max(Least, FMath::Abs(Out.X));
	if (bY) Out.Y = -FMath::Sign(E.Pos.Y) * FMath::Max(Least, FMath::Abs(Out.Y));
	E.Aim = Out.GetSafeNormal2D();
	return true;
}

/** Keeps its distance and shoots. */
void AScrapSwarm::ThinkShooter(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist) * (E.Charge > 0.f ? 0.25f : 1.f);
	if (Dist > D.PreferredRange * 1.5f) E.Timer = FMath::Max(E.Timer, 0.6f);
	if (Windup(E, D, 0.55f))
	{
		E.Lunge = 1.f;
		if (D.Trick == EScrapTrick::Fan)
		{
			++TricksDone;
			for (int32 i = -1; i <= 1; ++i)
				for (int32 k = 0; k < (E.bElite ? 2 : 1); ++k) ShootAtPlayer(E, D.ShotSpeed * (1.f - 0.2f * k), 1.f, 15.f * i, 0.8f);
		}
		else
			for (int32 i = 0; i < (E.bElite ? 5 : 1); ++i) ShootAtPlayer(E, D.ShotSpeed, E.bElite ? 14.f : 2.f);
	}
}

/** Circles in the air, and shoots or drops bombs. */
void AScrapSwarm::ThinkFlyer(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist) + SideOf(Dir) * FMath::Sin(E.Age * 2.2f + E.Uid) * E.Speed * 0.7f;
	if (Dist > D.PreferredRange * 2.f) E.Timer = FMath::Max(E.Timer, 0.6f);
	if (Windup(E, D, 0.45f))
	{
		const FVector From = EnemyCenter(E), Lead = Player->GetVelocity() * FVector(1, 1, 0) * FMath::FRandRange(0.f, 0.8f);
		for (int32 i = 0; i < (E.bElite ? 4 : 1); ++i)
		{
			if (D.Trick != EScrapTrick::Bombs)
			{
				ShootAtPlayer(E, D.ShotSpeed, E.bElite ? 12.f : 3.f);
				continue;
			}
			++TricksDone;
			AddBlast(Player->GetActorLocation() + Lead +
					FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(0.f, i == 0 ? 90.f : 330.f),
				125.f, E.Damage * 1.15f, 1.05f, true, &From);
		}
	}
}

/** Revs up, dashes in a straight line and then catches its breath. */
void AScrapSwarm::ThinkCharger(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	if (E.State == 0) // hunt
	{
		E.Vel = ChaseSpeed(E, Dir, Dist);
		E.Charge = 0.f;
		if (Dist < D.PreferredRange && E.Timer <= 0.f)
		{
			E.State = 1;
			E.StateTime = 0.f;
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos);
		}
	}
	else if (E.State == 1) // rev up, pointing where it will go
	{
		E.Vel = FVector::ZeroVector;
		E.Charge = FMath::Min(1.f, E.StateTime / 0.6f);
		E.Aim = Dir;
		if (E.StateTime > 0.6f)
		{
			E.State = 2;
			E.StateTime = 0.f;
		}
	}
	else if (E.State == 2) // go
	{
		E.Yaw = E.Aim.Rotation().Yaw;
		E.Vel = E.Aim * E.Speed * 4.2f;
		E.Lunge = 0.6f;
		if (FMath::FRand() < Dt * 14.f) Puff(E.Pos - E.Aim * RadiusOf(E) + FVector(0, 0, 20), 1, 60.f, 40.f, FLinearColor(0.17f, 0.13f, 0.10f));
		if (E.StateTime > 0.75f)
		{
			E.State = 3;
			E.StateTime = 0.f;
		}
	}
	else // catch its breath
	{
		E.Vel = FVector::ZeroVector;
		E.Charge = 0.f;
		if (E.StateTime > 0.7f)
		{
			E.State = 0;
			E.Timer = D.AttackInterval;
		}
	}
}

/** Runs up, beeps faster and faster and blows up. */
void AScrapSwarm::ThinkBomber(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	if (E.State == 0)
	{
		E.Vel = ChaseSpeed(E, Dir, Dist);
		if (Dist < D.PreferredRange * E.Scale)
		{
			E.State = 1;
			E.StateTime = 0.f;
		}
	}
	else
	{
		E.Vel = FVector::ZeroVector;
		E.Charge = FMath::Min(1.f, E.StateTime / D.AttackInterval);
		if ((E.BeepIn -= Dt) <= 0.f)
		{
			E.BeepIn = FMath::Lerp(0.22f, 0.07f, E.Charge);
			AScrapAudio::PlayAt(this, "Beep", E.Pos, 1.f, 1.f + 0.35f * E.Charge);
		}
		if (E.StateTime >= D.AttackInterval)
		{
			AddBlast(E.Pos, D.BlastRadius * E.Scale, E.Damage, 0.f, true);
			E.bSpent = true;
		}
	}
}

/** Mends its friends. Some also speed them up or make them grow. */
void AScrapSwarm::ThinkHealer(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist);
	if (Windup(E, D, 0.6f))
	{
		bool bMutated = false;
		for (FScrapEnemy& Friend : Enemies)
		{
			if (Friend.Uid == E.Uid || IsProp(Friend) || DefOf(Friend).Brain == EScrapBrain::Boss ||
				FVector::Dist2D(Friend.Pos, E.Pos) > D.HealRadius * E.Scale)
				continue;
			Friend.HP = FMath::Min(Friend.MaxHP, Friend.HP + Friend.MaxHP * D.HealFraction * (IsBig(Friend) ? 0.2f : 1.f));
			Friend.HealFlash = 1.f;
			if (D.Trick == EScrapTrick::Haste && !IsBig(Friend))
			{
				Friend.HasteTime = 2.2f;
				++TricksDone;
			}
			if (D.Trick == EScrapTrick::Mutate && !bMutated && !IsBig(Friend) && !Friend.bHalf && Friend.Scale < 1.1f &&
				DefOf(Friend).Brain != EScrapBrain::Healer)
			{
				// One friend a time grows a size.
				bMutated = true;
				++TricksDone;
				Friend.Scale *= 1.35f;
				Friend.MaxHP *= 1.7f;
				Friend.HP = Friend.MaxHP;
				Friend.Damage *= 1.2f;
				Pop(EnemyCenter(Friend) + FVector(0, 0, 70), TEXT("MUTATED!"), FLinearColor(0.5f, 1.f, 0.15f), 1.2f);
			}
		}
		E.HealFlash = 1.f;
		Shockwave(E.Pos, D.HealRadius * E.Scale, FLinearColor(0.1f, 0.8f, 0.25f));
		AScrapAudio::PlayAt(this, "Heal", E.Pos, 0.6f, 0.7f);
	}
}

/** Throws shells to where the player is going. */
void AScrapSwarm::ThinkLobber(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist) * (E.Charge > 0.f ? 0.f : 1.f);
	if (Dist > D.PreferredRange * 1.4f) E.Timer = FMath::Max(E.Timer, 0.8f);
	if (Windup(E, D, 0.7f))
	{
		E.Lunge = 1.f;
		const FVector From = E.Pos + FVector(0, 0, HeightOf(E));
		const FVector Lead = Player->GetVelocity() * FVector(1, 1, 0) * 0.6f;
		for (int32 i = 0; i < (E.bElite ? 4 : 1); ++i)
		{
			const FVector Off = i == 0 ? FVector::ZeroVector : FRotator(0, 120.f * i, 0).Vector() * 330.f;
			AddBlast(Player->GetActorLocation() + Lead + Off, D.BlastRadius, E.Damage, 1.25f, true, &From);
		}
	}
}

/** The Bolt Bandit: runs away along the walls until it is scrapped or the round ends. */
void AScrapSwarm::ThinkRunner(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	const float Edge = Game->GetArenaHalf() - 380.f;
	// Away from the player, along the walls instead of into them.
	FVector Way = Dist < D.PreferredRange ? -Dir * 1.2f : -Dir * 0.3f;
	Way += SideOf(Dir) * HandOf(E) * (0.7f + 0.5f * FMath::Sin(E.Age * 1.7f + E.Uid));
	if (FMath::Abs(E.Pos.X) > Edge) Way.X -= FMath::Sign(E.Pos.X) * 2.4f * (FMath::Abs(E.Pos.X) - Edge) / 300.f;
	if (FMath::Abs(E.Pos.Y) > Edge) Way.Y -= FMath::Sign(E.Pos.Y) * 2.4f * (FMath::Abs(E.Pos.Y) - Edge) / 300.f;
	E.Aim = FMath::VInterpNormalRotationTo(E.Aim, Way.GetSafeNormal2D(), Dt, 260.f);
	E.Vel = E.Aim * E.Speed * (Dist < D.PreferredRange ? 1.f : 0.55f);
	E.Yaw = E.Aim.Rotation().Yaw;
}

/** Unseen until it is close, then darts in. */
void AScrapSwarm::ThinkCloaker(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = ChaseSpeed(E, Dir, Dist) * (E.bHidden ? 0.9f : 1.35f);
	if (Dist < D.PreferredRange || E.Flash > 0.f)
	{
		if (E.bHidden)
		{
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 0.8f, 1.6f);
			Puff(EnemyCenter(E), 3, 120.f, 40.f);
		}
		E.bHidden = false;
		E.Timer = 2.5f;
	}
	else if (E.Timer <= 0.f)
		E.bHidden = true;
}

/** Circles, and leaves slippery floor behind it. */
void AScrapSwarm::ThinkOiler(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist) * 1.1f;
	if (Windup(E, D, 0.5f))
	{
		E.Lunge = 1.f;
		const FVector At = E.Pos + Dir * FMath::Min(Dist * 0.6f, 420.f);
		const EScrapPool Pool = MapPool();
		AddPool(At, D.BlastRadius * E.Scale, Pool == EScrapPool::None ? EScrapPool::Oil : Pool, E.Damage * Game->GetMap().PoolDamage, E.Type,
			Pool == EScrapPool::None ? 7.f : 5.f);
		Puff(At + FVector(0, 0, 25), 3, 150.f, 45.f, FLinearColor(0.02f, 0.015f, 0.02f));
		ShootAtPlayer(E, D.ShotSpeed, 6.f);
	}
}

/** Takes aim with a red line that shows the shot before it comes. */
void AScrapSwarm::ThinkSniper(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	if (E.State == 0)
	{
		E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist);
		E.Charge = 0.f;
		if (E.Timer <= 0.f && Dist < D.PreferredRange * 1.35f)
		{
			E.State = 1;
			E.StateTime = 0.f;
			AScrapAudio::PlayAt(this, "Beep", E.Pos, 1.4f, 0.7f);
		}
	}
	else
	{
		E.Vel = FVector::ZeroVector;
		E.Charge = FMath::Min(1.f, E.StateTime / 1.2f);
		// It stops following just before the shot, which is the moment to step aside.
		if (E.StateTime < 0.85f) E.Aim = (Player->GetActorLocation() - MuzzleOf(E, Dir.Rotation().Yaw)).GetSafeNormal();
		E.Yaw = E.Aim.Rotation().Yaw;
		if (E.StateTime > 1.2f)
		{
			AddHostileShot(MuzzleOf(E, E.Yaw), E.Aim * D.ShotSpeed, E.Damage * (D.Trick == EScrapTrick::Triple ? 0.7f : 1.f), 20.f);
			if (D.Trick == EScrapTrick::Triple && ++E.Count < 3)
			{
				// Quick follow-ups, each corrected a little.
				++TricksDone;
				E.Aim = FMath::VInterpNormalRotationTo(E.Aim, (Player->GetActorLocation() - MuzzleOf(E, E.Yaw)).GetSafeNormal(), 1.f, 9.f);
				E.StateTime = 0.96f;
				E.Lunge = 1.f;
				return;
			}
			E.Count = 0;
			E.State = 0;
			E.Lunge = 1.f;
			E.Timer = D.AttackInterval * FMath::FRandRange(0.9f, 1.2f);
		}
	}
}

/** A walking garage that lets out small ones. */
void AScrapSwarm::ThinkSpawner(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	E.Vel = KeepAway(E, D.PreferredRange, Dir, Dist) * (E.Charge > 0.f ? 0.2f : 1.f);
	if (Windup(E, D, 0.9f))
	{
		E.Lunge = 1.f;
		AScrapAudio::PlayAt(this, "Spawn", E.Pos, 1.5f, 0.7f);
		const int32 Type = Game->Local("Skitter");
		for (int32 i = 0; i < 3 && Type != INDEX_NONE; ++i)
			SpawnQueue.Emplace(Type, E.Pos * FVector(1, 1, 0) + FRotator(0, Dir.Rotation().Yaw + 40.f * (i - 1), 0).Vector() * (RadiusOf(E) + 45.f));
	}
}

/** Never stops, and bounces off the walls. */
void AScrapSwarm::ThinkRoller(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	if (E.State == 0)
	{
		E.State = 1;
		E.Aim = Dir;
	}
	if (BounceOffWalls(E, Dir, 0.55f, 0.2f))
	{
		E.Lunge = 0.5f;
		if (D.Trick == EScrapTrick::Accelerate)
		{
			E.Speed = FMath::Min(E.Speed * 1.1f, D.Speed * 1.8f);
			++TricksDone;
		}
		Burst(EnemyCenter(E), FLinearColor(1.f, 0.6f, 0.15f), 3, 300.f, 3.f);
	}
	E.Yaw = E.Aim.Rotation().Yaw;
	E.Vel = E.Aim * E.Speed;
}

/** The named mini bosses of the harder difficulties. Each repeats one clear trick with a wind-up and a pause to hit back in. */
void AScrapSwarm::ThinkMiniBoss(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	enum
	{
		Hunt,
		Ready,
		Act,
		Rest
	};
	auto Go = [&E](int32 State)
	{
		E.State = State;
		E.StateTime = 0.f;
		E.Count = 0;
		E.Charge = 0.f;
		E.BeepIn = 0.f;
	};
	const FVector Walk = Dist > RadiusOf(E) * 0.9f ? Dir * E.Speed : FVector::ZeroVector;
	const bool bHurt = E.HP < E.MaxHP * 0.5f;
	E.Vel = FVector::ZeroVector;

	switch (D.Brain)
	{
	case EScrapBrain::Magnet: // drags you in, then slams. Run outwards.
		if (E.State == Hunt)
		{
			E.Vel = Walk;
			if (E.Timer <= 0.f && Dist < 1300.f)
			{
				Go(Ready);
				AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 1.4f, 0.7f);
			}
		}
		else if (E.State == Ready)
		{
			E.Charge = FMath::Min(1.f, E.StateTime / 0.8f);
			if (E.StateTime > 0.8f) Go(Act);
		}
		else if (E.State == Act)
		{
			E.Charge = 1.f;
			E.Vel = Walk * 0.3f;
			if (Dist > RadiusOf(E) + 60.f && Dist < 1600.f) Player->Drag(-Dir * D.ShotSpeed * Dt);
			if (E.StateTime > 2.2f)
			{
				Go(Rest);
				AddBlast(E.Pos, D.BlastRadius, E.Damage * 1.3f, 0.75f, true);
			}
		}
		else
		{
			E.Charge = FMath::Max(0.f, 1.f - E.StateTime);
			if (E.StateTime > 0.75f && E.Count++ == 0) E.Lunge = 1.f;
			if (E.StateTime > 1.7f)
			{
				Go(Hunt);
				E.Timer = D.AttackInterval * (bHurt ? 0.6f : 1.f);
			}
		}
		break;

	case EScrapBrain::Saw: // rolls from wall to wall, then gets stuck
		if (E.State == Hunt)
		{
			E.Vel = Walk;
			if (E.Timer <= 0.f)
			{
				Go(Ready);
				AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 1.6f, 0.8f);
			}
		}
		else if (E.State == Ready)
		{
			E.Charge = FMath::Min(1.f, E.StateTime / 0.9f);
			E.Aim = Dir;
			if (E.StateTime > 0.9f)
			{
				Go(Act);
				E.Aim = Dir;
			}
		}
		else if (E.State == Act)
		{
			if (BounceOffWalls(E, Dir, 0.9f, 0.15f))
			{
				if (++E.Count > (bHurt ? 5 : 3))
				{
					Go(Rest);
					E.Lunge = 1.f;
					Player->AddShake(0.4f);
					break;
				}
				Burst(E.Pos + FVector(0, 0, 60), FLinearColor(1.f, 0.6f, 0.15f), 14, 600.f, 3.f);
				AScrapAudio::PlayAt(this, "Slam", E.Pos, 0.8f, 1.4f);
			}
			E.Yaw = E.Aim.Rotation().Yaw;
			E.Vel = E.Aim * D.ShotSpeed;
			if (FMath::FRand() < Dt * 20.f) Burst(E.Pos + FVector(0, 0, 10), FLinearColor(1.f, 0.6f, 0.15f), 1, 260.f, 3.f);
			if (E.StateTime > 9.f) Go(Rest);
		}
		else if (E.StateTime > 2.f)
		{
			Go(Hunt);
			E.Timer = D.AttackInterval;
		}
		break;

	case EScrapBrain::Siren: // hurries everyone up and calls for help
		E.Vel = (Dist > D.PreferredRange				 ? Dir
						: Dist < D.PreferredRange * 0.6f ? -Dir * 0.8f
														 : FVector(-Dir.Y, Dir.X, 0) * 0.5f) *
			E.Speed * (E.Charge > 0.f ? 0.2f : 1.f);
		E.Charge = FMath::Clamp(1.f - E.Timer, 0.f, 1.f);
		if (E.Timer > 0.f) break;
		E.Timer = D.AttackInterval * (bHurt ? 0.7f : 1.f);
		E.Charge = 0.f;
		E.Lunge = 1.f;
		if (E.Pattern++ % 2 == 0)
		{
			for (FScrapEnemy& Friend : Enemies)
				if (Friend.Uid != E.Uid && !IsBig(Friend) && DefOf(Friend).Brain != EScrapBrain::Boss &&
					FVector::Dist2D(Friend.Pos, E.Pos) < D.HealRadius)
					Friend.HasteTime = 4.f;
			Shockwave(E.Pos, D.HealRadius, FLinearColor(1.f, 0.05f, 0.03f));
			AScrapAudio::PlayAt(this, "BossRoar", E.Pos, 0.8f, 1.7f);
			const int32 Type = Game->Local("Scuttler");
			for (int32 i = 0; i < 4 && Type != INDEX_NONE; ++i)
				SpawnQueue.Emplace(Type, E.Pos * FVector(1, 1, 0) + FRotator(0, 90.f * i, 0).Vector() * (RadiusOf(E) + 80.f));
		}
		else
		{
			for (int32 i = -4; i <= 4; ++i)
			{
				const FVector Out = FRotator(0, Dir.Rotation().Yaw + 11.f * i, 0).Vector();
				AddHostileShot(E.Pos + Out * RadiusOf(E) + FVector(0, 0, 85), Out * D.ShotSpeed, E.Damage * 0.7f, 22.f);
			}
		}
		break;

	case EScrapBrain::Boiler: // a turning spray with four gaps, then a shower of coals
		if (bHurt && !E.bAngered)
		{
			E.bAngered = true;
			AddRing(E.Pos, E.Damage * 0.8f, 720.f);
			AScrapAudio::PlayAt(this, "BossRoar", E.Pos, 0.8f, 1.2f);
		}
		if (E.State == Hunt)
		{
			E.Vel = Walk;
			if (E.Timer <= 0.f && Dist < 1500.f) Go(Ready);
		}
		else if (E.State == Ready)
		{
			E.Charge = FMath::Min(1.f, E.StateTime / 0.8f);
			if (E.StateTime > 0.8f) Go(Act);
		}
		else if (E.State == Act)
		{
			E.Charge = 1.f;
			if ((E.BeepIn -= Dt) <= 0.f)
			{
				E.BeepIn = bHurt ? 0.13f : 0.17f;
				for (int32 i = 0; i < 4; ++i)
				{
					const FVector Out = FRotator(0, E.Pattern * 11.f + 90.f * i, 0).Vector();
					AddHostileShot(E.Pos + Out * RadiusOf(E) + FVector(0, 0, 85), Out * D.ShotSpeed, E.Damage * 0.6f, 22.f);
				}
				++E.Pattern;
			}
			if (E.StateTime > 3.2f) Go(Rest);
		}
		else
		{
			if (E.StateTime > 0.18f * (E.Count + 1) && E.Count < (bHurt ? 7 : 5))
			{
				const FVector From = E.Pos + FVector(0, 0, HeightOf(E));
				const FVector Off =
					E.Count == 0 ? FVector::ZeroVector : FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(200.f, 520.f);
				AddBlast(Player->GetActorLocation() + Off, D.BlastRadius, E.Damage * 0.9f, 1.25f, true, &From);
				++E.Count;
				E.Lunge = 0.6f;
			}
			if (E.StateTime > 2.2f)
			{
				Go(Hunt);
				E.Timer = D.AttackInterval;
			}
		}
		break;

	default: E.Vel = Walk; break;
	}
}
