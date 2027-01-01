# Run after test-living.bat on six stationary 1280x720 Greenvale shots.
# Keep this separate from the movement suite: two real-time samples can
# occasionally land on equal points in the flame's cycle.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function Get-PatchLuma([Drawing.Bitmap]$Frame, [int]$X, [int]$Y) {
    $sum = 0.0
    for ($row = $Y; $row -lt $Y + 46; $row += 2) {
        for ($col = $X; $col -lt $X + 16; $col += 2) {
            $pixel = $Frame.GetPixel($col, $row)
            $sum += .2126 * $pixel.R + .7152 * $pixel.G + .0722 * $pixel.B
        }
    }
    return $sum / (23 * 8)
}

$shots = foreach ($name in 'InsideNight', 'InsideNightB', 'InsideNightC', 'InsideNightD', 'InsideNightE', 'InsideNightF') {
    $frame = [Drawing.Bitmap]::FromFile((Join-Path $PSScriptRoot "../Saved/Test/$name.png"))
    try {
        if ($frame.Width -ne 1280 -or $frame.Height -ne 720) { throw "$name has unexpected dimensions" }
        # Two fixed brick reveals clear of the moving hero, and a door
        # outside the pool to reject a global exposure change.
        [pscustomobject]@{
            LeftBrick = Get-PatchLuma $frame 535 327
            RightBrick = Get-PatchLuma $frame 698 325
            Door = Get-PatchLuma $frame 1160 115
        }
    } finally {
        $frame.Dispose()
    }
}
$ordered = $shots | Sort-Object { $_.LeftBrick + $_.RightBrick }
$left = $ordered[-1].LeftBrick - $ordered[0].LeftBrick
$right = $ordered[-1].RightBrick - $ordered[0].RightBrick
$door = $ordered[-1].Door - $ordered[0].Door
'Hearth luma changes (0-255), left {0:F2}, right {1:F2}, door {2:F2}' -f $left, $right, $door
if ($left * $right -le 0 -or [Math]::Min([Math]::Abs($left), [Math]::Abs($right)) -lt 2 + [Math]::Abs($door)) {
    throw 'No clear local pulse in this pair. Inspect the camera and sample another phase.'
}
