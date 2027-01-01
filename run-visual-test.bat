@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%GAME%" (
    echo Unreal Editor 5.9 was not found.
    exit /b 1
)
"%GAME%" "%~dp0LightBlade.uproject" -game -windowed -ResX=1280 -ResY=720 -NoSplash -unattended -ExecCmds="DBScript lightblade.txt"
exit /b %errorlevel%
