@echo off
rem Fewer details, for a PC on which Beautiful mode is too slow.
setlocal
cd /d "%~dp0"
set "LOOK=-FastFrontier -FieldPreview -VillageRoads @ART@"
set "DETAIL=@QUICK@"
start "" "%~dp0LightBlade.exe" /Game/LightBlade/World/Frontier %LOOK% -windowed -ResX=1280 -ResY=720 -NoSplash -ExecCmds="%DETAIL%,t.MaxFPS 60"
