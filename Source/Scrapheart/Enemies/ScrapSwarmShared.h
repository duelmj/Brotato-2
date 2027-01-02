#pragma once

#include "CoreMinimal.h"

/** Colors and limits that several ScrapSwarm files use. Only include it there. */
namespace ScrapSwarmShared
{
	constexpr int32 MaxEnemies = 160;
	constexpr int32 MaxDrops = 220;
	constexpr float ChainRange = 420.f;
	const FLinearColor FireColor(1.f, 0.35f, 0.04f);

	const FLinearColor Dark(0.03f, 0.03f, 0.04f);
	const FLinearColor Eye(1.f, 0.72f, 0.1f);
	const FLinearColor Danger(1.f, 0.05f, 0.03f);
	const FLinearColor Mend(0.15f, 1.f, 0.3f);
	const FLinearColor Hot(1.f, 0.35f, 0.05f);
	const FLinearColor ElitePink(1.f, 0.1f, 0.7f);
	const FVector Hidden(0, 0, -100000);
	const FRotator NoTurn = FRotator::ZeroRotator;

	/** Shortest distance between a moving point and an upright body. */
	inline bool SweepBody(const FVector& From, const FVector& To, const FVector& Center, float Radius, float Height, float ShotRadius, FVector& OutAt)
	{
		const FVector Half(0, 0, FMath::Max(1.f, Height * 0.5f - Radius));
		FVector OnBody;
		FMath::SegmentDistToSegmentSafe(From, To, Center - Half, Center + Half, OutAt, OnBody);
		return FVector::DistSquared(OutAt, OnBody) < FMath::Square(Radius + ShotRadius);
	}
}

using namespace ScrapSwarmShared;
