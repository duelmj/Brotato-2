# Records the real sound mix of three stretches of play, silently, then measures it.
. "$PSScriptRoot\Run.ps1"
# The engine switches sound off in benchmark mode, so this uses fixed time steps instead.
$silent = '-game -nullrhi -windowed -ResX=1280 -ResY=720 -UseFixedTimeStep -fps=30 -DeterministicAudio -ExecCmds="t.MaxFPS 0"'
$runs = [ordered]@{
	mix_start = "$silent -ScrapBot -ScrapBotRecord=75 -ScrapBotStop=78"
	mix_late  = "$silent -ScrapBot -ScrapBotRound=16 -ScrapBotRecord=60 -ScrapBotStop=58"
	mix_boss  = "$silent -ScrapBot -ScrapBotRound=20 -ScrapBotRecord=40 -ScrapBotStop=41"
}
foreach ($n in $runs.Keys) { $f = "$root\Saved\BouncedWavFiles\$n.wav"; if (Test-Path $f) { Remove-Item $f } }
$jobs = @(Start-Copies $runs 8031)
foreach ($j in $jobs) {
	if (-not (Wait-Copy $j 200)) { "[$($j.Name)] TIMED OUT" }
	Get-Content $j.Log | Select-String 'BOT (FAIL|RESULT|note|sounds)|: Error: ' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
}
python "$PSScriptRoot\sound_levels.py" @($runs.Keys | ForEach-Object { "$root\Saved\BouncedWavFiles\$_.wav" })
exit $LASTEXITCODE
