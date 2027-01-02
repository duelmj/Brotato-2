// How the test bot shops: like someone who knows the game and thinks about the build in front of them.
#include "ScrapBot.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapRun.h"

namespace
{
	/** What the bot was offered and what it took, for spotting cards nobody wants. */
	struct FScrapSeen
	{
		int32 Seen = 0, Bought = 0;
		float Worth = 0.f, Rate = 0.f;
	};
	TMap<FName, FScrapSeen> ShopSeen;

	// How much each stat helps, measured by playing the same fights with and without it (Tools/Playtest.py).
	// Order: damage and attack speed, crit, max HP, armor, dodge, enemy damage, regen, life steal, speed, range, pierce, volatile, extra life, each point of Melee, Ranged, Fire or Engineering that something uses.
	const float ShopTune[] = { 1.f, 0.9f, 0.75f, 0.75f, 0.95f, 0.9f, 0.36f, 0.3f, 0.35f, 0.5f, 5.f, 0.6f, 32.f, 1.f };

	/** The same for effects, for each point of the effect. */
	float PerkTune(EScrapPerk Perk)
	{
		switch (Perk)
		{
		case EScrapPerk::Medic: return 7.f;
		case EScrapPerk::Rage: return 0.2f;
		case EScrapPerk::Steady: return 0.06f;
		case EScrapPerk::Bubble: return 4.5f;
		case EScrapPerk::Kits: return 0.045f;
		case EScrapPerk::Ignite: return 0.45f;
		case EScrapPerk::BigGame: return 0.16f;
		case EScrapPerk::Chicken: return 14.f;
		case EScrapPerk::ChickenDamage:
		case EScrapPerk::ChickenSpeed: return 0.12f;
		case EScrapPerk::ChickenEggs: return 5.f;
		case EScrapPerk::ChickenFire: return 4.f;
		case EScrapPerk::ChickenLaser: return 6.f;
		case EScrapPerk::ChickenHeal: return 0.2f;
		case EScrapPerk::KitPower: return 0.03f;
		case EScrapPerk::Execute: return 0.95f;
		case EScrapPerk::BoltZap: return 0.43f;
		case EScrapPerk::Momentum: return 0.38f;
		case EScrapPerk::FirstBlood: return 0.18f;
		case EScrapPerk::SlowHit: return 0.5f;
		case EScrapPerk::CritBlast: return 0.22f;
		case EScrapPerk::Aura: return 0.47f;
		case EScrapPerk::HazardProof: return 0.12f;
		case EScrapPerk::TrapPower: return 0.06f;
		case EScrapPerk::Glow: return 8.f;
		case EScrapPerk::Trail: return 9.f;
		case EScrapPerk::Crowd: return 4.5f;
		case EScrapPerk::ServerTurret: return 12.f;
		default: return 0.f;
		}
	}

	float Log(float After, float Before) { return 100.f * FMath::Loge(FMath::Max(0.05f, After) / FMath::Max(0.05f, Before)); }

	/** Weapons that play better or worse than their numbers suggest, measured in thousands of trial fights. */
	float InPractice(FName Id)
	{
		static const TMap<FName, float> Known = { { "HubcapTosser", 1.25f }, { "BarcodeZapper", 1.25f }, { "ArcWelder", 1.25f },
			{ "LoudNeighbour", 1.2f }, { "NeedleChoir", 1.15f }, { "BadNeighbour", 1.2f }, { "MeatLocker", 1.1f }, { "SawSlinger", 1.05f },
			{ "HighNoon", 0.9f }, { "WreckingYoyo", 1.15f }, { "Sledge", 1.15f }, { "JumperCables", 1.1f }, { "DinnerGong", 1.1f },
			{ "BoomKettle", 1.1f }, { "NukeLauncher", 2.2f }, { "Eruptor", 1.2f }, { "SpentRod", 1.25f } };
		const float* F = Known.Find(Id);
		return F ? *F : 1.f;
	}

	/** Every run likes some weapons a little more than others, as people do. The same run always likes the same ones. */
	float Fancy(const UScrapRun& Run, FName Id)
	{
		return 0.85f + 0.3f * (HashCombine(GetTypeHash(Id.ToString()), GetTypeHash(Run.Rng.GetInitialSeed())) % 1000) / 1000.f;
	}

	/** A number from 0 to 1 that is always the same for this run and this thing. */
	float Dice(const UScrapRun& Run, const FString& What)
	{
		return HashCombine(GetTypeHash(What), GetTypeHash(Run.Rng.GetInitialSeed() + 77)) % 1000 / 1000.f;
	}

	constexpr float LateRound = 16.f;

	/** Rough damage a second of everything you hold and own, counting how many things each hits. Plus and Perk ask what more of something would do. */
	struct FScrapMore
	{
		EScrapStat Stat = EScrapStat::Count;
		float Amount = 0.f;
		EScrapPerk Perk = EScrapPerk::None;
		float N = 0.f;
	};

	/** How many enemies a shot is worth, when each one takes some of its damage. */
	float Through(int32 Pierce, float Loss)
	{
		float Sum = 0.f, Left = 1.f;
		for (int32 i = 0; i < FMath::Min(Pierce, 6); ++i) Sum += Left *= 1.f - Loss / 100.f;
		return 0.25f * Sum;
	}

	float GunPower(const UScrapRun& Run, const FScrapWeaponDef& W, int32 Tier, const FScrapMore& More)
	{
		const UScrapBalance& B = UScrapBalance::Get();
		const float Chance = FMath::Clamp((W.CritChance + Run.GetStat(EScrapStat::CritChance)) / 100.f, 0.f, 1.f);
		const int32 Extra = FMath::Max(0, FMath::RoundToInt(Run.GetStat(EScrapStat::Pierce)));
		float Hits = 1.f + (W.IsMelee() || W.ExplosionRadius > 0.f ? 0.f : Through(W.Pierce + Extra, Run.GetPierceLoss(W))) + 0.25f * W.Chains +
			0.25f * W.Bounces + (W.ExplosionRadius > 0.f ? 0.9f + W.ExplosionRadius / 400.f : 0.f);
		if (W.Melee == EScrapMelee::Swing || W.Melee == EScrapMelee::Slam || W.Melee == EScrapMelee::Spin) Hits = 1.7f;
		if (W.SecondHit > 1.f) Hits *= 1.f + (W.SecondHit - 1.f) * 0.35f;
		const float Own = (Run.GetBaseHit(W, Tier, More.Stat, More.Amount) * W.Pellets * (1.f + Chance * (W.CritMultiplier - 1.f)) / W.Cooldown /
								  Run.GetCooldownMultiplier() +
							  Run.GetBaseBurn(W, Tier, More.Stat, More.Amount) * 1.5f) *
			Hits * InPractice(W.Id) * Fancy(Run, W.Id) * Run.GetDamageMultiplier();
		return Own;
	}

	float TurretPower(const UScrapRun& Run, EScrapSentry Kind, float Strength, const FScrapMore& More)
	{
		const FScrapTurretDef& T = UScrapBalance::Get().Turrets[static_cast<int32>(Kind)];
		if (Kind == EScrapSentry::Medic) return 0.f;
		const float Crit = Run.GetPerk(EScrapPerk::TurretCrit) + (More.Perk == EScrapPerk::TurretCrit ? More.N : 0.f),
					Fast = Run.GetPerk(EScrapPerk::TurretSpeed) + (More.Perk == EScrapPerk::TurretSpeed ? More.N : 0.f);
		const float Hits = (T.Explosion > 0.f ? 1.9f : 1.f + 0.2f * FMath::Min(T.Pierce, 4)) *
			(T.Range < 700.f ? 0.5f : 0.8f); // it stands still, so often nothing is near
		return Run.GetTurretHit(T, Strength, More.Stat, More.Amount) * (1.f / T.Cooldown + T.Burn * 1.5f) * Hits *
			(1.f + FMath::Min(Crit, 100.f) / 100.f) * (1.f + Fast / 100.f);
	}

	/** What is left behind by items: turrets, mines and blades. */
	float GadgetPower(const UScrapRun& Run, const FScrapMore& More)
	{
		const UScrapBalance& B = UScrapBalance::Get();
		auto Have = [&](EScrapPerk P) { return Run.GetPerk(P) + (More.Perk == P ? More.N : 0.f); };
		float Sum = Have(EScrapPerk::Sentry) * TurretPower(Run, EScrapSentry::Gun, 1.f, More) +
			Have(EScrapPerk::FireSentry) * TurretPower(Run, EScrapSentry::Fire, 1.f, More) +
			Have(EScrapPerk::LaserSentry) * TurretPower(Run, EScrapSentry::Laser, 1.f, More) +
			Have(EScrapPerk::RocketSentry) * TurretPower(Run, EScrapSentry::Rocket, 1.f, More);
		Sum += Have(EScrapPerk::Mines) * Run.GetMineHit(More.Stat, More.Amount) / B.MineSeconds * 1.6f;
		const float Points = FMath::Max(0.f, Run.GetStat(EScrapStat::Engineering) + (More.Stat == EScrapStat::Engineering ? More.Amount : 0.f));
		Sum += Have(EScrapPerk::Orbit) * (B.OrbitDamage * (1.f + Points * 0.1f) + B.OrbitDamagePerRound * Run.GetShopRound()) * 0.5f;
		Sum += Have(EScrapPerk::Airstrike) * (22.f * (1.f + Points * 0.1f) + 4.5f * Run.GetShopRound()) / B.AirstrikeSeconds * 1.6f;
		return Sum;
	}

	float Power(const UScrapRun& Run, const TArray<FScrapOwnedWeapon>& Held, const FScrapMore& More = FScrapMore(),
		TFunctionRef<float(const FScrapWeaponDef&)> Like = [](const FScrapWeaponDef&) { return 1.f; })
	{
		float Sum = GadgetPower(Run, More);
		for (const FScrapOwnedWeapon& Own : Held)
			if (const FScrapWeaponDef* W = UScrapBalance::Get().FindWeapon(Own.Id))
			{
				float One = GunPower(Run, *W, Own.Tier, More);
				if (W->Turret > 0.f)
					One += TurretPower(Run, UScrapRun::TurretOfTier(Own.Tier),
						W->Turret * UScrapBalance::ForTier(UScrapBalance::Get().WeaponTierDamage, Own.Tier), More);
				if (W->MineSeconds > 0.f) One += Run.GetMineHit(More.Stat, More.Amount) / UScrapRun::MineWait(*W, Own.Tier) * 1.6f;
				Sum += One * Like(*W);
			}
		return FMath::Max(1.f, Sum);
	}
}

float AScrapBot::Care = 1.f;
float AScrapBot::Saver = 1.f;
FName AScrapBot::Style;
AScrapBot::EShopper AScrapBot::Shopper = AScrapBot::EShopper::Best;
FName AScrapBot::OnlySpecial;

namespace
{
	/** How a plan changes what a stat is worth. */
	float Taste(FName Style, EScrapStat Stat, bool bSafety, bool bMoney, int32 RoundsLeft)
	{
		if (Style.IsNone()) return 1.f;
		const bool bHurts =
			Stat == EScrapStat::Damage || Stat == EScrapStat::AttackSpeed || Stat == EScrapStat::CritChance || Stat == EScrapStat::Pierce;
		const bool bFast = Stat == EScrapStat::Speed || Stat == EScrapStat::Dodge;
		if (Style == "tank") return bSafety ? 1.9f : 0.8f;
		if (Style == "damage") return bHurts ? 1.9f : 0.8f;
		if (Style == "money") return bMoney ? (RoundsLeft > 9 ? 3.f : 1.f) : 1.f;
		if (Style == "speed") return bFast ? 2.5f : 0.85f;
		if (Style == "gadgets") return Stat == EScrapStat::Engineering ? 2.f : 1.f;
		if (Style == "melee") return Stat == EScrapStat::Melee ? 1.5f : 1.f;
		if (Style == "guns") return Stat == EScrapStat::Ranged ? 1.5f : 1.f;
		return 1.f;
	}

	float GunTaste(FName Style, const FScrapWeaponDef& W)
	{
		return Style == "melee"												? (W.IsHand() ? 2.2f : 0.6f)
			: Style == "guns"												? (W.IsHand() ? 0.5f : 1.5f)
			: Style == "gadgets" && (W.Turret > 0.f || W.MineSeconds > 0.f) ? 2.2f
																			: 1.f;
	}

	bool IsGadget(EScrapPerk Perk)
	{
		return UScrapRun::IsGadget(Perk) || Perk == EScrapPerk::Chicken || Perk == EScrapPerk::Glow || Perk == EScrapPerk::Trail ||
			Perk == EScrapPerk::ChickenDamage || Perk == EScrapPerk::ChickenSpeed || Perk == EScrapPerk::ChickenEggs ||
			Perk == EScrapPerk::ChickenFire || Perk == EScrapPerk::ChickenLaser;
	}
}

float AScrapBot::WorthOfStat(const UScrapRun& Run, EScrapStat Stat, float Amount, int32 RoundsLeft)
{
	const bool bSafety = Stat == EScrapStat::MaxHP || Stat == EScrapStat::Armor || Stat == EScrapStat::Dodge || Stat == EScrapStat::EnemyDamage ||
		Stat == EScrapStat::Regen || Stat == EScrapStat::LifeSteal;
	const bool bMoney = Stat == EScrapStat::Salvage || Stat == EScrapStat::Harvest || Stat == EScrapStat::Luck || Stat == EScrapStat::Magnet;
	return PlainWorth(Run, Stat, Amount, RoundsLeft) *
		(bSafety		 ? Care
				: bMoney ? (RoundsLeft > 8 ? Saver : 1.f)
						 : 1.f) *
		Taste(Style, Stat, bSafety, bMoney, RoundsLeft);
}

/** The same for a whole change, with everything that follows from it when something you own turns one stat into another. */
float AScrapBot::WorthOfMod(const UScrapRun& Run, const FScrapStatMod& Mod, int32 RoundsLeft)
{
	float Worth = WorthOfStat(Run, Mod.Stat, Mod.Amount, RoundsLeft);
	for (const FScrapStatMod& M : Run.GetLinked({ Mod })) Worth += WorthOfStat(Run, M.Stat, M.Amount, RoundsLeft);
	return Worth;
}

/** How much stronger this change makes the clanker, where 1 is about one percent. */
float AScrapBot::PlainWorth(const UScrapRun& Run, EScrapStat Stat, float Amount, int32 RoundsLeft)
{
	if (Amount > 0.f && Run.IsWasted(Stat)) return 0.f;
	const float Now = Run.GetStat(Stat), Then = Now + Amount;
	const float HP = Run.GetMaxHP();
	int32 Hands = 0;
	for (const FScrapOwnedWeapon& W : Run.Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Hands += D->IsHand();
	const float Guns = 1.f - static_cast<float>(Hands) / FMath::Max(1, Run.Weapons.Num());
	// Money is worth what it buys, and only if there are rounds left to spend it.
	const float Bolt = 0.4f / (1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run.ShopRound - 1));
	const float Later = FMath::Min(RoundsLeft, 10) * 0.7f;
	switch (Stat)
	{
	case EScrapStat::Melee:
	case EScrapStat::Ranged:
	case EScrapStat::Fire:
	case EScrapStat::Engineering:
	{
		FScrapMore More;
		More.Stat = Stat;
		More.Amount = Amount;
		// What it does now, and a little for the weapons still to come.
		return ShopTune[13] *
			(Log(Power(Run, Run.Weapons, More), Power(Run, Run.Weapons)) + (Run.IsWasted(Stat) ? 0.f : 0.012f * Amount * FMath::Min(RoundsLeft, 12)));
	}
	case EScrapStat::AttackSpeed:
		if (Run.IsWasted(Stat)) return 0.f; // fall through
	case EScrapStat::Damage:
	{
		// Turrets and mines get nothing from it.
		const float All = Power(Run, Run.Weapons), Left = Run.GetHurtBlast() > 0.f ? 0.f : GadgetPower(Run, FScrapMore()) / All;
		return ShopTune[0] * (1.f - 0.9f * FMath::Min(1.f, Left)) * Log(1.f + Then / 100.f, 1.f + Now / 100.f);
	}
	case EScrapStat::CritChance:
		return ShopTune[1] * Log(1.08f + FMath::Clamp(Then, -8.f, 92.f) / 100.f, 1.08f + FMath::Clamp(Now, -8.f, 92.f) / 100.f);
	case EScrapStat::MaxHP: return ShopTune[2] * Log(FMath::Max(1.f, Then), FMath::Max(1.f, Now));
	case EScrapStat::Armor:
	{
		auto Taken = [](float A)
		{
			const float H = UScrapBalance::Get().ArmorHalfPoint;
			return A >= 0.f ? H / (H + A) : 2.f - H / (H - A);
		};
		return ShopTune[3] * Log(Taken(Now), Taken(Then));
	}
	case EScrapStat::Dodge:
	{
		const float Cap = Run.GetMaxDodge();
		return ShopTune[4] * Log(1.f - FMath::Clamp(Now, 0.f, Cap) / 100.f, 1.f - FMath::Clamp(Then, 0.f, Cap) / 100.f);
	}
	case EScrapStat::EnemyDamage:
	{
		const float Floor = UScrapBalance::Get().EnemyDamageFloor;
		return ShopTune[5] * Log(FMath::Max(Floor, 1.f + Now / 100.f), FMath::Max(Floor, 1.f + Then / 100.f));
	}
	case EScrapStat::Regen: return ShopTune[6] * Log(HP + 4.f * FMath::Max(0.f, Then), HP + 4.f * FMath::Max(0.f, Now));
	case EScrapStat::LifeSteal:
		return (Run.GetHurtBlast() > 0.f ? 0.1f : 1.f) * ShopTune[7] *
			Log(HP + 6.f * FMath::Clamp(Then, 0.f, 25.f), HP + 6.f * FMath::Clamp(Now, 0.f, 25.f));
	case EScrapStat::Speed: return ShopTune[8] * Log(1.f + FMath::Clamp(Then, -60.f, 90.f) / 100.f, 1.f + FMath::Clamp(Now, -60.f, 90.f) / 100.f);
	case EScrapStat::Range: return ShopTune[9] * (0.4f + 0.6f * Guns) * Log(1.f + Then / 100.f, 1.f + Now / 100.f);
	case EScrapStat::Pierce: return ShopTune[10] * Guns * Amount / (1.f + 0.5f * FMath::Max(0.f, Now));
	case EScrapStat::Volatile: return ShopTune[11] * Amount / (1.f + FMath::Max(0.f, Now) / 50.f);
	case EScrapStat::Explosive:
	{
		// Only as good as the share of the damage that comes from explosions.
		float Share = Run.GetHurtBlast() > 0.f ? 1.f : FMath::Min(0.3f, Run.GetStat(EScrapStat::Volatile) * 0.006f);
		for (const FScrapOwnedWeapon& W : Run.Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Share += D->ExplosionRadius > 0.f ? 0.7f / Run.Weapons.Num() : 0.f;
		return ShopTune[0] * FMath::Min(1.f, Share) * Log(FMath::Max(0.1f, 1.f + Then / 100.f), FMath::Max(0.1f, 1.f + Now / 100.f));
	}
	case EScrapStat::ExtraLives: return ShopTune[12] * Amount;
	case EScrapStat::Salvage: return Amount * Later * Bolt;
	case EScrapStat::Harvest:
		return (FMath::Clamp(Then, 0.f, 100.f) - FMath::Clamp(Now, 0.f, 100.f)) * 0.2f * Later * Bolt; // about 20 bolts are left behind each round
	case EScrapStat::Magnet: return 0.3f * Amount / (1.f + FMath::Max(0.f, Now) / 40.f);
	case EScrapStat::Luck: return 0.012f * Amount * FMath::Min(RoundsLeft, 12) / (1.f + FMath::Max(0.f, Now) / 120.f);
	default: return 0.f;
	}
}

float AScrapBot::WorthOfItem(const UScrapRun& Run, const FScrapItemDef& I, int32 RoundsLeft)
{
	float Worth = 0.f;
	for (const FScrapStatMod& M : I.Mods) Worth += WorthOfStat(Run, M.Stat, M.Amount, RoundsLeft);
	for (const FScrapStatMod& M : I.RoundMods) Worth += WorthOfStat(Run, M.Stat, M.Amount * RoundsLeft * 0.5f, RoundsLeft);

	if (I.IsBuild())
	{
		const int32 Steps = Run.GetBuildSteps(I);
		for (const TArray<FScrapStatMod>* Mods : { &I.ForMods, &I.FromMods })
			for (const FScrapStatMod& M : *Mods) Worth += WorthOfStat(Run, M.Stat, M.Amount * Steps, RoundsLeft);
		// A link grows with what it counts, so raising that is worth more too. The build is still growing.
		if (Steps > 0) Worth *= 1.f + 0.03f * RoundsLeft;
	}
	const float N = I.PerkAmount, Have = Run.GetPerk(I.Perk);
	const float Bolt = 0.4f / (1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run.ShopRound - 1));
	const float Income = 90.f + 16.f * Run.ShopRound, Later = FMath::Min(RoundsLeft, 10) * 0.7f;
	const float Hens = Run.GetPerk(EScrapPerk::Chicken);
	// What it changes about other stats, when something you own turns one into another.
	for (const FScrapStatMod& M : Run.GetLinked(I.Mods)) Worth += WorthOfStat(Run, M.Stat, M.Amount, RoundsLeft);
	const float Tune = PerkTune(I.Perk);
	switch (I.Perk)
	{
	case EScrapPerk::None: break;
	// Money and luck: what they bring in over the rounds that are left.
	case EScrapPerk::Bandits: Worth += N / 100.f * 0.15f * 40.f * Later * Bolt; break;
	case EScrapPerk::Interest: Worth += 0.3f * N * Later * Bolt; break;
	case EScrapPerk::DoubleBolt: Worth += N / 100.f * Income * Later * Bolt; break;
	case EScrapPerk::Discount: Worth += N / 100.f * Income * Later * Bolt; break;
	case EScrapPerk::FreeReroll: Worth += N * (3.f + Run.ShopRound) * Later * Bolt; break;
	case EScrapPerk::DataCenters: Worth += N / 100.f * 3.f * (3.f + 0.35f * Run.ShopRound + 0.12f * 25.f) * 0.7f * Later * Bolt; break;
	case EScrapPerk::Boxes: Worth += N / 100.f * 3.f * 0.12f * 0.7f * 35.f * Later * Bolt; break;
	case EScrapPerk::ChickenBolts: Worth += Hens > 0.f ? N / 100.f * 0.3f * 50.f * Later * Bolt : 0.f; break;
	case EScrapPerk::Unplug: Worth += 0.9f * RoundsLeft; break;
	case EScrapPerk::ChickenGold: Worth += Hens > 0.f ? N * 35.f * Later * Bolt : 0.f; break;
	case EScrapPerk::Learning: Worth += N / 100.f * 1.4f * RoundsLeft * 4.f; break;
	case EScrapPerk::KillHP: Worth += WorthOfStat(Run, EScrapStat::MaxHP, N * 6.f * RoundsLeft * 0.5f, RoundsLeft); break;
	case EScrapPerk::StartHurt: Worth -= Run.ShopRound < 6 ? 60.f : 5.f; break; // one careful round, which takes some gear
	case EScrapPerk::Sentry:
	case EScrapPerk::FireSentry:
	case EScrapPerk::LaserSentry:
	case EScrapPerk::RocketSentry:
	case EScrapPerk::Mines:
	case EScrapPerk::Orbit:
	case EScrapPerk::Airstrike:
	case EScrapPerk::TurretCrit:
	case EScrapPerk::TurretSpeed:
	{
		FScrapMore More;
		More.Perk = I.Perk;
		More.N = N;
		Worth += ShopTune[0] * Log(Power(Run, Run.Weapons, More), Power(Run, Run.Weapons));
		break;
	}
	case EScrapPerk::PierceKeep:
	case EScrapPerk::Bounce:
	{
		float Share = 0.f;
		for (const FScrapOwnedWeapon& W : Run.Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id))
				Share += D->IsMelee() || D->ExplosionRadius > 0.f || D->Pierce > 20						? 0.f
					: I.Perk == EScrapPerk::Bounce || D->Pierce + Run.GetStat(EScrapStat::Pierce) > 0.f ? 1.f / Run.Weapons.Num()
																										: 0.f;
		Worth += (I.Perk == EScrapPerk::Bounce ? 15.f : 0.16f) * N * Share;
		break;
	}
	case EScrapPerk::Mixed: Worth += N * (Run.HoldsBoth() ? 0.75f : 0.1f); break;
	case EScrapPerk::Loner: Worth += 0.35f * N * Run.GetEmptySlots(); break;
	case EScrapPerk::Hoard: Worth += 0.3f * N; break;
	case EScrapPerk::BurnPower:
	case EScrapPerk::BlastPower:
	{
		// Only as good as the weapons that use it.
		float Share = I.Perk == EScrapPerk::BurnPower ? FMath::Min(0.35f, Run.GetPerk(EScrapPerk::Ignite) * 0.006f)
													  : FMath::Min(0.3f, Run.GetStat(EScrapStat::Volatile) * 0.006f);
		for (const FScrapOwnedWeapon& W : Run.Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id))
				Share += (I.Perk == EScrapPerk::BurnPower ? D->BurnPerSecond > 0.f : D->ExplosionRadius > 0.f) ? 0.6f / Run.Weapons.Num() : 0.f;
		Worth += 0.8f * N * Share;
		break;
	}
	case EScrapPerk::RerollPower: Worth += 1.1f * N; break;
	default: Worth += Tune * N / (1.f + 0.25f * (N > 0.f ? Have / N : 0.f)) * (I.bNeedsChicken ? FMath::Min(3.f, Hens) : 1.f); break;
	}
	// A lucky item only pays off when there are many shops left to use it.
	if (I.IsLucky()) Worth += 0.1f * RoundsLeft;
	if (Style == "chicken") Worth *= I.bNeedsChicken || I.Perk == EScrapPerk::Chicken ? 3.f : 0.9f;
	if (Style == "gadgets") Worth *= IsGadget(I.Perk) ? 2.8f : 0.9f;
	return Worth;
}

bool AScrapBot::SpendWisely(UScrapRun& Run, int32 Actions, FString* Told)
{
	auto Tell = [Told](const FString& What)
	{
		if (Told) *Told = What;
	};
	const UScrapBalance& B = UScrapBalance::Get();
	const int32 RoundsLeft = FMath::Max(1, B.Rounds.Num() - Run.ShopRound);
	const float Dear = 1.f + B.PriceGrowthPerRound * (Run.ShopRound - 1);
	bool bNew = true;

	auto Arsenal = [&](const TArray<FScrapOwnedWeapon>& Held)
	{ return Power(Run, Held, FScrapMore(), [](const FScrapWeaponDef& W) { return GunTaste(Style, W); }); };
	auto One = [&](const FScrapOwnedWeapon& W) { return Arsenal({ W }); };
	// What the sets of these weapons add up to.
	auto Sets = [&](const TArray<FScrapOwnedWeapon>& Held)
	{
		float Sum = 0.f;
		for (const FScrapSetDef& Set : B.Sets)
		{
			int32 N = 0;
			for (const FScrapOwnedWeapon& W : Held)
				if (const FScrapWeaponDef* D = B.FindWeapon(W.Id)) N += D->Sets.Contains(Set.Id);
			if (N > 1)
				for (const FScrapStatMod& M : Set.Mods)
					Sum += WorthOfStat(Run, M.Stat, M.Amount * FMath::Min(N - 1, 5) * Run.GetCharacter().SetScale, RoundsLeft);
		}
		return Sum;
	};

	for (int32 Turn = 0; Turn < 60; ++Turn)
	{
		const bool bFull = Run.Weapons.Num() >= Run.GetMaxWeapons();
		// Two of a kind only become one when the slot is needed.
		if (bFull)
		{
			bool bCombined = false;
			for (int32 i = 0; i < Run.Weapons.Num() && !bCombined; ++i) bCombined = Run.TryCombine(i);
			if (bCombined)
			{
				Tell(TEXT("combined two weapons into a better one."));
				if (--Actions <= 0) return true;
				continue;
			}
		}

		const float Have = FMath::Max(1.f, Arsenal(Run.Weapons)), HaveSets = Sets(Run.Weapons);
		int32 Best = INDEX_NONE, SwapOut = INDEX_NONE, Dream = INDEX_NONE;
		float BestRate = 0.f, DreamRate = 0.f;
		TArray<TPair<FName, TPair<float, float>>> Rated;
		TArray<TTuple<float, int32, int32>> Payable; // rate, offer, weapon to trade in
		for (int32 i = 0; i < Run.Offers.Num(); ++i)
		{
			const FScrapOffer& O = Run.Offers[i];
			if (O.bSold) continue;
			float Worth = 0.f, Price = O.Price;
			int32 Swap = INDEX_NONE;
			if (O.Kind == EScrapOfferKind::Weapon)
			{
				const FScrapOwnedWeapon Gun{ O.Id, O.Tier };
				TArray<FScrapOwnedWeapon> Held = Run.Weapons;
				const int32 Twin = O.Tier < UScrapRun::MaxTier ? Held.Find(Gun) : INDEX_NONE;
				if (!bFull)
					Held.Add(Gun);
				else if (Twin != INDEX_NONE)
					Held[Twin].Tier++;
				else
				{
					// Trade in whichever weapon is missed the least.
					float Least = MAX_flt;
					for (int32 w = 0; w < Held.Num(); ++w)
						if (const float Its = One(Held[w]); Its < Least)
						{
							Least = Its;
							Swap = w;
						}
					if (Swap == INDEX_NONE) continue;
					Price = FMath::Max(1.f, Price - Run.GetSellValue(Swap));
					Held[Swap] = Gun;
				}
				Worth = ShopTune[0] * Log(Arsenal(Held), Have) + (Sets(Held) - HaveSets) * (Style == "sets" ? 4.f : 1.f);
				if (Run.GetCharacter().WeaponMods.Num() > 0 && !bFull)
					for (const FScrapStatMod& M : Run.GetCharacter().WeaponMods) Worth += WorthOfStat(Run, M.Stat, M.Amount, RoundsLeft);
			}
			else if (O.Kind == EScrapOfferKind::Special)
				Worth = 26.f;
			else if (const FScrapItemDef* I = B.FindItem(O.Id))
				Worth = WorthOfItem(Run, *I, RoundsLeft);
			if (Shopper == EShopper::Wild)
			{
				const float Mood = Dice(Run, O.Id.ToString());
				Worth = Worth * (0.25f + 1.75f * Mood) + 12.f * (Mood - 0.5f);
			}
			else if (Shopper == EShopper::Curious && Dice(Run, O.Id.ToString()) < 0.08f)
				Worth = FMath::Max(0.f, Worth) + 35.f;
			const float Rate = Worth / FMath::Max(1.f, Price) * Dear;
			if (bNew) Rated.Emplace(O.Kind == EScrapOfferKind::Item && O.bLocked ? NAME_None : O.Id, TPair<float, float>(Worth, Rate));
			const bool bCanPay = O.Price <= Run.Bolts + (Swap != INDEX_NONE ? Run.GetSellValue(Swap) : 0);
			if (bCanPay) Payable.Emplace(Rate, i, Swap);
			if (bCanPay && Rate > BestRate)
			{
				BestRate = Rate;
				Best = i;
				SwapOut = Swap;
			}
			else if (!bCanPay && Rate > DreamRate && Swap == INDEX_NONE)
			{
				DreamRate = Rate;
				Dream = i;
			}
		}
		for (const auto& R : Rated)
			if (!R.Key.IsNone())
			{
				FScrapSeen& S = ShopSeen.FindOrAdd(R.Key);
				++S.Seen;
				S.Worth += R.Value.Key;
				S.Rate += R.Value.Value;
			}
		bNew = false;

		// Fussy while there is money to look for something better, less so with the last bolts.
		const int32 Reroll = Run.GetRerollCost();
		const bool bCanReroll = Reroll == 0 || (Run.Bolts >= Reroll + 14.f * Dear && Reroll < 9.f * Dear);
		const float Enough = bCanReroll ? 0.42f : 0.2f;
		if (Shopper == EShopper::Second && BestRate > Enough)
		{
			Payable.Sort([](const auto& A, const auto& Z) { return A.template Get<0>() > Z.template Get<0>(); });
			const int32 Want = Dice(Run, FString::Printf(TEXT("%d %d"), Run.ShopRound, Turn)) < 0.6f ? 1 : 2;
			for (int32 i = FMath::Min(Want, Payable.Num() - 1); i > 0; --i)
				if (Payable[i].Get<0>() > Enough)
				{
					BestRate = Payable[i].Get<0>();
					Best = Payable[i].Get<1>();
					SwapOut = Payable[i].Get<2>();
					break;
				}
		}
		if (Best != INDEX_NONE && BestRate > Enough)
		{
			const FName Id = Run.Offers[Best].Id;
			const FScrapWeaponDef* Gun = B.FindWeapon(Id);
			const FScrapItemDef* Thing = B.FindItem(Id);
			const FScrapSpecialDef* Power = B.FindSpecial(Id);
			const FString Name = Gun ? Gun->DisplayName : Thing ? Thing->DisplayName : Power ? Power->DisplayName : Id.ToString();
			const FScrapWeaponDef* Old = SwapOut != INDEX_NONE ? B.FindWeapon(Run.Weapons[SwapOut].Id) : nullptr;
			Tell(FString::Printf(
				TEXT("bought %s for %d bolts%s."), *Name, Run.Offers[Best].Price, Old ? *(TEXT(", and sold ") + Old->DisplayName) : TEXT("")));
			const bool bLocked = Run.Offers[Best].bLocked;
			if (SwapOut != INDEX_NONE)
			{
				const int32 Index = Run.Offers[Best].Price;
				Run.SellWeapon(SwapOut);
				if (Run.Bolts < Index) break;
			}
			const EScrapBuyResult Result = Run.TryBuy(Best);
			if (Result != EScrapBuyResult::Bought && Result != EScrapBuyResult::Combined) break;
			ShopSeen.FindOrAdd(Id).Bought += 1;
			if (--Actions <= 0) return true;
			continue;
		}
		if (Dream != INDEX_NONE && DreamRate > 0.8f && RoundsLeft > 1 && !Run.Offers[Dream].bLocked && Run.Offers[Dream].Price < Run.Bolts + 110.f)
			Run.ToggleLock(Dream);
		if (!bCanReroll || !Run.TryReroll()) break;
		bNew = true;
		Tell(TEXT("saw nothing worth buying, so it rerolled."));
		if (--Actions <= 0) return true;
	}
	return false;
}

void AScrapBot::ReportShops()
{
	for (const TPair<FName, FScrapSeen>& S : ShopSeen)
		UE_LOG(LogScrap, Display, TEXT("BOT SHOP %s seen=%d bought=%d worth=%.1f rate=%.2f"), *S.Key.ToString(), S.Value.Seen, S.Value.Bought,
			S.Value.Worth / FMath::Max(1, S.Value.Seen), S.Value.Rate / FMath::Max(1, S.Value.Seen));
	ShopSeen.Reset();
}
