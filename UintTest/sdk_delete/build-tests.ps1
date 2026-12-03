$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$lines = & $env:ComSpec /c 'call "C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64 8.1 >nul && set'
foreach ($line in $lines) {
    $index = $line.IndexOf('=')
    if ($index -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0,$index),$line.Substring($index+1),'Process') }
}
$env:INCLUDE = $env:INCLUDE -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:LIB = $env:LIB -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:PATH = 'C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;C:\Program Files (x86)\Windows Kits\8.1\bin\x64;' + $env:PATH
$drive = $null
foreach ($letter in @('R','S','T','U','V','W','X','Y','Z')) {
    if (!(Test-Path "${letter}:\")) { $drive = "${letter}:"; break }
}
if (!$drive) { throw 'No free drive' }
& subst.exe $drive $root
if ($LASTEXITCODE -ne 0) { throw 'SUBST failed' }
try {
    $build = "$drive\UintTest\sdk_delete\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $encoding = [Text.Encoding]::GetEncoding(936)
    $source = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn2d3dPixBaseWidget.cpp'), $encoding)
    $start = $source.IndexOf('bool hn2d3dPixBaseWidget::handleSdkDeleteMousePress(')
    $end = $source.IndexOf("`n}", $start) + 2
    if ($start -lt 0 -or $end -le $start) { throw 'Missing production delete handler' }
    [IO.File]::WriteAllText((Join-Path $build 'production-delete.inc'), $source.Substring($start, $end - $start), [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../sdk_delete.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 20; throw 'nmake failed' }
        $env:PATH = "C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;$root\3rd\opencv3.2.0\bin;$root\bin\Release-x64;" + $env:PATH
        & .\release\hnSdkDeleteTests.exe -platform offscreen
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
