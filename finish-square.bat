@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Game/LightBlade/Maps/Path -run=pythonscript -script="%ROOT%tools/finish_square.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -abslog="%ROOT%Saved/finish.log"
exit /b %errorlevel%
