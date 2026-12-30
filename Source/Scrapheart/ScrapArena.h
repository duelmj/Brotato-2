#pragma once

#include "GameFramework/Actor.h"
#include "ScrapTypes.h"
#include "ScrapArena.generated.h"

/** Something in the scenery that burns, smokes or glows. The swarm draws it. */
enum class EScrapEmitter : uint8 { Fire, Glow, Volcano, Steam, Core };
struct FScrapEmitter { EScrapEmitter Kind; FVector Pos; float Size = 100.f; float Seed = 0.f; };

/** Floor, walls, sky and lights, built from code so the arena size stays a single number. */
UCLASS()
class SCRAPHEART_API AScrapArena : public AActor
{
	GENERATED_BODY()

public:
	AScrapArena();
	virtual void BeginPlay() override;
	/** Builds the place again when its size or the map changes. */
	void Fit(float NewHalf, const struct FScrapMapDef& Map);
	const TArray<FScrapEmitter>& GetEmitters() const { return Emitters; }
	/** The volcano or the reactor acts up for a moment. */
	void Erupt();
	/** 1 just after erupting, then down to 0. */
	float GetEruption() const;
	float GetHalf() const { return Half; }

private:
	void Build();
	void BuildYard();
	void BuildHell();
	void BuildReactor();
	/** Floor, ground, walls and corner towers, which every map has. */
	void BuildPen(const TCHAR* FloorMaterial, const TCHAR* GroundMaterial, const TCHAR* Wall, const TCHAR* Corner, const FLinearColor& Floor, const FLinearColor& Ground, const FLinearColor& WallPaint, const FLinearColor& CornerPaint);
	/** A spot Out units beyond the wall on one side, Along units from its middle. */
	FTransform Beyond(int32 Side, float Along, float Out, float Up, float Yaw, float Scale) const;
	void AddEmitter(EScrapEmitter Kind, const FVector& Pos, float Size);
	EScrapTrap Kind = EScrapTrap::None;
	FName MapId;
	TArray<FScrapEmitter> Emitters;
	double EruptedAt = -100.0;
	float Half = 0.f;
	/** Everything Build made, so it can be cleared away. */
	UPROPERTY() TArray<TObjectPtr<class USceneComponent>> Built;
	class UStaticMeshComponent* AddShape(const TCHAR* Mesh, const TCHAR* Material, const FVector& Pos, const FVector& Size,
		const FLinearColor& Color, bool bCollide, const FRotator& Rot = FRotator::ZeroRotator, float Glow = 0.f);

	/** Adds one copy of a Blender model to the scenery. */
	void AddModel(const TCHAR* Name, const FTransform& At, const FLinearColor& Paint, bool bShadow = false);

	UPROPERTY() TMap<FName, TObjectPtr<class UInstancedStaticMeshComponent>> Props;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<class USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Grade;
};
