@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
call "%~dp0native-detail.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist "Content\LightBlade\World\Frontier.umap" exit /b 1
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" exit /b 1
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\motion.txt" "Saved\Test\motion.txt" >nul || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "REPORT=%~dp0Saved\motion.log"
rem The roads option enables the same heroes, patrols and escorts as the populated benchmark.
call "%~dp0tools\field-art.bat" || exit /b 1
set "MOTION_FLAGS="
if /I "%~1"=="roads" set "MOTION_FLAGS=%FIELD_ART% -PatrolTest -HordeTest -WildlifeSeed=41239"
rem Compare only named, native-resolution filters in the isolated motion test.
if /I "%~2"=="FastHistory" set "DETAIL=%DETAIL%,r.TemporalAACurrentFrameWeight 0.20"
if /I "%~2"=="StaticHistory" set "DETAIL=%DETAIL%,r.TemporalAA.Quality 1"
if /I "%~2"=="EngineHistory" set "DETAIL=%DETAIL%,r.TemporalAA.Quality 2"
if /I "%~2"=="MotionHistory" set "DETAIL=%DETAIL%,r.TemporalAA.Quality 3"
if /I "%~2"=="FXAA" set "DETAIL=%DETAIL%,r.AntiAliasingMethod 1,r.FXAA.Quality 5"
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest %MOTION_FLAGS% -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript motion.txt" -abslog="%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"DBScript:" "%REPORT%"
if errorlevel 1 exit /b 1
findstr /L /C:"FAIL:" /C:"Error:" /C:"Ensure condition failed" "%REPORT%" && exit /b 1
findstr /L /C:"shot Road045" "%REPORT%" >nul || exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" Tests\check_motion.py
exit /b %ERRORLEVEL%
