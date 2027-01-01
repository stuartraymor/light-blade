@echo off
rem Import the Lanternwood gates, the Ironridge viaducts and the far towns. Run build-gallows.bat before this. Add -FreshLantern to import every piece again. Close the editor and game first.
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 echo Close Unreal and the game first. & exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/prepare_lantern.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -nosound -abslog="%ROOT%Saved/lantern.log" %*
exit /b %errorlevel%
