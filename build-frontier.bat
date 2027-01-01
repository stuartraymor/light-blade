@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Game/LightBlade/Maps/Path -run=pythonscript -script="%ROOT%tools/build_frontier.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -abslog="%ROOT%Saved/frontier-import.log"
exit /b %errorlevel%
