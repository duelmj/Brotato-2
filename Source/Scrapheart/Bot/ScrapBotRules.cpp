// Small staged fights, each for one rule that only shows while playing. Started with -ScrapBotRules.
#include "ScrapBot.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"

void AScrapBot::TickRules()
{
	const UScrapBalance& B = UScrapBalance::Get();
	AScrapSwarm* Swarm = Game->GetSwarm();
	const float Before = RuleTime;
	RuleTime += GetWorld()->GetDeltaSeconds();
	auto At = [&](float Moment) { return Before < Moment && RuleTime >= Moment; };
	auto Next = [&]()
	{
		++RuleCase;
		RuleTime = 0.f;
		RuleNumber = 0.f;
		RuleTimes.Reset();
	};
	auto Spawn = [&](const TCHAR* Id, const FVector& Where, float Round)
	{
		if (const int32 Type = B.FindEnemyIndex(Id); Type != INDEX_NONE) Swarm->SpawnEnemy(Type, Where, Round, false);
	};
	// An empty arena, with a clanker that cannot be scrapped and only has what a case gives it.
	auto Stage = [&](int32 Round = 1)
	{
		UScrapSave::Get().bStartFirstPerson = false; // weapons aim themselves
		Game->StartRunAt(Round, "Pip");
		Player->SetFirstPerson(false);
		Run = Game->GetRun();
		Run->Weapons.Reset();
		Run->AddStat(EScrapStat::Regen, -Run->GetStat(EScrapStat::Regen));
		Run->AddStat(EScrapStat::MaxHP, 5000.f);
		Run->Heal(99999.f);
		Swarm->Clear();
		Swarm->bNoSpawns = true;
		Player->SetActorLocation(FVector(0, 0, Player->GetHalfHeight() + 2.f));
	};
	auto Give = [&](const TCHAR* Item)
	{
		FScrapOffer O;
		O.Id = Item;
		Run->Grant(O);
	};
	auto Count = [&](const TCHAR* What)
	{
		const double* N = Run->Tally.Find(What);
		return N ? *N : 0.0;
	};

	switch (RuleCase)
	{
	case 0: // the weapon that builds a turret
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "SomeAssembly", 1 } };
		}
		if (At(1.5f))
		{
			Check(Swarm->GetSentries().Num() == 1 && Swarm->GetSentries()[0].Weapon == 0, TEXT("the turret weapon builds one turret"));
			RuleNumber = Swarm->GetSentries().Num() ? Swarm->GetSentries()[0].Strength : 0.f;
			Spawn(TEXT("Scuttler"), FVector(900, 900, 0), 30.f);
		}
		if (RuleTime > 1.5f && RuleTime < 4.f && Run->Weapons[0].RoundDamage > 0.f && RuleTimes.IsEmpty() && Swarm->GetEnemies().Num() &&
			FVector::Dist2D(Swarm->GetEnemies()[0].Pos, Player->GetActorLocation()) > 420.f)
			RuleTimes.Add(RuleTime);
		if (At(4.f))
		{
			Check(!RuleTimes.IsEmpty(), TEXT("it shoots by itself, and the weapon gets the credit"));
			Run->Weapons[0].Tier = 3;
		}
		if (At(4.5f))
		{
			Check(Swarm->GetSentries().Num() == 1 && Swarm->GetSentries()[0].Strength > RuleNumber * 1.3f,
				TEXT("a better weapon builds a stronger turret"));
			Next();
		}
		break;
	case 1: // the repair turret
		// With -ScrapBotPictures: its ring and lamp, with Wet Cement, a fire, a blast mark and a shockwave under them.
		if (bPictures)
		{
			if (At(0.01f))
			{
				Stage();
				Give(TEXT("NurseBolts"));
				Give(TEXT("WetCement"));
				Run->HP = 100.f;
			}
			const FVector Near = Swarm->GetSentries().Num() ? Swarm->GetSentries()[0].Pos : FVector::ZeroVector;
			if (At(1.f)) Player->SetActorLocation(FVector(Near.X - 260.f, Near.Y, Player->GetHalfHeight() + 2.f));
			if (At(2.4f))
			{
				Swarm->AddPool(Near + FVector(-60, 380, 0), 300.f, EScrapPool::Fire, 0.f, 0, 20.f);
				Spawn(TEXT("Lobber"), Near + FVector(600, 0, 0), 1.f);
			}
			if (At(3.4f)) Swarm->Shockwave(Near * FVector(1, 1, 0) + FVector(250, 0, 8), 900.f, FLinearColor(1.f, 0.4f, 0.05f));
			if (At(3.5f)) Shot(TEXT("rule_heal_yellow"));
			if (RuleTime > 4.f) Run->HP = Run->GetMaxHP(); // nothing to heal, so it stays ready
			if (At(8.f)) Shot(TEXT("rule_heal_green"));
			if (At(9.f)) Finish(TEXT("PICTURES DONE"));
			break;
		}
		if (At(0.01f))
		{
			Stage();
			Give(TEXT("NurseBolts"));
			Run->HP = 100.f;
		}
		if (At(8.f))
		{
			Check(Run->HP > 103.f, FString::Printf(TEXT("the repair turret heals whoever is near it (+%.0f in 8 s)"), Run->HP - 100.f));
			Check(Swarm->GetSentries().Num() == 1 && !Swarm->GetSentries()[0].IsReady(), TEXT("its lamp is yellow while it recharges"));
			Player->SetActorLocation(FVector(-1100, -1100, Player->GetHalfHeight() + 2.f));
		}
		if (At(8.3f)) RuleNumber = Run->HP;
		if (At(16.f))
		{
			Check(Run->HP == RuleNumber, FString::Printf(TEXT("and nobody who is far away (%.1f to %.1f)"), RuleNumber, Run->HP));
			Check(Swarm->GetSentries().Num() == 1 && Swarm->GetSentries()[0].IsReady(), TEXT("its lamp is green when a heal is ready"));
			Next();
		}
		break;
	case 2: // a data center you walk up to
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "RivetGun", 2 } };
		}
		if (At(1.5f))
		{
			Spawn(TEXT("DataCenter"), FVector(210, 0, 0), 1.f);
			Spawn(TEXT("Longshot"), FVector(-700, 0, 0), 60.f);
		}
		if (RuleTime > 1.5f && RuleNumber <= 0.f && Count(TEXT("DataCenters")) > 0.0) RuleNumber = RuleTime;
		if (At(14.f) || RuleNumber > 0.f)
		{
			Check(RuleNumber > 0.f,
				FString::Printf(TEXT("weapons break a data center right beside you, even with enemies about (%.1f s)"), RuleNumber - 1.5f));
			Next();
		}
		break;
	case 3: // pickup range is also the chance that a bolt comes by itself
	case 4:
	{
		const bool bAll = RuleCase == 3;
		if (At(0.01f))
		{
			Stage();
			Run->AddStat(EScrapStat::Magnet, (bAll ? 100.f : 0.f) - Run->GetStat(EScrapStat::Magnet));
			RuleNumber = Run->BoltsEarned;
		}
		if (At(1.5f))
			for (int32 i = 0; i < 6; ++i) Spawn(TEXT("Scuttler"), FRotator(0, 60.f * i, 0).Vector() * 1100.f, 1.f);
		if (At(1.6f)) Swarm->DropBomb(FVector::ZeroVector); // scraps them where they are, far from the clanker
		if (RuleTime < 9.f) break;
		int32 Waiting = 0;
		for (const FScrapDrop& D : Swarm->GetDrops()) Waiting += !D.bBox && !D.bRepair;
		if (bAll)
			Check(Run->Kills >= 4 && Waiting == 0 && Run->BoltsEarned - RuleNumber >= Run->Kills,
				FString::Printf(TEXT("at 100%% pickup range every bolt flies to you (%d scrapped, %d left)"), Run->Kills, Waiting));
		else
			Check(Run->Kills >= 4 && Waiting >= 4,
				FString::Printf(TEXT("at 0%% they wait where they fell (%d scrapped, %d left)"), Run->Kills, Waiting));
		Next();
		break;
	}
	case 5: // what the turret weapon builds at each tier
	{
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "SomeAssembly", 1 } };
		}
		for (int32 Tier = 1; Tier <= UScrapRun::MaxTier; ++Tier)
		{
			if (At(Tier * 0.5f - 0.3f)) Run->Weapons[0].Tier = Tier;
			if (At(Tier * 0.5f))
				Check(Swarm->GetSentries().Num() == 1 && Swarm->GetSentries()[0].Kind == UScrapRun::TurretOfTier(Tier) &&
						(Tier == 1) == (Swarm->GetSentries()[0].Kind == EScrapSentry::Gun),
					FString::Printf(TEXT("tier %d builds the next kind of turret"), Tier));
		}
		if (At(2.1f))
			for (int32 i = 0; i < 3; ++i) Spawn(TEXT("Slab"), FVector(900, -120 + 120 * i, 0), 30.f);
		if (At(6.5f))
		{
			Check(Run->Weapons[0].RoundDamage > 0.f, TEXT("the rocket turret hits, and the weapon gets the credit"));
			Next();
		}
		break;
	}
	case 6: // the weapon that leaves mines
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "RoyalFlush", 1 } };
		}
		if (At(8.f))
		{
			RuleNumber = Swarm->GetMines().Num();
			Check(RuleNumber >= 1.f && Swarm->GetMines()[0].Weapon == 0, FString::Printf(TEXT("the plunger leaves mines (%.0f in 8 s)"), RuleNumber));
			Run->Weapons[0].Tier = 1;
			Spawn(TEXT("Slab"), FVector(420, 0, 0), 30.f);
		}
		if (At(9.f)) Player->SetActorLocation(FVector(-600, 0, Player->GetHalfHeight() + 2.f));
		if (At(16.f))
		{
			Check(Run->Weapons[0].RoundDamage >= Run->GetMineHit() * 0.9f,
				FString::Printf(TEXT("and gets the credit for them (%.0f damage)"), Run->Weapons[0].RoundDamage));
			Next();
		}
		break;
	case 7: // a shot that goes through loses some of its damage, unless an item keeps it
	case 8:
	{
		const bool bKeep = RuleCase == 8;
		if (At(0.01f))
		{
			Stage();
			if (bKeep) Give(TEXT("TeflonCoating"));
			Run->Weapons = { { "CurtainRod", 1 } };
		}
		if (At(0.5f))
			for (int32 i = 0; i < 2; ++i) Spawn(TEXT("Slab"), FVector(500 + 260 * i, 0, 0), 60.f);
		const TArray<FScrapEnemy>& All = Swarm->GetEnemies();
		if (All.Num() == 2 && RuleNumber <= 0.f && All[0].HP < All[0].MaxHP) RuleNumber = RuleTime;
		if (RuleNumber > 0.f && RuleTime > RuleNumber + 0.3f && All.Num() == 2)
		{
			const float Part = (All[1].MaxHP - All[1].HP) / FMath::Max(0.01f, All[0].MaxHP - All[0].HP),
						Want = 1.f - Run->GetPierceLoss(*B.FindWeapon("CurtainRod")) / 100.f;
			Check(FMath::IsNearlyEqual(Part, Want, 0.03f) && (bKeep ? Want > 0.8f : Want < 0.8f),
				FString::Printf(
					TEXT("the second in line gets %.0f%% of a piercing shot%s"), Part * 100.f, bKeep ? TEXT(" with the coating") : TEXT("")));
			Next();
		}
		else if (RuleTime > 10.f)
		{
			Check(false, TEXT("a piercing shot hits two in a line"));
			Next();
		}
		break;
	}
	case 9: // an item that makes shots bounce on
	{
		if (At(0.01f))
		{
			Stage();
			Give(TEXT("PinballLicense"));
			Run->Weapons = { { "HighNoon", 1 } };
		}
		if (At(0.5f))
		{
			Spawn(TEXT("Slab"), FVector(500, 0, 0), 60.f);
			Spawn(TEXT("Slab"), FVector(560, 260, 0), 60.f);
		}
		const TArray<FScrapEnemy>& All = Swarm->GetEnemies();
		if (All.Num() == 2 && RuleNumber <= 0.f && All[0].HP < All[0].MaxHP) RuleNumber = RuleTime;
		if (RuleNumber > 0.f && RuleTime > RuleNumber + 0.4f && All.Num() == 2)
		{
			const float Part = (All[1].MaxHP - All[1].HP) / FMath::Max(0.01f, All[0].MaxHP - All[0].HP);
			Check(Part > 0.4f && Part < 0.6f, FString::Printf(TEXT("a shot bounces on and does %.0f%% there"), Part * 100.f));
			Next();
		}
		else if (RuleTime > 10.f)
		{
			Check(false, TEXT("a shot bounces on"));
			Next();
		}
		break;
	}
	case 10: // every second hit on the same enemy counts double
	{
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "BigWrench", 1 } };
			Run->AddStat(EScrapStat::CritChance, -200.f);
		}
		if (At(0.5f)) Spawn(TEXT("Slab"), FVector(200, 0, 0), 20.f);
		const TArray<FScrapEnemy>& All = Swarm->GetEnemies();
		if (All.Num() == 1)
		{
			if (RuleNumber <= 0.f) RuleNumber = All[0].MaxHP;
			if (All[0].HP < RuleNumber - 0.01f)
			{
				RuleTimes.Add(RuleNumber - All[0].HP);
				RuleNumber = All[0].HP;
			}
		}
		if (RuleTimes.Num() >= 4)
		{
			Check(FMath::IsNearlyEqual(RuleTimes[1], RuleTimes[0] * 2.f, 0.5f) && FMath::IsNearlyEqual(RuleTimes[2], RuleTimes[0], 0.5f) &&
					FMath::IsNearlyEqual(RuleTimes[3], RuleTimes[1], 0.5f),
				FString::Printf(
					TEXT("every second hit counts double (%.0f, %.0f, %.0f, %.0f)"), RuleTimes[0], RuleTimes[1], RuleTimes[2], RuleTimes[3]));
			Next();
		}
		else if (RuleTime > 12.f)
		{
			Check(false,
				FString::Printf(TEXT("the wrench hits four times (%d hits, %d enemies, %.0f away, state %d)"), RuleTimes.Num(), All.Num(),
					All.Num() ? FVector::Dist2D(All[0].Pos, Player->GetActorLocation()) : 0.f, static_cast<int32>(Game->GetPhase())));
			Next();
		}
		break;
	}
	case 11: // the gong pushes and slows everyone around from its second tier
	case 12:
	{
		const bool bWave = RuleCase == 12;
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "DinnerGong", bWave ? 3 : 1 } };
		}
		if (At(0.5f))
		{
			Spawn(TEXT("Slab"), FVector(190, 0, 0), 60.f);
			Spawn(TEXT("Slab"), FVector(-430, 0, 0), 60.f);
		}
		if (RuleTime > 0.6f && Swarm->GetEnemies().Num() == 2 && Swarm->GetEnemies()[1].SlowTime > 0.f &&
			Swarm->GetEnemies()[1].HP >= Swarm->GetEnemies()[1].MaxHP)
			RuleNumber = 1.f;
		if (At(1.6f))
		{
			Check((RuleNumber > 0.f) == bWave,
				bWave ? TEXT("a better gong slows even those it does not hit") : TEXT("the first gong only slows what it hits"));
			Next();
		}
		break;
	}
	case 13: // a Bolt Bandit stays until it is scrapped
		if (At(0.01f))
		{
			Stage(19);
			Spawn(*B.BanditEnemy.ToString(), FVector(700, 0, 0), 1.f);
		}
		if (At(25.f))
		{
			Check(Swarm->GetEnemies().Num() == 1 && !Swarm->GetEnemies()[0].bSpent, TEXT("a Bolt Bandit is still running around after 25 s"));
			Next();
		}
		break;
	case 14: // what explodes does the damage on its card, also with items that make explosions stronger
		if (At(0.01f))
		{
			Stage();
			Run->Weapons = { { "BoomKettle", 2 } };
			Run->AddStat(EScrapStat::CritChance, -1000.f);
			Run->AddStat(EScrapStat::Explosive, 50.f);
			Give(TEXT("CriticalMass"));
			Give(TEXT("CriticalMass"));
		}
		if (At(0.5f)) Spawn(TEXT("Slab"), FVector(500, 0, 0), 60.f);
		if (RuleTime > 0.6f && Swarm->GetEnemies().Num() && Swarm->GetEnemies()[0].HP < Swarm->GetEnemies()[0].MaxHP)
		{
			const float Card = Run->GetWeaponDamage(*B.FindWeapon("BoomKettle"), 2), Did = Swarm->GetEnemies()[0].MaxHP - Swarm->GetEnemies()[0].HP;
			Check(Run->GetExplosiveMultiplier() > 1.4f && FMath::Abs(Did - Card) < Card * 0.03f,
				FString::Printf(TEXT("an explosion does what its card says (%.1f, and the card says %.1f)"), Did, Card));
			Next();
		}
		else if (RuleTime > 8.f)
		{
			Check(false, TEXT("the kettle hits something"));
			Next();
		}
		break;
	default: // the shockwaves of the five bosses, first calm and then angry
	{
		const int32 Level = RuleCase - 15;
		if (Level >= B.DifficultyLevels.Num())
		{
			Finish(TEXT("RULES DONE"));
			return;
		}
		constexpr float Half = 42.f; // the round lasts 90 s
		const FName Boss = B.DifficultyLevels[Level].Boss.IsNone() ? B.Rounds.Last().Boss : B.DifficultyLevels[Level].Boss;
		if (At(0.01f))
		{
			UScrapSave::Get().PickedDifficulty = B.DifficultyLevels[Level].Id;
			Stage(B.Rounds.Num());
			Spawn(*Boss.ToString(), FVector(700, 0, 0), B.Rounds.Num());
			RuleRings = Swarm->RingsMade;
		}
		Run->Heal(99999.f);
		const bool bAngry = RuleTime > Half || B.DifficultyLevels[Level].bAngryBoss;
		if (At(Half))
		{
			RuleTimes.Reset();
			Swarm->HurtBossTo(0.3f);
		}
		if (Swarm->RingsMade > RuleRings)
		{
			for (; RuleRings < Swarm->RingsMade; ++RuleRings) RuleTimes.Add(RuleTime);
		}
		if (!At(Half - 0.1f) && RuleTime < Half * 2.f) break;
		// How many come in one go, and the shortest time between two.
		int32 Most = RuleTimes.Num() > 0, Row = 1;
		float Gap = 99.f;
		for (int32 i = 1; i < RuleTimes.Num(); ++i)
		{
			const float Since = RuleTimes[i] - RuleTimes[i - 1];
			Gap = FMath::Min(Gap, Since);
			Row = Since < 2.5f ? Row + 1 : 1;
			Most = FMath::Max(Most, Row);
		}
		const FString Who = Boss.ToString() + (bAngry ? TEXT(", angry") : TEXT(""));
		Check(RuleTimes.Num() > 0 && Most <= (bAngry ? 2 : 1) && Gap > 1.5f,
			FString::Printf(TEXT("%s: %d shockwaves, at most %d in a row, %.1f s apart or more"), *Who, RuleTimes.Num(), Most, Gap));
		if (RuleTime >= Half * 2.f) Next();
		break;
	}
	}
}
