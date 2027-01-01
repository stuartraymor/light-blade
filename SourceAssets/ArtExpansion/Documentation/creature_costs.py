"""Inventory source GLB geometry, primitive sections and animation payloads.
No engine dependencies. Section counts are glTF primitives, not measured draw calls.
Run this file after rebuilding any creature, including the comparison assets.
"""
import csv
import json
import struct
from pathlib import Path
from collections import Counter

HERE = Path(__file__).resolve().parent
BASE = HERE.parent
ROOT = BASE / 'Creatures'
OUTPUT = HERE / 'CreatureCosts.csv'
PREVIOUS = {
    'CoalWhelp':'WhelpCinder', 'FenHowler':'DiremawDefiant',
    'FenHowler_Low':'DiremawDefiant_Low', 'OssuaryHound':'CarrionFang',
    'Thornwidow':'BroodRegent', 'FrostHowler':'FenHowler',
    'GrieverRot':'GrieverHollow', 'HartBlight':'HartWarden',
    'HartWarden':'HartElder', 'GrieverHollow':'GrieverElder',
    'ShroudVeil':'ShroudElder', 'VesperTalon':'VesperElder',
    'BlackthornLord':'BlackthornElder'
}
CATEGORIES = ('hide','hair','bone','wet','glow','steel','GuardCards')

def metrics(path):
    with path.open('rb') as source:
        magic, version, size, length, tag = struct.unpack('<4sIII4s', source.read(20))
        assert (magic, version, size, tag) == (b'glTF', 2, path.stat().st_size, b'JSON')
        doc = json.loads(source.read(length))
    acc = doc['accessors']
    sections = []
    categories = Counter()
    vertices = masked = 0
    for mesh in doc.get('meshes', []):
        for p in mesh['primitives']:
            assert p.get('mode', 4) == 4
            count = acc[p['indices']]['count']
            assert count % 3 == 0
            tris = count // 3
            vertices += acc[p['attributes']['POSITION']]['count']
            material = doc['materials'][p['material']]
            label = material['name'].rsplit('_', 1)[-1]
            assert label in CATEGORIES
            sections.append((label, tris))
            categories[label] += tris
            if material.get('alphaMode') == 'MASK':
                masked += tris
    animations = doc.get('animations', [])
    durations = []
    channels = keys = 0
    for clip in animations:
        end = max(acc[s['input']]['max'][0] for s in clip['samplers'])
        start = min(acc[s['input']]['min'][0] for s in clip['samplers'])
        durations.append(end-start)
        channels += len(clip['channels'])
        keys += sum(acc[clip['samplers'][c['sampler']]['input']]['count'] for c in clip['channels'])
    triangles = sum(categories.values())
    return {
        'Triangles': triangles,
        'Source vertices': vertices,
        'Source sections': len(sections),
        'Materials used': len(categories),
        'Skin joints': len(doc['skins'][0]['joints']),
        'Clips': len(animations),
        'Summed clip seconds': round(sum(durations), 4),
        'Animation channels': channels,
        'Channel keyframes': keys,
        'GLB bytes': size,
        'Masked triangles': masked,
        **{k+' triangles':categories[k] for k in CATEGORIES},
        'Largest section': max(sections,key=lambda pair:pair[1])[0] if sections else '',
        'Largest section percent': round(100*max(n for _,n in sections)/triangles, 2) if triangles else '',
        'Source sections in order with triangle counts':' | '.join(f'{k} {n}' for k,n in sections),
        'Clips in order with seconds':' | '.join(f"{c['name']} {dur:.3f}" for c,dur in zip(animations,durations))
    }

def write():
    files = {f.stem.removeprefix('SK_'):f for f in ROOT.rglob('SK_*.glb')}
    rows = []
    for folder in ('Wild','Groom','Rot','Revenants'):
        for path in sorted((ROOT/folder).rglob('SK_*.glb')):
            m = metrics(path)
            prior = files.get(PREVIOUS.get(path.stem.removeprefix('SK_')))
            old = metrics(prior) if prior else {}
            delta = m['Triangles']-old['Triangles'] if prior else ''
            row = {
                'Collection':folder, 'Source':path.relative_to(BASE).as_posix(),
                'Type':'Skeletal mesh' if m['Triangles'] else 'Animation only',
                **m,
                'Previous source': prior.relative_to(BASE).as_posix() if prior else '',
                'Previous triangles':old.get('Triangles',''),
                'Triangle change':delta,
                'Triangle change percent':round(100*delta/old['Triangles'],2) if prior else '',
                'Previous source sections':old.get('Source sections',''),
                'Previous joints':old.get('Skin joints',''),
                'Previous clips':old.get('Clips',''),
                'Previous GLB bytes':old.get('GLB bytes','')
            }
            assert sum(row[k+' triangles'] for k in CATEGORIES)==m['Triangles']
            assert bool(m['Triangles'])==bool(prior)
            rows.append(row)
    with OUTPUT.open('w',encoding='utf-8-sig',newline='') as csvfile:
        writer=csv.DictWriter(csvfile,fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    with OUTPUT.open(encoding='utf-8-sig',newline='') as f:
        exported=list(csv.DictReader(f))
    assert len(exported)==len(rows) and all(None not in row for row in exported)
    print(len(rows),'rows',sum(bool(row['Triangles']) for row in rows),'mesh comparisons')

if __name__ == '__main__':
    write()
