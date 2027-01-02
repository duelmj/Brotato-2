#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarm.h"
#include "UI/ScrapStyle.h"

namespace
{
	const FLinearColor Dark(0.03f, 0.03f, 0.04f);
	const FLinearColor Eye(1.f, 0.72f, 0.1f);
	const FLinearColor Danger(1.f, 0.05f, 0.03f);
	const FLinearColor Mend(0.15f, 1.f, 0.3f);
	const FLinearColor Hot(1.f, 0.35f, 0.05f);
	const FLinearColor ElitePink(1.f, 0.1f, 0.7f);
	const FVector Hidden(0, 0, -100000);
	const FRotator NoTurn = FRotator::ZeroRotator;

	// The batches: every shape and model with and without a shadow, then the two kinds of flat picture.
	constexpr int32 NumShapes = static_cast<int32>(EScrapShape::Count);
	constexpr int32 NumModels = static_cast<int32>(EScrapModel::Count);
	constexpr int32 LightBatch = (NumShapes + NumModels) * 2;
	constexpr int32 MarkBatch = LightBatch + 1;
	constexpr int32 SlowBatch = MarkBatch + 1, HealBatch = SlowBatch + 1; // your own rings, over all the others
	constexpr int32 NumBatches = HealBatch + 1;
	int32 FloatsIn(int32 Batch) { return Batch < NumShapes * 2 ? 4 : Batch < LightBatch ? 8 : 6; }

	/** Draws the moving parts of one machine in one set of colours. */
	struct FRig
	{
		AScrapSwarm& Swarm;
		const FTransform& Base;
		FScrapPaint Paint;

		void Part(EScrapModel Model, const FVector& At = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector) const
		{
			Swarm.DrawModel(Model, FTransform(Rot, At, Scale) * Base, Paint);
		}
	};
}

int32 AScrapSwarm::GetNumBatches() { return NumBatches; }

void AScrapSwarm::Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color,
	float Glow, const FRotator& Rot, bool bShadow)
{
	FBatch& Batch = Batches[static_cast<int32>(Shape) * 2 + (bShadow ? 1 : 0)];
	// The engine's basic shapes are 100 units across.
	Batch.Transforms.Add(FTransform(Rot, Offset, Size / 100.f) * Base);
	Batch.Data.Append({ Color.R, Color.G, Color.B, Glow });
}

void AScrapSwarm::DrawModel(EScrapModel Model, const FTransform& At, const FScrapPaint& P, bool bShadow)
{
	if (Model >= EScrapModel::Count) return;
	FBatch& Batch = Batches[(NumShapes + static_cast<int32>(Model)) * 2 + (bShadow ? 1 : 0)];
	Batch.Transforms.Add(At);
	Batch.Data.Append({ P.Paint.R, P.Paint.G, P.Paint.B, P.Flash, P.Accent.R, P.Accent.G, P.Accent.B, P.Glow });
}

void AScrapSwarm::DrawLight(EScrapSprite Kind, const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Progress, bool bFlat)
{
	const FVector ToCamera = CameraPos - Pos;
	// Light close to the eye fades out, so nothing can blind you in first person.
	if (!bFlat) Strength *= FMath::Clamp((ToCamera.Size() - 90.f) / 520.f, 0.12f, 1.f);
	FBatch& Batch = Batches[LightBatch];
	Batch.Transforms.Add(FTransform(bFlat ? FQuat::Identity : FRotationMatrix::MakeFromZ(ToCamera).ToQuat(), Pos, FVector(Size / 100.f)));
	Batch.Data.Append({ Color.R, Color.G, Color.B, Strength, static_cast<float>(Kind), Progress });
}

void AScrapSwarm::DrawSmoke(const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Seed)
{
	const FVector ToCamera = CameraPos - Pos;
	Strength *= FMath::Clamp((ToCamera.Size() - 150.f) / 500.f, 0.f, 1.f); // never smoke in your eyes
	if (Strength < 0.02f) return;
	FBatch& Batch = Batches[MarkBatch];
	Batch.Transforms.Add(FTransform(FRotationMatrix::MakeFromZ(ToCamera).ToQuat(), Pos, FVector(Size / 100.f)));
	Batch.Data.Append({ Color.R, Color.G, Color.B, Strength, static_cast<float>(EScrapSprite::Glow), Seed });
}

void AScrapSwarm::DrawMark(EScrapSprite Kind, const FVector& Pos, float Size, const FLinearColor& Color, float Strength, float Progress)
{
	FBatch& Batch = Batches[MarkBatch];
	Batch.Transforms.Add(FTransform(FQuat::Identity, Pos, FVector(Size / 100.f)));
	Batch.Data.Append({ Color.R, Color.G, Color.B, Strength, static_cast<float>(Kind), Progress });
}

void AScrapSwarm::DrawReach(const FVector& Pos, float Size, const FLinearColor& Color, float Strength, bool bHeals)
{
	// A darker color that covers more: as faint as before on the floor, but it does not drown in fire and light.
	constexpr float Cover = 2.5f;
	FBatch& Batch = Batches[bHeals ? HealBatch : SlowBatch];
	Batch.Transforms.Add(FTransform(FQuat::Identity, Pos, FVector(Size / 100.f)));
	Batch.Data.Append({ Color.R / Cover, Color.G / Cover, Color.B / Cover, Strength * Cover, static_cast<float>(EScrapSprite::Ring), 0.f });
}

void AScrapSwarm::DrawGun(const FTransform& Base, const FScrapWeaponDef& W, int32 Tier, float Recoil, bool bShadow)
{
	struct FGunLook { EScrapModel Model; float Muzzle; float TierHeight; };
	static const FGunLook Looks[] = { // same order as EScrapGunShape
		{ EScrapModel::Gun_Rifle, 42, 11.5f }, { EScrapModel::Gun_Smg, 32, 13 }, { EScrapModel::Gun_Shotgun, 46, 9.5f }, { EScrapModel::Gun_Sniper, 66, 18 },
		{ EScrapModel::Gun_Launcher, 40, 27 }, { EScrapModel::Gun_Welder, 31, 17.5f }, { EScrapModel::Gun_Saw, 0, 11 }, { EScrapModel::Gun_Flame, 37, 10.5f },
		{ EScrapModel::Gun_Fist, 0, 17.5f }, { EScrapModel::Gun_Needle, 38, 12.5f },
		{ EScrapModel::Gun_Revolver, 36, 13 }, { EScrapModel::Gun_Minigun, 50, 15 }, { EScrapModel::Gun_Laser, 46, 12 }, { EScrapModel::Gun_Cooler, 38, 15 }, { EScrapModel::Gun_Bow, 0, 9 }, { EScrapModel::Gun_Hubcap, 0, 10 }, { EScrapModel::Gun_Rocket, 52, 18 },
		{ EScrapModel::Gun_Wrench, 0, 5 }, { EScrapModel::Gun_Blade, 0, 5 }, { EScrapModel::Gun_Snips, 0, 5 }, { EScrapModel::Gun_Sledge, 0, 5 }, { EScrapModel::Gun_Chainsaw, 0, 12 }, { EScrapModel::Gun_Prod, 0, 6 },
		{ EScrapModel::Gun_Poker, 0, 5 }, { EScrapModel::Gun_Pan, 0, 5 }, { EScrapModel::Gun_Flail, 0, 5 }, { EScrapModel::Gun_Mallet, 0, 5 }, { EScrapModel::Gun_Drill, 0, 12 },
		{ EScrapModel::Gun_Eruptor, 44, 27 }, { EScrapModel::Gun_Ladle, 0, 5 }, { EScrapModel::Gun_Nuke, 62, 30 }, { EScrapModel::Gun_Gamma, 46, 14 }, { EScrapModel::Gun_FuelRod, 0, 6 }, { EScrapModel::Gun_Spanner, 0, 5 }, { EScrapModel::Gun_Plunger, 0, 5 } };
	static_assert(UE_ARRAY_COUNT(Looks) == static_cast<int32>(EScrapGunShape::Plunger) + 1);
	const FGunLook& Look = Looks[static_cast<int32>(W.Shape)];
	const float Now = GetWorld()->GetTimeSeconds();
	FScrapPaint P;
	P.Paint = P.Accent = W.Color;
	P.Glow = 0.9f + 0.9f * Recoil + (W.Shape == EScrapGunShape::Flame || W.Shape == EScrapGunShape::Welder ? 0.3f * FMath::Sin(Now * 23.f) : 0.f);

	// Guns jump back and kick up a little. Hand weapons act out their blow.
	FTransform Kick(FRotator(5.f * Recoil, 0, 0), FVector(-9.f * Recoil, 0, 0));
	if (W.IsMelee())
	{
		const float T = 1.f - Recoil, Out = FMath::Sin(T * PI), Ease = FMath::InterpEaseOut(0.f, 1.f, T, 2.f);
		const bool bGo = Recoil > 0.f;
		const float Far = FMath::Min(110.f, W.Range * 0.38f);
		switch (W.Melee)
		{
		case EScrapMelee::Thrust: Kick = FTransform(FRotator(0, 0, W.Shape == EScrapGunShape::Drill ? Now * 1400.f : 0.f), FVector(Far * Out, 0, 0)); break;
		case EScrapMelee::Slam: Kick = FTransform(FRotator(bGo ? FMath::Lerp(95.f, -40.f, FMath::Min(1.f, T * 2.6f)) * (T > 0.6f ? (1.f - T) / 0.4f : 1.f) : 25.f, 0, 0), FVector(Far * 0.7f * Out, 0, 0)); break;
		case EScrapMelee::Spin: Kick = FTransform(FRotator(0, bGo ? 360.f * Ease : 0.f, 0), FVector(20.f * Out, 0, 0)); break;
		default: Kick = FTransform(FRotator(0, bGo ? FMath::Lerp(-W.Arc * 0.5f, W.Arc * 0.5f, Ease) * FMath::Min(1.f, Recoil * 3.f) : 0.f, 0), FVector(Far * 0.7f * Out, 0, 0)); break;
		}
		if (W.Shape == EScrapGunShape::Chainsaw) Kick = Kick * FTransform(FMath::VRand() * 1.2f);
	}
	const FTransform Gun = Kick * Base;
	DrawModel(Look.Model, Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Hubcap) DrawModel(EScrapModel::Hubcap, FTransform(FRotator(0, Now * 500.f, 0), FVector(20, 0, 5), FVector(1.f - 0.7f * Recoil)) * Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Saw) DrawModel(EScrapModel::SawBlade, FTransform(FRotator(0, Now * 1100.f, 0), FVector(18, 0, 5)) * Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Fist)
	{
		// The whole fist flies out and comes back.
		const float Out = 36.f * Recoil;
		Draw(EScrapShape::Cylinder, Base, FVector(4 + Out * 0.5f, 0, 0), FVector(9, 9, 14 + Out), FLinearColor(0.3f, 0.32f, 0.36f), 0, FRotator(90, 0, 0), bShadow);
		DrawModel(EScrapModel::FistHead, FTransform(FVector(18 + Out, 0, 0)) * Base, P, bShadow);
	}
	// A coloured strip shows the tier.
	if (Tier > 1) Draw(EScrapShape::Cube, Gun, FVector(-4, 0, Look.TierHeight), FVector(15, 4, 2.5f), ScrapStyle::Tier(Tier), 0.35f, NoTurn, bShadow);
	if (Recoil > 0.72f && Look.Muzzle > 0.f)
	{
		const FLinearColor C = W.Shape == EScrapGunShape::Rifle || W.Shape == EScrapGunShape::Smg ? FLinearColor(1.f, 0.5f, 0.12f) : W.Color;
		const float Big = W.Shape == EScrapGunShape::Shotgun || W.Shape == EScrapGunShape::Launcher || W.Shape == EScrapGunShape::Sniper ? 1.5f : 1.f;
		const FVector At = Base.TransformPosition(FVector(Look.Muzzle + 5, 0, 2));
		// Drawn on the gun itself, so it is allowed to be close to the eye.
		const float NearFade = FMath::Clamp((FVector::Dist(CameraPos, At) - 90.f) / 520.f, 0.12f, 1.f);
		DrawLight(EScrapSprite::Star, At, 88.f * Big * Base.GetScale3D().X, C, 0.75f / FMath::Max(NearFade, 0.35f) * (Recoil - 0.6f) * 2.5f, FMath::Frac(Now * 7.3f));
		Draw(EScrapShape::Sphere, Base, FVector(Look.Muzzle + 6, 0, 2), FVector(16, 8, 8) * Big, C, 2.5f, NoTurn, false);
	}
}

void AScrapSwarm::DrawChickens()
{
	const UScrapRun* Run = Game->GetRun();
	const bool bLaser = Run->GetPerk(EScrapPerk::ChickenLaser) > 0.f, bFire = Run->GetPerk(EScrapPerk::ChickenFire) > 0.f;
	const float Size = 1.15f * (1.f + FMath::Min(1.1f, Run->GetPerk(EScrapPerk::ChickenDamage) / 220.f));
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Chickens.Num(); ++i)
	{
		const FScrapChicken& C = Chickens[i];
		if (FVector::DistSquared2D(C.Pos, CameraPos) < FMath::Square(95.f)) continue;
		const float Run01 = FMath::Min(1.f, C.Vel.Size() / 300.f);
		const FTransform Base(FRotator(0, C.Yaw, 0), C.Pos + FVector(0, 0, (7.f * FMath::Abs(FMath::Sin(C.Step)) * Run01 + 16.f * C.Peck) * Size), FVector(Size));
		FRig P{ *this, Base };
		P.Paint.Paint = bFire ? FLinearColor(0.8f, 0.3f, 0.1f) : FLinearColor(0.68f, 0.68f, 0.72f);
		const bool bGold = i == 0 && Run->GetPerk(EScrapPerk::ChickenGold) > 0.f;
		if (bGold)
		{
			P.Paint.Paint = FLinearColor(1.f, 0.56f, 0.03f);
			DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(0, 0, 42)), 150.f, FLinearColor(1.f, 0.7f, 0.12f), 0.35f);
			const float Shine = FMath::Frac(Now * 0.8f);
			DrawLight(EScrapSprite::Star, Base.TransformPosition(FVector(10, 14, 62)), 55.f, FLinearColor(1.f, 0.9f, 0.5f), 0.9f * FMath::Max(0.f, FMath::Sin(Shine * PI * 2.f)), Shine);
		}
		P.Paint.Accent = bLaser ? FLinearColor(1.f, 0.06f, 0.03f) : FLinearColor(1.f, 0.45f, 0.05f);
		P.Paint.Glow = bLaser ? 2.2f : 1.1f;
		const float Nod = 5.f * FMath::Sin(C.Step * 2.f) * Run01;
		P.Part(EScrapModel::ChickenBody, FVector(0, 0, 26), FRotator(-26.f * C.Peck + 2.f * FMath::Sin(Now * 3.f + i), 0, 4.f * FMath::Sin(C.Step) * Run01));
		P.Part(EScrapModel::ChickenHead, FVector(26 + Nod + 20.f * C.Peck, 0, 60 - 22.f * C.Peck), FRotator(-42.f * C.Peck, Run01 > 0.1f ? 0.f : 24.f * FMath::Sin(FMath::FloorToFloat(Now * 1.4f + i) * 2.3f), 0));
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::ChickenLeg, FVector(0, S * 9, 26), FRotator(38.f * FMath::Sin(C.Step + (S > 0 ? PI : 0.f)) * Run01, 0, 0));
		if (bLaser) DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(38, 0, 72)), 60.f, P.Paint.Accent, 0.6f);
		if (bFire) DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(-6, 0, 40)), 130.f, Hot, 0.3f);
	}
	FScrapPaint P;
	for (const FScrapEgg& G : Eggs)
	{
		const float A = G.Age / 1.1f;
		P.Glow = 1.f + 2.5f * A;
		DrawModel(EScrapModel::Egg, FTransform(FRotator(8.f * FMath::Sin(G.Age * 38.f * A), 0, 0), G.Pos + FVector(0, 0, 17), FVector(1.2f + 0.3f * A)), P);
		DrawLight(EScrapSprite::Glow, G.Pos + FVector(0, 0, 25), 80.f, Hot, 0.2f + 0.6f * A);
	}
	if (Game->GetPhase() == EScrapPhase::Combat && Run->GetPerk(EScrapPerk::Crowd) > 0.f)
	{
		// Clicks faster and shines brighter the closer they get.
		const float Hot2 = FMath::Min(Run->Nearby, UScrapRun::MostNearby) / static_cast<float>(UScrapRun::MostNearby);
		const float Click = FMath::Frac(GetWorld()->GetTimeSeconds() * (0.6f + 2.4f * Hot2));
		DrawLight(EScrapSprite::Ring, Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, 0, 4), CrowdRadius * 2.f * Click, FLinearColor(0.45f, 1.f, 0.1f), (0.10f + 0.28f * Hot2) * (1.f - Click), 0.f, true);
	}
	if (Game->GetPhase() == EScrapPhase::Combat && Run->GetPerk(EScrapPerk::Aura) > 0.f)
		DrawReach(Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, 0, 4), AuraRadius * 2.f, FLinearColor(0.3f, 0.7f, 1.f), 0.02f, false); // barely visible, on purpose
}

void AScrapSwarm::DrawBoss(const FScrapEnemy& E, const FTransform& Base)
{
	const EScrapLook Look = DefOf(E).Look;
	if (Look == EScrapLook::Boss) { DrawCompactor(E, Base); return; }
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
			P.Part(EScrapModel::CaroHorse, FRotator(0, T, 0).Vector() * (128.f + (E.State == 3 ? 22.f : 0.f)) + FVector(0, 0, 165 + Up + 24.f * FMath::Sin(FMath::DegreesToRadians(T * 2.f + 70.f * i))), FRotator(0, T + 90.f, E.State == 3 ? -18.f : 0.f));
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
		P.Part(EScrapModel::DredgeBucket, Shoulder + FRotator(Raise, 0, 0).RotateVector(FVector(196, 0, 42)), FRotator(Raise * 0.4f + (E.State == 4 || E.State == 5 ? 40.f * E.Lunge : 0.f), 0, 0));
		if (E.State == 3 && E.Charge >= 1.f)
		{
			// The hook and its chain
			const FVector From = Base.TransformPosition(Shoulder + FVector(196, 0, 10)), To = Player->GetActorLocation();
			const FVector Line = To - From;
			const int32 Links = FMath::Clamp(FMath::RoundToInt(Line.Size() / 55.f), 1, 40);
			for (int32 i = 0; i <= Links; ++i) Draw(EScrapShape::Cube, FTransform(Line.Rotation(), From + Line * i / Links), FVector::ZeroVector, FVector(36, i % 2 ? 6 : 15, i % 2 ? 15 : 6), FLinearColor(0.5f, 0.5f, 0.55f), 0.3f, NoTurn, false);
		}
		if (FMath::FRand() < GetWorld()->GetDeltaSeconds() * (bAngry ? 9.f : 5.f)) Puff(Base.TransformPosition(FVector(-100, 84, 375)), 1, 110.f, 70.f, FLinearColor(0.06f, 0.055f, 0.055f));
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
		Q.Part(EScrapModel::RexTail, FVector(-104, 0, 14), FRotator(-Pitch, 16.f * FMath::Sin(Now * 2.4f) + (E.State == 5 ? 70.f * FMath::Sin(Now * 11.f) : 0.f), 0));
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::RexLeg, FVector(0, S * 82, 230 - (bAir ? 0.f : Crouch * 0.25f)), FRotator(bAir ? 32.f * S : bMoving ? 26.f * FMath::Sin(Pace) * S : 0.f, 0, 0), FVector(1, 1, bAir ? 1.f : 1.f - Crouch / 330.f));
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
	Q.Part(EScrapModel::LordHead, FVector(6.f + (E.State == 3 ? 40.f : 0.f), 0, 326 + Bob * 1.3f), FRotator(-10.f * E.Lunge, 6.f * FMath::Sin(Now * 1.1f), 4.f * FMath::Sin(Now * 1.7f)));
	for (const float S : { -1.f, 1.f })
	{
		Q.Part(EScrapModel::LordLeg, FVector(0, S * 58, 120), FRotator(24.f * Swing * S, 0, 0));
		const bool bKey = S > 0;
		const float Raise = bKey ? (E.State == 1 || E.State == 5 ? 75.f * E.Charge : 0.f) - 25.f * E.Lunge : (E.State == 2 ? -50.f * E.Charge : E.State == 3 ? 62.f : E.State == 4 ? 55.f * E.Lunge : 0.f);
		const FRotator Arm(Raise - 9.f * Swing * S, 0, 0);
		const FVector Shoulder(10, S * 146, 286 + Bob);
		Q.Part(EScrapModel::LordArm, Shoulder, Arm);
		Q.Part(bKey ? EScrapModel::LordCane : EScrapModel::LordCase, Shoulder + Arm.RotateVector(FVector(102, 0, -100)), FRotator(bKey ? Raise * 0.7f : Raise * 0.5f, 0, 0));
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
	P.Part(EScrapModel::BossBody, FVector(0, 0, Rattle + 12.f * Press - 14.f * E.Lunge), FRotator(-3.f * E.Lunge + (E.State == 3 ? -5.f : 0.f), 0, 0));
	P.Part(EScrapModel::BossJaw, FVector(172, 0, 206.f + Chew + 26.f * Press - 34.f * E.Lunge));
	for (const float S : { -1.f, 1.f })
	{
		P.Part(EScrapModel::BossTread, FVector(bMoving ? 3.f * FMath::Sin(E.Age * 24.f + S) : 0.f, S * 156, 0));
		// Arms rise before a slam and crash down with it.
		const float Swing = bMoving ? 7.f * FMath::Sin(E.Age * 4.5f) * S : 2.f * FMath::Sin(E.Age * 2.f);
		P.Part(EScrapModel::BossArm, FVector(40, S * 222, 256), FRotator(Swing + 62.f * Press - 24.f * E.Lunge + (E.State == 3 ? 14.f : 0.f), S * -5.f, 0));
		DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(136, S * 58, 322)), 190.f, P.Paint.Accent, 0.25f + 0.5f * E.Charge);
	}
	DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(190, 0, 150)), 420.f, Hot, 0.22f + 0.5f * E.Charge);
}

void AScrapSwarm::DrawEnemy(const FScrapEnemy& E)
{
	const FScrapEnemyDef& D = DefOf(E);
	if (D.Brain == EScrapBrain::Boss) { DrawBoss(E, FTransform(FRotator(0, E.Yaw, 0), E.Pos, FVector(D.Radius / 190.f))); return; }

	// The size each model was built at, so changing Radius in the settings file still scales the picture.
	static const float BuiltRadius[] = { 48, 30, 85, 46, 62, 40, 40, 48, 60, 70, 190, 110, 110, 90, 120, 42, 38, 62, 55, 45, 75, 50, 190, 190, 190, 190, 44 };
	// Machines unfold with a little overshoot when they arrive.
	const float In = FMath::Clamp(E.Age / 0.32f, 0.f, 1.f);
	const float Grow = (In < 1.f ? 1.f + 1.9f * FMath::Cube(In - 1.f) + 0.9f * FMath::Square(In - 1.f) : 1.f) * E.Scale * D.Radius / BuiltRadius[static_cast<int32>(D.Look)];
	const float Pace = E.Age * (4.f + E.Speed * 0.027f) + E.Uid;
	const float Moving = E.Vel.IsNearlyZero(30.f) ? 0.f : 1.f;
	const float W = E.Charge;
	if (E.bHidden)
	{
		// Only a shimmer on the floor and two faint eyes.
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), D.Radius * (2.6f + 0.5f * FMath::Sin(E.Age * 6.f)), FLinearColor(0.5f, 0.3f, 1.f), 0.3f, 0.f, true);
		for (const float S : { -1.f, 1.f }) DrawLight(EScrapSprite::Glow, E.Pos + FRotator(0, E.Yaw, 0).RotateVector(FVector(28, S * 10, 60)), 26.f, FLinearColor(0.6f, 0.3f, 1.f), 0.5f);
		return;
	}
	const bool bWheels = D.Look == EScrapLook::Oiler || D.Look == EScrapLook::Pinball || D.Look == EScrapLook::Ram || D.Look == EScrapLook::Mortar || D.Look == EScrapLook::Magnet || D.Look == EScrapLook::Saw;
	const float Bob = D.Hover > 0.f || bWheels ? 0.f : FMath::Abs(FMath::Sin(Pace)) * 5.f * Moving;
	const float Roll = bWheels ? 0.f : FMath::Sin(Pace) * 4.f * Moving;
	const float Lean = D.Hover > 0.f ? -10.f * Moving : D.Look == EScrapLook::Ram ? 5.f * W : 0.f;
	// Machines tremble while winding up, which reads well from both cameras.
	const FVector Shake = W > 0.f ? FMath::VRand() * 3.5f * W : FVector::ZeroVector;
	// A hit squashes them for a moment.
	const FVector Squash(1.f + 0.10f * E.Flash, 1.f + 0.10f * E.Flash, 1.f - 0.12f * E.Flash);
	// It rears back before a bite, and small ones hop into it.
	const float Rear = FMath::InterpEaseOut(0.f, 1.f, E.Rear, 2.f);
	const float Hop = E.Bite == EScrapBite::Strike && D.Radius < 45.f && D.Hover <= 0.f ? 16.f * FMath::Sin(PI * FMath::Min(1.f, E.BiteTime / StrikeSeconds)) : 0.f;
	const FVector Ahead = FRotator(0, E.Yaw, 0).Vector();
	// Knocked back, it tips over the way it was hit.
	const FVector Hit = FRotator(0, E.Yaw, 0).UnrotateVector(E.Knock);
	const FVector2D Tilt(FMath::Clamp(Hit.X * -0.035, -17.0, 17.0), FMath::Clamp(Hit.Y * 0.035, -17.0, 17.0));
	const FTransform Base(FRotator(Lean - 12.f * E.Lunge + 15.f * Rear + Tilt.X, E.Yaw, Roll + Tilt.Y), E.Pos + FVector(0, 0, (Bob + Hop) * Grow) - Ahead * (0.2f * D.Radius * Rear) + Shake, Squash * FMath::Max(0.05f, Grow));

	FRig P{ *this, Base };
	P.Paint.Paint = E.bElite ? FMath::Lerp(D.Color, FLinearColor(0.5f, 0.02f, 0.4f), 0.55f) : D.Color;
	P.Paint.Accent = FMath::Lerp(E.bElite ? ElitePink : Eye, Danger, Rear);
	P.Paint.Flash = E.HealFlash > E.Flash ? E.HealFlash * -0.45f : E.Flash * 0.32f;
	P.Paint.Glow = 1.0f + 1.4f * FMath::Max(W, Rear);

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
	auto Spot = [&](const FVector& At, float Size, const FLinearColor& C, float Strength) { DrawLight(EScrapSprite::Glow, Base.TransformPosition(At), Size * Grow, C, Strength); };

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
			P.Part(EScrapModel::BruteArm, FVector(4, S * 90, 122), FRotator(S * Swing * 26.f * (1.f - Rear) + 145.f * Rear + 80.f * E.Lunge, 0, S * -5.f));
			P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 20.f, S * 34, 50.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 9.f * Moving - Bob));
		}
		break;
	}
	case EScrapLook::Turret:
		P.Part(EScrapModel::TurretBody, FVector(-10.f * E.Lunge, 0, 0));
		Legs(EScrapModel::CrabLeg, 2, 24, 26, 26, 0.78f, 38);
		if (W > 0.f)
		{
			Draw(EScrapShape::Sphere, Base, FVector(70, 0, 80), FVector(8.f + 22.f * W), FLinearColor(0.3f, 1.f, 0.12f), 0.9f, NoTurn, false);
			Spot(FVector(72, 0, 80), 150.f * W, FLinearColor(0.3f, 1.f, 0.12f), 0.6f);
		}
		break;
	case EScrapLook::Ram:
	{
		P.Part(EScrapModel::RamBody);
		const float Spin = -E.Age * (W > 0.f && !Moving ? 1500.f : E.Vel.Size2D() * 2.3f);
		for (const float X : { 36.f, -44.f }) for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 45, 25), FRotator(Spin, 0, 0));
		const float Burn = FMath::Max(W, E.State == 2 ? 1.f : 0.f);
		if (Burn > 0.f) for (const float S : { -1.f, 1.f })
		{
			Draw(EScrapShape::Cone, Base, FVector(-84.f - 28.f * Burn, S * 20, 58), FVector(20, 20, FMath::FRandRange(45.f, 75.f) * Burn), Hot, 1.6f, FRotator(90, 0, 0), false);
			Spot(FVector(-100, S * 20, 58), 150, Hot, 0.55f * Burn);
		}
		break;
	}
	case EScrapLook::Bomb:
	{
		const float Beat = 0.5f + 0.5f * FMath::Sin(E.Age * (6.f + 34.f * W));
		P.Paint.Paint = FMath::Lerp(P.Paint.Paint, Danger, W * Beat);
		P.Paint.Glow += Beat * (0.4f + W);
		P.Part(EScrapModel::BombBody, FVector::ZeroVector, NoTurn, FVector(1.f + 0.28f * W));
		Legs(EScrapModel::MiteLeg, 2, 14, 12, 25, 1.f, 40);
		Spot(FVector(8, 0, 103 * (1.f + 0.28f * W)), 46.f + 70.f * W, FLinearColor(1.f, 0.6f, 0.15f), 0.5f + 0.5f * Beat);
		break;
	}
	case EScrapLook::Drone:
		P.Part(EScrapModel::DroneBody);
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Rotor, FVector(0, S * 54, 57), FRotator(0, E.Age * 1700.f * S, 0));
		if (W > 0.f) Spot(FVector(46, 0, 26), 130.f * W, P.Paint.Accent, 0.7f);
		break;
	case EScrapLook::Medic:
		P.Part(EScrapModel::MedicBody, FVector(0, 0, 3.f * FMath::Sin(E.Age * 3.f)));
		Legs(EScrapModel::CrabLeg, 2, 16, 18, 24, 0.72f, 45);
		Spot(FVector(0, 0, 126), 110.f + 160.f * W, Mend, 0.28f + 0.5f * W);
		break;
	case EScrapLook::Mortar:
	{
		P.Part(EScrapModel::MortarBody);
		P.Part(EScrapModel::MortarBarrel, FVector(-2, 0, 72.f - 16.f * E.Lunge), FRotator(-26.f - 10.f * W, 0, 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 2.3f;
		for (const float X : { 36.f, -38.f }) for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 52, 21), FRotator(Spin, 0, 0), FVector(0.85f));
		if (W > 0.f) Spot(FVector(30, 0, 128), 170.f * W, Hot, 0.7f);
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
		P.Part(EScrapModel::MagnetHead, FVector(6, 0, 184.f + 14.f * W - 60.f * E.Lunge), FRotator(0, (1.f - W) * 24.f * FMath::Sin(E.Age * 1.3f), 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 1.4f;
		for (const float X : { 62.f, -66.f }) for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 82, 40), FRotator(Spin, 0, 0), FVector(1.6f));
		const FLinearColor Pull(0.25f, 0.85f, 1.f);
		if (W > 0.f) for (const float S : { -1.f, 1.f }) Spot(FVector(145, S * 74, 210), 220.f * W, Pull, 0.7f);
		if (E.State == 2)
			for (int32 i = 0; i < 4; ++i) // rings that close in show which way it pulls
			{
				const float A = FMath::Frac(E.Age * 0.9f + i * 0.25f);
				DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 6), FMath::Lerp(3000.f, 260.f, A), Pull, 0.35f * FMath::Sin(A * PI), 0.f, true);
			}
		break;
	}
	case EScrapLook::Saw:
		P.Part(EScrapModel::SawYoke, FVector(-14.f * W, 0, E.State == 3 ? 0.f : 3.f * FMath::Sin(E.Age * 40.f) * FMath::Max(W, E.State == 2 ? 1.f : 0.f)));
		P.Part(EScrapModel::SawWheel, FVector(0, 0, 108), FRotator(E.State == 3 ? 20.f : -E.Age * (E.State == 0 ? 160.f : 1300.f), 0, 0));
		if (W > 0.f || E.State == 2) Spot(FVector(70, 0, 20), 200, Hot, 0.7f);
		break;
	case EScrapLook::Siren:
		P.Part(EScrapModel::SirenBody, FVector::ZeroVector, NoTurn, FVector(1.f + 0.08f * E.Lunge));
		P.Part(EScrapModel::SirenLamp, FVector(0, 0, 256), FRotator(0, E.Age * (150.f + 600.f * W), 0));
		Legs(EScrapModel::CrabLeg, 3, 44, 50, 56, 1.7f, 40);
		Spot(FVector(0, 0, 275), 170.f + 260.f * W, Danger, 0.35f + 0.5f * W);
		break;
	case EScrapLook::Boiler:
	{
		const float Swing = FMath::Sin(Pace) * Moving;
		P.Part(EScrapModel::BoilerBody, FVector(0, 0, 8.f * W));
		P.Part(EScrapModel::BoilerCrown, FVector(0, 0, 212.f + 8.f * W), FRotator(0, E.Pattern * 11.f - E.Yaw, 0));
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 20.f, S * 58, 55.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 9.f * Moving - Bob), NoTurn, FVector(1.1f));
		Spot(FVector(130, 0, 92), 200.f + 200.f * W, Hot, 0.3f + 0.5f * W);
		break;
	}
	case EScrapLook::Bandit:
	{
		const float Swing = FMath::Sin(Pace * 1.4f) * Moving;
		P.Part(EScrapModel::BanditBody, FVector(0, 0, 4.f * FMath::Abs(Swing)), FRotator(-14.f * Moving, 0, 5.f * Swing));
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::BotFoot, FVector(S * Swing * 22.f, S * 14.f, 30.f + FMath::Max(0.f, S * FMath::Cos(Pace * 1.4f)) * 12.f * Moving), FRotator(S * Swing * 25.f, 0, 0));
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), 150.f + 20.f * FMath::Sin(E.Age * 7.f), FLinearColor(1.f, 0.7f, 0.05f), 0.8f, 0.f, true);
		DrawLight(EScrapSprite::Star, E.Pos + FVector(0, 0, HeightOf(E) + 30.f), 90.f + 40.f * FMath::Sin(E.Age * 9.f), FLinearColor(1.f, 0.7f, 0.1f), 0.8f);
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
		Lit.Flash = 0.5f * W;
		DrawModel(EScrapModel::RiotShield, FTransform(FVector(50.f + 32.f * E.Lunge - 6.f * W - 14.f * Rear, 0, 62)) * Base, Lit);
		for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::BruteLeg, FVector(-S * Swing * 16.f, S * 26, 42.f + FMath::Max(0.f, S * FMath::Cos(Pace)) * 8.f * Moving - Bob), NoTurn, FVector(0.8f));
		break;
	}
	case EScrapLook::Oiler:
	{
		P.Part(EScrapModel::OilerBody, FVector(-8.f * E.Lunge, 0, 0));
		const float Spin = -E.Age * E.Vel.Size2D() * 2.3f;
		for (const float X : { 30.f, -32.f }) for (const float S : { -1.f, 1.f }) P.Part(EScrapModel::Wheel, FVector(X, S * 44, 20), FRotator(Spin, 0, 0), FVector(0.8f));
		break;
	}
	case EScrapLook::Longshot:
		P.Part(EScrapModel::LongshotBody, FVector(-14.f * E.Lunge, 0, 0));
		Legs(EScrapModel::CrabLeg, 2, 20, 22, 46, 1.35f, 45);
		if (W > 0.f)
		{
			// Drawn thicker as the shot gets close.
			const FVector From = MuzzleOf(E, E.Yaw);
			constexpr float Long = 3200.f;
			Draw(EScrapShape::Cube, FTransform(E.Aim.Rotation(), From + E.Aim * Long * 0.5f), FVector::ZeroVector, FVector(Long, 2.f + 4.f * W, 2.f + 4.f * W), Danger, 0.8f + W, NoTurn, false);
			DrawLight(EScrapSprite::Glow, From, 60.f + 130.f * W, Danger, 0.8f);
		}
		break;
	case EScrapLook::DataCenter:
		P.Part(EScrapModel::DataCenterBody);
		// Busy little lights.
		for (int32 i = 0; i < 4; ++i)
			if (FMath::Frac(FMath::Sin(FMath::FloorToFloat(E.Age * 5.f) * 12.9f + i * 78.2f + E.Uid) * 43758.f) > 0.4f) Spot(FVector(38, i % 2 ? 14 : -14, 30 + 20 * i), 42.f, i == 3 ? Hot : FLinearColor(0.1f, 0.8f, 1.f), 0.9f);
		DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 4), 190.f, FLinearColor(0.1f, 0.6f, 1.f), 0.35f, 0.f, true);
		break;
	case EScrapLook::Hatch:
		P.Part(EScrapModel::HatchBody, FVector::ZeroVector, NoTurn, FVector(1.f, 1.f, 1.f + 0.06f * W));
		Legs(EScrapModel::CrabLeg, 3, 40, 46, 34, 1.05f, 30);
		if (W > 0.f) Spot(FVector(66, 0, 58), 240.f * W, FLinearColor(0.4f, 1.f, 0.2f), 0.8f);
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
			P.Part(EScrapModel::Claw, FVector(28.f + 26.f * E.Lunge - 8.f * Rear, S * 41, 42), FRotator(8.f + 6.f * FMath::Sin(Pace * 0.5f + S) + 16.f * Rear, S * (14.f - 30.f * E.Lunge + 34.f * Rear), 0), FVector(0.85f));
		break;
	}
	// The heavy ones also light up the floor before they hit.
	if (Rear > 0.f && RadiusOf(E) > 65.f) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + Ahead * RadiusOf(E) * 0.7f + FVector(0, 0, 7), RadiusOf(E) * (3.4f - 1.2f * Rear), Danger, 0.75f * Rear, 0.f, true);
	if (E.bElite) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.1f, ElitePink, 0.55f + 0.2f * FMath::Sin(E.Age * 5.f), 0.f, true);
	if (D.bMiniBoss) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.1f, Hot, 0.55f + 0.2f * FMath::Sin(E.Age * 5.f), 0.f, true);
	if (E.HasteTime > 0.f) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 5), RadiusOf(E) * 3.f, Danger, 0.7f, 0.f, true);
	if (E.SlowTime > 0.f) DrawLight(EScrapSprite::Ring, E.Pos * FVector(1, 1, 0) + FVector(0, 0, 6), RadiusOf(E) * 2.6f, FLinearColor(0.3f, 0.8f, 1.f), 0.7f, 0.f, true);
	if (E.BurnTime > 0.f) DrawLight(EScrapSprite::Glow, EnemyCenter(E), RadiusOf(E) * 3.2f, Hot, 0.26f + 0.1f * FMath::Sin(E.Age * 40.f));
}

/** Sentries, mines, circling blades, oil and the trails of hand weapons. */
void AScrapSwarm::DrawGadgets()
{
	const FLinearColor Mine(0.25f, 0.6f, 0.75f), Cyan(0.3f, 0.9f, 1.f);
	FScrapPaint P;
	P.Paint = Mine;
	P.Accent = Cyan;
	for (const FScrapSentry& S : Sentries)
	{
		// Each kind has colors of its own, in the order of EScrapSentry.
		static const FLinearColor Paints[] = { Mine, { 0.6f, 0.12f, 0.03f }, { 0.75f, 0.75f, 0.72f }, { 0.08f, 0.08f, 0.1f }, { 0.22f, 0.3f, 0.08f } };
		static const FLinearColor Accents[] = { Cyan, { 1.f, 0.4f, 0.05f }, { 0.2f, 1.f, 0.35f }, { 1.f, 0.1f, 0.35f }, { 1.f, 0.8f, 0.1f } };
		const int32 Kind = static_cast<int32>(S.Kind);
		P.Paint = S.bServer ? FLinearColor(0.35f, 0.12f, 0.6f) : Paints[Kind];
		P.Accent = Accents[Kind];
		if (S.Kind == EScrapSentry::Medic) DrawReach(S.Pos + FVector(0, 0, 3), UScrapBalance::Get().Turrets[Kind].Range * 2.f, P.Accent, 0.09f, true); // it heals you anywhere in here
		DrawModel(EScrapModel::SentryBase, FTransform(FRotator(0, 45, 0), S.Pos), P);
		DrawModel(EScrapModel::SentryHead, FTransform(FRotator(0, S.Yaw, 0), S.Pos + FVector(0, 0, 88) - FRotator(0, S.Yaw, 0).Vector() * 8.f * S.Recoil), P);
		if (S.Kind == EScrapSentry::Medic)
		{
			// The lamp on its antenna covers the one in the model: green when it can heal, yellow while it recharges.
			const FTransform Head(FRotator(0, S.Yaw, 0), S.Pos + FVector(0, 0, 88) - FRotator(0, S.Yaw, 0).Vector() * 8.f * S.Recoil);
			const FVector Lamp(-14, 10, 31);
			const FLinearColor Color = S.IsReady() ? FLinearColor(0.05f, 1.f, 0.15f) : FLinearColor(1.f, 0.65f, 0.03f);
			Draw(EScrapShape::Sphere, Head, Lamp, FVector(11), Color, 1.2f, NoTurn, false);
			DrawLight(EScrapSprite::Glow, Head.TransformPosition(Lamp), 34, Color, 0.5f);
		}
		if (S.Recoil > 0.7f) DrawLight(EScrapSprite::Star, S.Pos + FVector(0, 0, 90) + FRotator(0, S.Yaw, 0).Vector() * 62.f, 100, P.Accent, 1.f);
	}
	P.Paint = Mine;
	P.Accent = Cyan;
	for (const FScrapMine& M : Mines)
	{
		DrawModel(EScrapModel::Mine, FTransform(FRotator::ZeroRotator, M.Pos), P);
		DrawLight(EScrapSprite::Glow, M.Pos + FVector(0, 0, 20), 70, M.Age < 0.7f ? FLinearColor(1.f, 0.7f, 0.1f) : Cyan, 0.35f + 0.35f * FMath::Sin(M.Age * 8.f));
	}
	for (const FScrapPuddle& O : Puddles)
	{
		if (O.Kind != EScrapPool::Oil) continue; // see DrawHazards
		const float Fade = FMath::Min(1.f, (O.Seconds - O.Age) * 0.7f), Grow = FMath::Min(1.f, O.Age * 4.f);
		DrawMark(EScrapSprite::Scorch, O.Pos + FVector(0, 0, 2.2f), O.Radius * 2.5f * Grow, FLinearColor(0.012f, 0.006f, 0.02f), 0.95f * Fade, O.Turn);
		DrawLight(EScrapSprite::Ring, O.Pos + FVector(0, 0, 4), O.Radius * 2.f * Grow, FLinearColor(0.5f, 0.2f, 0.8f), 0.35f * Fade, 0.f, true);
	}
	const UScrapRun* Run = Game->GetRun();
	const int32 Blades = Game->GetPhase() == EScrapPhase::Combat ? FMath::RoundToInt(Run->GetPerk(EScrapPerk::Orbit)) : 0;
	P.Paint = P.Accent = FLinearColor(1.f, 0.7f, 0.2f);
	for (int32 i = 0; i < Blades; ++i)
		DrawModel(EScrapModel::SawBlade, FTransform(FRotator(0, OrbitTurn * 6.f, 0), Player->GetActorLocation() + FRotator(0, OrbitTurn + 360.f * i / Blades, 0).Vector() * OrbitRadius - FVector(0, 0, 25), FVector(2.f)), P);

	DrawChickens();
	for (const FScrapSlash& S : Slashes)
	{
		const float A = S.Age / 0.2f, Left = 1.f - A;
		if (S.Kind == EScrapMelee::Slam) continue; // it has a shockwave
		if (S.Kind == EScrapMelee::Thrust)
		{
			const FTransform At(FRotator(0, S.Yaw, 0), S.Pos);
			Draw(EScrapShape::Cube, At, FVector(S.Reach * (0.45f + 0.3f * A), 0, 0), FVector(S.Reach * 0.6f * Left, 7.f * Left, 7.f * Left), S.Color, 2.f, NoTurn, false);
			continue;
		}
		// Short pieces along the arc, brightest at the leading end.
		const int32 Pieces = FMath::CeilToInt(S.Arc / 9.f);
		const float Head = FMath::Min(1.f, A * 1.9f), Way = S.bLeft ? -1.f : 1.f;
		for (int32 i = 0; i < Pieces; ++i)
		{
			const float T = (i + 0.5f) / Pieces;
			if (T > Head) break;
			const float Thick = Left * (0.25f + 0.75f * T / FMath::Max(0.05f, Head));
			const FTransform At(FRotator(0, S.Yaw + Way * S.Arc * (T - 0.5f), 0), S.Pos);
			Draw(EScrapShape::Cube, At, FVector(S.Reach * 0.88f, 0, 0), FVector(26.f * Thick, S.Reach * 0.155f, 5.f), S.Color, 1.8f, NoTurn, false);
		}
	}
}

void AScrapSwarm::DrawEverything()
{
	const UScrapBalance& B = UScrapBalance::Get();
	for (const FScrapEnemy& E : Enemies) DrawEnemy(E);
	DrawGadgets();
	DrawHazards();
	DrawWeather();

	// Whatever special is running.
	const UScrapRun* Run = Game->GetRun();
	if (BombFall > 0.f)
	{
		const float Left = BombFall / BombFallSeconds;
		FScrapPaint P;
		P.Paint = FLinearColor(0.75f, 0.06f, 0.03f);
		P.Accent = Hot;
		P.Glow = 2.f;
		DrawModel(EScrapModel::BombBody, FTransform(FRotator(180, 0, Left * 300.f), BombPos + FVector(0, 0, 260.f + 1500.f * Left), FVector(3.2f)), P);
		DrawMark(EScrapSprite::Danger, BombPos + FVector(0, 0, 3), 700.f, Danger, 0.9f, 1.f - Left);
	}
	if (const FScrapSpecialDef* S = Run->SpecialLeft > 0.f ? Run->GetSpecial() : nullptr)
	{
		const FVector Me = Player->GetActorLocation();
		const float Fade = FMath::Min(1.f, Run->SpecialLeft * 2.f), Beat = 0.5f + 0.5f * FMath::Sin(Run->SpecialLeft * 9.f);
		DrawLight(EScrapSprite::Ring, FVector(Me.X, Me.Y, 5.f), 230.f + 20.f * Beat, S->Color, 0.8f * Fade, 0.f, true);
		if (!Player->IsFirstPerson()) DrawLight(EScrapSprite::Glow, Me, 300.f, S->Color, (0.3f + 0.12f * Beat) * Fade);
		if (S->Kind == EScrapSpecial::Stun)
			for (const FScrapEnemy& E : Enemies)
				if (DefOf(E).Brain != EScrapBrain::Boss) DrawLight(EScrapSprite::Star, E.Pos + FVector(0, 0, HeightOf(E) + 12.f), RadiusOf(E) * (1.3f + 0.5f * FMath::Sin(Run->SpecialLeft * 14.f + E.Uid)), S->Color, 0.8f * Fade);
	}

	for (const FScrapShot& S : Shots)
	{
		const FTransform Base(S.Vel.Rotation(), S.Pos);
		const float W = S.bCrit ? 13.f : 8.f;
		FScrapPaint P;
		P.Paint = P.Accent = S.Color;
		auto Halo = [&](float Size, float Strength) { DrawLight(EScrapSprite::Glow, S.Pos, Size * (S.bCrit ? 1.5f : 1.f), S.Color, Strength); };
		switch (S.Shape)
		{
		case EScrapGunShape::Launcher:
			DrawModel(EScrapModel::Shell, FTransform(FRotator(0, 0, S.Life * 900.f), FVector::ZeroVector, FVector(1.25f)) * Base, P, true);
			DrawLight(EScrapSprite::Glow, S.Pos - S.Vel.GetSafeNormal() * 34.f, 90, Hot, 0.7f);
			break;
		case EScrapGunShape::Eruptor:
			Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(30, 26, 26), FLinearColor(0.05f, 0.1f, 0.16f), 0.4f, FRotator(S.Life * 400.f, 0, 0));
			Draw(EScrapShape::Sphere, Base, FVector(4, 0, 0), FVector(24), S.Color, 2.f, NoTurn, false);
			DrawFlame(S.Pos - S.Vel.GetSafeNormal() * 20.f, 46, 80, 0.7f, S.Life);
			Halo(150, 0.5f);
			break;
		case EScrapGunShape::Nuke:
			DrawModel(EScrapModel::NukeShell, FTransform(FRotator(0, 0, S.Life * 160.f), FVector::ZeroVector, FVector(1.5f)) * Base, P, true);
			DrawLight(EScrapSprite::Glow, S.Pos - S.Vel.GetSafeNormal() * 60.f, 190, Hot, 1.f);
			DrawLight(EScrapSprite::Star, S.Pos - S.Vel.GetSafeNormal() * 66.f, 150, FLinearColor(1.f, 0.7f, 0.2f), 0.8f, S.Life);
			Halo(260, 0.35f);
			break;
		case EScrapGunShape::Gamma:
			for (int32 i = 0; i < 3; ++i) DrawLight(EScrapSprite::Ring, S.Pos - S.Vel.GetSafeNormal() * 34.f * i, 34.f - 7.f * i, S.Color, 0.9f - 0.25f * i);
			Draw(EScrapShape::Sphere, Base, FVector(-20, 0, 0), FVector(90, 9, 9), S.Color, 3.f, NoTurn, false);
			Halo(110, 0.5f);
			break;
		case EScrapGunShape::Saw:
			DrawModel(EScrapModel::SawBlade, FTransform(FRotator(0, S.Life * 1700.f, 0), S.Pos, FVector(2.1f)), P, true);
			Halo(110, 0.18f);
			break;
		case EScrapGunShape::Flame:
		{
			const float Puff = 20.f + 46.f * FMath::Clamp(1.f - S.Life / 0.36f, 0.f, 1.f);
			const FLinearColor C(1.f, 0.22f + S.Life * 0.6f, 0.03f);
			Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(Puff * 0.55f), C, 1.6f, NoTurn, false);
			DrawLight(EScrapSprite::Glow, S.Pos, Puff * 3.4f, C, 0.34f);
			break;
		}
		case EScrapGunShape::Rocket:
			DrawModel(EScrapModel::Shell, FTransform(FRotator(0, 0, S.Life * 700.f), FVector::ZeroVector, FVector(0.9f)) * Base, P, true);
			DrawLight(EScrapSprite::Glow, S.Pos - S.Vel.GetSafeNormal() * 26.f, 80, Hot, 0.8f);
			break;
		case EScrapGunShape::Hubcap:
			DrawModel(EScrapModel::Hubcap, FTransform(FRotator(0, S.Life * 1900.f, 0), S.Pos, FVector(1.6f)), P, true);
			Halo(80, 0.2f);
			break;
		case EScrapGunShape::Laser:
			Draw(EScrapShape::Cube, Base, FVector(-40, 0, 0), FVector(150, W * 0.45f, W * 0.45f), S.Color, 3.f, NoTurn, false);
			Halo(80, 0.5f);
			break;
		case EScrapGunShape::Cooler:
		{
			const float Puffed = 14.f + 40.f * FMath::Clamp(1.f - S.Life / 0.5f, 0.f, 1.f);
			Draw(EScrapShape::Cube, Base, FVector::ZeroVector, FVector(Puffed * 0.35f), S.Color, 1.4f, FRotator(S.Life * 900.f, S.Life * 700.f, 0), false);
			DrawLight(EScrapSprite::Glow, S.Pos, Puffed * 3.f, S.Color, 0.25f);
			break;
		}
		case EScrapGunShape::Bow:
			Draw(EScrapShape::Cylinder, Base, FVector(-30, 0, 0), FVector(5, 5, 90), FLinearColor(0.45f, 0.3f, 0.15f), 0.2f, FRotator(90, 0, 0), false);
			Draw(EScrapShape::Cone, Base, FVector(20, 0, 0), FVector(14, 14, 28), S.Color, 1.2f, FRotator(-90, 0, 0), false);
			Halo(60, 0.35f);
			break;
		case EScrapGunShape::Minigun: Draw(EScrapShape::Cube, Base, FVector(-8, 0, 0), FVector(56, 4, 4), FLinearColor(1.f, 0.7f, 0.25f), 2.f, NoTurn, false); break;
		case EScrapGunShape::Fist: break; // the gun itself does the punching
		case EScrapGunShape::Needle:
			Draw(EScrapShape::Cone, Base, FVector::ZeroVector, FVector(7, 7, 44), S.Color, 1.6f, FRotator(-90, 0, 0), false);
			Halo(64, 0.45f);
			break;
		case EScrapGunShape::Sniper:
			Draw(EScrapShape::Cube, Base, FVector(-90, 0, 0), FVector(230, W * 0.6f, W * 0.6f), S.Color, 2.5f, NoTurn, false);
			Halo(120, 0.6f);
			break;
		case EScrapGunShape::Smg: Draw(EScrapShape::Cube, Base, FVector(-8, 0, 0), FVector(44, 4, 4), FLinearColor(1.f, 0.6f, 0.2f), 2.f, NoTurn, false); break;
		default:
			Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(64, W * 0.8f, W * 0.8f), S.Color, 2.5f, NoTurn, false);
			Halo(60, 0.4f);
			break;
		}
	}
	for (const FScrapHostileShot& S : HostileShots)
	{
		const FLinearColor C(1.f, 0.08f, 0.25f);
		Draw(EScrapShape::Sphere, FTransform(S.Pos), FVector::ZeroVector, FVector(S.Radius * 2.1f), C, 1.4f, NoTurn, false);
		Draw(EScrapShape::Sphere, FTransform(S.Pos), FVector::ZeroVector, FVector(S.Radius * 2.7f, S.Radius * 2.7f, 5), FLinearColor(1.f, 0.6f, 0.7f), 1.4f, NoTurn, false);
		DrawLight(EScrapSprite::Glow, S.Pos, S.Radius * 7.f, C, 0.55f);
		DrawMark(EScrapSprite::Scorch, S.Pos * FVector(1, 1, 0) + FVector(0, 0, 2.5f), S.Radius * 2.2f, FLinearColor::Black, 0.35f); // shows where it is over the floor
	}
	for (const FScrapBlast& S : Blasts)
	{
		if (!S.bHostile || S.Delay <= 0.05f) continue;
		const float A = FMath::Clamp(S.Age / S.Delay, 0.f, 1.f);
		DrawMark(EScrapSprite::Danger, S.Pos + FVector(0, 0, 4), S.Radius * 2, Danger, 0.85f, A);
		if (S.bLobbed)
		{
			const FVector At = FMath::Lerp(S.From, S.Pos, A) + FVector(0, 0, FMath::Sin(A * PI) * 620.f);
			const FVector Way = (S.Pos - S.From) + FVector(0, 0, FMath::Cos(A * PI) * PI * 620.f);
			FScrapPaint P;
			P.Paint = FLinearColor(0.10f, 0.08f, 0.09f);
			DrawModel(EScrapModel::Shell, FTransform(Way.Rotation(), At, FVector(1.7f)), P);
			DrawLight(EScrapSprite::Glow, At - Way.GetSafeNormal() * 40.f, 130, Hot, 0.8f);
		}
	}
	for (const FScrapRing& R : Rings)
	{
		constexpr int32 Pieces = 72;
		const FLinearColor C(1.f, 0.3f, 0.03f);
		for (int32 i = 0; i < Pieces; ++i)
		{
			const FTransform Base(FRotator(0, 360.f * i / Pieces, 0), R.Pos);
			const float Tall = 26.f + 14.f * FMath::Sin(i * 2.4f + R.Radius * 0.02f);
			Draw(EScrapShape::Cube, Base, FVector(R.Radius, 0, Tall * 0.45f), FVector(20, 2 * PI * R.Radius / Pieces * 0.9f, Tall), C, 1.4f, FRotator(25, 0, 0), false);
		}
	}
	for (const FScrapFlash& F : Flashes)
	{
		const float A = F.Age / 0.28f;
		// A small fireball, with a ring on the floor that shows the true reach without hiding the view in first person.
		const float Ball = F.Radius * 0.62f * (A < 0.3f ? A / 0.3f : 1.f - (A - 0.3f) / 0.7f);
		Draw(EScrapShape::Sphere, FTransform(F.Pos), FVector::ZeroVector, FVector(Ball), F.Color, 1.2f, NoTurn, false);
		DrawLight(EScrapSprite::Star, F.Pos, F.Radius * 2.2f, F.Color, 0.9f * (1.f - A), 0.1f);
		DrawLight(EScrapSprite::Glow, F.Pos, F.Radius * 2.6f, F.Color, 0.6f * (1.f - A));
	}
	for (const FScrapWave& W : Waves)
	{
		const float A = W.Age / 0.35f;
		DrawLight(EScrapSprite::Ring, W.Pos, W.Radius * 2.1f * (0.25f + 0.75f * FMath::Sqrt(A)), W.Color, 0.8f * (1.f - A) * FMath::Min(1.f, 330.f / W.Radius), 0.f, true);
	}
	for (const FScrapBeam& Beam : Beams)
	{
		// Kinks make straight boxes read as lightning.
		const FVector Way = Beam.B - Beam.A;
		FVector Last = Beam.A;
		constexpr int32 Bends = 5;
		for (int32 i = 1; i <= Bends; ++i)
		{
			const FVector Next = Beam.A + Way * (static_cast<float>(i) / Bends) + (i < Bends ? FMath::VRand() * 26.f : FVector::ZeroVector);
			Draw(EScrapShape::Cube, FTransform((Next - Last).Rotation(), (Next + Last) * 0.5f), FVector::ZeroVector, FVector(FVector::Dist(Last, Next), 5, 5), Beam.Color, 2.5f, NoTurn, false);
			Last = Next;
		}
		DrawLight(EScrapSprite::Star, Beam.B, 130, Beam.Color, 0.7f, FMath::FRand());
	}
	for (const FScrapDrop& D : Drops)
	{
		const FTransform Base(FRotator(0, D.Age * 160.f, 0), D.Pos + FVector(0, 0, FMath::Sin(D.Age * 4.f) * 4.f + 4.f), FVector(D.Value > 1 ? 1.35f : 1.f));
		FScrapPaint P;
		P.Glow = D.bLost ? 0.f : 1.f;
		if (D.bBox)
		{
			DrawModel(EScrapModel::MysteryBox, Base, P);
			DrawLight(EScrapSprite::Glow, D.Pos + FVector(0, 0, 28), 210, FLinearColor(0.7f, 0.2f, 1.f), 0.55f + 0.2f * FMath::Sin(D.Age * 5.f));
			continue;
		}
		DrawModel(D.bRepair ? EScrapModel::RepairKit : EScrapModel::BoltDrop, FTransform(FRotator(D.bRepair ? 0.f : 18.f, 0, 0)) * Base, P, D.bRepair);
		if (D.bRepair) DrawLight(EScrapSprite::Glow, D.Pos + FVector(0, 0, 22), 150, Mend, 0.4f + 0.12f * FMath::Sin(D.Age * 5.f));
		else if (!D.bLost) DrawLight(EScrapSprite::Glow, D.Pos, 66, FLinearColor(1.f, 0.5f, 0.06f), 0.28f);
	}
	for (const FScrapDebris& D : Debris)
	{
		// Scraps right in front of the eye would look like flying walls.
		const float Fade = FMath::Min(1.f, D.Life * 4.f) * FMath::Clamp((FVector::Dist(D.Pos, CameraPos) - 120.f) / 260.f, 0.f, 1.f);
		if (Fade <= 0.f) continue;
		if (D.Model != EScrapModel::None)
		{
			FScrapPaint P;
			P.Paint = D.Color;
			DrawModel(D.Model, FTransform(D.Rot, D.Pos, FVector(D.Size / 11.f * Fade)), P);
		}
		else if (D.Glow > 0.f) // sparks stretch along their path
			Draw(EScrapShape::Cube, FTransform(D.Vel.Rotation(), D.Pos), FVector::ZeroVector, FVector(D.Size * (1.f + D.Vel.Size() * 0.004f), D.Size * 0.28f, D.Size * 0.28f) * Fade, D.Color, FMath::Min(D.Glow, 2.f), NoTurn, false);
		else Draw(EScrapShape::Cube, FTransform(D.Rot, D.Pos), FVector::ZeroVector, FVector(D.Size * 1.7f, D.Size, D.Size) * Fade, D.Color, 0.15f, NoTurn, false);
	}
	for (const FScrapPuff& P : Puffs)
	{
		const float A = P.Age / P.Life;
		DrawSmoke(P.Pos, P.Size * 2.4f * (0.6f + 0.8f * A), P.Color, 1.5f * (1.f - A), 0.f);
	}
	for (const FScrapScorch& S : Scorches)
		DrawMark(EScrapSprite::Scorch, S.Pos, S.Radius * 2.f, FLinearColor(0.012f, 0.010f, 0.010f), 0.55f * FMath::Min(1.f, (ScorchSeconds - S.Age) * 0.5f), S.Turn);
	for (const FScrapMarker& M : Markers)
	{
		const float A = M.Age / FMath::Max(0.05f, B.SpawnWarningSeconds);
		const float Big = B.Enemies[M.Type].Radius * (M.bElite ? B.EliteScale : 1.f);
		DrawMark(EScrapSprite::Target, M.Pos + FVector(0, 0, 3.5f), Big * 3.4f + 40.f, M.bElite ? ElitePink : Danger, 0.75f + 0.25f * FMath::Sin(A * 26.f), A);
	}
	// Halos round the corner lamps. Each map lights its own.
	const EScrapTrap Kind = Game->GetMap().Trap;
	const FLinearColor Lamp = Kind == EScrapTrap::Fire ? FLinearColor(1.f, 0.32f, 0.05f) : Kind == EScrapTrap::Toxic ? FLinearColor(0.75f, 1.f, 0.55f) : FLinearColor(1.f, 0.55f, 0.2f);
	const float Corner = Game->GetArenaHalf() + 70.f;
	for (int32 i = 0; i < 4; ++i)
		DrawLight(EScrapSprite::Glow, FVector(i & 1 ? Corner : -Corner, i & 2 ? Corner : -Corner, 424), 900, Lamp, 0.36f);
}

void AScrapSwarm::FlushBatches()
{
	static const TCHAR* Shapes[] = { TEXT("Cube"), TEXT("Sphere"), TEXT("Cylinder"), TEXT("Cone") };
	auto Material = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name)); };
	auto Basic = [](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)); };

	for (int32 i = 0; i < Batches.Num(); ++i)
	{
		FBatch& Batch = Batches[i];
		const int32 Needed = Batch.Transforms.Num();
		UInstancedStaticMeshComponent* C = Instances[i];
		if (!C)
		{
			if (Needed == 0) continue; // made the first time it is needed
			C = NewObject<UInstancedStaticMeshComponent>(this);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetGenerateOverlapEvents(false);
			C->SetCanEverAffectNavigation(false);
			C->SetCastShadow(i < LightBatch && i % 2 == 1);
			C->SetNumCustomDataFloats(FloatsIn(i));
			const bool bShape = i < NumShapes * 2, bSprite = i >= LightBatch;
			C->SetStaticMesh(bShape ? Basic(Shapes[i / 2]) : bSprite ? Basic(TEXT("Plane")) : ScrapModels::LoadFor(Theme, ScrapModels::Name(static_cast<EScrapModel>(i / 2 - NumShapes))));
			C->SetMaterial(0, Material(bShape ? TEXT("M_ScrapInstanced") : i == LightBatch ? TEXT("M_ScrapLight") : i >= MarkBatch ? TEXT("M_ScrapMark") : TEXT("M_ScrapModel")));
			C->SetTranslucentSortPriority(i == LightBatch ? 1 : i == SlowBatch ? 2 : i == HealBatch ? 3 : 0);
			C->SetupAttachment(RootComponent);
			C->RegisterComponent();
			Instances[i] = C;
		}
		if (C->IsVisible() != (Needed > 0)) C->SetVisibility(Needed > 0);
		if (Needed == 0) continue;

		// The instance count only grows. Spares are parked at zero size, which avoids rebuilding every frame.
		if (C->GetInstanceCount() < Needed)
		{
			TArray<FTransform> Extra;
			Extra.Init(FTransform(FQuat::Identity, Hidden, FVector::ZeroVector), FMath::Max(8, FMath::Max(Needed - C->GetInstanceCount(), C->GetInstanceCount() / 2)));
			C->AddInstances(Extra, false, true, false);
		}
		const int32 Count = C->GetInstanceCount(), Floats = FloatsIn(i);
		while (Batch.Transforms.Num() < Count) Batch.Transforms.Add(FTransform(FQuat::Identity, Hidden, FVector::ZeroVector));
		for (int32 k = 0; k < Needed; ++k) C->SetCustomData(k, MakeArrayView(&Batch.Data[k * Floats], Floats), false);
		// Not marked dirty: that would rebuild the whole component. The new positions are sent on their own.
		C->BatchUpdateInstancesTransforms(0, Batch.Transforms, true, false, true);
		Batch.Transforms.Reset();
		Batch.Data.Reset();
	}
}
