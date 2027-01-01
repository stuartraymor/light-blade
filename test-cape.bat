@echo off
setlocal
rem Photographs the traveller's cloak in Beautiful mode, or with "fast" in the quicker look.
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0tools\field-art.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
set "LOOK=-CinematicFrontier"
if /I "%~1"=="fast" set "LOOK=-FastFrontier"
if "%LOOK%"=="-CinematicFrontier" (call "%~dp0tools\beautiful-detail.bat" || exit /b 1) else (call "%~dp0native-detail.bat" || exit /b 1)
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\cape.txt" "Saved\Test\cape.txt" >nul || exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game %LOOK% -FrontierTest -FreshFrontierTest %FIELD_ART% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript cape.txt" -abslog="%~dp0Saved\cape.log" || exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" "%~dp0Saved\cape.log" && exit /b 1
findstr /L /C:"Kaelen moving pine mantle=1" /C:"New Kaelen active" "%~dp0Saved\cape.log" >nul || exit /b 1
findstr /L /C:"shot CapeAgain" "%~dp0Saved\cape.log" >nul || exit /b 1
echo Cloak pictures are in Saved\Test.
exit /b 0
