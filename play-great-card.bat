@echo off
rem Light Blade with traced light (Lumen), for a PC with Unreal 5.9 and a strong graphics card.
rem Do not use it on the PC with built-in graphics: play-light-blade.bat is the game there.
rem   play-great-card.bat          12 GB card with ray tracing units
rem   play-great-card.bat max      the finest picture, 16 GB and a top card
rem   play-great-card.bat light    8 GB, or a card without ray tracing units
rem The first start builds shaders and distance fields again and can take hours.
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
call "%~dp0tools\field-art.bat" || exit /b 1
call "%~dp0tools\great-detail.bat" %~1 || exit /b 1
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" (
 call build-unreal.bat
 if errorlevel 1 exit /b 1
)
set "WIDE=1920"
set "HIGH=1080"
for /f "tokens=1,2" %%a in ('powershell.exe -NoProfile -Command "$v=Get-CimInstance Win32_VideoController | Where-Object CurrentHorizontalResolution | Sort-Object CurrentHorizontalResolution -Descending | Select-Object -First 1; if ($v) { Write-Output ('{0} {1}' -f $v.CurrentHorizontalResolution, $v.CurrentVerticalResolution) }"') do set "WIDE=%%a" & set "HIGH=%%b"
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game -CinematicFrontier -GreatCard -CustomConfig=GreatCard -FieldPreview -VillageRoads %FIELD_ART% -fullscreen -ResX=%WIDE% -ResY=%HIGH% -NoSplash -ExecCmds="%DETAIL%,t.MaxFPS 120"
if errorlevel 1 exit /b 1
findstr /C:"Great card:" "%~dp0Saved\Logs\LightBlade.log"
exit /b 0
