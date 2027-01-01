@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\controls.txt" "Saved\Test\controls.txt" >nul || exit /b 1
if /i "%~1"=="native" goto native
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -CinematicFrontier -FrontierTest -FreshFrontierTest -ControlsTest -windowed -ResX=1920 -ResY=1080 -unattended -NoSplash -NoSound -ExecCmds="sg.ShadowQuality 3,sg.PostProcessQuality 3,sg.EffectsQuality 3,r.ScreenPercentage 100,r.Tonemapper.Sharpen 0.65,r.VolumetricFog.GridPixelSize 12,r.VolumetricFog.GridSizeZ 64,t.MaxFPS 60,DBScript controls.txt" -abslog="%~dp0Saved\controls.log"
exit /b %errorlevel%
:native
call "%~dp0native-detail.bat" || exit /b 1
set "ENGINE=%LIGHTBLADE_UE%\Engine\Binaries"
"%ENGINE%\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -ControlsTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="%DETAIL%,t.MaxFPS 60,DBScript controls.txt" -abslog="%~dp0Saved\controls.log" || exit /b 1
"%ENGINE%\ThirdParty\Python3\3.13\Win64\python.exe" Tests\check_controls.py
exit /b %errorlevel%
