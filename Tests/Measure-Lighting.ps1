# Spot isolated black pixels on vegetation in matched 720p field studies.
# Real silhouette edges can also qualify. Always inspect the native frames.
param([Parameter(Mandatory)][string]$Frames, [switch]$Motion)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore
if (-not ('BladeSpecks' -as [type])) {
    Add-Type -TypeDefinition @'
public static class BladeSpecks {
    public static int[] Measure(byte[] y, bool night) {
        int specks=0, dark=0, total=0, brightness=0;
        for(int j=night?285:320; j<596; j++)
        for(int i=4; i<1276; i++) {
            if(i>=395 && i<800) continue;  // Kaelen, equipment and centre view
            int k=j*1280+i;
            total++;
            brightness+=y[k];
            if(y[k]>12) continue;
            dark++;
            // A dark surface or the continuous edge of a trunk should have
            // at least one neighbour along the same axis at a similar value.
            int floor=y[k]+28;
            if((y[k-2]>floor && y[k+2]>floor) || (y[k-2560]>floor && y[k+2560]>floor))
                specks++;
        }
        return new int[]{specks,dark,total,brightness};
    }
}
'@
}
$scenes = if ($Motion) { 'Step','Road' } else { 'Vale','Road' }
$variants = if ($Motion) {
    1..45 | ForEach-Object { '{0:000}' -f $_ }
} else { '','Split','NoAO','Unshadowed','Natural','Responsive','Fine','Raw' }
foreach ($scene in $scenes) {
    foreach ($variant in $variants) {
        $name = "$scene$variant"
        if ($variant -in 'Natural','Responsive','Fine' -and !(Test-Path (Join-Path $Frames "$name.png"))) { continue }
        $stream = [IO.File]::OpenRead((Join-Path $Frames "$name.png"))
        try {
            $frame = [Windows.Media.Imaging.BitmapDecoder]::Create($stream,0,1).Frames[0]
            if ($frame.PixelWidth -ne 1280 -or $frame.PixelHeight -ne 720) { throw "Unexpected size for $name" }
            $grey = [Windows.Media.Imaging.FormatConvertedBitmap]::new(
                $frame,[Windows.Media.PixelFormats]::Gray8,$null,0)
            $pixels = [byte[]]::new(1280*720)
            $grey.CopyPixels($pixels,1280,0)
            $stats = [BladeSpecks]::Measure($pixels, ($scene -eq 'Road'))
            [pscustomobject]@{
                Scene = $scene
                Frame = $name
                Specks = $stats[0]
                Dark = $stats[1]
                Mean = [Math]::Round($stats[3]/$stats[2],1)
            }
        } finally {
            $stream.Dispose()
        }
    }
}
