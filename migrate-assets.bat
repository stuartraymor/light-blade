@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "EDITOR=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if not exist "%EDITOR%" (
    echo Unreal Editor 5.9 was not found.
    exit /b 1
)
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
set "MAP=/Game/DarkBlade/Maps/Path"
if exist "%~dp0Content\LightBlade\Maps\Path.umap" set "MAP=/Game/LightBlade/Maps/Path"
"%EDITOR%" "%ROOT%LightBlade.uproject" %MAP% -run=pythonscript -script="%ROOT%tools/migrate_light_blade.py" -AllowCommandletRendering -unattended -nop4 -NoSplash
exit /b %errorlevel%
