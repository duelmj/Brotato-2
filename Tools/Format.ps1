# Gives all C++ one layout. Run it after changing code; it never changes what the code does.
#   Tools\Format.ps1           everything except headers
# Menus go through wrap_menus.py, the rest through clang-format with the rules in .clang-format.
$root = Split-Path $PSScriptRoot
$source = "$root\Source\Scrapheart"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$format = & $vswhere -latest -find 'VC\Tools\Llvm\bin\clang-format.exe' | Select-Object -First 1
if (-not $format) { 'clang-format is missing. It comes with Visual Studio: add "C++ Clang tools for Windows" in the installer.'; exit 1 }
$menus = Get-ChildItem "$source\UI" -Filter '*.cpp' | Where-Object { $_.Name -match '^(SScrapRoot|ScrapWidgets)' }
$others = Get-ChildItem $source -Recurse -Filter '*.cpp' | Where-Object { $menus.FullName -notcontains $_.FullName }
& $format -i "--style=file:$root\.clang-format" $others.FullName
python "$PSScriptRoot\wrap_menus.py" $menus.FullName
if ($LASTEXITCODE) { exit 1 }
"Formatted $($others.Count) files with clang-format and $($menus.Count) menu files."
