@echo off
rem Like package-game.bat, but the packed copy can also trace light on a strong graphics card.
rem It gets three more launchers. The ordinary ones in it work as before.
rem Takes much longer and needs much more room than package-game.bat, because every shader is
rem built a second time. The shader cache goes beside the packed game on the USB drive, not to C:.
rem   package-great-card.bat            build, pack, check the ordinary launcher
rem   package-great-card.bat anyway     go on past errors in single assets
rem   package-great-card.bat check      only check the ordinary launcher of the copy that is there
rem   package-great-card.bat checklight start the copy with traced light (software, slow here) and check that
rem Another place for the cache: set UE-LocalDataCachePath to a folder first.
setlocal
cd /d "%~dp0"
if not defined LIGHTBLADE_PACK set "LIGHTBLADE_PACK=E:\Light Blade"
if /I "%~1"=="check" goto check
if /I "%~1"=="checklight" goto checklight
set "FROM=%~dp0Config\Custom\GreatCard\DefaultEngine.ini"
set "TO=%~dp0Config\Windows\WindowsEngine.ini"
if not exist "%FROM%" echo Missing %FROM% & exit /b 1
if not exist "%TO%" goto cache
fc /b "%FROM%" "%TO%" >nul
if errorlevel 1 echo %TO% is there already and is not ours. Nothing was changed. & exit /b 1
:cache
if not defined UE-LocalDataCachePath set "UE-LocalDataCachePath=%LIGHTBLADE_PACK%\Packaging\Cache"
set "UE-ZenDataPath=%UE-LocalDataCachePath%\Zen"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\package\cache.ps1" -Cache "%UE-LocalDataCachePath%" || exit /b 1
if not exist "%~dp0Config\Windows" mkdir "%~dp0Config\Windows"
copy /Y "%FROM%" "%TO%" >nul || exit /b 1
rem While this file is there, ordinary play from this folder would use these settings too. It goes at the end.
rem If this window is closed early, delete Config\Windows\WindowsEngine.ini by hand.
set "LIGHTBLADE_GREAT=1"
call "%~dp0package-game.bat" %*
set "RESULT=%errorlevel%"
del "%TO%"
rmdir "%~dp0Config\Windows" 2>nul
if exist "%TO%" echo Delete %TO% by hand.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\package\cache.ps1" -Cache "%UE-LocalDataCachePath%" -After
exit /b %RESULT%
:check
call "%~dp0package-game.bat" check
exit /b %errorlevel%
:checklight
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\package\check.ps1" -Root "%~dp0." -Pack "%LIGHTBLADE_PACK%" -Launcher "Play with traced light on 8 GB.bat" -Expect "Great card: on"
exit /b %errorlevel%
