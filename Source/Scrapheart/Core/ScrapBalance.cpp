#include "ScrapBalance.h"
#include "Misc/ConfigCacheIni.h"
#include "ScrapRun.h"

const FScrapWeaponDef* UScrapBalance::FindWeapon(FName Id) const
{
	return Weapons.FindByPredicate([Id](const FScrapWeaponDef& D) { return D.Id == Id; });
}

const FScrapItemDef* UScrapBalance::FindItem(FName Id) const
{
	return Items.FindByPredicate([Id](const FScrapItemDef& D) { return D.Id == Id; });
}

const FScrapCharacterDef* UScrapBalance::FindCharacter(FName Id) const
{
	return Characters.FindByPredicate([Id](const FScrapCharacterDef& D) { return D.Id == Id; });
}

const FScrapSpecialDef* UScrapBalance::FindSpecial(FName Id) const
{
	return Specials.FindByPredicate([Id](const FScrapSpecialDef& D) { return D.Id == Id; });
}

float UScrapBalance::ForTier(const TArray<float>& Values, int32 Tier)
{
	return Values.IsEmpty() ? 1.f : Values[FMath::Clamp(Tier - 1, 0, Values.Num() - 1)];
}

FString UScrapBalance::GetVersion()
{
	FString Out;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Out, GGameIni);
	return Out;
}

int32 UScrapBalance::FindEnemyIndex(FName Id) const
{
	return Enemies.IndexOfByPredicate([Id](const FScrapEnemyDef& D) { return D.Id == Id; });
}

int32 UScrapBalance::FindMapIndex(FName Id) const
{
	return FMath::Max(0, Maps.IndexOfByPredicate([Id](const FScrapMapDef& M) { return M.Id == Id; }));
}

const FScrapMapDef& UScrapBalance::FindMap(FName Id) const
{
	static const FScrapMapDef Plain;
	return Maps.IsEmpty() ? Plain : Maps[FindMapIndex(Id)];
}

int32 UScrapBalance::FindLocalEnemy(FName Id, const FScrapMapDef& Map) const
{
	const FScrapSwap* Swap = Map.Swaps.FindByPredicate([Id](const FScrapSwap& S) { return S.From == Id; });
	return FindEnemyIndex(Swap ? Swap->To : Id);
}

int32 UScrapBalance::FindLevelIndex(FName Id) const
{
	return FMath::Max(0, DifficultyLevels.IndexOfByPredicate([Id](const FScrapLevelDef& L) { return L.Id == Id; }));
}

TArray<FString> UScrapBalance::Validate() const
{
	TArray<FString> Problems;
	if (Characters.IsEmpty()) Problems.Add(TEXT("There are no Characters"));
	for (const FScrapCharacterDef& C : Characters)
		if (!C.bNoWeapons && !FindWeapon(C.StartingWeapon))
			Problems.Add(FString::Printf(TEXT("Character '%s' starts with unknown weapon '%s'"), *C.Id.ToString(), *C.StartingWeapon.ToString()));
	for (const FScrapCharacterDef& C : Characters)
		for (const FName& I : C.StartingItems)
			if (!FindItem(I)) Problems.Add(FString::Printf(TEXT("Character '%s' starts with unknown item '%s'"), *C.Id.ToString(), *I.ToString()));
	for (const FScrapStatGoal& G : StatGoals)
		if (G.Low.Num() != Rounds.Num() || G.High.Num() != Rounds.Num()) Problems.Add(TEXT("StatGoals need a Low and a High for every round"));
	if (FindEnemyIndex(BanditEnemy) == INDEX_NONE) Problems.Add(TEXT("BanditEnemy is unknown"));
	if (Turrets.Num() != 5 ||
		Turrets.ContainsByPredicate([](const FScrapTurretDef& T) { return T.Cooldown <= 0.f || T.Range <= 0.f || T.Damage <= 0.f; }) ||
		MineSeconds <= 0)
		Problems.Add(TEXT("A gadget has a zero or negative number"));
	for (const FScrapSetDef& S : Sets)
	{
		int32 Members = 0;
		for (const FScrapWeaponDef& W : Weapons) Members += W.Sets.Contains(S.Id);
		if (S.Mods.IsEmpty() || Members < 2) Problems.Add(FString::Printf(TEXT("Set '%s' has no bonus or too few weapons"), *S.Id.ToString()));
	}
	for (const FScrapLevelDef& L : DifficultyLevels)
		for (const FScrapNewcomer& N : L.Newcomers)
			if (FindEnemyIndex(N.Enemy) == INDEX_NONE)
				Problems.Add(FString::Printf(TEXT("Difficulty '%s' has unknown enemy '%s'"), *L.Id.ToString(), *N.Enemy.ToString()));
	for (const FScrapEnemyDef& E : Enemies)
	{
		if (E.IsProp() ? E.HP <= 0 || E.Radius <= 0 || E.Height <= 0
					   : E.HP <= 0 || E.Speed <= 0 || E.Radius <= 0 || E.Height <= 0 || E.AttackInterval <= 0)
			Problems.Add(FString::Printf(TEXT("Enemy '%s' has a zero or negative number"), *E.Id.ToString()));
		if (!E.SpawnOnDeath.IsNone() && (FindEnemyIndex(E.SpawnOnDeath) == INDEX_NONE || E.SpawnOnDeath == E.Id))
			Problems.Add(FString::Printf(TEXT("Enemy '%s' spawns something invalid on death"), *E.Id.ToString()));
	}
	TSet<FName> Ids;
	auto Unique = [&](FName Id)
	{
		bool bTwice = false;
		Ids.Add(Id, &bTwice);
		if (bTwice) Problems.Add(FString::Printf(TEXT("Id '%s' is used twice"), *Id.ToString()));
	};
	for (const FScrapWeaponDef& D : Weapons) Unique(D.Id);
	for (const FScrapItemDef& D : Items) Unique(D.Id);
	for (const FScrapItemDef& D : Items)
	{
		if (!D.ForMods.IsEmpty() && D.ForEach != "Melee" && D.ForEach != "Gun" && !FindSet(D.ForEach))
			Problems.Add(FString::Printf(TEXT("Item '%s' counts an unknown kind of weapon"), *D.Id.ToString()));
		if (!D.FromMods.IsEmpty() && (D.FromStat == EScrapStat::Count || D.FromPer <= 0.f))
			Problems.Add(FString::Printf(TEXT("Item '%s' needs FromStat and FromPer"), *D.Id.ToString()));
	}
	for (const FScrapCharacterDef& D : Characters) Unique(D.Id);
	TSet<FName> Awards;
	for (const FScrapAchievementDef& D : Achievements)
	{
		bool bTwice = false;
		Awards.Add(D.Id, &bTwice);
		if (bTwice || D.Target <= 0.f || D.Key.IsNone() || D.DisplayName.IsEmpty())
			Problems.Add(FString::Printf(TEXT("Achievement '%s' is repeated or incomplete"), *D.Id.ToString()));
	}
	for (const FScrapSpecialDef& D : Specials)
	{
		Unique(D.Id);
		if (D.ChargeScale <= 0 || D.Price <= 0 || (D.Kind == EScrapSpecial::Bomb ? D.Power : D.Duration) <= 0)
			Problems.Add(FString::Printf(TEXT("Special '%s' has a zero or negative number"), *D.Id.ToString()));
	}
	if (LevelUps.Num() < 5) Problems.Add(TEXT("There are too few LevelUps"));
	if (DifficultyLevels.IsEmpty()) Problems.Add(TEXT("There are no DifficultyLevels"));
	if (DifficultyFullRound < 2) Problems.Add(TEXT("DifficultyFullRound must be at least 2"));
	for (const FScrapLevelDef& L : DifficultyLevels)
	{
		Unique(L.Id);
		const int32 Boss = FindEnemyIndex(L.Boss);
		if (Boss == INDEX_NONE || Enemies[Boss].Brain != EScrapBrain::Boss)
			Problems.Add(FString::Printf(TEXT("Difficulty '%s' has no final boss"), *L.Id.ToString()));
		if (L.Enemies.EnemyHP <= 0 || L.Enemies.EnemyDamage < 0 || L.Enemies.EnemySpeed <= 0 || L.Enemies.EnemyCount <= 0 || L.Score <= 0 ||
			L.RushScale <= 0)
			Problems.Add(FString::Printf(TEXT("Difficulty '%s' has a zero or negative number"), *L.Id.ToString()));
		for (const FScrapMiniBoss& M : L.MiniBosses)
			if (FindEnemyIndex(M.Enemy) == INDEX_NONE || !Rounds.IsValidIndex(M.Round - 1))
				Problems.Add(FString::Printf(TEXT("Difficulty '%s' has an unknown mini boss or round"), *L.Id.ToString()));
	}
	if (EndlessSecondsPerRound <= 0 || NeverEndingSecondsPerRound <= 0 || EndlessEliteSeconds <= 0 || Rounds.Num() < 2)
		Problems.Add(TEXT("The endless numbers are not usable"));
	if (Specials.IsEmpty()) Problems.Add(TEXT("There are no Specials"));
	for (const FScrapDifficulty& D : { FirstPersonDifficulty, OverheadDifficulty })
		if (D.EnemyHP <= 0 || D.EnemyDamage < 0 || D.EnemySpeed <= 0 || D.EnemyCount <= 0)
			Problems.Add(TEXT("A difficulty has a zero or negative number"));
	for (const FScrapEnemyDef& D : Enemies) Unique(D.Id);
	if (Maps.IsEmpty()) Problems.Add(TEXT("There are no Maps"));
	auto KnownMap = [this](FName Id) { return Id.IsNone() || Maps.ContainsByPredicate([Id](const FScrapMapDef& M) { return M.Id == Id; }); };
	for (const FScrapWeaponDef& W : Weapons)
		if (!KnownMap(W.Map) || W.Weight <= 0.f) Problems.Add(FString::Printf(TEXT("Weapon '%s' has an unknown map or no weight"), *W.Id.ToString()));
	for (const FScrapItemDef& I : Items)
		if (!KnownMap(I.Map)) Problems.Add(FString::Printf(TEXT("Item '%s' has an unknown map"), *I.Id.ToString()));
	for (const FScrapEnemyDef& E : Enemies)
		if (!KnownMap(E.Map)) Problems.Add(FString::Printf(TEXT("Enemy '%s' has an unknown map"), *E.Id.ToString()));
	for (int32 i = 0; i < Maps.Num(); ++i)
	{
		const FScrapMapDef& M = Maps[i];
		Unique(M.Id);
		if (M.TrapSeconds <= 0.f || M.PoolSeconds <= 0.f || M.FavorScale <= 0.f || M.Enemies.EnemyHP <= 0.f || M.Enemies.EnemySpeed <= 0.f ||
			M.Enemies.EnemyCount <= 0.f)
			Problems.Add(FString::Printf(TEXT("Map '%s' has a zero or negative number"), *M.Id.ToString()));
		if (i == 0) continue;
		// Everything from the first map has somebody to take its place, with the same job.
		for (const FScrapEnemyDef& E : Enemies)
		{
			if (!E.Map.IsNone()) continue;
			const int32 To = FindLocalEnemy(E.Id, M);
			if (To == INDEX_NONE || Enemies[To].Map != M.Id || Enemies[To].Brain != E.Brain || Enemies[To].Look != E.Look ||
				Enemies[To].bMiniBoss != E.bMiniBoss)
				Problems.Add(FString::Printf(TEXT("Map '%s' has nobody to stand in for '%s'"), *M.Id.ToString(), *E.Id.ToString()));
		}
	}
	if (Rounds.IsEmpty()) Problems.Add(TEXT("There are no Rounds"));
	if (Items.IsEmpty()) Problems.Add(TEXT("There are no items"));
	for (const FScrapWeaponDef& W : Weapons)
	{
		if (W.Sets.IsEmpty()) Problems.Add(FString::Printf(TEXT("Weapon '%s' has no set"), *W.Id.ToString()));
		if (W.Shares.IsEmpty() ||
			W.Shares.ContainsByPredicate([](const FScrapStatMod& M) { return M.Amount <= 0.f || !UScrapRun::IsPoints(M.Stat); }))
			Problems.Add(FString::Printf(TEXT("Weapon '%s' needs a share of Melee, Ranged, Fire or Engineering"), *W.Id.ToString()));
		for (const FName& S : W.Sets)
			if (!FindSet(S)) Problems.Add(FString::Printf(TEXT("Weapon '%s' has unknown set '%s'"), *W.Id.ToString(), *S.ToString()));
		if (W.Damage <= 0 || W.Cooldown <= 0 || W.Range <= 0 || W.ProjectileSpeed <= 0 || W.Pellets < 1)
			Problems.Add(FString::Printf(TEXT("Weapon '%s' has a zero or negative number"), *W.Id.ToString()));
	}
	for (const FScrapItemDef& I : Items)
	{
		// Half a link is a typing mistake in the ini.
		if ((I.FromPer > 0.f) != !I.FromMods.IsEmpty() || (I.FromMost > 0) != !I.FromMods.IsEmpty() ||
			(I.FromStat != EScrapStat::Count) != !I.FromMods.IsEmpty() || I.ForEach.IsNone() != I.ForMods.IsEmpty())
			Problems.Add(FString::Printf(TEXT("Item '%s' has half a build rule"), *I.Id.ToString()));
		if (I.Mods.IsEmpty() && !I.IsLucky() && I.RoundMods.IsEmpty() && !I.IsBuild() && I.Perk == EScrapPerk::None)
			Problems.Add(FString::Printf(TEXT("Item '%s' does nothing"), *I.Id.ToString()));
	}
	for (int32 R = 0; R < Rounds.Num(); ++R)
	{
		if (Rounds[R].bBreak && Rounds[R].Elites > 0) Problems.Add(FString::Printf(TEXT("Round %d is a break, so it should have no elites"), R + 1));
		for (const FScrapLevelDef& L : DifficultyLevels)
			if (Rounds[R].bBreak && L.MiniBosses.ContainsByPredicate([R](const FScrapMiniBoss& M) { return M.Round == R + 1; }))
				Problems.Add(FString::Printf(TEXT("Round %d is a break, so '%s' should have no mini boss in it"), R + 1, *L.Id.ToString()));
		if (Rounds[R].EnemyHP <= 0.f || Rounds[R].EnemyDamage <= 0.f || Rounds[R].Enemies.IsEmpty() || Rounds[R].Duration <= 0 ||
			Rounds[R].SpawnInterval <= 0 || Rounds[R].SpecialDamage <= 0)
			Problems.Add(FString::Printf(TEXT("Round %d is incomplete"), R + 1));
		if (!Rounds[R].Boss.IsNone() && FindEnemyIndex(Rounds[R].Boss) == INDEX_NONE)
			Problems.Add(FString::Printf(TEXT("Round %d has an unknown boss"), R + 1));
		for (const FName& E : Rounds[R].Enemies)
			if (FindEnemyIndex(E) == INDEX_NONE) Problems.Add(FString::Printf(TEXT("Round %d uses unknown enemy '%s'"), R + 1, *E.ToString()));
	}
	return Problems;
}
