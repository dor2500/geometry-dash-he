# Builds dist\ (the files a player copies next to GeometryDash.exe). -Dev adds the scripted test driver.
param([switch]$Dev)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$obj = Join-Path $root 'build'; New-Item -ItemType Directory -Force $obj | Out-Null
$def = if ($Dev) { '/DGDHE_DEV' } else { '' }
$mh = Get-ChildItem "$root\third_party\minhook\src" -Recurse -Include hook.c, buffer.c, trampoline.c, hde32.c | ForEach-Object { '"' + $_.FullName + '"' }
$src = Get-ChildItem "$root\src\*.cpp" | ForEach-Object { '"' + $_.FullName + '"' }
$cmd = "@call `"$vs\VC\Auxiliary\Build\vcvars32.bat`" >nul`r`n@cd /d `"$obj`"`r`n@cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /W2 $def /LD $src $mh /Fe:XINPUT9_1_0.dll /link /DEF:`"$root\src\xinput.def`" user32.lib runtimeobject.lib oleaut32.lib ole32.lib`r`n"
Set-Content "$obj\b.cmd" $cmd -Encoding ascii
& cmd /c "$obj\b.cmd"; if ($LASTEXITCODE) { throw 'compile failed' }
$dist = Join-Path $root 'dist'; if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory $dist | Out-Null
Copy-Item "$obj\XINPUT9_1_0.dll" $dist
Copy-Item "$root\mod\*" $dist -Recurse
"built $dist"
