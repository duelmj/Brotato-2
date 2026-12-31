# Measures frame time for 25 seconds of a round, with nothing else running.  Tools\Speed.ps1 -Round 13 -Map Hellforge
param([int]$Round = 13, [string]$Map = 'Yard', [string]$Try = '', [int]$Speed = 1)  # -Try "r.Shadow.MaxResolution 1024, r.ScreenPercentage 50" tests engine settings
. "$PSScriptRoot\Run.ps1"
$runs = [ordered]@{ speed = "-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotRound=$Round -ScrapBotMap=$Map -ScrapBotStop=25 -ScrapBotGameSpeed=$Speed -csvCaptureFrames=1300 -ExecCmds=`"$Try`"" }
$j = @(Start-Copies $runs 8041)[0]
if (-not (Wait-Copy $j 150)) { 'TIMED OUT'; exit 1 }
Get-Content $j.Log | Select-String 'BOT ROUND' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
python "$PSScriptRoot\csv_top.py"
