@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\hordes.txt" "Saved\Test\hordes.txt" >nul
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -HordeTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript hordes.txt" -abslog="%~dp0Saved\hordes.log"
exit /b %errorlevel%
