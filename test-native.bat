@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ART_FLAGS="
if /I "%~1"=="art" set "ART_FLAGS=-WolfVI -BrackenPreview"
if /I "%~1"=="roster" set "ART_FLAGS=-WolfVI -BrackenPreview -SpiderVI -KaelenPreview -HeatherPreview"
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist "Content\LightBlade\World\Frontier.umap" exit /b 1
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\native.txt" "Saved\Test\native.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "REPORT=%~dp0Saved\native.log"
rem Native 720p comparison, no spatial render scale reduction. FrontierTest uses only test_frontier_* save slots.
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest %ART_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript native.txt" -abslog="%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"DBScript:" "%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" "%REPORT%" && exit /b 1
findstr /L /C:"fight WON" "%REPORT%" >nul || exit /b 1
if defined ART_FLAGS (
  findstr /L /C:"WolfVI: Hollowpine lead wolf, 8 clips" "%REPORT%" >nul || exit /b 1
  findstr /L /C:"BrackenPreview active" "%REPORT%" >nul || exit /b 1
  findstr /L /C:"WF_Blade missing usage flag" "%REPORT%" && exit /b 1
)
if /I "%~1"=="roster" (
  findstr /L /C:"KaelenPreview active" "%REPORT%" >nul || exit /b 1
  findstr /L /C:"SpiderVI: Hollowpine lead spider, 4 clips" "%REPORT%" >nul || exit /b 1
  findstr /R /C:"HeatherPreview Vale plants=[1-8]" "%REPORT%" >nul || exit /b 1
  findstr /L /C:"HeatherPreview Vale bank plants=6" "%REPORT%" >nul || exit /b 1
)
exit /b 0
