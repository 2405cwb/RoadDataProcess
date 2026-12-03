param([string]$SourceDatabase)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$lines = & $env:ComSpec /c 'call "C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64 8.1 >nul && set'
foreach ($line in $lines) {
    $index = $line.IndexOf('=')
    if ($index -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0,$index),$line.Substring($index+1),'Process') }
}
$env:INCLUDE = $env:INCLUDE -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:LIB = $env:LIB -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:PATH = 'C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;' + $env:PATH
$drive = $null
foreach ($letter in @('R','S','T','U','V','W','X','Y','Z')) {
    if (!(Test-Path "${letter}:\")) { $drive = "${letter}:"; break }
}
if (!$drive) { throw 'No free drive' }
& subst.exe $drive $root
if ($LASTEXITCODE -ne 0) { throw 'SUBST failed' }
try {
    $build = "$drive\UintTest\line_camera_import\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null

    Push-Location $build
    try {
        & qmake.exe '../line_camera_import.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 25; throw 'nmake failed' }
        $env:PATH = "$root\bin\Release-x64;" + $env:PATH
        $env:QT_PLUGIN_PATH = "C:\Qt\Qt5.8.0\5.8\msvc2015_64\plugins"
        $testArgs = @()
        if ($SourceDatabase) { $testArgs += $SourceDatabase }
        & .\release\hnLineCameraImportTests.exe @testArgs
        if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
