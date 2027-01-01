@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
call "%~dp0tools\field-art.bat" || exit /b 1
rem The ordinary campaign gets the same tested art without a preview save prefix.
rem The first word picks the start: roads, wolf, preview or the campaign.
rem Beautiful is the default. "fast" as either word keeps the quicker look.
set "LOOK=-CinematicFrontier"
if /I "%~1"=="fast" set "LOOK=-FastFrontier"
if /I "%~2"=="fast" set "LOOK=-FastFrontier"
if /I "%~1"=="native" set "LOOK=-FastFrontier"
if /I "%~1"=="performance" set "LOOK=-FastFrontier"
set "STYLE=%LOOK% -StartTraveller %FIELD_ART%"
if /I "%~1"=="preview" set "STYLE=%LOOK% -FieldPreview -HollowpineNight"
if /I "%~1"=="wolf" set "STYLE=%LOOK% -FieldPreview -HollowpineNight %FIELD_ART%"
if /I "%~1"=="roads" set "STYLE=%LOOK% -FieldPreview -VillageRoads %FIELD_ART%"
if "%LOOK%"=="-FastFrontier" call "%~dp0native-detail.bat" || exit /b 1
if "%LOOK%"=="-CinematicFrontier" call "%~dp0tools\beautiful-detail.bat" || exit /b 1
if /I "%~1"=="performance" set "DETAIL=sg.ShadowQuality 1,sg.PostProcessQuality 1,sg.EffectsQuality 1,r.ScreenPercentage 72"
if /I "%~1"=="cinematic" set "DETAIL=sg.ShadowQuality 3,sg.PostProcessQuality 3,sg.EffectsQuality 3,r.ScreenPercentage 100,r.Tonemapper.Sharpen 0.65,r.VolumetricFog.GridPixelSize 12,r.VolumetricFog.GridSizeZ 64"
set "GAME=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%GAME%" (
 echo Unreal Engine 5.9 is required.
 pause
 exit /b 1
)
if not exist "Binaries\Win64\UnrealEditor-LightBlade.dll" (
 call build-unreal.bat
 if errorlevel 1 exit /b 1
)
"%GAME%" "%~dp0LightBlade.uproject" /Game/LightBlade/World/Frontier -game %STYLE% -windowed -ResX=1280 -ResY=720 -NoSplash -ExecCmds="%DETAIL%,t.MaxFPS 60"
exit /b %errorlevel%
