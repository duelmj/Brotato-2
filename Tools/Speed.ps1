# Measures frame time for 25 seconds of a round, with nothing else running.  Tools\Speed.ps1 -Round 13 -Map Hellforge
param([int]$Round = 13, [string]$Map = 'Yard')
. "$PSScriptRoot\Run.ps1"
$runs = [ordered]@{ speed = "-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotRound=$Round -ScrapBotMap=$Map -ScrapBotStop=25 -csvCaptureFrames=1300" }
$j = @(Start-Copies $runs 8041)[0]
if (-not (Wait-Copy $j 150)) { 'TIMED OUT'; exit 1 }
Get-Content $j.Log | Select-String 'BOT ROUND' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
python "$PSScriptRoot\csv_top.py"
