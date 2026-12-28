#include "ScrapSwarm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "Scrapheart.h"

namespace
{
	constexpr int32 DataFloats = 4; // colour + glow
	constexpr float ShotRadius = 10.f;
	const FLinearColor BoltColor(1.f, 0.5f, 0.04f);
	const FVector Hidden(0, 0, -100000);
}

AScrapSwarm::AScrapSwarm()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the player has moved, so guns and body are drawn where the camera will be.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");

	const int32 Num = static_cast<int32>(EScrapShape::Count) * 2;
	Batches.SetNum(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Instances%d"), i));
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(i % 2 == 1);
		C->SetNumCustomDataFloats(DataFloats);
		Instances.Add(C);
	}
}

void AScrapSwarm::Clear()
{
	Enemies.Reset();
	Shots.Reset();
	Drops.Reset();
	Debris.Reset();
	Markers.Reset();
	Pops.Reset();
	bVacuum = false;
}

void AScrapSwarm::WarnThenSpawn(int32 Type, const FVector& Pos)
{
	FScrapMarker M;
	M.Pos = Pos;
	M.Type = Type;
	Markers.Add(M);
}

void AScrapSwarm::SpawnEnemy(int32 Type, const FVector& Pos, int32 Round)
{
	const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[Type];
	FScrapEnemy E;
	E.Uid = NextUid++;
	E.Type = Type;
	E.Pos = Pos;
	E.MaxHP = E.HP = D.HP + D.HPPerRound * (Round - 1);
	E.Damage = D.Damage + D.DamagePerRound * (Round - 1);
	E.Speed = D.Speed * FMath::FRandRange(0.9f, 1.1f);
	Enemies.Add(E);
	Burst(Pos + FVector(0, 0, 20), D.Color, 4, 260.f);
}

void AScrapSwarm::DestroyAllEnemies()
{
	Markers.Reset();
	Shots.Reset();
	for (int32 i = Enemies.Num() - 1; i >= 0; --i) KillEnemy(i, false);
}

void AScrapSwarm::Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& W, float RangeScale)
{
	AScrapGameMode* GM = Game.Get();
	if (!GM) return;
	UScrapRun* Run = GM->GetRun();
	for (int32 i = 0; i < W.Pellets; ++i)
	{
		FScrapShot S;
		S.Pos = Pos;
		S.Vel = FMath::VRandCone(Dir, FMath::DegreesToRadians(W.SpreadDegrees)) * W.ProjectileSpeed;
		S.Life = W.Range * Run->GetRangeMultiplier() * RangeScale / W.ProjectileSpeed;
		S.bCrit = Run->Rng.FRand() * 100.f < W.CritChance + Run->GetStat(EScrapStat::CritChance);
		S.Damage = FMath::Max(1.f, FMath::RoundToFloat(W.Damage * Run->GetDamageMultiplier() * (S.bCrit ? W.CritMultiplier : 1.f)));
		S.Knockback = W.Knockback;
		S.PierceLeft = W.Pierce;
		S.Color = W.Color;
		Shots.Add(S);
	}
}

void AScrapSwarm::Burst(const FVector& Pos, const FLinearColor& Color, int32 Count, float Force, float Glow)
{
	for (int32 i = 0; i < Count && Debris.Num() < 350; ++i)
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
		Debris.Add(D);
	}
}

void AScrapSwarm::Pop(const FVector& Pos, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (Pops.Num() > 60) Pops.RemoveAt(0);
	FScrapPop P;
	P.Pos = Pos + FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), 0);
	P.Text = Text;
	P.Color = Color;
	P.Scale = Scale;
	Pops.Add(P);
}

int32 AScrapSwarm::TakeLeftoverBolts()
{
	int32 Sum = 0;
	for (const FScrapDrop& D : Drops) Sum += D.Value;
	Drops.Reset();
	return Sum;
}

FVector AScrapSwarm::EnemyCenter(const FScrapEnemy& E) const
{
	return E.Pos + FVector(0, 0, UScrapBalance::Get().Enemies[E.Type].Height * 0.5f);
}

const FScrapEnemy* AScrapSwarm::FindNearest(const FVector& From, float Range) const
{
	const FScrapEnemy* Best = nullptr;
	float BestSq = FMath::Square(Range);
	for (const FScrapEnemy& E : Enemies)
	{
		const float Sq = FVector::DistSquared2D(From, E.Pos);
		if (Sq < BestSq) { BestSq = Sq; Best = &E; }
	}
	return Best;
}

float AScrapSwarm::RayToEnemy(const FVector& Origin, const FVector& Dir, float MaxDist, bool& bHit) const
{
	bHit = false;
	float Best = MaxDist;
	for (const FScrapEnemy& E : Enemies)
	{
		const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[E.Type];
		const float Half = FMath::Max(1.f, D.Height * 0.5f - D.Radius);
		const FVector C = EnemyCenter(E);
		FVector OnRay, OnBody;
		FMath::SegmentDistToSegmentSafe(Origin, Origin + Dir * MaxDist, C - FVector(0, 0, Half), C + FVector(0, 0, Half), OnRay, OnBody);
		if (FVector::DistSquared(OnRay, OnBody) < FMath::Square(D.Radius + ShotRadius))
		{
			const float Dist = FVector::Dist(Origin, OnRay);
			if (Dist < Best) { Best = Dist; bHit = true; }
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

	const int32 Round = Game->GetRound();
	for (int32 i = Markers.Num() - 1; i >= 0; --i)
	{
		Markers[i].Age += Dt;
		if (Markers[i].Age >= UScrapBalance::Get().SpawnWarningSeconds)
		{
			const FScrapMarker M = Markers[i];
			Markers.RemoveAtSwap(i);
			SpawnEnemy(M.Type, M.Pos, Round);
		}
	}

	if (Game->GetPhase() == EScrapPhase::Combat) TickEnemies(Dt);
	TickShots(Dt);
	TickDrops(Dt);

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

	DrawEnemies();
	Player->DrawSelf(*this);
	FlushBatches();
}

void AScrapSwarm::TickEnemies(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FVector PlayerPos = Player->GetActorLocation();
	const float PlayerFeet = PlayerPos.Z - Player->GetHalfHeight();
	const float Limit = B.ArenaHalfSize - 40.f;

	for (FScrapEnemy& E : Enemies)
	{
		const FScrapEnemyDef& D = B.Enemies[E.Type];
		E.Age += Dt;
		E.Flash = FMath::Max(0.f, E.Flash - Dt * 7.f);
		E.Lunge = FMath::Max(0.f, E.Lunge - Dt * 4.f);
		E.AttackCooldown -= Dt;

		const FVector To = (PlayerPos - E.Pos) * FVector(1, 1, 0);
		const float Dist = To.Size();
		const FVector Dir = Dist > 1.f ? To / Dist : FVector::ForwardVector;
		const float Reach = D.Radius + Player->GetRadius();
		E.Vel = Dist > Reach * 0.9f ? Dir * E.Speed : FVector::ZeroVector;
		E.Knock *= FMath::Exp(-7.f * Dt);
		E.Pos += (E.Vel + E.Knock) * Dt;
		E.Yaw = FMath::FixedTurn(E.Yaw, Dir.Rotation().Yaw, 540.f * Dt);

		if (Dist < Reach + 12.f && PlayerFeet < E.Pos.Z + D.Height && E.AttackCooldown <= 0.f)
		{
			E.AttackCooldown = B.EnemyAttackCooldown;
			E.Lunge = 1.f;
			Game->HitPlayer(E.Damage, E.Pos);
			if (Game->GetPhase() != EScrapPhase::Combat) return;
		}
	}

	// Keep the crowd from merging into one blob.
	for (int32 i = 0; i < Enemies.Num(); ++i)
	{
		for (int32 j = i + 1; j < Enemies.Num(); ++j)
		{
			const float Min = B.Enemies[Enemies[i].Type].Radius + B.Enemies[Enemies[j].Type].Radius;
			FVector Gap = Enemies[i].Pos - Enemies[j].Pos;
			Gap.Z = 0.f;
			const float Sq = Gap.SizeSquared();
			if (Sq >= Min * Min) continue;
			const float Len = FMath::Sqrt(Sq);
			const FVector Dir = Len > 0.1f ? Gap / Len : FVector(FMath::Cos(float(i)), FMath::Sin(float(i)), 0);
			const FVector Push = Dir * (Min - Len) * FMath::Min(0.5f, 8.f * Dt);
			Enemies[i].Pos += Push;
			Enemies[j].Pos -= Push;
		}
	}
	for (FScrapEnemy& E : Enemies)
	{
		E.Pos.X = FMath::Clamp(E.Pos.X, -Limit, Limit);
		E.Pos.Y = FMath::Clamp(E.Pos.Y, -Limit, Limit);
	}
}

void AScrapSwarm::TickShots(float Dt)
{
	const UScrapBalance& B = UScrapBalance::Get();
	for (int32 i = Shots.Num() - 1; i >= 0; --i)
	{
		FScrapShot& S = Shots[i];
		const FVector From = S.Pos;
		const FVector To = S.Pos + S.Vel * FMath::Min(Dt, S.Life);
		S.Life -= Dt;

		bool bGone = false;
		// Handle enemies in the order the shot meets them.
		TArray<TPair<float, uint32>, TInlineAllocator<8>> Met;
		for (const FScrapEnemy& E : Enemies)
		{
			if (S.AlreadyHit.Contains(E.Uid)) continue;
			const FScrapEnemyDef& D = B.Enemies[E.Type];
			const float Half = FMath::Max(1.f, D.Height * 0.5f - D.Radius);
			const FVector C = EnemyCenter(E);
			FVector P1, P2;
			FMath::SegmentDistToSegmentSafe(From, To, C - FVector(0, 0, Half), C + FVector(0, 0, Half), P1, P2);
			if (FVector::DistSquared(P1, P2) < FMath::Square(D.Radius + ShotRadius)) Met.Emplace(FVector::Dist(From, P1), E.Uid);
		}
		Met.Sort([](const TPair<float, uint32>& A, const TPair<float, uint32>& C) { return A.Key < C.Key; });
		for (const TPair<float, uint32>& M : Met)
		{
			const int32 Index = Enemies.IndexOfByPredicate([&M](const FScrapEnemy& E) { return E.Uid == M.Value; });
			if (Index == INDEX_NONE) continue;
			S.AlreadyHit.Add(M.Value);
			HurtEnemy(Index, S, From + S.Vel.GetSafeNormal() * M.Key);
			if (S.PierceLeft-- <= 0) { bGone = true; break; }
		}

		S.Pos = To;
		if (!bGone && (S.Pos.Z < 4.f || FMath::Max(FMath::Abs(S.Pos.X), FMath::Abs(S.Pos.Y)) > B.ArenaHalfSize))
		{
			Burst(FVector(S.Pos.X, S.Pos.Y, FMath::Max(8.0, S.Pos.Z)), S.Color, 2, 160.f, 4.f);
			bGone = true;
		}
		if (bGone || S.Life <= 0.f) Shots.RemoveAtSwap(i);
	}
}

void AScrapSwarm::HurtEnemy(int32 Index, const FScrapShot& Shot, const FVector& At)
{
	FScrapEnemy& E = Enemies[Index];
	const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[E.Type];
	UScrapRun* Run = Game->GetRun();
	Run->DamageDealt += FMath::Min(E.HP, Shot.Damage);
	Run->OnHitLanded();
	E.HP -= Shot.Damage;
	E.Flash = 1.f;
	E.Knock += Shot.Vel.GetSafeNormal2D() * Shot.Knockback * D.KnockbackTaken;
	Pop(EnemyCenter(E) + FVector(0, 0, D.Height * 0.6f), FString::FromInt(FMath::RoundToInt(Shot.Damage)),
		Shot.bCrit ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor::White, Shot.bCrit ? 1.5f : 1.f);
	Burst(At, Shot.Color, 3, 220.f, 2.f);
	Player->NotifyHitLanded(E.HP <= 0.f);
	if (E.HP <= 0.f)
	{
		++Run->Kills;
		KillEnemy(Index, true);
	}
}

void AScrapSwarm::KillEnemy(int32 Index, bool bDropBolts)
{
	const FScrapEnemy E = Enemies[Index];
	const FScrapEnemyDef& D = UScrapBalance::Get().Enemies[E.Type];
	Enemies.RemoveAtSwap(Index);
	Burst(EnemyCenter(E), D.Color, 9, 420.f);
	Burst(EnemyCenter(E), FLinearColor(1.f, 0.35f, 0.04f), 4, 320.f, 2.5f);
	if (!bDropBolts) return;
	for (int32 i = 0; i < D.Bolts; ++i)
	{
		FScrapDrop Drop;
		Drop.Pos = EnemyCenter(E);
		Drop.Vel = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), 380.f);
		Drops.Add(Drop);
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
			D.Pull = FMath::Min(D.Pull + 3600.f * Dt + 300.f * Dt, bVacuum ? 5200.f : 2200.f);
			const float Step = FMath::Max(D.Pull, 200.f) * Dt;
			if (Dist <= Step + 45.f)
			{
				Run->Bolts += D.Value;
				Run->BoltsEarned += D.Value;
				Drops.RemoveAtSwap(i);
				continue;
			}
			D.Pos += (Target - D.Pos) / Dist * Step;
			continue;
		}
		D.Vel.Z -= 1400.f * Dt;
		D.Pos += D.Vel * Dt;
		if (D.Pos.Z < 16.f) { D.Pos.Z = 16.f; D.Vel *= FVector(0.3f, 0.3f, -0.35f); }
	}
}

void AScrapSwarm::Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color,
	float Glow, const FRotator& Rot, bool bShadow)
{
	FBatch& Batch = Batches[BatchIndex(Shape, bShadow)];
	// The engine's basic shapes are 100 units across.
	Batch.Transforms.Add(FTransform(Rot, Offset, Size / 100.f) * Base);
	Batch.Data.Append({ Color.R, Color.G, Color.B, Glow });
}

void AScrapSwarm::DrawGun(const FTransform& Base, const FLinearColor& Color, float Recoil, bool bShadow)
{
	const FLinearColor Dark(0.05f, 0.055f, 0.07f), Steel(0.3f, 0.32f, 0.36f);
	const float Back = -9.f * Recoil;
	Draw(EScrapShape::Cube, Base, FVector(Back, 0, 0), FVector(30, 9, 12), Steel, 0, FRotator::ZeroRotator, bShadow);
	Draw(EScrapShape::Cube, Base, FVector(Back + 4, 0, 7), FVector(18, 5, 4), Color, 0.15f, FRotator::ZeroRotator, bShadow);
	Draw(EScrapShape::Cylinder, Base, FVector(Back + 24, 0, 1), FVector(6, 6, 24), Dark, 0, FRotator(90, 0, 0), bShadow);
	Draw(EScrapShape::Cube, Base, FVector(Back - 8, 0, -11), FVector(7, 6, 14), Dark, 0, FRotator(15, 0, 0), bShadow);
	if (Recoil > 0.75f) Draw(EScrapShape::Sphere, Base, FVector(44, 0, 1), FVector(16, 11, 11), FLinearColor(1.f, 0.42f, 0.08f), 5.f, FRotator::ZeroRotator, false);
}

void AScrapSwarm::DrawEnemies()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FLinearColor Dark(0.03f, 0.03f, 0.04f), Eye(1.f, 0.75f, 0.1f);
	for (const FScrapEnemy& E : Enemies)
	{
		const FScrapEnemyDef& D = B.Enemies[E.Type];
		const float Grow = FMath::Min(1.f, 0.3f + E.Age * 4.f);
		const float Step = E.Age * 13.f + E.Uid;
		const float Bob = FMath::Abs(FMath::Sin(Step)) * 7.f;
		const FTransform Base(FRotator(-14.f * E.Lunge, E.Yaw, FMath::Sin(Step) * 5.f), E.Pos + FVector(0, 0, Bob), FVector(Grow));
		const FLinearColor Body = FMath::Lerp(D.Color, FLinearColor::White, E.Flash);
		const float Glow = E.Flash * 2.5f;
		const float R = D.Radius, H = D.Height;
		Draw(EScrapShape::Cube, Base, FVector(0, 0, H * 0.52f), FVector(R * 1.7f, R * 1.9f, H * 0.5f), Body, Glow);
		Draw(EScrapShape::Cube, Base, FVector(-R * 0.2f, 0, H * 0.86f), FVector(R * 1.1f, R * 1.3f, H * 0.2f), Body * 0.7f, Glow);
		Draw(EScrapShape::Cube, Base, FVector(R * 0.86f, 0, H * 0.34f), FVector(R * 0.35f, R * 1.4f, H * 0.12f), Dark);
		for (const float Side : { -1.f, 1.f })
		{
			Draw(EScrapShape::Sphere, Base, FVector(R * 0.85f, Side * R * 0.42f, H * 0.62f), FVector(R * 0.42f), Eye, 1.8f);
			Draw(EScrapShape::Cube, Base, FVector(R * 0.4f + FMath::Sin(Step) * 12.f * Side, Side * R, H * 0.16f), FVector(R * 0.4f, R * 0.35f, H * 0.32f), Dark);
			Draw(EScrapShape::Cube, Base, FVector(-R * 0.5f - FMath::Sin(Step) * 12.f * Side, Side * R, H * 0.16f), FVector(R * 0.4f, R * 0.35f, H * 0.32f), Dark);
			// Pincers reach out when it bites.
			Draw(EScrapShape::Cone, Base, FVector(R * (1.15f + 0.5f * E.Lunge), Side * R * 0.75f, H * 0.4f), FVector(R * 0.4f, R * 0.4f, R * 0.9f), FLinearColor(0.35f, 0.33f, 0.32f), 0.f, FRotator(-90, 0, 0));
		}
	}

	for (const FScrapShot& S : Shots)
	{
		const FTransform Base(S.Vel.Rotation(), S.Pos);
		const float W = S.bCrit ? 13.f : 8.f;
		Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(62, W, W), S.Color, 3.5f, FRotator::ZeroRotator, false);
	}
	for (const FScrapDrop& D : Drops)
	{
		const FTransform Base(FRotator(0, D.Age * 160.f, 0), D.Pos + FVector(0, 0, FMath::Sin(D.Age * 4.f) * 4.f + 4.f));
		Draw(EScrapShape::Cylinder, Base, FVector(0, 0, 8), FVector(26, 26, 9), BoltColor, 0.35f, FRotator::ZeroRotator, false);
		Draw(EScrapShape::Cylinder, Base, FVector(0, 0, -6), FVector(11, 11, 24), BoltColor * 0.7f, 0.25f, FRotator::ZeroRotator, false);
	}
	for (const FScrapDebris& D : Debris)
	{
		Draw(EScrapShape::Cube, FTransform(D.Rot, D.Pos), FVector::ZeroVector, FVector(D.Size * FMath::Min(1.f, D.Life * 4.f)), D.Color, D.Glow, FRotator::ZeroRotator, false);
	}
	for (const FScrapMarker& M : Markers)
	{
		const float A = M.Age / FMath::Max(0.05f, B.SpawnWarningSeconds);
		const FTransform Base(FRotator(0, 45.f + A * 90.f, 0), M.Pos + FVector(0, 0, 3));
		const float Blink = 2.f + 3.f * FMath::Abs(FMath::Sin(A * 12.f));
		const float Len = FMath::Lerp(50.f, 130.f, A);
		Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(Len, 16, 4), FLinearColor(1.f, 0.05f, 0.03f), Blink, FRotator::ZeroRotator, false);
		Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(16, Len, 4), FLinearColor(1.f, 0.05f, 0.03f), Blink, FRotator::ZeroRotator, false);
	}
}

void AScrapSwarm::FlushBatches()
{
	static const TCHAR* Paths[] = {
		TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Sphere.Sphere"),
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/Cone.Cone") };

	for (int32 i = 0; i < Batches.Num(); ++i)
	{
		UInstancedStaticMeshComponent* C = Instances[i];
		FBatch& Batch = Batches[i];
		if (!C->GetStaticMesh())
		{
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Paths[i / 2]));
			C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ScrapInstanced.M_ScrapInstanced")));
		}
		// The instance count only grows. Spares are parked at zero size, which avoids rebuilding every frame.
		const int32 Needed = Batch.Transforms.Num();
		if (C->GetInstanceCount() < Needed)
		{
			TArray<FTransform> Extra;
			Extra.Init(FTransform(FQuat::Identity, Hidden, FVector::ZeroVector), FMath::Max(64, Needed - C->GetInstanceCount()));
			C->AddInstances(Extra, false, true, false);
		}
		const int32 Count = C->GetInstanceCount();
		while (Batch.Transforms.Num() < Count) Batch.Transforms.Add(FTransform(FQuat::Identity, Hidden, FVector::ZeroVector));
		if (Count > 0)
		{
			for (int32 k = 0; k < Needed; ++k) C->SetCustomData(k, MakeArrayView(&Batch.Data[k * DataFloats], DataFloats), false);
			C->BatchUpdateInstancesTransforms(0, Batch.Transforms, true, true, true);
		}
		Batch.Transforms.Reset();
		Batch.Data.Reset();
	}
}
