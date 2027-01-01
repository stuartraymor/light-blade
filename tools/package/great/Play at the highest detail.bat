@echo off
rem The finest picture, for a top card with 16 GB.
setlocal
cd /d "%~dp0"
set "LOOK=-CinematicFrontier -GreatCard -FieldPreview -VillageRoads @ART@"
set "DETAIL=@GREAT_MAX@"
set "WIDE=1920"
set "HIGH=1080"
for /f "tokens=1,2" %%a in ('powershell.exe -NoProfile -Command "$v=Get-CimInstance Win32_VideoController | Where-Object CurrentHorizontalResolution | Sort-Object CurrentHorizontalResolution -Descending | Select-Object -First 1; if ($v) { Write-Output ('{0} {1}' -f $v.CurrentHorizontalResolution, $v.CurrentVerticalResolution) }"') do set "WIDE=%%a" & set "HIGH=%%b"
start "" "%~dp0LightBlade.exe" /Game/LightBlade/World/Frontier %LOOK% -fullscreen -ResX=%WIDE% -ResY=%HIGH% -NoSplash -ExecCmds="%DETAIL%,t.MaxFPS 120"
