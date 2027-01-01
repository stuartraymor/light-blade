@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist "Content\LightBlade\World\Frontier.umap" exit /b 1
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\gpu-pass.txt" "Saved\Test\gpu-pass.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "REPORT=%~dp0Saved\gpu-pass.log"
rem Native 720p comparison, no spatial render scale reduction. FrontierTest uses only test_frontier_* save slots.
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,r.ProfileGPU.ShowUI 0,r.ProfileGPU.ThresholdPercent 1,r.ProfileGPU.UnicodeOutput 0,DBScript gpu-pass.txt" -abslog="%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"DBScript:" "%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" "%REPORT%" && exit /b 1
findstr /L /C:"BasePass" "%REPORT%" >nul || exit /b 1
exit /b 0
