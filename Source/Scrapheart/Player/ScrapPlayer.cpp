#include "ScrapPlayer.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScrapAudio.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"

namespace
{
	/** The robot faces the sun on the menu, with the camera in front of it. */
	constexpr float MenuYaw = -145.f;
}

AScrapPlayer::AScrapPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 80.f);
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxAcceleration = 6500.f;
	M->BrakingDecelerationWalking = 5200.f;
	M->GroundFriction = 9.f;
	M->AirControl = 0.7f;
	M->GravityScale = 1.4f;
	M->bOrientRotationToMovement = false;
	GetMesh()->SetComponentTickEnabled(false);
}

void AScrapPlayer::BeginPlay()
{
	Super::BeginPlay();
	CameraFocus = GetActorLocation();
}

AScrapGameMode* AScrapPlayer::GetGame() const { return GetWorld()->GetAuthGameMode<AScrapGameMode>(); }
float AScrapPlayer::GetRadius() const { return GetCapsuleComponent()->GetScaledCapsuleRadius(); }
float AScrapPlayer::GetHalfHeight() const { return GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
FVector AScrapPlayer::GetEyeLocation() const { return GetActorLocation() + FVector(0, 0, 55); }

void AScrapPlayer::ResetForRound()
{
	SetActorLocation(FVector(0, 0, GetHalfHeight() + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	Cooldowns.Reset();
	bFireHeld = false;
	HurtFlash = 0.f;
	Shake = 0.f;
	Flinch = FVector::ZeroVector;
}

void AScrapPlayer::SetFirstPerson(bool bOn)
{
	if (bFirstPerson == bOn) return;
	bFirstPerson = bOn;
	if (bFirstPerson && Controller) Controller->SetControlRotation(FRotator(0, BodyYaw, 0));
}

void AScrapPlayer::Move(const FVector2D& Axis)
{
	const float Yaw = bFirstPerson ? GetControlRotation().Yaw : 0.f;
	const FVector Dir = FRotator(0, Yaw, 0).RotateVector(FVector(Axis.Y, Axis.X, 0));
	AddMovementInput(Dir.GetClampedToMaxSize(1.f));
}

void AScrapPlayer::Look(const FVector2D& Delta)
{
	if (!bFirstPerson || !Controller) return;
	const float Scale = 2.5f * UScrapSave::Get().MouseSensitivity;
	Turn(Delta.X * Scale, Delta.Y * Scale);
}

void AScrapPlayer::LookStick(const FVector2D& Stick)
{
	if (!bFirstPerson || !Controller) return;
	// Squared, so small pushes aim finely, and slower over a target so it is easier to stay on.
	const float Scale = 235.f * UScrapSave::Get().StickSpeed * Stick.Size() * (bOnTarget ? 0.55f : 1.f) * GetWorld()->GetDeltaSeconds() /
		(GetGame() ? GetGame()->GetSteps() : 1); // looking does not speed up with the game
	// The engine turns this stick upside down on its way here (FSceneViewport::OnAnalogValueChanged), so turn it back: up looks up.
	Turn(Stick.X * Scale, -Stick.Y * Scale * 0.7f);
}

void AScrapPlayer::Turn(float Yaw, float Pitch)
{
	FRotator R = Controller->GetControlRotation();
	R.Yaw += Yaw;
	// Normalized before adding: after a long frame the step can be more than half a circle, and must not come out on the other side.
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + Pitch * (UScrapSave::Get().bInvertY ? -1.f : 1.f), -85.f, 85.f);
	Controller->SetControlRotation(R);
}

void AScrapPlayer::NotifyHitLanded(bool bKill)
{
	HitMarker = 1.f;
	if (bKill) KillMarker = 1.f;
}

void AScrapPlayer::AddShake(float Amount)
{
	Shake = FMath::Min(1.3f, FMath::Max(Shake, Amount));
	AScrapController* PC = Cast<AScrapController>(Controller);
	if (PC && PC->IsUsingPad() && Amount > 0.25f && UScrapSave::Get().bCameraShake)
		PC->PlayDynamicForceFeedback(FMath::Min(1.f, Amount), 0.18f, true, true, true, true);
}

void AScrapPlayer::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	Squash = -0.22f;
	AScrapAudio::Play(this, "Jump");
	if (AScrapGameMode* Game = GetGame(); Game && Game->GetRun() && Game->GetPhase() == EScrapPhase::Combat) Game->GetRun()->Count("Jumps");
}

void AScrapPlayer::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const AScrapGameMode* Game = GetGame();
	if (!Game || Game->GetPhase() != EScrapPhase::Combat || Game->GetPhaseTime() < 0.3f) return;
	Squash = 0.28f;
	AScrapAudio::Play(this, "Land");
	Game->GetSwarm()->Puff(GetActorLocation() - FVector(0, 0, GetHalfHeight() - 8.f), 4, 230.f, 26.f, FLinearColor(0.17f, 0.13f, 0.10f));
}

void AScrapPlayer::NotifyHurt(const FVector& From, float Part)
{
	HurtFlash = 1.f;
	Flinch = (GetActorLocation() - From).GetSafeNormal2D() * FMath::Min(1.6f, 0.8f + 3.f * Part);
	const float ViewYaw = bFirstPerson ? GetControlRotation().Yaw : 0.f;
	HurtAngle = FRotator::NormalizeAxis((From - GetActorLocation()).Rotation().Yaw - ViewYaw);
}

void AScrapPlayer::Tick(float Dt)
{
	Super::Tick(Dt);
	HitMarker = FMath::Max(0.f, HitMarker - Dt * 6.f);
	KillMarker = FMath::Max(0.f, KillMarker - Dt * 4.f);
	HurtFlash = FMath::Max(0.f, HurtFlash - Dt * 1.8f);
	ViewBlend = FMath::FInterpConstantTo(ViewBlend, bFirstPerson ? 1.f : 0.f, Dt, 3.2f);
	CameraFocus = FMath::VInterpTo(CameraFocus, GetActorLocation(), Dt, 12.f);

	const FVector Vel = GetVelocity() * FVector(1, 1, 0);
	const float Before = WalkCycle;
	if (GetCharacterMovement()->IsMovingOnGround()) WalkCycle += Vel.Size() * Dt * 0.02f;
	if (FMath::FloorToInt(WalkCycle / PI) != FMath::FloorToInt(Before / PI))
		AScrapAudio::Play(this, FMath::FloorToInt(WalkCycle / PI) % 2 ? "Step1" : "Step2");
	Stride = FMath::FInterpTo(Stride, FMath::Min(1.f, Vel.Size() / 400.f), Dt, 12.f);
	Squash = FMath::FInterpTo(Squash, 0.f, Dt, 9.f);
	Shake = FMath::Max(0.f, Shake - Dt * 2.2f);
	Flinch *= FMath::Exp(-9.f * Dt);

	AScrapGameMode* Game = GetGame();
	if (!Game || !Game->GetRun()) return;
	const bool bMenu = Game->GetPhase() == EScrapPhase::MainMenu;
	MenuBlend = FMath::FInterpConstantTo(MenuBlend, bMenu ? 1.f : 0.f, Dt, bMenu ? 100.f : 1.5f);
	if (bMenu) BodyYaw = MenuYaw + 18.f + 9.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f);
	GetCharacterMovement()->MaxWalkSpeed = Game->GetRun()->GetMoveSpeed() * Game->GetSwarm()->GetPlayerSlow();
	if (Game->GetPhase() == EScrapPhase::Combat) Game->GetRun()->Count("Metres", Vel.Size() * Dt / 100.f);
	Game->GetRun()->bStandingStill = Vel.SizeSquared() < 900.f;
	// Running into a wall is not standing still either.
	Game->GetRun()->bWalking = !GetPendingMovementInputVector().IsNearlyZero(0.05f) || !GetLastMovementInputVector().IsNearlyZero(0.05f);
	Lowered = FMath::FInterpConstantTo(Lowered, Game->GetRun()->CanAttack() ? 0.f : 1.f, Dt, 9.f);
	GetCharacterMovement()->JumpZVelocity = UScrapBalance::Get().JumpSpeed;

	if (bMenu)
	{
	} // the menu poses the robot
	else if (bFirstPerson)
		BodyYaw = GetControlRotation().Yaw;
	else if (Vel.SizeSquared() > 900.f)
		BodyYaw = FMath::FixedTurn(BodyYaw, Vel.Rotation().Yaw, 720.f * Dt);

	const int32 Steps = Game->GetSteps();
	for (int32 i = 0; i < Steps; ++i) TickWeapons(Dt / Steps);
}

FTransform AScrapPlayer::WeaponTransform(int32 Index, bool bFirstPersonPose) const
{
	if (bFirstPersonPose)
	{
		// Two in hand, the rest fanned along the bottom edge so they never cover the view.
		static const FVector Slots[] = { { 52, 17, -17 }, { 52, -17, -17 }, { 52, 31, -20 }, { 52, -31, -20 }, { 50, 44, -17 }, { 50, -44, -17 },
			{ 58, 24, -30 }, { 58, -24, -30 }, { 58, 38, -32 }, { 58, -38, -32 }, { 58, 52, -30 }, { 58, -52, -30 } };
		const FVector Slot = Slots[Index % UE_ARRAY_COUNT(Slots)];
		const FVector Sway(0, FMath::Sin(WalkCycle) * 1.2f, FMath::Abs(FMath::Cos(WalkCycle)) * 1.4f);
		// Bulky guns are held a little smaller and lower.
		const UScrapRun* Run = GetGame() ? GetGame()->GetRun() : nullptr;
		const FScrapWeaponDef* W = Run && Run->Weapons.IsValidIndex(Index) ? UScrapBalance::Get().FindWeapon(Run->Weapons[Index].Id) : nullptr;
		const bool bBulky = W &&
			(W->Shape == EScrapGunShape::Launcher || W->Shape == EScrapGunShape::Flame || W->Shape == EScrapGunShape::Welder ||
				W->Shape == EScrapGunShape::Minigun || W->Shape == EScrapGunShape::Rocket || W->IsMelee());
		return FTransform(FRotator(-22.f * Lowered, 0, 0), Slot + Sway - FVector(0, 0, (bBulky ? 3.f : 0.f) + 7.f * Lowered),
				   FVector(bBulky ? 0.38f : 0.5f)) *
			FTransform(GetControlRotation(), GetEyeLocation());
	}
	const AScrapGameMode* Game = GetGame();
	const int32 Count = FMath::Max(1, Game && Game->GetRun() ? Game->GetRun()->Weapons.Num() : 1);
	const float Angle = BodyYaw + (Count == 1 ? 50.f : 360.f * Index / Count + 50.f);
	const FVector Pos = GetActorLocation() + FRotator(0, Angle, 0).Vector() * (Count > 6 ? 104.f : 78.f) +
		FVector(0, 0, 14.f + FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f + Index) * 4.f);
	return FTransform(GunAims.IsValidIndex(Index) ? GunAims[Index] : FRotator(0, BodyYaw, 0), Pos);
}

void AScrapPlayer::TickWeapons(float Dt)
{
	constexpr float PropNear = 250.f; // this close to a data center, weapons go for it
	AScrapGameMode* Game = GetGame();
	UScrapRun* Run = Game->GetRun();
	AScrapSwarm* Swarm = Game->GetSwarm();
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 Num = Run->Weapons.Num();
	auto NextShotIn = [&](const FScrapWeaponDef& W)
	{
		return (Game->HasRapidFire() ? FMath::Min(B.RapidFireCooldown, W.Cooldown) : W.Cooldown * Run->GetCooldownMultiplier()) *
			FMath::FRandRange(0.95f, 1.05f);
	};
	while (Cooldowns.Num() < Num) Cooldowns.Add(0.12f * Cooldowns.Num()); // staggered so guns do not fire as one
	Cooldowns.SetNum(Num);
	Recoils.SetNumZeroed(Num);
	// SetNum would leave new rotators uninitialised.
	while (GunAims.Num() < Num) GunAims.Add(FRotator(0, BodyYaw, 0));
	GunAims.SetNum(Num);

	const FVector Eye = GetEyeLocation();
	const FVector ViewDir = GetControlRotation().Vector();
	const bool bAuto = UScrapSave::Get().bAutoFire;
	FVector AimPoint = FVector::ZeroVector;
	float NearestAhead = MAX_flt;
	bOnTarget = false;
	if (bFirstPerson && bAuto)
	{
		// Auto-fire waits for something ahead, instead of shooting at an empty yard.
		for (const FScrapEnemy& E : Swarm->GetEnemies())
		{
			const FVector To = Swarm->EnemyCenter(E) - Eye;
			if (!E.bHidden && (To.GetSafeNormal() | ViewDir) > 0.7f) NearestAhead = FMath::Min(NearestAhead, To.Size() - Swarm->RadiusOf(E));
		}
	}
	if (bFirstPerson)
	{
		// Guns converge on whatever is under the crosshair.
		bool bHit = false;
		float Dist = Swarm->RayToEnemy(Eye, ViewDir, 6000.f, bHit);
		bOnTarget = bHit;
		if (!bHit && ViewDir.Z < -0.02f) Dist = FMath::Min(Dist, Eye.Z / -ViewDir.Z);
		AimPoint = Eye + ViewDir * FMath::Max(Dist, 180.f);
	}

	for (int32 i = 0; i < Num; ++i)
	{
		Cooldowns[i] -= Dt;
		if (Game->HasRapidFire()) Cooldowns[i] = FMath::Min(Cooldowns[i], B.RapidFireCooldown); // no waiting for the last slow shot
		const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id);
		Recoils[i] = FMath::Max(0.f, Recoils[i] - Dt * (W && W->IsMelee() ? 4.5f : 7.f)); // a swing takes longer to see
		if (!W || Game->GetPhase() != EScrapPhase::Combat) continue;
		if (!Run->CanAttack())
		{
			// Guns point at the floor until it stops. They still get ready on the way.
			if (Recoils[i] <= 0.3f) GunAims[i] = FMath::RInterpTo(GunAims[i], FRotator(-32.f, BodyYaw, 0), Dt, 14.f);
			continue;
		}

		if (W->IsMelee())
		{
			// Half of the range bonus, and a little extra in first person, where reach is hard to judge.
			const float Reach = Run->GetWeaponReach(*W) * (bFirstPerson ? 1.2f : 1.f);
			FVector Way = ViewDir;
			if (bFirstPerson)
			{
				GunAims[i] = GetControlRotation();
				if (!bFireHeld && NearestAhead > Reach) continue;
			}
			else
			{
				const FScrapEnemy* Target = Swarm->FindNearest(GetActorLocation(), Reach, PropNear);
				if (!Target)
				{
					if (Recoils[i] <= 0.f) GunAims[i] = FMath::RInterpTo(GunAims[i], FRotator(0, BodyYaw, 0), Dt, 8.f);
					continue;
				}
				Way = (Target->Pos - GetActorLocation()).GetSafeNormal2D();
				if (Recoils[i] <= 0.3f) GunAims[i] = Way.Rotation();
			}
			if (Cooldowns[i] > 0.f) continue;
			Cooldowns[i] = NextShotIn(*W);
			Recoils[i] = 1.f;
			Swarm->Strike(GetActorLocation(), Way, *W, Run->Weapons[i].Tier, Reach, i);
			if (Game->GetPhase() != EScrapPhase::Combat) return; // that was the boss
			continue;
		}

		FVector Muzzle, Dir;
		float RangeScale = 1.f;
		if (bFirstPerson)
		{
			if (!bFireHeld && NearestAhead > W->Range * Run->GetRangeMultiplier() * B.FirstPersonRangeMultiplier) continue;
			Muzzle = WeaponTransform(i, true).TransformPosition(FVector(38, 0, 0));
			Dir = (AimPoint - Muzzle).GetSafeNormal();
			RangeScale = B.FirstPersonRangeMultiplier;
			GunAims[i] = GetControlRotation();
		}
		else
		{
			const FVector From = WeaponTransform(i, false).GetLocation();
			const FScrapEnemy* Target = Swarm->FindNearest(GetActorLocation(), W->Range * Run->GetRangeMultiplier(), PropNear);
			if (!Target)
			{
				GunAims[i] = FMath::RInterpTo(GunAims[i], FRotator(0, BodyYaw, 0), Dt, 8.f);
				continue;
			}
			// Lead the target so shots meet moving enemies.
			const FVector Center = Swarm->EnemyCenter(*Target);
			const FVector Aim = Center + Target->Vel * (FVector::Dist(From, Center) / W->ProjectileSpeed);
			Dir = (Aim - From).GetSafeNormal();
			GunAims[i] = Dir.Rotation();
			Muzzle = From + Dir * 38.f;
		}
		if (Cooldowns[i] > 0.f) continue;
		Cooldowns[i] = NextShotIn(*W);
		Recoils[i] = 1.f;
		Swarm->Fire(Muzzle, Dir, *W, Run->Weapons[i].Tier, RangeScale, i);
	}
}

void AScrapPlayer::DrawSelf(AScrapSwarm& Swarm)
{
	const AScrapGameMode* Game = GetGame();
	const UScrapRun* Run = Game ? Game->GetRun() : nullptr;
	if (!Run || Run->HP <= 0.f) return;
	const UScrapBalance& B = UScrapBalance::Get();

	const bool bShowHands = ViewBlend > 0.9f && MenuBlend < 0.1f;
	if (!bShowHands)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		FScrapPaint P;
		P.Paint = Run->GetCharacter().Shell;
		P.Accent = Run->GetCharacter().Trim;
		P.Flash = HurtFlash * 0.55f;
		P.Glow = 1.05f + 0.25f * FMath::Sin(Now * 5.f); // the heart beats
		const bool bAir = GetCharacterMovement()->IsFalling();
		const float Bob = FMath::Abs(FMath::Sin(WalkCycle)) * 6.f * Stride + 1.5f * FMath::Sin(Now * 2.4f) * (1.f - Stride);
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetHalfHeight());
		const FRotator Facing(0, BodyYaw, 0);
		// Lean into the direction of travel, whichever way the robot faces.
		const FVector Way = Facing.UnrotateVector(GetVelocity() * FVector(1, 1, 0)) / 620.f;
		const FTransform Base(Facing, Feet);
		const FVector Shape(1.f + Squash * 0.6f, 1.f + Squash * 0.6f, 1.f - Squash);
		const FVector Back = Facing.UnrotateVector(Flinch);
		const FTransform Upper(FRotator(Way.X * -8.f - Back.X * 17.f, 0, Way.Y * 8.f + Back.Y * 17.f + FMath::Sin(WalkCycle) * 3.f * Stride),
			FVector(Back.X * 13.f, Back.Y * 13.f, Bob), Shape);
		const bool bOwn = Run->GetCharacter().bOwnBody;
		if (ModelsFor != Run->CharacterId)
		{
			ModelsFor = Run->CharacterId;
			BodyModel = ScrapModels::Find(TEXT("Char_") + ModelsFor.ToString());
			FootModel = bOwn ? ScrapModels::Find(TEXT("Foot_") + ModelsFor.ToString()) : EScrapModel::BotFoot;
		}
		if (!bOwn) Swarm.DrawModel(EScrapModel::BotBody, Upper * Base, P);
		Swarm.DrawModel(BodyModel, Upper * Base, P);
		for (const float Side : { -1.f, 1.f })
		{
			const float Swing = FMath::Sin(WalkCycle) * Side * Stride;
			const float Lift = FMath::Max(0.f, FMath::Cos(WalkCycle) * Side) * 9.f * Stride;
			const FTransform Foot(FRotator(bAir ? -24.f : Swing * 16.f, bOwn ? Side * 14.f : 0.f, 0),
				FVector(bAir ? -8.f * Side : Swing * 17.f, Side * (bOwn ? 25.f : 14.f), 30.f + (bAir ? 4.f : Lift)));
			Swarm.DrawModel(FootModel, Foot * Base, P);
		}
	}
	for (int32 i = 0; i < Run->Weapons.Num(); ++i)
	{
		const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id);
		if (W) Swarm.DrawGun(WeaponTransform(i, bShowHands), *W, Run->Weapons[i].Tier, Recoils.IsValidIndex(i) ? Recoils[i] : 0.f, !bShowHands);
	}
}

void AScrapPlayer::CalcCamera(float DeltaTime, FMinimalViewInfo& Out)
{
	const UScrapBalance& B = UScrapBalance::Get();
	const FRotator TopRot(B.TopDownPitch, 0, 0);
	const FVector TopPos = FVector(CameraFocus.X, CameraFocus.Y, 60.f) - TopRot.Vector() * B.TopDownDistance;
	const float A = FMath::InterpEaseInOut(0.f, 1.f, ViewBlend, 2.f);

	Out.ProjectionMode = ECameraProjectionMode::Perspective;
	Out.Location = FMath::Lerp(TopPos, GetEyeLocation(), A);
	Out.Rotation = FQuat::Slerp(TopRot.Quaternion(), GetControlRotation().Quaternion(), A).Rotator();
	Out.FOV = FMath::Lerp(60.f, UScrapSave::Get().FieldOfView, A);

	const float Now = GetWorld()->GetTimeSeconds();
	if (MenuBlend > 0.f)
	{
		// Close up, with the robot to the right of the buttons.
		const float M = FMath::InterpEaseInOut(0.f, 1.f, MenuBlend, 2.f);
		const float Around = MenuYaw + 4.f * FMath::Sin(Now * 0.23f);
		const FVector Spot =
			FVector(GetActorLocation().X, GetActorLocation().Y, 104.f + 5.f * FMath::Sin(Now * 0.31f)) + FRotator(0, Around, 0).Vector() * 350.f;
		Out.Location = FMath::Lerp(Out.Location, Spot, M);
		Out.Rotation = FQuat::Slerp(Out.Rotation.Quaternion(), FRotator(-1.f, Around + 180.f - 17.f, 0).Quaternion(), M).Rotator();
		Out.FOV = FMath::Lerp(Out.FOV, 60.f, M);
	}
	if (Shake > 0.f && UScrapSave::Get().bCameraShake)
	{
		const float S = Shake * Shake;
		auto Wave = [Now](float Seed) { return FMath::PerlinNoise1D(Now * 17.f + Seed); };
		Out.Location += Out.Rotation.RotateVector(FVector(0, Wave(3.f), Wave(29.f))) * S * FMath::Lerp(46.f, 7.f, A);
		Out.Rotation += FRotator(Wave(51.f) * 2.2f, Wave(77.f) * 2.2f, Wave(101.f) * 3.2f) * S * FMath::Lerp(0.5f, 1.f, A);
	}
}
