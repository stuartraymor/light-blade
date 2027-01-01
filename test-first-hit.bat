@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ART_FLAGS="
if /I "%~1"=="art" set "ART_FLAGS=-WolfVI -BrackenPreview"
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\first-hit.txt" "Saved\Test\first-hit.txt" >nul || exit /b 1
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -HordeTest %ART_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript first-hit.txt" -abslog="%~dp0Saved\first-hit.log" || exit /b 1
if defined ART_FLAGS (
  findstr /L /C:"WolfVI: Hollowpine lead wolf, 8 clips" "Saved\first-hit.log" >nul || exit /b 1
  findstr /L /C:"BrackenPreview active" "Saved\first-hit.log" >nul || exit /b 1
)
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" "Tests\check_first_hit.py"
exit /b %errorlevel%
