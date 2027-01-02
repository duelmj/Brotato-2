// What fights by itself for the player: turrets, mines, airstrikes, footprints, glowing, blades and robot chickens.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

float AScrapSwarm::GadgetDamage(float Base, float PerRound, EScrapStat Points) const
{
	const float Own = Base + PerRound * (Game->GetThreat() - 1.f);
	return FMath::Max(Own * 0.3f, Own + Game->GetRun()->GetStat(Points) * Base * 0.1f * UScrapBalance::Get().GadgetShare / 100.f);
}

void AScrapSwarm::TickGadgets(float Dt)
{
	PlanTurrets();
	TickTurrets(Dt);
	TickMines(Dt);
	TickAirstrikes(Dt);
	TickFootprints();
	CountCrowd();
	TickGlow(Dt);
	if (Game->GetPhase() == EScrapPhase::Combat) TickBlades(Dt); // the glow may have won the round
}

/** Keeps as many turrets in the arena as items and weapons ask for. */
void AScrapSwarm::PlanTurrets()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();

	// Turrets from items come first, then one for each weapon that builds one.
	TArray<FScrapSentry> Plan;
	auto Add = [&Plan](EScrapSentry Kind, float Strength, int32 Weapon)
	{
		FScrapSentry& S = Plan.AddDefaulted_GetRef();
		S.Kind = Kind;
		S.Strength = Strength;
		S.Weapon = Weapon;
	};
	static const TPair<EScrapPerk, EScrapSentry> Kinds[] = { { EScrapPerk::Sentry, EScrapSentry::Gun },
		{ EScrapPerk::FireSentry, EScrapSentry::Fire }, { EScrapPerk::Medic, EScrapSentry::Medic }, { EScrapPerk::LaserSentry, EScrapSentry::Laser },
		{ EScrapPerk::RocketSentry, EScrapSentry::Rocket } };
	for (const TPair<EScrapPerk, EScrapSentry>& K : Kinds)
		for (int32 i = FMath::RoundToInt(Run->GetPerk(K.Key)); i > 0; --i) Add(K.Value, 1.f, INDEX_NONE);
	for (int32 i = 0; i < Run->Weapons.Num(); ++i)
		if (const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id); W && W->Turret > 0.f)
			Add(UScrapRun::TurretOfTier(Run->Weapons[i].Tier), W->Turret * UScrapBalance::ForTier(B.WeaponTierDamage, Run->Weapons[i].Tier), i);
	int32 Built = 0;
	for (FScrapSentry& S : Sentries)
	{
		if (S.bServer) continue;
		if (Plan.IsValidIndex(Built))
		{
			S.Kind = Plan[Built].Kind;
			S.Strength = Plan[Built].Strength;
			S.Weapon = Plan[Built].Weapon;
		}
		++Built;
	}
	for (int32 i = Built; i < Plan.Num(); ++i)
	{
		FScrapSentry S = Plan[i];
		S.Pos = FRotator(0, 45.f + 137.5f * i, 0).Vector() *
			FMath::Min((430.f + 110.f * FMath::Min(i, 12)) * Run->GetCharacter().TurretSpread, Game->GetArenaHalf() - 120.f);
		S.Yaw = 45.f + 137.5f * i;
		S.Wait = 0.2f * i;
		Sentries.Add(S);
	}
}

/** Turrets aim and shoot, or mend the player. */
void AScrapSwarm::TickTurrets(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();
	const float Quick = 1.f / (1.f + Run->GetPerk(EScrapPerk::TurretSpeed) / 100.f);
	const float Lucky = Run->GetPerk(EScrapPerk::TurretCrit);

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
		if (FMath::FRand() * 100.f < Lucky)
		{
			Shot.bCrit = true;
			Shot.Damage *= 2.f;
		}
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
		if (bLaser)
		{
			Shot.Shape = EScrapGunShape::Laser;
			Shot.Color = FLinearColor(1.f, 0.1f, 0.35f);
		}
		if (bRocket)
		{
			Shot.Shape = EScrapGunShape::Rocket;
			Shot.Color = FLinearColor(1.f, 0.7f, 0.1f);
			Shot.Homing = 1.5f;
		}
		Shots.Add(Shot);
		AScrapAudio::PlayAt(this,
			bFire		  ? "Fire_Flame"
				: bLaser  ? "Fire_Sniper"
				: bRocket ? "Fire_Launcher"
						  : "Fire_Smg",
			S.Pos, bFire ? 0.4f : 0.6f, bLaser ? 1.5f : 1.25f);
	}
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

/** Lays new mines, and sets off those an enemy steps on. */
void AScrapSwarm::TickMines(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();
	const float Lucky = Run->GetPerk(EScrapPerk::TurretCrit);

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
		if (!Enemies.ContainsByPredicate(
				[&](const FScrapEnemy& E) { return DefOf(E).Hover <= 0.f && FVector::Dist2D(E.Pos, M.Pos) < RadiusOf(E) + 60.f; }))
			continue;
		TGuardValue<int32> Credit(Shooter, M.Weapon);
		AddBlast(M.Pos, 210.f, Run->GetMineHit() * (FMath::FRand() * 100.f < Lucky ? 2.f : 1.f), 0.f, false);
		Mines.RemoveAt(i);
	}
}

/** A shell from the sky on a random enemy now and then. */
void AScrapSwarm::TickAirstrikes(float Dt)
{
	const UScrapRun* Run = Game->GetRun();

	if (const int32 Guns = FMath::RoundToInt(Run->GetPerk(EScrapPerk::Airstrike)); Guns > 0 && !Enemies.IsEmpty() && (AirstrikeIn -= Dt) <= 0.f)
	{
		AirstrikeIn = UScrapBalance::Get().AirstrikeSeconds / Guns;
		const FScrapEnemy& E = Enemies[FMath::RandHelper(Enemies.Num())];
		const FVector From = E.Pos + FVector(-500, 300, 1600);
		AddBlast(E.Pos * FVector(1, 1, 0) + E.Vel * 0.6f, 230.f, GadgetDamage(22.f, 4.5f, EScrapStat::Engineering), 0.6f, false, &From);
	}
}

/** Burning footprints. */
void AScrapSwarm::TickFootprints()
{
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();

	// Hot feet. Jumping leaves a gap. The steps are spaced exactly, so the circles nearly touch at any frame rate.
	constexpr float StepLength = 84.f;
	if (const float Trail = Run->GetPerk(EScrapPerk::Trail);
		Trail > 0.f && FVector::Dist2D(LastStep, Me) > StepLength && Me.Z - Player->GetHalfHeight() < 25.f)
	{
		const FVector Way = (Me - LastStep) * FVector(1, 1, 0);
		LastStep = Way.Size() < StepLength * 2.f ? LastStep + Way.GetSafeNormal() * StepLength : Me;
		AddPool(LastStep, 31.f, EScrapPool::Fire,
			GadgetDamage(1.5f, 0.4f, EScrapStat::Fire) * Trail * (1.f + Run->GetPerk(EScrapPerk::BurnPower) / 100.f), INDEX_NONE, 2.6f, true);
		Puddles.Last().bStep = true;
	}
}

/** How many enemies are near, for those who hit harder in a crowd. */
void AScrapSwarm::CountCrowd()
{
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();
	int32 Close = 0;
	if (Run->GetPerk(EScrapPerk::Crowd) > 0.f)
		for (const FScrapEnemy& E : Enemies) Close += !IsProp(E) && FVector::Dist2D(E.Pos, Me) < CrowdRadius + RadiusOf(E);
	Game->GetRun()->Nearby = Close;
}

/** Glowing in the dark has its uses: it burns whoever is near. */
void AScrapSwarm::TickGlow(float Dt)
{
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();

	if (const float Glow = Run->GetPerk(EScrapPerk::Glow); Glow > 0.f && (GlowIn -= Dt) <= 0.f)
	{
		GlowIn = 0.5f;
		TArray<uint32> Lit;
		for (const FScrapEnemy& E : Enemies)
			if (!IsProp(E) && FVector::Dist2D(E.Pos, Me) < GlowRadius + RadiusOf(E)) Lit.Add(E.Uid);
		for (const uint32 Uid : Lit)
		{
			const int32 Index = FindByUid(Uid);
			if (Index != INDEX_NONE)
				HurtEnemy(
					Index, GadgetDamage(1.4f, 0.45f, EScrapStat::Fire) * Glow, false, FVector::ZeroVector, FLinearColor(0.45f, 1.f, 0.1f), true);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}
}

/** Blades that circle the player. */
void AScrapSwarm::TickBlades(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();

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
		if (const int32 Gold = FMath::RoundToInt(Run->GetPerk(EScrapPerk::ChickenGold));
			i == 0 && Gold > 0 && !Game->IsEndless() && (C.GoldIn -= Dt) <= 0.f)
		{
			C.GoldIn += 1.f;
			GoldBolts += Gold;
			if (Drops.Num() >= MaxDrops)
				Drops[FMath::RandHelper(Drops.Num())].Value += Gold;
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
			for (int32 j = 0; j < Chickens.Num(); ++j)
				if (j != i && Chickens[j].Target == E.Uid) Score += 350.f; // spread out
			if (Score < Best)
			{
				Best = Score;
				Target = &E;
			}
		}
		C.Target = Target ? Target->Uid : 0;
		// Beside and behind you, so it does not stand in front of your eyes.
		const FVector Home =
			Me + FRotator(0, Player->GetControlRotation().Yaw + (i % 2 ? -115.f : 115.f) + 14.f * (i / 2), 0).Vector() * (170.f + 45.f * (i / 2));
		const FVector To = ((Target ? Target->Pos : Home) - C.Pos) * FVector(1, 1, 0);
		const float Reach = Target ? RadiusOf(*Target) + 48.f : 40.f, Dist = To.Size();
		const FVector Want = Dist > Reach ? To / Dist * FMath::Min(B.ChickenRunSpeed * Quick, (Dist - Reach) * 9.f + 60.f) : FVector::ZeroVector;
		C.Vel = FMath::Lerp(C.Vel, Want, FMath::Min(1.f, Dt * 11.f));
		C.Pos += C.Vel * Dt;
		if (const FVector Off = C.Pos - Me; Off.SizeSquared() < FMath::Square(125.f))
			C.Pos += Off.GetSafeNormal2D() * 500.f * Dt; // and walks round you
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
			if (Run->GetPerk(EScrapPerk::ChickenFire) > 0.f)
				AddHitEffects(Enemies[Index], Bite * 0.6f * Run->GetPerk(EScrapPerk::ChickenFire), 0.f, Bite);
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
		if (FScrapBlast* Egg = AddBlast(Eggs[i].Pos, 190.f, Bite * 2.2f, 0.f, false)) Egg->bChicken = true;
		Eggs.RemoveAtSwap(i);
	}
}
