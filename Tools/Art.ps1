# Rebuilds the art from the scripts in the Art folder and brings it into the game.
#   Art.ps1             everything
#   Art.ps1 import      only bring in what is already made (add -Kinds Sounds for one kind)
#   Art.ps1 materials -Kinds M_ScrapFloor     only rebuild the named materials
param([string]$Only = 'all', [string]$Kinds = '')
$env:SCRAP_ONLY = $Kinds
$root = Split-Path $PSScriptRoot
$ue = "$env:USERPROFILE\Epic Games\UE_5.9"
$blender = "$env:ProgramFiles\Blender Foundation\Blender 5.3\blender.exe"
if ($Only -eq 'all') {
	$flags = "-b --factory-startup --python-exit-code 1 -P"
	$jobs = @(
		Start-Process $blender -PassThru -WindowStyle Hidden "$flags `"$root\Art\export.py`" -- `"$root\Saved\Models`""
		Start-Process $blender -PassThru -WindowStyle Hidden "$flags `"$root\Art\render.py`" -- icons `"$root\Saved\Pictures`" `"$ue\Engine\Content\Slate\Fonts\Roboto-Black.ttf`""
		Start-Process python -PassThru -WindowStyle Hidden "`"$root\Art\sounds.py`" `"$root\Saved\Sounds`""
	)
	foreach ($j in $jobs) { $null = $j.Handle; $j.WaitForExit(); if ($j.ExitCode) { "FAILED: $($j.StartInfo.Arguments)"; exit 1 } }
}
$scripts = if ($Only -eq 'import') { 'import_art' } elseif ($Only -eq 'materials') { 'make_materials' } else { 'make_materials', 'import_art' }
foreach ($s in $scripts) {
	$log = "$root\Saved\Logs\$s.log"
	& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\Scrapheart.uproject" -run=pythonscript "-script=$root\Content\Python\$s.py" -AllowCommandletRendering -unattended -nosplash -nosound -ModelContextProtocolPort=8041 "-abslog=$log" | Out-Null
	Get-Content $log | Select-String 'LogPython: (SCRAP|Error|Warning)|: Error:|error X' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
	if (Select-String -Path $log -Pattern 'LogPython: Error' -Quiet) { 'FAILED'; exit 1 }
}
python "$PSScriptRoot\CleanPaths.py"  # the full path of every picture is stored in it, user name included
