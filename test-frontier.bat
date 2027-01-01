@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
if not exist "Saved\Test" mkdir "Saved\Test"
copy /Y "Tests\frontier.txt" "Saved\Test\frontier.txt" >nul
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -FastFrontier -FrontierTest -FreshFrontierTest -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="sg.ShadowQuality 1,sg.PostProcessQuality 1,sg.EffectsQuality 1,r.ScreenPercentage 72,t.MaxFPS 60,DBScript frontier.txt" -abslog="%~dp0Saved\frontier.log"
exit /b %errorlevel%
