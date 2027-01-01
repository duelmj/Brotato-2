#include "UI/SScrapHud.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "ScrapBalance.h"
#include "ScrapController.h"
#include "ScrapGameMode.h"
#include "ScrapKeys.h"
#include "ScrapPlayer.h"
#include "ScrapRun.h"
#include "ScrapSave.h"
#include "ScrapSwarm.h"
#include "SceneView.h"
#include "UI/ScrapStyle.h"

namespace
{
	/** Small helper so the paint code reads as a list of shapes. */
	struct FPainter
	{
		const FGeometry& Geo;
		FSlateWindowElementList& Out;
		int32 Layer;

		void Box(const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, float Angle = 0.f) const
		{
			if (Size.X <= 0 || Size.Y <= 0) return;
			const FPaintGeometry P = Geo.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos)));
			if (Angle == 0.f) FSlateDrawElement::MakeBox(Out, Layer, P, ScrapStyle::White(), ESlateDrawEffect::None, Color);
			else FSlateDrawElement::MakeRotatedBox(Out, Layer, P, ScrapStyle::White(), ESlateDrawEffect::None, FMath::DegreesToRadians(Angle), TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Color);
		}
		/** AlignX: 0 left, 0.5 centre, 1 right. */
		void Text(const FString& S, FVector2D Pos, int32 Size, const FLinearColor& Color, float AlignX = 0.f, bool bBold = true) const
		{
			const FSlateFontInfo Font = ScrapStyle::Font(Size, bBold);
			const FVector2D Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Font);
			Pos.X -= Extent.X * AlignX;
			auto Put = [&](const FVector2D& At, const FLinearColor& C)
			{
				FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(At))), S, Font, ESlateDrawEffect::None, C);
			};
			Put(Pos + FVector2D(2, 2), FLinearColor(0, 0, 0, 0.7f * Color.A));
			Put(Pos, Color);
		}
	};
}

void SScrapHud::Construct(const FArguments&, TWeakObjectPtr<AScrapController> InController)
{
	Controller = InController;
	SetVisibility(EVisibility::HitTestInvisible);
	ForceVolatile(true);
}

int32 SScrapHud::OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	const AScrapController* PC = Controller.Get();
	const AScrapGameMode* Game = PC ? PC->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
	const AScrapPlayer* Player = PC ? Cast<AScrapPlayer>(PC->GetPawn()) : nullptr;
	if (!Game || !Player || !Game->GetRun() || !Game->GetSwarm()) return Layer;
	const EScrapPhase Phase = Game->GetPhase();
	if (Phase == EScrapPhase::MainMenu || Phase == EScrapPhase::Shop || Phase == EScrapPhase::LevelUp || Phase == EScrapPhase::Loot || Phase == EScrapPhase::Special) return Layer;

	const UScrapRun& Run = *Game->GetRun();
	const AScrapSwarm& Swarm = *Game->GetSwarm();
	const UScrapBalance& B = UScrapBalance::Get();
	const FVector2D Size = Geo.GetLocalSize();
	const FVector2D Mid = Size * 0.5f;
	FPainter P{ Geo, Out, Layer };

	int32 ViewX = 0, ViewY = 0;
	PC->GetViewportSize(ViewX, ViewY);
	// The camera is worked out once for everything, not again for each health bar and number.
	const ULocalPlayer* Local = PC->GetLocalPlayer();
	FSceneViewProjectionData View;
	const bool bView = ViewX > 0 && ViewY > 0 && Local && Local->ViewportClient && Local->GetProjectionData(Local->ViewportClient->Viewport, View);
	const FMatrix ViewMatrix = bView ? View.ComputeViewProjectionMatrix() : FMatrix::Identity;
	auto ToScreen = [&](const FVector& World, FVector2D& Screen)
	{
		const FIntRect Rect = View.GetConstrainedViewRect();
		if (!bView || !FSceneView::ProjectWorldToScreen(World, Rect, ViewMatrix, Screen)) return false;
		Screen = (Screen - FVector2D(Rect.Min)) * Size / FVector2D(ViewX, ViewY);
		// Nothing to draw for what is out of sight.
		return Screen.X > -80.0 && Screen.Y > -80.0 && Screen.X < Size.X + 80.0 && Screen.Y < Size.Y + 80.0;
	};

	// Coloured edges while a special is running, red ones when hurt or nearly dead.
	auto Edges = [&](const FLinearColor& Color, float Strength, float Deep)
	{
		const FLinearColor On = Color.CopyWithNewOpacity(Strength), Off = Color.CopyWithNewOpacity(0.f);
		for (const EOrientation O : { Orient_Vertical, Orient_Horizontal })
		{
			const FVector2f Along = O == Orient_Vertical ? FVector2f(Size.X, 0) : FVector2f(0, Size.Y);
			TArray<FSlateGradientStop> Stops = {
				FSlateGradientStop(FVector2f::ZeroVector, On), FSlateGradientStop(Along * Deep, Off),
				FSlateGradientStop(Along * (1.f - Deep), Off), FSlateGradientStop(Along, On) };
			FSlateDrawElement::MakeGradient(Out, Layer, Geo.ToPaintGeometry(), Stops, O);
		}
	};
	if (const FScrapSpecialDef* S = Run.SpecialLeft > 0.f && Phase == EScrapPhase::Combat ? Run.GetSpecial() : nullptr) Edges(S->Color, 0.4f * FMath::Min(1.f, Run.SpecialLeft * 2.f), 0.12f);
	// A hit flashes, more so the less health is left. Below 30% a faint glow stays on, without pulsing.
	const float Health = FMath::Clamp(Run.HP / Run.GetMaxHP(), 0.f, 1.f);
	const float Glow = Run.HP > 0.f && Health < 0.3f ? FMath::Lerp(0.2f, 0.09f, Health / 0.3f) : 0.f;
	const float Edge = FMath::Max(FMath::Square(Player->HurtFlash) * FMath::Lerp(0.55f, 0.18f, Health), Glow);
	if (Edge > 0.01f) Edges(FLinearColor(0.8f, 0.02f, 0.01f), Edge, 0.18f);
	++P.Layer;

	// Health bars over wounded enemies.
	for (const FScrapEnemy& E : Swarm.GetEnemies())
	{
		FVector2D At;
		if (E.bHidden || E.HP >= E.MaxHP || B.Enemies[E.Type].Brain == EScrapBrain::Boss || !ToScreen(E.Pos + FVector(0, 0, Swarm.HeightOf(E) + 25.f), At)) continue;
		const float Half = E.bElite ? 42.f : 22.f;
		P.Box(At - FVector2D(Half + 1, 3), FVector2D(Half * 2 + 2, 7), FLinearColor(0, 0, 0, 0.7f));
		P.Box(At - FVector2D(Half, 2), FVector2D(Half * 2 * FMath::Clamp(E.HP / E.MaxHP, 0.f, 1.f), 5), E.bElite ? FLinearColor(1.f, 0.1f, 0.6f) : ScrapStyle::Orange);
	}
	++P.Layer;
	for (const FScrapPop& Pop : Swarm.GetPops())
	{
		FVector2D At;
		if (!UScrapSave::Get().bDamageNumbers || !ToScreen(Pop.Pos, At)) continue;
		FLinearColor C = Pop.Color;
		C.A = FMath::Clamp(2.4f - Pop.Age * 3.4f, 0.f, 1.f);
		P.Text(Pop.Text, At, FMath::RoundToInt(17 * Pop.Scale), C, 0.5f);
	}
	++P.Layer;

	if (Phase == EScrapPhase::GameOver || Phase == EScrapPhase::Victory) return P.Layer;

	// Health, top left.
	const float Fill = FMath::Clamp(Run.HP / Run.GetMaxHP(), 0.f, 1.f);
	P.Box(FVector2D(32, 32), FVector2D(348, 44), ScrapStyle::Panel);
	P.Box(FVector2D(38, 38), FVector2D(336, 32), FLinearColor(0.12f, 0.02f, 0.02f, 1.f));
	P.Box(FVector2D(38, 38), FVector2D(336 * Fill, 32), Fill > 0.5f ? ScrapStyle::Teal : Fill > 0.3f ? ScrapStyle::Orange : ScrapStyle::Red);
	++P.Layer;
	P.Text(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Run.HP), FMath::RoundToInt(Run.GetMaxHP())), FVector2D(206, 40), 17, ScrapStyle::Cream, 0.5f);
	// An extra life: only a small picture next to the health it brings back, gone once it is used up.
	const int32 Lives = FMath::FloorToInt(Run.GetStat(EScrapStat::ExtraLives));
	if (Lives > 0)
	{
		const FSlateBrush* Icon = ScrapStyle::Picture(TEXT("Stat_ExtraLives"), 26.f);
		FSlateDrawElement::MakeBox(Out, P.Layer, Geo.ToPaintGeometry(FVector2f(Icon->ImageSize), FSlateLayoutTransform(FVector2f(390.f, 41.f))), Icon, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.8f));
		if (Lives > 1) P.Text(FString::Printf(TEXT("x%d"), Lives), FVector2D(422, 44), 14, ScrapStyle::Cream.CopyWithNewOpacity(0.8f));
	}
	if (Run.Bubbles > 0) P.Text(FString::Printf(TEXT("Blocks %d"), Run.Bubbles), FVector2D(392, Lives > 0 ? 80 : 42), 17, FLinearColor(0.6f, 0.8f, 1.f));
	// Kills fill the level bar.
	if (!Run.bNoPauses) P.Box(FVector2D(32, 78), FVector2D(348, 12), ScrapStyle::Panel);
	if (!Run.bNoPauses) P.Box(FVector2D(38, 80), FVector2D(336 * FMath::Clamp(Run.XP / Run.GetXPNeeded(), 0.f, 1.f), 8), ScrapStyle::Green);
	P.Text(Run.PendingLevels > 0 ? FString::Printf(TEXT("Level %d   +%d"), Run.Level, Run.PendingLevels) : FString::Printf(TEXT("Level %d"), Run.Level), FVector2D(376, 96), 17, Run.PendingLevels > 0 ? ScrapStyle::Green : ScrapStyle::Cream, 1.f);
	const bool bEndless = Game->IsEndless(); // no more shops, so bolts do not matter
	P.Text(bEndless ? FString::Printf(TEXT("Score %d"), Game->GetScore()) : Game->HasFreeMoney() ? FString(TEXT("Unlimited bolts")) : FString::Printf(TEXT("%d bolts"), Run.Bolts), FVector2D(36, 92), 22, ScrapStyle::Gold);

	// Round and timer, top centre.
	const bool bBoss = Game->IsBossRound();
	const bool bHurry = Phase == EScrapPhase::Combat && !bEndless && Game->GetTimeLeft() <= 5.f;
	P.Text(!bEndless ? FString::Printf(TEXT("ROUND %d OF %d%s"), Game->GetRound(), Game->GetRoundCount(), Game->GetLevelIndex() > 0 ? *(TEXT("   ") + Game->GetLevel().DisplayName.ToUpper()) : TEXT("")) : FString(Game->GetMode() == EScrapMode::NeverEnding ? TEXT("NEVER ENDING") : TEXT("ENDLESS")), FVector2D(Mid.X, 26), 17, ScrapStyle::Cream, 0.5f);
	P.Text(bEndless ? UScrapRun::FormatTime(Game->GetEndlessTime()) : FString::FromInt(FMath::CeilToInt(Game->GetTimeLeft())), FVector2D(Mid.X, 48), 46, bHurry ? ScrapStyle::Orange : ScrapStyle::Cream, 0.5f);
	const bool bPad = PC->IsUsingPad(), bAuto = UScrapSave::Get().bAutoFire, bWatch = Game->IsWatching();
	FString Hints;
	if (Player->IsFirstPerson() && !bWatch) Hints = FString::Printf(TEXT("%s  auto-fire is %s%s      "), *ScrapKeys::Hint("AutoFire", bPad), bAuto ? TEXT("ON") : TEXT("OFF"),
		bAuto ? TEXT("") : *FString::Printf(TEXT(", hold %s to fire"), *ScrapKeys::Hint("Fire", bPad)));
	if (bWatch) Hints = FString::Printf(TEXT("%s IS PLAYING      %s  speed %.0fx      %s  pause and stats"), Game->IsExpertPilot() ? TEXT("EXPERT BOT") : TEXT("GOOD BOT"), bPad ? TEXT("Y") : TEXT("F"), Game->GetWatchSpeed(), *ScrapKeys::Hint("Pause", bPad));
	else if (Run.GetSpecial()) Hints += FString::Printf(TEXT("Press %s for special      "), *ScrapKeys::Hint("Special", bPad));
	if (!bWatch) Hints += FString::Printf(TEXT("%s  jump      %s  speed %.0fx      %s  pause"), *ScrapKeys::Hint("Jump", bPad), *ScrapKeys::Hint("GameSpeed", bPad), Game->GetWatchSpeed(), *ScrapKeys::Hint("Pause", bPad));
	if (Game->GetWatchSpeed() > 1.f) P.Text(FString::Printf(TEXT("%.0fx"), Game->GetWatchSpeed()), FVector2D(Mid.X + 74, 62), 26, ScrapStyle::Gold, 0.f);

	// The special: a bar that fills with damage, then empties while the effect runs.
	if (const FScrapSpecialDef* S = Run.GetSpecial())
	{
		const bool bReady = Run.IsSpecialReady(), bActive = Run.SpecialLeft > 0.f;
		const float Beat = 0.5f + 0.5f * FMath::Sin(Game->GetWorld()->GetRealTimeSeconds() * 7.f);
		const float Part = bActive ? Run.SpecialLeft / FMath::Max(0.1f, S->Duration) : Run.GetChargePart();
		P.Box(FVector2D(32, 134), FVector2D(348, 30), ScrapStyle::Panel);
		P.Box(FVector2D(38, 140), FVector2D(336 * Part, 18), bReady && !bActive ? FMath::Lerp(S->Color, FLinearColor::White, Beat * 0.6f) : S->Color);
		P.Text(bActive ? FString::Printf(TEXT("%s   %.1f"), *S->DisplayName, Run.SpecialLeft) : bReady ? S->DisplayName + TEXT("   READY") : FString::Printf(TEXT("%s   %d%%"), *S->DisplayName, FMath::FloorToInt(Part * 100.f)),
			FVector2D(36, 168), 17, bReady || bActive ? ScrapStyle::Gold : ScrapStyle::Cream);
		if (bReady && Phase == EScrapPhase::Combat)
			P.Text(FString::Printf(TEXT("%s  %s"), *ScrapKeys::Hint("Special", bPad), *S->DisplayName.ToUpper()), FVector2D(Mid.X, Size.Y - 96), 26, FMath::Lerp(ScrapStyle::Gold, FLinearColor::White, Beat * 0.7f), 0.5f);
	}
	P.Text(Hints,
		FVector2D(Mid.X, Size.Y - 46), bWatch ? 17 : 14, bWatch ? ScrapStyle::Gold : ScrapStyle::Cream.CopyWithNewOpacity(0.65f), 0.5f, false);

	if (Phase == EScrapPhase::RoundClear) P.Text(TEXT("ROUND CLEARED"), FVector2D(Mid.X, Size.Y * 0.3f), 58, ScrapStyle::Gold, 0.5f);
	else if (bBoss && Game->GetPhaseTime() < 3.5f)
	{
		P.Text(Game->GetBoss() ? Game->GetBoss()->DisplayName.ToUpper() : FString(TEXT("THE BOSS")), FVector2D(Mid.X, Size.Y * 0.28f), 62, ScrapStyle::Orange, 0.5f);
		P.Text(FString::Printf(TEXT("Destroy it, or survive until the clock runs out. Jump over its shockwaves with %s."), *ScrapKeys::Hint("Jump", bPad)), FVector2D(Mid.X, Size.Y * 0.28f + 92), 22, ScrapStyle::Cream, 0.5f, false);
	}
	else if (bEndless)
	{
		if (Game->GetEndlessTime() < 2.5f)
		{
			P.Text(TEXT("NO WAY OUT"), FVector2D(Mid.X, Size.Y * 0.28f), 58, ScrapStyle::Orange, 0.5f);
			P.Text(TEXT("They keep getting stronger. How long can you last?"), FVector2D(Mid.X, Size.Y * 0.28f + 88), 22, ScrapStyle::Cream, 0.5f, false);
		}
	}
	else if (Game->GetPhaseTime() < 1.4f) P.Text(FString::Printf(TEXT("ROUND %d"), Game->GetRound()), FVector2D(Mid.X, Size.Y * 0.3f), 58, ScrapStyle::Cream, 0.5f);

	if (const FScrapEnemy* Boss = Swarm.FindBoss())
	{
		const float Width = 760.f, Left = Mid.X - Width * 0.5f, Part = FMath::Clamp(Boss->HP / Boss->MaxHP, 0.f, 1.f);
		P.Box(FVector2D(Left - 5, 122), FVector2D(Width + 10, 34), ScrapStyle::Panel);
		P.Box(FVector2D(Left, 127), FVector2D(Width * Part, 24), Part < 0.5f ? ScrapStyle::Red : ScrapStyle::Orange);
		P.Box(FVector2D(Mid.X - 1, 127), FVector2D(2, 24), ScrapStyle::Cream);
		P.Text(FString::Printf(TEXT("%s   %d"), *B.Enemies[Boss->Type].DisplayName, FMath::CeilToInt(Boss->HP)), FVector2D(Mid.X, 160), 16, ScrapStyle::Cream, 0.5f);
	}

	float BarTop = Swarm.FindBoss() ? 192.f : 122.f;
	for (const FScrapEnemy& E : Swarm.GetEnemies())
	{
		const FScrapEnemyDef& D = B.Enemies[E.Type];
		if (!D.bMiniBoss) continue;
		const float Width = 520.f, Left = Mid.X - Width * 0.5f;
		P.Box(FVector2D(Left - 4, BarTop), FVector2D(Width + 8, 22), ScrapStyle::Panel);
		P.Box(FVector2D(Left, BarTop + 4), FVector2D(Width * FMath::Clamp(E.HP / E.MaxHP, 0.f, 1.f), 14), ScrapStyle::Orange);
		P.Text(D.DisplayName, FVector2D(Mid.X, BarTop + 24), 15, ScrapStyle::Cream, 0.5f);
		BarTop += 54.f;
		if (E.Age < 2.6f && Phase == EScrapPhase::Combat)
		{
			P.Text(D.DisplayName.ToUpper(), FVector2D(Mid.X, Size.Y * 0.28f), 50, ScrapStyle::Orange, 0.5f);
			P.Text(D.Description, FVector2D(Mid.X, Size.Y * 0.28f + 76), 20, ScrapStyle::Cream, 0.5f, false);
		}
	}

	// Direction of the last hit.
	if (Player->HurtFlash > 0.05f)
	{
		const float A = FMath::DegreesToRadians(Player->HurtAngle);
		const FVector2D At = Mid + FVector2D(FMath::Sin(A), -FMath::Cos(A)) * 150.f;
		P.Box(At - FVector2D(34, 5), FVector2D(68, 10), ScrapStyle::Red.CopyWithNewOpacity(Player->HurtFlash), Player->HurtAngle);
	}

	if (Player->IsFirstPerson())
	{
		// Crosshair, with ticks that flash on a hit.
		const FLinearColor C(1, 1, 1, 0.9f);
		P.Box(Mid - FVector2D(1.5, 1.5), FVector2D(3, 3), C);
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D Dir = i == 0 ? FVector2D(1, 0) : i == 1 ? FVector2D(-1, 0) : i == 2 ? FVector2D(0, 1) : FVector2D(0, -1);
			const FVector2D Bar = Dir.X != 0 ? FVector2D(9, 2.5) : FVector2D(2.5, 9);
			P.Box(Mid + Dir * 13.f - Bar * 0.5f, Bar, C);
		}
		const float Mark = FMath::Max(Player->HitMarker, Player->KillMarker);
		if (Mark > 0.02f)
		{
			const FLinearColor M = (Player->KillMarker > 0.02f ? ScrapStyle::Orange : FLinearColor::White).CopyWithNewOpacity(Mark);
			for (const float Sx : { -1.f, 1.f })
				for (const float Sy : { -1.f, 1.f })
					P.Box(Mid + FVector2D(Sx, Sy) * 19.f - FVector2D(7, 1.5), FVector2D(14, 3), M, Sx * Sy * 45.f);
		}

		// Radar, turned so that up is forward.
		const float R = 92.f, Reach = 1700.f;
		const FVector2D Center(Size.X - R - 34, R + 34);
		FSlateDrawElement::MakeBox(Out, P.Layer, Geo.ToPaintGeometry(FVector2f(R * 2, R * 2), FSlateLayoutTransform(FVector2f(Center - FVector2D(R, R)))), ScrapStyle::RadarDisc(), ESlateDrawEffect::None, ScrapStyle::RadarDisc()->TintColor.GetSpecifiedColor());
		++P.Layer;
		const FRotator Inverse(0, -PC->GetControlRotation().Yaw, 0);
		auto Dot = [&](const FVector& World, const FLinearColor& Color, float S)
		{
			const FVector Rel = Inverse.RotateVector((World - Player->GetActorLocation()) * FVector(1, 1, 0));
			FVector2D V = FVector2D(Rel.Y, -Rel.X) / Reach * R;
			if (V.Size() > R - 7) V = V.GetSafeNormal() * (R - 7);
			P.Box(Center + V - FVector2D(S, S) * 0.5f, FVector2D(S, S), Color);
		};
		for (const FScrapDrop& D : Swarm.GetDrops()) Dot(D.Pos, D.bBox ? FLinearColor(0.8f, 0.3f, 1.f) : D.bRepair ? ScrapStyle::Green : ScrapStyle::Gold, D.bBox ? 10 : D.bRepair ? 8 : 4);
		for (const FScrapEnemy& E : Swarm.GetEnemies()) if (!E.bHidden) Dot(E.Pos, Swarm.IsProp(E) ? FLinearColor(0.15f, 0.65f, 1.f) : B.Enemies[E.Type].Brain == EScrapBrain::Runner ? ScrapStyle::Gold : E.bElite ? FLinearColor(1.f, 0.1f, 0.6f) : ScrapStyle::Red, FMath::Clamp(Swarm.RadiusOf(E) * 0.14f, 5.f, 18.f));
		P.Box(Center - FVector2D(4, 4), FVector2D(8, 8), ScrapStyle::Teal, 45.f);
	}
	return P.Layer;
}
