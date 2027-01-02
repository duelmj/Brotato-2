// What the floor and the sky of each map do, the special tricks of its enemies, and its weather.
#include "ScrapSwarm.h"
#include "Engine/StaticMesh.h"
#include "Misc/App.h"
#include "ScrapArena.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapModels.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

EScrapPool AScrapSwarm::MapPool() const
{
	const EScrapTrap Trap = Game->GetMap().Trap;
	return Trap == EScrapTrap::Fire ? EScrapPool::Fire : Trap == EScrapTrap::Toxic ? EScrapPool::Toxic : EScrapPool::None;
}

void AScrapSwarm::HazardHit(float Damage, const FVector& From, int32 Source)
{
	const float Proof = FMath::Clamp(Game->GetRun()->GetPerk(EScrapPerk::HazardProof), 0.f, 85.f);
	Game->HitPlayer(Damage * (1.f - Proof / 100.f), From, Source);
}

void AScrapSwarm::AddPool(const FVector& Pos, float Radius, EScrapPool Kind, float Damage, int32 Source, float Seconds, bool bMine)
{
	if (Kind == EScrapPool::None) return;
	// What the machines leave never lies on top of each other, so there is always floor in between.
	if (!bMine && Kind != EScrapPool::Oil)
		for (const FScrapPuddle& P : Puddles)
			if (!P.bMine && P.Kind != EScrapPool::Oil && P.Age < P.Seconds - 0.5f && FVector::Dist2D(P.Pos, Pos) < (P.Radius + Radius) * 0.95f)
				return;
	if (Puddles.Num() >= 70) Puddles.RemoveAt(0);
	FScrapPuddle P;
	P.Pos = FVector(Pos.X, Pos.Y, 0);
	P.Radius = Radius;
	P.Turn = FMath::FRand();
	P.Kind = Kind;
	P.Damage = Damage;
	P.Source = Source;
	P.Seconds = Seconds;
	P.bMine = bMine;
	P.Weapon = bMine ? Shooter : INDEX_NONE;
	Puddles.Add(P);
	++PoolsMade;
}

void AScrapSwarm::TickPools(float Dt)
{
	const FVector Me = Player->GetActorLocation();
	const float Feet = Me.Z - Player->GetHalfHeight();
	PoolHitIn -= Dt;
	struct FCaught
	{
		uint32 Key;
		float Value;
		int32 Weapon;
	};
	TArray<FCaught> Caught;
	for (FScrapPuddle& P : Puddles)
	{
		if (P.Kind == EScrapPool::Oil) continue;
		if (P.bMine)
		{
			if ((P.Tick -= Dt) > 0.f) continue;
			P.Tick = 0.35f;
			for (const FScrapEnemy& E : Enemies)
				if (DefOf(E).Hover <= 0.f && FVector::Dist2D(E.Pos, P.Pos) < P.Radius + RadiusOf(E) * 0.5f) Caught.Add({ E.Uid, P.Damage, P.Weapon });
			continue;
		}
		// It takes a moment to get going, and its edge is safe.
		if (PoolHitIn > 0.f || P.Age < 0.45f || P.Age > P.Seconds - 0.4f || Feet > 25.f || FVector::Dist2D(P.Pos, Me) > P.Radius * 0.85f) continue;
		PoolHitIn = 1.f; // once a second, however many pools you stand in
		HazardHit(P.Damage, P.Pos, P.Source);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
	for (const FCaught& C : Caught)
	{
		TGuardValue<int32> Credit(Shooter, C.Weapon);
		const int32 Index = FindByUid(C.Key);
		if (Index != INDEX_NONE) HurtEnemy(Index, C.Value, false, FVector::ZeroVector, FLinearColor(1.f, 0.45f, 0.08f), true);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
}

void AScrapSwarm::AddTraps(int32 Count)
{
	const FScrapMapDef& Map = Game->GetMap();
	const float Limit = Game->GetArenaHalf() - 160.f;
	const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0);
	for (int32 i = 0; i < Count && Traps.Num() < 12; ++i)
	{
		FScrapTrap T;
		T.bToxic = Map.Trap == EScrapTrap::Toxic;
		T.Radius = Map.TrapRadius;
		T.Damage = (Map.TrapDamage + Map.TrapDamagePerRound * (Game->GetThreat() - 1.f)) * Game->GetDifficulty().EnemyDamage;
		T.Turn = FMath::FRandRange(0.f, 360.f);
		for (int32 Try = 0; Try < 12; ++Try)
		{
			// The first one opens near where you are heading. The rest just make the floor interesting.
			const FVector At = i == 0 ? Me + Player->GetVelocity() * FVector(0.9f, 0.9f, 0) +
					FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(60.f, 260.f)
									  : Me + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(420.f, 1500.f);
			T.Pos = FVector(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), 0);
			if (!Traps.ContainsByPredicate([&T](const FScrapTrap& O) { return FVector::Dist2D(O.Pos, T.Pos) < T.Radius * 3.f; })) break;
		}
		Traps.Add(T);
		++TrapsOpened;
		AScrapAudio::PlayAt(this, "Lock", T.Pos, 0.8f, 0.6f);
		Puff(T.Pos + FVector(0, 0, 10), 2, 120.f, 45.f, FLinearColor(0.12f, 0.1f, 0.09f));
	}
}

void AScrapSwarm::TickTraps(float Dt)
{
	const UScrapRun* Run = Game->GetRun();
	const FVector Me = Player->GetActorLocation();
	const float Feet = Me.Z - Player->GetHalfHeight();
	TArray<uint32> Caught;
	for (int32 i = Traps.Num() - 1; i >= 0; --i)
	{
		FScrapTrap& T = Traps[i];
		T.Age += Dt;
		if (T.Age > T.Warn + T.Lasts() + T.Sink)
		{
			Traps.RemoveAt(i);
			continue;
		}
		if (!T.IsOn()) continue;
		if (!T.bWent)
		{
			T.bWent = true;
			AScrapAudio::PlayAt(this, T.bToxic ? FName("Slam") : FName("Fire_Flame"), T.Pos, 1.3f, T.bToxic ? 1.5f : 0.6f);
			Shockwave(T.Pos, T.Radius * 1.4f, T.bToxic ? FLinearColor(0.5f, 1.f, 0.1f) : FLinearColor(1.f, 0.4f, 0.05f));
			// Steam is quick, but what it spills stays.
			if (T.bToxic)
				AddPool(T.Pos, T.Radius * 1.25f, EScrapPool::Toxic, T.Damage * Game->GetMap().PoolDamage, ScrapHazard::Geyser,
					Game->GetMap().PoolSeconds * 1.4f);
		}
		if ((T.Tick -= Dt) > 0.f) continue;
		T.Tick = 0.25f;
		// Machines get cooked too, so lead them over it.
		for (const FScrapEnemy& E : Enemies)
			if (!IsProp(E) && FVector::Dist2D(E.Pos, T.Pos) < T.Radius + RadiusOf(E) * 0.6f) Caught.Add(E.Uid);
		if (FVector::Dist2D(T.Pos, Me) < T.Radius + Player->GetRadius() * 0.4f && Feet < 330.f)
		{
			T.Tick = 0.6f;
			HazardHit(T.Damage, T.Pos, T.bToxic ? ScrapHazard::Geyser : ScrapHazard::FireVent);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}
	const float Power = GadgetDamage(3.f, 1.1f, EScrapStat::Engineering) * (1.f + Run->GetPerk(EScrapPerk::TrapPower) / 100.f);
	for (const uint32 Uid : Caught)
	{
		const int32 Index = FindByUid(Uid);
		if (Index == INDEX_NONE) continue;
		AddHitEffects(Enemies[Index], Power * 0.4f, 0.f, Power);
		HurtEnemy(Index, Power, false, FVector::ZeroVector, FLinearColor(1.f, 0.5f, 0.1f), true);
		if (Game->GetPhase() != EScrapPhase::Combat) return;
	}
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
		FScrapBlast* Junk = AddBlast(At, 180.f, Damage, 1.5f + 0.12f * i, true, &Sky);
		if (!Junk) return;
		Junk->Pool = Pool;
		Junk->Source = Pool == EScrapPool::Fire ? ScrapHazard::Lava : Pool == EScrapPool::Toxic ? ScrapHazard::Fallout : ScrapHazard::Scrapfall;
	}
}

bool AScrapSwarm::DoTrick(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	enum
	{
		Wait,
		Ready,
		Act
	};
	E.TrickIn -= Dt;
	const float Limit = Game->GetArenaHalf() - 90.f;
	switch (D.Trick)
	{
	case EScrapTrick::Zigzag: E.Vel += FVector(-Dir.Y, Dir.X, 0) * FMath::Sin(E.Age * 6.5f + E.Uid) * E.Speed * 0.85f; return false;

	case EScrapTrick::Trail:
	{
		// Only while it is on the move in earnest.
		const bool bGo = D.Brain == EScrapBrain::Roller || (D.Brain == EScrapBrain::Charger && E.State == 2) ||
			(D.Brain == EScrapBrain::Saw && E.State == 2) || (D.Brain == EScrapBrain::Boss && E.State == 3);
		if (!bGo || E.TrickIn > 0.f || E.bHidden) return false;
		const bool bLong = D.Brain == EScrapBrain::Boss || D.bMiniBoss;
		E.TrickIn = D.Brain == EScrapBrain::Roller ? 0.42f : D.Brain == EScrapBrain::Charger ? 0.13f : 0.16f;
		AddPool(E.Pos, FMath::Clamp(RadiusOf(E) * 0.85f, 45.f, 130.f), MapPool(), E.Damage * Game->GetMap().PoolDamage * 0.8f, E.Type,
			D.Brain == EScrapBrain::Roller ? 1.7f
				: bLong					   ? 3.f
										   : 2.4f);
		++TricksDone;
		return false;
	}

	case EScrapTrick::Pounce:
		if (E.State == Wait)
		{
			if (Game->GetThreat() < TricksFrom || E.TrickIn > 0.f || E.bHidden || E.Age < 1.5f || Dist < 210.f || Dist > 540.f) return false;
			E.State = Ready;
			E.StateTime = 0.f;
			return true;
		}
		E.Vel = FVector::ZeroVector;
		if (E.State == Ready) // crouches and glows, pointing where it will land
		{
			// The first rounds give you more time to step aside.
			const float Crouch = Game->GetThreat() < 4.f ? 0.7f : 0.45f;
			E.Charge = FMath::Min(1.f, E.StateTime / Crouch);
			if (E.StateTime < Crouch - 0.12f) E.Aim = Dir;
			if (E.StateTime < Crouch) return true;
			E.State = Act;
			E.StateTime = 0.f;
			E.Charge = 0.f;
			++TricksDone;
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 0.6f, 1.7f);
			return true;
		}
		E.Vel = E.Aim * 1120.f;
		E.Yaw = E.Aim.Rotation().Yaw;
		E.Lunge = 0.7f;
		E.Pos.Z = 95.f * FMath::Sin(PI * FMath::Min(1.f, E.StateTime / 0.42f));
		if (E.StateTime > 0.42f)
		{
			E.State = Wait;
			E.Pos.Z = 0.f;
			Puff(E.Pos + FVector(0, 0, 12), 2, 200.f, 34.f, FLinearColor(0.17f, 0.13f, 0.10f));
			E.TrickIn = FMath::FRandRange(2.6f, 4.4f);
		}
		return true;

	case EScrapTrick::Breath:
		if (E.State == Wait)
		{
			if (E.TrickIn > 0.f || Dist > 400.f || E.Age < 1.f) return false;
			E.State = Ready;
			E.StateTime = 0.f;
			return true;
		}
		E.Vel = FVector::ZeroVector;
		if (E.State == Ready)
		{
			E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
			if (E.StateTime < 0.7f) return true;
			E.State = Act;
			E.StateTime = 0.f;
			E.Count = 0;
			++TricksDone;
			return true;
		}
		while (E.Count < 9 && E.StateTime > 0.06f * E.Count)
		{
			// From side to side in front of its shield.
			const FVector Out = FRotator(0, E.Yaw + 34.f * FMath::Sin(E.Count * 0.9f), 0).Vector();
			const int32 Before = HostileShots.Num();
			AddHostileShot(E.Pos + Out * RadiusOf(E) + FVector(0, 0, 65), Out * 880.f, E.Damage * 0.5f, 26.f);
			if (HostileShots.Num() > Before) HostileShots.Last().Life = 0.5f;
			++E.Count;
		}
		if (E.StateTime > 0.75f)
		{
			E.State = Wait;
			E.Charge = 0.f;
			E.TrickIn = FMath::FRandRange(3.5f, 5.f);
		}
		return true;

	case EScrapTrick::Blink:
		if (E.State == Wait)
		{
			if (E.TrickIn > 0.f || E.bHidden || Dist < 240.f || Dist > 1000.f || E.Age < 1.f) return false;
			E.State = Ready;
			E.StateTime = 0.f;
			// Where it will come out. Two flashes mark the spot.
			E.Aim = Player->GetActorLocation() * FVector(1, 1, 0) + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * 230.f;
			E.Aim.X = FMath::Clamp(E.Aim.X, -Limit, Limit);
			E.Aim.Y = FMath::Clamp(E.Aim.Y, -Limit, Limit);
			Shockwave(E.Aim, 150.f, FLinearColor(0.4f, 1.f, 0.2f));
			AScrapAudio::PlayAt(this, "Beep", E.Aim, 1.f, 1.6f);
			return true;
		}
		E.Vel = FVector::ZeroVector;
		E.Charge = FMath::Min(1.f, E.StateTime / 0.6f);
		if (E.State == Ready && E.StateTime > 0.3f)
		{
			E.State = Act;
			Shockwave(E.Aim, 150.f, FLinearColor(0.4f, 1.f, 0.2f));
		}
		if (E.StateTime > 0.6f)
		{
			Puff(EnemyCenter(E), 4, 160.f, 45.f, FLinearColor(0.12f, 0.25f, 0.04f));
			Beams.Add({ EnemyCenter(E), E.Aim + FVector(0, 0, 40), 0.f, FLinearColor(0.4f, 1.f, 0.2f) });
			E.Pos = E.Aim;
			E.Charge = 0.f;
			E.State = Wait;
			E.AttackCooldown = 0.35f;
			E.TrickIn = FMath::FRandRange(3.f, 4.5f);
			++TricksDone;
		}
		return true;

	default: return false;
	}
}

void AScrapSwarm::LoadModels()
{
	if (!FApp::CanEverRender()) return;
	const double Start = FPlatformTime::Seconds();
	TArray<TObjectPtr<UObject>> Now;
	for (int32 i = 0; i < static_cast<int32>(EScrapModel::Count); ++i)
		Now.Add(ScrapModels::LoadFor(Theme, ScrapModels::Name(static_cast<EScrapModel>(i))));
	for (const TCHAR* Name : { TEXT("M_ScrapInstanced"), TEXT("M_ScrapLight"), TEXT("M_ScrapMark"), TEXT("M_ScrapModel") })
		Now.Add(LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name)));
	for (const TCHAR* Name : { TEXT("Cube"), TEXT("Sphere"), TEXT("Cylinder"), TEXT("Cone"), TEXT("Plane") })
		Now.Add(LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)));
	Loaded = MoveTemp(Now);
	UE_LOG(LogScrap, Display, TEXT("Loaded %d models in %.0f ms"), Loaded.Num(), (FPlatformTime::Seconds() - Start) * 1000.0);
}

void AScrapSwarm::SetTheme(const FString& Prefix)
{
	if (Theme == Prefix && !Loaded.IsEmpty()) return;
	Theme = Prefix;
	LoadModels();
	const int32 First = static_cast<int32>(EScrapShape::Count) * 2;
	for (int32 i = 0; i < static_cast<int32>(EScrapModel::Count) * 2; ++i)
		if (Instances.IsValidIndex(First + i) && Instances[First + i])
			Instances[First + i]->SetStaticMesh(ScrapModels::LoadFor(Theme, ScrapModels::Name(static_cast<EScrapModel>(i / 2))));
}

void AScrapSwarm::DrawHazards()
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (const FScrapPuddle& O : Puddles)
	{
		if (O.Kind == EScrapPool::Oil) continue;
		const bool bToxic = O.Kind == EScrapPool::Toxic;
		const float Grow = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, O.Age * 3.f), 2.f),
					Fade = FMath::Clamp((O.Seconds - O.Age) * 1.4f, 0.f, 1.f);
		// Yours burns blue, or dark maroon for footprints. Anything orange or green on the floor is bad for you.
		const FLinearColor C = O.bStep ? FLinearColor(0.075f, 0.001f, 0.008f)
			: O.bMine				   ? FLinearColor(0.12f, 0.5f, 1.f)
			: bToxic				   ? FLinearColor(0.32f, 1.f, 0.06f)
									   : FLinearColor(1.f, 0.27f, 0.03f);
		const float Wide = O.Radius * Grow, Beat = 0.85f + 0.15f * FMath::Sin(Now * 5.f + O.Turn * 9.f);
		DrawMark(EScrapSprite::Scorch, O.Pos + FVector(0, 0, 2.4f), Wide * 2.6f, C * (bToxic ? 0.10f : 0.025f), 0.95f * Fade, O.Turn);
		DrawMark(EScrapSprite::Scorch, O.Pos + FVector(0, 0, 3.f), Wide * 2.05f, C * 0.75f, (O.bStep ? 0.95f : 0.62f) * Fade * Beat, O.Turn + 0.3f);
		DrawLight(EScrapSprite::Glow, O.Pos + FVector(0, 0, 5), Wide * 3.2f, C, 0.5f * Fade * Beat, 0.f, true);
		DrawLight(EScrapSprite::Ring, O.Pos + FVector(0, 0, 4), Wide * 2.05f, C, 0.55f * Fade, 0.f, true);
		const int32 Many = FMath::Clamp(FMath::RoundToInt(O.Radius / 22.f), 3, 8);
		for (int32 i = 0; i < Many; ++i)
		{
			const float Seed = O.Turn * 31.f + i * 1.7f;
			const FVector At = O.Pos + FRotator(0, 137.5f * i + O.Turn * 360.f, 0).Vector() * Wide * 0.8f * FMath::Sqrt((i + 0.3f) / Many);
			if (!bToxic)
			{
				const float Tall = (58.f + 34.f * FMath::Frac(Seed * 3.3f)) * Fade * Grow * (O.bStep ? 0.5f : 1.f);
				if (!O.bMine)
					DrawFlame(At, Tall * 0.75f, Tall, 0.85f, Seed);
				else
					DrawLight(EScrapSprite::Glow, At + FVector(0, 0, 14), Tall, C, 0.55f * Beat);
				continue;
			}
			// Bubbles that swell and pop.
			const float A = FMath::Frac(Now * 0.8f + Seed), Size = (6.f + 15.f * FMath::Frac(Seed * 5.1f)) * A * Fade;
			Draw(EScrapShape::Sphere, FTransform(At), FVector(0, 0, Size * 0.3f), FVector(Size * 1.5f), C * 0.8f, 0.9f, FRotator::ZeroRotator, false);
			if (i % 2 == 0)
				DrawSmoke(At + FVector(0, 0, 25.f + 60.f * A), 90.f + 70.f * A, FLinearColor(0.16f, 0.34f, 0.04f), 0.3f * (1.f - A) * Fade, 0.f);
		}
	}

	for (const FScrapTrap& T : Traps)
	{
		// Rises out of the floor, rattles while it warns, and sinks when it is done.
		const float End = T.Warn + T.Lasts(), Up = FMath::Clamp(T.Age * 2.2f, 0.f, 1.f) * FMath::Clamp((End + T.Sink - T.Age) / T.Sink, 0.f, 1.f);
		const float Load = FMath::Clamp(T.Age / T.Warn, 0.f, 1.f);
		const FLinearColor C = T.bToxic ? FLinearColor(0.4f, 1.f, 0.08f) : FLinearColor(1.f, 0.33f, 0.04f);
		const bool bOn = T.IsOn();
		FScrapPaint P;
		P.Paint = T.bToxic ? FLinearColor(0.42f, 0.36f, 0.05f) : FLinearColor(0.12f, 0.05f, 0.035f);
		P.Accent = C;
		P.Glow = bOn ? 2.4f : 0.3f + 1.6f * Load * Load;
		const FVector Shake = bOn || T.Age > End ? FVector::ZeroVector : FVector(FMath::Sin(T.Age * 71.f), FMath::Cos(T.Age * 83.f), 0) * 3.f * Load;
		DrawModel(
			EScrapModel::Vent, FTransform(FRotator(0, T.Turn, 0), T.Pos + Shake + FVector(0, 0, -34.f * (1.f - Up)), FVector(T.Radius / 100.f)), P);
		DrawLight(EScrapSprite::Glow, T.Pos + FVector(0, 0, 8), T.Radius * 3.f, C, (bOn ? 0.8f : 0.45f * Load) * Up, 0.f, true);
		if (!bOn && T.Age < T.Warn)
		{
			DrawMark(EScrapSprite::Danger, T.Pos + FVector(0, 0, 4.5f), T.Radius * 2.f, C, 0.8f, Load);
			if (FMath::Frac(T.Age * 3.f) < 0.6f)
				DrawSmoke(T.Pos + FVector(0, 0, 40.f + 60.f * FMath::Frac(T.Age * 3.f)), 90,
					T.bToxic ? FLinearColor(0.16f, 0.32f, 0.05f) : FLinearColor(0.1f, 0.07f, 0.06f), 0.5f * Load, 0.f);
			continue;
		}
		if (!bOn) continue;
		const float A = (T.Age - T.Warn) / T.Lasts(), Out = FMath::Min(1.f, A * 6.f) * FMath::Min(1.f, (1.f - A) * 5.f);
		if (!T.bToxic)
		{
			for (int32 i = 0; i < 9; ++i)
			{
				const float Seed = i * 2.3f + T.Turn, Ring = i < 3 ? 0.15f : 0.62f;
				const FVector At = T.Pos + FRotator(0, 60.f * i + 40.f * T.Age, 0).Vector() * T.Radius * Ring;
				const float Tall = (i < 3 ? 430.f : 250.f) * Out * (0.9f + 0.1f * FMath::Sin(Now * 19.f + Seed));
				DrawFlame(At, i < 3 ? 190.f : 130.f, Tall, 1.f, Seed);
			}
			DrawLight(EScrapSprite::Glow, T.Pos + FVector(0, 0, 160), T.Radius * 6.f, C, 0.4f * Out);
		}
		else
		{
			for (int32 i = 0; i < 12; ++i)
			{
				const float H = FMath::Frac(i / 12.f + T.Age * 1.9f);
				DrawSmoke(T.Pos + FVector(FMath::Sin(i * 2.1f) * 34.f * (0.4f + H), FMath::Cos(i * 2.9f) * 34.f * (0.4f + H), 30.f + 420.f * H),
					110.f + 190.f * H, FLinearColor(0.28f, 0.62f, 0.07f), 0.85f * Out * (1.f - H * 0.7f), 0.f);
			}
			DrawLight(EScrapSprite::Glow, T.Pos + FVector(0, 0, 150), T.Radius * 5.f, C, 0.6f * Out);
			DrawLight(EScrapSprite::Star, T.Pos + FVector(0, 0, 60), T.Radius * 2.4f, C, 0.7f * (1.f - A), Now);
		}
	}

	// The famous cloud: a flash, a stem that rises and a cap that rolls outwards.
	for (const FScrapMushroom& M : Mushrooms)
	{
		const float A = M.Age / 3.2f, Rise = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, A * 2.2f), 2.5f),
					Fade = FMath::Clamp((1.f - A) * 1.8f, 0.f, 1.f), Heat = FMath::Clamp(1.f - A * 2.4f, 0.f, 1.f);
		const FLinearColor Ash(0.10f, 0.085f, 0.07f), Fire(1.f, 0.42f, 0.06f), C = FMath::Lerp(Ash, Fire * 0.8f, Heat);
		// From overhead it would hide the fight, so there it is thinner.
		const float Thick = Player->IsFirstPerson() ? 0.9f : 0.38f;
		const float Top = 620.f * Rise * M.Size;
		for (int32 i = 0; i < 8; ++i)
			DrawSmoke(M.Pos + FVector(FMath::Sin(i * 2.f) * 26.f, FMath::Cos(i * 3.f) * 26.f, Top * i / 8.f),
				(190.f + 40.f * FMath::Sin(i * 1.3f)) * M.Size, C, Thick * Fade, 0.f);
		for (int32 i = 0; i < 14; ++i)
		{
			const float Roll = 360.f * i / 14.f + 30.f * M.Age, Out = (170.f + 190.f * Rise) * M.Size;
			DrawSmoke(M.Pos + FRotator(0, Roll, 0).Vector() * Out * (i % 2 ? 1.f : 0.6f) + FVector(0, 0, Top + (i % 2 ? 0.f : 80.f * M.Size)),
				330.f * M.Size, C, Thick * Fade, 0.f);
		}
		DrawLight(EScrapSprite::Glow, M.Pos + FVector(0, 0, Top), 1500.f * M.Size, Fire, 0.9f * Heat);
		DrawLight(EScrapSprite::Glow, M.Pos + FVector(0, 0, 12), 1700.f * M.Size, FLinearColor(0.8f, 1.f, 0.2f), 0.7f * Heat, 0.f, true);
		if (M.Age < 0.35f)
			DrawLight(EScrapSprite::Star, M.Pos + FVector(0, 0, 90), 2300.f * M.Size, FLinearColor(1.f, 0.9f, 0.6f), 1.f - M.Age / 0.35f, 0.1f);
	}
}

/** Fires, steam and whatever hangs in the air. Nothing here is stored: every speck works out where it is from the clock. */
void AScrapSwarm::DrawWeather()
{
	const AScrapArena* Arena = Game->GetArena();
	const EScrapTrap Kind = Game->GetMap().Trap;
	if (!Arena || Kind == EScrapTrap::None) return;
	const bool bFire = Kind == EScrapTrap::Fire;
	const float Now = FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.0);
	const float Rage = Arena->GetEruption();

	for (const FScrapEmitter& F : Arena->GetEmitters())
	{
		const float Far = FVector::Dist(F.Pos, CameraPos);
		if (Far > F.Size * 60.f + 3500.f) continue;
		const float Beat = 0.85f + 0.15f * FMath::Sin(Now * 9.f + F.Seed * 5.f);
		switch (F.Kind)
		{
		case EScrapEmitter::Fire:
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector At = F.Pos + FVector(FMath::Sin(F.Seed + i * 2.1f), FMath::Cos(F.Seed + i * 2.1f), 0) * F.Size * 0.32f * (i > 0);
				DrawFlame(At, F.Size * (i ? 0.75f : 1.1f), F.Size * (i ? 1.2f : 1.9f) * Beat, 0.95f, F.Seed + i);
			}
			DrawLight(EScrapSprite::Glow, F.Pos + FVector(0, 0, F.Size * 0.4f), F.Size * 4.2f, FLinearColor(1.f, 0.3f, 0.05f), 0.32f * Beat);
			for (int32 i = 0; i < 2; ++i)
			{
				const float A = FMath::Frac(Now * 0.22f + F.Seed * 0.37f + 0.5f * i);
				DrawSmoke(F.Pos + FVector(A * F.Size, A * F.Size * 0.6f, F.Size * (1.3f + 3.2f * A)), F.Size * (1.4f + 2.2f * A),
					FLinearColor(0.035f, 0.022f, 0.02f), 0.5f * FMath::Sin(A * PI), 0.f);
			}
			break;
		case EScrapEmitter::Glow:
			DrawLight(
				EScrapSprite::Glow, F.Pos, F.Size, bFire ? FLinearColor(1.f, 0.24f, 0.03f) : FLinearColor(0.4f, 1.f, 0.1f), 0.3f * Beat, 0.f, true);
			break;
		case EScrapEmitter::Volcano:
		{
			const float Mad = 1.f + 1.1f * Rage;
			DrawLight(EScrapSprite::Glow, F.Pos, F.Size * 5.f * Mad, FLinearColor(1.f, 0.25f, 0.03f), 0.75f * Beat);
			for (int32 i = 0; i < 5; ++i)
				DrawFlame(F.Pos + FVector(FMath::Sin(i * 2.4f), FMath::Cos(i * 2.4f), 0) * F.Size * 0.35f - FVector(0, 0, F.Size * 0.2f),
					F.Size * 1.1f, F.Size * (1.5f + 0.5f * (i % 2)) * Mad, 1.f, F.Seed + i);
			// Lumps of lava thrown high, and a column of smoke bent by the wind.
			for (int32 i = 0; i < 26; ++i)
			{
				const float A = FMath::Frac(Now * 0.21f * (0.8f + 0.4f * FMath::Frac(i * 0.37f)) + i * 0.619f), Turn = i * 2.39996f;
				const FVector At = F.Pos + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0) * F.Size * (0.2f + 2.6f * A) +
					FVector(0, 0, F.Size * Mad * (7.f * A - 8.5f * A * A));
				DrawLight(EScrapSprite::Glow, At, F.Size * 0.42f, FLinearColor(1.f, 0.42f, 0.06f), 1.3f * (1.f - A * 0.6f));
			}
			for (int32 i = 0; i < 16; ++i)
			{
				const float A = FMath::Frac(Now * 0.018f + i / 16.f);
				DrawSmoke(F.Pos + FVector(0.55f, 0.8f, 0) * F.Size * 7.f * A * A +
						FVector(FMath::Sin(i * 1.9f), FMath::Cos(i * 2.7f), 0) * F.Size * 0.5f + FVector(0, 0, F.Size * (0.6f + 8.f * A)),
					F.Size * (2.2f + 5.5f * A),
					FMath::Lerp(FLinearColor(0.30f, 0.055f, 0.012f), FLinearColor(0.02f, 0.014f, 0.016f), FMath::Min(1.f, A * 2.6f)),
					0.85f * FMath::Min(1.f, (1.f - A) * 2.f), 0.f);
			}
			break;
		}
		case EScrapEmitter::Steam:
			for (int32 i = 0; i < 10; ++i)
			{
				const float A = FMath::Frac(Now * 0.03f + i / 10.f + F.Seed);
				DrawSmoke(F.Pos + FVector(0.8f, 0.45f, 0) * F.Size * 3.f * A * A +
						FVector(FMath::Sin(i * 1.9f + F.Seed), FMath::Cos(i * 2.7f), 0) * F.Size * 0.25f + FVector(0, 0, F.Size * 3.2f * A),
					F.Size * (1.7f + 2.8f * A), FMath::Lerp(FLinearColor(0.42f, 0.46f, 0.30f), FLinearColor(0.20f, 0.23f, 0.13f), A),
					0.6f * FMath::Min(1.f, (1.f - A) * 1.8f), 0.f);
			}
			break;
		case EScrapEmitter::Core:
		{
			const float Mad = 1.f + 1.4f * Rage;
			DrawLight(EScrapSprite::Glow, F.Pos, F.Size * 6.f * Mad, FLinearColor(0.25f, 1.f, 0.35f), 0.7f * Beat);
			DrawLight(EScrapSprite::Star, F.Pos, F.Size * 5.f * Mad, FLinearColor(0.6f, 1.f, 0.4f), 0.35f * Beat, Now * 0.02f);
			for (int32 i = 0; i < 9; ++i)
			{
				const float A = FMath::Frac(Now * 0.03f + i / 9.f);
				DrawSmoke(F.Pos + FVector(0.9f, 0.3f, 0) * F.Size * 4.f * A * A + FVector(0, 0, F.Size * 5.f * A), F.Size * (1.4f + 3.4f * A),
					FMath::Lerp(FLinearColor(0.12f, 0.30f, 0.06f), FLinearColor(0.03f, 0.035f, 0.025f), FMath::Min(1.f, A * 2.f)), 0.75f * (1.f - A),
					0.f);
			}
			break;
		}
		}
	}

	// Specks in a box around the player. They belong to the world, so walking goes through them.
	const FVector Middle = Player->GetActorLocation() * FVector(1, 1, 0);
	auto Speck = [&](int32 i, const FVector& Box, const FVector& Wind)
	{
		const FVector Seed(FMath::Frac(i * 0.61803f), FMath::Frac(i * 0.75488f), FMath::Frac(i * 0.56984f));
		const FVector At = Seed * Box + Wind * Now - Middle;
		auto Wrap = [](double V, double W) { return V - W * FMath::FloorToDouble(V / W); };
		return FVector(
			Wrap(At.X, Box.X) - Box.X * 0.5 + Middle.X, Wrap(At.Y, Box.Y) - Box.Y * 0.5 + Middle.Y, Wrap(Seed.Z * Box.Z + Wind.Z * Now, Box.Z));
	};
	if (bFire)
	{
		const FVector Box(3000, 3000, 900);
		for (int32 i = 0; i < 70; ++i)
		{
			FVector At = Speck(i, Box, FVector(60, 35, 90.f + 60.f * FMath::Frac(i * 0.37f)));
			At += FVector(FMath::Sin(Now * 1.3f + i), FMath::Cos(Now * 1.1f + i * 2.f), 0) * 30.f;
			DrawLight(EScrapSprite::Glow, At, 13.f + 12.f * FMath::Frac(i * 0.71f), FLinearColor(1.f, 0.36f, 0.05f),
				(1.1f + 0.5f * FMath::Sin(Now * 7.f + i)) * (1.f - At.Z / 950.f));
		}
		for (int32 i = 0; i < 45; ++i)
			Draw(EScrapShape::Cube, FTransform(FRotator(Now * 60.f + i * 40.f, i * 77.f, Now * 45.f), Speck(i + 200, Box, FVector(40, 70, -75))),
				FVector::ZeroVector, FVector(7, 5, 0.8f), FLinearColor(0.11f, 0.1f, 0.1f), 0.05f, FRotator::ZeroRotator, false);
	}
	else
	{
		const FVector Box(3000, 3000, 900);
		for (int32 i = 0; i < 90; ++i)
			Draw(EScrapShape::Cube,
				FTransform(FRotator(Now * 40.f + i * 40.f, i * 77.f, Now * 30.f),
					Speck(i, Box, FVector(35, -25, -60.f - 30.f * FMath::Frac(i * 0.37f))) + FVector(FMath::Sin(Now + i) * 25.f, 0, 0)),
				FVector::ZeroVector, FVector(6, 5, 0.8f), FLinearColor(0.42f, 0.44f, 0.36f), 0.1f, FRotator::ZeroRotator, false);
		for (int32 i = 0; i < 34; ++i)
		{
			const FVector At =
				Speck(i + 300, Box, FVector(18, 25, 26)) + FVector(FMath::Sin(Now * 0.9f + i), FMath::Cos(Now * 0.7f + i * 2.f), 0) * 45.f;
			DrawLight(EScrapSprite::Glow, At, 24.f, FLinearColor(0.35f, 1.f, 0.12f), 0.6f + 0.4f * FMath::Sin(Now * 2.f + i * 1.7f));
		}
	}
	// Low mist drifting over the floor.
	for (int32 i = 0; i < 12; ++i)
		DrawSmoke(Speck(i + 500, FVector(4200, 4200, 60), FVector(45, 28, 0)) + FVector(0, 0, 30), 760,
			bFire ? FLinearColor(0.16f, 0.045f, 0.015f) : FLinearColor(0.20f, 0.27f, 0.09f), Player->IsFirstPerson() ? 0.10f : 0.075f, 0.f);
}

FName ScrapHazard::Id(int32 Source)
{
	return Source == FireVent ? "FireVent" : Source == Lava ? "Lava" : Source == Geyser ? "Geyser" : Source == Fallout ? "Fallout" : "Scrapfall";
}

FString ScrapHazard::Name(FName Id)
{
	return Id == "Scrapfall" ? TEXT("Falling scrap")
		: Id == "FireVent"	 ? TEXT("A fire vent")
		: Id == "Lava"		 ? TEXT("Falling lava")
		: Id == "Geyser"	 ? TEXT("A toxic geyser")
		: Id == "Fallout"	 ? TEXT("Falling fuel rods")
							 : TEXT("-");
}
