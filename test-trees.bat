@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\trees.txt" "Saved\Test\trees.txt" >nul || exit /b 1
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript trees.txt" -abslog="%~dp0Saved\trees.log" || exit /b 1
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" "Tests\check_trees.py"
exit /b %errorlevel%
