"""Reduced Kaelen. Uses the same pattern as the hero, with cheaper tessellation and merged dyes."""
from pathlib import Path
import numpy as np
import wardrobe as w

def build():
    w.out=Path(__file__).resolve().parent/'Distance'
    w.out.mkdir(exist_ok=True)
    w.label='KaelenFar'
    w.load('hero')
    w.label='Kaelen'
    w.inherit()
    w.label='KaelenFar'
    original=w.patch
    counters={}
    def coarse(name,bone,fun,m=24,n=12,reps=(1,1),rev=False):
        counters[name]=counters.get(name,0)+1
        if name=='brows' and counters[name]%5:return
        if n==1 and name in ('thread','pine'):return
        if m==10 and n==6 and name=='latten':return
        if m==168 and n==65:
            m,n=38,13
        elif m==80 and n==42:
            m,n=24,12
        else:
            m=max(4,m//2)
            n=max(1,n//3)
        original(name,bone,fun,m,n,reps,rev)
    w.patch=coarse
    w.traveller()
    # Dyes are multiplied into the vertex colors before merging sections.
    destination={'hide':'pack','wool':'pine','metal':'plate','hair':'brows','skin':'skin','eye':'eyes'}
    new={}
    for name,parts in w.groups.items():
        rgb,kind=w.palette[name]
        target=destination[kind]
        for p,n,u,c,j,s,i in parts:
            c[:,:3]*=np.array(rgb)
            new.setdefault(target,[]).append((p,n,u,c,j,s,i))
    w.groups=new
    for kind,name in destination.items():w.palette[name]=((1.,1.,1.),kind)
    w.save()

if __name__=='__main__':build()
