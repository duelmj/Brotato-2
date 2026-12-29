#include "ScrapArena.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScrapBalance.h"
#include "ScrapModels.h"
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
	Built.Add(C);
	return C;
}

void AScrapArena::AddModel(const TCHAR* Name, const FTransform& At, const FLinearColor& Paint, bool bShadow)
{
	TObjectPtr<UInstancedStaticMeshComponent>& C = Props.FindOrAdd(Name);
	if (!C)
	{
		C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetStaticMesh(ScrapModels::Load(Name));
		C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ScrapModel.M_ScrapModel")));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bShadow);
		C->SetNumCustomDataFloats(8);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		Built.Add(C);
	}
	const int32 Index = C->AddInstance(At);
	const float Data[] = { Paint.R, Paint.G, Paint.B, 0.f, Paint.R, Paint.G, Paint.B, 0.9f };
	C->SetCustomData(Index, MakeArrayView(Data), true);
}

void AScrapArena::BeginPlay()
{
	Super::BeginPlay();
	if (Half <= 0.f) Half = UScrapBalance::Get().ArenaHalfSize;
	Build();
}

void AScrapArena::Fit(float NewHalf)
{
	if (FMath::IsNearlyEqual(NewHalf, Half, 1.f)) return;
	Half = NewHalf;
	if (!HasActorBegunPlay()) return;
	for (USceneComponent* C : Built) if (C) C->DestroyComponent();
	Built.Reset();
	Props.Reset();
	Build();
}

void AScrapArena::Build()
{
	const float H = Half;
	AddShape(TEXT("Cube"), TEXT("M_ScrapFloor"), FVector(0, 0, -50), FVector(H * 2 + 200, H * 2 + 200, 100), FLinearColor(0.105f, 0.092f, 0.088f), true);
	AddShape(TEXT("Cube"), TEXT("M_Scrap"), FVector(0, 0, -110), FVector(H * 12, H * 12, 100), FLinearColor(0.075f, 0.045f, 0.032f), false);

	const int32 Panels = FMath::Max(1, FMath::RoundToInt(H * 2 / 440.f));
	const float Stretch = H * 2 / (Panels * 440.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const FRotator R(0, 90.f * i, 0);
		const FTransform Side(R);
		for (int32 k = 0; k < Panels; ++k)
			AddModel(TEXT("WallPanel"), FTransform(FRotator::ZeroRotator, FVector(H + 32, -H + 440.f * Stretch * (k + 0.5f), 0), FVector(1, Stretch, 1)) * Side, FLinearColor(0.36f, 0.13f, 0.05f), true);
		// Taller invisible wall, so nobody can jump out.
		AddShape(TEXT("Cube"), TEXT("M_Scrap"), R.Vector() * (H + 40) + FVector(0, 0, 1000), FVector(80, H * 2 + 160, 2000), FLinearColor::Black, true, R)->SetVisibility(false);
		AddModel(TEXT("LampTower"), FTransform(R.RotateVector(FVector(H + 70, H + 70, 0))), FLinearColor(0.3f, 0.3f, 0.34f), true);
	}

	// The yard beyond the walls. Fixed seed, so it is the same place every time.
	FRandomStream Rng(20);
	const FLinearColor Coats[] = { FLinearColor(0.42f, 0.10f, 0.05f), FLinearColor(0.08f, 0.20f, 0.30f), FLinearColor(0.45f, 0.30f, 0.06f), FLinearColor(0.12f, 0.24f, 0.13f), FLinearColor(0.35f, 0.33f, 0.30f), FLinearColor(0.30f, 0.12f, 0.06f) };
	auto Coat = [&]() { return Coats[Rng.RandHelper(UE_ARRAY_COUNT(Coats))] * Rng.FRandRange(0.7f, 1.1f); };
	/** A spot Out units beyond the wall on one side, Along units from its middle. */
	auto Beyond = [&](int32 Side, float Along, float Out, float Up, float Yaw, float Scale)
	{
		return FTransform(FRotator(0, Yaw, 0), FVector(H + Out, Along, Up - 60.f), FVector(Scale)) * FTransform(FRotator(0, 90.f * Side, 0));
	};
	for (int32 i = 0; i < 4; ++i)
	{
		for (int32 k = -3; k <= 3; ++k)
		{
			const float Along = k * H * 0.42f + Rng.FRandRange(-160.f, 160.f);
			AddModel(TEXT("Heap"), Beyond(i, Along, Rng.FRandRange(620.f, 1000.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(1.1f, 1.9f)), Coat());
			AddModel(TEXT("Heap"), Beyond(i, Along + 400.f, Rng.FRandRange(1900.f, 2900.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(2.2f, 3.8f)), Coat());
			// Stacks just behind the wall: containers, dead cars or bales.
			const float Near = Along + Rng.FRandRange(-250.f, 250.f), Out = Rng.FRandRange(330.f, 520.f);
			const int32 Kind = Rng.RandHelper(3), Tall = 1 + Rng.RandHelper(3);
			for (int32 n = 0; n < Tall; ++n)
			{
				const float Turn = (Kind == 0 ? 90.f : Rng.FRandRange(0.f, 180.f)) + Rng.FRandRange(-7.f, 7.f);
				if (Kind == 0) AddModel(TEXT("Container"), Beyond(i, Near, Out + 120, 250.f * n, Turn, 1.f), Coat());
				else if (Kind == 1) AddModel(TEXT("Car"), Beyond(i, Near, Out, 128.f * n, Turn, 1.f), Coat());
				else AddModel(TEXT("Bale"), Beyond(i, Near, Out, 192.f * n, Turn, 1.f), Coat());
			}
			if (Rng.FRand() < 0.6f) AddModel(TEXT("Tyres"), Beyond(i, Near + 330.f, 170, 60, 0, 1.2f), Coat());
			else for (int32 n = 0; n < 3; ++n) AddModel(TEXT("Barrel"), Beyond(i, Near - 330.f + 70.f * n, 150.f + 40.f * (n % 2), 60, 0, 1.35f), Coat());
		}
		AddModel(TEXT("Crane"), Beyond(i, H * (i % 2 ? 0.55f : -0.65f), 1500.f + 350.f * i, 0, 130.f + 75.f * i, 1.15f), FLinearColor(0.5f, 0.3f, 0.05f));
		AddModel(TEXT("Smokestack"), Beyond(i, H * (i % 2 ? -0.8f : 0.5f), 3300.f, 0, 180, 1.5f), FLinearColor(0.3f, 0.12f, 0.06f));
	}
	AddShape(TEXT("Sphere"), TEXT("M_ScrapSky"), FVector::ZeroVector, FVector(60000), FLinearColor::White, false)->SetCastShadow(false);
}
