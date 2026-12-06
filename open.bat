@echo off
rem Generate the Visual Studio solution and open it.
cd /d "%~dp0"
External\TsukinoEngine\vendor\premake5.exe vs2022

if %errorlevel% neq 0 (
    echo Premake generation failed.
    pause
    exit /b 1
)

start "" ".build\LostHeritage.sln"
