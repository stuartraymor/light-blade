# Review fixed-step 720p captures. Find short brightness reversals and
# large changes for inspection. A moving edge can trigger either metric.
param([string]$Frames = (Join-Path $PSScriptRoot '../Saved/Test'))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore
if (-not ('BladeMotion' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
public static class BladeMotion {
    // At 1/8 scale ignore the HUD, right minimap and bottom action bar.
    // Report the largest 64x64 region whose mean brightness jumps and
    // immediately returns, plus a mean absolute inter-frame difference.
    public static double[] Measure(byte[] a, byte[] b, byte[] c) {
        double max = 0, step = 0, signed = 0;
        int x = 0, y = 0, count = 0;
        for (int j = 12; j < 76; j += 8)
        for (int i = 0; i < 160; i += 8) {
            if (j < 28 && i >= 128) continue;
            int before = 0, after = 0;
            for (int v = j; v < j + 8; v++)
            for (int k = v*160+i; k < v*160+i+8; k++) {
                before += b[k] - a[k];
                after += b[k] - c[k];
                step += Math.Abs(b[k]-a[k]);
                signed += b[k]-a[k];
                count++;
            }
            if (before*after <= 0) continue;
            double reversal = Math.Min(Math.Abs(before),Math.Abs(after))/64.0;
            if (reversal > max) { max = reversal; x = i*8; y = j*8; }
        }
        return new double[] { max, x, y, step/count, signed/count };
    }
}
'@
}

function Read-BladeFrame([string]$path) {
    $file = [IO.File]::OpenRead($path)
    try {
        $decoder = [Windows.Media.Imaging.BitmapDecoder]::Create($file,0,1)
        $frame = $decoder.Frames[0]
        if ($frame.PixelWidth -ne 1280 -or $frame.PixelHeight -ne 720) {
            throw "Expected a 1280x720 frame at $path"
        }
        $scale = [Windows.Media.ScaleTransform]::new(0.125,0.125)
        $small = [Windows.Media.Imaging.TransformedBitmap]::new($frame,$scale)
        $grey = [Windows.Media.Imaging.FormatConvertedBitmap]::new(
            $small,[Windows.Media.PixelFormats]::Gray8,$null,0)
        $pixels = [byte[]]::new(160*90)
        $grey.CopyPixels($pixels,160,0)
        return ,$pixels
    } finally {
        $file.Dispose()
    }
}

foreach ($route in 'Step','Road') {
    $a = $b = $null
    for ($n = 1; $n -le 45; $n++) {
        $c = Read-BladeFrame (Join-Path $Frames ('{0}{1:000}.png' -f $route,$n))
        if ($n -gt 2) {
            $m = [BladeMotion]::Measure($a,$b,$c)
            [pscustomobject]@{
                Route = $route
                Frame = $n-1
                Pulse = [Math]::Round($m[0],2)
                X = $m[1]
                Y = $m[2]
                Change = [Math]::Round($m[3],3)
                BrightnessShift = [Math]::Round($m[4],3)
            }
        }
        $a = $b
        $b = $c
    }
}
