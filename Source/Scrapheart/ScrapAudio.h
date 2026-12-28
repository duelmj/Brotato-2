#pragma once

#include "GameFramework/Actor.h"
#include "ScrapTypes.h"
#include "ScrapAudio.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/**
 * Plays every sound and the music. Sounds are found by name in /Game/Sounds; volumes and limits are in the table in ScrapAudio.cpp.
 * Each sound has a shortest gap between plays, so a hundred enemies cannot turn into a wall of noise.
 */
UCLASS()
class SCRAPHEART_API AScrapAudio : public AActor
{
	GENERATED_BODY()

public:
	AScrapAudio();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Plays at a place in the arena, or evenly in both ears when At is left out. */
	static void Play(const UObject* World, FName Sound, const FVector* At = nullptr, float Volume = 1.f, float Pitch = 1.f);
	static void PlayAt(const UObject* World, FName Sound, const FVector& At, float Volume = 1.f, float Pitch = 1.f) { Play(World, Sound, &At, Volume, Pitch); }

	/** Re-reads the volume settings. */
	void ApplyVolume();
	void OnPhaseChanged(EScrapPhase Phase, bool bBoss);

	/** How often each sound has played, for tests. */
	const TMap<FName, int32>& GetCounts() const { return Counts; }
	/** Names used by the game that have no sound file. */
	TArray<FName> FindMissing() const;
	FName GetTrack() const { return Track; }

private:
	void SetMusic(FName Name);
	float MusicLevel() const;

	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<FName, TObjectPtr<UAudioComponent>> Music;
	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	TMap<FName, double> LastPlayed;
	TMap<FName, int32> Counts;
	FName Track;
	float Quiet = 1.f; // music dips while paused
};
