// How evil clankers hurt the player: shots, blasts, shockwaves and bites.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

void AScrapSwarm::AddHostileShot(const FVector& Pos, const FVector& Vel, float Damage, float Radius)
{
	if (HostileShots.Num() >= 220) return;
	FScrapHostileShot S;
	S.Pos = Pos;
	S.Vel = Vel;
	S.Damage = Damage;
	S.Radius = Radius;
	S.Source = Acting;
	if (Acting != INDEX_NONE)
	{
		const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[Acting];
		const bool bBoss = D.Brain == EScrapBrain::Boss;
		if (D.Trick == EScrapTrick::Homing)
		{
			S.Homing = bBoss ? 22.f : 62.f;
			S.Vel *= bBoss ? 1.f : 0.85f;
			++TricksDone;
		}
		if (D.Trick == EScrapTrick::Ricochet)
		{
			S.Bounces = bBoss ? 1 : 2;
			++TricksDone;
		}
	}
	HostileShots.Add(S);
	if (Acting != INDEX_NONE && UScrapBalance::Get().Enemies[Acting].Brain != EScrapBrain::Boss)
		Burst(Pos, FLinearColor(1.f, 0.25f, 0.35f), 2, 170.f, 2.f);
	AScrapAudio::PlayAt(this, "EnemyShoot", Pos);
}

void AScrapSwarm::ShootAtPlayer(const FScrapEnemy& E, float Speed, float Spread, float Yaw, float DamageScale)
{
	const FVector From = MuzzleOf(E, E.Yaw);
	const FVector Dir = FMath::VRandCone((Player->GetActorLocation() + FVector(0, 0, 10) - From).GetSafeNormal(), FMath::DegreesToRadians(Spread));
	AddHostileShot(From, Dir.RotateAngleAxis(Yaw, FVector::UpVector) * Speed, E.Damage * DamageScale, 18.f * E.Scale);
}

FScrapBlast* AScrapSwarm::AddBlast(const FVector& Pos, float Radius, float Damage, float Delay, bool bHostile, const FVector* LobbedFrom)
{
	if (Blasts.Num() >= 90) return nullptr;
	FScrapBlast B;
	B.Pos = FVector(Pos.X, Pos.Y, bHostile ? 0.0 : Pos.Z);
	B.Radius = Radius;
	B.Damage = bHostile ? Damage : Damage * Game->GetRun()->GetExplosiveMultiplier();
	B.Delay = Delay;
	B.bHostile = bHostile;
	B.Source = Acting;
	B.Weapon = bHostile ? INDEX_NONE : Shooter;
	if (bHostile && Acting != INDEX_NONE && UScrapBalance::Get().Enemies[Acting].Trick == EScrapTrick::BlastPool)
	{
		// The big ones throw so many that only some may stay.
		const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[Acting];
		if ((D.Brain != EScrapBrain::Boss && !D.bMiniBoss) || FMath::FRand() < 0.35f)
		{
			B.Pool = MapPool();
			++TricksDone;
		}
	}
	if (LobbedFrom)
	{
		B.bLobbed = true;
		B.From = *LobbedFrom;
		AScrapAudio::PlayAt(this, "Mortar", *LobbedFrom);
		Puff(*LobbedFrom, 2, 160.f, 42.f);
	}
	return &Blasts.Add_GetRef(B);
}

void AScrapSwarm::AddRing(const FVector& Pos, float Damage, float Speed)
{
	FScrapRing R;
	R.Pos = FVector(Pos.X, Pos.Y, 0);
	R.Damage = Damage * UScrapBalance::Get().ShockwaveDamage;
	R.Speed = Speed;
	R.Source = Acting;
	Rings.Add(R);
	++RingsMade;
	AScrapAudio::PlayAt(this, "Slam", Pos);
	Puff(R.Pos + FVector(0, 0, 30), 9, 520.f, 90.f, FLinearColor(0.17f, 0.13f, 0.10f));
	Player->AddShake(0.65f);
}

FVector AScrapSwarm::MuzzleOf(const FScrapEnemy& E, float Yaw) const
{
	// Matches the barrels in Art/models.py.
	FVector At(RadiusOf(E), 0, HeightOf(E) * 0.5f);
	switch (DefOf(E).Look)
	{
	case EScrapLook::Turret: At = FVector(70, 0, 80) * E.Scale; break;
	case EScrapLook::Drone: At = FVector(46, 0, 26) * E.Scale; break;
	case EScrapLook::Oiler: At = FVector(66, 0, 66) * E.Scale; break;
	case EScrapLook::Longshot: At = FVector(100, 0, 98) * E.Scale; break;
	default: break;
	}
	// Never on the far side of somebody standing right in front of it.
	At.X = FMath::Min(At.X, FMath::Max(0.0, FVector::Dist2D(E.Pos, Player->GetActorLocation()) - Player->GetRadius() - 25.0));
	return E.Pos + FRotator(0, Yaw, 0).RotateVector(At);
}

float AScrapSwarm::BiteWindup(const FScrapEnemy& E) const
{
	return UScrapBalance::Get().EnemyBiteWindup * FMath::Clamp(DefOf(E).Radius / 48.f, 0.85f, 1.6f) * (E.bElite ? 1.2f : 1.f);
}

bool AScrapSwarm::HurtsOnTouch(const FScrapEnemy& E) const
{
	const FScrapEnemyDef& D = DefOf(E);
	return D.Brain == EScrapBrain::Boss || D.bMiniBoss || D.Brain == EScrapBrain::Roller || (D.Brain == EScrapBrain::Charger && E.State == 2) ||
		(D.Trick == EScrapTrick::Pounce && E.State == 2);
}

bool AScrapSwarm::CanBite(const FScrapEnemy& E) const
{
	const FScrapEnemyDef& D = DefOf(E);
	// Bombs explode instead, and bandits only want to get away.
	if (E.bSpent || E.bHidden || D.IsProp() || D.Brain == EScrapBrain::Runner || D.Brain == EScrapBrain::Bomber || HurtsOnTouch(E)) return false;
	return E.State == 0 && E.AttackCooldown <= 0.f && (E.Charge <= 0.f || D.Brain == EScrapBrain::Guard);
}

bool AScrapSwarm::IsLevelWithPlayer(const FScrapEnemy& E) const
{
	const float Z = Player->GetActorLocation().Z, Half = Player->GetHalfHeight();
	return Z - Half < E.Pos.Z + HeightOf(E) && Z + Half > E.Pos.Z;
}

void AScrapSwarm::StartBite(FScrapEnemy& E)
{
	// Starts early enough to meet somebody who is on the way. Whoever turns away in time is not there any more.
	const float Windup = BiteWindup(E), Then = Windup + LungeSeconds * 0.5f;
	const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0), At = E.Pos * FVector(1, 1, 0);
	const FVector Soon = Me + Player->GetVelocity() * FVector(1, 1, 0) * Then;
	const float Far = FVector::Dist(Soon, At) - E.Speed * 0.35f * Windup - RadiusOf(E) - Player->GetRadius();
	if (Far > LungeLength(E) * 0.8f || !IsLevelWithPlayer(E)) return;
	E.Bite = EScrapBite::Ready;
	E.BiteTime = E.Rear = 0.f;
	E.bBit = false;
	E.Aim = (Soon - At).GetSafeNormal2D();
	// Everything from here to the next bite. Bigger machines hit less often.
	E.AttackCooldown = UScrapBalance::Get().EnemyAttackCooldown * FMath::Lerp(1.f, FMath::Clamp(DefOf(E).Radius / 48.f, 0.7f, 1.6f), 0.5f);
}

void AScrapSwarm::TickBite(FScrapEnemy& E, float Dt)
{
	const FVector To = (Player->GetActorLocation() - E.Pos) * FVector(1, 1, 0);
	const float Dist = To.Size(), Reach = RadiusOf(E) + Player->GetRadius(), Windup = BiteWindup(E);
	const FVector Dir = Dist > 1.f ? To / Dist : E.Aim;
	E.BiteTime += Dt;
	E.StateTime -= Dt; // its brain waits
	E.Timer += Dt;
	if (E.Bite == EScrapBite::Ready)
	{
		E.Rear = FMath::Min(1.f, E.BiteTime / Windup);
		// Follows you at first, then commits.
		if (E.BiteTime < Windup * 0.65f)
			E.Aim = (To + Player->GetVelocity() * FVector(1, 1, 0) * (Windup - E.BiteTime + LungeSeconds * 0.5f)).GetSafeNormal2D();
		if (E.Aim.IsNearlyZero()) E.Aim = Dir;
		E.Yaw = FMath::FixedTurn(E.Yaw, E.Aim.Rotation().Yaw, 720.f * Dt);
		E.Vel = Dist > Reach + 4.f ? Dir * E.Speed * 0.35f : FVector::ZeroVector;
		if (E.BiteTime < Windup) return;
		E.Bite = EScrapBite::Strike;
		E.BiteTime = E.Rear = 0.f;
		E.Lunge = 1.f;
		E.Yaw = E.Aim.Rotation().Yaw;
		if (Slashes.Num() < 26)
		{
			// The swipe shows on a miss too.
			FScrapSlash S;
			S.Pos = E.Pos + FVector(0, 0, HeightOf(E) * 0.45f);
			S.Yaw = E.Yaw;
			// It jumps forward at the same moment, so the swipe goes where its front ends up, or its own body would hide it.
			S.Reach = RadiusOf(E) + FMath::Clamp(Dist - Reach, 0.f, LungeLength(E)) + 62.f;
			S.Arc = 76.f;
			S.Color = E.bElite ? FLinearColor(1.f, 0.1f, 0.6f) : FLinearColor(1.f, 0.1f, 0.05f);
			S.bLeft = E.Uid % 2 == 0;
			Slashes.Add(S);
		}
		if (RadiusOf(E) > 65.f) AScrapAudio::PlayAt(this, "Fire_Fist", E.Pos, 0.5f, 0.6f);
	}
	const bool bLunging = E.BiteTime < LungeSeconds;
	float Pace = bLunging ? LungeLength(E) / LungeSeconds : 0.f;
	// On a slow frame it would jump right through you.
	if ((E.Aim | Dir) > 0.4f) Pace = FMath::Min(Pace, FMath::Max(0.f, Dist - Reach * 0.95f) / FMath::Max(Dt, 0.001f));
	E.Vel = E.Aim * Pace;
	if (E.BiteTime < StrikeSeconds) return;
	E.Bite = EScrapBite::None;
	if (E.bBit) return;
	// A miss leaves it open for a moment.
	++BitesMissed;
	E.AttackCooldown = FMath::Max(E.AttackCooldown, 0.4f);
	if (RadiusOf(E) > 65.f) Puff(E.Pos + E.Aim * RadiusOf(E) + FVector(0, 0, 12), 2, 170.f, 36.f, FLinearColor(0.17f, 0.13f, 0.10f));
}
