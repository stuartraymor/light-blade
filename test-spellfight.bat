@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
if not exist "Saved\Test" mkdir "Saved\Test"
set "ART_FLAGS="
if /I "%~1"=="art" (
  set "ART_FLAGS=-HollowpineNight -WolfVI -BrackenPreview"
  >"Saved\Test\spellfight.txt" echo 5 location
  more +5 "Tests\spellfight.txt" >>"Saved\Test\spellfight.txt" || exit /b 1
) else (
  copy /Y "Tests\spellfight.txt" "Saved\Test\spellfight.txt" >nul || exit /b 1
)
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -HordeTest %ART_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript spellfight.txt" -abslog="%~dp0Saved\spellfight.log" || exit /b 1
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" "Tests\check_spellfight.py"
exit /b %errorlevel%
