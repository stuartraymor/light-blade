# Native 1280 x 720, default Mend slot 7. Compare the longest continuous
# green run under the icon at two timestamps, then after the effect ends.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
function Measure-MendFill([string]$path) {
 $img=[Drawing.Bitmap]::new((Resolve-Path $path).Path)
 try {
 $best=0
 foreach ($y in 695..700) {
 $run=0
 foreach ($x in 835..894) {
 $c=$img.GetPixel($x,$y)
 if($c.G -gt 155 -and $c.G -gt $c.R+35 -and $c.G -gt $c.B+15) { $run++;$best=[Math]::Max($best,$run) } else { $run=0 }
 }
 }
 return $best
 } finally { $img.Dispose() }
}

$frames = Join-Path $PSScriptRoot '../Saved/Test'
$full = Measure-MendFill "$frames/MendRank2.png"
$fading = Measure-MendFill "$frames/MendFading.png"
$gone = Measure-MendFill "$frames/WardRank2.png"
if ($full -lt 22 -or $fading -lt 3 -or $full - $fading -lt 8 -or $gone -gt 2) {
    throw "Unexpected Mend strip lengths in pixels ($full, $fading, $gone)"
}
Write-Output "Mend strip measured $full, $fading and $gone pixels."
