// The five final bosses, one for each difficulty. They only hurt with things you can see coming: shots, circles on the floor, shockwaves and touching them.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

namespace
{
	void Go(FScrapEnemy& E, int32 State)
	{
		E.State = State;
		E.StateTime = 0.f;
		E.Count = 0;
		E.Charge = 0.f;
	}

	FVector Turned(float Yaw) { return FRotator(0, Yaw, 0).Vector(); }
}

/**
 * The Compactor walks, then picks the next attack from a fixed order, so players can learn it.
 * Below half health every attack gains something extra. After a while it simply speeds up.
 */
void AScrapSwarm::ThinkBoss(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist)
{
	const bool bAngry = Game->GetLevel().bAngryBoss || E.HP < E.MaxHP * 0.5f;
	const bool bEnraged = E.Age > UScrapBalance::Get().BossEnrageSeconds;
	const float Haste = bEnraged ? 1.7f : bAngry ? 1.4f : 1.1f;
	E.StateTime += Dt * (Haste - 1.f);
	if (bAngry && !E.bAngered)
	{
		E.bAngered = true;
		AScrapAudio::Play(this, "BossRoar", nullptr, 1.f, 1.15f);
		Shockwave(E.Pos, 900.f, FLinearColor(1.f, 0.05f, 0.03f));
		Player->AddShake(0.9f);
	}
	E.Vel = FVector::ZeroVector;
	switch (D.Look)
	{
	case EScrapLook::Carousel: ThinkCarousel(E, D, Dt, Dir, Dist, bAngry, Haste); break;
	case EScrapLook::Dredger: ThinkDredger(E, D, Dt, Dir, Dist, bAngry, Haste); break;
	case EScrapLook::Rex: ThinkRex(E, D, Dt, Dir, Dist, bAngry, Haste); break;
	case EScrapLook::Landlord: ThinkLandlord(E, D, Dt, Dir, Dist, bAngry, Haste); break;
	default: ThinkCompactor(E, D, Dt, Dir, Dist, bAngry, Haste); break;
	}
}

void AScrapSwarm::BossShots(const FScrapEnemy& E, int32 Count, float FirstYaw, float Step, float Speed, float DamageScale)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Out = Turned(FirstYaw + Step * i);
		AddHostileShot(E.Pos * FVector(1, 1, 0) + Out * RadiusOf(E) + FVector(0, 0, 85), Out * Speed, E.Damage * DamageScale, 24.f);
	}
}

void AScrapSwarm::BossHelpers(const FScrapEnemy& E, std::initializer_list<const TCHAR*> Names)
{
	int32 i = 0;
	for (const TCHAR* Name : Names)
	{
		const int32 Type = Game->Local(Name);
		if (Type != INDEX_NONE) SpawnQueue.Emplace(Type, E.Pos * FVector(1, 1, 0) + Turned(360.f * i / Names.size()) * (RadiusOf(E) + 90.f));
		++i;
	}
	AScrapAudio::PlayAt(this, "BossRoar", E.Pos, 0.7f, 1.3f);
}

void AScrapSwarm::ThinkCompactor(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste)
{
	enum
	{
		Walk,
		Slam,
		Rev,
		Charge,
		Volley,
		Rain,
		Summon
	};
	static const int32 Order[] = { Slam, Volley, Rev, Rain, Slam, Summon };
	if (FMath::FRand() < Dt * (bAngry ? 11.f : 6.f)) // chimney smoke
		Puff(E.Pos + FRotator(0, E.Yaw, 0).RotateVector(FVector(-130, FMath::RandBool() ? 86 : -86, 470)), 1, 130.f, 80.f,
			bAngry ? FLinearColor(0.12f, 0.04f, 0.03f) : FLinearColor(0.06f, 0.055f, 0.055f));
	auto Go = [&E](int32 State)
	{
		E.State = State;
		E.StateTime = 0.f;
		E.Count = 0;
		E.Charge = 0.f;
	};
	const float Limit = Game->GetArenaHalf() - RadiusOf(E);

	switch (E.State)
	{
	case Walk:
		if (Dist > RadiusOf(E)) E.Vel = Dir * E.Speed * Haste;
		if (E.StateTime > (E.Pattern == 0 ? 3.f : 2.f)) Go(Order[E.Pattern++ % UE_ARRAY_COUNT(Order)]);
		break;

	case Slam: // a shockwave to jump over, two when angry, with time to land in between
		E.Charge = FMath::Clamp(E.StateTime / 0.9f, 0.f, 1.f);
		if (E.StateTime < 0.9f) break;
		AddRing(E.Pos, E.Damage * 0.8f, 780.f);
		Burst(E.Pos + FVector(0, 0, 20), FLinearColor(0.4f, 0.35f, 0.3f), 20, 700.f);
		E.Lunge = 1.f;
		if (++E.Count >= (bAngry ? 2 : 1))
			Go(Walk);
		else
			E.StateTime = 0.9f - RingGap * Haste;
		break;

	case Rev:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.9f);
		E.Aim = Dir;
		if (E.StateTime > 0.9f)
		{
			Go(Charge);
			E.Aim = Dir;
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 2.f, 0.6f);
		}
		break;

	case Charge:
		E.Yaw = E.Aim.Rotation().Yaw;
		E.Vel = E.Aim * 1500.f;
		if (E.StateTime > 1.1f || FMath::Max(FMath::Abs(E.Pos.X), FMath::Abs(E.Pos.Y)) > Limit)
		{
			Go(Walk);
		}
		break;

	case Volley: // rings of slow shots with gaps to slip through
		E.Charge = 0.6f;
		if (E.StateTime < 0.5f) break;
		for (int32 i = 0; i < 14; ++i)
		{
			const FVector Out = FRotator(0, 360.f * (i + E.Count * 0.5f) / 14, 0).Vector();
			AddHostileShot(E.Pos + Out * RadiusOf(E) + FVector(0, 0, 85), Out * D.ShotSpeed, E.Damage * 0.6f, 24.f);
		}
		E.StateTime = 0.05f;
		if (++E.Count >= (bAngry ? 6 : 4)) Go(Walk);
		break;

	case Rain:
		E.Charge = 0.8f;
		if (E.StateTime < 0.16f) break;
		{
			const FVector From = E.Pos + FVector(0, 0, HeightOf(E));
			const FVector Off = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * (E.Count % 3 == 0 ? 0.f : FMath::FRandRange(180.f, 620.f));
			AddBlast(Player->GetActorLocation() + Off, D.BlastRadius, E.Damage * 0.8f, 1.3f, true, &From);
		}
		E.StateTime = 0.f;
		if (++E.Count >= (bAngry ? 16 : 10)) Go(Walk);
		break;

	case Summon:
		if (E.Count++ == 0) AScrapAudio::PlayAt(this, "BossRoar", E.Pos, 0.7f, 1.3f);
		E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
		if (E.StateTime < 0.7f) break;
		{
			const int32 Small = Game->Local("Skitter"), Big = Game->Local("Rammer");
			for (int32 i = 0; i < 6; ++i)
			{
				const int32 Type = bAngry && i % 3 == 0 ? Big : Small;
				if (Type != INDEX_NONE) SpawnQueue.Emplace(Type, E.Pos * FVector(1, 1, 0) + FRotator(0, 60.f * i, 0).Vector() * (RadiusOf(E) + 90.f));
			}
		}
		Go(Walk);
		break;
	}
}

/** A fairground ride. Spirals of shots, a bouncing whirl and runaway ponies. BeepIn is how far it has turned. */
void AScrapSwarm::ThinkCarousel(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste)
{
	enum
	{
		Walk,
		Slam,
		SpinUp,
		Whirl,
		Spiral,
		Circle,
		Ponies
	};
	static const int32 Order[] = { Spiral, SpinUp, Circle, Slam, Spiral, Ponies, SpinUp };
	E.BeepIn = FMath::Fmod(E.BeepIn +
			Dt * Haste *
				(E.State == Whirl			? 620.f
						: E.State == SpinUp ? 60.f + 500.f * E.Charge
						: E.State == Spiral ? 170.f
											: 45.f),
		360.f);

	switch (E.State)
	{
	case Walk:
		if (Dist > RadiusOf(E)) E.Vel = Dir * E.Speed * Haste;
		if (E.StateTime > 2.f) Go(E, Order[E.Pattern++ % UE_ARRAY_COUNT(Order)]);
		break;

	case Slam: // a shockwave to jump over, two when angry, with time to land in between
		E.Charge = FMath::Clamp(E.StateTime / 0.9f, 0.f, 1.f);
		if (E.StateTime < 0.9f) break;
		AddRing(E.Pos, E.Damage * 0.8f, 760.f);
		E.Lunge = 1.f;
		if (++E.Count >= (bAngry ? 2 : 1))
			Go(E, Walk);
		else
			E.StateTime = 0.9f - RingGap * Haste;
		break;

	case SpinUp:
		E.Charge = FMath::Min(1.f, E.StateTime / 1.f);
		E.Aim = Dir;
		if (E.StateTime > 1.f)
		{
			Go(E, Whirl);
			E.Aim = Dir;
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 2.f, 0.8f);
		}
		break;

	case Whirl:
	{
		E.Charge = 1.f;
		if (BounceOffWalls(E, Dir, 0.7f, 0.2f))
		{
			Burst(E.Pos + FVector(0, 0, 80), FLinearColor(1.f, 0.6f, 0.15f), 14, 600.f, 3.f);
			AScrapAudio::PlayAt(this, "Slam", E.Pos, 0.9f, 1.4f);
			Player->AddShake(0.35f);
			if (bAngry) BossShots(E, 10, E.BeepIn, 36.f, D.ShotSpeed * 0.8f, 0.6f);
		}
		E.Vel = E.Aim * 1050.f * Haste;
		if (E.StateTime > 3.6f) Go(E, Walk);
		break;
	}

	case Spiral:
	{
		E.Charge = 0.7f;
		const int32 Arms = bAngry ? 4 : 3;
		if (E.StateTime < 0.6f + 0.15f * E.Count) break;
		BossShots(E, Arms, E.Count * 11.f * (E.Pattern % 2 ? 1.f : -1.f), 360.f / Arms, D.ShotSpeed, 0.6f);
		if (++E.Count >= 22) Go(E, Walk);
		break;
	}

	case Circle: // a ring of blasts closes round you, then the middle goes. Slip out between two circles.
		E.Charge = FMath::Min(1.f, E.StateTime / 0.6f);
		if (E.StateTime < 0.6f) break;
		{
			const FVector From = E.Pos + FVector(0, 0, HeightOf(E)), At = Player->GetActorLocation();
			const float Turn = FMath::FRandRange(0.f, 360.f);
			for (int32 i = 0; i < 7; ++i)
				AddBlast(At + Turned(Turn + 360.f * i / 7) * 470.f, D.BlastRadius * 0.8f, E.Damage * 0.8f, 1.2f + 0.05f * i, true, &From);
			AddBlast(At, D.BlastRadius * 1.15f, E.Damage * 0.9f, 1.9f, true, &From);
			E.Lunge = 1.f;
		}
		E.StateTime = -1.f;
		if (++E.Count >= (bAngry ? 3 : 2)) Go(E, Walk);
		break;

	case Ponies:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.8f);
		if (E.StateTime < 0.8f) break;
		if (bAngry)
			BossHelpers(E, { TEXT("Rammer"), TEXT("Skitter"), TEXT("Rammer"), TEXT("Skitter"), TEXT("Rammer"), TEXT("Skitter") });
		else
			BossHelpers(E, { TEXT("Rammer"), TEXT("Skitter"), TEXT("Skitter"), TEXT("Skitter") });
		Go(E, Walk);
		break;
	}
}

/** An excavator. Long lines of digging, a hook that reels you in and lots of sludge. */
void AScrapSwarm::ThinkDredger(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste)
{
	enum
	{
		Walk,
		Slam,
		Dig,
		Hook,
		Sludge,
		Gravel,
		Summon
	};
	static const int32 Order[] = { Dig, Gravel, Hook, Sludge, Dig, Summon, Hook };

	switch (E.State)
	{
	case Walk:
		if (Dist > RadiusOf(E)) E.Vel = Dir * E.Speed * Haste;
		if (E.StateTime > 1.9f) Go(E, Order[E.Pattern++ % UE_ARRAY_COUNT(Order)]);
		break;

	case Slam:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
		if (E.StateTime < 0.7f) break;
		AddRing(E.Pos, E.Damage * 0.8f, 800.f);
		E.Lunge = 1.f;
		Go(E, Walk);
		break;

	case Dig: // the ground opens in a line towards you. Step sideways.
		E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
		if (E.StateTime < 0.7f) break;
		for (int32 Line = bAngry ? -1 : 0; Line <= (bAngry ? 1 : 0); ++Line)
		{
			const FVector Out = Turned(Dir.Rotation().Yaw + 27.f * Line);
			for (int32 i = 0; i < 9; ++i) AddBlast(E.Pos + Out * (RadiusOf(E) + 110.f + 215.f * i), 150.f, E.Damage * 0.9f, 0.55f + 0.09f * i, true);
		}
		E.Lunge = 1.f;
		AScrapAudio::PlayAt(this, "Slam", E.Pos, 1.f, 0.8f);
		E.StateTime = -0.35f;
		if (++E.Count >= 3) Go(E, Walk);
		break;

	case Hook:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.8f);
		if (E.StateTime < 0.8f) break;
		if (E.Count++ == 0) AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 2.f, 0.6f);
		if (Dist > RadiusOf(E) + 90.f) Player->Drag(-Dir * D.ShotSpeed * 0.62f * Dt);
		if (E.StateTime > 2.5f) Go(E, Slam);
		break;

	case Sludge: // these leave oil behind
		E.Charge = 0.8f;
		if (E.StateTime < 0.2f) break;
		{
			const FVector From = E.Pos + FVector(0, 0, HeightOf(E));
			const FVector Off = Turned(FMath::FRandRange(0.f, 360.f)) * (E.Count % 3 == 0 ? 0.f : FMath::FRandRange(200.f, 600.f));
			if (FScrapBlast* Sludge = AddBlast(Player->GetActorLocation() + Off, D.BlastRadius * 0.85f, E.Damage * 0.8f, 1.25f, true, &From))
				Sludge->Pool = MapPool() == EScrapPool::None ? EScrapPool::Oil : MapPool();
		}
		E.StateTime = 0.f;
		if (++E.Count >= (bAngry ? 13 : 8)) Go(E, Walk);
		break;

	case Gravel: // wide fans, each shifted half a gap from the last
		E.Charge = 0.6f;
		if (E.StateTime < 0.55f) break;
		BossShots(E, 11, Dir.Rotation().Yaw - 60.f + (E.Count % 2 ? 6.f : 0.f), 12.f, D.ShotSpeed, 0.6f);
		E.Lunge = 0.6f;
		E.StateTime = 0.f;
		if (++E.Count >= (bAngry ? 6 : 4)) Go(E, Walk);
		break;

	case Summon:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
		if (E.StateTime < 0.7f) break;
		if (bAngry)
			BossHelpers(E, { TEXT("Drizzle"), TEXT("Skitter"), TEXT("Skitter"), TEXT("Drizzle"), TEXT("Skitter"), TEXT("Skitter") });
		else
			BossHelpers(E, { TEXT("Drizzle"), TEXT("Skitter"), TEXT("Skitter"), TEXT("Skitter") });
		Go(E, Walk);
		break;
	}
}

/** A dinosaur with a reactor for a stomach. Fast, and it leaps. While leaping, Aim is where it will land. */
void AScrapSwarm::ThinkRex(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste)
{
	enum
	{
		Walk,
		Stomp,
		Crouch,
		Leap,
		Breath,
		Tail,
		Fallout
	};
	static const int32 Order[] = { Breath, Crouch, Tail, Stomp, Crouch, Fallout };
	constexpr float LeapSeconds = 0.95f;
	E.Pos.Z = 0.f;

	switch (E.State)
	{
	case Walk:
		if (Dist > RadiusOf(E)) E.Vel = Dir * E.Speed * Haste;
		if (E.StateTime > 1.8f) Go(E, Order[E.Pattern++ % UE_ARRAY_COUNT(Order)]);
		break;

	case Stomp:
		E.Charge = FMath::Clamp(E.StateTime / 0.6f, 0.f, 1.f);
		if (E.StateTime < 0.6f) break;
		AddRing(E.Pos, E.Damage * 0.75f, 850.f);
		E.Lunge = 1.f;
		E.StateTime = 0.6f - RingGap * Haste;
		if (++E.Count >= (bAngry ? 2 : 1)) Go(E, Walk);
		break;

	case Crouch:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.65f);
		if (E.StateTime < 0.65f) break;
		{
			const int32 Leaps = E.Count;
			Go(E, Leap);
			E.Count = Leaps;
			const float Wall = Game->GetArenaHalf() - RadiusOf(E);
			E.Aim = Player->GetActorLocation() * FVector(1, 1, 0);
			E.Aim.X = FMath::Clamp(E.Aim.X, -Wall, Wall);
			E.Aim.Y = FMath::Clamp(E.Aim.Y, -Wall, Wall);
			AddBlast(E.Aim, D.BlastRadius * 1.3f, E.Damage * 1.1f, LeapSeconds / Haste, true);
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 1.8f, 0.7f);
		}
		break;

	case Leap:
	{
		const float Left = LeapSeconds - E.StateTime;
		if (Left > 0.f)
		{
			E.Vel = (E.Aim - E.Pos * FVector(1, 1, 0)) / FMath::Max(Left / Haste, Dt);
			E.Pos.Z = 420.f * FMath::Sin(PI * E.StateTime / LeapSeconds);
			break;
		}
		E.Lunge = 1.f;
		const int32 Leaps = E.Count + 1;
		if (Leaps >= (bAngry ? 3 : 1)) AddRing(E.Pos, E.Damage * 0.75f, 760.f); // only the last landing
		Go(E, Leaps < (bAngry ? 3 : 1) ? Crouch : Walk);
		if (E.State == Crouch) E.Count = Leaps;
		break;
	}

	case Breath: // a sweep of fire that does not reach far. Back away or run behind it.
	{
		E.Charge = FMath::Min(1.f, E.StateTime / 0.8f);
		if (E.StateTime < 0.8f)
		{
			E.Aim = Dir;
			break;
		}
		const float Sweep = (E.StateTime - 0.8f) / 1.7f;
		if (Sweep > 1.f)
		{
			Go(E, Walk);
			break;
		}
		const float Side = E.Pattern % 2 ? 1.f : -1.f;
		E.Yaw = E.Aim.Rotation().Yaw + Side * (-60.f + 120.f * Sweep);
		while (E.StateTime - 0.8f > 0.055f * E.Count)
		{
			++E.Count;
			const FVector Out = Turned(E.Yaw + FMath::FRandRange(-5.f, 5.f));
			const int32 Before = HostileShots.Num();
			AddHostileShot(E.Pos + Out * RadiusOf(E) + FVector(0, 0, 90), Out * D.ShotSpeed * 1.9f, E.Damage * 0.65f, 34.f);
			if (HostileShots.Num() > Before) HostileShots.Last().Life = bAngry ? 1.05f : 0.8f;
		}
		break;
	}

	case Tail:
		E.Charge = 0.6f;
		if (E.StateTime < 0.6f) break;
		BossShots(E, 16, E.Count * 11.25f, 22.5f, D.ShotSpeed, 0.6f);
		E.Lunge = 0.7f;
		E.StateTime = 0.f;
		if (++E.Count >= (bAngry ? 5 : 3)) Go(E, Walk);
		break;

	case Fallout: // a spiral of craters growing outwards
		E.Charge = 0.9f;
		while (E.StateTime > 0.5f + 0.07f * E.Count && E.Count < (bAngry ? 34 : 24))
		{
			const FVector From = E.Pos + FVector(0, 0, HeightOf(E));
			const float Step = E.Count % 2 ? 180.f : 0.f;
			AddBlast(E.Pos + Turned(E.Count * 23.f + Step) * (RadiusOf(E) + 120.f + 42.f * E.Count), 165.f, E.Damage * 0.8f, 1.1f, true, &From);
			++E.Count;
		}
		if (E.StateTime > (bAngry ? 3.4f : 2.7f)) Go(E, Walk);
		break;
	}
}

/** Owns the yard. Gets busier in each third of its health. */
void AScrapSwarm::ThinkLandlord(FScrapEnemy& E, const FScrapEnemyDef& D, float Dt, const FVector& Dir, float Dist, bool bAngry, float Haste)
{
	enum
	{
		Walk,
		Cane,
		Wind,
		Briefcase,
		Coins,
		Tiles,
		Hire,
		Vanish
	};
	static const int32 Order[] = { Tiles, Coins, Vanish, Cane, Wind, Hire, Vanish, Coins };
	const int32 Part = E.HP > E.MaxHP * 0.66f ? 0 : E.HP > E.MaxHP * 0.33f ? 1 : 2;

	switch (E.State)
	{
	case Walk:
		if (Dist > RadiusOf(E)) E.Vel = Dir * E.Speed * Haste;
		if (E.StateTime > 2.1f - 0.35f * Part) Go(E, Order[E.Pattern++ % UE_ARRAY_COUNT(Order)]);
		break;

	case Cane: // a shockwave, and later a second, faster one
		E.Charge = FMath::Clamp(E.StateTime / 0.8f, 0.f, 1.f);
		if (E.StateTime < 0.8f) break;
		AddRing(E.Pos, E.Damage * 0.75f, 650.f + 130.f * E.Count);
		E.Lunge = 1.f;
		E.StateTime = 0.8f - RingGap * Haste;
		if (++E.Count >= (Part > 0 ? 2 : 1)) Go(E, Walk);
		break;

	case Wind:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.75f);
		E.Aim = Dir;
		if (E.StateTime < 0.75f) break;
		{
			const int32 Swings = E.Count;
			Go(E, Briefcase);
			E.Count = Swings;
			E.Aim = Dir;
			AScrapAudio::PlayAt(this, "EnemyCharge", E.Pos, 2.f, 0.7f);
		}
		break;

	case Briefcase:
		E.Yaw = E.Aim.Rotation().Yaw;
		E.Vel = E.Aim * 1450.f;
		if (E.StateTime > 0.8f || FMath::Max(FMath::Abs(E.Pos.X), FMath::Abs(E.Pos.Y)) > Game->GetArenaHalf() - RadiusOf(E))
		{
			const int32 Swings = E.Count + 1;
			Go(E, Swings <= Part ? Wind : Walk);
			if (E.State == Wind)
			{
				E.Count = Swings;
				E.StateTime = 0.2f;
			}
		}
		break;

	case Coins: // a handful thrown at you, and every third one goes everywhere
		E.Charge = 0.6f;
		if (E.StateTime < 0.45f) break;
		if (E.Count % 3 == 2)
			BossShots(E, 18, E.Count * 7.f, 20.f, D.ShotSpeed * 0.8f, 0.55f);
		else
			BossShots(E, 7, Dir.Rotation().Yaw - 27.f, 9.f, D.ShotSpeed * 1.15f, 0.55f);
		E.Lunge = 0.6f;
		E.StateTime = 0.f;
		if (++E.Count >= 3 + 2 * Part) Go(E, Walk);
		break;

	case Tiles: // every other square of the floor, then the ones in between
		E.Charge = FMath::Min(1.f, E.StateTime / 0.6f);
		if (E.StateTime < 0.6f) break;
		{
			constexpr float Tile = 400.f;
			const FVector At = Player->GetActorLocation();
			const int32 X0 = FMath::RoundToInt(At.X / Tile), Y0 = FMath::RoundToInt(At.Y / Tile);
			for (int32 X = X0 - 3; X <= X0 + 3; ++X)
				for (int32 Y = Y0 - 3; Y <= Y0 + 3; ++Y)
					if ((X + Y + E.Count + E.Pattern) & 1)
					{
						const FVector Spot(X * Tile, Y * Tile, 0);
						if (FMath::Max(FMath::Abs(Spot.X), FMath::Abs(Spot.Y)) < Game->GetArenaHalf())
							AddBlast(Spot, 195.f, E.Damage * 0.85f, 1.15f, true);
					}
			E.Lunge = 1.f;
		}
		E.StateTime = -0.7f;
		if (++E.Count >= 2 + Part) Go(E, Walk);
		break;

	case Hire:
		E.Charge = FMath::Min(1.f, E.StateTime / 0.7f);
		if (E.StateTime < 0.7f) break;
		if (Part > 0)
			BossHelpers(E, { TEXT("Bouncer"), TEXT("Skitter"), TEXT("Skitter"), TEXT("Bouncer"), TEXT("Skitter"), TEXT("Skitter") });
		else
			BossHelpers(E, { TEXT("Bouncer"), TEXT("Skitter"), TEXT("Skitter"), TEXT("Skitter") });
		Go(E, Walk);
		break;

	case Vanish: // gone in a puff of smoke, back somewhere else with a parting gift where it stood
		E.Charge = FMath::Min(1.f, E.StateTime / 0.6f);
		if (E.StateTime < 0.6f) break;
		{
			const float Wall = Game->GetArenaHalf() - RadiusOf(E) - 40.f;
			const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0);
			AddBlast(E.Pos, D.BlastRadius * 1.2f, E.Damage * 0.9f, 0.9f, true);
			Puff(EnemyCenter(E), 14, 420.f, 170.f);
			FVector Best = E.Pos;
			float Far = 0.f;
			for (int32 i = 0; i < 8; ++i)
			{
				FVector Spot = Me + Turned(FMath::FRandRange(0.f, 360.f)) * 850.f;
				Spot.X = FMath::Clamp(Spot.X, -Wall, Wall);
				Spot.Y = FMath::Clamp(Spot.Y, -Wall, Wall);
				if (FVector::Dist2D(Spot, Me) > Far)
				{
					Far = FVector::Dist2D(Spot, Me);
					Best = Spot;
				}
			}
			E.Pos = Best;
			E.AttackCooldown = 0.6f;
			Puff(EnemyCenter(E), 14, 420.f, 170.f);
			Shockwave(E.Pos, 420.f, FLinearColor(0.2f, 1.f, 0.35f));
			AScrapAudio::PlayAt(this, "Dodge", E.Pos, 1.8f, 0.5f);
		}
		Go(E, Part > 0 && E.Pattern % 2 ? Coins : Walk);
		break;
	}
}
