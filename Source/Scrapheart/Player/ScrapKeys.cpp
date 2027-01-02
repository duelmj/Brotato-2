#include "ScrapKeys.h"
#include "ScrapSave.h"

namespace
{
	FName SlotName(FName Id, int32 Slot) { return FName(*FString::Printf(TEXT("%s_Slot%d"), *Id.ToString(), Slot)); }
}

const TArray<ScrapKeys::FAction>& ScrapKeys::All()
{
	static const TArray<FAction> Actions = {
		{ "MoveUp", TEXT("Move forward"), { EKeys::W, EKeys::Up, FKey(), EKeys::Gamepad_DPad_Up }, true },
		{ "MoveDown", TEXT("Move back"), { EKeys::S, EKeys::Down, FKey(), EKeys::Gamepad_DPad_Down }, true },
		{ "MoveLeft", TEXT("Move left"), { EKeys::A, EKeys::Left, FKey(), EKeys::Gamepad_DPad_Left }, true },
		{ "MoveRight", TEXT("Move right"), { EKeys::D, EKeys::Right, FKey(), EKeys::Gamepad_DPad_Right }, true },
		{ "Jump", TEXT("Jump"), { EKeys::SpaceBar, FKey(), EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_LeftShoulder } },
		{ "Fire", TEXT("Fire"), { EKeys::LeftMouseButton, FKey(), EKeys::Gamepad_RightTrigger, FKey() } },
		{ "AutoFire", TEXT("Auto-fire on or off"), { EKeys::LeftShift, EKeys::RightShift, EKeys::Gamepad_FaceButton_Left, FKey() } },
		{ "Special", TEXT("Use special"), { EKeys::Q, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_RightShoulder } },
		{ "GameSpeed", TEXT("Game speed 1x, 2x, 4x"), { EKeys::F, FKey(), EKeys::Gamepad_FaceButton_Right, FKey() } },
		{ "Pause", TEXT("Pause"), { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right, FKey() } },
	};
	return Actions;
}

FKey ScrapKeys::Get(FName Id, int32 Slot)
{
	if (const FKey* Own = UScrapSave::Get().Keys.Find(SlotName(Id, Slot))) return *Own;
	const FAction* A = All().FindByPredicate([Id](const FAction& X) { return X.Id == Id; });
	if (!A) return FKey();
	// Newer than the rest, so somebody may already use its key for something else.
	if (Id == "GameSpeed")
		for (const TPair<FName, FKey>& K : UScrapSave::Get().Keys)
			if (K.Value.IsValid() && K.Value == A->Defaults[Slot]) return FKey();
	return A->Defaults[Slot];
}

bool ScrapKeys::IsFixed(FName Id, int32 Slot) { return Id == "Pause" && (Slot == 0 || Slot == 2); }

bool ScrapKeys::IsAllowed(const FKey& Key, bool bPad)
{
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right || Key == EKeys::LeftCommand || Key == EKeys::RightCommand) return false;
	if (!bPad) return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsAnalog();
	static const FKey Buttons[] = { EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
		EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger,
		EKeys::Gamepad_RightTrigger, EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down,
		EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_Special_Left };
	for (const FKey& B : Buttons)
		if (B == Key) return true;
	return false;
}

FString ScrapKeys::Set(FName Id, int32 Slot, const FKey& Key)
{
	if (IsFixed(Id, Slot)) return FString();
	TMap<FName, FKey>& Keys = UScrapSave::Get().Keys;
	const FKey Old = Get(Id, Slot);
	FString Other;
	if (Key.IsValid() && Key != Old)
		for (const FAction& A : All())
			for (int32 S = 0; S < NumSlots; ++S)
				if (Get(A.Id, S) == Key && !(A.Id == Id && S == Slot))
				{
					Keys.Add(SlotName(A.Id, S), Old);
					if (A.Id != Id) Other = A.Label;
				}
	Keys.Add(SlotName(Id, Slot), Key);
	UScrapSave::Get().Store();
	return Other;
}

void ScrapKeys::Reset()
{
	UScrapSave::Get().Keys.Reset();
	UScrapSave::Get().Store();
}

FString ScrapKeys::Name(const FKey& Key)
{
	static const TPair<FKey, const TCHAR*> Short[] = { { EKeys::Gamepad_FaceButton_Bottom, TEXT("A") },
		{ EKeys::Gamepad_FaceButton_Right, TEXT("B") }, { EKeys::Gamepad_FaceButton_Left, TEXT("X") }, { EKeys::Gamepad_FaceButton_Top, TEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, TEXT("LB") }, { EKeys::Gamepad_RightShoulder, TEXT("RB") }, { EKeys::Gamepad_LeftTrigger, TEXT("LT") },
		{ EKeys::Gamepad_RightTrigger, TEXT("RT") }, { EKeys::Gamepad_LeftThumbstick, TEXT("Left stick press") },
		{ EKeys::Gamepad_RightThumbstick, TEXT("Right stick press") }, { EKeys::Gamepad_DPad_Up, TEXT("D-pad up") },
		{ EKeys::Gamepad_DPad_Down, TEXT("D-pad down") }, { EKeys::Gamepad_DPad_Left, TEXT("D-pad left") },
		{ EKeys::Gamepad_DPad_Right, TEXT("D-pad right") }, { EKeys::Gamepad_Special_Left, TEXT("View") },
		{ EKeys::Gamepad_Special_Right, TEXT("Menu") }, { EKeys::LeftMouseButton, TEXT("Left click") },
		{ EKeys::RightMouseButton, TEXT("Right click") }, { EKeys::MiddleMouseButton, TEXT("Middle click") },
		{ EKeys::ThumbMouseButton, TEXT("Mouse 4") }, { EKeys::ThumbMouseButton2, TEXT("Mouse 5") }, { EKeys::SpaceBar, TEXT("Space") },
		{ EKeys::Escape, TEXT("Esc") }, { EKeys::LeftShift, TEXT("Shift") } };
	if (!Key.IsValid()) return TEXT("-");
	for (const TPair<FKey, const TCHAR*>& S : Short)
		if (S.Key == Key) return S.Value;
	return Key.GetDisplayName().ToString();
}

FString ScrapKeys::Hint(FName Id, bool bPad)
{
	const int32 First = bPad ? 2 : 0;
	const FKey Main = Get(Id, First);
	return Name(Main.IsValid() ? Main : Get(Id, First + 1));
}
