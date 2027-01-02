#include "ScrapPad.h"
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformProcess.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeLock.h"
#include "Scrapheart.h"
#include <atomic>

namespace
{
	const FGamepadKeyNames::Type& ButtonName(int32 i)
	{
		static const FGamepadKeyNames::Type Names[ScrapPad::NumAll] = { FGamepadKeyNames::FaceButtonBottom, FGamepadKeyNames::FaceButtonRight,
			FGamepadKeyNames::FaceButtonLeft, FGamepadKeyNames::FaceButtonTop, FGamepadKeyNames::LeftShoulder, FGamepadKeyNames::RightShoulder,
			FGamepadKeyNames::SpecialLeft, FGamepadKeyNames::SpecialRight, FGamepadKeyNames::LeftThumb, FGamepadKeyNames::RightThumb,
			FGamepadKeyNames::LeftTriggerThreshold, FGamepadKeyNames::RightTriggerThreshold, FGamepadKeyNames::DPadUp, FGamepadKeyNames::DPadDown,
			FGamepadKeyNames::DPadLeft, FGamepadKeyNames::DPadRight, FGamepadKeyNames::LeftStickUp, FGamepadKeyNames::LeftStickDown,
			FGamepadKeyNames::LeftStickLeft, FGamepadKeyNames::LeftStickRight, FGamepadKeyNames::RightStickUp, FGamepadKeyNames::RightStickDown,
			FGamepadKeyNames::RightStickLeft, FGamepadKeyNames::RightStickRight };
		return Names[i];
	}
	// What the game was last told.
	bool Held[ScrapPad::NumAll] = {};
	double RepeatAt[ScrapPad::NumAll] = {};
	float Axes[6] = {};
}

void ScrapPad::Feed(const FState& S)
{
	if (!FSlateApplication::IsInitialized()) return;
	FSlateApplication& Slate = FSlateApplication::Get();
	const FPlatformUserId User = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
	const FGamepadKeyNames::Type AxisNames[6] = { FGamepadKeyNames::LeftAnalogX, FGamepadKeyNames::LeftAnalogY, FGamepadKeyNames::RightAnalogX,
		FGamepadKeyNames::RightAnalogY, FGamepadKeyNames::LeftTriggerAnalog, FGamepadKeyNames::RightTriggerAnalog };
	const float Now[6] = { S.LX, S.LY, S.RX, S.RY, S.LTrigger, S.RTrigger };
	for (int32 i = 0; i < 6; ++i)
	{
		if (Now[i] != Axes[i] || FMath::Abs(Now[i]) > 0.24f) Slate.OnControllerAnalog(AxisNames[i], User, Device, Now[i]);
		Axes[i] = Now[i];
	}
	bool Next[NumAll];
	for (int32 i = 0; i < NumPlain; ++i) Next[i] = S.Buttons[i];
	const float Push[8] = { S.LY, -S.LY, -S.LX, S.LX, S.RY, -S.RY, -S.RX, S.RX };
	for (int32 i = 0; i < 8; ++i) Next[NumPlain + i] = Push[i] > (i < 4 ? 0.24f : 0.27f);
	const double Time = FPlatformTime::Seconds();
	for (int32 i = 0; i < NumAll; ++i)
	{
		const bool bWas = Held[i];
		Held[i] = Next[i];
		if (Next[i] && !bWas)
		{
			RepeatAt[i] = Time + 0.2;
			Slate.OnControllerButtonPressed(ButtonName(i), User, Device, false);
		}
		else if (Next[i] && Time >= RepeatAt[i])
		{
			RepeatAt[i] = Time + 0.1;
			Slate.OnControllerButtonPressed(ButtonName(i), User, Device, true);
		}
		else if (!Next[i] && bWas)
			Slate.OnControllerButtonReleased(ButtonName(i), User, Device, false);
	}
}

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <hidsdi.h>
#include <Xinput.h>

namespace
{
	/** One opened controller. */
	struct FHidPad
	{
		HANDLE File = INVALID_HANDLE_VALUE;
		PHIDP_PREPARSED_DATA Data = nullptr;
		HIDP_CAPS Caps = {};

		~FHidPad() { Close(); }
		bool IsOpen() const { return File != INVALID_HANDLE_VALUE; }
		void Close()
		{
			if (Data) HidD_FreePreparsedData(Data);
			if (IsOpen()) CloseHandle(File);
			Data = nullptr;
			File = INVALID_HANDLE_VALUE;
		}
		bool Open()
		{
			UINT Num = 0;
			if (GetRawInputDeviceList(nullptr, &Num, sizeof(RAWINPUTDEVICELIST)) != 0 || !Num) return false;
			TArray<RAWINPUTDEVICELIST> List;
			List.SetNumZeroed(Num);
			const UINT Got = GetRawInputDeviceList(List.GetData(), &Num, sizeof(RAWINPUTDEVICELIST));
			if (Got == static_cast<UINT>(-1)) return false;
			for (UINT i = 0; i < Got; ++i)
			{
				if (List[i].dwType != RIM_TYPEHID) continue;
				RID_DEVICE_INFO Info = {};
				Info.cbSize = sizeof(Info);
				UINT Size = sizeof(Info);
				if (GetRawInputDeviceInfoW(List[i].hDevice, RIDI_DEVICEINFO, &Info, &Size) == static_cast<UINT>(-1)) continue;
				// Only Microsoft controllers: other brands number their buttons differently.
				if (Info.hid.dwVendorId != 0x045E || Info.hid.usUsagePage != 1 || (Info.hid.usUsage != 4 && Info.hid.usUsage != 5)) continue;
				WCHAR Path[512] = {};
				Size = 511;
				if (GetRawInputDeviceInfoW(List[i].hDevice, RIDI_DEVICENAME, Path, &Size) == static_cast<UINT>(-1)) continue;
				if (FCString::Stristr(Path, TEXT("IG_"))) continue; // XInput has this one
				File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
				if (!IsOpen()) continue;
				if (HidD_GetPreparsedData(File, &Data) && HidP_GetCaps(Data, &Caps) == HIDP_STATUS_SUCCESS && Caps.InputReportByteLength > 0 &&
					HidP_MaxUsageListLength(HidP_Input, HID_USAGE_PAGE_BUTTON, Data) >= 15)
					return true;
				Close();
			}
			return false;
		}
		ScrapPad::FState Decode(const TArray<uint8>& Report) const
		{
			using namespace ScrapPad;
			FState S;
			PCHAR Bytes = reinterpret_cast<PCHAR>(const_cast<uint8*>(Report.GetData()));
			auto Value = [&](USAGE Page, USAGE Usage, ULONG Missing)
			{
				ULONG V = Missing;
				return HidP_GetUsageValue(HidP_Input, Page, 0, Usage, &V, Data, Bytes, Report.Num()) == HIDP_STATUS_SUCCESS ? V : Missing;
			};
			auto Stick = [&](USAGE Usage) { return FMath::Clamp((static_cast<float>(Value(1, Usage, 32768)) - 32768.f) / 32767.f, -1.f, 1.f); };
			S.LX = Stick(0x30);
			S.LY = -Stick(0x31);
			S.RX = Stick(0x32);
			S.RY = -Stick(0x35);
			S.LTrigger = FMath::Min(1.f, Value(2, 0xC5, 0) / 1023.f);
			S.RTrigger = FMath::Min(1.f, Value(2, 0xC4, 0) / 1023.f);
			S.Buttons[LT] = S.LTrigger > 0.12f;
			S.Buttons[RT] = S.RTrigger > 0.12f;
			USAGE Pressed[64];
			ULONG Num = UE_ARRAY_COUNT(Pressed);
			if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, Pressed, &Num, Data, Bytes, Report.Num()) == HIDP_STATUS_SUCCESS)
				for (ULONG i = 0; i < Num; ++i) switch (Pressed[i])
					{
					case 1: S.Buttons[A] = true; break;
					case 2: S.Buttons[B] = true; break;
					case 4: S.Buttons[X] = true; break;
					case 5: S.Buttons[Y] = true; break;
					case 7: S.Buttons[LB] = true; break;
					case 8: S.Buttons[RB] = true; break;
					case 11: S.Buttons[View] = true; break;
					case 12: S.Buttons[Menu] = true; break;
					case 14: S.Buttons[LeftPress] = true; break;
					case 15: S.Buttons[RightPress] = true; break;
					}
			const ULONG Hat = Value(1, 0x39, 0); // 1 is up, then clockwise in eighths; 0 is not pressed
			S.Buttons[Up] = Hat == 8 || Hat == 1 || Hat == 2;
			S.Buttons[Right] = Hat >= 2 && Hat <= 4;
			S.Buttons[Down] = Hat >= 4 && Hat <= 6;
			S.Buttons[Left] = Hat >= 6 && Hat <= 8;
			return S;
		}
	};

	bool XInputHasPad()
	{
		using FGet = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
		static const HMODULE Dll = LoadLibraryW(L"xinput1_4.dll");
		static const FGet Get = Dll ? reinterpret_cast<FGet>(reinterpret_cast<void*>(GetProcAddress(Dll, "XInputGetState"))) : nullptr;
		XINPUT_STATE State;
		for (DWORD i = 0; Get && i < XUSER_MAX_COUNT; ++i)
			if (Get(i, &State) == ERROR_SUCCESS) return true;
		return false;
	}

	class FPadReader : public FRunnable
	{
	public:
		FPadReader()
		{
			Thread = FRunnableThread::Create(this, TEXT("ScrapPad"), 0, TPri_AboveNormal);
			Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FPadReader::Tick));
		}
		virtual ~FPadReader()
		{
			FTSTicker::RemoveTicker(Ticker);
			if (Thread)
			{
				Thread->Kill(true);
				delete Thread;
			}
		}
		virtual void Stop() override { bStop = true; }
		virtual uint32 Run() override
		{
			const HANDLE Event = CreateEventW(nullptr, 1, 0, nullptr);
			while (!bStop)
			{
				FHidPad Pad;
				if (XInputHasPad() || !Pad.Open())
				{
					for (int32 i = 0; i < 10 && !bStop; ++i) FPlatformProcess::Sleep(0.1f);
					continue;
				}
				UE_LOG(LogScrap, Display, TEXT("Controller found by the direct route."));
				bConnected = true;
				TArray<uint8> Report;
				Report.SetNumZeroed(Pad.Caps.InputReportByteLength);
				double CheckAt = FPlatformTime::Seconds() + 1.0;
				bool bGood = true;
				while (bGood && !bStop)
				{
					OVERLAPPED Wait = {};
					Wait.hEvent = Event;
					ResetEvent(Event);
					DWORD Got = 0;
					bool bPending = true;
					if (!ReadFile(Pad.File, Report.GetData(), Report.Num(), nullptr, &Wait) && GetLastError() != ERROR_IO_PENDING) break;
					// A controller lying still sends nothing, so keep waiting on the same read.
					while (bPending && bGood && !bStop)
					{
						if (WaitForSingleObject(Event, 100) == WAIT_OBJECT_0)
						{
							bPending = false;
							bGood = GetOverlappedResult(Pad.File, &Wait, &Got, 0) != 0;
						}
						if (FPlatformTime::Seconds() > CheckAt)
						{
							CheckAt = FPlatformTime::Seconds() + 1.0;
							if (XInputHasPad()) bGood = false; // Unreal can take it from here
						}
					}
					if (bPending)
					{
						CancelIoEx(Pad.File, &Wait);
						GetOverlappedResult(Pad.File, &Wait, &Got, 1);
					}
					else if (bGood && Got > 0)
					{
						const ScrapPad::FState Next = Pad.Decode(Report);
						FScopeLock Lock(&Guard);
						Latest = Next;
					}
				}
				{
					FScopeLock Lock(&Guard);
					Latest = ScrapPad::FState();
				}
				bConnected = false;
				UE_LOG(LogScrap, Display, TEXT("Controller gone from the direct route."));
			}
			CloseHandle(Event);
			return 0;
		}

	private:
		bool Tick(float)
		{
			const bool bNow = bConnected && FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
			if (!bNow && !bWasLive) return true;
			ScrapPad::FState S;
			if (bNow)
			{
				FScopeLock Lock(&Guard);
				S = Latest;
			}
			ScrapPad::Feed(S); // once more with everything released after it goes
			bWasLive = bNow;
			return true;
		}
		FRunnableThread* Thread = nullptr;
		FTSTicker::FDelegateHandle Ticker;
		FCriticalSection Guard;
		ScrapPad::FState Latest;
		std::atomic<bool> bStop{ false }, bConnected{ false };
		bool bWasLive = false;
	};
	TUniquePtr<FPadReader> Reader;
}

void ScrapPad::Start()
{
	if (!Reader && !FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(), TEXT("ScrapBot"))) Reader = MakeUnique<FPadReader>();
}
void ScrapPad::Stop() { Reader.Reset(); }

bool ScrapPad::SelfTest(TArray<FString>& Problems)
{
	FHidPad Pad;
	if (!Pad.Open()) return false;
	const ULONG Size = Pad.Caps.InputReportByteLength;
	HIDP_VALUE_CAPS First[32];
	USHORT Num = 32;
	const UCHAR Id = HidP_GetValueCaps(HidP_Input, First, &Num, Pad.Data) == HIDP_STATUS_SUCCESS && Num ? First[0].ReportID : 0;
	auto Make = [&](USAGE Button, USAGE Page, USAGE Usage, ULONG Value)
	{
		TArray<uint8> R;
		R.SetNumZeroed(Size);
		PCHAR Bytes = reinterpret_cast<PCHAR>(R.GetData());
		HidP_InitializeReportForID(HidP_Input, Id, Pad.Data, Bytes, Size);
		static const USAGE Sticks[] = { 0x30, 0x31, 0x32, 0x35 };
		for (const USAGE Stick : Sticks) HidP_SetUsageValue(HidP_Input, 1, 0, Stick, 32768, Pad.Data, Bytes, Size);
		ULONG One = 1;
		if (Button && HidP_SetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, &Button, &One, Pad.Data, Bytes, Size) != HIDP_STATUS_SUCCESS)
			Problems.Add(FString::Printf(TEXT("no button %d"), Button));
		if (Usage && HidP_SetUsageValue(HidP_Input, Page, 0, Usage, Value, Pad.Data, Bytes, Size) != HIDP_STATUS_SUCCESS)
			Problems.Add(FString::Printf(TEXT("no axis %x"), Usage));
		return Pad.Decode(R);
	};
	auto Expect = [&](const FState& S, uint32 Mask, const TCHAR* What)
	{
		uint32 Got = 0;
		for (int32 i = 0; i < NumPlain; ++i)
			if (S.Buttons[i]) Got |= 1u << i;
		if (Got != Mask) Problems.Add(FString::Printf(TEXT("%s gave %x, not %x"), What, Got, Mask));
	};
	const FState Rest = Make(0, 0, 0, 0);
	Expect(Rest, 0, TEXT("at rest"));
	if (FMath::Abs(Rest.LX) + FMath::Abs(Rest.LY) + FMath::Abs(Rest.RX) + FMath::Abs(Rest.RY) > 0.01f)
		Problems.Add(TEXT("sticks not centred at rest"));
	const TPair<USAGE, EButton> Plain[] = { { 1, A }, { 2, B }, { 4, X }, { 5, Y }, { 7, LB }, { 8, RB }, { 11, View }, { 12, Menu },
		{ 14, LeftPress }, { 15, RightPress } };
	for (const auto& P : Plain) Expect(Make(P.Key, 0, 0, 0), 1u << P.Value, TEXT("button"));
	const uint32 Ways[] = { 1u << Up, 1u << Up | 1u << Right, 1u << Right, 1u << Right | 1u << Down, 1u << Down, 1u << Down | 1u << Left, 1u << Left,
		1u << Left | 1u << Up };
	for (ULONG i = 0; i < 8; ++i) Expect(Make(0, 1, 0x39, i + 1), Ways[i], TEXT("D-pad"));
	Expect(Make(0, 2, 0xC5, 1023), 1u << LT, TEXT("left trigger"));
	Expect(Make(0, 2, 0xC4, 1023), 1u << RT, TEXT("right trigger"));
	if (Make(0, 1, 0x30, 65535).LX < 0.99f || Make(0, 1, 0x31, 0).LY < 0.99f || Make(0, 1, 0x32, 65535).RX < 0.99f || Make(0, 1, 0x35, 0).RY < 0.99f)
		Problems.Add(TEXT("a stick goes the wrong way"));
	return true;
}
#include "Windows/HideWindowsPlatformTypes.h"
#else
void ScrapPad::Start() {}
void ScrapPad::Stop() {}
bool ScrapPad::SelfTest(TArray<FString>&) { return false; }
#endif
