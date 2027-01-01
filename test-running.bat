@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist "Content\LightBlade\World\Frontier.umap" exit /b 1
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\running.txt" "Saved\Test\running.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "REPORT=%~dp0Saved\running.log"
rem Match the installed performance shortcut. FrontierTest uses only test_frontier_* save slots.
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="sg.ShadowQuality 1,sg.PostProcessQuality 1,sg.EffectsQuality 1,r.ScreenPercentage 72,r.Tonemapper.Sharpen 0.65,t.MaxFPS 60,DBScript running.txt" -abslog="%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"DBScript:" "%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" "%REPORT%" && exit /b 1
findstr /L /C:"Frontier arrived Golden Vale" "%REPORT%" >nul || exit /b 1
findstr /L /C:"LogExit: Exiting" "%REPORT%" >nul || exit /b 1
for %%S in ("run passed" "p95 " "p99 ") do (
    find /C "%%~S" < "%REPORT%" | findstr /R /X "2" >nul || exit /b 1
)
echo Verified two continuous Golden Vale runs of at least 45 metres each.
exit /b 0
