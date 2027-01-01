@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist Saved\Unit mkdir Saved\Unit
if not defined VCToolsInstallDir (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VCToolsInstallDir (
    echo Install Visual Studio C++ build tools or run from an x64 developer shell.
    exit /b 1
)
cl /nologo /std:c++20 /EHsc /W4 /WX Tests\combat_tests.cpp Source\LightBlade\Core\CombatCore.cpp /FoSaved\Unit\ /Fe:Saved\Unit\combat_tests.exe
if errorlevel 1 exit /b 1
Saved\Unit\combat_tests.exe || exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /WX Tests\arrow_state_tests.cpp /FoSaved\Unit\ /Fe:Saved\Unit\arrow_state_tests.exe
if errorlevel 1 exit /b 1
Saved\Unit\arrow_state_tests.exe
exit /b %errorlevel%
