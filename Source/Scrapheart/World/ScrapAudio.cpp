#include "ScrapAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ScrapGameMode.h"
#include "ScrapPlayer.h"
#include "ScrapSave.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	struct FSoundRule
	{
		const TCHAR* Name;
		float Volume;
		float Gap; // shortest time between plays, in seconds
		float Wobble; // random pitch change, so repeats do not sound mechanical
	};
	const FSoundRule Rules[] = {
		{ TEXT("Fire_Rifle"), 0.42f, 0.05f, 0.06f },
		{ TEXT("Fire_Smg"), 0.34f, 0.045f, 0.08f },
		{ TEXT("Fire_Shotgun"), 0.50f, 0.08f, 0.05f },
		{ TEXT("Fire_Sniper"), 0.50f, 0.10f, 0.04f },
		{ TEXT("Fire_Launcher"), 0.48f, 0.10f, 0.05f },
		{ TEXT("Fire_Welder"), 0.36f, 0.06f, 0.08f },
		{ TEXT("Fire_Saw"), 0.40f, 0.09f, 0.05f },
		{ TEXT("Fire_Flame"), 0.30f, 0.09f, 0.10f },
		{ TEXT("Fire_Fist"), 0.46f, 0.07f, 0.06f },
		{ TEXT("Fire_Needle"), 0.38f, 0.06f, 0.05f },
		{ TEXT("Hit1"), 0.26f, 0.05f, 0.10f },
		{ TEXT("Hit2"), 0.26f, 0.05f, 0.10f },
		{ TEXT("Hit3"), 0.26f, 0.05f, 0.10f },
		{ TEXT("Crit"), 0.40f, 0.08f, 0.05f },
		{ TEXT("Kill1"), 0.46f, 0.07f, 0.08f },
		{ TEXT("Kill2"), 0.46f, 0.07f, 0.08f },
		{ TEXT("Kill3"), 0.46f, 0.07f, 0.08f },
		{ TEXT("Explode"), 0.60f, 0.09f, 0.08f },
		{ TEXT("BigExplode"), 0.95f, 0.5f, 0.f },
		{ TEXT("Slam"), 0.80f, 0.15f, 0.05f },
		{ TEXT("Bolt"), 0.24f, 0.035f, 0.f },
		{ TEXT("Heal"), 0.45f, 0.2f, 0.f },
		{ TEXT("Hurt"), 0.75f, 0.1f, 0.05f },
		{ TEXT("Dodge"), 0.5f, 0.1f, 0.05f },
		{ TEXT("Revive"), 0.8f, 0.5f, 0.f },
		{ TEXT("Jump"), 0.35f, 0.05f, 0.05f },
		{ TEXT("Land"), 0.35f, 0.08f, 0.06f },
		{ TEXT("Step1"), 0.13f, 0.08f, 0.08f },
		{ TEXT("Step2"), 0.13f, 0.08f, 0.08f },
		{ TEXT("Heartbeat"), 0.7f, 0.5f, 0.f },
		{ TEXT("EnemyShoot"), 0.34f, 0.08f, 0.08f },
		{ TEXT("EnemyCharge"), 0.38f, 0.2f, 0.06f },
		{ TEXT("Mortar"), 0.42f, 0.11f, 0.06f },
		{ TEXT("Beep"), 0.20f, 0.05f, 0.f },
		{ TEXT("Spawn"), 0.24f, 0.14f, 0.10f },
		{ TEXT("BossRoar"), 0.95f, 1.f, 0.f },
		{ TEXT("RoundStart"), 0.55f, 0.5f, 0.f },
		{ TEXT("RoundClear"), 0.6f, 0.5f, 0.f },
		{ TEXT("Tick"), 0.5f, 0.2f, 0.f },
		{ TEXT("GameOver"), 0.7f, 0.5f, 0.f },
		{ TEXT("Victory"), 0.7f, 0.5f, 0.f },
		{ TEXT("Click"), 0.45f, 0.03f, 0.02f },
		{ TEXT("Hover"), 0.13f, 0.03f, 0.02f },
		{ TEXT("Lock"), 0.5f, 0.05f, 0.f },
		{ TEXT("Deny"), 0.32f, 0.1f, 0.f },
		{ TEXT("Buy"), 0.6f, 0.05f, 0.f },
		{ TEXT("Sell"), 0.55f, 0.05f, 0.f },
		{ TEXT("Reroll"), 0.6f, 0.1f, 0.f },
		{ TEXT("Combine"), 0.7f, 0.1f, 0.f },
	};
	const TCHAR* const Tracks[] = { TEXT("Music_Menu"), TEXT("Music_Combat"), TEXT("Music_Boss"), TEXT("Music_Shop") };
	constexpr float Fade = 0.9f;
	constexpr float MusicBase = 0.62f; // at full volume in the settings
}

AScrapAudio::AScrapAudio()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AScrapAudio::BeginPlay()
{
	Super::BeginPlay();
	auto Load = [](const TCHAR* Name) { return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Name, Name)); };
	for (const FSoundRule& R : Rules) Sounds.Add(R.Name, Load(R.Name));

	Falloff = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& A = Falloff->Attenuation;
	A.bAttenuate = true;
	A.bSpatialize = true;
	A.AttenuationShape = EAttenuationShape::Sphere;
	A.AttenuationShapeExtents = FVector(450.f);
	A.FalloffDistance = 3200.f;
	A.DistanceAlgorithm = EAttenuationDistanceModel::Linear;

	for (const TCHAR* Name : Tracks)
	{
		USoundBase* Sound = Load(Name);
		Sounds.Add(Name, Sound);
		if (!Sound) continue;
		Sound->Priority = 100.f; // never dropped to make room for a gunshot
		UAudioComponent* C = NewObject<UAudioComponent>(this);
		C->SetSound(Sound);
		C->bAutoActivate = false;
		C->bAutoDestroy = false;
		C->bIsUISound = true; // keeps going while paused
		C->bAllowSpatialization = false;
		C->RegisterComponent();
		Music.Add(Name, C);
	}
}

TArray<FName> AScrapAudio::FindMissing() const
{
	TArray<FName> Out;
	for (const TPair<FName, TObjectPtr<USoundBase>>& S : Sounds)
		if (!S.Value) Out.Add(S.Key);
	return Out;
}

void AScrapAudio::Play(const UObject* World, FName Name, const FVector* At, float Volume, float Pitch)
{
	const AScrapGameMode* Game = World && World->GetWorld() ? World->GetWorld()->GetAuthGameMode<AScrapGameMode>() : nullptr;
	AScrapAudio* Me = Game ? Game->GetAudio() : nullptr;
	if (!Me) return;
	const FSoundRule* Rule = nullptr;
	for (const FSoundRule& R : Rules)
		if (Name == R.Name)
		{
			Rule = &R;
			break;
		}
	if (!ensureMsgf(Rule, TEXT("No sound rule for %s"), *Name.ToString())) return;

	// Real time, so menus still click while the game is paused.
	const double Now = Me->GetWorld()->GetRealTimeSeconds();
	double& Last = Me->LastPlayed.FindOrAdd(Name, -100.0);
	if (Now - Last < Rule->Gap) return;
	Last = Now;
	++Me->Counts.FindOrAdd(Name);

	USoundBase* Sound = Me->Sounds.FindRef(Name);
	const float Loud = Rule->Volume * Volume * UScrapSave::Get().GetEffectsLevel();
	if (!Sound || Loud <= 0.001f) return;
	Pitch *= FMath::FRandRange(1.f - Rule->Wobble, 1.f + Rule->Wobble);
	if (At)
		UGameplayStatics::PlaySoundAtLocation(Me, Sound, *At, FRotator::ZeroRotator, Loud, Pitch, 0.f, Me->Falloff);
	else
		UGameplayStatics::PlaySound2D(Me, Sound, Loud, Pitch, 0.f, nullptr, nullptr, true);
}

float AScrapAudio::MusicLevel() const { return MusicBase * UScrapSave::Get().GetMusicLevel() * Quiet; }

void AScrapAudio::ApplyVolume()
{
	if (UAudioComponent* C = Music.FindRef(Track))
	{
		const float Level = MusicLevel();
		if (Level <= 0.001f)
			C->Stop();
		else if (!C->IsPlaying())
			C->FadeIn(Fade, Level);
		else
			C->AdjustVolume(0.25f, Level);
	}
}

void AScrapAudio::SetMusic(FName Name)
{
	if (Track == Name) return;
	if (UAudioComponent* Old = Music.FindRef(Track)) Old->FadeOut(Fade, 0.f);
	Track = Name;
	UAudioComponent* New = Music.FindRef(Track);
	if (New && MusicLevel() > 0.001f) New->FadeIn(Fade, MusicLevel());
}

void AScrapAudio::OnPhaseChanged(EScrapPhase Phase, bool bBoss)
{
	switch (Phase)
	{
	case EScrapPhase::MainMenu: SetMusic("Music_Menu"); break;
	case EScrapPhase::Combat:
		SetMusic(bBoss ? "Music_Boss" : "Music_Combat");
		Play(this, "RoundStart");
		break;
	case EScrapPhase::RoundClear: Play(this, "RoundClear"); break;
	case EScrapPhase::Shop: SetMusic("Music_Shop"); break;
	case EScrapPhase::GameOver:
		SetMusic(NAME_None);
		Play(this, "GameOver");
		break;
	case EScrapPhase::Victory:
		SetMusic("Music_Menu");
		Play(this, "Victory");
		break;
	default: break;
	}
}

void AScrapAudio::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const AScrapPlayer* Player = PC ? Cast<AScrapPlayer>(PC->GetPawn()) : nullptr;
	if (!Player) return;
	// Ears stay with the robot. From above, left on screen is left in the headphones.
	PC->SetAudioListenerOverride(nullptr, Player->GetEyeLocation(), FRotator(0, Player->IsFirstPerson() ? PC->GetControlRotation().Yaw : 0.f, 0));

	const float Want = PC->IsPaused() ? 0.45f : 1.f;
	if (Quiet != Want)
	{
		Quiet = Want;
		ApplyVolume();
	}
}
