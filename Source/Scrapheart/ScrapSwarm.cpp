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
	SpawnQueue.Reset();
	Thorns.Reset();
	BombFall = 0.f;
	bVacuum = false;
}

void AScrapSwarm::WarnThenSpawn(int32 Type, const FVector& Pos, bool bElite)
{
	FScrapMarker M;
	M.Pos = Pos;
	M.Type = Type;
	M.bElite = bElite;
	Markers.Add(M);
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
	E.MaxHP = E.HP = (D.HP + D.HPPerRound * (Round - 1)) * (bBoss ? 1.f : FMath::Pow(1.f + B.EnemyHPGrowth, Round - 1.f)) * (bElite ? B.EliteHPMultiplier : 1.f);
	E.Damage = (D.Damage + D.DamagePerRound * (Round - 1)) * (bBoss ? 1.f : FMath::Pow(1.f + B.EnemyDamageGrowth, Round - 1.f)) * (bElite ? B.EliteDamageMultiplier : 1.f);
	E.Speed = D.Speed * FMath::FRandRange(0.9f, 1.1f);
	const FScrapDifficulty& Hard = Game->GetDifficulty();
	E.MaxHP = E.HP = E.MaxHP * Hard.EnemyHP;
	E.Damage *= Hard.EnemyDamage;
	E.Speed *= Hard.EnemySpeed;
	if (const float Over = Round - B.Rounds.Num(); Over > 0.f && !bBoss)
	{
		E.MaxHP = E.HP = E.MaxHP * FMath::Pow(1.f + B.EndlessHPGrowth, Over);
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
	else AScrapAudio::PlayAt(this, "Spawn", Pos, bElite ? 2.2f : 1.f, bElite ? 0.6f : 1.f);
}

void AScrapSwarm::DestroyAllEnemies()
{
	Markers.Reset();
	Shots.Reset();
	HostileShots.Reset();
	Blasts.Reset();
	Rings.Reset();
	SpawnQueue.Reset();
	BombFall = 0.f;
	for (int32 i = Enemies.Num() - 1; i >= 0; --i) KillEnemy(i, false);
}

void AScrapSwarm::Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& W, int32 Tier, float RangeScale)
{
	if (!Game.IsValid()) return;
	++TimesFired;
	UScrapRun* Run = Game->GetRun();
	static const FName FireSounds[] = { "Fire_Rifle", "Fire_Smg", "Fire_Shotgun", "Fire_Sniper", "Fire_Launcher", "Fire_Welder", "Fire_Saw", "Fire_Flame", "Fire_Fist", "Fire_Needle" };
	AScrapAudio::PlayAt(this, FireSounds[static_cast<int32>(W.Shape)], Pos);
	if (W.Shape <= EScrapGunShape::Sniper && Debris.Num() < 260)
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
		S.Damage = UScrapRun::WeaponDamage(W, Tier) * Run->GetDamageMultiplier() * (S.bCrit ? W.CritMultiplier : 1.f);
		S.Knockback = W.Knockback;
		S.Radius = W.ShotRadius;
		S.Explosion = W.ExplosionRadius;
		S.Burn = W.BurnPerSecond * UScrapRun::WeaponDamage(W, Tier) / FMath::Max(0.1f, W.Damage) * Run->GetDamageMultiplier();
		S.Homing = Player && Player->IsFirstPerson() ? 0.f : W.Homing; // in first person you do the aiming
		S.Chains = W.Chains;
		S.PierceLeft = W.Pierce + FMath::Max(0, FMath::RoundToInt(Run->GetStat(EScrapStat::Pierce)));
		S.Shape = W.Shape;
		S.Color = W.Color;
		Shots.Add(S);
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

int32 AScrapSwarm::TakeLeftoverBolts()
{
	int32 Sum = 0;
	for (const FScrapDrop& D : Drops) Sum += D.bRepair ? 0 : D.Value;
	Drops.Reset();
	return Sum;
}

const FScrapEnemy* AScrapSwarm::FindNearest(const FVector& From, float Range) const
{
	const FScrapEnemy* Best = nullptr;
	float BestGap = Range;
	for (const FScrapEnemy& E : Enemies)
	{
		// Measured to the edge, so guns open fire on big machines as soon as they can reach them.
		const float Gap = FVector::Dist2D(From, E.Pos) - RadiusOf(E);
		if (Gap < BestGap) { BestGap = Gap; Best = &E; }
	}
	return Best;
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

	// Any of these can end the round, so the phase is checked before each.
	if (Game->GetPhase() == EScrapPhase::Combat) TickEnemies(Dt);
	if (Game->GetPhase() == EScrapPhase::Combat) TickShots(Dt);
	if (Game->GetPhase() == EScrapPhase::Combat) TickHazards(Dt);
	TickDrops(Dt);
	TickEffects(Dt);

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
	for (int32 i = Waves.Num() - 1; i >= 0; --i) if ((Waves[i].Age += Dt) > 0.35f) Waves.RemoveAtSwap(i);
	for (int32 i = Scorches.Num() - 1; i >= 0; --i) if ((Scorches[i].Age += Dt) > ScorchSeconds) Scorches.RemoveAt(i);
	for (int32 i = Flashes.Num() - 1; i >= 0; --i) if ((Flashes[i].Age += Dt) > 0.28f) Flashes.RemoveAtSwap(i);
	for (int32 i = Beams.Num() - 1; i >= 0; --i) if ((Beams[i].Age += Dt) > 0.12f) Beams.RemoveAtSwap(i);
}

void AScrapSwarm::TickShots(float Dt)
{
	const float Limit = UScrapBalance::Get().ArenaHalfSize;
	for (int32 i = Shots.Num() - 1; i >= 0 && Shots.IsValidIndex(i); --i)
	{
		FScrapShot& S = Shots[i];
		if (S.Homing > 0.f)
		{
			const FScrapEnemy* Target = nullptr;
			float Best = FMath::Square(750.f);
			for (const FScrapEnemy& E : Enemies)
			{
				const float Sq = FVector::DistSquared(S.Pos, EnemyCenter(E));
				if (Sq < Best && !S.AlreadyHit.Contains(E.Uid)) { Best = Sq; Target = &E; }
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

		bool bGone = false;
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
			if (S.Burn > 0.f)
			{
				Enemies[Index].BurnTime = 3.f;
				Enemies[Index].BurnPerSecond = FMath::Max(Enemies[Index].BurnPerSecond, S.Burn);
			}
			Burst(From + Dir * M.Key, S.Color, 2, 220.f, 2.f);
			if (S.Chains > 0) Chain(S, M.Value);
			const int32 Still = FindByUid(M.Value);
			if (Still != INDEX_NONE) HurtEnemy(Still, S.Damage, S.bCrit, Dir * FVector(1, 1, 0) * S.Knockback, S.Color, S.Shape == EScrapGunShape::Flame);
			if (Game->GetPhase() != EScrapPhase::Combat) return; // that was the boss
			if (S.PierceLeft-- <= 0) { bGone = true; break; }
		}

		if (!bGone)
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
		if (S.Explosion > 0.f) AddBlast(S.Pos, S.Explosion, S.Damage, 0.f, false);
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
			if (Sq < BestSq && !Done.Contains(Enemies[i].Uid)) { BestSq = Sq; Best = i; }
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
	if (Scorches.Num() >= 28) Scorches.RemoveAt(0);
	Scorches.Add({ FVector(Blast.Pos.X, Blast.Pos.Y, 1.6f + 0.03f * FMath::RandHelper(30)), Blast.Radius * 0.62f, 0.f, FMath::FRand() });
	Player->AddShake(0.5f * FMath::Clamp(1.f - (FVector::Dist2D(Blast.Pos, Player->GetActorLocation()) - Blast.Radius) / 900.f, 0.f, 1.f));
	if (Blast.bHostile)
	{
		const float Feet = Player->GetActorLocation().Z - Player->GetHalfHeight();
		if (FVector::Dist2D(Blast.Pos, Player->GetActorLocation()) < Blast.Radius + Player->GetRadius() * 0.5f && Feet < 150.f) Game->HitPlayer(Blast.Damage, Blast.Pos);
		return;
	}
	TArray<uint32> Caught;
	for (const FScrapEnemy& E : Enemies)
		if (FVector::Dist2D(E.Pos, Blast.Pos) < Blast.Radius + RadiusOf(E)) Caught.Add(E.Uid);
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		HurtEnemy(Index, Blast.Damage, false, (Enemies[Index].Pos - Blast.Pos).GetSafeNormal2D() * 420.f, FireColor);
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

void AScrapSwarm::DropScrap(float Damage)
{
	const float Limit = UScrapBalance::Get().ArenaHalfSize - 100.f;
	const FVector Lead = Player->GetActorLocation() + Player->GetVelocity() * 0.5f;
	const float Turn = FMath::FRandRange(0.f, 360.f);
	for (int32 i = 0; i < 4; ++i)
	{
		// One where you are heading, the rest around it with room to run between.
		FVector At = i == 0 ? Lead : Lead + FRotator(0, Turn + 120.f * i, 0).Vector() * FMath::FRandRange(420.f, 700.f);
		At = FVector(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), 0);
		const FVector Sky = At + FVector(250, 0, 2600);
		AddBlast(At, 180.f, Damage, 1.5f + 0.12f * i, true, &Sky);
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
	for (const FScrapEnemy& E : Enemies) if (!IsBig(E) && DefOf(E).Brain != EScrapBrain::Boss && IsOnScreen(E)) Caught.Add(E.Uid);
	UScrapRun* Run = Game->GetRun();
	const int32 Waiting = SpawnQueue.Num();
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		// Counts for the score, but does not charge the next bomb.
		Run->DamageDealt += Enemies[Index].HP;
		CountKill(Enemies[Index].bElite);
		KillEnemy(Index, true);
	}
	SpawnQueue.SetNum(Waiting); // nothing crawls out of a nest that took a direct hit
	UE_LOG(LogScrap, Display, TEXT("Bomb scrapped %d, left %d"), Caught.Num(), Enemies.Num());
}

void AScrapSwarm::TickHazards(float Dt)
{
	if (BombFall > 0.f && (BombFall -= Dt) <= 0.f) DetonateBomb();
	const FVector Body = Player->GetActorLocation();
	const float Feet = Body.Z - Player->GetHalfHeight();
	const float Limit = UScrapBalance::Get().ArenaHalfSize;

	for (int32 i = HostileShots.Num() - 1; i >= 0; --i)
	{
		FScrapHostileShot& S = HostileShots[i];
		const FVector To = S.Pos + S.Vel * Dt;
		FVector At;
		const bool bHit = SweepBody(S.Pos, To, Body, Player->GetRadius(), Player->GetHalfHeight() * 2.f, S.Radius, At);
		S.Pos = To;
		S.Life -= Dt;
		const bool bGone = bHit || S.Life <= 0.f || S.Pos.Z < 5.f || FMath::Max(FMath::Abs(S.Pos.X), FMath::Abs(S.Pos.Y)) > Limit;
		const FVector From = S.Pos - S.Vel;
		const float Damage = S.Damage;
		if (bGone) HostileShots.RemoveAtSwap(i);
		if (bHit) Game->HitPlayer(Damage, From);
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
			Game->HitPlayer(R.Damage, R.Pos);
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
	Damage = FMath::Max(1.f, Damage);
	Run->DamageDealt += FMath::Min(E.HP, Damage);
	if (Run->ChargeSpecial(FMath::Min(E.HP, Damage)))
	{
		AScrapAudio::Play(this, "Combine");
		Shockwave(Player->GetActorLocation(), 320.f, Run->GetSpecial()->Color);
	}
	Run->OnHitLanded(GetWorld()->GetTimeSeconds());
	E.HP -= Damage;
	E.Flash = bQuiet ? FMath::Max(E.Flash, 0.35f) : 1.f;
	E.Knock += Push * DefOf(E).KnockbackTaken * (E.bElite ? 0.3f : 1.f);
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
		CountKill(IsBig(E));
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

	UScrapRun* Run = Game->GetRun();
	const float PayChance = FMath::Max(B.BoltChanceMin, 1.f - B.BoltChanceLostPerRound * (Game->GetRound() - 1));
	int32 Left = Game->IsEndless() ? 0 : E.bElite ? B.EliteBolts : D.bMiniBoss || Run->Rng.FRand() < PayChance ? D.Bolts : 0;
	// Share big payouts between a few bolts, and fold into existing ones when the floor is full.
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
	if (bBig || FMath::FRand() < B.RepairKitChance)
	{
		FScrapDrop Kit;
		Kit.Pos = Center;
		Kit.Vel = FVector(0, 0, 420.f);
		Kit.bRepair = true;
		Drops.Add(Kit);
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
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FScrapDrop& D = Drops[i];
		D.Age += Dt;
		const float Dist = FVector::Dist(D.Pos, Target);
		if (bAlive && D.Age > 0.25f && (D.Pull > 0.f || bVacuum || Dist < Radius))
		{
			D.Pull = FMath::Min(D.Pull + 3900.f * Dt, bVacuum ? 5200.f : 2200.f);
			const float Step = FMath::Max(D.Pull, 200.f) * Dt;
			if (Dist <= Step + 45.f)
			{
				if (D.bRepair)
				{
					const float Amount = 2.f + Run->GetMaxHP() * 0.12f;
					Run->Heal(Amount);
					AScrapAudio::Play(this, "Heal");
					Shockwave(Player->GetActorLocation(), 190.f, FLinearColor(0.2f, 1.f, 0.35f));
					Pop(Player->GetActorLocation() + FVector(0, 0, 110), FString::Printf(TEXT("+%d"), FMath::RoundToInt(Amount)), FLinearColor(0.3f, 1.f, 0.3f), 1.3f);
				}
				else
				{
					Run->EarnBolts(D.Value);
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
		const float Wall = UScrapBalance::Get().ArenaHalfSize - 30.f;
		D.Pos.X = FMath::Clamp(D.Pos.X, -Wall, Wall);
		D.Pos.Y = FMath::Clamp(D.Pos.Y, -Wall, Wall);
		if (D.Pos.Z < 16.f) { D.Pos.Z = 16.f; D.Vel *= FVector(0.3f, 0.3f, -0.35f); }
	}
}
