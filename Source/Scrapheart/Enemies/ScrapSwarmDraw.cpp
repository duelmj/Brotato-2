// Drawing: everything in a fight is drawn again each frame from a few batches of shapes and models.
#include "ScrapSwarm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapModels.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapStyle.h"
#include "ScrapSwarmShared.h"

namespace
{
	// The batches: every shape and model with and without a shadow, then the two kinds of flat picture.
	constexpr int32 NumShapes = static_cast<int32>(EScrapShape::Count);
	constexpr int32 NumModels = static_cast<int32>(EScrapModel::Count);
	constexpr int32 LightBatch = (NumShapes + NumModels) * 2;
	constexpr int32 MarkBatch = LightBatch + 1;
	constexpr int32 SlowBatch = MarkBatch + 1, HealBatch = SlowBatch + 1; // your own rings, over all the others
	constexpr int32 NumBatches = HealBatch + 1;
	int32 FloatsIn(int32 Batch) { return Batch < NumShapes * 2 ? 4 : Batch < LightBatch ? 8 : 6; }
}

int32 AScrapSwarm::GetNumBatches() { return NumBatches; }

void AScrapSwarm::Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color, float Glow,
	const FRotator& Rot, bool bShadow)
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
	struct FGunLook
	{
		EScrapModel Model;
		float Muzzle;
		float TierHeight;
	};
	static const FGunLook Looks[] = { // same order as EScrapGunShape
		{ EScrapModel::Gun_Rifle, 42, 11.5f }, { EScrapModel::Gun_Smg, 32, 13 }, { EScrapModel::Gun_Shotgun, 46, 9.5f },
		{ EScrapModel::Gun_Sniper, 66, 18 }, { EScrapModel::Gun_Launcher, 40, 27 }, { EScrapModel::Gun_Welder, 31, 17.5f },
		{ EScrapModel::Gun_Saw, 0, 11 }, { EScrapModel::Gun_Flame, 37, 10.5f }, { EScrapModel::Gun_Fist, 0, 17.5f },
		{ EScrapModel::Gun_Needle, 38, 12.5f }, { EScrapModel::Gun_Revolver, 36, 13 }, { EScrapModel::Gun_Minigun, 50, 15 },
		{ EScrapModel::Gun_Laser, 46, 12 }, { EScrapModel::Gun_Cooler, 38, 15 }, { EScrapModel::Gun_Bow, 0, 9 }, { EScrapModel::Gun_Hubcap, 0, 10 },
		{ EScrapModel::Gun_Rocket, 52, 18 }, { EScrapModel::Gun_Wrench, 0, 5 }, { EScrapModel::Gun_Blade, 0, 5 }, { EScrapModel::Gun_Snips, 0, 5 },
		{ EScrapModel::Gun_Sledge, 0, 5 }, { EScrapModel::Gun_Chainsaw, 0, 12 }, { EScrapModel::Gun_Prod, 0, 6 }, { EScrapModel::Gun_Poker, 0, 5 },
		{ EScrapModel::Gun_Pan, 0, 5 }, { EScrapModel::Gun_Flail, 0, 5 }, { EScrapModel::Gun_Mallet, 0, 5 }, { EScrapModel::Gun_Drill, 0, 12 },
		{ EScrapModel::Gun_Eruptor, 44, 27 }, { EScrapModel::Gun_Ladle, 0, 5 }, { EScrapModel::Gun_Nuke, 62, 30 }, { EScrapModel::Gun_Gamma, 46, 14 },
		{ EScrapModel::Gun_FuelRod, 0, 6 }, { EScrapModel::Gun_Spanner, 0, 5 }, { EScrapModel::Gun_Plunger, 0, 5 }
	};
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
		case EScrapMelee::Thrust:
			Kick = FTransform(FRotator(0, 0, W.Shape == EScrapGunShape::Drill ? Now * 1400.f : 0.f), FVector(Far * Out, 0, 0));
			break;
		case EScrapMelee::Slam:
			Kick = FTransform(FRotator(bGo ? FMath::Lerp(95.f, -40.f, FMath::Min(1.f, T * 2.6f)) * (T > 0.6f ? (1.f - T) / 0.4f : 1.f) : 25.f, 0, 0),
				FVector(Far * 0.7f * Out, 0, 0));
			break;
		case EScrapMelee::Spin: Kick = FTransform(FRotator(0, bGo ? 360.f * Ease : 0.f, 0), FVector(20.f * Out, 0, 0)); break;
		default:
			Kick = FTransform(FRotator(0, bGo ? FMath::Lerp(-W.Arc * 0.5f, W.Arc * 0.5f, Ease) * FMath::Min(1.f, Recoil * 3.f) : 0.f, 0),
				FVector(Far * 0.7f * Out, 0, 0));
			break;
		}
		if (W.Shape == EScrapGunShape::Chainsaw) Kick = Kick * FTransform(FMath::VRand() * 1.2f);
	}
	const FTransform Gun = Kick * Base;
	DrawModel(Look.Model, Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Hubcap)
		DrawModel(EScrapModel::Hubcap, FTransform(FRotator(0, Now * 500.f, 0), FVector(20, 0, 5), FVector(1.f - 0.7f * Recoil)) * Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Saw)
		DrawModel(EScrapModel::SawBlade, FTransform(FRotator(0, Now * 1100.f, 0), FVector(18, 0, 5)) * Gun, P, bShadow);
	if (W.Shape == EScrapGunShape::Fist)
	{
		// The whole fist flies out and comes back.
		const float Out = 36.f * Recoil;
		Draw(EScrapShape::Cylinder, Base, FVector(4 + Out * 0.5f, 0, 0), FVector(9, 9, 14 + Out), FLinearColor(0.3f, 0.32f, 0.36f), 0,
			FRotator(90, 0, 0), bShadow);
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
		DrawLight(EScrapSprite::Star, At, 88.f * Big * Base.GetScale3D().X, C, 0.75f / FMath::Max(NearFade, 0.35f) * (Recoil - 0.6f) * 2.5f,
			FMath::Frac(Now * 7.3f));
		Draw(EScrapShape::Sphere, Base, FVector(Look.Muzzle + 6, 0, 2), FVector(16, 8, 8) * Big, C, 2.5f, NoTurn, false);
	}
}

/** One licking flame that always stands upright. Pos is its foot. */
void AScrapSwarm::DrawFlame(const FVector& Pos, float Wide, float Tall, float Strength, float Seed, bool bToxic)
{
	const FVector ToCamera = CameraPos - Pos;
	Strength *= FMath::Clamp((ToCamera.Size() - 90.f) / 420.f, 0.12f, 1.f);
	if (Strength < 0.02f) return;
	const FMatrix Turn = FRotationMatrix::MakeFromZY(ToCamera, FVector(0, 0, -1));
	FBatch& Batch = Batches[(static_cast<int32>(EScrapShape::Count) + static_cast<int32>(EScrapModel::Count)) * 2];
	Batch.Transforms.Add(FTransform(Turn.ToQuat(), Pos - Turn.GetUnitAxis(EAxis::Y) * Tall * 0.44f, FVector(Wide / 100.f, Tall / 100.f, 1.f)));
	const FLinearColor C = bToxic ? FLinearColor(0.35f, 1.f, 0.08f) : FLinearColor(1.f, 0.30f, 0.045f);
	Batch.Data.Append({ C.R, C.G, C.B, Strength, static_cast<float>(EScrapSprite::Flame),
		Seed * 7.31f + static_cast<float>(FMath::Fmod(GetWorld()->GetTimeSeconds(), 600.0)) });
}

void AScrapSwarm::DrawEverything()
{
	for (const FScrapEnemy& E : Enemies) DrawEnemy(E);
	DrawGadgets();
	DrawHazards();
	DrawWeather();
	DrawSpecial();
	for (const FScrapShot& S : Shots) DrawShot(S);
	DrawThreats();
	DrawFlashes();
	DrawDrops();
	DrawLeftovers();
	DrawMarkers();
}

/** The special that is running: the falling bomb, or a ring around the player. */
void AScrapSwarm::DrawSpecial()
{
	const UScrapRun* Run = Game->GetRun();
	if (BombFall > 0.f)
	{
		const float Left = BombFall / BombFallSeconds;
		FScrapPaint P;
		P.Paint = FLinearColor(0.75f, 0.06f, 0.03f);
		P.Accent = Hot;
		P.Glow = 2.f;
		DrawModel(
			EScrapModel::BombBody, FTransform(FRotator(180, 0, Left * 300.f), BombPos + FVector(0, 0, 260.f + 1500.f * Left), FVector(3.2f)), P);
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
				if (DefOf(E).Brain != EScrapBrain::Boss)
					DrawLight(EScrapSprite::Star, E.Pos + FVector(0, 0, HeightOf(E) + 12.f),
						RadiusOf(E) * (1.3f + 0.5f * FMath::Sin(Run->SpecialLeft * 14.f + E.Uid)), S->Color, 0.8f * Fade);
	}
}

void AScrapSwarm::DrawShot(const FScrapShot& S)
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
		Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(30, 26, 26), FLinearColor(0.05f, 0.1f, 0.16f), 0.4f,
			FRotator(S.Life * 400.f, 0, 0));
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
		for (int32 i = 0; i < 3; ++i)
			DrawLight(EScrapSprite::Ring, S.Pos - S.Vel.GetSafeNormal() * 34.f * i, 34.f - 7.f * i, S.Color, 0.9f - 0.25f * i);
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
		Draw(
			EScrapShape::Cube, Base, FVector::ZeroVector, FVector(Puffed * 0.35f), S.Color, 1.4f, FRotator(S.Life * 900.f, S.Life * 700.f, 0), false);
		DrawLight(EScrapSprite::Glow, S.Pos, Puffed * 3.f, S.Color, 0.25f);
		break;
	}
	case EScrapGunShape::Bow:
		Draw(EScrapShape::Cylinder, Base, FVector(-30, 0, 0), FVector(5, 5, 90), FLinearColor(0.45f, 0.3f, 0.15f), 0.2f, FRotator(90, 0, 0), false);
		Draw(EScrapShape::Cone, Base, FVector(20, 0, 0), FVector(14, 14, 28), S.Color, 1.2f, FRotator(-90, 0, 0), false);
		Halo(60, 0.35f);
		break;
	case EScrapGunShape::Minigun:
		Draw(EScrapShape::Cube, Base, FVector(-8, 0, 0), FVector(56, 4, 4), FLinearColor(1.f, 0.7f, 0.25f), 2.f, NoTurn, false);
		break;
	case EScrapGunShape::Fist: break; // the gun itself does the punching
	case EScrapGunShape::Needle:
		Draw(EScrapShape::Cone, Base, FVector::ZeroVector, FVector(7, 7, 44), S.Color, 1.6f, FRotator(-90, 0, 0), false);
		Halo(64, 0.45f);
		break;
	case EScrapGunShape::Sniper:
		Draw(EScrapShape::Cube, Base, FVector(-90, 0, 0), FVector(230, W * 0.6f, W * 0.6f), S.Color, 2.5f, NoTurn, false);
		Halo(120, 0.6f);
		break;
	case EScrapGunShape::Smg:
		Draw(EScrapShape::Cube, Base, FVector(-8, 0, 0), FVector(44, 4, 4), FLinearColor(1.f, 0.6f, 0.2f), 2.f, NoTurn, false);
		break;
	default:
		Draw(EScrapShape::Sphere, Base, FVector::ZeroVector, FVector(64, W * 0.8f, W * 0.8f), S.Color, 2.5f, NoTurn, false);
		Halo(60, 0.4f);
		break;
	}
}

/** Everything that is about to hurt the player: shots, circles on the floor and shockwaves. */
void AScrapSwarm::DrawThreats()
{
	for (const FScrapHostileShot& S : HostileShots)
	{
		const FLinearColor C(1.f, 0.08f, 0.25f);
		Draw(EScrapShape::Sphere, FTransform(S.Pos), FVector::ZeroVector, FVector(S.Radius * 2.1f), C, 1.4f, NoTurn, false);
		Draw(EScrapShape::Sphere, FTransform(S.Pos), FVector::ZeroVector, FVector(S.Radius * 2.7f, S.Radius * 2.7f, 5), FLinearColor(1.f, 0.6f, 0.7f),
			1.4f, NoTurn, false);
		DrawLight(EScrapSprite::Glow, S.Pos, S.Radius * 7.f, C, 0.55f);
		DrawMark(EScrapSprite::Scorch, S.Pos * FVector(1, 1, 0) + FVector(0, 0, 2.5f), S.Radius * 2.2f, FLinearColor::Black,
			0.35f); // shows where it is over the floor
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
			Draw(EScrapShape::Cube, Base, FVector(R.Radius, 0, Tall * 0.45f), FVector(20, 2 * PI * R.Radius / Pieces * 0.9f, Tall), C, 1.4f,
				FRotator(25, 0, 0), false);
		}
	}
}

/** Short lights: fireballs, rings that spread and lightning. */
void AScrapSwarm::DrawFlashes()
{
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
		DrawLight(EScrapSprite::Ring, W.Pos, W.Radius * 2.1f * (0.25f + 0.75f * FMath::Sqrt(A)), W.Color,
			0.8f * (1.f - A) * FMath::Min(1.f, 330.f / W.Radius), 0.f, true);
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
			Draw(EScrapShape::Cube, FTransform((Next - Last).Rotation(), (Next + Last) * 0.5f), FVector::ZeroVector,
				FVector(FVector::Dist(Last, Next), 5, 5), Beam.Color, 2.5f, NoTurn, false);
			Last = Next;
		}
		DrawLight(EScrapSprite::Star, Beam.B, 130, Beam.Color, 0.7f, FMath::FRand());
	}
}

/** What lies on the floor to pick up: bolts, repair kits and mystery boxes. */
void AScrapSwarm::DrawDrops()
{
	for (const FScrapDrop& D : Drops)
	{
		const FTransform Base(
			FRotator(0, D.Age * 160.f, 0), D.Pos + FVector(0, 0, FMath::Sin(D.Age * 4.f) * 4.f + 4.f), FVector(D.Value > 1 ? 1.35f : 1.f));
		FScrapPaint P;
		P.Glow = D.bLost ? 0.f : 1.f;
		if (D.bBox)
		{
			DrawModel(EScrapModel::MysteryBox, Base, P);
			DrawLight(EScrapSprite::Glow, D.Pos + FVector(0, 0, 28), 210, FLinearColor(0.7f, 0.2f, 1.f), 0.55f + 0.2f * FMath::Sin(D.Age * 5.f));
			continue;
		}
		DrawModel(
			D.bRepair ? EScrapModel::RepairKit : EScrapModel::BoltDrop, FTransform(FRotator(D.bRepair ? 0.f : 18.f, 0, 0)) * Base, P, D.bRepair);
		if (D.bRepair)
			DrawLight(EScrapSprite::Glow, D.Pos + FVector(0, 0, 22), 150, Mend, 0.4f + 0.12f * FMath::Sin(D.Age * 5.f));
		else if (!D.bLost)
			DrawLight(EScrapSprite::Glow, D.Pos, 66, FLinearColor(1.f, 0.5f, 0.06f), 0.28f);
	}
}

/** What is left behind for a moment: flying scraps, smoke and burnt floor. */
void AScrapSwarm::DrawLeftovers()
{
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
			Draw(EScrapShape::Cube, FTransform(D.Vel.Rotation(), D.Pos), FVector::ZeroVector,
				FVector(D.Size * (1.f + D.Vel.Size() * 0.004f), D.Size * 0.28f, D.Size * 0.28f) * Fade, D.Color, FMath::Min(D.Glow, 2.f), NoTurn,
				false);
		else
			Draw(EScrapShape::Cube, FTransform(D.Rot, D.Pos), FVector::ZeroVector, FVector(D.Size * 1.7f, D.Size, D.Size) * Fade, D.Color, 0.15f,
				NoTurn, false);
	}
	for (const FScrapPuff& P : Puffs)
	{
		const float A = P.Age / P.Life;
		DrawSmoke(P.Pos, P.Size * 2.4f * (0.6f + 0.8f * A), P.Color, 1.5f * (1.f - A), 0.f);
	}
	for (const FScrapScorch& S : Scorches)
		DrawMark(EScrapSprite::Scorch, S.Pos, S.Radius * 2.f, FLinearColor(0.012f, 0.010f, 0.010f),
			0.55f * FMath::Min(1.f, (ScorchSeconds - S.Age) * 0.5f), S.Turn);
}

/** Where the next evil clankers will appear, and the glow of the corner lamps. */
void AScrapSwarm::DrawMarkers()
{
	const UScrapBalance& B = UScrapBalance::Get();
	for (const FScrapMarker& M : Markers)
	{
		const float A = M.Age / FMath::Max(0.05f, B.SpawnWarningSeconds);
		const float Big = B.Enemies[M.Type].Radius * (M.bElite ? B.EliteScale : 1.f);
		DrawMark(EScrapSprite::Target, M.Pos + FVector(0, 0, 3.5f), Big * 3.4f + 40.f, M.bElite ? ElitePink : Danger,
			0.75f + 0.25f * FMath::Sin(A * 26.f), A);
	}
	// Halos round the corner lamps. Each map lights its own.
	const EScrapTrap Kind = Game->GetMap().Trap;
	const FLinearColor Lamp = Kind == EScrapTrap::Fire ? FLinearColor(1.f, 0.32f, 0.05f)
		: Kind == EScrapTrap::Toxic					   ? FLinearColor(0.75f, 1.f, 0.55f)
													   : FLinearColor(1.f, 0.55f, 0.2f);
	const float Corner = Game->GetArenaHalf() + 70.f;
	for (int32 i = 0; i < 4; ++i) DrawLight(EScrapSprite::Glow, FVector(i & 1 ? Corner : -Corner, i & 2 ? Corner : -Corner, 424), 900, Lamp, 0.36f);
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
		static const FLinearColor Paints[] = { Mine, { 0.6f, 0.12f, 0.03f }, { 0.75f, 0.75f, 0.72f }, { 0.08f, 0.08f, 0.1f },
			{ 0.22f, 0.3f, 0.08f } };
		static const FLinearColor Accents[] = { Cyan, { 1.f, 0.4f, 0.05f }, { 0.2f, 1.f, 0.35f }, { 1.f, 0.1f, 0.35f }, { 1.f, 0.8f, 0.1f } };
		const int32 Kind = static_cast<int32>(S.Kind);
		P.Paint = S.bServer ? FLinearColor(0.35f, 0.12f, 0.6f) : Paints[Kind];
		P.Accent = Accents[Kind];
		if (S.Kind == EScrapSentry::Medic)
			DrawReach(
				S.Pos + FVector(0, 0, 3), UScrapBalance::Get().Turrets[Kind].Range * 2.f, P.Accent, 0.09f, true); // it heals you anywhere in here
		DrawModel(EScrapModel::SentryBase, FTransform(FRotator(0, 45, 0), S.Pos), P);
		DrawModel(EScrapModel::SentryHead,
			FTransform(FRotator(0, S.Yaw, 0), S.Pos + FVector(0, 0, 88) - FRotator(0, S.Yaw, 0).Vector() * 8.f * S.Recoil), P);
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
		DrawLight(EScrapSprite::Glow, M.Pos + FVector(0, 0, 20), 70, M.Age < 0.7f ? FLinearColor(1.f, 0.7f, 0.1f) : Cyan,
			0.35f + 0.35f * FMath::Sin(M.Age * 8.f));
	}
	for (const FScrapPuddle& O : Puddles)
	{
		if (O.Kind != EScrapPool::Oil) continue; // see DrawHazards
		const float Fade = FMath::Min(1.f, (O.Seconds - O.Age) * 0.7f), Grow = FMath::Min(1.f, O.Age * 4.f);
		DrawMark(
			EScrapSprite::Scorch, O.Pos + FVector(0, 0, 2.2f), O.Radius * 2.5f * Grow, FLinearColor(0.012f, 0.006f, 0.02f), 0.95f * Fade, O.Turn);
		DrawLight(EScrapSprite::Ring, O.Pos + FVector(0, 0, 4), O.Radius * 2.f * Grow, FLinearColor(0.5f, 0.2f, 0.8f), 0.35f * Fade, 0.f, true);
	}
	const UScrapRun* Run = Game->GetRun();
	const int32 Blades = Game->GetPhase() == EScrapPhase::Combat ? FMath::RoundToInt(Run->GetPerk(EScrapPerk::Orbit)) : 0;
	P.Paint = P.Accent = FLinearColor(1.f, 0.7f, 0.2f);
	for (int32 i = 0; i < Blades; ++i)
		DrawModel(EScrapModel::SawBlade,
			FTransform(FRotator(0, OrbitTurn * 6.f, 0),
				Player->GetActorLocation() + FRotator(0, OrbitTurn + 360.f * i / Blades, 0).Vector() * OrbitRadius - FVector(0, 0, 25), FVector(2.f)),
			P);

	DrawChickens();
	for (const FScrapSlash& S : Slashes)
	{
		const float A = S.Age / 0.2f, Left = 1.f - A;
		if (S.Kind == EScrapMelee::Slam) continue; // it has a shockwave
		if (S.Kind == EScrapMelee::Thrust)
		{
			const FTransform At(FRotator(0, S.Yaw, 0), S.Pos);
			Draw(EScrapShape::Cube, At, FVector(S.Reach * (0.45f + 0.3f * A), 0, 0), FVector(S.Reach * 0.6f * Left, 7.f * Left, 7.f * Left), S.Color,
				2.f, NoTurn, false);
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
		const FTransform Base(
			FRotator(0, C.Yaw, 0), C.Pos + FVector(0, 0, (7.f * FMath::Abs(FMath::Sin(C.Step)) * Run01 + 16.f * C.Peck) * Size), FVector(Size));
		FRig P{ *this, Base };
		P.Paint.Paint = bFire ? FLinearColor(0.8f, 0.3f, 0.1f) : FLinearColor(0.68f, 0.68f, 0.72f);
		const bool bGold = i == 0 && Run->GetPerk(EScrapPerk::ChickenGold) > 0.f;
		if (bGold)
		{
			P.Paint.Paint = FLinearColor(1.f, 0.56f, 0.03f);
			DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(0, 0, 42)), 150.f, FLinearColor(1.f, 0.7f, 0.12f), 0.35f);
			const float Shine = FMath::Frac(Now * 0.8f);
			DrawLight(EScrapSprite::Star, Base.TransformPosition(FVector(10, 14, 62)), 55.f, FLinearColor(1.f, 0.9f, 0.5f),
				0.9f * FMath::Max(0.f, FMath::Sin(Shine * PI * 2.f)), Shine);
		}
		P.Paint.Accent = bLaser ? FLinearColor(1.f, 0.06f, 0.03f) : FLinearColor(1.f, 0.45f, 0.05f);
		P.Paint.Glow = bLaser ? 2.2f : 1.1f;
		const float Nod = 5.f * FMath::Sin(C.Step * 2.f) * Run01;
		P.Part(EScrapModel::ChickenBody, FVector(0, 0, 26),
			FRotator(-26.f * C.Peck + 2.f * FMath::Sin(Now * 3.f + i), 0, 4.f * FMath::Sin(C.Step) * Run01));
		P.Part(EScrapModel::ChickenHead, FVector(26 + Nod + 20.f * C.Peck, 0, 60 - 22.f * C.Peck),
			FRotator(-42.f * C.Peck, Run01 > 0.1f ? 0.f : 24.f * FMath::Sin(FMath::FloorToFloat(Now * 1.4f + i) * 2.3f), 0));
		for (const float S : { -1.f, 1.f })
			P.Part(EScrapModel::ChickenLeg, FVector(0, S * 9, 26), FRotator(38.f * FMath::Sin(C.Step + (S > 0 ? PI : 0.f)) * Run01, 0, 0));
		if (bLaser) DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(38, 0, 72)), 60.f, P.Paint.Accent, 0.6f);
		if (bFire) DrawLight(EScrapSprite::Glow, Base.TransformPosition(FVector(-6, 0, 40)), 130.f, Hot, 0.3f);
	}
	FScrapPaint P;
	for (const FScrapEgg& G : Eggs)
	{
		const float A = G.Age / 1.1f;
		P.Glow = 1.f + 2.5f * A;
		DrawModel(
			EScrapModel::Egg, FTransform(FRotator(8.f * FMath::Sin(G.Age * 38.f * A), 0, 0), G.Pos + FVector(0, 0, 17), FVector(1.2f + 0.3f * A)), P);
		DrawLight(EScrapSprite::Glow, G.Pos + FVector(0, 0, 25), 80.f, Hot, 0.2f + 0.6f * A);
	}
	if (Game->GetPhase() == EScrapPhase::Combat && Run->GetPerk(EScrapPerk::Crowd) > 0.f)
	{
		// Clicks faster and shines brighter the closer they get.
		const float Hot2 = FMath::Min(Run->Nearby, UScrapRun::MostNearby) / static_cast<float>(UScrapRun::MostNearby);
		const float Click = FMath::Frac(Now * (0.6f + 2.4f * Hot2));
		DrawLight(EScrapSprite::Ring, Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, 0, 4), CrowdRadius * 2.f * Click,
			FLinearColor(0.45f, 1.f, 0.1f), (0.10f + 0.28f * Hot2) * (1.f - Click), 0.f, true);
	}
	if (Game->GetPhase() == EScrapPhase::Combat && Run->GetPerk(EScrapPerk::Aura) > 0.f)
		DrawReach(Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, 0, 4), AuraRadius * 2.f, FLinearColor(0.3f, 0.7f, 1.f), 0.02f,
			false); // barely visible, on purpose
}

void AScrapSwarm::FlushBatches()
{
	static const TCHAR* Shapes[] = { TEXT("Cube"), TEXT("Sphere"), TEXT("Cylinder"), TEXT("Cone") };
	auto Material = [](const TCHAR* Name)
	{ return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name)); };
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
			C->SetStaticMesh(bShape ? Basic(Shapes[i / 2])
					: bSprite		? Basic(TEXT("Plane"))
									: ScrapModels::LoadFor(Theme, ScrapModels::Name(static_cast<EScrapModel>(i / 2 - NumShapes))));
			C->SetMaterial(0,
				Material(bShape			  ? TEXT("M_ScrapInstanced")
						: i == LightBatch ? TEXT("M_ScrapLight")
						: i >= MarkBatch  ? TEXT("M_ScrapMark")
										  : TEXT("M_ScrapModel")));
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
			Extra.Init(FTransform(FQuat::Identity, Hidden, FVector::ZeroVector),
				FMath::Max(8, FMath::Max(Needed - C->GetInstanceCount(), C->GetInstanceCount() / 2)));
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
