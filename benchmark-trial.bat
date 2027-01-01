@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
if not exist "%ROOT%Content/LightBlade/Trial/Hearthhaven.umap" exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%ROOT%LightBlade.uproject" /Game/LightBlade/Trial/Hearthhaven -game -TrialBench -windowed -ResX=1280 -ResY=720 -NoSplash -unattended -NoSound -NoVSync -ExecCmds="t.MaxFPS 0,r.ScreenPercentage 100" -abslog="%ROOT%Saved/benchmark.log"
if errorlevel 1 exit /b 1
findstr TrialResult "%~dp0Saved\benchmark.log"
