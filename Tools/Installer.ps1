param([string]$Source = "Dist\Windows")
# Makes Dist\Rise-of-the-Clankers-Setup.exe from a packaged game. Run Tools\Package.ps1 first.
$root = Split-Path $PSScriptRoot
$inno = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $inno) { 'FAILED: Inno Setup 6 is not installed'; exit 1 }
$version = (Select-String "$root\Config\DefaultGame.ini" -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$runtime = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\AppLocalDependencies\Win64\x64\Microsoft.VC.CRT"
& $inno /Qp "/DVersion=$version" "/DSource=$Source" "/DRuntime=$runtime" "$root\Installer\Setup.iss"
if ($LASTEXITCODE) { 'FAILED'; exit 1 }
"Version $version, $([math]::Round((Get-Item "$root\Dist\Rise-of-the-Clankers-Setup.exe").Length / 1MB)) MB"
