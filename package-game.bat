@echo off
rem Makes a copy of Light Blade that runs on a PC without Unreal, in E:\Light Blade\Playable.
rem Close Unreal and the game first. The project itself is not changed.
rem   package-game.bat             build, pack, check
rem   package-game.bat anyway      the same, but go on past errors in single assets
rem   package-game.bat cooked      go on after a stop, with the assets that were prepared already
rem   package-game.bat check       only check the copy that is there
rem Another place: set LIGHTBLADE_PACK to a folder first, for example set "LIGHTBLADE_PACK=F:\Light Blade"
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
set "ROOT=%~dp0"
if not defined LIGHTBLADE_PACK set "LIGHTBLADE_PACK=E:\Light Blade"
if /I "%~1"=="check" goto check
set "ROOM=10"
if /I "%~1"=="cooked" set "ROOM=8"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%tools\package\before.ps1" -Pack "%LIGHTBLADE_PACK%" -Engine "%LIGHTBLADE_UE%" -Room %ROOM% || exit /b 1
set "WORK=%LIGHTBLADE_PACK%\Packaging"
set "EXTRA="
if /I "%~1"=="anyway" set "EXTRA=-IgnoreCookErrors"
set "COOK=-cook"
if /I "%~1"=="cooked" set "COOK=-skipcook"
rem One cook process, few workers and early memory clean-ups: this PC has 15 GB of memory,
rem and what does not fit goes into Windows' page file on C:.
call "%LIGHTBLADE_UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%ROOT%LightBlade.uproject" -noP4 -utf8output -unattended -nocompileeditor -platform=Win64 -clientconfig=Development -target=LightBlade -build "-ubtargs=-MaxParallelActions=4" %COOK% "-map=/Game/LightBlade/World/Frontier+/Game/LightBlade/Maps/Path" "-cookoutputdir=%WORK%\Cooked\Windows" "-AdditionalCookerOptions=-cookprocesscount=1 -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=9 -asyncstaticmeshcompilationmaxconcurrency=2 -asyncskinnedassetcompilationmaxconcurrency=1 -asynctexturecompilationmaxconcurrency=2 -ini:Editor:[CookSettings]:MemoryMaxUsedVirtual=6000,[CookSettings]:MemoryMinFreePhysical=3072,[CookSettings]:MemoryMinFreeVirtual=7168,[CookPlatformDataCacheSettings]:StaticMesh=12,[CookPlatformDataCacheSettings]:SkeletalMesh=2,[CookPlatformDataCacheSettings]:Texture2D=16,[CookPlatformDataCacheSettings]:Material=32" -stage "-stagingdirectory=%WORK%\Staged" -pak -iostore -compressed -prereqs -nodebuginfo %EXTRA%
if errorlevel 1 (
 echo Packaging stopped. The log is in "%LIGHTBLADE_UE%\Engine\Programs\AutomationTool\Saved\Logs" or %APPDATA%\Unreal Engine\AutomationTool\Logs.
 exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%tools\package\after.ps1" -Root "%ROOT%." -Pack "%LIGHTBLADE_PACK%" || exit /b 1
:check
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%tools\package\check.ps1" -Root "%ROOT%." -Pack "%LIGHTBLADE_PACK%"
exit /b %errorlevel%
