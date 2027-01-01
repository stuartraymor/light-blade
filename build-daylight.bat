@echo off
rem Build the moving sky, cloud shadows and water, then the ground material. Close the editor and game first.
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 echo Close Unreal and the game first. & exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/prepare_daylight.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -nosound -abslog="%ROOT%Saved/daylight.log"
if errorlevel 1 exit /b 1
set "LIGHTBLADE_WILDS_ONLY=1"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/build_frontier.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -nosound -abslog="%ROOT%Saved/daylight-ground.log"
exit /b %errorlevel%
