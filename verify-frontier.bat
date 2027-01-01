@echo off
setlocal
call "%~dp0tools\engine.bat" || exit /b 1
cd /d "%~dp0"
powershell.exe -NoProfile -NonInteractive -Command "if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) { Write-Output 'Unreal is open. Skipping build.'; exit 1 }"
if errorlevel 1 exit /b 1
call build-unreal.bat > Saved\trial-build.log 2>&1
if errorlevel 1 exit /b 1
call test-frontier.bat
if errorlevel 1 exit /b 1
call test-tour.bat
if errorlevel 1 exit /b 1
"%LIGHTBLADE_UE%\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" Tests\check_frontier.py
exit /b %errorlevel%
