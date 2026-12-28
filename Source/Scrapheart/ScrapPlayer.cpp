#include "ScrapPlayer.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"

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
}

void AScrapPlayer::ToggleView()
{
	bFirstPerson = !bFirstPerson;
	if (bFirstPerson && Controller) Controller->SetControlRotation(FRotator(0, BodyYaw, 0));
}

void AScrapPlayer::SetFirstPerson(bool bOn)
{
	if (bFirstPerson != bOn) ToggleView();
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
	const UScrapSave& Save = UScrapSave::Get();
	const float Scale = 2.5f * Save.MouseSensitivity;
	FRotator R = Controller->GetControlRotation();
	R.Yaw += Delta.X * Scale;
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + Delta.Y * Scale * (Save.bInvertY ? -1.f : 1.f)), -85.f, 85.f);
	Controller->SetControlRotation(R);
}

void AScrapPlayer::NotifyHitLanded(bool bKill)
{
	HitMarker = 1.f;
	if (bKill) KillMarker = 1.f;
}

void AScrapPlayer::NotifyHurt(const FVector& From)
{
	HurtFlash = 1.f;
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
	if (GetCharacterMovement()->IsMovingOnGround()) WalkCycle += Vel.Size() * Dt * 0.02f;

	AScrapGameMode* Game = GetGame();
	if (!Game || !Game->GetRun()) return;
	GetCharacterMovement()->MaxWalkSpeed = Game->GetRun()->GetMoveSpeed();
	GetCharacterMovement()->JumpZVelocity = UScrapBalance::Get().JumpSpeed;

	if (bFirstPerson) BodyYaw = GetControlRotation().Yaw;
	else if (Vel.SizeSquared() > 900.f) BodyYaw = FMath::FixedTurn(BodyYaw, Vel.Rotation().Yaw, 720.f * Dt);

	TickWeapons(Dt);
}

FTransform AScrapPlayer::WeaponTransform(int32 Index, bool bFirstPersonPose) const
{
	if (bFirstPersonPose)
	{
		// Two in hand, the rest fanned along the bottom edge so they never cover the view.
		static const FVector Slots[] = { {50, 17, -17}, {50, -17, -17}, {50, 31, -19}, {50, -31, -19}, {50, 44, -14}, {50, -44, -14} };
		const FVector Slot = Slots[Index % UE_ARRAY_COUNT(Slots)];
		const FVector Sway(0, FMath::Sin(WalkCycle) * 1.2f, FMath::Abs(FMath::Cos(WalkCycle)) * 1.4f);
		return FTransform(FRotator::ZeroRotator, Slot + Sway, FVector(0.6f)) * FTransform(GetControlRotation(), GetEyeLocation());
	}
	const AScrapGameMode* Game = GetGame();
	const int32 Count = FMath::Max(1, Game && Game->GetRun() ? Game->GetRun()->Weapons.Num() : 1);
	const float Angle = BodyYaw + (Count == 1 ? 50.f : 360.f * Index / Count + 50.f);
	const FVector Pos = GetActorLocation() + FRotator(0, Angle, 0).Vector() * 78.f + FVector(0, 0, 14.f + FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f + Index) * 4.f);
	return FTransform(GunAims.IsValidIndex(Index) ? GunAims[Index] : FRotator(0, BodyYaw, 0), Pos);
}

void AScrapPlayer::TickWeapons(float Dt)
{
	AScrapGameMode* Game = GetGame();
	UScrapRun* Run = Game->GetRun();
	AScrapSwarm* Swarm = Game->GetSwarm();
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 Num = Run->Weapons.Num();
	while (Cooldowns.Num() < Num) Cooldowns.Add(0.12f * Cooldowns.Num()); // staggered so guns do not fire as one
	Cooldowns.SetNum(Num);
	Recoils.SetNumZeroed(Num);
	// SetNum would leave new rotators uninitialised.
	while (GunAims.Num() < Num) GunAims.Add(FRotator(0, BodyYaw, 0));
	GunAims.SetNum(Num);

	const FVector Eye = GetEyeLocation();
	const FVector ViewDir = GetControlRotation().Vector();
	FVector AimPoint = FVector::ZeroVector;
	if (bFirstPerson)
	{
		// Guns converge on whatever is under the crosshair.
		bool bHit = false;
		float Dist = Swarm->RayToEnemy(Eye, ViewDir, 6000.f, bHit);
		if (!bHit && ViewDir.Z < -0.02f) Dist = FMath::Min(Dist, Eye.Z / -ViewDir.Z);
		AimPoint = Eye + ViewDir * FMath::Max(Dist, 180.f);
	}

	for (int32 i = 0; i < Num; ++i)
	{
		Cooldowns[i] -= Dt;
		Recoils[i] = FMath::Max(0.f, Recoils[i] - Dt * 7.f);
		const FScrapWeaponDef* W = B.FindWeapon(Run->Weapons[i].Id);
		if (!W || Game->GetPhase() != EScrapPhase::Combat) continue;

		FVector Muzzle, Dir;
		float RangeScale = 1.f;
		if (bFirstPerson)
		{
			if (!bFireHeld) continue;
			Muzzle = WeaponTransform(i, true).TransformPosition(FVector(38, 0, 0));
			Dir = (AimPoint - Muzzle).GetSafeNormal();
			RangeScale = B.FirstPersonRangeMultiplier;
			GunAims[i] = GetControlRotation();
		}
		else
		{
			const FVector From = WeaponTransform(i, false).GetLocation();
			const FScrapEnemy* Target = Swarm->FindNearest(GetActorLocation(), W->Range * Run->GetRangeMultiplier());
			if (!Target) { GunAims[i] = FMath::RInterpTo(GunAims[i], FRotator(0, BodyYaw, 0), Dt, 8.f); continue; }
			// Lead the target so shots meet moving enemies.
			const FVector Center = Swarm->EnemyCenter(*Target);
			const FVector Aim = Center + Target->Vel * (FVector::Dist(From, Center) / W->ProjectileSpeed);
			Dir = (Aim - From).GetSafeNormal();
			GunAims[i] = Dir.Rotation();
			Muzzle = From + Dir * 38.f;
		}
		if (Cooldowns[i] > 0.f) continue;
		Cooldowns[i] = W->Cooldown * Run->GetCooldownMultiplier() * FMath::FRandRange(0.95f, 1.05f);
		Recoils[i] = 1.f;
		Swarm->Fire(Muzzle, Dir, *W, Run->Weapons[i].Tier, RangeScale);
	}
}

void AScrapPlayer::DrawSelf(AScrapSwarm& Swarm)
{
	const AScrapGameMode* Game = GetGame();
	const UScrapRun* Run = Game ? Game->GetRun() : nullptr;
	if (!Run || Run->HP <= 0.f) return;
	const UScrapBalance& B = UScrapBalance::Get();

	const bool bShowHands = ViewBlend > 0.9f;
	if (!bShowHands)
	{
		const FLinearColor Shell = Run->GetCharacter().Shell, Trim = Run->GetCharacter().Trim, Dark(0.04f, 0.045f, 0.06f), Heart(1.f, 0.3f, 0.06f);
		const float Bob = FMath::Abs(FMath::Sin(WalkCycle)) * 6.f;
		const FTransform Base(FRotator(0, BodyYaw, 0), GetActorLocation() - FVector(0, 0, GetHalfHeight()));
		const FTransform Upper(FRotator(0, BodyYaw, 0), GetActorLocation() - FVector(0, 0, GetHalfHeight() - Bob));
		for (const float Side : { -1.f, 1.f })
		{
			const float Stride = FMath::Sin(WalkCycle) * 16.f * Side;
			Swarm.Draw(EScrapShape::Cube, Base, FVector(Stride, Side * 17, 12), FVector(34, 18, 24), Dark);
			Swarm.Draw(EScrapShape::Sphere, Upper, FVector(26, Side * 14, 122), FVector(15), FLinearColor(0.5f, 0.95f, 1.f), 6.f);
			Swarm.Draw(EScrapShape::Cylinder, Upper, FVector(0, Side * 34, 120), FVector(20, 20, 10), Trim, 0.f, FRotator(0, 0, 90));
		}
		Swarm.Draw(EScrapShape::Cube, Upper, FVector(0, 0, 58), FVector(46, 58, 62), Shell);
		Swarm.Draw(EScrapShape::Cube, Upper, FVector(0, 0, 88), FVector(50, 62, 8), Trim);
		Swarm.Draw(EScrapShape::Cylinder, Upper, FVector(24, 0, 62), FVector(24, 24, 6), Heart, 4.f + 2.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.f), FRotator(90, 0, 0));
		Swarm.Draw(EScrapShape::Cube, Upper, FVector(0, 0, 120), FVector(50, 58, 42), Shell);
		Swarm.Draw(EScrapShape::Cylinder, Upper, FVector(-8, 14, 152), FVector(4, 4, 26), Dark);
		Swarm.Draw(EScrapShape::Sphere, Upper, FVector(-8, 14, 166), FVector(10), Heart, 5.f);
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
}
