# Builds the playable release: the game files from the two original disc images plus our ddraw.dll, launcher,
# settings and readme.
# Usage: powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 [-EnIso path\to\A_Bugs_Life.iso] [-ItIso path\to\BUGS_PC.iso]
# Writes dist\A Bug's Life\ and dist\ABugsLife-Revived.zip. Needs Python 3, 7-Zip and Visual Studio 2022 (C++).
param([string]$EnIso = "", [string]$ItIso = "")
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$game = Join-Path $dist "A Bug's Life"
$zip = Join-Path $dist "ABugsLife-Revived.zip"
$sevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
if (-not (Test-Path $sevenZip)) { throw "7-Zip not found: $sevenZip" }

& (Join-Path $root "build.bat")
if ($LASTEXITCODE) { throw "build failed" }

Remove-Item $dist -Recurse -Force -ErrorAction SilentlyContinue
$isoArgs = @()
if ($EnIso) { $isoArgs += "--en", $EnIso }
if ($ItIso) { $isoArgs += "--it", $ItIso }
python (Join-Path $root "tools\build.py") @isoArgs --out $game
if ($LASTEXITCODE) { throw "tools\build.py failed" }

Copy-Item (Join-Path $root "wrapper\build\ddraw\Release\ddraw.dll") $game
Copy-Item (Join-Path $root "wrapper\build\launcher\Release\BugsLife.exe") $game
Copy-Item (Join-Path $root "wrapper\bugslife.ini") $game
Copy-Item (Join-Path $root "docs\README-Revived.txt") $game

& $sevenZip a -tzip -mx=7 $zip $game | Out-Null
if ($LASTEXITCODE) { throw "zip failed" }
Write-Output "$zip ($([math]::Round((Get-Item $zip).Length / 1MB)) MB)"
