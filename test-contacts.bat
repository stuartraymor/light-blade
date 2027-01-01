@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ART_FLAGS="
if /I "%~1"=="art" set "ART_FLAGS=-WolfVI -BrackenPreview"
if /I "%~1"=="spider" set "ART_FLAGS=-WolfVI -BrackenPreview -SpiderVI -AntlerVI"
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0"
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\contacts.txt" "Saved\Test\contacts.txt" >nul || exit /b 1
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -ContactTest -HordeTest %ART_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript contacts.txt" -abslog="%~dp0Saved\contacts.log" || exit /b 1
if defined ART_FLAGS (
  findstr /L /C:"WolfVI: Hollowpine lead wolf, 8 clips" "Saved\contacts.log" >nul || exit /b 1
  findstr /L /C:"BrackenPreview active" "Saved\contacts.log" >nul || exit /b 1
)
if /I "%~1"=="spider" (
  findstr /L /C:"AntlerVI: Hollowpine forest horror, 7 clips" "Saved\contacts.log" >nul || exit /b 1
  findstr /L /C:"SpiderVI: Hollowpine lead spider, 4 clips" "Saved\contacts.log" >nul || exit /b 1
)
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" "Tests\check_contacts.py"
exit /b %errorlevel%
