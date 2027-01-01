@echo off
rem Import the new Hearthhaven square. Add -FreshHaven to import every piece again. Close the editor and game first.
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 echo Close Unreal and the game first. & exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
"%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/prepare_haven.py" -AllowCommandletRendering -unattended -nop4 -NoSplash -nosound -abslog="%ROOT%Saved/haven.log" %*
exit /b %errorlevel%
