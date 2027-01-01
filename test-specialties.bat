@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist "Content\LightBlade\World\Frontier.umap" exit /b 1
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\specialties.txt" "Saved\Test\specialties.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "REPORT=%~dp0Saved\specialties.log"
rem Native 720p comparison, no spatial render scale reduction. FrontierTest uses only test_frontier_* save slots.
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -ControlsTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript specialties.txt" -abslog="%REPORT%"
if errorlevel 1 exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" Tests\check_specialties.py
exit /b %errorlevel%
