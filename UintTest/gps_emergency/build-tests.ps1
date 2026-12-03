param([string]$SourceProject = '', [string]$CumulativeProject = '', [string]$RoundsProject = '', [string]$Screenshot = '', [string]$BatchRoot = '', [string]$BatchOutput = '')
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
    $build = "$drive\UintTest\gps_emergency\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    $source = [IO.File]::ReadAllText((Join-Path $root 'hnRoadDataProcess/hnRoadDataProcess.cpp'), [Text.Encoding]::UTF8)
    $code = ''
    foreach ($method in @('hnGpsMatchResult hnRoadDataProcess::MappingGPS2Mile(', 'bool hnRoadDataProcess::GetRoadGPSTime2Dmi(', 'bool hnRoadDataProcess::GetGPSMileMapping(')) {
        $start = $source.IndexOf($method)
        $end = $source.IndexOf("`n}", $start) + 2
        if ($start -lt 0 -or $end -le $start) { throw "Missing production method $method" }
        $code += $source.Substring($start, $end - $start) + "`n"
    }
    [IO.File]::WriteAllText((Join-Path $build 'production-gps.inc'), $code, [Text.UTF8Encoding]::new($true))
    $dialog = [IO.File]::ReadAllText((Join-Path $root 'hnRoadDataProcess/hnGpsMatchingDialog.cpp'), [Text.Encoding]::UTF8)
    $begin = $dialog.IndexOf('bool hnGpsMatchContext::report')
    $end = $dialog.IndexOf('hnGpsMatchingDialog::hnGpsMatchingDialog(', $begin)
    [IO.File]::WriteAllText((Join-Path $build 'production-backup.inc'), $dialog.Substring($begin,$end-$begin), [Text.UTF8Encoding]::new($true))
    [IO.File]::WriteAllText((Join-Path $build 'production-dialog.inc'), $dialog.Substring($end), [Text.UTF8Encoding]::new($true))
    Push-Location $build
    try {
        & qmake.exe '../gps_emergency.pro'
        if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
        & nmake.exe /NOLOGO > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 25; throw 'nmake failed' }
        $env:PATH = "C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;$root\3rd\opencv3.2.0\bin;$root\bin\Release-x64;" + $env:PATH
        if ($BatchRoot) { & .\release\hnGpsEmergencyTests.exe '--batch' $BatchRoot $BatchOutput }
        elseif ($RoundsProject) { & .\release\hnGpsEmergencyTests.exe '--rounds' $RoundsProject $Screenshot }
        elseif ($env:HN_GPS_MATCHED_RANGE_PROJECT) { & .\release\hnGpsEmergencyTests.exe '--matched-range' $env:HN_GPS_MATCHED_RANGE_PROJECT }
        elseif ($CumulativeProject) { & .\release\hnGpsEmergencyTests.exe '--cumulative' $CumulativeProject }
        elseif ($SourceProject) { & .\release\hnGpsEmergencyTests.exe $SourceProject }
        else { & .\release\hnGpsEmergencyTests.exe }
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
