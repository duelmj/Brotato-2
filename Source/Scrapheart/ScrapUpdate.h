#pragma once

#include "CoreMinimal.h"

/** Asks GitHub once, when the game starts, whether a newer version is out. Nothing about the player or the PC is sent along. */
namespace ScrapUpdate
{
	void Check();
	/** The number of the newer version, or nothing while there is none, or no internet. */
	const FString& Newer();
	void OpenDownloads();
	/** Compares versions number by number, so 0.10 is newer than 0.9. */
	bool IsNewer(const FString& Version, const FString& Than);
}
