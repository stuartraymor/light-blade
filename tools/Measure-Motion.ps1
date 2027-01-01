# Compare consecutive gameplay frames. Ignore edge HUD and require a reversal
# over two frames to distinguish transient flashes from sustained changes.
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class MotionAudit {
    static byte[] Read(string path) {
        using(var bmp = new Bitmap(path)) {
            if(bmp.Width!=1280 || bmp.Height!=720) throw new Exception(path);
            var area = new Rectangle(0,110,1280,510);
            var bits = bmp.LockBits(area,ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            byte[] raw = new byte[bits.Stride * area.Height];
            Marshal.Copy(bits.Scan0,raw,0,raw.Length);
            bmp.UnlockBits(bits);
            byte[] y = new byte[area.Width*area.Height];
            for(int i=0,j=0;i<y.Length;i++,j+=4)
                y[i]=(byte)((raw[j]*19 + raw[j+1]*183 + raw[j+2]*54)>>8);
            return y;
        }
    }
    public static void Check(string root, string tag) {
        byte[] a=null,b=null;
        double peakJump=0, peakFlash=0, totalFlash=0;
        int worst=0;
        for(int f=1;f<=45;f++) {
            var c=Read(Path.Combine(root,tag+f.ToString("000")+".png"));
            if(b!=null) {
                int delta=0, count=0;
                for(int i=0;i<c.Length;i++) {
                    delta+=c[i]-b[i];
                    if(a!=null && Math.Abs(a[i]-c[i])<=8 && Math.Abs(b[i]-c[i])>=48) count++;
                }
                peakJump=Math.Max(peakJump,Math.Abs((double)delta/c.Length));
                double pct=100.0*count/c.Length;
                if(pct>peakFlash) { peakFlash=pct; worst=f-1; }
                totalFlash+=pct;
            }
            a=b; b=c;
        }
        Console.WriteLine("{0} peak mean brightness jump {1:F2}/255, transient pixels mean {2:F3}% peak {3:F3}% at {4}",tag,peakJump,totalFlash/43,peakFlash,worst);
    }
}
"@
foreach ($name in 'Step','Road') {
    [MotionAudit]::Check((Resolve-Path "$PSScriptRoot/../Saved/Test").Path,$name)
}
