# Builds dist\ and release\geometry-dash-he-setup.exe. -Dev adds the scripted test driver. -FullGame packages a full game+mod setup.exe.
param([switch]$Dev, [string]$FullGame = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$obj = Join-Path $root 'build'; New-Item -ItemType Directory -Force $obj | Out-Null
$def = if ($Dev) { '/DGDHE_DEV' } else { '' }
$mh = Get-ChildItem "$root\third_party\minhook\src" -Recurse -Include hook.c, buffer.c, trampoline.c, hde32.c | ForEach-Object { '"' + $_.FullName + '"' }
$src = Get-ChildItem "$root\src\*.cpp" | Where-Object { $_.Name -ne 'setup.cpp' } | ForEach-Object { '"' + $_.FullName + '"' }
$cmd = "@call `"$vs\VC\Auxiliary\Build\vcvars32.bat`" >nul`r`n@cd /d `"$obj`"`r`n@cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /W2 $def /LD $src $mh /Fe:XINPUT9_1_0.dll /link /DEF:`"$root\src\xinput.def`" user32.lib runtimeobject.lib oleaut32.lib ole32.lib`r`n"
Set-Content "$obj\b.cmd" $cmd -Encoding ascii
& cmd /c "$obj\b.cmd"; if ($LASTEXITCODE) { throw 'compile failed' }
$dist = Join-Path $root 'dist'; if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory $dist | Out-Null
Copy-Item "$obj\XINPUT9_1_0.dll" $dist
Copy-Item "$root\mod\*" $dist -Recurse

$rel = Join-Path $root 'release'; New-Item -ItemType Directory -Force $rel | Out-Null
$packSrc = $dist
$setupOut = Join-Path $rel 'geometry-dash-he-setup.exe'
$setupDef = ''
if ($FullGame) {
    if (-not (Test-Path -LiteralPath (Join-Path $FullGame 'GeometryDash.exe'))) { throw "GeometryDash.exe not found in $FullGame" }
    $packSrc = $FullGame
    $setupOut = Join-Path $rel 'geometry-dash-he-full-setup.exe'
    $setupDef = '/DGDHE_FULL_INSTALL'
}
$setupCmd = "@call `"$vs\VC\Auxiliary\Build\vcvars32.bat`" >nul`r`n" +
    "@cd /d `"$obj`"`r`n" +
    "@cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc `"$root\tools\pack.cpp`" /Fe:pack.exe /link cabinet.lib`r`n" +
    "@if errorlevel 1 exit /b 1`r`n" +
    "@pack.exe `"$packSrc`" `"$obj\payload.bin`"`r`n" +
    "@if errorlevel 1 exit /b 1`r`n" +
    "@rc /nologo /fo `"$obj\setup.res`" /i `"$obj`" /i `"$root\src`" `"$root\src\setup.rc`"`r`n" +
    "@if errorlevel 1 exit /b 1`r`n" +
    "@cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /W2 $setupDef `"$root\src\setup.cpp`" `"$obj\setup.res`" /Fe:`"$setupOut`" /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib advapi32.lib cabinet.lib`r`n"
Set-Content "$obj\s.cmd" $setupCmd -Encoding ascii
& cmd /c "$obj\s.cmd"; if ($LASTEXITCODE) { throw 'setup compile failed' }

"built $dist and $setupOut"
