"""Rebuild the offline concept library and check image integrity."""
import csv,hashlib,re,os
from pathlib import Path
from html import escape
from PIL import Image
root=Path(__file__).resolve().parents[3]
mon=root/'Reference Art/Monsters'
out=mon/'Individual Portraits'
def sources(p):
 g,n=p.parent.name,p.stem
 m='Monsters/'
 c='Combat/'
 if g=='Dusk':return [m+'Dark Forest Creature Group.jpeg']
 if g=='Moonlit':return [m+'Moonlit Antlered Horde.jpg']
 if g in ('Horrors','Undead'):return [m+n+'.jpg']
 if g in ('Lantern Road','Encounters'):
  lines=(p.parent/'Sources.txt').read_text(encoding='utf-8-sig').splitlines()
  lookup=dict(line.split(' | Reference Art/',1) for line in lines if ' | Reference Art/' in line)
  return [lookup[p.name]]
 if g=='Rootcoil':return [m+'Rootcoil Serpent Group.jpeg']
 if g=='Woodland':return [m+('Dark ' if n in ('Timber Golem','Spore Crawler') else '')+'Forest Creature Group.jpeg']
 if g=='Pack':return {'CoalWhelp':[m+'Dark Forest Creature Group.jpeg',m+'Moonlit Antlered Horde.jpg'],'ThornbackCat':[m+'Forest Creature Group.jpeg'],'OssuaryHound':[m+'Moonlit Antlered Horde.jpg']}[n]
 if g=='Legends':return [{'Wolf Demon':c+'Water Sword against the Wolf Demon.jpg','Corrupted Knight':'Characters/Corrupted Knight.jpeg','Winged Gargoyle':m+'Dark Forest Creature Group.jpeg','Veiled Ruin Wraith':m+'Veiled Ruin Wraith.jpg'}[n]]
 if g=='Crawlers':return [m+'Spiders and Centipedes.jpeg']+([] if 'Centipede' in n else [c+('Swordsman' if 'Crown' in n else 'Mage')+' versus Giant Spider.jpeg'])
 if g=='Whisperfang':return [m+'Whisperfang Horde.jpg']
 if n=='Horned Demon':return [c+'Water Blade against Horned Demon.jpg']
 if g=='Titans':return [c+'Party versus '+('Dragon' if 'dragon' in n.lower() else 'Demon')+'.jpeg']
 raise ValueError(p)
def rel(p):return Path(os.path.relpath(p,out)).as_posix()
rows=[]
seen=set()
for p in sorted(out.glob('*/*.png'))+sorted(mon.glob('*.jp*g')):
 with Image.open(p) as im:
  w,h=im.size
  im.load()
 typ='Generated portrait' if p.parent!=mon else ('Original scene' if any(k in p.name for k in ('Group','Horde','Centipedes')) else 'Original portrait')
 src=[mon.parent/s for s in sources(p)] if p.parent!=mon else []
 assert all(s.is_file() for s in src)
 digest=hashlib.sha256(p.read_bytes()).hexdigest()
 assert digest not in seen
 seen.add(digest)
 name=re.sub('([a-z])([A-Z])',r'\1 \2',re.sub('^[0-9]+_','',p.stem).replace('_',' '))
 rows.append([name,typ,p.parent.name if src else typ+'s',rel(p),w,h,'|'.join(map(rel,src)),digest])
with (out/'Index.csv').open('w',newline='',encoding='utf8') as f:
 writer=csv.writer(f)
 writer.writerow(['name','type','collection','file','width','height','sources','sha256'])
 writer.writerows(rows)
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Light Blade • Monster references</title><style>
body{margin:5vw;background:#101514;color:#f4e8ca;font:16px/1.5 system-ui}h1,h2{font:normal 2em Georgia}h1{font-size:clamp(36px,5vw,78px);margin:.2em 0}small,a{color:#c9b687}p{max-width:74ch;color:#c0c9bf}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,365px),1fr));gap:24px}article{background:#1c2421;padding-bottom:16px}img{width:100%;display:block;margin-bottom:15px}article div{padding:0 18px}strong{font:1.45em Georgia}input{padding:14px;width:min(80%,490px);font:inherit;background:#202925;color:white;border:1px solid #857959}article a{display:block;font-size:.9em}article:hover{outline:1px solid #b8995c}[hidden]{display:none}button{cursor:pointer;background:#303b36;color:#f4e8ca;border:1px solid #877451;padding:9px 15px;margin:12px 0 0;font:inherit}button:hover,button:focus-visible{background:#485247}dialog{width:94vw;max-width:2000px;color:#f4e8ca;background:#151b19;border:1px solid #827459;padding:1.4vw}dialog::backdrop{background:#010605ee}dialog header{display:flex;justify-content:space-between;gap:10px;align-items:center;margin:0 0 15px}dialog header button{margin:0}dialog section{grid-template-columns:1fr 1fr;gap:14px}dialog img{max-height:70vh;object-fit:contain}dialog a{display:block}dialog strong{font-size:1.2em}dialog select{font:inherit;color:#f4e8ca;background:#26352c;padding:5px;max-width:40vw}@media(max-width:730px){dialog section{grid-template-columns:1fr}dialog img{max-height:31vh}dialog header{flex-wrap:wrap}dialog select{max-width:85vw}}</style>
<small>LIGHT BLADE &nbsp; / &nbsp; ART DIRECTION</small><h1>Monster references</h1>
<p>Open a portrait at full resolution or follow the source links to compare its silhouette and anatomy. Generated portraits interpret details obscured in the originals. Use the originals to settle design differences. For in-engine appearance see the <a href="../../../SourceAssets/ArtExpansion/Documentation/Review.html">Unreal captures</a>.</p>
<input type="search" aria-label="Search" placeholder="Search creatures, collections or sources"> &nbsp; <a href="Index.csv">CSV index</a>"""
groups=sorted(dict.fromkeys(r[2] for r in rows),key=lambda g:0 if g in ("Dusk","Lantern Road","Encounters","Moonlit","Horrors","Undead") else 1)
page+='<p>'+' &nbsp; '.join(f'<a href="#{g.replace(" ","-")}">{g} ({sum(1 for row in rows if row[2]==g)})</a>' for g in groups)+'</p>'
for group in groups:
 page+=f'<div class="group"><h2 id="{group.replace(" ","-")}">{group}</h2><section>'
 for name,typ,g,path,w,h,src,digest in rows:
  if g!=group:continue
  page+=f'<article><a href="{path}"><img loading="lazy" src="{path}" alt="{name}"></a><div><strong>{name}</strong><br><small>{typ} &nbsp; {w} × {h}</small>'
  for s in src.split('|') if src else []:page+=f'<a href="{s}">Source · {Path(s).name}</a>'
  if src:page+=f'<a class="mesh" href="../../../SourceAssets/ArtExpansion/Documentation/MonsterReview.html#{name}">Compare with UE mesh</a><button type="button" class="compare">Compare with original</button>'
  page+='</div></article>'
 page+='</section></div>'
page+="""
<dialog aria-label="Source comparison"><header><strong></strong><select aria-label="Original reference"></select><button onclick="this.closest('dialog').close()">Close &times;</button></header>
<section><a><img alt="Generated portrait">Open portrait &nearr;</a><a><img alt="Original artwork">Open original &nearr;</a></section></dialog>
<script>
const pane=document.querySelector('dialog'),menu=pane.querySelector('select'),views=pane.querySelectorAll('a')
function show(i,url){views[i].href=url;views[i].querySelector('img').src=url}
menu.onchange=()=>show(1,menu.value)
document.querySelectorAll('.compare').forEach(btn=>btn.onclick=()=>{
 const card=btn.closest('article')
 pane.querySelector('strong').textContent=card.querySelector('strong').textContent
 show(0,card.querySelector('a').href)
 menu.replaceChildren()
 card.querySelectorAll('div a:not(.mesh)').forEach(a=>menu.add(new Option(a.textContent,a.href)))
 menu.onchange();pane.showModal()
})
document.querySelector('input').oninput=e=>{let q=e.target.value.toLowerCase().trim();document.querySelectorAll('.group').forEach(g=>{g.querySelectorAll('article').forEach(a=>a.hidden=!(g.querySelector('h2').textContent+' '+a.textContent).toLowerCase().includes(q));g.hidden=!g.querySelector('article:not([hidden])')})}</script></html>"""
(out/'Gallery.html').write_text(page,encoding='utf8')
(out/'README.md').write_text(f"""# Light Blade monster reference library

Open [Gallery.html](Gallery.html) for comparison or read [Index.csv](Index.csv) for automated use. All paths in the CSV are relative to this directory. Split multiple sources at the vertical bar. SHA-256 values refer to the image file itself.

The {len(rows)-12} generated portraits are standalone visual interpretations. The 12 original monster images remain unchanged in the parent directory. Refer to the source images for canonical design and to the Unreal review for actual game assets. Preserve the Reference Art directory structure when sharing. Collection and portrait names are working labels.
""",encoding='utf8')
print(len(rows),'verified images')


