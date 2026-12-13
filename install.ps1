# Copies the mod next to GeometryDash.exe. Only adds files; nothing that belongs to the game is changed.
# usage: .\install.ps1 -Game "C:\path\to\Geometry Dash"     or   .\install.ps1 -Game ... -Uninstall
param([Parameter(Mandatory)][string]$Game, [switch]$Uninstall)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath (Join-Path $Game 'GeometryDash.exe'))) { throw "GeometryDash.exe was not found in $Game" }
$dll = Join-Path $Game 'XINPUT9_1_0.dll'; $mine = Test-Path -LiteralPath (Join-Path $Game 'gdhe')
if ($Uninstall) {
    if (-not $mine) { 'The mod is not installed here.'; return }
    Remove-Item -LiteralPath $dll -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath (Join-Path $Game 'gdhe'), (Join-Path $Game 'Resources\gdhe') -Recurse -Force -ErrorAction SilentlyContinue
    'Removed.'; return
}
if ((Test-Path -LiteralPath $dll) -and -not $mine) { throw 'XINPUT9_1_0.dll already exists (Geode uses the same name). Remove it first.' }
$src = Join-Path $PSScriptRoot 'dist'; if (-not (Test-Path $src)) { $src = $PSScriptRoot }
foreach ($f in 'XINPUT9_1_0.dll', 'gdhe', 'Resources') { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $Game -Recurse -Force }
"Installed to $Game"
