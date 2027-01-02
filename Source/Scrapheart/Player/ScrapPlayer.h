#pragma once

#include "GameFramework/Character.h"
#include "ScrapModels.h"
#include "ScrapPlayer.generated.h"

class AScrapGameMode;
class AScrapSwarm;

UCLASS()
class SCRAPHEART_API AScrapPlayer : public ACharacter
{
	GENERATED_BODY()

public:
	AScrapPlayer();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;

	/** Chosen before a run and kept until it ends. */
	void SetFirstPerson(bool bOn);
	bool IsFirstPerson() const { return bFirstPerson; }
	void Move(const FVector2D& Axis);
	void Look(const FVector2D& Delta);
	/** Right stick, from -1 to 1 on each axis. */
	void LookStick(const FVector2D& Stick);
	void SetFireHeld(bool bHeld) { bFireHeld = bHeld; }
	/** Back to the middle of the arena with guns ready. */
	void ResetForRound();

	/** Called by the swarm each frame, once everything has moved. */
	void DrawSelf(AScrapSwarm& Swarm);
	/** Pulls the body along the floor. Walls still stop it. */
	void Drag(const FVector& Step) { AddActorWorldOffset(Step * FVector(1, 1, 0), true); }
	void NotifyHitLanded(bool bKill);
	/** Part is the share of all its health that it cost. */
	void NotifyHurt(const FVector& From, float Part = 0.f);
	/** Turns the view in first person, in degrees. Up and down stop just before straight up and down. */
	void Turn(float Yaw, float Pitch);
	/** Rattles the camera. 1 is a big hit. */
	void AddShake(float Amount);

	float GetRadius() const;
	float GetHalfHeight() const;
	FVector GetEyeLocation() const;

	// Read by the HUD.
	float HitMarker = 0.f;
	float KillMarker = 0.f;
	float HurtFlash = 0.f;
	float HurtAngle = 0.f; // degrees, clockwise from the view direction

private:
	void TickWeapons(float Dt);
	FTransform WeaponTransform(int32 Index, bool bFirstPersonPose) const;
	AScrapGameMode* GetGame() const;

	bool bOnTarget = false; // something is under the crosshair
	bool bFirstPerson = false;
	bool bFireHeld = false;
	float ViewBlend = 0.f; // 0 = top-down, 1 = first person
	float BodyYaw = 0.f;
	float WalkCycle = 0.f;
	float Stride = 0.f;   // 0 standing, 1 running
	float Squash = 0.f;   // flattens on landing, stretches on jumping
	float Shake = 0.f;
	FVector Flinch = FVector::ZeroVector; // thrown back by a hit. Only for show
	FName ModelsFor; // whose body and feet these are, so they are only looked up once
	EScrapModel BodyModel = EScrapModel::None, FootModel = EScrapModel::None;
	float Lowered = 0.f;  // 1 = guns held low, because this clanker cannot attack while moving
	float MenuBlend = 1.f; // 1 = close-up behind the main menu
	FVector CameraFocus = FVector::ZeroVector;
	TArray<float> Cooldowns;
	TArray<float> Recoils;
	TArray<FRotator> GunAims;
};
