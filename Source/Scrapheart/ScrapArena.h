#pragma once

#include "GameFramework/Actor.h"
#include "ScrapArena.generated.h"

/** Floor, walls, sky and lights, built from code so the arena size stays a single number. */
UCLASS()
class SCRAPHEART_API AScrapArena : public AActor
{
	GENERATED_BODY()

public:
	AScrapArena();
	virtual void BeginPlay() override;
	/** Builds the yard again when the size changes. */
	void Fit(float NewHalf);
	float GetHalf() const { return Half; }

private:
	void Build();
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
};
