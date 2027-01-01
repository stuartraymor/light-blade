@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
set "RENDER=r.ScreenPercentage 100"
set "REPORT=square-benchmark.log"
if /i "%~1"=="balanced" (
    set "RENDER=sg.ShadowQuality 2,r.ScreenPercentage 90"
    set "REPORT=square-balanced.log"
)
if not exist "%ROOT%Content/LightBlade/Trial/TrainingSquare.umap" exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%ROOT%LightBlade.uproject" /Game/LightBlade/Trial/TrainingSquare -game -TrialBench -windowed -ResX=1280 -ResY=720 -NoSplash -unattended -NoSound -NoVSync -ExecCmds="t.MaxFPS 0,%RENDER%" -abslog="%ROOT%Saved/%REPORT%"
if errorlevel 1 exit /b 1
findstr TrialResult "%~dp0Saved\%REPORT%"
