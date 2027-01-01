@echo off
setlocal
rem Pictures for comparing with Reference Art, in the same Beautiful mode as the game.
rem take-pictures.bat          the comparison set, Tests\pictures.txt
rem take-pictures.bat gorge    any other script in Tests, by name
rem take-pictures.bat pictures great    the same with traced light, for a strong graphics card (high, light and max work too)
set "SET=pictures"
if not "%~1"=="" set "SET=%~1"
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0tools\field-art.bat" || exit /b 1
call "%~dp0tools\beautiful-detail.bat" || exit /b 1
set "GREAT="
if not "%~2"=="" call "%~dp0tools\great-detail.bat" %~2 || exit /b 1
if not "%~2"=="" set "GREAT=-GreatCard -CustomConfig=GreatCard"
cd /d "%~dp0" || exit /b 1
if not exist "Tests\%SET%.txt" echo No Tests\%SET%.txt & exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\%SET%.txt" "Saved\Test\%SET%.txt" >nul || exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -CinematicFrontier %GREAT% -FrontierTest -FreshFrontierTest -StartTraveller %FIELD_ART% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript %SET%.txt" -abslog="%~dp0Saved\pictures-%SET%.log" || exit /b 1
findstr /L /C:"FAIL:" /C:"Failed to compile Material" /C:"Ensure condition failed" "%~dp0Saved\pictures-%SET%.log"
echo Pictures are in Saved\Test.
exit /b 0
