"""Build a local offline comparison tool and one-to-many portrait/UE asset manifest."""
import re,csv,json,struct,hashlib
from pathlib import Path
from collections import defaultdict
from urllib.parse import quote
from PIL import Image
d=Path(__file__).resolve().parent
root=d.parents[2]
lib=root/'Reference Art/Monsters/Individual Portraits'
gallery=d/'Captures/Menagerie'
def csvrows(f):
 with f.open(encoding='utf-8-sig') as stream:return list(csv.DictReader(stream))
targets={r['name'].replace(' ',''):r for r in csvrows(lib/'Index.csv') if r['type']=='Generated portrait'}
models=defaultdict(list)
for kit in ('Wyrms','Beasts','Haunted','Colony'):
 for f in sorted((d.parent/'Creatures'/kit).glob('*.glb')):
  n=f.stem
  if not n.endswith(("IV","V","VI")):continue
  key=re.sub('(Colony|Beast|Haunt|Wyrm)(VI|IV|III|II|V)?$|Crest$|Elder$','',n[3:])
  if key=='AbyssalDemon':key='Demon'
  assert key in targets,key
  with f.open('rb') as h:
   hdr=h.read(20)
   assert hdr[:4]==b'glTF' and int.from_bytes(hdr[8:12],'little')==f.stat().st_size
   g=json.loads(h.read(int.from_bytes(hdr[12:16],'little')))
  tris=sum(g['accessors'][p['indices']]['count']//3 for m in g['meshes'] for p in m['primitives'])
  clips=len(g['animations'])
  assert clips and tris and g['skins']
  src=f.relative_to(d.parent).as_posix()
  path='/Game/LightBlade/ArtExpansion/'+src[:-4]+'/'+n+'/SkeletalMeshes/'+n
  image='Captures/Menagerie/'+n
  models[key].append(dict(name=n,source='../'+src,package=path,full=image+'.png',face=image+'_Face.png',triangles=tris,joints=len(g['skins'][0]['joints']),clips=clips,kit=kit))
assert targets.keys()==models.keys(),targets.keys()-models.keys()
display=[]
ue=defaultdict(list)
for a in csvrows(d/'Unreal.csv'):
 ue[a['Package'].split('.')[0].rsplit('/',1)[0]].append(a)
with (d/'Monsters.csv').open('w',newline='',encoding='utf-8-sig') as out:
 w=csv.writer(out);w.writerow(['Subject','Portrait','Version','GLB','UE mesh','Full capture','Face capture','Triangles','Skin joints','Clips','Verified in UE'])
 for key,r in targets.items():
  entries=sorted(models[key],key=lambda b:(b['name'].endswith('VI'),b['name'].endswith(('WyrmV','BeastV','HauntV','ColonyV')),b['name'].endswith('IV'),b['name'].endswith(('III','Elder')),b['name'].endswith(('II','Crest')),b['name']),reverse=True)
  ref='../../../Reference Art/Monsters/Individual Portraits/'+r['file']
  for i,en in enumerate(entries):
   items=ue[en['package'].rsplit('/',1)[0]]
   hit=[a for a in items if a['Class']=='SkeletalMesh']
   if len(hit)==1:en['package']=hit[0]['Package'].split('.')[0]
   ok=any(a['Class']=='SkeletalMesh' and a['Package'].split('.')[0]==en['package'] and a['Missing materials']=='0' for a in items) and sum(a['Class']=='AnimSequence' for a in items)==en['clips']
   assert (d/ref).is_file() and (d/en['source']).is_file()
   for k in ('full','face'):
    if not (d/en[k]).is_file():print('Awaiting',en[k]);ok=False
    else:
     with Image.open(d/en[k]) as im:im.verify()
   w.writerow([r['name'],ref,'Current' if not i else 'Earlier',*[en[k] for k in ('source','package','full','face','triangles','joints','clips')],ok])
  display.append(dict(title=r['name'],collection=r['collection'],ref=ref,variants=entries))
display.sort(key=lambda x:x['title'])
html="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Light Blade • Creature review</title><style>
*{box-sizing:border-box}body{font:15px/1.45 system-ui;background:#0d1212;color:#e4e3d6;margin:0}main{max-width:1900px;margin:auto;padding:3vw}header,nav,footer,.toolbar{display:flex;gap:12px;align-items:center;flex-wrap:wrap}header{justify-content:space-between}h1{font:normal clamp(32px,4vw,65px) Georgia;margin:.24em 0 .35em}small,figcaption{letter-spacing:.12em;color:#cdb387;font-weight:600}figure{margin:0;min-width:0}figure img{width:100%;display:block;aspect-ratio:1.6;object-fit:contain;background:#070908}figcaption{padding:12px 0;font-size:12px}section{display:grid;grid-template-columns:1fr 1fr;gap:18px;margin:12px 0}button,input,select{font:inherit;border:1px solid #566158;color:#eee6cf;background:#1c2927;padding:9px 14px;border-radius:4px}button{cursor:pointer}button:hover,button[aria-pressed=true]{border-color:#bda471;background:#39423a}a{color:#e9cca0}footer{margin:14px 0}code{overflow-wrap:anywhere;color:#b8c9bf}#tiles{display:grid;grid-template-columns:repeat(auto-fill,minmax(158px,1fr));gap:10px;margin-top:16px}#tiles button{text-align:left;padding:6px;font-size:13px}#tiles img{width:100%;display:block;aspect-ratio:1.6;margin-bottom:5px}#tiles button[hidden]{display:none}hr{border:0;border-top:1px solid #374840;margin:26px 0} @media(max-width:760px){section{grid-template-columns:1fr}nav{gap:6px}}
</style><main>
<header><small>LIGHT BLADE &nbsp; / &nbsp; CREATURE REVIEW</small><nav><a href="Monsters.csv">Mesh inventory</a><a href="Review.html">All captures</a><a href="CreatureIntegration.md">Integration</a></nav></header>
<h1></h1>
<nav><button id="prev" aria-label="Previous monster">←</button><select id="list" aria-label="Creature"></select><button id="next" aria-label="Next monster">→</button><button id="body">Full body</button><button id="detail">Face</button><button id="version">Earlier build</button><button id="compare">Compare with previous</button></nav>
<section><figure><figcaption>INDIVIDUAL REFERENCE</figcaption><a target="_blank"><img alt="Concept portrait"></a></figure><figure><figcaption id="caption"></figcaption><a target="_blank"><img alt="Unreal Engine capture"></a></figure></section>
<footer><a id="glb">Open editable GLB</a><a id="notes">Sculpt notes</a><span id="stats"></span></footer>
<code></code>
<hr><div class="toolbar"><input id="search" type="search" aria-label="Filter roster" placeholder="Search monsters or sets"><span id="count"></span></div><div id="tiles"></div>
</main><script>
const rows=DATA_JSON, el=s=>document.querySelector(s), list=el('#list'), tiles=el('#tiles')
let i=0,ver=0,face=false,compare=false
function change(j){i=(j+rows.length)%rows.length;ver=0;draw()}
function draw(){
 const row=rows[i],v=row.variants[ver]
 const old=row.variants[1],pair=compare && !!old
 el('#compare').hidden=!old
 el('#compare').setAttribute('aria-pressed',pair)
 el('#compare').textContent=pair?'Show reference':'Compare with previous'
 el('figcaption').textContent=pair?'PRIOR BUILD  /  '+old.name.slice(3):'INDIVIDUAL REFERENCE'
 el('figure img').alt=pair?'Prior Unreal capture':'Concept portrait'
 list.selectedIndex=i
 el('h1').textContent=row.title
 el('#notes').href='../Creatures/'+v.kit+'/'+({Haunted:'README_VI.md',Colony:'README_VI.md',Beasts:'VI/README.md'}[v.kit]||'README.md')
 el('#version').hidden=row.variants.length<2
 el('#version').textContent=ver===row.variants.length-1?'Current build':'Earlier build'
 el('#caption').textContent='UNREAL ENGINE 5.9  /  '+(ver?'EARLIER '+ver:'CURRENT')+'  /  '+(face?'FACE':'FULL BODY')
 for(const [k,img] of document.querySelectorAll('figure img').entries()){
  img.src=img.parentElement.href=k===0?(pair?(face?old.face:old.full):row.ref):(face?v.face:v.full)
 }
 el('#stats').textContent=v.name.slice(3)+'  /  '+v.triangles.toLocaleString()+' triangles · '+v.joints+' joints · '+v.clips+' clips'
 el('code').textContent=v.package
 el('#glb').href=v.source
 el('#body').setAttribute('aria-pressed',!face)
 el('#detail').setAttribute('aria-pressed',face)
 Array.from(tiles.children).forEach((b,k)=>b.setAttribute('aria-pressed',k===i))
}
rows.forEach((r,k)=>{
 list.add(new Option(r.title,k))
 const b=document.createElement('button'),img=new Image()
 img.loading='lazy';img.src=r.variants[0].full;img.alt=''
 b.append(img,r.title);b.onclick=()=>{change(k);window.scrollTo(0,0)}
 tiles.append(b)
})
el('#prev').onclick=()=>change(i-1);el('#next').onclick=()=>change(i+1)
list.onchange=()=>change(list.selectedIndex)
el('#detail').onclick=()=>{face=true;draw()};el('#body').onclick=()=>{face=false;draw()}
el('#compare').onclick=()=>{compare=!compare;ver=0;draw()}
el('#version').onclick=()=>{compare=false;ver=(ver+1)%rows[i].variants.length;draw()}
el('#search').oninput=()=>{let n=0;Array.from(tiles.children).forEach((b,k)=>{let r=rows[k];b.hidden=!(r.title+' '+r.collection+' '+r.variants[0].kit).toLowerCase().includes(el('#search').value.toLowerCase().trim());if(!b.hidden)n++});el('#count').textContent=n+' of '+rows.length+' portraits'}
document.addEventListener('keydown',e=>{if(['SELECT','INPUT'].includes(e.target.tagName))return;if(e.key==='ArrowLeft')change(i-1);if(e.key==='ArrowRight')change(i+1)})
el('#search').oninput();change(Math.max(0,rows.findIndex(r=>r.title===(decodeURIComponent(location.hash.slice(1))||'Horned Rootcoil'))))
</script></html>"""
(d/'MonsterReview.html').write_text(html.replace('DATA_JSON',json.dumps(display)),encoding='utf8')
print(len(display),'subjects',sum(len(x) for x in models.values()),'builds')
