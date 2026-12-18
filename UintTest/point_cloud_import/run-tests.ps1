param([Parameter(Mandatory)][string]$ProjectCopy)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$bin = Join-Path $root 'bin/Release-x64'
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
# 使用 XR099 两个无影像子工程的副本，须先生成 Release x64 主程序和依赖库。
$build = Join-Path $root '_codex_build_verify/point-cloud-import'
New-Item -ItemType Directory -Path $build -Force | Out-Null
if (!(Test-Path "$build/RoadParamDB")) { Copy-Item -LiteralPath "$bin/RoadParamDB" -Destination $build -Recurse }
$copy = (Resolve-Path -LiteralPath $ProjectCopy).Path
$includes = @('hnProject','hnApplication','hnRoadDataProcess','hnQtCommon','hnCommon','hnDataTable','3rd',
    'hnApplication/x64/Release/qt/uic','hnContinuousBrowsePix/x64/Release/uic','hdPointCloud',
    'TunnelViewerSDK/include/tools','TunnelViewerSDK/src','hd3DEngine/include','hd3DScene','hd3DEngine',
    '3rd/opencv3.2.0/include','QXlsx/header','TunnelViewerSDK/include','3rd/SQLite/include','hnConfigService',
    'hnContinuousBrowsePix') | ForEach-Object { "/I$root/$_" }
Push-Location $build
try {
    & cl.exe /nologo /Ox /MD /EHsc /DQT_NO_DEBUG /DWIN32 /DWIN64 /DNDEBUG /DIMAGEASSEMBLER_STATIC /bigobj /Gy `
        "/I$qt/include" "/I$qt/include/QtCore" "/I$qt/include/QtWidgets" "/I$qt/include/QtGui" "/I$qt/include/QtSql" `
        @includes /c "$PSScriptRoot/hnPointCloudImportTests.cpp"
    if ($LASTEXITCODE) { throw 'Compile failed' }
    & link.exe /nologo /OPT:REF /out:hnPointCloudImportTests.exe hnPointCloudImportTests.obj `
        "$root/hnRoadDataProcess/x64/Release/hnProjectImportValidator.obj" "/LIBPATH:$bin" "/LIBPATH:$qt/lib" `
        "$root/3rd/opencv3.2.0/lib/opencv_world320.lib" hnApplication.lib hnProject.lib hnPavementCreate3d.lib `
        hnCommon.lib hnDataTable.lib hnContinuousBrowsePix.lib hnConfigService.lib hnQtCommon.lib `
        Qt5Core.lib Qt5Gui.lib Qt5Widgets.lib Qt5Sql.lib
    if ($LASTEXITCODE) { throw 'Link failed' }
    & .\hnPointCloudImportTests.exe $copy -platform offscreen
    if ($LASTEXITCODE) { throw "Import failed: $LASTEXITCODE" }
}
finally { Pop-Location }
