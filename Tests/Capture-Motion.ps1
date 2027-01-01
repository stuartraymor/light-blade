# Preserve both native 45-frame runs together with their measurements.
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [ValidateSet('Default','FastHistory','StaticHistory','EngineHistory','MotionHistory','FXAA')][string]$Filter='Default'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$folder = Join-Path $root "Saved/FieldRuns/$Label"
if (Test-Path -LiteralPath $folder) { throw "Choose another label to preserve $folder" }
if (Get-Process -Name 'UnrealEditor*','LightBlade*' -ErrorAction SilentlyContinue) {
    throw 'A game or editor is already running.'
}
& "$root/test-motion.bat" roads $Filter *> "$root/Saved/motion-check.log"
if ($LASTEXITCODE) {
    Get-Content "$root/Saved/motion-check.log" -Tail 12
    throw 'Unverified motion capture. Check Saved/motion.log.'
}
New-Item -Path $folder -ItemType Directory | Out-Null
Copy-Item -LiteralPath "$root/Saved/motion.log" -Destination $folder
foreach ($name in 'Step','Road') {
    foreach ($index in 1..45) {
        $frame = '{0}{1:000}.png' -f $name,$index
        Copy-Item -LiteralPath "$root/Saved/Test/$frame" -Destination $folder
    }
}
$rows = & "$PSScriptRoot/Measure-Motion.ps1" -Frames $folder
$rows | Export-Csv -LiteralPath "$folder/changes.csv"
& "$PSScriptRoot/Measure-Lighting.ps1" -Frames $folder -Motion | Export-Csv -LiteralPath "$folder/edges.csv"
Copy-Item -LiteralPath "$PSScriptRoot/motion-viewer.html" -Destination "$folder/index.html"
foreach ($name in 'Step','Road') {
    $rows | Where-Object Route -eq $name | Sort-Object Pulse -Descending | Select-Object -First 3 | Format-Table
}
Write-Output "Open $folder/index.html to inspect the 90 native frames."
