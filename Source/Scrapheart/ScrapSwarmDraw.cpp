#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ScrapBalance.h"
#include "ScrapSwarm.h"
#include "UI/ScrapStyle.h"

namespace
{
	constexpr int32 DataFloats = 4;
	const FLinearColor BoltColor(1.f, 0.5f, 0.04f);
	const FLinearColor Dark(0.03f, 0.03f, 0.04f);
	const FLinearColor Steel(0.3f, 0.32f, 0.36f);
	const FLinearColor Bone(0.35f, 0.33f, 0.32f);
	const FLinearColor Eye(1.f, 0.75f, 0.1f);
	const FLinearColor Danger(1.f, 0.05f, 0.03f);
	const FLinearColor Mend(0.15f, 1.f, 0.3f);
	const FVector Hidden(0, 0, -100000);

	/** Draws parts of one machine, tinting all of them when it is hit. */
	struct FPen
	{
		AScrapSwarm& Swarm;
		const FTransform& Base;
		FLinearColor Tint;
		float TintAmount;

		void Part(EScrapShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Color, float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator) const
		{
			Swarm.Draw(Shape, Base, At, Size, FMath::Lerp(Color, Tint, TintAmount), FMath::Max(Glow, TintAmount * 1.2f), Rot);
		}
		void Cube(const FVector& At, const FVector& Size, const FLinearColor& C, float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator) const { Part(EScrapShape::Cube, At, Size, C, Glow, Rot); }
		void Ball(const FVector& At, const FVector& Size, const FLinearColor& C, float Glow = 0.f) const { Part(EScrapShape::Sphere, At, Size, C, Glow); }
		void Tube(const FVector& At, const FVector& Size, const FLinearColor& C, float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator) const { Part(EScrapShape::Cylinder, At, Size, C, Glow, Rot); }
		void Spike(const FVector& At, const FVector& Size, const FLinearColor& C, float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator) const { Part(EScrapShape::Cone, At, Size, C, Glow, Rot); }
	};
}

void AScrapSwarm::Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color,
	float Glow, const FRotator& Rot, bool bShadow)
{
	FBatch& Batch = Batches[BatchIndex(Shape, bShadow)];
	// The engine's basic shapes are 100 units across.
	Batch.Transforms.Add(FTransform(Rot, Offset, Size / 100.f) * Base);
	Batch.Data.Append({ Color.R, Color.G, Color.B, Glow });
}

void AScrapSwarm::DrawGun(const FTransform& Base, const FScrapWeaponDef& W, int32 Tier, float Recoil, bool bShadow)
{
	const float X = -9.f * Recoil;
	const FRotator Along(90, 0, 0), None = FRotator::ZeroRotator;
	auto Cube = [&](const FVector& At, const FVector& Size, const FLinearColor& C, float Glow = 0.f, const FRotator& R = FRotator::ZeroRotator) { Draw(EScrapShape::Cube, Base, At + FVector(X, 0, 0), Size, C, Glow, R, bShadow); };
	auto Tube = [&](const FVector& At, float Width, float Length, const FLinearColor& C, float Glow = 0.f) { Draw(EScrapShape::Cylinder, Base, At + FVector(X, 0, 0), FVector(Width, Width, Length), C, Glow, Along, bShadow); };
	float Muzzle = 40.f;

	if (W.Shape != EScrapGunShape::Fist) Cube(FVector(-8, 0, -11), FVector(7, 6, 14), Dark, 0, FRotator(15, 0, 0));
	switch (W.Shape)
	{
	case EScrapGunShape::Smg:
		Cube(FVector(0, 0, 0), FVector(26, 10, 14), W.Color * 0.6f);
		Cube(FVector(6, 0, -13), FVector(7, 7, 20), Steel, 0, FRotator(-12, 0, 0));
		Tube(FVector(20, 0, 2), 5, 16, Dark);
		Muzzle = 30.f;
		break;
	case EScrapGunShape::Shotgun:
		Cube(FVector(-4, 0, 0), FVector(24, 12, 12), FLinearColor(0.25f, 0.1f, 0.04f));
		Tube(FVector(24, 4.5f, 2), 9, 36, Steel);
		Tube(FVector(24, -4.5f, 2), 9, 36, Steel);
		Cube(FVector(20, 0, -5), FVector(16, 13, 6), W.Color);
		break;
	case EScrapGunShape::Sniper:
		Cube(FVector(-2, 0, 0), FVector(34, 8, 10), Steel);
		Tube(FVector(38, 0, 2), 5, 48, Dark);
		Cube(FVector(20, 0, 6), FVector(50, 3, 3), W.Color, 1.2f);
		Tube(FVector(0, 0, 12), 7, 18, Dark);
		Muzzle = 62.f;
		break;
	case EScrapGunShape::Launcher:
		Draw(EScrapShape::Sphere, Base, FVector(X, 0, 2), FVector(30, 26, 26), W.Color * 0.7f, 0, None, bShadow);
		Tube(FVector(22, 0, 2), 17, 24, Steel);
		Cube(FVector(-2, 0, 18), FVector(12, 4, 6), Dark);
		break;
	case EScrapGunShape::Welder:
		Cube(FVector(0, 0, 0), FVector(26, 11, 13), FLinearColor(0.12f, 0.13f, 0.2f));
		Tube(FVector(18, 0, 1), 9, 12, Steel);
		Draw(EScrapShape::Sphere, Base, FVector(X + 28, 0, 1), FVector(11), W.Color, 3.f + 4.f * Recoil, None, false);
		Tube(FVector(-2, 0, 10), 8, 20, W.Color, 0.6f);
		Muzzle = 34.f;
		break;
	case EScrapGunShape::Saw:
		Cube(FVector(-4, 0, -2), FVector(28, 9, 10), FLinearColor(0.6f, 0.35f, 0.03f));
		Draw(EScrapShape::Cylinder, Base, FVector(X + 18, 0, 5), FVector(30, 30, 3), W.Color, 0.1f, None, bShadow);
		Draw(EScrapShape::Cube, Base, FVector(X + 18, 0, 5), FVector(26, 26, 2.5f), Steel, 0, FRotator(0, GetWorld()->GetTimeSeconds() * 900.f, 0), bShadow);
		break;
	case EScrapGunShape::Flame:
		Cube(FVector(0, 0, 0), FVector(26, 9, 10), Steel);
		Tube(FVector(-4, 0, -9), 13, 24, W.Color * 0.8f);
		Tube(FVector(22, 0, 2), 11, 18, Dark);
		Draw(EScrapShape::Sphere, Base, FVector(X + 33, 0, 2), FVector(7), W.Color, 4.f, None, false);
		break;
	case EScrapGunShape::Fist:
	{
		// The whole fist flies out and comes back.
		const float Out = 34.f * Recoil;
		Draw(EScrapShape::Cylinder, Base, FVector(-6 + Out * 0.5f, 0, 0), FVector(12, 12, 24 + Out), Steel, 0, Along, bShadow);
		Draw(EScrapShape::Cube, Base, FVector(16 + Out, 0, 0), FVector(22, 26, 24), W.Color, 0.1f, None, bShadow);
		for (int32 i = 0; i < 3; ++i) Draw(EScrapShape::Cube, Base, FVector(29 + Out, -8.f + 8.f * i, 4), FVector(7, 6, 12), Dark, 0, None, bShadow);
		break;
	}
	case EScrapGunShape::Needle:
		Cube(FVector(0, 0, 0), FVector(24, 13, 10), FLinearColor(0.15f, 0.07f, 0.2f));
		for (int32 i = 0; i < 3; ++i) Tube(FVector(20, -5.f + 5.f * i, 2), 3, 20, W.Color, 0.8f);
		Muzzle = 32.f;
		break;
	default:
		Cube(FVector::ZeroVector, FVector(30, 9, 12), Steel);
		Tube(FVector(24, 0, 1), 6, 24, Dark);
		Cube(FVector(4, 0, 8), FVector(18, 5, 4), W.Color, 0.15f);
		break;
	}
	// A coloured band shows the tier.
	if (Tier > 1) Cube(FVector(-2, 0, 9), FVector(16, 4, 3), ScrapStyle::Tier(Tier), 0.35f);
	if (Recoil > 0.75f && W.Shape != EScrapGunShape::Fist && W.Shape != EScrapGunShape::Saw)
		Draw(EScrapShape::Sphere, Base, FVector(Muzzle + 4, 0, 1), FVector(16, 11, 11), W.Shape == EScrapGunShape::Rifle ? FLinearColor(1.f, 0.42f, 0.08f) : W.Color, 5.f, None, false);
}

void AScrapSwarm::DrawBoss(const FScrapEnemy& E, const FTransform& Base)
{
	const FScrapEnemyDef& D = DefOf(E);
	const float R = D.Radius, H = D.Height;
	const bool bAngry = E.HP < E.MaxHP * 0.5f;
	const FPen P{ *this, Base, FLinearColor::White, E.Flash * 0.12f };
	const FLinearColor Core = bAngry ? Danger : FLinearColor(1.f, 0.4f, 0.03f);
	const float Heat = 2.f + 5.f * E.Charge;
	const float Step = E.Vel.IsNearlyZero() ? 0.f : FMath::Sin(E.Age * 6.f);
	const float Press = E.State == 1 ? E.Charge * 70.f : 0.f; // lifts the press before a slam

	for (const float S : { -1.f, 1.f })
	{
		P.Cube(FVector(Step * 26 * S, S * R * 0.85f, 45), FVector(R * 1.7f, R * 0.5f, 90), Dark);
		for (int32 i = -1; i <= 1; ++i) P.Tube(FVector(i * R * 0.5f + Step * 26 * S, S * R * 0.85f, 42), FVector(62, 62, R * 0.56f), Steel, 0, FRotator(0, 0, 90));
		// Hydraulic arms with crusher blocks.
		P.Tube(FVector(R * 0.2f, S * R * 1.15f, H * 0.62f), FVector(50, 50, R * 0.7f), Steel, 0, FRotator(0, 0, 90));
		P.Cube(FVector(R * 0.55f + 60 * E.Lunge, S * R * 1.35f, H * 0.42f + Press), FVector(R * 0.9f, 75, 95), D.Color * 0.7f);
		P.Cube(FVector(R * 1.0f + 60 * E.Lunge, S * R * 1.35f, H * 0.42f + Press), FVector(28, 100, 125), Steel);
		P.Ball(FVector(R * 0.93f, S * R * 0.36f, H * 0.83f), FVector(48), Core, Heat);
		P.Tube(FVector(-R * 0.7f, S * R * 0.5f, H * 1.02f), FVector(46, 46, 130), Dark);
		P.Ball(FVector(-R * 0.7f, S * R * 0.5f, H * 1.18f), FVector(40), Core, 1.5f + Heat * 0.4f);
	}
	P.Cube(FVector(0, 0, H * 0.42f), FVector(R * 1.7f, R * 1.7f, H * 0.5f), D.Color);
	for (int32 i = 0; i < 4; ++i) P.Cube(FVector(R * 0.87f, -R * 0.6f + R * 0.4f * i, H * 0.6f), FVector(10, R * 0.2f, 40), i % 2 ? Dark : FLinearColor(0.9f, 0.55f, 0.02f), 0, FRotator(0, 0, 30));
	// The mouth: two jaws with a furnace behind them.
	P.Cube(FVector(R * 0.8f, 0, H * 0.36f), FVector(40, R * 1.2f, H * 0.2f), Core, Heat * 0.6f);
	P.Cube(FVector(R * 0.95f, 0, H * 0.47f + Press * 0.4f), FVector(60, R * 1.35f, 34), Steel);
	P.Cube(FVector(R * 0.95f, 0, H * 0.24f), FVector(60, R * 1.35f, 34), Steel);
	for (int32 i = 0; i < 5; ++i)
	{
		const float Y = -R * 0.5f + R * 0.25f * i;
		P.Spike(FVector(R * 1.0f, Y, H * 0.42f + Press * 0.4f), FVector(34, 34, 44), Bone, 0, FRotator(180, 0, 0));
		P.Spike(FVector(R * 1.0f, Y, H * 0.3f), FVector(34, 34, 40), Bone);
	}
	P.Cube(FVector(0, 0, H * 0.8f), FVector(R * 1.4f, R * 1.35f, H * 0.24f), D.Color * 0.8f);
	P.Cube(FVector(R * 0.72f, 0, H * 0.91f), FVector(30, R * 1.2f, 18), Dark);
}

void AScrapSwarm::DrawEnemy(const FScrapEnemy& E)
{
	const FScrapEnemyDef& D = DefOf(E);
	const float Grow = FMath::Min(1.f, 0.3f + E.Age * 4.f) * E.Scale;
	const float Pace = E.Age * (4.f + E.Speed * 0.027f) + E.Uid;
	const float Moving = E.Vel.IsNearlyZero(30.f) ? 0.f : 1.f;
	const float Bob = D.Hover > 0.f ? 0.f : FMath::Abs(FMath::Sin(Pace)) * 7.f * Moving;
	// Machines tremble while winding up, which reads well from both cameras.
	const FVector Shake = E.Charge > 0.f && D.Brain != EScrapBrain::Boss ? FMath::VRand() * 4.f * E.Charge : FVector::ZeroVector;
	const FTransform Base(FRotator(-14.f * E.Lunge, E.Yaw, FMath::Sin(Pace) * 5.f * Moving), E.Pos + FVector(0, 0, Bob) + Shake, FVector(Grow));
	if (D.Look == EScrapLook::Boss) { DrawBoss(E, FTransform(FRotator(0, E.Yaw, 0), E.Pos)); return; }

	const bool bHeal = E.HealFlash > E.Flash;
	const FPen P{ *this, Base, bHeal ? Mend : FLinearColor::White, E.HealFlash > E.Flash ? E.HealFlash * 0.7f : E.Flash * 0.65f };
	const FLinearColor C = E.bElite ? FMath::Lerp(D.Color, FLinearColor(0.5f, 0.02f, 0.4f), 0.55f) : D.Color;
	const FLinearColor Look = E.bElite ? FLinearColor(1.f, 0.1f, 0.7f) : Eye;
	const float R = D.Radius, H = D.Height, W = E.Charge;
	const float Swing = FMath::Sin(Pace) * 12.f * Moving;

	auto Legs = [&](float Wide, float Thick, float Tall)
	{
		for (const float S : { -1.f, 1.f })
		{
			P.Cube(FVector(R * 0.45f + Swing * S, S * Wide, Tall * 0.5f), FVector(Thick, Thick, Tall), Dark);
			P.Cube(FVector(-R * 0.45f - Swing * S, S * Wide, Tall * 0.5f), FVector(Thick, Thick, Tall), Dark);
		}
	};
	auto Eyes = [&](float X, float Y, float Z, float Size) { for (const float S : { -1.f, 1.f }) P.Ball(FVector(X, S * Y, Z), FVector(Size), Look, 1.8f + 4.f * W); };

	switch (D.Look)
	{
	case EScrapLook::Mite:
		P.Ball(FVector(0, 0, H * 0.5f), FVector(R * 2.2f, R * 1.7f, H * 0.7f), C);
		P.Spike(FVector(R * 1.2f, 0, H * 0.45f), FVector(R * 0.7f, R * 0.7f, R * 1.2f), Steel, 0, FRotator(-90, 0, 0));
		Eyes(R * 0.8f, R * 0.4f, H * 0.72f, R * 0.4f);
		Legs(R * 0.85f, R * 0.25f, H * 0.4f);
		break;
	case EScrapLook::Brute:
		P.Cube(FVector(0, 0, H * 0.52f), FVector(R * 1.5f, R * 1.9f, H * 0.55f), C);
		P.Cube(FVector(R * 0.3f, 0, H * 0.87f), FVector(R * 0.8f, R * 0.9f, H * 0.2f), C * 0.7f);
		P.Cube(FVector(R * 0.78f, 0, H * 0.55f), FVector(12, R * 1.5f, H * 0.4f), Steel);
		for (const float S : { -1.f, 1.f })
		{
			P.Cube(FVector(R * 0.3f - Swing * S, S * R * 1.15f, H * 0.42f), FVector(R * 0.6f, R * 0.45f, H * 0.55f), Steel);
			P.Cube(FVector(-Swing * S, S * R * 0.5f, H * 0.13f), FVector(R * 0.8f, R * 0.6f, H * 0.26f), Dark);
		}
		Eyes(R * 0.7f, R * 0.22f, H * 0.89f, R * 0.18f);
		break;
	case EScrapLook::Turret:
		P.Tube(FVector(0, 0, H * 0.35f), FVector(R * 1.7f, R * 1.7f, H * 0.3f), C);
		P.Ball(FVector(0, 0, H * 0.68f), FVector(R * 1.4f, R * 1.4f, H * 0.5f), C * 0.8f);
		P.Tube(FVector(R * 0.95f, 0, H * 0.7f), FVector(R * 0.5f, R * 0.5f, R * 1.1f), Dark, 0, FRotator(90, 0, 0));
		P.Ball(FVector(R * 1.5f, 0, H * 0.7f), FVector(R * (0.35f + 0.4f * W)), FLinearColor(0.4f, 1.f, 0.15f), 1.f + 5.f * W);
		Eyes(R * 0.5f, R * 0.42f, H * 0.88f, R * 0.28f);
		Legs(R * 0.8f, R * 0.35f, H * 0.26f);
		break;
	case EScrapLook::Ram:
		P.Cube(FVector(-R * 0.1f, 0, H * 0.5f), FVector(R * 1.8f, R * 1.4f, H * 0.5f), C);
		P.Cube(FVector(-R * 0.4f, 0, H * 0.82f), FVector(R * 0.8f, R * 1.0f, H * 0.2f), Dark);
		P.Spike(FVector(R * 1.35f, 0, H * 0.45f), FVector(H * 0.62f, H * 0.62f, R * 1.2f), Steel, 2.f * W, FRotator(-90, 0, 0));
		for (const float S : { -1.f, 1.f })
		{
			P.Tube(FVector(R * 0.4f, S * R * 0.8f, H * 0.24f), FVector(H * 0.46f, H * 0.46f, R * 0.35f), Dark, 0, FRotator(0, 0, 90));
			P.Tube(FVector(-R * 0.6f, S * R * 0.8f, H * 0.24f), FVector(H * 0.46f, H * 0.46f, R * 0.35f), Dark, 0, FRotator(0, 0, 90));
			P.Ball(FVector(-R * 1.1f, S * R * 0.4f, H * 0.5f), FVector(R * 0.35f), FLinearColor(1.f, 0.35f, 0.04f), 0.5f + 6.f * FMath::Max(W, E.State == 2 ? 1.f : 0.f));
		}
		Eyes(R * 0.72f, R * 0.45f, H * 0.72f, R * 0.25f);
		break;
	case EScrapLook::Bomb:
	{
		const float Beat = 0.5f + 0.5f * FMath::Sin(E.Age * (6.f + 34.f * W));
		P.Ball(FVector(0, 0, H * 0.55f), FVector(R * 1.9f * (1.f + 0.3f * W)), FMath::Lerp(C, Danger, W));
		P.Cube(FVector(0, 0, H * 0.55f), FVector(R * 2.0f, R * 0.5f, R * 0.5f), Danger, 0.5f + 2.f * W);
		P.Tube(FVector(0, 0, H * 1.05f), FVector(8, 8, 26), Dark);
		P.Ball(FVector(0, 0, H * 1.2f), FVector(15), Danger, 1.f + 7.f * Beat);
		Legs(R * 0.5f, R * 0.3f, H * 0.28f);
		break;
	}
	case EScrapLook::Drone:
		P.Ball(FVector(0, 0, H * 0.5f), FVector(R * 1.6f, R * 1.3f, H * 0.8f), C);
		P.Ball(FVector(R * 0.7f, 0, H * 0.45f), FVector(R * 0.7f), Look, 1.8f + 5.f * W);
		P.Spike(FVector(-R * 1.1f, 0, H * 0.5f), FVector(R * 0.5f, R * 0.5f, R * 0.9f), Dark, 0, FRotator(90, 0, 0));
		for (const float S : { -1.f, 1.f })
		{
			P.Cube(FVector(0, S * R * 0.95f, H * 0.75f), FVector(R * 0.3f, R * 0.9f, 6), Dark);
			P.Cube(FVector(0, S * R * 1.4f, H * 0.95f), FVector(R * 1.9f, 9, 4), Steel, 0, FRotator(0, E.Age * 1500.f * S, 0));
		}
		break;
	case EScrapLook::Medic:
		P.Tube(FVector(0, 0, H * 0.45f), FVector(R * 1.5f, R * 1.5f, H * 0.55f), C);
		P.Ball(FVector(0, 0, H * 0.8f), FVector(R * 1.4f, R * 1.4f, H * 0.35f), C * 0.9f);
		P.Cube(FVector(R * 0.76f, 0, H * 0.5f), FVector(6, R * 0.8f, R * 0.26f), Mend, 0.8f + 4.f * W);
		P.Cube(FVector(R * 0.76f, 0, H * 0.5f), FVector(6, R * 0.26f, R * 0.8f), Mend, 0.8f + 4.f * W);
		P.Tube(FVector(0, 0, H * 1.08f), FVector(R * 1.3f, R * 1.3f, 5), Mend, 1.f + 4.f * W);
		Eyes(R * 0.62f, R * 0.25f, H * 0.84f, R * 0.22f);
		Legs(R * 0.55f, R * 0.3f, H * 0.2f);
		break;
	case EScrapLook::Mortar:
		P.Cube(FVector(0, 0, H * 0.3f), FVector(R * 1.8f, R * 1.7f, H * 0.32f), C);
		P.Tube(FVector(R * 0.1f, 0, H * 0.75f), FVector(R * 0.95f, R * 0.95f, H * 0.75f), Steel, 0, FRotator(-28, 0, 0));
		P.Ball(FVector(R * 0.45f, 0, H * 1.1f), FVector(R * 0.7f), FLinearColor(1.f, 0.35f, 0.04f), 0.4f + 5.f * W);
		Eyes(R * 0.92f, R * 0.5f, H * 0.34f, R * 0.28f);
		Legs(R * 0.9f, R * 0.45f, H * 0.2f);
		break;
	case EScrapLook::Nest:
		P.Ball(FVector(0, 0, H * 0.5f), FVector(R * 2.f, R * 1.9f, H * 0.85f), C);
		for (int32 i = 0; i < 5; ++i)
		{
			const FVector Out = FRotator(35.f, 72.f * i + 20.f, 0).Vector();
			P.Ball(FVector(0, 0, H * 0.5f) + Out * FVector(R * 0.92f, R * 0.88f, H * 0.4f), FVector(R * 0.55f), Dark);
			P.Ball(FVector(0, 0, H * 0.5f) + Out * FVector(R * 1.08f, R * 1.04f, H * 0.47f), FVector(R * 0.28f), Look, 1.2f + FMath::Sin(E.Age * 5.f + i));
		}
		Eyes(R * 0.95f, R * 0.35f, H * 0.42f, R * 0.25f);
		Legs(R * 0.7f, R * 0.3f, H * 0.2f);
		break;
	default: // Crab
		P.Cube(FVector(0, 0, H * 0.52f), FVector(R * 1.7f, R * 1.9f, H * 0.5f), C);
		P.Cube(FVector(-R * 0.2f, 0, H * 0.86f), FVector(R * 1.1f, R * 1.3f, H * 0.2f), C * 0.7f);
		P.Cube(FVector(R * 0.86f, 0, H * 0.34f), FVector(R * 0.35f, R * 1.4f, H * 0.12f), Dark);
		Eyes(R * 0.85f, R * 0.42f, H * 0.62f, R * 0.42f);
		Legs(R, R * 0.37f, H * 0.32f);
		// Pincers reach out when it bites.
		for (const float S : { -1.f, 1.f })
			P.Spike(FVector(R * (1.15f + 0.5f * E.Lunge), S * R * 0.75f, H * 0.4f), FVector(R * 0.4f, R * 0.4f, R * 0.9f), Bone, 0.f, FRotator(-90, 0, 0));
		break;
	}
}

void AScrapSwarm::DrawEverything()
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FRotator Flat = FRotator::ZeroRotator;
	for (const FScrapEnemy& E : Enemies) DrawEnemy(E);

	for (const FScrapShot& S : Shots)
	{
		const FTransform Base(S.Vel.Rotation(), S.Pos);
		const float W = S.bCrit ? 13.f : 8.f;
		switch (S.Shape)
		{
		case EScrapGunShape::Launcher: Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(34), S.Color, 1.2f, Flat, false); break;
		case EScrapGunShape::Saw:
			Draw(EScrapShape::Cylinder, FTransform(S.Pos), FVector::ZeroVector, FVector(64, 64, 5), S.Color, 0.25f, Flat, false);
			Draw(EScrapShape::Cube, FTransform(FRotator(0, S.Life * 1400.f, 0), S.Pos), FVector::ZeroVector, FVector(56, 56, 4), Steel, 0.2f, Flat, false);
			break;
		case EScrapGunShape::Flame:
		{
			const float Puff = 20.f + 46.f * FMath::Clamp(1.f - S.Life / 0.36f, 0.f, 1.f);
			Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(Puff), FLinearColor(1.f, 0.22f + S.Life * 0.6f, 0.03f), 2.2f, Flat, false);
			break;
		}
		case EScrapGunShape::Fist: break; // the gun itself does the punching
		case EScrapGunShape::Needle: Draw(EScrapShape::Cone, Base, FVector::ZeroVector, FVector(9, 9, 40), S.Color, 3.f, FRotator(-90, 0, 0), false); break;
		case EScrapGunShape::Sniper: Draw(EScrapShape::Cube, Base, FVector(-70, 0, 0), FVector(190, W * 0.8f, W * 0.8f), S.Color, 4.f, Flat, false); break;
		case EScrapGunShape::Smg: Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(30, 6, 6), S.Color, 2.f, Flat, false); break;
		default: Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(62, W, W), S.Color, 3.5f, Flat, false); break;
		}
	}
	for (const FScrapHostileShot& S : HostileShots)
	{
		const FTransform Base(S.Pos);
		Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(S.Radius * 2.2f), FLinearColor(1.f, 0.08f, 0.25f), 2.5f, Flat, false);
		Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(S.Radius * 2.2f, S.Radius * 2.2f, 5) * 1.25f, FLinearColor(1.f, 0.6f, 0.7f), 2.f, Flat, false);
	}
	for (const FScrapBlast& S : Blasts)
	{
		if (!S.bHostile || S.Delay <= 0.05f) continue;
		const float A = FMath::Clamp(S.Age / S.Delay, 0.f, 1.f);
		const FTransform Ground(S.Pos);
		Draw(EScrapShape::Cylinder, Ground, FVector(0, 0, 1.5f), FVector(S.Radius * 2, S.Radius * 2, 2), FLinearColor(0.35f, 0.02f, 0.01f), 0.4f, Flat, false);
		Draw(EScrapShape::Cylinder, Ground, FVector(0, 0, 3.f), FVector(S.Radius * 2 * A, S.Radius * 2 * A, 2), Danger, 0.9f, Flat, false);
		if (S.bLobbed)
		{
			const FVector At = FMath::Lerp(S.From, S.Pos, A) + FVector(0, 0, FMath::Sin(A * PI) * 620.f);
			Draw(EScrapShape::Sphere, FTransform(At), FVector::ZeroVector, FVector(46), Dark, 0.f);
			Draw(EScrapShape::Sphere, FTransform(At), FVector(0, 0, 18), FVector(22), Danger, 4.f, Flat, false);
		}
	}
	for (const FScrapRing& R : Rings)
	{
		constexpr int32 Pieces = 72;
		for (int32 i = 0; i < Pieces; ++i)
		{
			const FTransform Base(FRotator(0, 360.f * i / Pieces, 0), R.Pos);
			Draw(EScrapShape::Cube, Base, FVector(R.Radius, 0, 14), FVector(26, 2 * PI * R.Radius / Pieces * 0.92f, 32), FLinearColor(1.f, 0.3f, 0.03f), 2.f, FRotator(25, 0, 0), false);
		}
	}
	for (const FScrapFlash& F : Flashes)
	{
		const float A = F.Age / 0.22f;
		// A small fireball plus sparks thrown to the true edge: shows the reach without hiding the view in first person.
		const float Ball = F.Radius * 0.7f * (A < 0.35f ? A / 0.35f : 1.f - (A - 0.35f) / 0.65f);
		Draw(EScrapShape::Sphere, FTransform(F.Pos), FVector::ZeroVector, FVector(Ball), F.Color, 1.2f, Flat, false);
		for (int32 i = 0; i < 12; ++i)
		{
			const FTransform Ray(FRotator(0, 30.f * i, 0), F.Pos * FVector(1, 1, 0) + FVector(0, 0, 14));
			Draw(EScrapShape::Cube, Ray, FVector(F.Radius * (0.35f + 0.65f * A), 0, 0), FVector(F.Radius * 0.4f * (1.f - A), 14, 14), F.Color, 1.5f, Flat, false);
		}
	}
	for (const FScrapBeam& Beam : Beams)
	{
		// Two kinks make a straight box read as lightning.
		const FVector Way = Beam.B - Beam.A;
		FVector Last = Beam.A;
		for (int32 i = 1; i <= 3; ++i)
		{
			const FVector Next = Beam.A + Way * (i / 3.f) + (i < 3 ? FMath::VRand() * 32.f : FVector::ZeroVector);
			Draw(EScrapShape::Cube, FTransform((Next - Last).Rotation(), (Next + Last) * 0.5f), FVector::ZeroVector, FVector(FVector::Dist(Last, Next), 7, 7), Beam.Color, 6.f, Flat, false);
			Last = Next;
		}
	}
	for (const FScrapDrop& D : Drops)
	{
		const FTransform Base(FRotator(0, D.Age * 160.f, 0), D.Pos + FVector(0, 0, FMath::Sin(D.Age * 4.f) * 4.f + 4.f), FVector(D.Value > 1 ? 1.4f : 1.f));
		if (D.bRepair)
		{
			Draw(EScrapShape::Cube, Base, FVector(0, 0, 14), FVector(38, 38, 26), FLinearColor(0.8f, 0.8f, 0.78f), 0.2f, Flat, false);
			Draw(EScrapShape::Cube, Base, FVector(0, 0, 28), FVector(28, 9, 5), Mend, 2.f, Flat, false);
			Draw(EScrapShape::Cube, Base, FVector(0, 0, 28), FVector(9, 28, 5), Mend, 2.f, Flat, false);
			continue;
		}
		Draw(EScrapShape::Cylinder, Base, FVector(0, 0, 8), FVector(26, 26, 9), BoltColor, 0.35f, Flat, false);
		Draw(EScrapShape::Cylinder, Base, FVector(0, 0, -6), FVector(11, 11, 24), BoltColor * 0.7f, 0.25f, Flat, false);
	}
	for (const FScrapDebris& D : Debris)
	{
		Draw(EScrapShape::Cube, FTransform(D.Rot, D.Pos), FVector::ZeroVector, FVector(D.Size * FMath::Min(1.f, D.Life * 4.f)), D.Color, D.Glow, Flat, false);
	}
	for (const FScrapMarker& M : Markers)
	{
		const float A = M.Age / FMath::Max(0.05f, B.SpawnWarningSeconds);
		const FTransform Base(FRotator(0, 45.f + A * 90.f, 0), M.Pos + FVector(0, 0, 3));
		const float Big = B.Enemies[M.Type].Radius / 48.f * (M.bElite ? B.EliteScale : 1.f);
		const float Len = FMath::Lerp(50.f, 130.f, A) * Big;
		const FLinearColor C = M.bElite ? FLinearColor(1.f, 0.05f, 0.7f) : Danger;
		const float Blink = 0.8f + 1.4f * FMath::Abs(FMath::Sin(A * 12.f));
		Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(Len, 16 * Big, 4), C, Blink, Flat, false);
		Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(16 * Big, Len, 4), C, Blink, Flat, false);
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
