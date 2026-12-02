param([switch]$Tests, [switch]$IfNeeded, [switch]$Preview)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$relativeBuildDir = if ($Preview) { 'build\native-preview' } else { 'build\native' }
$buildDir = Join-Path $projectRoot $relativeBuildDir
New-Item -ItemType Directory -Force $buildDir | Out-Null
if ($IfNeeded -and !$Tests -and (Test-Path (Join-Path $buildDir 'AAAnimalStudio.exe'))) {
    $binaryTime = (Get-Item (Join-Path $buildDir 'AAAnimalStudio.exe')).LastWriteTimeUtc
    $inputs = Get-ChildItem -LiteralPath $PSScriptRoot, (Join-Path $projectRoot 'vendor\cgltf'), (Join-Path $projectRoot 'vendor\cjson') -Recurse -File
    if (!($inputs | Where-Object { $_.LastWriteTimeUtc -gt $binaryTime })) { exit 0 }
}
$locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $locator)) { throw 'Visual Studio C++ Build Tools is required (Desktop development with C++ workload).' }
$installation = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$installation) { throw 'Install the Visual Studio Desktop development with C++ workload. The program itself is compiled as C17.' }
$environmentScript = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
$batchPath = Join-Path $buildDir 'compile.cmd'
$batch = @'
@echo off
chcp 65001 >nul
call "__VCVARS__" >nul
if errorlevel 1 exit /b 1
cd /d "__ROOT__"
cl /nologo /TC /std:c17 /utf-8 /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /c native\platform.c native\image.c native\mesh.c native\simplify.c native\style.c native\references.c native\pipeline.c vendor\cjson\cJSON.c /Fo"build\native\\"
if errorlevel 1 exit /b 1
cl /nologo /std:c17 /utf-8 /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE native\app.c native\viewer.c build\native\platform.obj build\native\image.obj build\native\mesh.obj build\native\simplify.obj build\native\references.obj build\native\pipeline.obj build\native\cJSON.obj /Fo"build\native\\" /Fe"build\native\AAAnimalStudio.exe" /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:native\app.manifest user32.lib gdi32.lib comdlg32.lib comctl32.lib shell32.lib shlwapi.lib ole32.lib windowscodecs.lib uuid.lib opengl32.lib glu32.lib winhttp.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c17 /utf-8 /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE native\cli.c build\native\platform.obj build\native\image.obj build\native\mesh.obj build\native\simplify.obj build\native\references.obj build\native\pipeline.obj build\native\cJSON.obj /Fo"build\native\\" /Fe"build\native\fauna-cli.exe" /link user32.lib shell32.lib shlwapi.lib ole32.lib windowscodecs.lib uuid.lib winhttp.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c17 /utf-8 /O2 /W4 /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE native\tests.c build\native\platform.obj build\native\image.obj build\native\mesh.obj build\native\simplify.obj build\native\references.obj build\native\pipeline.obj build\native\cJSON.obj /Fo"build\native\\" /Fe"build\native\native-tests.exe" /link user32.lib shell32.lib shlwapi.lib ole32.lib windowscodecs.lib uuid.lib winhttp.lib bcrypt.lib
exit /b %errorlevel%
'@
$batch = $batch.Replace('__VCVARS__', $environmentScript).Replace('__ROOT__', $projectRoot)
$batch = $batch.Replace('native\style.c', 'native\style.c native\export.c native\shape.c native\body.c native\detail.c native\observed.c native\gbif.c native\volume.c native\form.c')
$batch = $batch.Replace('build\native\simplify.obj', 'build\native\simplify.obj build\native\style.obj build\native\export.obj build\native\shape.obj build\native\body.obj build\native\detail.obj build\native\observed.obj build\native\gbif.obj build\native\volume.obj build\native\form.obj')
$batch = $batch.Replace('build\native', $relativeBuildDir)
$batch = $batch -replace "`r?`n", "`r`n"
# The batch sets code page 65001 before reading paths containing Korean characters.
[IO.File]::WriteAllText($batchPath, $batch, (New-Object Text.UTF8Encoding $false))
& $env:ComSpec /d /c $batchPath
if ($LASTEXITCODE -ne 0) { throw "C build failed: $LASTEXITCODE" }
if ($Tests) {
    Push-Location $buildDir
    try { & '.\native-tests.exe'; if ($LASTEXITCODE -ne 0) { throw 'Native tests failed.' } }
    finally { Pop-Location }
}
Write-Host "C17 build complete: $buildDir\AAAnimalStudio.exe"
