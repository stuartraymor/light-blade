@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\tour.txt" "Saved\Test\tour.txt" >nul
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -CinematicFrontier -FrontierTest -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="sg.ShadowQuality 3,sg.PostProcessQuality 3,sg.EffectsQuality 3,r.ScreenPercentage 100,r.Tonemapper.Sharpen 0.65,r.VolumetricFog.GridPixelSize 12,r.VolumetricFog.GridSizeZ 64,t.MaxFPS 60,DBScript tour.txt" -abslog="%~dp0Saved\tour.log"
exit /b %errorlevel%
