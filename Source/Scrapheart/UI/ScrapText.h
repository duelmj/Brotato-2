#pragma once

#include "ScrapTypes.h"

class UScrapRun;

/** What things are called and how they are described in the menus. Only text and names of pictures, no widgets. */
namespace ScrapUI
{
	const TCHAR* ChargeSpeed(const FScrapSpecialDef& S);

	inline const TCHAR* const AwardTabs[] = { TEXT("Achievements"), TEXT("Win badges"), TEXT("Records"), TEXT("Lifetime stats") };

	FString AwardButton(int32 Tab);

	/** Items show the first good thing they do. */
	FString StatPicture(const TArray<FScrapStatMod>& Mods);

	FString ItemPicture(const FScrapItemDef& I);

	FString WeaponEffect(const FScrapWeaponDef& W, int32 Tier);

	/** Each class of weapon has its own color wherever it is named. */
	FLinearColor SetColor(FName Id);

	/** What a weapon does that numbers do not show. */
	FString WeaponExtras(const FScrapWeaponDef& W, int32 Tier, const UScrapRun* Run = nullptr);

	/** 1,234, then 12.3k, then 123k, so it always fits. */
	FString Amount(double Value);

	FString SpecialEffect(const FScrapSpecialDef& S);

	FString StatId(EScrapStat Stat);

	/** Which of your items turn these stats into the ones in Links. */
	TArray<const FScrapItemDef*> LinkSource(const UScrapRun& Run, const TArray<FScrapStatMod>& Mods, const TArray<FScrapStatMod>& Links);

	/** What a stat does, in plain words. */
	FString StatHelp(EScrapStat Stat);

	/** What the number means right now, for stats where it is not obvious. */
	FString StatNow(const UScrapRun& Run, EScrapStat Stat);

	FString ClankerEffects(const FScrapCharacterDef& Chosen);

	FString TierName(int32 Tier);
}
