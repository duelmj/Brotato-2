// How every evil clanker looks and moves its parts.
#include "ScrapSwarm.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarmShared.h"

void AScrapSwarm::DrawEnemy(const FScrapEnemy& E)
{
	const FScrapEnemyDef& D = DefOf(E);
	if (D.Brain == EScrapBrain::Boss)
	{
		DrawBoss(E, FTransform(FRotator(0, E.Yaw, 0), E.Pos, FVector(D.Radius / 190.f)));
		return;
	}

	// The size each model was built at, so changing Radius in the settings file still scales the picture.
	static const float BuiltRadius[] = { 48, 30, 85, 46, 62, 40, 40, 48, 60, 70, 190, 110, 110, 90, 120, 42, 38, 62, 55, 45, 75, 50, 190, 190, 190,
		190, 44 };
	// Machines unfold with a little overshoot when they arrive.
	const float In = FMath::Clamp(E.Age / 0.32f, 0.f, 1.f);
	const float Grow = (In < 1.f ? 1.f + 1.9f * FMath::Cube(In - 1.f) + 0.9f * FMath::Square(In - 1.f) : 1.f) * E.Scale * D.Radius /
		BuiltRadius[static_cast<int32>(D.Look)];
	const float Pace = E.Age * (4.f + E.Speed * 0.027f) + E.Uid;
	const float Moving = E.Vel.IsNearlyZero(30.f) ? 0.f : 1.f;
	const float W = E.Charge;
	if (E.bHidden)
	{
		// Only a shimmer on the floor and two faint eyes.
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), D.Radius * (2.6f + 0.5f * FMath::Sin(E.Age * 6.f)),
			FLinearColor(0.5f, 0.3f, 1.f), 0.3f, 0.f, true);
		for (const float S : { -1.f, 1.f })
			DrawLight(
				EScrapSprite::Glow, E.Pos + FRotator(0, E.Yaw, 0).RotateVector(FVector(28, S * 10, 60)), 26.f, FLinearColor(0.6f, 0.3f, 1.f), 0.5f);
		return;
	}
	const bool bWheels = D.Look == EScrapLook::Oiler || D.Look == EScrapLook::Pinball || D.Look == EScrapLook::Ram || D.Look == EScrapLook::Mortar ||
		D.Look == EScrapLook::Magnet || D.Look == EScrapLook::Saw;
	const float Bob = D.Hover > 0.f || bWheels ? 0.f : FMath::Abs(FMath::Sin(Pace)) * 5.f * Moving;
	const float Roll = bWheels ? 0.f : FMath::Sin(Pace) * 4.f * Moving;
	const float Lean = D.Hover > 0.f ? -10.f * Moving : D.Look == EScrapLook::Ram ? 5.f * W : 0.f;
	// Machines tremble while winding up, which reads well from both cameras.
	const FVector Shake = W > 0.f ? FMath::VRand() * 3.5f * W : FVector::ZeroVector;
	// A hit squashes them for a moment.
	const FVector Squash(1.f + 0.10f * E.Flash, 1.f + 0.10f * E.Flash, 1.f - 0.12f * E.Flash);
	// It rears back before a bite, and small ones hop into it.
	const float Rear = FMath::InterpEaseOut(0.f, 1.f, E.Rear, 2.f);
	const float Hop =
		E.Bite == EScrapBite::Strike && D.Radius < 45.f && D.Hover <= 0.f ? 16.f * FMath::Sin(PI * FMath::Min(1.f, E.BiteTime / StrikeSeconds)) : 0.f;
	const FVector Ahead = FRotator(0, E.Yaw, 0).Vector();
	// Knocked back, it tips over the way it was hit.
	const FVector Hit = FRotator(0, E.Yaw, 0).UnrotateVector(E.Knock);
	const FVector2D Tilt(FMath::Clamp(Hit.X * -0.035, -17.0, 17.0), FMath::Clamp(Hit.Y * 0.035, -17.0, 17.0));
	const FTransform Base(FRotator(Lean - 12.f * E.Lunge + 15.f * Rear + Tilt.X, E.Yaw, Roll + Tilt.Y),
		E.Pos + FVector(0, 0, (Bob + Hop) * Grow) - Ahead * (0.2f * D.Radius * Rear) + Shake, Squash * FMath::Max(0.05f, Grow));

	FRig P{ *this, Base };
	P.Paint.Paint = E.bElite ? FMath::Lerp(D.Color, FLinearColor(0.5f, 0.02f, 0.4f), 0.55f) : D.Color;
	P.Paint.Accent = FMath::Lerp(E.bElite ? ElitePink : Eye, Danger, Rear);
	P.Paint.Flash = E.HealFlash > E.Flash ? E.HealFlash * -0.45f : E.Flash * 0.32f;
	P.Paint.Glow = 1.0f + 1.4f * FMath::Max(W, Rear);

	DrawMachine(E, D, P, { Base, Pace, Moving, Bob, Rear, Grow });
	DrawEnemyLights(E, D, Rear);
}

/** The body and the moving parts of each ordinary machine. The big bosses have DrawBoss. */
void AScrapSwarm::DrawMachine(const FScrapEnemy& E, const FScrapEnemyDef& D, FRig& P, const FPose& Pose)
{
	const auto& [Base, Pace, Moving, Bob, Rear, Grow] = Pose;
	/** Legs in pairs, stepping in turn like a beetle. */
	auto Legs = [&](EScrapModel Model, int32 Pairs, float Length, float Wide, float Height, float Size, float Fan)
	{
		for (int32 i = 0; i < Pairs; ++i)
		{
			const float X = Pairs == 1 ? 0.f : FMath::Lerp(Length, -Length, static_cast<float>(i) / (Pairs - 1));
			for (const float S : { -1.f, 1.f })
			{
				const float Phase = Pace + (i % 2 ? PI : 0.f) + (S > 0.f ? PI : 0.f);
				const float Swing = FMath::Sin(Phase) * 20.f * Moving;
				const float Lift = FMath::Max(0.f, FMath::Cos(Phase)) * 6.f * Moving;
				// Yaw 0 reaches out to the right; the left leg is the same part turned round.
				const float Out = Length > 0.f ? -X / Length * Fan * S : 0.f;
				P.Part(Model, FVector(X, S * Wide, Height + Lift - Bob), FRotator(0, (S > 0.f ? 0.f : 180.f) + Out - Swing * S, 0), FVector(Size));
			}
		}
	};
	auto Spot = [&](const FVector& At, float Size, const FLinearColor& C, float Strength)
	{ DrawLight(EScrapSprite::Glow, Base.TransformPosition(At), Size * Grow, C, Strength); };

	switch (D.Look)
	{
	case EScrapLook::Mite:
		P.Part(EScrapModel::MiteBody);
		Legs(EScrapModel::MiteLeg, 3, 14, 17, 25, 1.f, 28);
		break;
	case EScrapLook::Brute:
	{
		const float Swing = FMath::Sin(Pace) * Moving;
		P.Part(EScrapModel::BruteBody);
		for (const float S : { -1.f, 1.f })
		{
			P.Part(EScrapModel::BruteArm, FVector(4, S * 90, 122),
				FRotator(S * Swing * 26.f * (1.f - Rear) + 145.f * Rear + 80.f * E.Lunge, 0, S * -5.f));
			P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 20.f, S * 34, 50.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 9.f * Moving - Bob));
		}
		break;
	}
	case EScrapLook::Turret:
		P.Part(EScrapModel::TurretBody, FVector(-10.f * E.Lunge, 0, 0));
		Legs(EScrapModel::CrabLeg, 2, 24, 26, 26, 0.78f, 38);
		if (E.Charge > 0.f)
		{
			Draw(EScrapShape::Sphere, Base, FVector(70, 0, 80), FVector(8.f + 22.f * E.Charge), FLinearColor(0.3f, 1.f, 0.12f), 0.9f, NoTurn, false);
			Spot(FVector(72, 0, 80), 150.f * E.Charge, FLinearColor(0.3f, 1.f, 0.12f), 0.6f);
		}
		break;
	case EScrapLook::Ram:
	{
		P.Part(EScrapModel::RamBody);
		const float Spin = -E.Age * (E.Charge > 0.f && !Moving ? 1500.f : E.Vel.Size2D() * 2.3f);
		for (const float X : { 36.f, -44.f })
			for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 45, 25), FRotator(Spin, 0, 0));
		const float Burn = FMath::Max(E.Charge, E.State == 2 ? 1.f : 0.f);
		if (Burn > 0.f)
			for (const float S : { -1.f, 1.f })
			{
				Draw(EScrapShape::Cone, Base, FVector(-84.f - 28.f * Burn, S * 20, 58), FVector(20, 20, FMath::FRandRange(45.f, 75.f) * Burn), Hot,
					1.6f, FRotator(90, 0, 0), false);
				Spot(FVector(-100, S * 20, 58), 150, Hot, 0.55f * Burn);
			}
		break;
	}
	case EScrapLook::Bomb:
	{
		const float Beat = 0.5f + 0.5f * FMath::Sin(E.Age * (6.f + 34.f * E.Charge));
		P.Paint.Paint = FMath::Lerp(P.Paint.Paint, Danger, E.Charge * Beat);
		P.Paint.Glow += Beat * (0.4f + E.Charge);
		P.Part(EScrapModel::BombBody, FVector::ZeroVector, NoTurn, FVector(1.f + 0.28f * E.Charge));
		Legs(EScrapModel::MiteLeg, 2, 14, 12, 25, 1.f, 40);
		Spot(FVector(8, 0, 103 * (1.f + 0.28f * E.Charge)), 46.f + 70.f * E.Charge, FLinearColor(1.f, 0.6f, 0.15f), 0.5f + 0.5f * Beat);
		break;
	}
	case EScrapLook::Drone:
		P.Part(EScrapModel::DroneBody);
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Rotor, FVector(0, S * 54, 57), FRotator(0, E.Age * 1700.f * S, 0));
		if (E.Charge > 0.f) Spot(FVector(46, 0, 26), 130.f * E.Charge, P.Paint.Accent, 0.7f);
		break;
	case EScrapLook::Medic:
		P.Part(EScrapModel::MedicBody, FVector(0, 0, 3.f * FMath::Sin(E.Age * 3.f)));
		Legs(EScrapModel::CrabLeg, 2, 16, 18, 24, 0.72f, 45);
		Spot(FVector(0, 0, 126), 110.f + 160.f * E.Charge, Mend, 0.28f + 0.5f * E.Charge);
		break;
	case EScrapLook::Mortar:
	{
		P.Part(EScrapModel::MortarBody);
		P.Part(EScrapModel::MortarBarrel, FVector(-2, 0, 72.f - 16.f * E.Lunge), FRotator(-26.f - 10.f * E.Charge, 0, 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 2.3f;
		for (const float X : { 36.f, -38.f })
			for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 52, 21), FRotator(Spin, 0, 0), FVector(0.85f));
		if (E.Charge > 0.f) Spot(FVector(30, 0, 128), 170.f * E.Charge, Hot, 0.7f);
		break;
	}
	case EScrapLook::Nest:
		P.Paint.Glow += 0.35f * FMath::Sin(E.Age * 5.f);
		P.Part(EScrapModel::NestBody, FVector::ZeroVector, NoTurn, FVector(1.f, 1.f, 1.f + 0.03f * FMath::Sin(E.Age * 5.f)));
		Legs(EScrapModel::CrabLeg, 3, 36, 42, 30, 0.92f, 32);
		break;
	case EScrapLook::Magnet:
	{
		P.Part(EScrapModel::MagnetBody);
		P.Part(EScrapModel::MagnetHead, FVector(6, 0, 184.f + 14.f * E.Charge - 60.f * E.Lunge),
			FRotator(0, (1.f - E.Charge) * 24.f * FMath::Sin(E.Age * 1.3f), 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 1.4f;
		for (const float X : { 62.f, -66.f })
			for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 82, 40), FRotator(Spin, 0, 0), FVector(1.6f));
		const FLinearColor Pull(0.25f, 0.85f, 1.f);
		if (E.Charge > 0.f)
			for (const float S : { -1.f, 1.f }) Spot(FVector(145, S * 74, 210), 220.f * E.Charge, Pull, 0.7f);
		if (E.State == 2)
			for (int32 i = 0; i < 4; ++i) // rings that close in show which way it pulls
			{
				const float A = FMath::Frac(E.Age * 0.9f + i * 0.25f);
				DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 6), FMath::Lerp(3000.f, 260.f, A), Pull,
					0.35f * FMath::Sin(A * PI), 0.f, true);
			}
		break;
	}
	case EScrapLook::Saw:
		P.Part(EScrapModel::SawYoke,
			FVector(-14.f * E.Charge, 0, E.State == 3 ? 0.f : 3.f * FMath::Sin(E.Age * 40.f) * FMath::Max(E.Charge, E.State == 2 ? 1.f : 0.f)));
		P.Part(EScrapModel::SawWheel, FVector(0, 0, 108), FRotator(E.State == 3 ? 20.f : -E.Age * (E.State == 0 ? 160.f : 1300.f), 0, 0));
		if (E.Charge > 0.f || E.State == 2) Spot(FVector(70, 0, 20), 200, Hot, 0.7f);
		break;
	case EScrapLook::Siren:
		P.Part(EScrapModel::SirenBody, FVector::ZeroVector, NoTurn, FVector(1.f + 0.08f * E.Lunge));
		P.Part(EScrapModel::SirenLamp, FVector(0, 0, 256), FRotator(0, E.Age * (150.f + 600.f * E.Charge), 0));
		Legs(EScrapModel::CrabLeg, 3, 44, 50, 56, 1.7f, 40);
		Spot(FVector(0, 0, 275), 170.f + 260.f * E.Charge, Danger, 0.35f + 0.5f * E.Charge);
		break;
	case EScrapLook::Boiler:
	{
		const float Swing = FMath::Sin(Pace) * Moving;
		P.Part(EScrapModel::BoilerBody, FVector(0, 0, 8.f * E.Charge));
		P.Part(EScrapModel::BoilerCrown, FVector(0, 0, 212.f + 8.f * E.Charge), FRotator(0, E.Pattern * 11.f - E.Yaw, 0));
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 20.f, S * 58, 55.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 9.f * Moving - Bob),
				NoTurn, FVector(1.1f));
		Spot(FVector(130, 0, 92), 200.f + 200.f * E.Charge, Hot, 0.3f + 0.5f * E.Charge);
		break;
	}
	case EScrapLook::Bandit:
	{
		const float Swing = FMath::Sin(Pace * 1.4f) * Moving;
		P.Part(EScrapModel::BanditBody, FVector(0, 0, 4.f * FMath::Abs(Swing)), FRotator(-14.f * Moving, 0, 5.f * Swing));
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::BotFoot, FVector(S * Swing * 22.f, S * 14.f, 30.f + FMath::Max(0.f, S * FMath::Cos(Pace * 1.4f)) * 12.f * Moving),
				FRotator(S * Swing * 25.f, 0, 0));
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), 150.f + 20.f * FMath::Sin(E.Age * 7.f),
			FLinearColor(1.f, 0.7f, 0.05f), 0.8f, 0.f, true);
		DrawLight(EScrapSprite::Star, E.Pos + FVector(0, 0, HeightOf(E) + 30.f), 90.f + 40.f * FMath::Sin(E.Age * 9.f), FLinearColor(1.f, 0.7f, 0.1f),
			0.8f);
		break;
	}
	case EScrapLook::Slinker:
		P.Part(EScrapModel::SlinkerBody);
		Legs(EScrapModel::MiteLeg, 3, 20, 14, 30, 1.25f, 34);
		break;
	case EScrapLook::Riot:
	{
		const float Swing = FMath::Sin(Pace) * Moving;
		P.Part(EScrapModel::RiotBody);
		FScrapPaint Lit = P.Paint;
		Lit.Flash = 0.5f * E.Charge;
		DrawModel(EScrapModel::RiotShield, FTransform(FVector(50.f + 32.f * E.Lunge - 6.f * E.Charge - 14.f * Rear, 0, 62)) * Base, Lit);
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 16.f, S * 26, 42.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 8.f * Moving - Bob),
				NoTurn, FVector(0.8f));
		break;
	}
	case EScrapLook::Oiler:
	{
		P.Part(EScrapModel::OilerBody, FVector(-8.f * E.Lunge, 0, 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 2.3f;
		for (const float X : { 30.f, -32.f })
			for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 44, 20), FRotator(Spin, 0, 0), FVector(0.8f));
		break;
	}
	case EScrapLook::Longshot:
		P.Part(EScrapModel::LongshotBody, FVector(-14.f * E.Lunge, 0, 0));
		Legs(EScrapModel::CrabLeg, 2, 20, 22, 46, 1.35f, 45);
		if (E.Charge > 0.f)
		{
			// Drawn thicker as the shot gets close.
			const FVector From = MuzzleOf(E, E.Yaw);
			constexpr float Long = 3200.f;
			Draw(EScrapShape::Cube, FTransform(E.Aim.Rotation(), From + E.Aim * Long * 0.5f), FVector::ZeroVector,
				FVector(Long, 2.f + 4.f * E.Charge, 2.f + 4.f * E.Charge), Danger, 0.8f + E.Charge, NoTurn, false);
			DrawLight(EScrapSprite::Glow, From, 60.f + 130.f * E.Charge, Danger, 0.8f);
		}
		break;
	case EScrapLook::DataCenter:
		P.Part(EScrapModel::DataCenterBody);
		// Busy little lights.
		for (int32 i = 0; i < 4; ++i)
			if (FMath::Frac(FMath::Sin(FMath::FloorToFloat(E.Age * 5.f) * 12.9f + i * 78.2f + E.Uid) * 43758.f) > 0.4f)
				Spot(FVector(38, i % 2 ? 14 : -14, 30 + 20 * i), 42.f, i == 3 ? Hot : FLinearColor(0.1f, 0.8f, 1.f), 0.9f);
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 4), 190.f, FLinearColor(0.1f, 0.6f, 1.f), 0.35f, 0.f, true);
		break;
	case EScrapLook::Hatch:
		P.Part(EScrapModel::HatchBody, FVector::ZeroVector, NoTurn, FVector(1.f, 1.f, 1.f + 0.06f * E.Charge));
		Legs(EScrapModel::CrabLeg, 3, 40, 46, 34, 1.05f, 30);
		if (E.Charge > 0.f) Spot(FVector(66, 0, 58), 240.f * E.Charge, FLinearColor(0.4f, 1.f, 0.2f), 0.8f);
		break;
	case EScrapLook::Pinball:
		P.Part(EScrapModel::PinballBody, FVector(0, 0, 50), FRotator(-E.Age * D.Speed * 1.1f, 0, 0));
		DrawLight(EScrapSprite::Glow, E.Pos - E.Aim * 45.f + FVector(0, 0, 30), 110, Hot, 0.4f);
		break;
	default: // Crab
		P.Part(EScrapModel::CrabBody);
		Legs(EScrapModel::CrabLeg, 3, 25, 36, 33, 1.f, 34);
		// Pincers reach out when it bites.
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::Claw, FVector(28.f + 26.f * E.Lunge - 8.f * Rear, S * 41, 42),
				FRotator(8.f + 6.f * FMath::Sin(Pace * 0.5f + S) + 16.f * Rear, S * (14.f - 30.f * E.Lunge + 34.f * Rear), 0), FVector(0.85f));
		break;
	}
}

/** Rings and glows that say something about an enemy: about to bite, elite, mini boss, sped up, slowed or burning. */
void AScrapSwarm::DrawEnemyLights(const FScrapEnemy& E, const FScrapEnemyDef& D, float Rear)
{
	const FVector Ahead = FRotator(0, E.Yaw, 0).Vector();
	// The heavy ones also light up the floor before they hit.
	if (Rear > 0.f && RadiusOf(E) > 65.f)
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + Ahead * RadiusOf(E) * 0.7f + FVector(0, 0, 7), RadiusOf(E) * (3.4f - 1.2f * Rear),
			Danger, 0.75f * Rear, 0.f, true);
	if (E.bElite)
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.1f, ElitePink,
			0.55f + 0.2f * FMath::Sin(E.Age * 5.f), 0.f, true);
	if (D.bMiniBoss)
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.1f, Hot, 0.55f + 0.2f * FMath::Sin(E.Age * 5.f),
			0.f, true);
	if (E.HasteTime > 0.f) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.f, Danger, 0.7f, 0.f, true);
	if (E.SlowTime > 0.f)
		DrawLight(
			EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 6), RadiusOf(E) * 2.6f, FLinearColor(0.3f, 0.8f, 1.f), 0.7f, 0.f, true);
	if (E.BurnTime > 0.f) DrawLight(EScrapSprite::Glow, EnemyCenter(E), RadiusOf(E) * 3.2f, Hot, 0.26f + 0.1f * FMath::Sin(E.Age * 40.f));
}

void AScrapSwarm::DrawBoss(const FScrapEnemy& E, const FTransform& Base)
{
	const EScrapLook Look = DefOf(E).Look;
	if (Look == EScrapLook::Boss)
	{
		DrawCompactor(E, Base);
		return;
	}
	const bool bAngry = E.HP < E.MaxHP * 0.5f || E.bAngered;
	const bool bMoving = !E.Vel.IsNearlyZero();
	FRig P{ *this, Base };
	P.Paint.Paint = DefOf(E).Color;
	P.Paint.Glow = 0.9f + 0.9f * E.Charge + (bAngry ? 0.25f + 0.25f * FMath::Sin(E.Age * 9.f) : 0.f);
	P.Paint.Flash = E.Flash * 0.035f;
	const float Now = E.Age;

	if (Look == EScrapLook::Carousel)
	{
		P.Paint.Accent = bAngry ? Danger : FLinearColor(1.f, 0.75f, 0.2f);
		const bool bSlam = E.State == 1;
		const float Up = bSlam ? 45.f * E.Charge - 20.f * E.Lunge : 0.f, Lean = E.State == 3 ? 7.f : 0.f;
		const FRotator Tilt(-Lean, 0, Lean * FMath::Sin(Now * 14.f));
		P.Part(EScrapModel::CaroBase, FVector(0, 0, Up), Tilt);
		P.Part(EScrapModel::CaroTop, FVector(0, 0, 330 + Up * 1.4f), FRotator(Tilt.Pitch, E.BeepIn, Tilt.Roll));
		for (int32 i = 0; i < 6; ++i)
		{
			const float T = E.BeepIn + 60.f * i;
			P.Part(EScrapModel::CaroHorse,
				FRotator(0, T, 0).Vector() * (128.f + (E.State == 3 ? 22.f : 0.f)) +
					FVector(0, 0, 165 + Up + 24.f * FMath::Sin(FMath::DegreesToRadians(T * 2.f + 70.f * i))),
				FRotator(0, T + 90.f, E.State == 3 ? -18.f : 0.f));
		}
		DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(0, 0, 330)), 560.f, P.Paint.Accent, 0.2f + 0.35f * E.Charge);
		return;
	}
	if (Look == EScrapLook::Dredger)
	{
		P.Paint.Accent = bAngry ? Danger : FLinearColor(1.f, 0.6f, 0.1f);
		const float Rattle = 1.6f * FMath::Sin(Now * 31.f);
		P.Part(EScrapModel::DredgeBody, FVector(0, 0, Rattle - 10.f * E.Lunge), FRotator(-4.f * E.Lunge, 0, 0));
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::BossTread, FVector(bMoving ? 3.f * FMath::Sin(Now * 24.f + S) : 0.f, S * 156, 0));
		// The arm rises before it digs and slaps down with it. The bucket hangs from its end.
		const float Raise = (E.State == 1 || E.State == 2 ? 42.f * E.Charge : E.State == 3 ? 14.f : 5.f * FMath::Sin(Now * 1.7f)) - 34.f * E.Lunge;
		const FVector Shoulder(118, -62, 236 + Rattle);
		P.Part(EScrapModel::DredgeArm, Shoulder, FRotator(Raise, 0, 0));
		P.Part(EScrapModel::DredgeBucket, Shoulder + FRotator(Raise, 0, 0).RotateVector(FVector(196, 0, 42)),
			FRotator(Raise * 0.4f + (E.State == 4 || E.State == 5 ? 40.f * E.Lunge : 0.f), 0, 0));
		if (E.State == 3 && E.Charge >= 1.f)
		{
			// The hook and its chain
			const FVector From = Base.TransformPosition(Shoulder + FVector(196, 0, 10)), To = Player->GetActorLocation();
			const FVector Line = To - From;
			const int32 Links = FMath::Clamp(FMath::RoundToInt(Line.Size() / 55.f), 1, 40);
			for (int32 i = 0; i <= Links; ++i)
				Draw(EScrapShape::Cube, FTransform(Line.Rotation(), From + Line * i / Links), FVector::ZeroVector,
					FVector(36, i % 2 ? 6 : 15, i % 2 ? 15 : 6), FLinearColor(0.5f, 0.5f, 0.55f), 0.3f, NoTurn, false);
		}
		if (FMath::FRand() < GetWorld()->GetDeltaSeconds() * (bAngry ? 9.f : 5.f))
			Puff(Base.TransformPosition(FVector(-100, 84, 375)), 1, 110.f, 70.f, FLinearColor(0.06f, 0.055f, 0.055f));
		return;
	}
	if (Look == EScrapLook::Rex)
	{
		P.Paint.Accent = bAngry ? Danger : FLinearColor(0.5f, 1.f, 0.15f);
		const bool bAir = E.State == 3;
		const float Pace = Now * 7.f, Crouch = E.State == 2 ? 60.f * E.Charge : 26.f * E.Lunge;
		const float Bob = bMoving && !bAir ? 9.f * FMath::Abs(FMath::Sin(Pace)) : 2.f * FMath::Sin(Now * 2.f);
		const float Pitch = bAir ? 14.f : E.State == 1 ? 12.f * E.Charge - 16.f * E.Lunge : E.State == 4 ? -6.f : 0.f;
		const FTransform Hips(FRotator(Pitch, 0, 0), FVector(0, 0, 232 + Bob - Crouch));
		const FTransform Torso = Hips * Base;
		FRig Q{ *this, Torso, P.Paint };
		Q.Part(EScrapModel::RexBody);
		const float Open = E.State == 4 ? 12.f + 26.f * E.Charge : bAir ? 30.f : 9.f + 6.f * FMath::Sin(Now * 3.f);
		Q.Part(EScrapModel::RexHead, FVector(156, 0, 140), FRotator((E.State == 4 ? 14.f : 0.f) - Pitch * 0.6f, 5.f * FMath::Sin(Now * 1.3f), 0));
		Q.Part(EScrapModel::RexJaw, FVector(162, 0, 130), FRotator(-Open - Pitch * 0.6f, 5.f * FMath::Sin(Now * 1.3f), 0));
		Q.Part(EScrapModel::RexTail, FVector(-104, 0, 14),
			FRotator(-Pitch, 16.f * FMath::Sin(Now * 2.4f) + (E.State == 5 ? 70.f * FMath::Sin(Now * 11.f) : 0.f), 0));
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::RexLeg, FVector(0, S * 82, 230 - (bAir ? 0.f : Crouch * 0.25f)),
				FRotator(bAir	  ? 32.f * S
						: bMoving ? 26.f * FMath::Sin(Pace) * S
								  : 0.f,
					0, 0),
				FVector(1, 1, bAir ? 1.f : 1.f - Crouch / 330.f));
		DrawLight(EScrapSprite::Glow, Torso.TransformPosition(FVector(0, 0, 112)), 420.f, P.Paint.Accent, 0.3f + 0.45f * E.Charge);
		if (E.State == 4 && E.Charge >= 1.f) DrawLight(EScrapSprite::Star, Torso.TransformPosition(FVector(330, 0, 120)), 260.f, Hot, 0.9f);
		return;
	}

	// The Landlord
	P.Paint.Accent = E.HP < E.MaxHP * 0.33f ? Danger : FLinearColor(1.f, 0.8f, 0.3f);
	const float Swing = bMoving ? FMath::Sin(Now * 6.f) : 0.f, Bob = 7.f * FMath::Abs(Swing) + 2.f * FMath::Sin(Now * 2.f);
	const float Shrink = E.State == 7 ? 1.f - 0.85f * FMath::Square(E.Charge) : 1.f;
	const FTransform Whole = FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(Shrink)) * Base;
	FRig Q{ *this, Whole, P.Paint };
	Q.Part(EScrapModel::LordBody, FVector(0, 0, 120 + Bob), FRotator(-6.f * E.Lunge - (E.State == 3 ? 12.f : 0.f), 0, 3.f * Swing));
	Q.Part(EScrapModel::LordHead, FVector(6.f + (E.State == 3 ? 40.f : 0.f), 0, 326 + Bob * 1.3f),
		FRotator(-10.f * E.Lunge, 6.f * FMath::Sin(Now * 1.1f), 4.f * FMath::Sin(Now * 1.7f)));
	for (const float S : { -1.f, 1.f })
	{
		Q.Part(EScrapModel::LordLeg, FVector(0, S * 58, 120), FRotator(24.f * Swing * S, 0, 0));
		const bool bKey = S > 0;
		const float Raise = bKey ? (E.State == 1 || E.State == 5 ? 75.f * E.Charge : 0.f) - 25.f * E.Lunge
								 : (E.State == 2		  ? -50.f * E.Charge
										   : E.State == 3 ? 62.f
										   : E.State == 4 ? 55.f * E.Lunge
														  : 0.f);
		const FRotator Arm(Raise - 9.f * Swing * S, 0, 0);
		const FVector Shoulder(10, S * 146, 286 + Bob);
		Q.Part(EScrapModel::LordArm, Shoulder, Arm);
		Q.Part(bKey ? EScrapModel::LordCane : EScrapModel::LordCase, Shoulder + Arm.RotateVector(FVector(102, 0, -100)),
			FRotator(bKey ? Raise * 0.7f : Raise * 0.5f, 0, 0));
		DrawLight(EScrapSprite::Glow, Whole.TransformPosition(FVector(70, S * 34, 398 + Bob)), 130.f, P.Paint.Accent, 0.3f + 0.4f * E.Charge);
	}
}

void AScrapSwarm::DrawCompactor(const FScrapEnemy& E, const FTransform& Base)
{
	const bool bAngry = E.HP < E.MaxHP * 0.5f;
	FRig P{ *this, Base };
	P.Paint.Paint = DefOf(E).Color;
	P.Paint.Accent = bAngry ? Danger : FLinearColor(1.f, 0.45f, 0.04f);
	P.Paint.Glow = 0.8f + 0.9f * E.Charge + (bAngry ? 0.25f + 0.25f * FMath::Sin(E.Age * 9.f) : 0.f);
	P.Paint.Flash = E.Flash * 0.035f;

	const bool bMoving = !E.Vel.IsNearlyZero();
	const float Press = E.State == 1 ? E.Charge : 0.f; // winding up a slam
	const float Chew = bMoving ? 6.f * FMath::Sin(E.Age * 9.f) : 0.f;
	const float Rattle = 1.6f * FMath::Sin(E.Age * 31.f);
	P.Part(
		EScrapModel::BossBody, FVector(0, 0, Rattle + 12.f * Press - 14.f * E.Lunge), FRotator(-3.f * E.Lunge + (E.State == 3 ? -5.f : 0.f), 0, 0));
	P.Part(EScrapModel::BossJaw, FVector(172, 0, 206.f + Chew + 26.f * Press - 34.f * E.Lunge));
	for (const float S : { -1.f, 1.f })
	{
		P.Part(EScrapModel::BossTread, FVector(bMoving ? 3.f * FMath::Sin(E.Age * 24.f + S) : 0.f, S * 156, 0));
		// Arms rise before a slam and crash down with it.
		const float Swing = bMoving ? 7.f * FMath::Sin(E.Age * 4.5f) * S : 2.f * FMath::Sin(E.Age * 2.f);
		P.Part(EScrapModel::BossArm, FVector(40, S * 222, 256),
			FRotator(Swing + 62.f * Press - 24.f * E.Lunge + (E.State == 3 ? 14.f : 0.f), S * -5.f, 0));
		DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(136, S * 58, 322)), 190.f, P.Paint.Accent, 0.25f + 0.5f * E.Charge);
	}
	DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(190, 0, 150)), 420.f, Hot, 0.22f + 0.5f * E.Charge);
}
