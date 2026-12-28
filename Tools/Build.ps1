# Compiles the game. Prints only errors, warnings and the result.
$root = Split-Path $PSScriptRoot
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ScrapheartEditor Win64 Development "-Project=$root\Scrapheart.uproject" -WaitMutex -NoHotReloadFromIDE |
	Select-String 'error|warning|Result:|Total execution' | Select-Object -Unique
exit $LASTEXITCODE
