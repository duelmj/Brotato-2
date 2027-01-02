# Runs every check and prints a short report. Build first.
#   tour  real graphics: clicks through every menu, then visits rounds 1, 5, 9, 13, 17 and 20 and takes screenshots. After round 1 it uses the hardest difficulty
#   quick  only with -Only: the tour up to the end of the first shop, for a fast look at a screen
#   helltour, nuketour  the same tour on the two other maps
#   play  a normal run from round 1, no graphics
#   screens  opens every card and the longest screens, and measures whether all text fits
#   lose  stands still, no graphics
#   boss  goes into round 20 unarmed and outlasts the clock
#   ten   survives round 10, chooses a special and plays on
#   endless wins round 20 with help, then plays on until it dies
#   never plays the Never Ending mode until it dies
#   hell, nuke  a normal run on Hellforge and one on Reactor Nine
#   watch lets the in-game bot play three rounds and checks pausing, speed and records
#   bites every enemy that bites has to warn, hit whoever stands still and miss whoever steps aside
#   rules staged fights for single rules: turrets, repair turrets, data centers, bolts that fly to you, the shockwaves of every boss
#   logic checks the shop, health, tier and character rules
param([string]$Only = '')  # one or more names, such as -Only "tour,logic"
. "$PSScriptRoot\Run.ps1"
$runs = [ordered]@{
	tour  = '-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotTour -ScrapBotSpeed=4 -ExecCmds="DisableAllScreenMessages"'
	quick = '-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotTour -ScrapBotQuick -ScrapBotSpeed=4 -ExecCmds="DisableAllScreenMessages"'
	helltour = '-game -RenderOffscreen -windowed -ResX=1600 -ResY=900 -ScrapBot -ScrapBotTour -ScrapBotSpeed=4 -ScrapBotMap=Hellforge -ExecCmds="DisableAllScreenMessages"'
	nuketour = '-game -RenderOffscreen -windowed -ResX=1600 -ResY=900 -ScrapBot -ScrapBotTour -ScrapBotSpeed=4 -ScrapBotMap=Reactor -ExecCmds="DisableAllScreenMessages"'
	play  = "$headless -ScrapBot"
	top   = "$headless -ScrapBot -ScrapBotView=top"
	screens = '-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ScrapBot -ScrapBotScreens -ScrapLatest=99.0 -ExecCmds="DisableAllScreenMessages"'
	lose  = "$headless -ScrapBot -ScrapBotDie"
	boss  = "$headless -ScrapBot -ScrapBotRound=20 -ScrapBotSurvive"
	ten   = "$headless -ScrapBot -ScrapBotRound=10 -ScrapBotSurvive"
	endless = "$headless -ScrapBot -ScrapBotRound=20 -ScrapBotEndless"
	never = "$headless -ScrapBot -ScrapBotNever"
	hell  = "$headless -ScrapBot -ScrapBotMap=Hellforge"
	nuke  = "$headless -ScrapBot -ScrapBotMap=Reactor -ScrapBotView=top"
	watch = "$headless -ScrapBot -ScrapBotWatch"
	bites = "$headless -ScrapBot -ScrapBotBites"
	rules = "$headless -ScrapBot -ScrapBotRules"
	logic = '-nullrhi -ExecCmds="Automation RunTests Scrapheart; Quit"'
}
if (-not $Only) { $runs.Remove('quick') }
if ($Only) { foreach ($n in @($runs.Keys)) { if ($Only.Split(',') -notcontains $n) { $runs.Remove($n) } } }
# The tour checks that settings start from their normal values.
Get-ChildItem "$root\Saved\SaveGames\ScrapheartBot*.sav" -ErrorAction SilentlyContinue | Remove-Item
Get-ChildItem "$root\Saved\PlayLogBot\*.jsonl" -ErrorAction SilentlyContinue | Remove-Item
$jobs = @(Start-Copies $runs 8011)
$bad = 0
foreach ($j in $jobs) {
	if (-not (Wait-Copy $j 420)) { "[$($j.Name)] TIMED OUT"; $bad++ }
	"=== $($j.Name)"
	$text = Get-Content $j.Log
	$lines = $text | Select-String 'BOT (PASS|FAIL|RESULT|note|ended|ROUND)|Test Completed|TEST COMPLETE' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' -replace 'LogScrap: Display: ', '' }
	$lines | Group-Object | ForEach-Object { if ($_.Count -gt 1) { "$($_.Name)  (x$($_.Count))" } else { $_.Name } }
	# Anything the engine calls an error counts, even when every check passed.
	$errors = $text | Select-String 'BOT FAIL|Result=\{Fail|Fatal error|Ensure condition|: Error: '
	if ($errors) { $bad += @($errors).Count; $errors | Select-Object -First 8 | ForEach-Object { "ERROR  $($_.Line)" } }
	if (-not ($text | Select-String 'BOT RESULT|TEST COMPLETE. EXIT CODE: 0')) { $bad++; "ERROR  $($j.Name) never finished" }
}
# Every play log a bot left behind has to be readable and add up.
if (Test-Path "$root\Saved\PlayLogBot\*.jsonl") { "=== play logs"; python "$root\Tools\PlayLog.py" --bots --check; if ($LASTEXITCODE) { $bad++ } }
if ($bad) { "`nFAILED: $bad problem(s)"; exit 1 } else { "`nALL CHECKS PASSED"; exit 0 }
