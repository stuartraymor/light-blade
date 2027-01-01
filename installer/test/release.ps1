# Tries the public release as a new player gets it: the one-click link, the download of the real game, a first start
# without a graphics card, and uninstalling. For a throwaway Windows machine.
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
$Out = Join-Path $PSScriptRoot 'out'; New-Item -ItemType Directory -Force $Out | Out-Null
$App = Join-Path $env:LOCALAPPDATA 'Programs\Light Blade'
if (Test-Path -LiteralPath $App) { throw "Light Blade is installed in $App. This test is only for a clean PC." }
$script:Failed = 0
function Check([string]$What, [bool]$Ok) { if ($Ok) { Write-Host "ok    $What" } else { Write-Host "FAIL  $What"; $script:Failed++ } }

$Setup = Join-Path $env:LOCALAPPDATA 'LightBlade-Setup.exe'
Invoke-WebRequest -UseBasicParsing 'https://github.com/stuartraymor/light-blade/releases/latest/download/LightBlade-Setup.exe' -OutFile $Setup
Write-Host "Setup: $((Get-Item $Setup).Length) bytes, $((Get-FileHash $Setup).Hash)"

# As on a PC that never had the Visual C++ parts: remove them, packages first, so that setup must install its own copy.
$Runtime = 'HKLM:\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64'
$Dll = "$env:SystemRoot\System32\vcruntime140.dll"
function Get-Parts { Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*', 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue | Where-Object { $_.PSObject.Properties['DisplayName'] -and $_.DisplayName -match '^Microsoft Visual C\+\+ .*x64' -and $_.DisplayName -notmatch ' (2005|2008|2010|2012|2013) ' } }
foreach ($Part in @(Get-Parts | Where-Object { $_.PSObject.Properties['BundleCachePath'] })) {
    $P = Start-Process $Part.BundleCachePath -ArgumentList '/uninstall', '/quiet', '/norestart' -PassThru -Wait
    Write-Host "Removed $($Part.DisplayName): $($P.ExitCode)"
}
foreach ($Part in @(Get-Parts | Where-Object PSChildName -like '{*}')) {
    $P = Start-Process msiexec.exe -ArgumentList '/x', $Part.PSChildName, '/qn', '/norestart', 'IGNOREDEPENDENCIES=ALL' -PassThru -Wait
    Write-Host "Removed $($Part.DisplayName): $($P.ExitCode)"
}
if (Test-Path $Dll) { Write-Host "Still there: $Dll $((Get-Item $Dll).VersionInfo.FileVersion)" }
if (Test-Path $Runtime) { Write-Host "Still there: $((Get-ItemProperty $Runtime | Select-Object Installed, Version, Bld | Out-String).Trim())" }
Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*', 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue |
    Where-Object { $_.PSObject.Properties['DisplayName'] -and $_.DisplayName -match 'Visual C\+\+|Runtime' } | ForEach-Object { Write-Host "Listed: $($_.DisplayName) $($_.PSChildName)" }
Check 'the PC starts without the Visual C++ parts' (-not (Test-Path $Dll) -and -not (Test-Path $Runtime))

$Clock = [Diagnostics.Stopwatch]::StartNew()
$P = Start-Process $Setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', "/LOG=`"$Out\release.txt`"" -PassThru
if (-not $P.WaitForExit(1500000)) { $P.Kill(); throw 'The install took more than 25 minutes.' }
Write-Host ('Install: {0:N0} seconds' -f $Clock.Elapsed.TotalSeconds)
Check 'setup ends well' ($P.ExitCode -eq 0)
$Log = Get-Content "$Out\release.txt" -Raw
if ($P.ExitCode) { Get-Content "$Out\release.txt" -Tail 30 | ForEach-Object { Write-Host "  | $_" }; exit 1 }
$Files = @(Get-ChildItem -Recurse -File $App | Where-Object Name -notmatch '^(unins000\..*|LightBlade\.ico)$')
$Bytes = ($Files | Measure-Object Length -Sum).Sum
$Listed = [regex]::Match((Get-Content (Join-Path (Split-Path $PSScriptRoot) 'manifest.iss') -Raw), 'UnpackedBytes "(\d+)"').Groups[1].Value
Write-Host "$($Files.Count) files, $Bytes bytes"
Check 'the whole game is there' ("$Bytes" -eq $Listed)
Check 'the downloads are cleared away' (-not (Test-Path "$App\Setup downloads"))
Check 'no script errors' ($Log -notmatch 'Exception message')
Write-Host "Windows parts: $([regex]::Match($Log, 'Windows parts: -?\d+').Value)"
Check 'the Visual C++ parts are installed' ($Log -match 'Windows parts: (0|3010)\b' -and (Test-Path $Dll) -and (Get-ItemProperty $Runtime -ErrorAction SilentlyContinue).Installed -eq 1)

# GitHub's machine has no graphics card, so the game runs without a picture here. It must load its world and stay up.
$Game = Start-Process "$App\LightBlade.exe" -ArgumentList '-nullrhi', '-nosound', '-unattended' -PassThru
Start-Sleep 100
$Running = @(Get-Process LightBlade* -ErrorAction SilentlyContinue)
$GameLog = "$App\LightBlade\Saved\Logs\LightBlade.log"
Check 'the game stays up' ($Running.Count -gt 0)
Check 'the game writes its log and has no fatal error' ((Test-Path $GameLog) -and -not (Select-String -LiteralPath $GameLog -Pattern 'Fatal error' -Quiet))
if (Test-Path $GameLog) { Copy-Item $GameLog "$Out\game.txt"; Select-String -LiteralPath $GameLog -Pattern 'Bringing World', 'Load map complete', 'Fatal' | Select-Object -First 5 | ForEach-Object { Write-Host "  | $($_.Line)" } }
$Running | Stop-Process -Force; Start-Sleep 5

$P = Start-Process "$App\unins000.exe" -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES' -PassThru; $P.WaitForExit()
for ($i = 0; $i -lt 60 -and ((Test-Path "$App\unins000.exe") -or (Test-Path "$App\Engine")); $i++) { Start-Sleep -Milliseconds 500 }
$Left = @(Get-ChildItem -Recurse -File $App -ErrorAction SilentlyContinue | Where-Object FullName -notlike '*\LightBlade\Saved\*')
Check 'uninstalling leaves nothing but saves' ($P.ExitCode -eq 0 -and $Left.Count -eq 0)
$Left | Select-Object -First 10 | ForEach-Object { Write-Host "  left: $($_.FullName)" }
if ($script:Failed) { Write-Host "$($script:Failed) checks failed."; exit 1 }
Write-Host 'All checks passed.'
