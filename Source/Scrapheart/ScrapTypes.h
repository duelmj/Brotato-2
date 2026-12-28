#pragma once

#include "CoreMinimal.h"
#include "ScrapTypes.generated.h"

UENUM()
enum class EScrapStat : uint8
{
	MaxHP,
	Regen,       // HP per 10 seconds
	LifeSteal,   // % chance per hit to heal 1
	Damage,      // %
	AttackSpeed, // %
	CritChance,  // %
	Range,       // %
	Armor,
	Dodge,       // %
	Speed,       // %
	Magnet,      // % pickup radius
	Count UMETA(Hidden)
};

UENUM()
enum class EScrapPhase : uint8 { MainMenu, Combat, RoundClear, Shop, GameOver, Victory };

UENUM()
enum class EScrapOfferKind : uint8 { Weapon, Item, Upgrade };

UENUM()
enum class EScrapBuyResult : uint8 { Bought, NotEnoughBolts, WeaponsFull, Unavailable };

UENUM()
enum class EScrapHitResult : uint8 { Ignored, Dodged, Hurt, Killed };

USTRUCT()
struct FScrapStatMod
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Stat") EScrapStat Stat = EScrapStat::MaxHP;
	UPROPERTY(EditAnywhere, Category = "Stat") float Amount = 0.f;
};

USTRUCT()
struct FScrapWeaponDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Weapon") FName Id;
	UPROPERTY(EditAnywhere, Category = "Weapon") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Weapon") FString Description;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Damage = 5.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Cooldown = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Range = 900.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float ProjectileSpeed = 3000.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float SpreadDegrees = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float CritChance = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") float CritMultiplier = 2.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Pellets = 1;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Pierce = 0;
	UPROPERTY(EditAnywhere, Category = "Weapon") float Knockback = 200.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") int32 Price = 10;
	UPROPERTY(EditAnywhere, Category = "Weapon") FLinearColor Color = FLinearColor::White;
};

USTRUCT()
struct FScrapItemDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Item") FName Id;
	UPROPERTY(EditAnywhere, Category = "Item") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Item") FString Description;
	UPROPERTY(EditAnywhere, Category = "Item") bool bUpgrade = false;
	UPROPERTY(EditAnywhere, Category = "Item") int32 Price = 10;
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FScrapStatMod> Mods;
};

USTRUCT()
struct FScrapEnemyDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Enemy") FName Id;
	UPROPERTY(EditAnywhere, Category = "Enemy") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "Enemy") float HP = 10.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float HPPerRound = 2.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Damage = 1.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float DamagePerRound = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Speed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Radius = 45.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") float Height = 90.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") int32 Bolts = 1;
	UPROPERTY(EditAnywhere, Category = "Enemy") float KnockbackTaken = 1.f;
	UPROPERTY(EditAnywhere, Category = "Enemy") FLinearColor Color = FLinearColor::Red;
};

USTRUCT()
struct FScrapRoundDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Round") float Duration = 30.f;
	UPROPERTY(EditAnywhere, Category = "Round") float SpawnInterval = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Round") int32 GroupMin = 1;
	UPROPERTY(EditAnywhere, Category = "Round") int32 GroupMax = 3;
	UPROPERTY(EditAnywhere, Category = "Round") int32 MaxAlive = 40;
	UPROPERTY(EditAnywhere, Category = "Round") TArray<FName> Enemies;
};

struct FScrapOffer
{
	EScrapOfferKind Kind = EScrapOfferKind::Item;
	FName Id;
	int32 Price = 0;
	bool bSold = false;
};
