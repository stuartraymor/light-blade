"""Build a local, offline index of the original Unreal captures."""
from pathlib import Path
from html import escape
base=Path(__file__).resolve().parent
images=base/'Captures'
rows=[]
for group in [images/n for n in ('Menagerie','Dread','Faces','Hunt','Cast','Feral','Wildlands','Showcase','Trades','Valley','Roster')]+[images]:
 panels=[]
 for f in sorted(group.glob('*.png'),key=lambda p:({'Meadow':0,'Snarl':1,'TravellingKit':2,'SK_DiremawDefiant':0,'KaelenTrail':1}.get(p.stem,3),p.stem)):
  url=f.relative_to(base).as_posix()
  label=escape(f.stem.replace('SK_','').replace('_',' '))
  panels.append(f'<a href="{url}" target="_blank"><img src="{url}" loading="lazy" alt="{label}"><span>{label}</span></a>')
 if panels:rows.append('<h2>'+escape(group.name if group!=images else 'Environment and early group studies')+'</h2><section>'+''.join(panels)+'</section>')
(base/'Review.html').write_text("""<!doctype html><html lang="en"><meta charset="utf-8">
<title>Light Blade | Art review</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
body{background:#121719;color:#f0eddc;font:16px/1.5 system-ui;margin:5vw} main{max-width:1600px;margin:auto}
h1,h2{font:normal clamp(2rem,5vw,4rem) Georgia;margin:0}h2{font-size:1.8rem;margin:2em 0 .65em}
p{max-width:74ch;color:#b8c3bf}small{letter-spacing:.16em;color:#d9b478}
section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,370px),1fr));gap:1.3em}
a{color:#e8d0a7;text-decoration:none}section a{background:#202a2c;max-width:780px}a:hover{outline:1px solid #bba078}
img{width:100%;display:block;aspect-ratio:1.6}span{display:block;padding:.7em 1em}
</style><main><small>LIGHT BLADE &nbsp; / &nbsp; UNREAL ENGINE 5.9</small><h1>Art review</h1>
<p>These are offscreen Unreal scene captures of the imported assets. Open any frame to inspect it at full size. The temporary review scene uses its own lights. Static frames do not establish gameplay performance or animation quality.</p>
<a href="MonsterReview.html">Compare 53 monsters</a> &nbsp; &middot; &nbsp; <a href="../../../Reference%20Art/Monsters/Individual%20Portraits/Gallery.html">Monster references</a> &nbsp; &middot; &nbsp; <a href="Inventory.csv">Asset inventory</a> &nbsp; · &nbsp; <a href="Unreal.csv">UE package audit</a> &nbsp; · &nbsp; <a href="../../../ART_EXPANSION_HANDOFF.md">Integration notes</a>""" + ''.join(rows)+'</main></html>',encoding='utf8')

