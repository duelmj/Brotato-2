# Runs every check and prints a short report. Build first.
# The three runs do not depend on each other, so they go side by side.
$root = Split-Path $PSScriptRoot
$ue = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$proj = "`"$root\Scrapheart.uproject`""
$common = '-unattended -nosplash -nosound'
$runs = [ordered]@{
	bot_win  = "$proj -game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotSpeed=3 -ModelContextProtocolPort=8011 -ExecCmds=`"DisableAllScreenMessages`" $common"
	bot_rich = "$proj -game -nullrhi -windowed -ResX=1280 -ResY=720 -ScrapBot -ScrapBotRich -ScrapBotSpeed=4 -ModelContextProtocolPort=8014 $common"
	bot_lose = "$proj -game -nullrhi -windowed -ResX=1280 -ResY=720 -ScrapBot -ScrapBotDie -ScrapBotSpeed=4 -ModelContextProtocolPort=8012 $common"
	tests    = "$proj -ExecCmds=`"Automation RunTests Scrapheart; Quit`" -nullrhi -ModelContextProtocolPort=8013 $common"
}
$jobs = foreach ($name in $runs.Keys) {
	$log = "$root\Saved\Logs\$name.log"
	if (Test-Path $log) { Remove-Item $log }
	$p = Start-Process $ue -ArgumentList "$($runs[$name]) -abslog=`"$log`"" -PassThru -WindowStyle Hidden
	[pscustomobject]@{ Name = $name; Process = $p; Log = $log }
}
$bad = 0
foreach ($j in $jobs) {
	if (-not $j.Process.WaitForExit(280000)) { $j.Process.Kill(); "[$($j.Name)] TIMED OUT"; $bad++; continue }
	"=== $($j.Name)"
	$text = Get-Content $j.Log
	$text | Select-String 'BOT (PASS|FAIL|RESULT|note|ended|slow)|Test Completed|TEST COMPLETE' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
	# Anything the engine calls an error counts, even when every check passed.
	$errors = $text | Select-String 'BOT FAIL|Result=\{Fail|Fatal error|Ensure condition|: Error: '
	if ($errors) { $bad += $errors.Count; $errors | Select-Object -First 8 | ForEach-Object { "ERROR  $($_.Line)" } }
	if (-not ($text | Select-String 'BOT RESULT|TEST COMPLETE. EXIT CODE: 0')) { $bad++; "ERROR  $($j.Name) never finished" }
}
if ($bad) { "`nFAILED: $bad problem(s)"; exit 1 } else { "`nALL CHECKS PASSED"; exit 0 }
