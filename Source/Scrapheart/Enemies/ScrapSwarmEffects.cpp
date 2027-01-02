// Short-lived effects that change nothing in the fight: scraps, smoke, rings and floating text.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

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

void AScrapSwarm::TickEffects(float Dt)
{
	for (int32 i = Debris.Num() - 1; i >= 0; --i)
	{
		FScrapDebris& D = Debris[i];
		D.Life -= Dt;
		if (D.Life <= 0.f)
		{
			Debris.RemoveAtSwap(i);
			continue;
		}
		D.Vel.Z -= 1500.f * Dt;
		D.Pos += D.Vel * Dt;
		D.Rot += D.Spin * Dt;
		if (D.Pos.Z < D.Size * 0.5f)
		{
			D.Pos.Z = D.Size * 0.5f;
			D.Vel *= FVector(0.6f, 0.6f, -0.4f);
		}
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
		if ((P.Age += Dt) >= P.Life)
		{
			Puffs.RemoveAtSwap(i);
			continue;
		}
		P.Vel *= FMath::Exp(-2.5f * Dt);
		P.Pos += P.Vel * Dt;
	}
	BoltStreakTime -= Dt;
	for (int32 i = Slashes.Num() - 1; i >= 0; --i)
		if ((Slashes[i].Age += Dt) > 0.2f) Slashes.RemoveAtSwap(i);
	for (int32 i = Puddles.Num() - 1; i >= 0; --i)
		if ((Puddles[i].Age += Dt) > Puddles[i].Seconds) Puddles.RemoveAt(i);
	for (int32 i = Mushrooms.Num() - 1; i >= 0; --i)
		if ((Mushrooms[i].Age += Dt) > 3.2f) Mushrooms.RemoveAt(i);
	for (int32 i = Waves.Num() - 1; i >= 0; --i)
		if ((Waves[i].Age += Dt) > 0.35f) Waves.RemoveAtSwap(i);
	for (int32 i = Scorches.Num() - 1; i >= 0; --i)
		if ((Scorches[i].Age += Dt) > ScorchSeconds) Scorches.RemoveAt(i);
	for (int32 i = Flashes.Num() - 1; i >= 0; --i)
		if ((Flashes[i].Age += Dt) > 0.28f) Flashes.RemoveAtSwap(i);
	for (int32 i = Beams.Num() - 1; i >= 0; --i)
		if ((Beams[i].Age += Dt) > 0.12f) Beams.RemoveAtSwap(i);
}
