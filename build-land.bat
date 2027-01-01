@echo off
rem New ground masks, ground material and landscape from SourceAssets\world. Run build-gorge.bat first. Close the editor and game first.
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 echo Close Unreal and the game first. & exit /b 1
set "ROOT=%~dp0"
set "ROOT=%ROOT:\=/%"
set "UE=%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "FLAGS=-AllowCommandletRendering -unattended -nop4 -NoSplash -nosound"
set "LIGHTBLADE_LAND=masks"
"%UE%" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/rebuild_land.py" %FLAGS% -abslog="%ROOT%Saved/land-masks.log" || exit /b 1
findstr /c:"Land masks ready" "%~dp0Saved\land-masks.log" >nul || exit /b 1
set "LIGHTBLADE_WILDS_ONLY=1"
"%UE%" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/build_frontier.py" %FLAGS% -abslog="%ROOT%Saved/land-wilds.log" || exit /b 1
set "LIGHTBLADE_WILDS_ONLY="
set "LIGHTBLADE_LAND=level"
"%UE%" "%ROOT%LightBlade.uproject" /Engine/Maps/Entry -run=pythonscript -script="%ROOT%tools/rebuild_land.py" %FLAGS% -abslog="%ROOT%Saved/land-level.log" || exit /b 1
findstr /c:"Land ready: one landscape" "%~dp0Saved\land-level.log" >nul || exit /b 1
echo Land ready.
