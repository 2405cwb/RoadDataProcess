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
    $build = "$drive\UintTest\disease_coordinate_audit\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $encoding = [Text.Encoding]::GetEncoding(936)
    $browse = [IO.File]::ReadAllText((Join-Path $root 'hnContinuousBrowsePix/hnBrowsePixWidget.cpp'), $encoding)
    $base = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn2d3dPixBaseWidget.cpp'), $encoding)
    $methods = @('QPoint hnBrowsePixWidget::singleImagePointToBigImagePoint(', 'QPoint hnBrowsePixWidget::bigImagePointToSingleImagePoint(', 'int hnBrowsePixWidget::getFrameIdxFromImagePoint(', 'qreal hnBrowsePixWidget::getMod(')
    $code = ''
    foreach ($method in $methods) {
        $start = $browse.IndexOf($method)
        $end = $browse.IndexOf("`n}", $start) + 2
        if ($start -lt 0 -or $end -le $start) { throw "Missing method $method" }
        $code += $browse.Substring($start,$end-$start) + "`n"
    }
    [IO.File]::WriteAllText((Join-Path $build 'production-browse.inc'), $code, [Text.UTF8Encoding]::new($true))
    $start = $base.IndexOf('double hn2d3dPixBaseWidget::calculateLineDiseaseCenterMile(')
    $end = $base.IndexOf('void hn2d3dPixBaseWidget::addLineDisease(', $start)
    $code = $base.Substring($start,$end-$start)
    $start = $base.IndexOf('double hn2d3dPixBaseWidget::sdkDiseasePointToEncoderMile(')
    $end = $base.IndexOf('double hn2d3dPixBaseWidget::sdkAnchorToEncoderMile(', $start)
    $code += $base.Substring($start,$end-$start)
    $start = $base.IndexOf('double hn2d3dPixBaseWidget::caculateLineDiseaseLenth(')
    $end = $base.IndexOf('void hn2d3dPixBaseWidget::autoCorrectXIn3dView(', $start)
    $code += $base.Substring($start,$end-$start)
    [IO.File]::WriteAllText((Join-Path $build 'production-line.inc'), $code, [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../disease_coordinate_audit.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 25; throw 'nmake failed' }
        $env:PATH = "$root\bin\Release-x64;" + $env:PATH
        & .\release\hnDiseaseCoordinateAuditTests.exe
        if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
