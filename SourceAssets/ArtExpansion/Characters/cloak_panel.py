"""Generate a coarse cloth panel in glTF meters and a paint transfer table."""
from verify_wardrobe import parse
from pathlib import Path
import numpy as np
import csv

def build():
    folder=Path(__file__).resolve().parent
    g,read=parse(folder/'Kaelen.glb')
    pine=next(p for p in g['meshes'][0]['primitives'] if g['materials'][p['material']]['name']=='pine')
    count=169*66
    p=read(pine['attributes']['POSITION'])[:count].reshape(66,169,3)
    uv=read(pine['attributes']['TEXCOORD_0'])[:count].reshape(66,169,2)
    assert np.allclose(uv[-1,-1],[2,3.6])
    # Preserve matching vertices from the actual render panel.
    grid=p[::5,::6]
    assert grid.shape==(14,29,3)
    with (folder/'CloakSim.obj').open('w',encoding='ascii') as mesh,(folder/'CloakSim.csv').open('w',newline='',encoding='ascii') as table:
        writer=csv.writer(table)
        writer.writerow(['obj_index','pine_local_index','max_distance_cm','wind_weight'])
        mesh.write('o Kaelen_Cloak_Panel\n')
        for row in range(14):
            y=row/13
            free=max(0,(y-.32)/.68)
            weight=free*free*(3-2*free)
            for col in range(29):
                i=row*29+col+1
                writer.writerow([i,row*5*169+col*6,round(34*weight,3),round(weight,5)])
                mesh.write('v %.7f %.7f %.7f\n'%tuple(grid[row,col]))
                mesh.write('vt %.6f %.6f\n'%(col/28,1-y))
        for row in range(13):
            for col in range(28):
                i=row*29+col+1
                for face in ((i,i+1,i+30),(i+30,i+29,i)):
                    mesh.write('f '+' '.join(f'{k}/{k}' for k in face)+'\n')

if __name__=='__main__':build()
