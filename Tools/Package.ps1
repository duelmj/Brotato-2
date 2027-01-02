param([string]$Out = "Dist") # another folder lets the old copy stay open
# Makes the finished Windows game in Dist\Windows. Unreal is not needed to play it.
# Run Tools\Build.ps1 first if the code changed: this uses the editor build that is already there, so it works while the game is open.
$root = Split-Path $PSScriptRoot
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$root\Scrapheart.uproject" `
	-noP4 -utf8output -unattended -platform=Win64 -clientconfig=Shipping -build -nocompileeditor -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -archive "-archivedirectory=$root\$Out" *> "$root\Saved\package.txt"
$code = if ($null -eq $LASTEXITCODE) { 1 } else { $LASTEXITCODE }
Get-Content "$root\Saved\package.txt" | Select-String 'error|BUILD SUCCESSFUL|BUILD FAILED' | Select-Object -Last 25 | ForEach-Object { $_.Line }
# The code still uses the working title, but players see the real one.
$exe = "$root\$Out\Windows\Scrapheart.exe"
if ($code -eq 0 -and -not (Test-Path $exe)) { 'FAILED: no game was made'; exit 1 }
if ($code -eq 0) { Move-Item $exe "$root\$Out\Windows\Rise of the Clankers.exe" -Force }
# The compiler puts folder names of this PC into the game.
if ($code -eq 0) { python "$PSScriptRoot\CleanPaths.py" "$root\$Out\Windows\Scrapheart\Binaries\Win64\Scrapheart-Win64-Shipping.exe" }
exit $code
