@echo off
rem Beautiful mode in a window, as on the PC where the game was made.
setlocal
cd /d "%~dp0"
set "LOOK=-CinematicFrontier -FieldPreview -VillageRoads @ART@"
set "DETAIL=@BEAUTIFUL@"
start "" "%~dp0LightBlade.exe" /Game/LightBlade/World/Frontier %LOOK% -windowed -ResX=1280 -ResY=720 -NoSplash -ExecCmds="%DETAIL%,t.MaxFPS 60"
