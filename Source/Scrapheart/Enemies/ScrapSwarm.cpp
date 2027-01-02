// The heart of a fight: evil clankers arriving, being hurt and scrapped, and what they drop.
#include "ScrapSwarm.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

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

int32 AScrapSwarm::FindByUid(uint32 Uid) const
{
	return Enemies.IndexOfByPredicate([Uid](const FScrapEnemy& E) { return E.Uid == Uid; });
}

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
	E.Damage = (D.Damage + D.DamagePerRound * (Round - 1)) * (bBoss ? 1.f : FMath::Pow(1.f + B.EnemyDamageGrowth, Round - 1.f)) *
		(bElite ? B.EliteDamageMultiplier : 1.f);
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
		if (Player)
			Pop(Player->GetActorLocation() + FVector(0, 0, 150), D.DisplayName.ToUpper() + TEXT("! Catch it!"), FLinearColor(1.f, 0.8f, 0.1f), 1.6f);
	}
	else
		AScrapAudio::PlayAt(this, "Spawn", Pos, bElite ? 2.2f : 1.f, bElite ? 0.6f : 1.f);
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

float AScrapSwarm::GetPlayerSlow() const
{
	if (!Player || Player->GetActorLocation().Z - Player->GetHalfHeight() > 25.f) return 1.f;
	float Slow = 1.f;
	for (const FScrapPuddle& P : Puddles)
		if (!P.bMine && P.Kind != EScrapPool::Fire && P.Age > 0.2f && FVector::Dist2D(P.Pos, Player->GetActorLocation()) < P.Radius)
			Slow = FMath::Min(Slow, P.Kind == EScrapPool::Oil ? 0.6f : 0.78f);
	return Slow;
}

void AScrapSwarm::Harvest(float Part, int32& OutGot, int32& OutLeft)
{
	bVacuum = true;
	OutGot = OutLeft = 0;
	// Bolts already flying to you count as picked up.
	TArray<int32> Free;
	for (int32 i = 0; i < Drops.Num(); ++i)
		if (!Drops[i].bRepair && !Drops[i].bBox && Drops[i].Pull <= 0.f)
		{
			Free.Add(i);
			OutLeft += Drops[i].Value;
		}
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
		if (D.bBox)
		{
			++Game->GetRun()->PendingBoxes;
			Game->GetRun()->Count("Boxes");
		}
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
	static const TCHAR* const Lines[] = { TEXT("CONNECTION LOST"), TEXT("404"), TEXT("UNPLUGGED"), TEXT("SERVER DOWN"),
		TEXT("HAVE YOU TRIED TURNING IT OFF?") };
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
		for (int32 Left = DefOf(E).Bolts + FMath::RoundToInt(B.DataCenterBoltsPerRound * Game->GetRound()), Pieces = FMath::Min(6, Left); Pieces > 0;
			--Pieces)
		{
			const int32 Value = FMath::DivideAndRoundUp(Left, Pieces);
			Left -= Value;
			Drop(Value, false, false);
		}
	// Nobody opens boxes after the last round.
	const bool bBoxes = bEndless ? !Run->bNoPauses : Game->GetRound() < Game->GetRoundCount();
	const float Luck = 1.f + FMath::Clamp(Run->GetStat(EScrapStat::Luck), -50.f, 200.f) / 200.f;
	if (bBoxes && Run->Rng.FRand() < B.DataCenterBoxChance * Luck * (1.f + Run->GetPerk(EScrapPerk::Boxes) / 100.f))
		Drop(0, false, true);
	else if (Run->Rng.FRand() < B.DataCenterRepairChance * (bEndless ? 2.f : 1.f) * (1.f + Run->GetPerk(EScrapPerk::Kits) / 200.f))
		Drop(1, true, false);

	if (Run->GetPerk(EScrapPerk::ServerTurret) < 1.f) return;
	if (Sentries.FilterByPredicate([](const FScrapSentry& S) { return S.bServer; }).Num() >= B.ServerTurretsMax)
		Sentries.RemoveAt(Sentries.IndexOfByPredicate([](const FScrapSentry& S) { return S.bServer; }));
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
		if (IsProp(E))
		{
			if (Gap < PropGap)
			{
				PropGap = Gap;
				Prop = &E;
			}
		}
		else if (Gap < BestGap)
		{
			BestGap = Gap;
			Best = &E;
		}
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
		if (Dist < Best)
		{
			Best = Dist;
			bHit = true;
		}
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
	for (FScrapEnemy& H : Halves)
		if (Enemies.Num() < MaxEnemies)
		{
			H.Uid = NextUid++;
			Enemies.Add(H);
		}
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
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()); PC && PC->PlayerCameraManager)
		CameraPos = PC->PlayerCameraManager->GetCameraLocation();
	DrawEverything();
	Player->DrawSelf(*this);
	FlushBatches();
}

int32 AScrapSwarm::CountType(int32 Type) const
{
	int32 Count = 0;
	for (const FScrapEnemy& E : Enemies) Count += E.Type == Type;
	for (const FScrapMarker& M : Markers) Count += M.Type == Type;
	return Count;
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
			if (FMath::Abs(S.Pos.X) > Limit)
			{
				S.Vel.X *= -1.f;
				S.Pos.X = FMath::Sign(S.Pos.X) * (Limit - 2.f);
			}
			if (FMath::Abs(S.Pos.Y) > Limit)
			{
				S.Vel.Y *= -1.f;
				S.Pos.Y = FMath::Sign(S.Pos.Y) * (Limit - 2.f);
			}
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
		if (Blasts[i].Age >= Blasts[i].Delay)
		{
			Ready.Add(Blasts[i]);
			Blasts.RemoveAtSwap(i);
		}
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
	if (bNoLeech)
		Run->Count("HitsLanded");
	else
		Run->OnHitLanded(GetWorld()->GetTimeSeconds());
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
		Pop(E.Pos + FVector(0, 0, HeightOf(E) * 1.05f), FString::FromInt(FMath::RoundToInt(Damage)),
			bCrit ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor::White, bCrit ? 1.5f : 1.f);
	}
	Player->NotifyHitLanded(E.HP <= 0.f);
	if (!bQuiet)
	{
		static const FName Hits[] = { "Hit1", "Hit2", "Hit3" };
		AScrapAudio::PlayAt(this, bCrit ? FName("Crit") : Hits[FMath::RandHelper(3)], E.Pos, 1.f, FMath::Clamp(60.f / RadiusOf(E), 0.65f, 1.3f));
	}
	if (E.HP <= 0.f)
	{
		if (!Def.IsProp())
		{
			Run->NoteDamage(Shooter, 0.f, true);
			CountKill(IsBig(E));
		}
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
	ShowKill(E, D);
	if (!bReward) return;
	if (D.bMiniBoss || D.Brain == EScrapBrain::Boss)
		UE_LOG(LogScrap, Display, TEXT("BOT BOSS %s lasted=%.0f angry=%d big=%d"), *D.Id.ToString(), E.Age, E.bAngered ? 1 : 0,
			D.Brain == EScrapBrain::Boss ? 1 : 0);
	if (const EScrapPool Pool = MapPool(); Pool != EScrapPool::None &&
		(D.Trick == EScrapTrick::DeathPool || (D.Trick == EScrapTrick::Halve && E.bHalf)) && (D.Radius > 34.f || FMath::FRand() < 0.2f))
	{
		++TricksDone;
		AddPool(E.Pos, FMath::Clamp(RadiusOf(E) * 1.5f, 70.f, 175.f), Pool, E.Damage * Game->GetMap().PoolDamage, E.Type, Game->GetMap().PoolSeconds);
	}
	if (D.Trick == EScrapTrick::Halve && !E.bHalf) SplitInHalves(E);
	if (D.IsProp())
	{
		BreakDataCenter(E);
		return;
	}
	if (D.Brain == EScrapBrain::Runner)
	{
		++BanditsCaught;
		Pop(Center + FVector(0, 0, 110), TEXT("JACKPOT!"), FLinearColor(1.f, 0.8f, 0.1f), 2.f);
		Shockwave(E.Pos, 420.f, FLinearColor(1.f, 0.75f, 0.1f));
		AScrapAudio::Play(this, "Combine");
	}

	PayForKill(E, D);

	const int32 Child = D.SpawnOnDeath.IsNone() ? INDEX_NONE : B.FindEnemyIndex(D.SpawnOnDeath);
	for (int32 i = 0; i < D.SpawnOnDeathCount && Child != INDEX_NONE; ++i)
		SpawnQueue.Emplace(Child, FVector(E.Pos.X, E.Pos.Y, 0) + FRotator(0, 360.f * i / D.SpawnOnDeathCount, 0).Vector() * 60.f);

	const UScrapRun* Run = Game->GetRun();
	// Shooting a Ticker sets it off among its friends.
	if (D.Brain == EScrapBrain::Bomber) AddBlast(E.Pos, D.BlastRadius * E.Scale, E.Damage * 2.f, 0.08f, false);
	if (Game->GetRun()->Rng.FRand() * 100.f < Run->GetStat(EScrapStat::Volatile))
		AddBlast(E.Pos, 190.f, 6.f + E.MaxHP * 0.25f * Run->GetDamageMultiplier(), 0.08f, false);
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
		if (D.bLost)
		{
			D.Pull = 0.f;
			continue;
		}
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
					Pop(Player->GetActorLocation() + FVector(0, 0, 110), FString::Printf(TEXT("+%d"), FMath::RoundToInt(Amount)),
						FLinearColor(0.3f, 1.f, 0.3f), 1.3f);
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
		if (D.Pos.Z < 16.f)
		{
			D.Pos.Z = 16.f;
			D.Vel *= FVector(0.3f, 0.3f, -0.35f);
		}
	}
	// Zapping can drop more bolts, so it waits until the list has been walked.
	for (; Zaps > 0 && Game->GetPhase() == EScrapPhase::Combat; --Zaps)
		Zap(Player->GetActorLocation(), 1000.f, GadgetDamage(10.f, 2.f, EScrapStat::Engineering), FLinearColor(1.f, 0.8f, 0.2f));
}

void AScrapSwarm::SplitInHalves(const FScrapEnemy& E)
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

/** Scraps, smoke and the sound of an enemy that falls apart. */
void AScrapSwarm::ShowKill(const FScrapEnemy& E, const FScrapEnemyDef& D)
{
	const FVector Center = EnemyCenter(E);
	const bool bBig = E.bElite || D.bMiniBoss;
	Burst(Center, D.Color, bBig ? 22 : 6, 420.f * E.Scale);
	Burst(Center, FireColor, bBig ? 14 : 5, 460.f, 2.f);
	Puff(Center, bBig ? 7 : 2, 150.f, RadiusOf(E) * 0.95f);
	if (E.bElite)
	{
		Shockwave(E.Pos, RadiusOf(E) * 4.f, FLinearColor(1.f, 0.1f, 0.7f));
		Player->AddShake(0.4f);
	}
	if (D.bMiniBoss)
	{
		Shockwave(E.Pos, 900.f, FireColor);
		Player->AddShake(0.8f);
		AScrapAudio::Play(this, "BigExplode", nullptr, 0.7f, 1.15f);
		Pop(Center + FVector(0, 0, 120), D.DisplayName.ToUpper() + TEXT(" SCRAPPED!"), FLinearColor(1.f, 0.75f, 0.1f), 1.9f);
	}
	static const FName Kills[] = { "Kill1", "Kill2", "Kill3" };
	AScrapAudio::PlayAt(this, Kills[FMath::RandHelper(3)], Center, E.bElite ? 1.6f : 1.f, FMath::Clamp(60.f / RadiusOf(E), 0.6f, 1.35f));
}

/** Counts a kill and drops what it is worth: bolts, and sometimes a repair kit or a mystery box. */
void AScrapSwarm::PayForKill(const FScrapEnemy& E, const FScrapEnemyDef& D)
{
	const UScrapBalance& B = UScrapBalance::Get();
	UScrapRun* Run = Game->GetRun();
	const FVector Center = EnemyCenter(E);
	Run->Count(FName(TEXT("Kill:") + D.Id.ToString()));
	if (E.bElite) Run->Count("Elites");
	if (D.Brain == EScrapBrain::Runner)
		Run->Count("Bandits");
	else if (D.bMiniBoss)
		Run->Count("MiniBosses");
	if (D.Brain == EScrapBrain::Boss) Run->Count("Bosses");
	int32 HenBolts = 0;
	if (bByChicken)
	{
		Run->Count("ChickenKills");
		if (Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::ChickenHeal)) Run->Heal(1.f);
		if (!Game->IsEndless() && Run->Rng.FRand() * 100.f < Run->GetPerk(EScrapPerk::ChickenBolts)) HenBolts = 1;
	}
	const float PayChance =
		FMath::Max(B.BoltChanceMin, 1.f - B.BoltChanceLostPerRound * (Game->GetRound() - 1)) * (Game->IsBreakRound() ? B.BreakBoltChance : 1.f);
	int32 Left = Game->IsEndless()					  ? 0
		: E.bElite									  ? B.EliteBolts
		: D.Brain == EScrapBrain::Runner			  ? D.Bolts + FMath::RoundToInt(B.BanditBoltsPerRound * Game->GetRound())
		: D.bMiniBoss || Run->Rng.FRand() < PayChance ? D.Bolts
													  : 0;
	if (E.bHalf) Left = FMath::Min(Left, 1);
	// Share big payouts between a few bolts, and fold into existing ones when the floor is full.
	Left += HenBolts;
	const int32 Pieces = FMath::Clamp(Left, 0, 8);
	for (int32 i = 0; i < Pieces; ++i)
	{
		const int32 Value = FMath::DivideAndRoundUp(Left, Pieces - i);
		Left -= Value;
		if (Drops.Num() >= MaxDrops)
		{
			Drops[FMath::RandHelper(Drops.Num())].Value += Value;
			continue;
		}
		FScrapDrop Drop;
		Drop.Pos = Center;
		Drop.Vel = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), 380.f) * E.Scale;
		Drop.Value = Value;
		Drops.Add(Drop);
	}
	if (E.bElite || D.bMiniBoss || FMath::FRand() < B.RepairKitChance * (1.f + Run->GetPerk(EScrapPerk::Kits) / 100.f))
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
}
