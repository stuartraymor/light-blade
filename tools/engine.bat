@echo off
rem Called inside the launcher's setlocal. Override with LIGHTBLADE_UE before calling.
if not defined LIGHTBLADE_UE if exist "%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" set "LIGHTBLADE_UE=%USERPROFILE%\Epic Games\UE_5.9"
if not defined LIGHTBLADE_UE set "LIGHTBLADE_UE=%ProgramFiles%\Epic Games\UE_5.9"
if exist "%LIGHTBLADE_UE%\Engine\Binaries\Win64\UnrealEditor.exe" exit /b 0
echo Unreal Engine 5.9 not found at "%LIGHTBLADE_UE%".
echo Set LIGHTBLADE_UE to the folder that contains Engine. See README.md.
exit /b 1
