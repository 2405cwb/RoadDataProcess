$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$lines = & $env:ComSpec /c 'call "C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64 8.1 >nul && set'
foreach ($line in $lines) {
    $index = $line.IndexOf('=')
    if ($index -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0,$index),$line.Substring($index+1),'Process') }
}
$env:INCLUDE = $env:INCLUDE -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:LIB = $env:LIB -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:PATH = 'C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;' + (Join-Path $root 'bin/Release-x64') + ';' + $env:PATH
$drive = $null
foreach ($letter in @('R','S','T','U','V','W','X','Y','Z')) {
    if (!(Test-Path "${letter}:\")) { $drive = "${letter}:"; break }
}
if (!$drive) { throw 'No free drive' }
& subst.exe $drive $root
if ($LASTEXITCODE -ne 0) { throw 'SUBST failed' }
try {
    $build = "$drive\UintTest\sequence_navigation\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $source = [IO.File]::ReadAllText((Join-Path $root 'hnRoadDataProcess/hnDiseaseListWidget.cpp'), [Text.Encoding]::GetEncoding(936))
    $start = $source.IndexOf('void hnDiseaseListWidget::publishPrefetchTargets()')
    $end = $source.IndexOf('void hnDiseaseListWidget::on_section_clicked(', $start)
    if ($start -lt 0 -or $end -le $start) { throw 'Production list method not found' }
    [IO.File]::WriteAllText((Join-Path $build 'production-list.inc'), $source.Substring($start, $end-$start), [Text.UTF8Encoding]::new($true))
    $navStart = $source.IndexOf('void hnDiseaseListWidget::scheduleListNavigation(')
    $navEnd = $source.IndexOf('void hnDiseaseListWidget::publishPrefetchTargets()', $navStart)
    if ($navStart -lt 0 -or $navEnd -le $navStart) { throw 'Production navigation method not found' }
    [IO.File]::WriteAllText((Join-Path $build 'production-navigation.inc'), $source.Substring($navStart, $navEnd-$navStart), [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../sequence_navigation.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 35; throw 'nmake failed' }
        $env:QT_QPA_PLATFORM = 'offscreen'
        $env:QT_QPA_FONTDIR = Join-Path $env:WINDIR 'Fonts'
        & .\release\SequenceNavigationTests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
