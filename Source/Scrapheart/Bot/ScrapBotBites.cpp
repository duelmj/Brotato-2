// The check that every biting enemy warns first and can be dodged.
#include "ScrapBot.h"
#include "Engine/World.h"
#include "ScrapBalance.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSwarm.h"

void AScrapBot::TickBites()
{
	const UScrapBalance& B = UScrapBalance::Get();
	AScrapSwarm* Swarm = Game->GetSwarm();
	auto Next = [&]()
	{
		++BiteCase;
		BiteTime = BiteReady = 0.f;
		if (BiteCase >= Biters.Num() * 2) return;
		Game->StartRunAt(1, "Pip");
		Run = Game->GetRun();
		Run->Weapons.Reset();
		Run->AddStat(EScrapStat::MaxHP, 500.f);
		Run->Heal(9999.f);
		Swarm->Clear();
		Swarm->bNoSpawns = true;
		BiteFrom = Run->HP;
	};
	if (BiteCase < 0)
	{
		// Those that walk up to you. The rest prefer to keep their distance.
		for (int32 i = 0; i < B.Enemies.Num(); ++i)
		{
			const FScrapEnemyDef& D = B.Enemies[i];
			if (D.Brain == EScrapBrain::Chase || D.Brain == EScrapBrain::Guard || D.Brain == EScrapBrain::Cloaker) Biters.Add(i);
		}
		Next();
		return;
	}
	if (BiteCase >= Biters.Num() * 2)
	{
		Check(BiteHit == Biters.Num(),
			FString::Printf(TEXT("every biting enemy warns, then hits whoever stands still (%d of %d)"), BiteHit, Biters.Num()));
		Check(BiteDodged == Biters.Num(), FString::Printf(TEXT("stepping aside makes every bite miss (%d of %d)"), BiteDodged, Biters.Num()));
		Finish(TEXT("BITES DONE"));
		return;
	}
	const bool bDodge = BiteCase % 2 == 1;
	const FScrapEnemyDef& D = B.Enemies[Biters[BiteCase / 2]];
	const float Before = BiteTime;
	BiteTime += GetWorld()->GetDeltaSeconds();
	// The grace at the start of a round has to run out first.
	if (Before < 1.2f && BiteTime >= 1.2f)
		Swarm->SpawnEnemy(Biters[BiteCase / 2], Player->GetActorLocation() * FVector(1, 1, 0) + FVector(0, D.Radius + 150.f, 0), 1.f, false);
	// Data centers may stand around as well.
	const FScrapEnemy* Subject = Swarm->GetEnemies().FindByPredicate([&](const FScrapEnemy& Any) { return Any.Type == Biters[BiteCase / 2]; });
	if (!Subject)
	{
		if (BiteTime > 9.f) Next();
		return;
	}
	const FScrapEnemy& E = *Subject;
	const FString Id = D.Id.ToString();
	if (E.Bite == EScrapBite::Ready && BiteReady <= 0.f) BiteReady = BiteTime;
	if (!bDodge)
	{
		if (E.Rear > 0.7f) Shot(TEXT("bite_") + Id + TEXT("_1"));
		if (Run->HP < BiteFrom)
		{
			Shot(TEXT("bite_") + Id + TEXT("_2"));
			const float Warned = BiteReady > 0.f ? BiteTime - BiteReady : 0.f;
			const bool bOk = Warned > Swarm->BiteWindup(E) * 0.9f || D.Trick == EScrapTrick::Breath;
			if (bOk) ++BiteHit;
			BiteFrom = -1.f; // done, but stay for the picture
			BiteReady = BiteTime;
			UE_LOG(LogScrap, Display, TEXT("BOT note: %s hit %.2f s after rearing back, from %.0f away (touching is %.0f)"), *Id, Warned,
				FVector::Dist2D(E.Pos, Player->GetActorLocation()), Swarm->RadiusOf(E) + Player->GetRadius());
		}
		else if (BiteFrom < 0.f)
		{
			if (BiteTime > BiteReady + 0.06f) Next();
		}
		else if (BiteTime > 9.f)
		{
			UE_LOG(LogScrap, Display, TEXT("BOT note: %s never hit"), *Id);
			Next();
		}
		return;
	}
	if (BiteReady <= 0.f)
	{
		if (BiteTime > 9.f)
		{
			UE_LOG(LogScrap, Display, TEXT("BOT note: %s never tried"), *Id);
			Next();
		}
		return;
	}
	// Somebody who is watching for it.
	const float Gone = BiteTime - BiteReady;
	if (Gone > 0.12f && Gone < 0.7f) Player->Move(FVector2D(-1.f, 0.f));
	if (Gone < 0.6f) return;
	if (Run->HP >= BiteFrom)
		++BiteDodged;
	else
		UE_LOG(LogScrap, Display, TEXT("BOT note: could not dodge %s"), *Id);
	Next();
}
