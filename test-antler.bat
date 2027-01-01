@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
set "CASE=antler"
if /I "%~1"=="pack" set "CASE=pack-pressure"
set "REPORT=%~dp0Saved\%CASE%.log"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\%CASE%.txt" "Saved\Test\%CASE%.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -HordeTest -AntlerVI -WolfVI -SpiderVI -SkullVI -SpineVI -KaelenPreview -BrackenPreview -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript %CASE%.txt" -abslog="%REPORT%" || exit /b 1
findstr /L /C:"SkullVI: Hollowpine skull hound, 6 clips" "%REPORT%" >nul || exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" /C:"fight LOST" /C:"fight TIMED OUT" "%REPORT%" && exit /b 1
for %%S in ("SpineVI: Hollowpine spineback, 7 clips" "AntlerVI: Hollowpine forest horror, 7 clips" "DBSelection: Antlered Wendigo" "verified night lighting" "fight WON" "LogExit: Exiting") do (
  findstr /L /C:%%S "%REPORT%" >nul || exit /b 1
)
findstr /L /C:"frames a second" /C:"fight WON" "%REPORT%"
exit /b %errorlevel%
