#pragma once

#include "CoreMinimal.h"

/**
 * Reads an Xbox controller directly when Windows does not offer it through XInput, which is all Unreal listens to.
 * That happens with some Bluetooth connections: Windows then lists the controller only as a plain game controller.
 */
namespace ScrapPad
{
	/** In the order of the names in ScrapPad.cpp. */
	enum EButton { A, B, X, Y, LB, RB, View, Menu, LeftPress, RightPress, LT, RT, Up, Down, Left, Right, NumPlain, NumAll = NumPlain + 8 };
	struct FState
	{
		bool Buttons[NumPlain] = {};
		float LX = 0.f, LY = 0.f, RX = 0.f, RY = 0.f, LTrigger = 0.f, RTrigger = 0.f; // up and right are positive
	};
	void Start();
	void Stop();
	/** Hands a state to the game, just as Unreal's own controller code does. */
	void Feed(const FState& State);
	/** Builds reports for the connected controller and reads them back. False when none needs the direct route. */
	bool SelfTest(TArray<FString>& Problems);
}
