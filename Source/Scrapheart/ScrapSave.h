#pragma once

#include "GameFramework/SaveGame.h"
#include "ScrapSave.generated.h"

/** Settings and records that outlive a run. */
UCLASS()
class SCRAPHEART_API UScrapSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Loads the file on first use. The test bot gets its own file, so it never touches the player's. */
	static UScrapSave& Get();
	void Store();
	static FString SlotName();
	/** Returns true when this beats the character's old best. */
	bool RecordRun(FName Character, int32 Round, bool bWon);
	void ResetSettings();

	UPROPERTY() float MouseSensitivity = 1.f;
	UPROPERTY() float FieldOfView = 95.f;
	UPROPERTY() int32 RenderHeight = 1080;
	UPROPERTY() bool bFullscreen = true;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bDamageNumbers = true;
	/** Saves from before version 1 started runs from above. */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() bool bStartFirstPerson = true;
	UPROPERTY() bool bAutoFire = true;
	UPROPERTY() float StickSpeed = 1.f;
	UPROPERTY() bool bCameraShake = true;
	UPROPERTY() float EffectsVolume = 0.8f;
	UPROPERTY() float MusicVolume = 0.6f;
	UPROPERTY() FName LastCharacter;
	UPROPERTY() TMap<FName, int32> BestRound;
	UPROPERTY() TMap<FName, int32> Wins;
};
