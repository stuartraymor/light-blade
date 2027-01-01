"""Final garment and face fitting, preserving all facial morphs and animations."""
import sys,json,struct
from pathlib import Path
root=Path(__file__).resolve().parent
sys.dont_write_bytecode=True
sys.path.extend([str(root/'Portraits'),str(root/'Tailored')])
from refine import protected,refine
from finish import finish

def read(path):
    raw=path.read_bytes()
    end=20+struct.unpack_from('<I',raw,12)[0]
    return json.loads(raw[20:end]),bytearray(raw[end+8:])

def verify(src,dst,expected):
    g,b=read(dst)
    assert g['meshes'][0]['name']==dst.stem
    # Undo only the presentation label in memory, leaving the imported label intact on disk.
    for node in g['nodes']:
        if 'mesh' in node and node.get('name')==dst.stem:
            node['name']=src.stem
    assert protected(g,b)==expected

def build(src):
    dst=root/'Close'/src.name.replace('Tailored','Close')
    g,b=read(src)
    expected=protected(g,b)
    if not dst.exists():
        finish(g,b,src.stem)
        refine(g,b,src.stem)
        assert protected(g,b)==expected
        # Naming is delayed until after geometry verification because node names are hashed.
        for mesh in g['meshes']:
            if mesh.get('name')==src.stem:mesh['name']=dst.stem
        for node in g['nodes']:
            if 'mesh' in node and node.get('name')==src.stem:node['name']=dst.stem
        g['buffers'][0]['byteLength']=len(b)
        j=json.dumps(g,separators=(',',':')).encode()
        j+=b' '*(-len(j)%4)
        dst.parent.mkdir(exist_ok=True)
        with dst.open('xb') as f:
            f.write(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(b),len(j),b'JSON'))
            f.write(j)
            f.write(struct.pack('<I4s',len(b),b'BIN\0'))
            f.write(b)
    verify(src,dst,expected)
    print(dst.name,'verified',flush=True)

if __name__=='__main__':
    paths=sorted((root/'Cast').glob('*Tailored.glb'))
    assert len(paths)==11
    for p in paths:build(p)
