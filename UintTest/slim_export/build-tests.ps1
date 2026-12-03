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
    $build = "$drive\UintTest\slim_export\.build"
    New-Item -ItemType Directory -Path $build -Force | Out-Null
    Push-Location $build
    try {
        $qt = 'C:\Qt\Qt5.8.0\5.8\msvc2015_64'
        & cl.exe /nologo /EHsc /MD /DQT_CORE_LIB /DQT_NO_DEBUG "/I$qt\include" "/I$qt\include\QtCore" "/Fo$build\main.obj" "/Fe$build\hnSlimExportTests.exe" "$drive\UintTest\slim_export\main.cpp" /link "/LIBPATH:$qt\lib" Qt5Core.lib > build.log 2>&1
        if ($LASTEXITCODE -ne 0) { Get-Content build.log -Tail 20; throw 'Compilation failed' }
        $env:PATH = "C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;$root\3rd\opencv3.2.0\bin;$root\bin\Release-x64;" + $env:PATH
        $fixture = Join-Path $build ('fixtures-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
        $source = Join-Path $fixture 'source/projectA'
        New-Item -ItemType Directory -Path $source -Force | Out-Null
        New-Item -ItemType Junction -Path (Join-Path $fixture 'alias') -Target $source | Out-Null
        & .\hnSlimExportTests.exe $fixture
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    }
    finally { Pop-Location }
}
finally { & subst.exe $drive /d }
