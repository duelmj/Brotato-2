#include "ScrapSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScrapBalance.h"

FString UScrapSave::SlotName()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) return TEXT("Scrapheart");
	FString Name;
	FParse::Value(FCommandLine::Get(), TEXT("ScrapBotSlot="), Name);
	return TEXT("ScrapheartBot") + Name;
}

UScrapSave& UScrapSave::Get()
{
	static TWeakObjectPtr<UScrapSave> Loaded;
	if (!Loaded.IsValid())
	{
		UScrapSave* Save = Cast<UScrapSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
		if (!Save)
		{
			Save = NewObject<UScrapSave>();
			Save->ResetSettings();
		}
		if (Save->Version < 1) { Save->Version = 1; Save->bStartFirstPerson = true; }
		Save->AddToRoot();
		Loaded = Save;
	}
	return *Loaded;
}

void UScrapSave::ResetSettings()
{
	const UScrapBalance& B = UScrapBalance::Get();
	MouseSensitivity = B.MouseSensitivity;
	FieldOfView = B.FirstPersonFOV;
	RenderHeight = B.TargetRenderHeight;
	bFullscreen = true;
	bInvertY = false;
	bDamageNumbers = true;
	bStartFirstPerson = true;
	bAutoFire = true;
	StickSpeed = 1.f;
	bCameraShake = true;
	EffectsVolume = 0.8f;
	MusicVolume = 0.6f;
}

void UScrapSave::Store() { UGameplayStatics::SaveGameToSlot(this, SlotName(), 0); }

bool UScrapSave::RecordRun(FName Character, int32 Round, bool bWon)
{
	int32& Best = BestRound.FindOrAdd(Character);
	const bool bBetter = Round > Best;
	Best = FMath::Max(Best, Round);
	if (bWon) Wins.FindOrAdd(Character)++;
	Store();
	return bBetter;
}
