# Serial offscreen checks for a workstation shared with the art project.
param(
    [ValidateSet('spellfight','elements','native','living','hearth','motion','trees','atlas','first-hit','supplies','ranks','specialties','contacts','steering')]
    [string[]]$Checks = @('elements','spellfight','native','living'),
    [ValidateRange(0, 3600)][int]$WaitSeconds = 180
)
$ErrorActionPreference = 'Stop'
$engine = & "$PSScriptRoot/../tools/Find-Engine.ps1"

function Wait-LightBladeIdle {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        $active = Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%' OR Name LIKE 'LightBlade%'"
        if ($active | Where-Object { $_.Name -ne 'UnrealEditor-Cmd.exe' }) {
            throw 'An editor or game is active. No test started.'
        }
        # The art audit and the game loader together can exhaust Windows
        # commit capacity even when the physical memory counter looks fine.
        $memory = Get-CimInstance Win32_OperatingSystem
        if (!$active -and $memory.FreeVirtualMemory -gt 9700000 -and $memory.FreePhysicalMemory -gt 3700000) {
            return
        }
        if ($timer.Elapsed.TotalSeconds -ge $WaitSeconds) {
            throw 'Waiting for commandlets to exit and sufficient free memory timed out.'
        }
        Start-Sleep -Seconds 5
    } while ($true)
}

Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    foreach ($check in $Checks) {
        Wait-LightBladeIdle
        Write-Output "Running $check"
        & ".\test-$check.bat"
        if ($LASTEXITCODE -ne 0) { throw "$check failed. Inspect Saved/$check.log" }
        if ($check -eq 'ranks') { & "$PSScriptRoot/Check-MendStrip.ps1" }
        if ($check -eq 'living') {
            & "$engine\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" Tests/check_living.py
            if ($LASTEXITCODE -ne 0) { throw 'Living world verification failed.' }
        }
    }
} finally {
    Pop-Location
}
