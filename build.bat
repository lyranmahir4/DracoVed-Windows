@echo off
rem Builds DracoVed with the Qt-bundled MinGW toolchain and makes build\DracoVed.exe runnable.
setlocal
set QTDIR=C:\Qt\6.10.1\mingw_64
set PATH=C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%QTDIR%\bin;%PATH%
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release

cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% -DCMAKE_PREFIX_PATH=%QTDIR% || exit /b 1
cmake --build build || exit /b 1
windeployqt --no-translations --no-system-d3d-compiler --no-opengl-sw build\DracoVed.exe >nul || exit /b 1
echo.
echo Built: %~dp0build\DracoVed.exe
