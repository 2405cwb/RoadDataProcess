@echo off
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
set "INCLUDE=C:\Program Files (x86)\Windows Kits\10\Include\10.0.10240.0\ucrt;%INCLUDE%"
set "LIB=C:\Program Files (x86)\Windows Kits\10\Lib\10.0.10240.0\ucrt\x64;%LIB%"
C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin\qmake.exe disease_view_filter.pro
if errorlevel 1 exit /b 1
set "PATH=C:\Program Files (x86)\Windows Kits\8.1\bin\x64;%PATH%"
nmake /nologo
if errorlevel 1 exit /b 1
set "PATH=%~dp0..\..\bin\Release-x64;C:\Qt\Qt5.8.0\5.8\msvc2015_64\bin;%PATH%"
release\disease-view-filter-tests.exe
exit /b %errorlevel%
