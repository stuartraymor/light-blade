@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%"
set "TARGET=%~1"
set "CONFIG=%~2"
if "%TARGET%"=="" set "TARGET=LightBladeEditor"
if "%CONFIG%"=="" set "CONFIG=Development"
if not exist "%ENGINE%\Engine\Build\BatchFiles\Build.bat" (
    echo Unreal Engine 5.9 was not found at %ENGINE%.
    exit /b 1
)
call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" %TARGET% Win64 %CONFIG% "%~dp0LightBlade.uproject" -waitmutex
exit /b %errorlevel%
