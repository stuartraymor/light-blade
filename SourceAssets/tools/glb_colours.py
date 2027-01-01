"""Lists models whose first colour layer is blank white while the real one sits second. Usage: glb_colours.py <glb...>"""
import json,struct,sys,numpy as np
for g in sys.argv[1:]:
    b=open(g,'rb').read();n=struct.unpack('<I',b[12:16])[0];j=json.loads(b[20:20+n]);B=b[28+n:];bad=ok=no=0
    for m in j['meshes']:
        for p in m['primitives']:
            if 'COLOR_0' not in p['attributes']: no+=1;continue
            a=j['accessors'][p['attributes']['COLOR_0']];v=j['bufferViews'][a['bufferView']];d=np.frombuffer(B,{5126:'f4',5123:'u2',5121:'u1'}[a['componentType']],a['count']*(4 if a['type']=='VEC4' else 3),v.get('byteOffset',0)+a.get('byteOffset',0))
            if d.min()==d.max(): bad+=1
            else: ok+=1
    print(g.split('samples/')[-1],'blank',bad,'good',ok,'none',no,'textures',len(j.get('images',[])))
