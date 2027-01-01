@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\sound.txt" "Saved\Test\sound.txt" >nul
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -CinematicFrontier -FrontierTest -FreshFrontierTest -HauntTest -SoundLog -RenderOffscreen -windowed -ResX=1600 -ResY=900 -unattended -NoSplash -NoSound -ExecCmds="sg.ShadowQuality 3,sg.PostProcessQuality 3,sg.EffectsQuality 3,r.ScreenPercentage 100,r.Tonemapper.Sharpen 0.65,r.VolumetricFog.GridPixelSize 12,r.VolumetricFog.GridSizeZ 64,t.MaxFPS 60,DBScript sound.txt" -abslog="%~dp0Saved\sound.log"
exit /b %errorlevel%
