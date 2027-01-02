#include "ScrapText.h"
#include "ScrapBalance.h"
#include "ScrapRun.h"

namespace ScrapUI
{
	const TCHAR* ChargeSpeed(const FScrapSpecialDef& S)
	{
		return S.ChargeScale > 1.05f ? TEXT("Charges slowly") : S.ChargeScale < 0.95f ? TEXT("Charges quickly") : TEXT("Charges at normal speed");
	}

	FString AwardButton(int32 Tab) { return TEXT("Tab ") + FString(AwardTabs[Tab]); }

	FString StatPicture(const TArray<FScrapStatMod>& Mods)
	{
		const FScrapStatMod* Good = Mods.FindByPredicate([](const FScrapStatMod& M) { return UScrapRun::IsGood(M.Stat, M.Amount); });
		return Good ? TEXT("Stat_") + StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Good->Stat)) : FString();
	}

	FString ItemPicture(const FScrapItemDef& I)
	{
		if (!I.Picture.IsEmpty()) return I.Picture;
		if (I.Perk != EScrapPerk::None) return TEXT("Stat_") + StaticEnum<EScrapPerk>()->GetNameStringByValue(static_cast<int64>(I.Perk));
		if (I.Mods.IsEmpty() && I.IsBuild()) return StatPicture(I.ForMods.IsEmpty() ? I.FromMods : I.ForMods);
		if (I.Mods.IsEmpty() && !I.RoundMods.IsEmpty()) return StatPicture(I.RoundMods);
		return I.IsLucky() ? TEXT("Lucky_") + StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(I.LuckStat)) : StatPicture(I.Mods);
	}

	FString WeaponEffect(const FScrapWeaponDef& W, int32 Tier)
	{
		const float Damage = UScrapRun::WeaponDamage(W, Tier);
		FString Effect = W.Pellets > 1 ? FString::Printf(TEXT("%.0f damage x %d"), Damage, W.Pellets)
			: Damage < 10.f			   ? FString::Printf(TEXT("%.1f damage"), Damage)
									   : FString::Printf(TEXT("%.0f damage"), Damage);
		Effect += FString::Printf(TEXT("\n%.1f %s a second"), 1.f / W.Cooldown, W.IsMelee() ? TEXT("swings") : TEXT("shots"));
		if (W.IsMelee())
			Effect += W.Melee == EScrapMelee::Swing ? TEXT("\nSweeps in front of you")
				: W.Melee == EScrapMelee::Thrust	? TEXT("\nStabs in a line")
				: W.Melee == EScrapMelee::Slam		? TEXT("\nSmashes the ground")
													: TEXT("\nHits all around you");
		if (W.Bounces > 0) Effect += FString::Printf(TEXT("\nBounces to %d more"), W.Bounces);
		if (W.Slow > 0) Effect += TEXT("\nSlows them down");
		if (W.ExplosionRadius > 0) Effect += TEXT("\nExplodes");
		if (W.Chains > 0) Effect += FString::Printf(TEXT("\nJumps to %d more"), W.Chains);
		if (W.BurnPerSecond > 0) Effect += TEXT("\nSets things on fire");
		if (W.Homing > 0) Effect += TEXT("\nSeeks targets in overhead");
		if (W.Pierce > 20)
			Effect += TEXT("\nHits all in reach");
		else if (W.Pierce > 0)
			Effect += FString::Printf(TEXT("\nPierces %d"), W.Pierce);
		return Effect;
	}

	FLinearColor SetColor(FName Id)
	{
		static const FLinearColor Colors[] = { FLinearColor(0.25f, 0.75f, 1.f), FLinearColor(1.f, 0.78f, 0.12f), FLinearColor(1.f, 0.3f, 0.12f),
			FLinearColor(0.55f, 1.f, 0.2f), FLinearColor(1.f, 0.35f, 0.55f), FLinearColor(0.72f, 0.45f, 1.f), FLinearColor(1.f, 0.55f, 0.15f),
			FLinearColor(0.2f, 0.95f, 0.75f), FLinearColor(0.75f, 0.75f, 0.85f) };
		return Colors[FMath::Max(0, UScrapBalance::Get().Sets.IndexOfByPredicate([Id](const FScrapSetDef& S) { return S.Id == Id; })) %
			UE_ARRAY_COUNT(Colors)];
	}

	FString WeaponExtras(const FScrapWeaponDef& W, int32 Tier, const UScrapRun* Run)
	{
		TArray<FString> Out;
		if (W.IsMelee() && W.Turret <= 0)
			Out.Add(W.Melee == EScrapMelee::Swing	 ? TEXT("Sweeps in front")
					: W.Melee == EScrapMelee::Thrust ? TEXT("Stabs in a line")
					: W.Melee == EScrapMelee::Slam	 ? TEXT("Smashes the ground")
													 : TEXT("Hits all around you"));
		if (W.Turret > 0)
		{
			static const TCHAR* const Kinds[] = { TEXT("Builds a turret"), TEXT("Builds a flame turret"), TEXT(""), TEXT("Builds a laser turret"),
				TEXT("Builds a rocket turret") };
			Out.Add(Kinds[static_cast<int32>(UScrapRun::TurretOfTier(Tier))]);
		}
		if (W.MineSeconds > 0) Out.Add(FString::Printf(TEXT("Leaves a mine every %.1f s"), UScrapRun::MineWait(W, Tier)));
		if (W.SecondHit > 1.f)
			Out.Add(W.SecondHit == 2.f ? FString(TEXT("Every 2nd hit on the same enemy does double"))
									   : FString::Printf(TEXT("Every 2nd hit on the same enemy does x%g"), W.SecondHit));
		if (W.WaveTier > 0 && Tier >= W.WaveTier) Out.Add(TEXT("Pushes and slows everyone around"));
		if (W.ExplosionRadius > 0) Out.Add(TEXT("Explodes"));
		if (W.BurnPerSecond > 0 || W.GroundFire > 0) Out.Add(TEXT("Sets fires"));
		if (W.Slow > 0) Out.Add(TEXT("Slows"));
		if (W.Chains > 0) Out.Add(FString::Printf(TEXT("Jumps to %d more"), W.Chains));
		if (W.Bounces > 0) Out.Add(FString::Printf(TEXT("Bounces to %d more"), W.Bounces));
		const int32 Pierce = W.Pierce + (Run && !W.IsMelee() ? FMath::Max(0, FMath::RoundToInt(Run->GetStat(EScrapStat::Pierce))) : 0);
		if (W.Pierce > 20)
			Out.Add(TEXT("Pierces everything"));
		else if (Pierce > 0 && W.ExplosionRadius <= 0)
		{
			const float Loss = Run ? Run->GetPierceLoss(W) : W.PierceLoss;
			Out.Add(FString::Printf(TEXT("Pierces %d"), Pierce) +
				(Loss > 0.f ? FString::Printf(TEXT(" (-%.0f%% each)"), Loss) : TEXT(" at full damage")));
		}
		if (W.Homing > 0) Out.Add(TEXT("Seeks targets in overhead"));
		return FString::Join(Out, TEXT(",  "));
	}

	FString Amount(double Value)
	{
		return Value >= 99950.0 ? FString::Printf(TEXT("%.0fk"), Value / 1000.0)
			: Value >= 10000.0	? FString::Printf(TEXT("%.1fk"), Value / 1000.0)
								: FText::AsNumber(FMath::RoundToInt(Value)).ToString();
	}

	FString SpecialEffect(const FScrapSpecialDef& S)
	{
		switch (S.Kind)
		{
		case EScrapSpecial::Bomb: return TEXT("Heavy damage to everything on\nscreen. Small ones are scrapped");
		case EScrapSpecial::Shield: return FString::Printf(TEXT("Take no damage\nfor %.0f seconds"), S.Duration);
		case EScrapSpecial::Speed: return FString::Printf(TEXT("+%.0f%% move speed\nfor %.0f seconds"), S.Power, S.Duration);
		case EScrapSpecial::Stun: return FString::Printf(TEXT("Freezes all but the boss\nfor %.0f seconds"), S.Duration);
		default: return FString::Printf(TEXT("+%.0f%% attack speed\nfor %.0f seconds"), S.Power, S.Duration);
		}
	}

	FString StatId(EScrapStat Stat) { return StaticEnum<EScrapStat>()->GetNameStringByValue(static_cast<int64>(Stat)); }

	TArray<const FScrapItemDef*> LinkSource(const UScrapRun& Run, const TArray<FScrapStatMod>& Mods, const TArray<FScrapStatMod>& Links)
	{
		TArray<const FScrapItemDef*> Out;
		for (const TPair<FName, int32>& Own : Run.Items)
			if (const FScrapItemDef* I = Own.Value > 0 ? UScrapBalance::Get().FindItem(Own.Key) : nullptr; I && !I->FromMods.IsEmpty())
				if (Mods.ContainsByPredicate([I](const FScrapStatMod& M) { return M.Stat == I->FromStat; }) &&
					Links.ContainsByPredicate([I](const FScrapStatMod& L)
				{ return I->FromMods.ContainsByPredicate([&L](const FScrapStatMod& M) { return M.Stat == L.Stat; }); }))
					Out.Add(I);
		return Out;
	}

	FString StatHelp(EScrapStat Stat)
	{
		switch (Stat)
		{
		case EScrapStat::MaxHP: return TEXT("Your health. At 0 you are scrapped.");
		case EScrapStat::Regen: return TEXT("Health you get back all the time during a round. Every 10 HP Regen is 1 HP a second.");
		case EScrapStat::LifeSteal:
			return FString::Printf(TEXT("The chance that a hit gives you 1 HP back, up to %d HP a second."), UScrapRun::MaxLeechPerSecond);
		case EScrapStat::Damage:
			return TEXT(
				"Makes all your weapons hit harder, after everything else is added up. Chickens get half of it. Turrets, mines and other gadgets get nothing.");
		case EScrapStat::AttackSpeed: return TEXT("How fast your weapons attack.");
		case EScrapStat::CritChance: return TEXT("The chance of a critical hit. It is added to the crit chance of each weapon.");
		case EScrapStat::Range: return TEXT("How far your weapons reach. Melee weapons get half of it.");
		case EScrapStat::Armor:
			return TEXT("Takes a part off every hit. Each point adds a little less than the one before. Below 0 you take more damage.");
		case EScrapStat::Dodge: return TEXT("The chance that a hit misses you.");
		case EScrapStat::Speed: return TEXT("How fast you move.");
		case EScrapStat::Magnet:
			return TEXT("How far away you pick up bolts, and the chance that a dropped bolt flies to you from anywhere. At 100% they all do.");
		case EScrapStat::Luck: return TEXT("Better rarities in the shop and at level ups, and more drops.");
		case EScrapStat::Salvage: return TEXT("Bolts you are paid when a round ends.");
		case EScrapStat::Harvest: return TEXT("The share of the bolts left on the floor that you get when a round ends.");
		case EScrapStat::Melee:
			return TEXT(
				"Added to each hit of your weapons, as far as they use it. Their cards show how much, and it grows with their tier. % Damage comes on top. Mostly for melee weapons.");
		case EScrapStat::Ranged:
			return TEXT(
				"Added to each hit of your weapons, as far as they use it. Their cards show how much, and it grows with their tier. % Damage comes on top. Mostly for guns.");
		case EScrapStat::Fire:
			return TEXT("Added to each hit of weapons that use it, and to everything of yours that burns: fires, footprints and glowing.");
		case EScrapStat::Engineering:
			return TEXT("Turrets and mines grow with this and nothing else. Blades, shells, zaps and traps get some of it, and so do a few weapons.");
		case EScrapStat::Volatile: return TEXT("The chance that an enemy explodes when it is scrapped, which hurts the ones around it.");
		case EScrapStat::Explosive: return TEXT("Makes all your explosions stronger, on top of Damage.");
		case EScrapStat::Pierce: return TEXT("How many more enemies each shot goes through.");
		case EScrapStat::ExtraLives: return TEXT("Brings you back with full health when you get scrapped. Works once a run.");
		case EScrapStat::EnemyDamage: return TEXT("Changes how hard enemies hit you. Lower is better.");
		default: return FString();
		}
	}

	FString StatNow(const UScrapRun& Run, EScrapStat Stat)
	{
		const float Taken = 100.f * (1.f - Run.GetDamageTakenMultiplier());
		switch (Stat)
		{
		case EScrapStat::MaxHP: return FString::Printf(TEXT("You have %.0f of %.0f HP."), FMath::CeilToFloat(Run.HP), Run.GetMaxHP());
		case EScrapStat::Regen: return FString::Printf(TEXT("Now: %.1f HP back every second."), FMath::Max(0.f, Run.GetStat(Stat)) / 10.f);
		case EScrapStat::Damage:
			return FString::Printf(TEXT("Now: %.2f times the normal damage."), FMath::Max(0.1f, 1.f + Run.GetStat(Stat) / 100.f));
		case EScrapStat::AttackSpeed: return FString::Printf(TEXT("Now: %.2f times as fast."), FMath::Max(0.25f, 1.f + Run.GetStat(Stat) / 100.f));
		case EScrapStat::Armor:
			return FString::Printf(TEXT("Now: hits do %.0f%% %s damage."), FMath::Abs(Taken), Taken < 0.f ? TEXT("more") : TEXT("less"));
		case EScrapStat::EnemyDamage: return FString::Printf(TEXT("Now: enemies do %.0f%% of their damage."), 100.f * Run.GetEnemyDamageMultiplier());
		default: return FString();
		}
	}

	FString ClankerEffects(const FScrapCharacterDef& Chosen)
	{
		const UScrapBalance& B = UScrapBalance::Get();
		FString Effects = UScrapRun::DescribeMods(Chosen.Mods);
		if (Chosen.MaxWeapons > 0)
			Effects += FString::Printf(
				TEXT("\n%s %d weapons"), Chosen.MaxWeapons > B.MaxWeapons ? TEXT("Holds up to") : TEXT("Only holds"), Chosen.MaxWeapons);
		if (!Chosen.WeaponMods.IsEmpty()) Effects += TEXT("\nFor every weapon held:\n") + UScrapRun::DescribeMods(Chosen.WeaponMods);
		if (Chosen.SetScale != 1.f) Effects += FString::Printf(TEXT("\nWeapon set bonuses x%.0f"), Chosen.SetScale);
		if (Chosen.ArenaScale != 1.f)
			Effects += FString::Printf(TEXT("\nThe arena is %.0f%% %s"), 100.f * FMath::Abs(Chosen.ArenaScale - 1.f),
				Chosen.ArenaScale > 1.f ? TEXT("bigger") : TEXT("smaller"));
		if (Chosen.ChickenFavor > 1.f) Effects += TEXT("\nThe shop has more\nfor its chicken");
		if (Chosen.bNoWeapons) Effects += TEXT("\nCannot hold any weapons");
		if (Chosen.MaxDodge > 0.f)
			Effects += FString::Printf(TEXT("\nDodge counts up to %.0f%%, not %.0f%%"), Chosen.MaxDodge, UScrapBalance::Get().MaxDodge);
		if (Chosen.TurretSpread != 1.f) Effects += TEXT("\nIts turrets stand close together");
		if (Chosen.bStandToAttack) Effects += TEXT("\nCannot attack while moving");
		if (Chosen.HurtBlast > 0.f)
			Effects += FString::Printf(TEXT("\nExplodes when hurt for %.0f damage,\n+%.0f per 1%% Damage, max every %.1f s"), Chosen.HurtBlast,
				Chosen.HurtBlastPerDamage, Chosen.HurtBlastSeconds);
		if (Chosen.RegenScale != 1.f)
			Effects += FString::Printf(TEXT("\nGains %.0f%% more HP regen\nfrom items and level ups"), 100.f * (Chosen.RegenScale - 1.f));
		if (Chosen.bMeleeOnly) Effects += TEXT("\nThe shop only offers it\nmelee weapons");
		for (const FScrapPerkMod& P : Chosen.Perks) Effects += TEXT("\n") + UScrapRun::DescribePerk(P.Perk, P.Amount);
		for (const FName& Id : Chosen.StartingItems)
			if (const FScrapItemDef* I = B.FindItem(Id)) Effects += TEXT("\nOwns: ") + I->DisplayName;
		Effects.TrimStartAndEndInline();
		if (Chosen.StartingBolts > 0) Effects += FString::Printf(TEXT("\nStarts with %d bolts"), Chosen.StartingBolts);
		return Effects;
	}

	namespace
	{
		const TCHAR* Numerals[] = { TEXT(""), TEXT(" II"), TEXT(" III"), TEXT(" IV") };
	}

	FString TierName(int32 Tier) { return Numerals[FMath::Clamp(Tier - 1, 0, 3)]; }
}
