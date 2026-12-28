@echo off
rem Double-click to play the development build.
set "UE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
start "" "%UE%" "%~dp0Scrapheart.uproject" -game -fullscreen -nosplash -ExecCmds="DisableAllScreenMessages" -ModelContextProtocolPort=8011 %*
