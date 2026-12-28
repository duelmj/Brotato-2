#pragma once

#include "GameFramework/Actor.h"
#include "ScrapTypes.h"
#include "ScrapSwarm.generated.h"

class AScrapGameMode;
class AScrapPlayer;
class UInstancedStaticMeshComponent;

enum class EScrapShape : uint8 { Cube, Sphere, Cylinder, Cone, Count };

struct FScrapEnemy
{
	uint32 Uid = 0;
	int32 Type = 0;
	FVector Pos = FVector::ZeroVector; // feet
	FVector Vel = FVector::ZeroVector;
	FVector Knock = FVector::ZeroVector;
	float Yaw = 0.f;
	float HP = 1.f;
	float MaxHP = 1.f;
	float Damage = 1.f;
	float Speed = 300.f;
	float AttackCooldown = 0.f;
	float Flash = 0.f;
	float Lunge = 0.f;
	float Age = 0.f;
};

struct FScrapShot
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Life = 1.f;
	float Damage = 1.f;
	float Knockback = 0.f;
	int32 PierceLeft = 0;
	bool bCrit = false;
	FLinearColor Color = FLinearColor::White;
	TArray<uint32, TInlineAllocator<4>> AlreadyHit;
};

struct FScrapDrop
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	int32 Value = 1;
	float Age = 0.f;
	float Pull = 0.f;
};

struct FScrapDebris
{
	FVector Pos, Vel;
	FRotator Rot, Spin;
	float Size = 10.f;
	float Life = 1.f;
	FLinearColor Color;
	float Glow = 0.f;
};

struct FScrapMarker
{
	FVector Pos;
	int32 Type = 0;
	float Age = 0.f;
};

struct FScrapPop
{
	FVector Pos;
	FString Text;
	FLinearColor Color;
	float Age = 0.f;
	float Scale = 1.f;
};

/**
 * Simulates and draws everything that comes in crowds: enemies, shots, bolts and debris.
 * They are plain structs drawn with instancing, so a hundred enemies cost a handful of draw calls.
 */
UCLASS()
class SCRAPHEART_API AScrapSwarm : public AActor
{
	GENERATED_BODY()

public:
	AScrapSwarm();
	virtual void Tick(float DeltaSeconds) override;

	void Clear();
	void WarnThenSpawn(int32 Type, const FVector& Pos);
	void SpawnEnemy(int32 Type, const FVector& Pos, int32 Round);
	void DestroyAllEnemies();
	void Fire(const FVector& Pos, const FVector& Dir, const FScrapWeaponDef& Weapon, float RangeScale);
	void Burst(const FVector& Pos, const FLinearColor& Color, int32 Count, float Force, float Glow = 0.f);
	void Pop(const FVector& Pos, const FString& Text, const FLinearColor& Color, float Scale = 1.f);

	/** Pulls every bolt to the player, wherever it lies. */
	void SetVacuum(bool bOn) { bVacuum = bOn; }
	int32 TakeLeftoverBolts();

	const FScrapEnemy* FindNearest(const FVector& From, float Range) const;
	/** Distance along the ray to the first enemy, or MaxDist. */
	float RayToEnemy(const FVector& Origin, const FVector& Dir, float MaxDist, bool& bHit) const;
	FVector EnemyCenter(const FScrapEnemy& E) const;

	int32 NumThreats() const { return Enemies.Num() + Markers.Num(); }
	const TArray<FScrapEnemy>& GetEnemies() const { return Enemies; }
	const TArray<FScrapDrop>& GetDrops() const { return Drops; }
	const TArray<FScrapPop>& GetPops() const { return Pops; }

	/** Queues one shape for this frame. Size is in units. */
	void Draw(EScrapShape Shape, const FTransform& Base, const FVector& Offset, const FVector& Size, const FLinearColor& Color,
		float Glow = 0.f, const FRotator& Rot = FRotator::ZeroRotator, bool bShadow = true);
	void DrawGun(const FTransform& Base, const FLinearColor& Color, float Recoil, bool bShadow);

private:
	struct FBatch
	{
		TArray<FTransform> Transforms;
		TArray<float> Data;
	};

	void TickEnemies(float Dt);
	void TickShots(float Dt);
	void TickDrops(float Dt);
	void DrawEnemies();
	void FlushBatches();
	void HurtEnemy(int32 Index, const FScrapShot& Shot, const FVector& At);
	void KillEnemy(int32 Index, bool bDropBolts);
	int32 BatchIndex(EScrapShape Shape, bool bShadow) const { return static_cast<int32>(Shape) * 2 + (bShadow ? 1 : 0); }

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Instances;
	TArray<FBatch> Batches;

	TArray<FScrapEnemy> Enemies;
	TArray<FScrapShot> Shots;
	TArray<FScrapDrop> Drops;
	TArray<FScrapDebris> Debris;
	TArray<FScrapMarker> Markers;
	TArray<FScrapPop> Pops;
	uint32 NextUid = 1;
	bool bVacuum = false;

	TWeakObjectPtr<AScrapGameMode> Game;
	AScrapPlayer* Player = nullptr;
};
