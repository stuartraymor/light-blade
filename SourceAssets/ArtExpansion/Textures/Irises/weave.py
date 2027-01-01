"""Bake authored radial iris pigmentation in the disc UV space used by Wild/pelt.py."""
from pathlib import Path
import numpy as np
from PIL import Image
dest=Path(__file__).resolve().parent
size=1024
v,u=np.mgrid[:size,:size].astype('f')
x=((u+.5)/size-.5)/.32
y=((v+.5)/size-.5)/.32

def smooth(a,b,t):
    m=np.clip((t-a)/(b-a),0,1)
    return m*m*(3-2*m)

def iris(name,hue,outer,slit,diameter,seed,spider=False):
    # Horizontal and vertical radii map the narrow eyelids of each canine.
    X=x/(1 if spider else 1.14)
    Y=y/(1 if spider else .83)
    p=np.sqrt((X/slit)**2+Y**2)
    R=np.hypot(X,Y)
    theta=np.arctan2(Y,X)
    rng=np.random.default_rng(seed)
    angle=theta+.062*np.sin(R*14+theta*4)+.026*np.sin(theta*15+R*7)
    radii=np.zeros_like(R)
    for f in [17,33,59,97,135,178,243,311]:
        radii+=np.sin(f*angle+2.5*np.sin(R*8+f*2)+rng.uniform(-3,3))*np.sqrt(30/f)
    limbus=diameter+.006*np.sin(theta*17)+.004*np.cos(theta*25)
    bands=.67+.136*radii+.097*np.cos(R*56+angle*3)+.042*np.sin(R*146+radii)
    pupil=.375 if spider else .418
    collarette=np.exp(-((p-pupil-.044-.018*np.cos(9*theta))/.073)**2)
    granules=rng.standard_normal(R.shape).astype('f')*.047
    glare=smooth(-.21,.48,Y)
    # Preserve warm/cold colour identity without clipped highlights on the eye perimeter.
    tint=smooth(.25,limbus,R)[...,None]
    pigment=np.array(hue,dtype='f')*(1-tint)+np.array(outer,dtype='f')*tint
    color=pigment*np.clip(.11+bands*.91+collarette*.34+granules,.12,1.12)[...,None]
    color+=np.array([26,19,11])*collarette[...,None]
    color*=.86+.22*glare[...,None]
    socket=np.array([15,12,13],dtype='f')+np.exp(-((R-limbus-.076)/.093)**2)[...,None]*np.array([16,10,8])
    body=smooth(pupil-.016,pupil+.021,p)*(1-smooth(limbus-.102,limbus+.019,R))
    pixel=socket*(1-body[...,None])+color*body[...,None]
    # A dark slit with a soft optical shoulder. Actual scene lighting supplies highlights.
    pixel*=1-.67*(1-smooth(pupil-.075,pupil,p))[...,None]
    path=dest/('T_Iris_'+name+'.png')
    img=Image.fromarray(np.clip(pixel,0,255).astype('uint8'))
    img.save(path,compress_level=6)
    assert np.max(pixel[size//2,size//2])<10
    assert np.max(pixel[:22])<36
    print(path.name, img.size)
if __name__=='__main__':
    iris('Amber',[255,188,72],[143,53,14],.48,.856,189)
    iris('Ember',[255,117,28],[137,28,8],.53,.807,293)
    iris('Glacier',[127,221,248],[39,81,103],.71,.852,514)
    iris('Garnet',[237,71,34],[96,17,10],.939,.748,321,True)

