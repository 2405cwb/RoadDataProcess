param([Parameter(Mandatory=$true)][string]$Database, [string]$Screenshot = '', [string]$CurrentDatabase = '')
$Database = (Resolve-Path -LiteralPath $Database).Path
if ($CurrentDatabase) { $CurrentDatabase = (Resolve-Path -LiteralPath $CurrentDatabase).Path }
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
$env:QT_QPA_PLATFORM_PLUGIN_PATH = 'C:\Qt\Qt5.8.0\5.8\msvc2015_64\plugins\platforms'
$env:QT_QPA_PLATFORM = 'windows'
$drive = $null
foreach ($letter in @('R','S','T','U','V','W','X','Y','Z')) {
    if (!(Test-Path "${letter}:\")) { $drive = "${letter}:"; break }
}
if (!$drive) { throw 'No free drive' }
& subst.exe $drive $root
if ($LASTEXITCODE -ne 0) { throw 'SUBST failed' }
try {
    $build = "$drive\UintTest\disease_seam_repair\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $source = [IO.File]::ReadAllText((Join-Path $root 'hnRoadDataProcess/hnRoadDataProcess.cpp'))
    $from = $source.IndexOf('void hnRoadDataProcess::repairImportedDiseaseSeams()')
    $end = $source.IndexOf('void hnRoadDataProcess::openProjectSlot()', $from)
    if ($from -lt 0 -or $end -le $from) { throw 'Missing batch repair entry point' }
    [IO.File]::WriteAllText((Join-Path $build 'production-batch.inc'), $source.Substring($from,$end-$from), [Text.UTF8Encoding]::new($true))
    $scoring = [Text.Encoding]::GetEncoding(936).GetString([IO.File]::ReadAllBytes((Join-Path $root 'hnRoadDataProcess/hnOutExcelMileManage.cpp')))
    $first = $scoring.IndexOf('bool hnOutExcelMileManage::appendRutDiseases(')
    $last = $scoring.IndexOf('void hnOutExcelMileManage::handelPbiValues(', $first)
    if ($first -lt 0 -or $last -le $first) { throw 'Missing rut calculation entry point' }
    [IO.File]::WriteAllText((Join-Path $build 'production-rut.inc'), $scoring.Substring($first,$last-$first), [Text.UTF8Encoding]::new($true))
    $listSource = [Text.Encoding]::GetEncoding(936).GetString([IO.File]::ReadAllBytes((Join-Path $root 'hnRoadDataProcess/hnDiseaseListWidget.cpp')))
    $first = $listSource.IndexOf('class hnDiseaseAreaDelegate :')
    $last = $listSource.IndexOf('hnDiseaseListWidget::hnDiseaseListWidget(', $first)
    if ($first -lt 0 -or $last -le $first) { throw 'Missing area display delegate' }
    [IO.File]::WriteAllText((Join-Path $build 'production-area-display.inc'), $listSource.Substring($first,$last-$first), [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../disease_seam_repair.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 25; throw 'nmake failed' }
        $env:PATH = "$root\bin\Release-x64;" + $env:PATH
        $testArgs = @($Database)
        if ($Screenshot -or $CurrentDatabase) {
            if ($Screenshot) { $testArgs += $Screenshot } else { $testArgs += '-' }
        }
        if ($CurrentDatabase) { $testArgs += $CurrentDatabase }
        & .\release\hnDiseaseSeamRepairTests.exe @testArgs
        if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
