# Plays many whole runs without graphics and sums up how hard each round is. Build first.
#   -Runs      runs per copy of the game, one character after another
#   -Copies    copies running at once
#   -Seconds   stop here and report whatever has finished
param([int]$Runs = 4, [int]$Copies = 4, [int]$Seconds = 75, [string]$Extra = '')
. "$PSScriptRoot\Run.ps1"
$names = 'Pip','Bulwark','Zipper','Tallow','Hoarder','Fuse','LoneGear','Magpie','Octave','Knuckles','Tinker','Gambit','Matchbox','Cooper','Acres','Sardine','Leo','Carter','Sievert','Chungus','Soldier'
$list = [ordered]@{}
for ($i = 0; $i -lt $Copies; $i++) {
	$who = $names[[int][math]::Floor($i * $names.Count / $Copies)]
	$list["balance$i"] = "$headless $Extra -ScrapBot -ScrapBotRuns=$Runs -ScrapBotCharacter=$who"
}
$jobs = @(Start-Copies $list 8021)
$text = foreach ($j in $jobs) { $null = Wait-Copy $j $Seconds; Get-Content $j.Log }
$rounds = @{}; $finals = @()
foreach ($line in $text) {
	if ($line -match 'BOT ROUND (\d+): (\d+) s, lowest HP (-?\d+)%, took (\d+) of (\d+), killed (\d+), earned (\d+), dealt (\d+), peak (\d+)') {
		$n = [int]$matches[1]
		if (-not $rounds[$n]) { $rounds[$n] = @() }
		$rounds[$n] += [pscustomobject]@{ Time=[int]$matches[2]; Low=[int]$matches[3]; Took=100*[int]$matches[4]/[math]::Max(1,[int]$matches[5]); HP=[int]$matches[5]; Kills=[int]$matches[6]; Earned=[int]$matches[7]; Peak=[int]$matches[9] }
	}
	elseif ($line -match 'BOT FINAL character=(\w+) round=(\d+) won=(\d)') { $finals += [pscustomobject]@{ Who=$matches[1]; Round=[int]$matches[2]; Won=[int]$matches[3] } }
}
'round  runs  deaths  time  hurt%  maxHP  kills  bolts  peak'
foreach ($n in $rounds.Keys | Sort-Object) {
	$r = $rounds[$n]
	$avg = { param($p) ($r | Measure-Object $p -Average).Average }
	'{0,5} {1,5} {2,7} {3,5:0} {4,6:0} {5,6:0} {6,6:0} {7,6:0} {8,5:0}' -f $n, $r.Count, @($finals | Where-Object { $_.Round -eq $n -and -not $_.Won }).Count, (& $avg Time), (& $avg Took), (& $avg HP), (& $avg Kills), (& $avg Earned), (& $avg Peak)
}
"finished runs: $($finals.Count), won: $(@($finals | Where-Object Won).Count)"
$finals | Group-Object Who | ForEach-Object { '  {0,-9} {1}' -f $_.Name, (($_.Group | ForEach-Object { if ($_.Won) { 'WON' } else { $_.Round } }) -join ' ') }
$bad = $text | Select-String 'BOT FAIL|Fatal error|Ensure condition|: Error: ' | Select-Object -First 5
if ($bad) { 'PROBLEMS:'; $bad.Line }
