@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ART_FLAGS="
if /I "%~1"=="smith" set "ART_FLAGS=-SmithPreview"
if /I "%~1"=="guard" set "ART_FLAGS=-SmithPreview -GuardPreview"
if /I "%~1"=="healer" set "ART_FLAGS=-SmithPreview -GuardPreview -HealerPreview"
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\living.txt" "Saved\Test\living.txt" >nul || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -LivingTest %ART_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript living.txt" -abslog="%~dp0Saved\living.log" || exit /b 1
if defined ART_FLAGS (
  findstr /L /C:"SmithPreview: Bram SmithMasterClose idle" "Saved\living.log" >nul || exit /b 1
)
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" -B Tests\check_living.py
exit /b %errorlevel%
