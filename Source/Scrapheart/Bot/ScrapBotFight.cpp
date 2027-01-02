// How the bot plays a fight: where it runs, when it jumps and uses its special, and what it takes.
#include "ScrapBot.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "Scrapheart.h"
#include "ScrapKeys.h"
#include "ScrapPad.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"

/** A careful player knows which special helps most. Others just take one. */
int32 AScrapBot::WantsWhichSpecial() const
{
	static const EScrapSpecial Best[] = { EScrapSpecial::Shield, EScrapSpecial::Bomb, EScrapSpecial::Stun, EScrapSpecial::Overclock,
		EScrapSpecial::Speed };
	if (Has(Patient))
		for (const EScrapSpecial Kind : Best)
			for (int32 i = 0; i < Run->SpecialChoices.Num(); ++i)
				if (const FScrapSpecialDef* S = UScrapBalance::Get().FindSpecial(Run->SpecialChoices[i]); S && S->Kind == Kind) return i;
	return 0;
}

int32 AScrapBot::GetPlace() const
{
	const FVector Me = Player->GetActorLocation();
	const float Wall = Game->GetArenaHalf(), X = Wall - FMath::Abs(Me.X), Y = Wall - FMath::Abs(Me.Y);
	return X < 550.f && Y < 550.f ? 2 : FMath::Min(X, Y) < 350.f ? 1 : 0;
}

float AScrapBot::Foresee(const FVector2D& Dir, const TArray<FChaser>& Chasers) const
{
	constexpr float Step = 0.25f;
	const float Speed = Run->GetMoveSpeed(), Wall = Game->GetArenaHalf() - Player->GetRadius();
	float Least = MAX_flt;
	for (const float Bend : { 0.f, 55.f, -55.f }) // degrees a second
	{
		FVector2D Me(Player->GetActorLocation()), Way = Dir;
		TArray<FVector2D, TInlineAllocator<48>> At;
		for (const FChaser& C : Chasers) At.Add(C.Pos);
		float Cost = 0.f;
		for (float T = Step; T < 2.1f && Cost < Least; T += Step)
		{
			Me += Way * Speed * Step;
			Me.X = FMath::Clamp(Me.X, -Wall, Wall);
			Me.Y = FMath::Clamp(Me.Y, -Wall, Wall);
			Way = Way.GetRotated(Bend * Step);
			for (int32 i = 0; i < At.Num(); ++i)
			{
				const FVector2D To = Me - At[i];
				const float Far = To.Size();
				At[i] += To / FMath::Max(Far, 1.f) * FMath::Min(Far, Chasers[i].Speed * Step);
				const float Gap = Far - Chasers[i].Speed * Step - Chasers[i].Reach;
				if (Gap < 140.f) Cost += (Gap < 20.f ? 2.5f : 1.f - Gap / 140.f) / (1.f + T);
			}
		}
		Least = FMath::Min(Least, Cost);
	}
	return Least;
}

/** Looks a moment ahead in every direction and picks the safest one, with a taste for bolts. */
FVector AScrapBot::ChooseDirection()
{
	const AScrapSwarm& Swarm = *Game->GetSwarm();
	const FVector Me = Player->GetActorLocation() * FVector(1, 1, 0);
	// With mostly hand weapons it goes up to things while it is healthy, just inside its own reach.
	int32 Hands = 0;
	float Reach = 0.f;
	for (const FScrapOwnedWeapon& W : Run->Weapons)
		if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id); D && D->IsHand())
		{
			++Hands;
			Reach += D->Range;
		}
	const bool bBrawl = Hands * 2 > Run->Weapons.Num();
	Reach = Hands > 0 ? Reach / Hands * 0.8f : 0.f;
	// Whoever explodes when hurt walks right into the crowd, and backs off to heal when it gets low.
	// An aggressive one calms down when it gets low, as a person would.
	const float Bold = Nerve > 0.f && Run->HP < Run->GetMaxHP() * 0.35f ? 0.f : Nerve;
	const float Fear = FMath::Pow(1.7f, -Bold) * FMath::Pow(1.3f, Space);
	const bool bBull = Run->GetHurtBlast() > 0.f && Run->HP > Run->GetMaxHP() * (0.5f - 0.2f * Bold);
	const bool bHunt = (Bold > 0.f || Space < 0.f) && !bBrawl && !Run->Weapons.IsEmpty(); // goes after things with ranged weapons as well
	if (bHunt)
	{
		Reach = 0.f;
		for (const FScrapOwnedWeapon& W : Run->Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id)) Reach += D->Range;
		Reach *= (Space < 0.f ? 0.25f : 0.5f) / Run->Weapons.Num();
	}
	const FScrapEnemy* Prey = bBrawl || bBull || bHunt ? Swarm.FindNearest(Me, 4000.f) : nullptr;
	const float Speed = Run->GetMoveSpeed(), Body = Player->GetRadius();
	const float Wall = Game->GetArenaHalf();

	FVector Bolt = FVector::ZeroVector;
	float Closest = 1400.f;
	for (const FScrapDrop& D : Swarm.GetDrops())
	{
		const FVector To = (D.Pos - Me) * FVector(1, 1, 0);
		const float Dist = To.Size() * (D.bRepair && Run->HP < Run->GetMaxHP() * 0.6f ? 0.3f : 1.f);
		if (Dist < Closest)
		{
			Closest = Dist;
			Bolt = To.GetSafeNormal();
		}
	}

	// Data centers are worth a detour, up to shooting distance.
	for (const FScrapEnemy& E : Swarm.GetEnemies())
	{
		const FVector To = (E.Pos - Me) * FVector(1, 1, 0);
		if (Swarm.IsProp(E) && To.Size() * 1.4f < Closest && To.Size() > (bBrawl ? 130.f : 450.f))
		{
			Closest = To.Size() * 1.4f;
			Bolt = To.GetSafeNormal();
		}
	}

	// Whoever has to stand still to attack stops when something is in reach, and lets it come closer before moving on.
	bool bPlant = false;
	if (Run->GetCharacter().bStandToAttack)
	{
		float Longest = 0.f;
		for (const FScrapOwnedWeapon& W : Run->Weapons)
			if (const FScrapWeaponDef* D = UScrapBalance::Get().FindWeapon(W.Id))
				Longest = FMath::Max(Longest, D->Range * (D->IsMelee() ? 0.9f : Run->GetRangeMultiplier()));
		bPlant = Swarm.FindNearest(Me, Longest) != nullptr;
	}
	const float Worry = (bPlant ? 120.f : 420.f) * (1.f - 0.3f * Bold + 0.5f * FMath::Max(0.f, Space));

	// Runs in a big circle round the middle with the crowd behind it, as people do, and only turns round when the way is clearly better.
	FVector Lead = FVector::ZeroVector;
	float Pull = 0.f;
	if (Has(Circles) && !bPlant && !bBull)
	{
		int32 Crowd = 0;
		float Ahead = 0.f;
		const FVector Out = Me.SizeSquared() > 1.f ? Me.GetSafeNormal() : FVector(1, 0, 0), Left(-Out.Y, Out.X, 0);
		for (const FScrapEnemy& E : Swarm.GetEnemies())
		{
			const FVector To = (E.Pos - Me) * FVector(1, 1, 0);
			const float Dist = To.Size();
			if (Swarm.IsProp(E) || Dist > 1300.f) continue;
			++Crowd;
			Ahead += FVector::DotProduct(To, Left) / FMath::Max(Dist, 1.f) * (1.f - Dist / 1300.f);
		}
		if (Crowd < 3)
			Spin = 0.f;
		else
		{
			if (Spin == 0.f)
				Spin = Ahead > 0.f ? -1.f : 1.f;
			else if (Ahead * Spin > 2.f + Crowd * 0.25f)
				Spin = -Spin;
			const float Ring = Wall * 0.55f;
			Lead = (Left * Spin + Out * FMath::Clamp((Ring - Me.Size()) / (Ring * 0.5f), -1.2f, 0.8f)).GetSafeNormal();
			Pull = FMath::Min(1.f, Crowd / 8.f) * (bBrawl ? 1.2f : 3.f) * (Bold > 0.f ? 0.5f : 1.f);
		}
	}

	TArray<FChaser> Chasers;
	if (Has(Foresees) && !bPlant && !bBull)
	{
		for (const FScrapEnemy& E : Swarm.GetEnemies())
			if (!Swarm.IsProp(E) && FVector::Dist2D(E.Pos, Me) < 1500.f)
				Chasers.Add({ FVector2D(E.Pos), FMath::Clamp(static_cast<float>(E.Vel.Size2D()), 120.f, 900.f), Swarm.RadiusOf(E) + Body });
		// The nearest ones are enough.
		Chasers.Sort([&Me](const FChaser& A, const FChaser& Z)
		{ return FVector2D::DistSquared(A.Pos, FVector2D(Me)) < FVector2D::DistSquared(Z.Pos, FVector2D(Me)); });
		if (Chasers.Num() > 40) Chasers.SetNum(40);
	}

	FVector Best = FVector::ZeroVector;
	float BestCost = MAX_flt;
	for (int32 i = 0; i <= 16; ++i)
	{
		const FVector Dir = i == 16 ? FVector::ZeroVector : FRotator(0, 22.5f * i, 0).Vector();
		float Cost = i < 16 ? 0.f : bPlant ? -14.f : 0.3f;
		Cost -= FVector::DotProduct(Dir, Bolt) * 1.2f + FVector::DotProduct(Dir, Lead) * Pull;
		for (const float T : { 0.15f, 0.4f, 0.8f })
		{
			const FVector At = Me + Dir * Speed * T;
			const float Weight = 1.2f - T;
			for (const FScrapEnemy& E : Swarm.GetEnemies())
			{
				if (bBull || (bPlant && T > 0.5f) || Swarm.IsProp(E)) continue; // holds its ground until something is about to touch it
				const float Gap = FVector::Dist2D(At, E.Pos + E.Vel * T) - Swarm.RadiusOf(E) - Body;
				if (bBrawl)
					Cost += Weight * (Gap < 20.f ? 25.f : Gap < 170.f ? Fear * 60.f / (Gap + 20.f) : 0.f);
				else if (Gap < Worry)
					Cost += Weight * (Gap < 20.f ? 25.f : Fear * 160.f / (Gap + 20.f));
			}
			for (const FScrapHostileShot& S : Swarm.GetHostileShots())
				if (FVector::Dist2D(At, S.Pos + S.Vel * T) < S.Radius + Body + 45.f) Cost += 14.f * Weight;
			for (const FScrapBlast& S : Swarm.GetBlasts())
				if (S.bHostile && FVector::Dist2D(At, S.Pos) < S.Radius + Body + 20.f) Cost += 12.f * (S.Delay - S.Age < 0.9f ? 1.f : 0.4f);
			// The floor can be the enemy as well.
			for (const FScrapPuddle& P : Swarm.GetPuddles())
				if (!P.bMine && P.Kind != EScrapPool::Oil && P.Age + T < P.Seconds && FVector::Dist2D(At, P.Pos) < P.Radius + 25.f)
					Cost += 7.f * Weight;
			for (const FScrapTrap& P : Swarm.GetTraps())
				if (P.Age + T > P.Warn - 0.35f && P.Age + T < P.Warn + P.Lasts() + 0.1f && FVector::Dist2D(At, P.Pos) < P.Radius + Body + 20.f)
					Cost += 12.f * Weight;
			if (Prey) Cost += Weight * FMath::Max(0.f, FVector::Dist2D(At, Prey->Pos) - Swarm.RadiusOf(*Prey) - Reach) * 0.012f;
			const float Edge = Wall - FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y));
			const float Near = Pull > 0.f ? 750.f : 420.f; // with a crowd near, a wall is half a trap
			if (Edge < Near) Cost += (Near - Edge) / Near * (Pull > 0.f ? 11.f : 5.f) * Weight;
		}
		if (Has(Plans) && !bPlant)
		{
			// Where would this lead? Away from the thick of it, and never into a dead end.
			const FVector Far = Me + Dir * Speed * 1.4f;
			for (const FScrapEnemy& E : Swarm.GetEnemies())
			{
				if (bBull || Swarm.IsProp(E)) continue;
				const float Gap = FVector::Dist2D(Far, E.Pos + E.Vel * 0.7f) - Swarm.RadiusOf(E);
				if (Gap < (bBrawl ? 260.f : 620.f)) Cost += Fear * (bBrawl ? 0.25f : 0.9f * (1.f - Gap / 620.f));
			}
			const float X = FMath::Max(0.f, FMath::Abs(Far.X) - Wall + 520.f), Y = FMath::Max(0.f, FMath::Abs(Far.Y) - Wall + 520.f);
			Cost += X * Y / (520.f * 520.f) * 5.f;
		}
		if (!Chasers.IsEmpty()) Cost += Fear * (bBrawl ? 0.4f : 1.f) * 1.6f * Foresee(FVector2D(Dir), Chasers);
		if (Cost < BestCost)
		{
			BestCost = Cost;
			Best = Dir;
		}
	}
	return Best;
}

bool AScrapBot::WantsSpecial(float Dt)
{
	if (!Run->IsSpecialReady())
	{
		ReadyFor = 0.f;
		return false;
	}
	if (!Has(Patient)) return true;
	const AScrapSwarm* Swarm = Game->GetSwarm();
	int32 Near = 0;
	for (const FScrapEnemy& E : Swarm->GetEnemies()) Near += !Swarm->IsProp(E) && FVector::Dist2D(E.Pos, Player->GetActorLocation()) < 520.f;
	return Near >= 6 || Run->HP < Run->GetMaxHP() * 0.6f || Swarm->FindBoss() || (ReadyFor += Dt) > 6.f;
}

bool AScrapBot::WantsLoot() const
{
	const FScrapItemDef* I = UScrapBalance::Get().FindItem(Run->LootItem);
	if (!I) return true;
	const float Dear = 1.f + UScrapBalance::Get().PriceGrowthPerRound * (Run->ShopRound - 1);
	return WorthOfItem(*Run, *I, FMath::Max(1, Game->GetRoundCount() - Game->GetRound())) * Dear > 0.45f * Run->GetRecycleValue();
}

bool AScrapBot::ShouldJump() const
{
	for (const FScrapRing& R : Game->GetSwarm()->GetRings())
		if (const float Eta = (FVector::Dist2D(R.Pos, Player->GetActorLocation()) - R.Radius) / R.Speed; !R.bHit && Eta > 0.f && Eta < 0.22f)
			return true;
	return false;
}

void AScrapBot::Play(float Dt)
{
	const AScrapSwarm* Swarm = Game->GetSwarm();
	const FVector Me = Player->GetActorLocation();
	if (PlayPauseMenu()) return;

	const bool bFirst = Player->IsFirstPerson();
	ViewTimer += Dt;
	const FScrapEnemy* Boss = Swarm->FindBoss();
	const FString Tag = FString::Printf(
		TEXT("%s%02d_%s"), Game->IsEndless() ? TEXT("endless") : TEXT("round"), Game->GetRound(), bFirst ? TEXT("first") : TEXT("top"));
	if (Boss)
	{
		if (ViewTimer > 1.5f && Boss->Age > 3.f && Boss->StateTime > 0.3f) Shot(FString::Printf(TEXT("%s_boss%d"), *Tag, Boss->State));
	}
	else if (ViewTimer > 4.f && PhaseTime > 12.f && Swarm->GetEnemies().Num() >= 6)
		Shot(Tag);
	for (const FScrapEnemy& E : Swarm->GetEnemies())
	{
		// A mini boss in the middle of its trick, close enough to see.
		const float Away = FVector::Dist2D(E.Pos, Me);
		if (Swarm->DefOf(E).bMiniBoss && E.Age > 3.f && Away > 350.f && Away < 1000.f && (E.State == 2 || E.Charge > 0.5f))
			Shot(FString::Printf(TEXT("mini_%s_%s"), *Swarm->DefOf(E).Id.ToString(), bFirst ? TEXT("first") : TEXT("top")));
	}
	if (bPictures)
	{
		// One picture of every enemy, close and in front.
		for (const FScrapEnemy& E : Swarm->GetEnemies())
		{
			const FVector To = E.Pos - Me;
			const float Away = To.Size2D();
			if (E.Age > 1.5f && Away > 250.f && Away < 750.f &&
				(!bFirst || FVector::DotProduct(To.GetSafeNormal2D(), PC->GetControlRotation().Vector()) > 0.9f))
				Shot(FString::Printf(TEXT("enemy_%s%s"), *Swarm->DefOf(E).Id.ToString(), E.bHidden ? TEXT("_hidden") : TEXT("")));
		}
		if (Swarm->BanditsCaught > 0 && !Shots.Contains(TEXT("bandit_caught")))
		{
			UE_LOG(LogScrap, Display, TEXT("BOT note: caught a Bolt Bandit"));
			Shot(TEXT("bandit_caught"));
		}
	}
	if (bDie) return;

	// Move the mouse once in first person and see that the view turns, at a sane speed.
	if (bFirst && LookStep < 6 && ViewTimer > 0.5f)
	{
		if (LookStep == 0) LookYaw = PC->GetControlRotation().Yaw;
		if (LookStep < 4) MoveMouse(100.f);
		if (LookStep == 5)
		{
			const float Turned = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - LookYaw);
			Check(Turned > 5.f && Turned < 175.f, FString::Printf(TEXT("mouse turns the view (%.0f degrees for 400 pixels)"), Turned));
		}
		++LookStep;
		return;
	}

	// The same with a controller, and the auto-fire switch.
	if (bFirst && LookStep >= 6 && PadStep < 41 && ViewTimer > 1.f)
	{
		auto Stick = [this](const FKey& Axis, float Amount)
		{
			PC->InputKey(FInputKeyEventArgs(
				nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Axis, IE_Axis, Amount, false, FPlatformTime::Cycles64()));
		};
		const bool bAuto = UScrapSave::Get().bAutoFire;
		// After letting go of the right stick, wait until the last push is over: a long frame can still turn the view.
		if ((PadStep == 37 || PadStep == 40) && ++PadRest < 5) return;
		PadRest = 0;
		switch (PadStep++)
		{
		case 0:
			ReleaseAll();
			LookYaw = PC->GetControlRotation().Yaw;
			PadFrom = Me; // fall through
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
			Stick(EKeys::Gamepad_RightX, 1.f);
			Stick(EKeys::Gamepad_LeftY, 1.f);
			break;
		case 6:
			Stick(EKeys::Gamepad_RightX, 0.f);
			Stick(EKeys::Gamepad_LeftY, 0.f);
			break;
		case 7:
			Check(PC->IsUsingPad(), TEXT("the controller is noticed"));
			// Slow frames can turn it past half way round, or stop it again before this.
			Check(FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - LookYaw)) > 3.f, TEXT("the right stick turns the view"));
			Check(FVector::Dist2D(Me, PadFrom) > 20.f, TEXT("the left stick moves"));
			Check(bAuto, TEXT("auto-fire starts on"));
			Tap(EKeys::Gamepad_FaceButton_Left);
			break;
		case 9:
			Check(!bAuto, TEXT("X turns auto-fire off"));
			Tap(EKeys::LeftShift);
			Tap(EKeys::V);
			break;
		case 11:
			Check(bFirst, TEXT("the view stays locked during a run"));
			Check(bAuto && !PC->IsUsingPad(), TEXT("Shift turns auto-fire back on"));
			break;
		// Move auto-fire to another key and back.
		case 12:
			ScrapKeys::Set("AutoFire", 0, EKeys::K);
			PC->ApplyKeys();
			break;
		case 15: Tap(EKeys::K); break;
		case 17:
			Check(!bAuto, TEXT("a changed key works in the game"));
			ScrapKeys::Reset();
			PC->ApplyKeys();
			break;
		case 19: Tap(EKeys::LeftShift); break;
		case 21: Check(bAuto, TEXT("the normal key works again after a reset")); break;
		// The D-pad, sent the way a Bluetooth controller sends it.
		case 22: ReleaseAll(); PadFrom = Me; // fall through
		case 23:
		case 24:
		case 25:
		case 26:
		{
			ScrapPad::FState S;
			S.Buttons[ScrapPad::Up] = true;
			ScrapPad::Feed(S);
			if (!bTour) Hold(EKeys::Gamepad_DPad_Up, true); // without graphics the engine drops button presses
			break;
		}
		case 27:
			ScrapPad::Feed(ScrapPad::FState());
			ReleaseAll();
			break;
		case 28:
			Check(PC->IsUsingPad() && FVector::Dist2D(Me, PadFrom) > 20.f,
				FString::Printf(TEXT("the D-pad moves (%.0f)"), FVector::Dist2D(Me, PadFrom)));
			PadFrom = Me; // fall through
		case 29:
		case 30:
		case 31:
		{
			ScrapPad::FState S;
			S.LX = 1.f;
			ScrapPad::Feed(S);
			break;
		}
		case 32: ScrapPad::Feed(ScrapPad::FState()); break;
		case 33:
			Check(FVector::Dist2D(Me, PadFrom) > 20.f,
				FString::Printf(TEXT("the direct route's left stick moves (%.0f)"), FVector::Dist2D(Me, PadFrom)));
			break;
		// Up on the right stick looks up, and down looks down.
		case 34: LookPitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch); // fall through
		case 35:
		{
			ScrapPad::FState S;
			S.RY = 1.f;
			ScrapPad::Feed(S);
			break;
		}
		case 36: ScrapPad::Feed(ScrapPad::FState()); break;
		case 37:
		{
			const float Now = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			Check(Now > LookPitch + 0.5f, FString::Printf(TEXT("pushing the right stick up looks up (%.1f to %.1f)"), LookPitch, Now));
			LookPitch = Now;
		} // fall through
		case 38:
		{
			ScrapPad::FState S;
			S.RY = -1.f;
			ScrapPad::Feed(S);
			break;
		}
		case 39: ScrapPad::Feed(ScrapPad::FState()); break;
		case 40:
		{
			const float Now = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			Check(Now < LookPitch - 0.5f, FString::Printf(TEXT("pushing it down looks down (%.1f to %.1f)"), LookPitch, Now));
			// A step of more than half a circle, as after a long frame, stops at the top and does not come out at the bottom.
			const FRotator Was = PC->GetControlRotation();
			Player->Turn(0.f, 250.f);
			Check(FRotator::NormalizeAxis(PC->GetControlRotation().Pitch) > 80.f, TEXT("the view does not flip over after a long frame"));
			PC->SetControlRotation(Was);
			PadDoneAt = PhaseTime;
			break;
		}
		default: break;
		}
		return;
	}

	// Held keys must really move the robot, in every round.
	const float Pace = Player->GetVelocity().Size2D();
	if (Pace > 200.f) MovedInRound = Game->GetRound();
	// A shot between two moving frames was fired on the move.
	const int32 Fired = Swarm->TimesFired - LastFired;
	(Pace > 100.f && LastPace > 100.f ? FiredMoving : FiredStanding) += FMath::Max(0, Fired);
	LastFired = Swarm->TimesFired;
	LastPace = Pace;
	if (PhaseTime > FMath::Max(bTour ? 14.f : 9.f, MoveCheckedRound == 0 ? PadDoneAt + 4.f : 0.f) && MoveCheckedRound != Game->GetRound())
	{
		MoveCheckedRound = Game->GetRound();
		if (MovedInRound != MoveCheckedRound) Check(false, FString::Printf(TEXT("keys move the clanker in round %d"), MoveCheckedRound));
	}

	// Use the special the moment it is charged, and see that the charge starts over.
	if (SpecialShotIn > 0.f && (SpecialShotIn -= Dt) <= 0.f) Shot(TEXT("special_") + Run->Special.ToString());
	const bool bUseIt = WantsSpecial(Dt);
	if (Run->IsSpecialReady() && !bUseIt)
	{
	}
	else if (Run->IsSpecialReady())
	{
		if (SpecialTaps++ % 10 == 0) Tap(SpecialsUsed % 2 ? EKeys::Gamepad_RightShoulder : EKeys::Q);
		if (SpecialTaps == 60) Check(false, TEXT("a charged special can be used"));
	}
	else if (SpecialTaps > 0 && PhaseTime < 1.f)
		SpecialTaps = 0; // the round ended first
	else if (SpecialTaps > 0)
	{
		SpecialTaps = 0;
		SpecialShotIn = Run->SpecialLeft > 0.f ? 0.5f : 0.6f;
		if (SpecialsUsed++ == 0) Check(Run->GetChargePart() < 0.5f, TEXT("using a special restarts its charge"));
		UE_LOG(LogScrap, Display, TEXT("BOT note: used %s in round %d at %.0f s"), *Run->Special.ToString(), Game->GetRound(), PhaseTime);
	}

	Hold(EKeys::SpaceBar, ShouldJump());

	const FScrapEnemy* Target = Swarm->FindNearest(Me, 2600.f);
	if (bFirst && Target)
	{
		const FRotator Aim = (Swarm->EnemyCenter(*Target) - Player->GetEyeLocation()).Rotation();
		PC->SetControlRotation(FMath::RInterpConstantTo(PC->GetControlRotation(), Aim, Dt, 260.f));
	}
	Hold(EKeys::LeftMouseButton, bFirst && Target && !UScrapSave::Get().bAutoFire);

	// People do not change course thirty times a second.
	if ((ReactIn -= Dt) <= 0.f)
	{
		ReactIn = Has(Quick) ? 0.12f : 0.22f;
		Chosen = ChooseDirection();
	}
	FVector Want = Chosen;
	if (bFirst) Want = FRotator(0, -PC->GetControlRotation().Yaw, 0).RotateVector(Want);
	const float Dead = 0.38f;
	Hold(EKeys::W, Want.X > Dead);
	Hold(EKeys::S, Want.X < -Dead);
	Hold(EKeys::D, Want.Y > Dead);
	Hold(EKeys::A, Want.Y < -Dead);
}
