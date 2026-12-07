param([Parameter(Mandatory)][string]$ProjectCopy)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$bin = Join-Path $root 'bin/Release-x64'
$build = Join-Path $root '_codex_build_verify/street-detail-report'
$qt = 'C:/Qt/Qt5.8.0/5.8/msvc2015_64'
$env:PATH = "$bin;$qt/bin;$env:PATH"
$env:QT_PLUGIN_PATH = "$qt/plugins"
$lines = & $env:ComSpec /c 'call "C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64 8.1 >nul && set'
foreach ($line in $lines) {
    $index = $line.IndexOf('=')
    if ($index -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0,$index),$line.Substring($index+1),'Process') }
}
$env:INCLUDE = $env:INCLUDE -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
$env:LIB = $env:LIB -replace '(?i)\\10\.0\.\d+\.\d+\\ucrt', '\10.0.10240.0\ucrt'
New-Item -ItemType Directory -Path $build -Force | Out-Null
if (!(Test-Path "$build/RoadParamDB")) { Copy-Item -LiteralPath "$bin/RoadParamDB" -Destination $build -Recurse }
$exe = "$build/hnStreetDetailReportTests.exe"
$object = "$root/hnRoadDataProcess/x64/Release/hnStreetDiseaseImageExporter.obj"
& cl.exe /nologo /MD /EHsc /DQT_NO_DEBUG /DWIN32 "/I$qt/include" "/I$qt/include/QtCore" "/I$qt/include/QtWidgets" "/I$qt/include/QtGui" "/I$root/hnQtCommon" "/I$root/3rd/SQLite/include" "/I$root/QXlsx/header" "/I$root/hnConfigService" "/Fo$build/" "/Fe$exe" "$PSScriptRoot/hnStreetDetailReportTests.cpp" $object /link "/LIBPATH:$bin" "/LIBPATH:$qt/lib" hnApplication.lib hnProject.lib hnDataTable.lib hnConfigService.lib hnQtCommon.lib hnCommon.lib QXlsx.lib Qt5Core.lib Qt5Gui.lib Qt5Widgets.lib
if ($LASTEXITCODE -ne 0) { throw 'Integration test build failed.' }
& $exe $ProjectCopy -platform windows
if ($LASTEXITCODE -ne 0) { throw "Integration test failed: $LASTEXITCODE" }
