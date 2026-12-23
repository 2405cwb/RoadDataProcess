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
    $build = "$drive\UintTest\little_frame_move\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $encoding = [Text.Encoding]::GetEncoding(936)
    $browse = [IO.File]::ReadAllText((Join-Path $root 'hnContinuousBrowsePix/hnBrowsePixWidget.cpp'), $encoding)
    $two = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn2dPixWidget.cpp'), $encoding)
    $code = ''
    $browseMethods = @('QPoint hnBrowsePixWidget::singleImagePointToBigImagePoint(', 'QPoint hnBrowsePixWidget::bigImagePointToSingleImagePoint(', 'int hnBrowsePixWidget::getFrameIdxFromImagePoint(')
    $twoMethods = @('bool hn2dPixWidget::resolve2dDiseaseImageNameByMile(', 'bool hn2dPixWidget::translateLittleFramePoint(', 'bool hn2dPixWidget::moveSdkLittleFrameDisease(', 'bool hn2dPixWidget::sdkLittleFrameCellSceneRect(', 'int hn2dPixWidget::sdkLittleFrameHitIndex(', 'QPainterPath hn2dPixWidget::sdkDiseaseScenePath(', 'vector<hn2dRectI> hn2dPixWidget::generateLittleFrameHn2dRectVector(', 'bool hn2dPixWidget::makeLittleFrameHn2dRect(')
    foreach ($method in $browseMethods + $twoMethods) {
        $source = $two
        if ($browseMethods -contains $method) { $source = $browse }
        $start = $source.IndexOf($method)
        if ($start -lt 0) { throw "Missing method $method" }
        $end = $source.IndexOf("`n}", $start) + 2
        if ($end -le $start) { throw "Missing end $method" }
        $code += $source.Substring($start, $end - $start) + "`n"
    }
    [IO.File]::WriteAllText((Join-Path $build 'production-move.inc'), $code, [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../little_frame_move.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 25; throw 'nmake failed' }
        $env:PATH = "$root\bin\Release-x64;" + $env:PATH
        & .\release\hnLittleFrameMoveTests.exe
        if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
