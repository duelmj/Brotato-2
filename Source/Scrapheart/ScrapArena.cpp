#include "ScrapArena.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScrapBalance.h"
#include "UObject/ConstructorHelpers.h"

AScrapArena::AScrapArena()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>("Sun");
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-48, 35, 0));
	Sun->SetIntensity(2.6f);
	Sun->SetLightColor(FLinearColor(1.f, 0.83f, 0.66f));
	Sun->SetDynamicShadowDistanceMovableLight(5200.f);
	Sun->SetDynamicShadowCascades(2);

	Sky = CreateDefaultSubobject<USkyLightComponent>("Sky");
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
	static ConstructorHelpers::FObjectFinder<UTextureCube> Cube(TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	Sky->Cubemap = Cube.Object;
	Sky->SetIntensity(0.42f);
	Sky->SetLightColor(FLinearColor(0.75f, 0.85f, 1.f));
}

UStaticMeshComponent* AScrapArena::AddShape(const TCHAR* Mesh, const TCHAR* Material, const FVector& Pos, const FVector& Size,
	const FLinearColor& Color, bool bCollide, const FRotator& Rot, float Glow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Mesh, Mesh)));
	C->SetupAttachment(RootComponent);
	C->SetRelativeTransform(FTransform(Rot, Pos, Size / 100.f));
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	if (UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Material, Material)))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, this);
		Mid->SetVectorParameterValue("Color", Color);
		Mid->SetScalarParameterValue("Glow", Glow);
		C->SetMaterial(0, Mid);
	}
	C->RegisterComponent();
	return C;
}

void AScrapArena::BeginPlay()
{
	Super::BeginPlay();
	const float H = UScrapBalance::Get().ArenaHalfSize;
	const FLinearColor Rust(0.36f, 0.13f, 0.05f), Steel(0.16f, 0.17f, 0.2f), Hazard(1.f, 0.55f, 0.05f);

	AddShape(TEXT("Cube"), TEXT("M_ScrapFloor"), FVector(0, 0, -50), FVector(H * 2, H * 2, 100), FLinearColor(0.13f, 0.105f, 0.09f), true);
	AddShape(TEXT("Cube"), TEXT("M_Scrap"), FVector(0, 0, -140), FVector(H * 8, H * 8, 100), FLinearColor(0.09f, 0.06f, 0.05f), false);

	for (int32 i = 0; i < 4; ++i)
	{
		const FRotator R(0, 90.f * i, 0);
		const FVector Out = R.Vector();
		AddShape(TEXT("Cube"), TEXT("M_Scrap"), Out * (H + 40) + FVector(0, 0, 90), FVector(80, H * 2 + 160, 180), Rust, false, R);
		AddShape(TEXT("Cube"), TEXT("M_Scrap"), Out * (H + 2) + FVector(0, 0, 186), FVector(20, H * 2, 12), Hazard, false, R, 2.f);
		// Taller invisible wall, so nobody can jump out.
		AddShape(TEXT("Cube"), TEXT("M_Scrap"), Out * (H + 40) + FVector(0, 0, 1000), FVector(80, H * 2 + 160, 2000), Rust, true, R)->SetVisibility(false);
		const FVector Corner = R.RotateVector(FVector(H + 40, H + 40, 0));
		AddShape(TEXT("Cylinder"), TEXT("M_Scrap"), Corner + FVector(0, 0, 200), FVector(210, 210, 400), Steel, false);
		AddShape(TEXT("Sphere"), TEXT("M_Scrap"), Corner + FVector(0, 0, 430), FVector(120), Hazard, false, FRotator::ZeroRotator, 6.f);
	}

	// Heaps of scrap beyond the walls give first person a skyline. Fixed seed, same yard every time.
	FRandomStream Rng(20);
	for (int32 i = 0; i < 90; ++i)
	{
		const FVector Dir = FRotator(0, Rng.FRandRange(0.f, 360.f), 0).Vector();
		const float Dist = Rng.FRandRange(H * 1.6f, H * 3.2f);
		const float S = Rng.FRandRange(250.f, 900.f);
		const FLinearColor C = FMath::Lerp(Rust, Steel, Rng.FRand()) * Rng.FRandRange(0.5f, 1.1f);
		AddShape(Rng.FRand() < 0.7f ? TEXT("Cube") : TEXT("Cylinder"), TEXT("M_Scrap"), Dir * Dist + FVector(0, 0, S * 0.2f - 90.f),
			FVector(S, S * Rng.FRandRange(0.5f, 1.2f), S * Rng.FRandRange(0.4f, 1.3f)), C, false,
			FRotator(Rng.FRandRange(-25.f, 25.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-25.f, 25.f)))->SetCastShadow(false);
	}
	AddShape(TEXT("Sphere"), TEXT("M_ScrapSky"), FVector::ZeroVector, FVector(60000), FLinearColor::White, false)->SetCastShadow(false);
}
