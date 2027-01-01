@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/Trial/TrainingSquare -game -windowed -ResX=1280 -ResY=720 -NoSplash
