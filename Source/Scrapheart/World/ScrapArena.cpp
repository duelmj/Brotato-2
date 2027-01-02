#include "ScrapArena.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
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

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>("Fog");
	Fog->SetupAttachment(RootComponent);
	Fog->SetVisibility(false);

	// Richer color and a touch of contrast. This is worked out in a step the engine takes anyway, so it costs nothing.
	Grade = CreateDefaultSubobject<UPostProcessComponent>("Grade");
	Grade->SetupAttachment(RootComponent);
	Grade->bUnbound = true;
	FPostProcessSettings& G = Grade->Settings;
	G.bOverride_ColorSaturation = G.bOverride_ColorContrast = G.bOverride_ColorGammaShadows = G.bOverride_VignetteIntensity = true;
	G.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.14);
	G.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.06);
	G.VignetteIntensity = 0.5f;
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

void AScrapArena::Fit(float NewHalf, const FScrapMapDef& Map)
{
	if (FMath::IsNearlyEqual(NewHalf, Half, 1.f) && MapId == Map.Id) return;
	Half = NewHalf;
	MapId = Map.Id;
	Kind = Map.Trap;
	if (!HasActorBegunPlay()) return;
	for (USceneComponent* C : Built)
		if (C) C->DestroyComponent();
	Built.Reset();
	Props.Reset();
	Build();
}

void AScrapArena::Erupt() { EruptedAt = GetWorld()->GetTimeSeconds(); }
float AScrapArena::GetEruption() const { return FMath::Clamp(1.f - static_cast<float>(GetWorld()->GetTimeSeconds() - EruptedAt) / 4.f, 0.f, 1.f); }
void AScrapArena::AddEmitter(EScrapEmitter What, const FVector& Pos, float Size)
{
	Emitters.Add({ What, Pos, Size, FMath::Frac(Emitters.Num() * 0.618f) * 10.f });
}

FTransform AScrapArena::Beyond(int32 Side, float Along, float Out, float Up, float Yaw, float Scale) const
{
	return FTransform(FRotator(0, Yaw, 0), FVector(Half + Out, Along, Up - 60.f), FVector(Scale)) * FTransform(FRotator(0, 90.f * Side, 0));
}

void AScrapArena::Build()
{
	Emitters.Reset();
	const bool bFire = Kind == EScrapTrap::Fire, bToxic = Kind == EScrapTrap::Toxic;
	Sun->SetRelativeRotation(bFire ? FRotator(-42, 205, 0) : bToxic ? FRotator(-58, 60, 0) : FRotator(-48, 35, 0));
	Sun->SetIntensity(bFire ? 2.3f : bToxic ? 2.2f : 2.6f);
	Sun->SetLightColor(bFire ? FLinearColor(1.f, 0.55f, 0.32f) : bToxic ? FLinearColor(0.93f, 1.f, 0.66f) : FLinearColor(1.f, 0.83f, 0.66f));
	Sky->SetIntensity(bFire ? 0.40f : bToxic ? 0.46f : 0.42f);
	Sky->SetLightColor(bFire ? FLinearColor(1.f, 0.55f, 0.50f) : bToxic ? FLinearColor(0.72f, 0.95f, 0.70f) : FLinearColor(0.75f, 0.85f, 1.f));
	Fog->SetVisibility(bFire || bToxic);
	Fog->SetFogDensity(bFire ? 0.012f : 0.016f);
	Fog->SetFogHeightFalloff(0.03f);
	Fog->SetStartDistance(2600.f);
	Fog->SetFogMaxOpacity(0.72f);
	Fog->SetFogCutoffDistance(27000.f);
	Fog->SetFogInscatteringColor(bFire ? FLinearColor(0.34f, 0.075f, 0.025f) : FLinearColor(0.20f, 0.25f, 0.095f));
	// Shadows lean blue in the yard, purple in the fire and green at the plant, so that they set off the warm lights. The fire gets brighter shadows, as its machines are dark.
	Grade->Settings.ColorGammaShadows = bFire ? FVector4(1.02, 0.99, 1.10, 1.10)
		: bToxic							  ? FVector4(0.98, 1.03, 1.04, 1.02)
											  : FVector4(0.97, 1.0, 1.08, 1.02);
	if (bFire)
		BuildHell();
	else if (bToxic)
		BuildReactor();
	else
		BuildYard();
}

void AScrapArena::BuildPen(const TCHAR* FloorMaterial, const TCHAR* GroundMaterial, const TCHAR* Wall, const TCHAR* Corner, const FLinearColor& Floor,
	const FLinearColor& Ground, const FLinearColor& WallPaint, const FLinearColor& CornerPaint)
{
	const float H = Half;
	AddShape(TEXT("Cube"), FloorMaterial, FVector(0, 0, -50), FVector(H * 2 + 200, H * 2 + 200, 100), Floor, true);
	AddShape(TEXT("Cube"), GroundMaterial, FVector(0, 0, -110), FVector(H * 12, H * 12, 100), Ground, false);

	const int32 Panels = FMath::Max(1, FMath::RoundToInt(H * 2 / 440.f));
	const float Stretch = H * 2 / (Panels * 440.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const FRotator R(0, 90.f * i, 0);
		const FTransform Side(R);
		for (int32 k = 0; k < Panels; ++k)
			AddModel(Wall, FTransform(FRotator::ZeroRotator, FVector(H + 32, -H + 440.f * Stretch * (k + 0.5f), 0), FVector(1, Stretch, 1)) * Side,
				WallPaint, true);
		// Taller invisible wall, so nobody can jump out.
		AddShape(
			TEXT("Cube"), TEXT("M_Scrap"), R.Vector() * (H + 40) + FVector(0, 0, 1000), FVector(80, H * 2 + 160, 2000), FLinearColor::Black, true, R)
			->SetVisibility(false);
		AddModel(Corner, FTransform(R.RotateVector(FVector(H + 70, H + 70, 0))), CornerPaint, true);
	}
}

/** Taken over, set on fire and then rained on by a volcano. */
void AScrapArena::BuildHell()
{
	const float H = Half;
	BuildPen(TEXT("M_FloorHell"), TEXT("M_Lava"), TEXT("Fire_WallPanel"), TEXT("Fire_Brazier"), FLinearColor(0.055f, 0.042f, 0.042f),
		FLinearColor(1.f, 0.22f, 0.03f), FLinearColor(0.10f, 0.045f, 0.035f), FLinearColor(0.09f, 0.06f, 0.06f));
	FRandomStream Rng(66);
	auto Coat = [&]() { return FMath::Lerp(FLinearColor(0.05f, 0.04f, 0.042f), FLinearColor(0.20f, 0.06f, 0.03f), Rng.FRand()); };
	const FLinearColor Rock(0.055f, 0.045f, 0.048f);
	for (int32 i = 0; i < 4; ++i)
	{
		AddEmitter(EScrapEmitter::Fire, FRotator(0, 90.f * i, 0).RotateVector(FVector(H + 70, H + 70, 385)), 135.f);
		// Light from the lava creeps in under the walls.
		for (int32 k = -4; k <= 4; ++k)
			AddEmitter(EScrapEmitter::Glow, FTransform(FRotator(0, 90.f * i, 0)).TransformPosition(FVector(H + 40.f, k * H * 0.22f, 8)),
				780.f + 160.f * (k & 1));
		for (int32 k = -3; k <= 3; ++k)
		{
			const float Along = k * H * 0.42f + Rng.FRandRange(-160.f, 160.f);
			const FTransform Pile = Beyond(i, Along, Rng.FRandRange(560.f, 900.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(1.0f, 1.7f));
			AddModel(k % 2 ? TEXT("Fire_Heap") : TEXT("Fire_Rock"), Pile, Coat());
			if (k % 2) AddEmitter(EScrapEmitter::Fire, Pile.GetLocation() + FVector(0, 0, 210.f * Pile.GetScale3D().X), 150.f * Pile.GetScale3D().X);
			AddModel(TEXT("Fire_Spire"),
				Beyond(i, Along + Rng.FRandRange(200.f, 420.f), Rng.FRandRange(1300.f, 2300.f), 0, Rng.FRandRange(0.f, 360.f),
					Rng.FRandRange(1.0f, 2.2f)),
				Rock);
			AddModel(TEXT("Fire_Spire"),
				Beyond(i, Along * 1.7f, Rng.FRandRange(3200.f, 5400.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(2.4f, 4.6f)), Rock);
			// Wrecks right behind the wall, still burning.
			const float Near = Along + Rng.FRandRange(-250.f, 250.f), Out = Rng.FRandRange(250.f, 380.f);
			if (Rng.FRand() < 0.62f)
			{
				const FTransform Car = Beyond(i, Near, Out, 0, Rng.FRandRange(0.f, 180.f), 1.05f);
				AddModel(TEXT("Fire_Car"), Car, Coat());
				AddEmitter(EScrapEmitter::Fire, Car.GetLocation() + FVector(0, 0, 105), 115.f);
			}
			else
				AddModel(TEXT("Fire_Rock"), Beyond(i, Near, Out, 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.5f, 0.8f)), Rock);
		}
		AddModel(TEXT("Fire_Banner"), Beyond(i, H * 0.34f, 130.f, 60, 180, 1.25f), FLinearColor(0.34f, 0.02f, 0.015f));
		AddModel(TEXT("Fire_Banner"), Beyond(i, -H * 0.34f, 130.f, 60, 180, 1.25f), FLinearColor(0.34f, 0.02f, 0.015f));
		// What is left of the city.
		for (int32 k = 0; k < 3; ++k)
		{
			const FTransform Ruin = Beyond(i, (k - 1) * H * 1.15f + Rng.FRandRange(-300.f, 300.f), Rng.FRandRange(2600.f, 4200.f), 0,
				Rng.FRandRange(-25.f, 25.f) + 180.f, Rng.FRandRange(1.5f, 2.4f));
			AddModel(TEXT("Fire_Ruin"), Ruin, FLinearColor(0.09f, 0.07f, 0.075f));
			for (int32 n = 0; n < 2; ++n)
				AddEmitter(EScrapEmitter::Fire,
					Ruin.TransformPosition(FVector(Rng.FRandRange(-90.f, 90.f), Rng.FRandRange(-110.f, 110.f), n ? 560 : 250)), 260.f);
		}
	}
	// The one who did it, and how the clankers feel about that.
	const FTransform Volcano(FRotator(0, 25, 0), FVector(-11800, -6800, -160), FVector(7.5f));
	AddModel(TEXT("Fire_Volcano"), Volcano, FLinearColor(0.065f, 0.045f, 0.045f));
	AddEmitter(EScrapEmitter::Volcano, Volcano.TransformPosition(FVector(0, 0, 905)), 1150.f);
	const FTransform Second(FRotator(0, 200, 0), FVector(15500, 9000, -160), FVector(4.6f));
	AddModel(TEXT("Fire_Volcano"), Second, FLinearColor(0.065f, 0.045f, 0.045f));
	AddEmitter(EScrapEmitter::Volcano, Second.TransformPosition(FVector(0, 0, 905)), 620.f);
	for (const float Side : { -1.f, 1.f })
	{
		const FTransform Idol(FRotator(0, 180, 0), FVector(H + 1050.f, Side * H * 0.62f, -60), FVector(2.1f));
		AddModel(TEXT("Fire_Idol"), Idol, FLinearColor(0.12f, 0.07f, 0.06f));
		for (const float Hand : { -1.f, 1.f }) AddEmitter(EScrapEmitter::Fire, Idol.TransformPosition(FVector(40, 190 * Hand, 262)), 170.f);
	}
	AddShape(TEXT("Sphere"), TEXT("M_SkyHell"), FVector::ZeroVector, FVector(60000), FLinearColor::White, false)->SetCastShadow(false);
}

/** Eight of them still work. */
void AScrapArena::BuildReactor()
{
	const float H = Half;
	BuildPen(TEXT("M_FloorReactor"), TEXT("M_Wasteland"), TEXT("Nuke_WallPanel"), TEXT("Nuke_Floodlight"), FLinearColor(0.135f, 0.14f, 0.125f),
		FLinearColor(0.085f, 0.095f, 0.055f), FLinearColor(0.30f, 0.31f, 0.27f), FLinearColor(0.42f, 0.33f, 0.04f));
	FRandomStream Rng(9);
	const FLinearColor Concrete(0.33f, 0.34f, 0.30f), Yellow(0.55f, 0.42f, 0.03f);
	const FLinearColor Coats[] = { FLinearColor(0.42f, 0.34f, 0.05f), FLinearColor(0.16f, 0.22f, 0.12f), FLinearColor(0.34f, 0.12f, 0.05f),
		FLinearColor(0.22f, 0.27f, 0.30f) };
	auto Coat = [&]() { return Coats[Rng.RandHelper(UE_ARRAY_COUNT(Coats))] * Rng.FRandRange(0.7f, 1.05f); };
	for (int32 i = 0; i < 4; ++i)
	{
		for (int32 k = -3; k <= 3; ++k)
		{
			const float Along = k * H * 0.42f + Rng.FRandRange(-160.f, 160.f);
			AddModel(TEXT("Nuke_Rubble"), Beyond(i, Along, Rng.FRandRange(560.f, 950.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(1.0f, 1.8f)),
				Concrete);
			AddModel(TEXT("Nuke_Tree"),
				Beyond(i, Along + Rng.FRandRange(150.f, 400.f), Rng.FRandRange(420.f, 1700.f), 0, Rng.FRandRange(0.f, 360.f),
					Rng.FRandRange(0.9f, 1.6f)),
				FLinearColor(0.16f, 0.13f, 0.10f));
			AddModel(TEXT("Nuke_Tree"),
				Beyond(i, Along * 1.8f, Rng.FRandRange(1900.f, 4200.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(1.4f, 2.3f)),
				FLinearColor(0.13f, 0.11f, 0.09f));
			const float Near = Along + Rng.FRandRange(-250.f, 250.f), Out = Rng.FRandRange(230.f, 360.f);
			if (Rng.FRand() < 0.55f)
			{
				const FTransform Leak = Beyond(i, Near, Out, 0, Rng.FRandRange(0.f, 360.f), 1.2f);
				AddModel(TEXT("Nuke_Barrels"), Leak, Yellow);
				AddEmitter(EScrapEmitter::Glow, Leak.GetLocation() + FVector(0, 0, 65), 620.f);
			}
			else
				AddModel(TEXT("Nuke_Truck"), Beyond(i, Near, Out + 90.f, 0, 90.f + Rng.FRandRange(-20.f, 20.f), 1.1f), Coat());
		}
		for (int32 k = -1; k <= 1; k += 2) AddModel(TEXT("Nuke_Sign"), Beyond(i, k * H * 0.36f, 120.f, 60, 180, 1.2f), Yellow);
		for (int32 k = 0; k < 3; ++k)
			AddModel(TEXT("Nuke_Pylon"), Beyond(i, (k - 1) * H * 1.3f, 2500.f + 500.f * ((i + k) % 3), 0, 20.f * k + 40.f * i, 1.5f),
				FLinearColor(0.26f, 0.24f, 0.22f));
		AddEmitter(
			EScrapEmitter::Glow, FTransform(FRotator(0, 90.f * i, 0)).TransformPosition(FVector(H - 60.f, H * (i % 2 ? 0.5f : -0.3f), 8)), 700.f);
	}
	// The plant, on the side the game looks towards when a run begins.
	const FTransform Plant(FRotator(0, 180, 0), FVector(H + 3300.f, 0, -70), FVector(3.4f));
	AddModel(TEXT("Nuke_Reactor"), Plant, Concrete);
	const FVector Core = Plant.TransformPosition(FVector(0, 0, 330));
	AddEmitter(EScrapEmitter::Core, Core, 520.f);
	AddShape(TEXT("Cylinder"), TEXT("M_Beam"), Core + FVector(0, 0, 9000), FVector(620, 620, 18000), FLinearColor(0.25f, 1.f, 0.35f), false,
		FRotator::ZeroRotator, 0.55f)
		->SetCastShadow(false);
	struct FTower
	{
		float X, Y, Scale;
		bool bBroken;
	};
	for (const FTower& T : { FTower{ H + 4600.f, -4300.f, 4.4f, false }, FTower{ H + 5200.f, 4500.f, 4.4f, true },
			 FTower{ H + 8800.f, -1200.f, 4.4f, false }, FTower{ -H - 6500.f, 3800.f, 4.f, false }, FTower{ -H - 7600.f, -3600.f, 4.f, true } })
	{
		AddModel(T.bBroken ? TEXT("Nuke_TowerBroken") : TEXT("Nuke_Tower"),
			FTransform(FRotator(0, T.Y * 0.03f, 0), FVector(T.X, T.Y, -80), FVector(T.Scale)), Concrete);
		if (!T.bBroken) AddEmitter(EScrapEmitter::Steam, FVector(T.X, T.Y, 780.f * T.Scale), 1000.f);
	}
	AddModel(TEXT("Nuke_Hall"), FTransform(FRotator(0, 90, 0), FVector(-600, H + 2700.f, -70), FVector(2.2f)), FLinearColor(0.22f, 0.27f, 0.26f));
	AddModel(TEXT("Nuke_Hall"), FTransform(FRotator(0, -90, 0), FVector(900, -H - 3000.f, -70), FVector(2.2f)), FLinearColor(0.27f, 0.22f, 0.16f));
	AddModel(TEXT("Nuke_FerrisWheel"), FTransform(FRotator(0, 62, 0), FVector(-H - 3300.f, 1500.f, -70), FVector(2.6f)),
		FLinearColor(0.50f, 0.36f, 0.05f));
	AddShape(TEXT("Sphere"), TEXT("M_SkyReactor"), FVector::ZeroVector, FVector(60000), FLinearColor::White, false)->SetCastShadow(false);
}

void AScrapArena::BuildYard()
{
	const float H = Half;
	BuildPen(TEXT("M_ScrapFloor"), TEXT("M_Scrap"), TEXT("WallPanel"), TEXT("LampTower"), FLinearColor(0.105f, 0.092f, 0.088f),
		FLinearColor(0.075f, 0.045f, 0.032f), FLinearColor(0.36f, 0.13f, 0.05f), FLinearColor(0.3f, 0.3f, 0.34f));

	// The yard beyond the walls. Fixed seed, so it is the same place every time.
	FRandomStream Rng(20);
	const FLinearColor Coats[] = { FLinearColor(0.42f, 0.10f, 0.05f), FLinearColor(0.08f, 0.20f, 0.30f), FLinearColor(0.45f, 0.30f, 0.06f),
		FLinearColor(0.12f, 0.24f, 0.13f), FLinearColor(0.35f, 0.33f, 0.30f), FLinearColor(0.30f, 0.12f, 0.06f) };
	auto Coat = [&]() { return Coats[Rng.RandHelper(UE_ARRAY_COUNT(Coats))] * Rng.FRandRange(0.7f, 1.1f); };
	for (int32 i = 0; i < 4; ++i)
	{
		for (int32 k = -3; k <= 3; ++k)
		{
			const float Along = k * H * 0.42f + Rng.FRandRange(-160.f, 160.f);
			AddModel(
				TEXT("Heap"), Beyond(i, Along, Rng.FRandRange(620.f, 1000.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(1.1f, 1.9f)), Coat());
			AddModel(TEXT("Heap"),
				Beyond(i, Along + 400.f, Rng.FRandRange(1900.f, 2900.f), 0, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(2.2f, 3.8f)), Coat());
			// Stacks just behind the wall: containers, dead cars or bales.
			const float Near = Along + Rng.FRandRange(-250.f, 250.f), Out = Rng.FRandRange(330.f, 520.f);
			const int32 Kind = Rng.RandHelper(3), Tall = 1 + Rng.RandHelper(3);
			for (int32 n = 0; n < Tall; ++n)
			{
				const float Turn = (Kind == 0 ? 90.f : Rng.FRandRange(0.f, 180.f)) + Rng.FRandRange(-7.f, 7.f);
				if (Kind == 0)
					AddModel(TEXT("Container"), Beyond(i, Near, Out + 120, 250.f * n, Turn, 1.f), Coat());
				else if (Kind == 1)
					AddModel(TEXT("Car"), Beyond(i, Near, Out, 128.f * n, Turn, 1.f), Coat());
				else
					AddModel(TEXT("Bale"), Beyond(i, Near, Out, 192.f * n, Turn, 1.f), Coat());
			}
			if (Rng.FRand() < 0.6f)
				AddModel(TEXT("Tyres"), Beyond(i, Near + 330.f, 170, 60, 0, 1.2f), Coat());
			else
				for (int32 n = 0; n < 3; ++n)
					AddModel(TEXT("Barrel"), Beyond(i, Near - 330.f + 70.f * n, 150.f + 40.f * (n % 2), 60, 0, 1.35f), Coat());
		}
		AddModel(
			TEXT("Crane"), Beyond(i, H * (i % 2 ? 0.55f : -0.65f), 1500.f + 350.f * i, 0, 130.f + 75.f * i, 1.15f), FLinearColor(0.5f, 0.3f, 0.05f));
		AddModel(TEXT("Smokestack"), Beyond(i, H * (i % 2 ? -0.8f : 0.5f), 3300.f, 0, 180, 1.5f), FLinearColor(0.3f, 0.12f, 0.06f));
	}
	AddShape(TEXT("Sphere"), TEXT("M_ScrapSky"), FVector::ZeroVector, FVector(60000), FLinearColor::White, false)->SetCastShadow(false);
}
