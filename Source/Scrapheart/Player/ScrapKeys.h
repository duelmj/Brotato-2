#pragma once

#include "InputCoreTypes.h"

/** Which button does what. Slots 0 and 1 are keyboard and mouse, 2 and 3 are the controller. Changes live in the save file. */
namespace ScrapKeys
{
	constexpr int32 NumSlots = 4;
	struct FAction
	{
		FName Id;
		const TCHAR* Label;
		FKey Defaults[NumSlots];
		bool bStick = false; // the left stick always works too, so only the spare controller slot can change
	};
	const TArray<FAction>& All();
	FKey Get(FName Id, int32 Slot);
	/** Escape and the Menu button always pause, so nobody can lock themselves out. */
	bool IsFixed(FName Id, int32 Slot);
	bool IsAllowed(const FKey& Key, bool bPad);
	/** If another action used this key, that action gets the old key instead. Returns its label, or an empty string. */
	FString Set(FName Id, int32 Slot, const FKey& Key);
	void Reset();
	FString Name(const FKey& Key);
	/** The key to show in hints. */
	FString Hint(FName Id, bool bPad);
}
