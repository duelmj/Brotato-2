# Shared by Test.ps1 and Balance.ps1: starts several copies of the game side by side and waits for them.
param()
$root = Split-Path $PSScriptRoot
$ue = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
# No graphics, and time moves as fast as the processor allows in exact 1/30 second steps.
$headless = '-game -nullrhi -windowed -ResX=1280 -ResY=720 -benchmark -fps=30'

function Start-Copies($runs, [int]$firstPort) {
	$port = $firstPort
	foreach ($name in $runs.Keys) {
		$log = "$root\Saved\Logs\$name.log"
		if (Test-Path $log) { Remove-Item $log }
		# Nothing is ever played out loud: either no sound at all, or sound drawn straight into a file.
		$sound = if ($runs[$name] -match 'DeterministicAudio') { '' } else { '-nosound' }
		$p = Start-Process $ue -PassThru -WindowStyle Hidden -ArgumentList "`"$root\Scrapheart.uproject`" $($runs[$name]) -ScrapBotSlot=$name -unattended -nosplash $sound -ModelContextProtocolPort=$port -abslog=`"$log`""
		$null = $p.Handle
		$port++
		[pscustomobject]@{ Name = $name; Process = $p; Log = $log; Started = Get-Date }
	}
}
function Wait-Copy($job, [int]$seconds) {
	$left = [math]::Max(1, $seconds - ((Get-Date) - $job.Started).TotalSeconds)
	if ($job.Process.WaitForExit([int]($left * 1000))) { return $true }
	$job.Process.Kill()
	return $false
}
