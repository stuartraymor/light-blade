# Look for small, short-lived dark or bright gaps around moving silhouettes.
# Always inspect the actual film. A genuine detail can also trip this test.
param([Parameter(Mandatory)][string[]]$Labels)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore
if (-not ('BladeEdgeMotion' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
public static class BladeEdgeMotion {
    // Keep the same rectangle across filters. The first two regions contain
    // the charging wolf and the spider. The third samples the windy Vale.
    public static int[] Count(byte[] a, byte[] b, byte[] c, int left, int top, int right, int bottom) {
        int impulse=0, isolated=0, variation=0;
        for (int v=top; v<bottom; v++)
        for (int i=v*1280+left; i<v*1280+right; i++) {
            int delta=b[i]-a[i], next=b[i]-c[i];
            variation+=Math.Abs(delta);
            if (delta*next<=0 || Math.Min(Math.Abs(delta),Math.Abs(next))<24) continue;
            impulse++;
            int sign=Math.Sign(delta);
            int hits=0;
            for (int j=-1280; j<=1280; j+=1280)
                for (int k=-1; k<=1; k++)
                    if ((b[i]-b[i+j+k])*sign>14) hits++;
            if (hits>=6) isolated++;
        }
        return new int[] {impulse,isolated,variation};
    }
}
'@
}
function Read-EdgeMotionFrame([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    try {
        $frame = [Windows.Media.Imaging.BitmapDecoder]::Create($stream,0,1).Frames[0]
        if ($frame.PixelWidth -ne 1280 -or $frame.PixelHeight -ne 720) { throw "Unexpected size for $Path" }
        $grey = [Windows.Media.Imaging.FormatConvertedBitmap]::new(
            $frame,[Windows.Media.PixelFormats]::Gray8,$null,0)
        $pixels = [byte[]]::new(1280*720)
        $grey.CopyPixels($pixels,1280,0)
        return ,$pixels
    } finally { $stream.Dispose() }
}
foreach ($label in $Labels) {
    $folder = Join-Path $PSScriptRoot "../Saved/FieldRuns/$label"
    foreach ($scene in 'Step','Road') {
        $a = $b = $null
        $areas = if ($scene -eq 'Road') {
            @{Wolf=@(175,302,509,464); Spider=@(850,300,1180,464)}
        } else {
            @{Grass=@(20,360,376,594)}
        }
        for ($n=1; $n -le 45; $n++) {
            $c = Read-EdgeMotionFrame (Join-Path $folder ('{0}{1:000}.png' -f $scene,$n))
            if ($n -gt 2) {
                foreach ($entry in $areas.GetEnumerator()) {
                    $l,$t,$r,$d = $entry.Value
                    $stats = [BladeEdgeMotion]::Count($a,$b,$c,$l,$t,$r,$d)
                    [pscustomobject]@{
                        Label=$label
                        Area=$entry.Key
                        Frame=$n-1
                        Pulses=$stats[0]
                        Isolated=$stats[1]
                        MeanChange=[Math]::Round($stats[2]/(($r-$l)*($d-$t)),3)
                    }
                }
            }
            $a=$b
            $b=$c
        }
    }
}
