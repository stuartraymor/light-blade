"""Read linear RGB samples and compare wrap-edge steps to interior steps."""
from generate import names,out,N
from PIL import Image
import numpy as np
for name in names:
    for tag in ('N','CRD'):
        with Image.open(out/f'T_{name}_{tag}.png') as png:
            assert png.size==(N,N) and png.mode=='RGB'
            a=np.asarray(png,dtype=np.float32)/255
        edges=[]
        for axis in (0,1):
            seam=np.abs(a.take(0,axis)-a.take(-1,axis)).mean()
            baseline=np.abs(np.diff(a,axis=axis)).mean()
            edges.append(float(seam/baseline))
        info=''
        if tag=='N':
            error=np.max(np.abs(np.linalg.norm(2*a-1,axis=-1)-1))
            assert error<.007 and a[:,:,2].min()>.5
            info=f'unit error {error:.4f}'
        else:
            means=a.mean(axis=(0,1),dtype=np.float64)
            assert abs(means[2]-.65)<.001
            info=f'means {means.round(4)}'
        print(name,tag,'edge ratios',np.round(edges,3),info)
        assert max(edges)<1.8
