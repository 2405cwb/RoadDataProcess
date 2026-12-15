$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$source = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn3dPixWidget.cpp'), [Text.Encoding]::GetEncoding(936))
$start = $source.IndexOf('QPainterPath hn3dPixWidget::sdkDiseaseScenePath(')
$end = $source.IndexOf('int hn3dPixWidget::sdkLittleFrameHitIndex(', $start)
if ($start -lt 0 -or $end -le $start) { throw 'Production path method not found' }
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
    $build = "$drive\UintTest\disease_3d_browse\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $two = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn2dPixWidget.cpp'), [Text.Encoding]::GetEncoding(936))
    $twoStart = $two.IndexOf('bool hn2dPixWidget::mapSdkPointTo3d(')
    $twoEnd = $two.IndexOf('vector<hn3dRectI> hn2dPixWidget::generateLargeFrameHn3dRectVector(', $twoStart)
    $threeStart = $source.IndexOf('bool hn3dPixWidget::mapSdkPointTo2d(')
    $threeEnd = $source.IndexOf('vector<hn2dRectI> hn3dPixWidget::generateLargeFrameHn2dRectVector(', $threeStart)
    if ($twoStart -lt 0 -or $twoEnd -le $twoStart -or $threeStart -lt 0 -or $threeEnd -le $threeStart) { throw 'Production mapping methods not found' }
    $mapping = $two.Substring($twoStart, $twoEnd-$twoStart) + $source.Substring($threeStart, $threeEnd-$threeStart)
    $base = [IO.File]::ReadAllText((Join-Path $root 'hnApplication/hn2d3dPixBaseWidget.cpp'), [Text.Encoding]::GetEncoding(936))
    $baseStart = $base.IndexOf('double hn2d3dPixBaseWidget::sdkDiseasePointToEncoderMile(')
    $baseEnd = $base.IndexOf('double hn2d3dPixBaseWidget::sdkAnchorToEncoderMile(', $baseStart)
    if ($baseStart -lt 0 -or $baseEnd -le $baseStart) { throw 'Production disease mileage method not found' }
    $mapping += $base.Substring($baseStart, $baseEnd-$baseStart)
    $directionStart = $base.IndexOf('void hn2d3dPixBaseWidget::updateNewCellMileage(')
    $directionEnd = $base.IndexOf('void hn2d3dPixBaseWidget::loadSdkVerticalImageSequence(', $directionStart)
    $road = [IO.File]::ReadAllText((Join-Path $root 'hnProject/hn2DProject.cpp'), [Text.Encoding]::GetEncoding(936))
    $setterStart = $road.IndexOf('void hn2DProject::setIsVMirrored(')
    $setterEnd = $road.IndexOf('void hn2DProject::getPixEncoderMile(', $setterStart)
    $mapping += $base.Substring($directionStart, $directionEnd-$directionStart) + $road.Substring($setterStart, $setterEnd-$setterStart)
    [IO.File]::WriteAllText((Join-Path $build 'production-mapping.inc'), $mapping, [Text.UTF8Encoding]::new($true))
    [IO.File]::WriteAllText((Join-Path $build 'production-path.inc'), $source.Substring($start,$end-$start), (New-Object Text.UTF8Encoding($true)))
    $table = [IO.File]::ReadAllText((Join-Path $root 'hnDataTable/hnRoadDiseaseTable.cpp'), [Text.Encoding]::GetEncoding(936))
    $tableStart = $table.IndexOf('bool hnRoadDiseaseTable::saveMissing3dGeometry(')
    $tableEnd = $table.IndexOf('bool hnRoadDiseaseTable::updaetSingleDataInfo_Service(', $tableStart)
    if ($tableStart -lt 0 -or $tableEnd -le $tableStart) { throw 'Production persistence method not found' }
    [IO.File]::WriteAllText((Join-Path $build 'production-save.inc'), $table.Substring($tableStart,$tableEnd-$tableStart), (New-Object Text.UTF8Encoding($true)))
    Push-Location $build
    try {
        & qmake.exe '../disease_3d_browse.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 30; throw 'nmake failed' }
        & .\release\hn3dDiseaseBrowseTests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
