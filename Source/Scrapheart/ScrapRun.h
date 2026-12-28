#pragma once

#include "ScrapTypes.h"
#include "Math/RandomStream.h"
#include "UObject/Object.h"
#include "ScrapRun.generated.h"

/** One attempt at the game: health, bolts, gear, stats and the shop. No visuals, so it can be tested alone. */
UCLASS()
class SCRAPHEART_API UScrapRun : public UObject
{
	GENERATED_BODY()

public:
	void StartRun(int32 Seed);

	// Stats
	float GetStat(EScrapStat Stat) const { return Stats[static_cast<int32>(Stat)]; }
	void AddStat(EScrapStat Stat, float Amount);
	float GetMaxHP() const;
	float GetMoveSpeed() const;
	float GetPickupRadius() const;
	float GetDamageMultiplier() const;
	float GetCooldownMultiplier() const;
	float GetRangeMultiplier() const;
	float GetDamageTakenMultiplier() const;

	// Health
	EScrapHitResult TakeHit(float RawDamage, float Now, float* OutDamage = nullptr);
	void Heal(float Amount);
	void TickRegen(float DeltaSeconds);
	/** Rolls life steal for one landed hit. */
	void OnHitLanded();

	// Shop. Round is 1-based and is the round just finished.
	void OpenShop(int32 Round);
	int32 GetRerollCost() const;
	bool TryReroll();
	EScrapBuyResult TryBuy(int32 OfferIndex);
	bool SellWeapon(int32 WeaponIndex);
	int32 GetSellValue(int32 WeaponIndex) const;

	static FString StatName(EScrapStat Stat);
	static FString DescribeMods(const TArray<FScrapStatMod>& Mods);

	float HP = 0.f;
	int32 Bolts = 0;
	int32 Kills = 0;
	int32 BoltsEarned = 0;
	float DamageDealt = 0.f;
	TArray<FName> Weapons;
	TMap<FName, int32> Items;
	TArray<FScrapOffer> Offers;
	FRandomStream Rng;

private:
	void RollOffers();
	int32 ScalePrice(int32 Base) const;

	float Stats[static_cast<int32>(EScrapStat::Count)] = {};
	float InvulnerableUntil = -1.f;
	int32 ShopRound = 1;
	int32 RerollsThisShop = 0;
};
