#pragma once

#include "GameFramework/Character.h"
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

	void ToggleView();
	void SetFirstPerson(bool bOn);
	bool IsFirstPerson() const { return bFirstPerson; }
	void Move(const FVector2D& Axis);
	void Look(const FVector2D& Delta);
	void SetFireHeld(bool bHeld) { bFireHeld = bHeld; }
	/** Back to the middle of the arena with guns ready. */
	void ResetForRound();

	/** Called by the swarm each frame, once everything has moved. */
	void DrawSelf(AScrapSwarm& Swarm);
	void NotifyHitLanded(bool bKill);
	void NotifyHurt(const FVector& From);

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

	bool bFirstPerson = false;
	bool bFireHeld = false;
	float ViewBlend = 0.f; // 0 = top-down, 1 = first person
	float BodyYaw = 0.f;
	float WalkCycle = 0.f;
	FVector CameraFocus = FVector::ZeroVector;
	TArray<float> Cooldowns;
	TArray<float> Recoils;
	TArray<FRotator> GunAims;
};
