{
const $=s=>document.querySelector(s);
const repo='stuartraymor/light-blade',file='LightBlade-Setup.exe';
const still=matchMedia('(prefers-reduced-motion: reduce)').matches;

// Download button: on as soon as the latest release holds the installer.
const live=tag=>{
  for(const old of document.querySelectorAll('[data-get]')){
    const a=document.createElement('a');
    a.className='get';a.dataset.get='';
    a.href=`https://github.com/${repo}/releases/latest/download/${file}`;
    const b=document.createElement('b'),s=document.createElement('span');
    b.textContent='Download for Windows';
    s.textContent=tag?`Latest release, ${tag}`:'Latest release';
    a.append(b,s);old.replaceWith(a);
  }
};
if(document.documentElement.dataset.live==='true')live('');
fetch(`https://api.github.com/repos/${repo}/releases/latest`,{headers:{Accept:'application/vnd.github+json'}})
  .then(r=>r.ok?r.json():null)
  .then(r=>{if(r&&(r.assets||[]).some(a=>a.name===file&&a.state==='uploaded'))live(r.tag_name)})
  .catch(()=>{});

// Row of choices
const pick=(box,list,show)=>{
  list.forEach((it,i)=>{
    const b=document.createElement('button');
    b.type='button';b.textContent=it.name;b.setAttribute('aria-pressed',i===0);
    b.onclick=()=>{for(const o of box.children)o.setAttribute('aria-pressed',o===b);show(it)};
    box.append(b);
  });
};

// Day and night
const wipe=$('#wipe'),time=$('#time');
const slide=()=>wipe.style.setProperty('--x',time.value+'%');
time.addEventListener('input',slide);slide();
pick($('#places'),[
  {name:'Hearthhaven',id:'haven',text:'The training square, before and after the braziers are lit.'},
  {name:'Lanternwood gate',id:'gate',text:'The palisade at the edge of the wood. The guards keep the lamps burning.'},
  {name:'Frostmere',id:'frost',text:'The main street of the mountain town, under the great arch.'},
  {name:'Blackthorn Moor',id:'moor',text:'Sunset on the moor road, and what is standing beside it once the light is gone.'},
  {name:'Whisperfang',id:'wood',text:'The heart of the forest. Even at noon very little sun reaches the ground.'}
],p=>{
  const [d,n]=wipe.querySelectorAll('img');
  d.src=`img/game-${p.id}-day.webp`;n.src=`img/game-${p.id}-night.webp`;
  d.alt=`${p.name} by day`;n.alt=`${p.name} at night`;
  $('#placeText').textContent=p.text;
});

// Elements
const stage=$('#stage'),seen={fire:stage.querySelector('img')};
const powers=[
  {name:'Fire',id:'fire',el:'#ff9a3d',alt:'A swordsman swings a burning blade in a great arc at a wolf demon',text:'A burning arc that lights the trees around you. Press 9 in a fight to change element. It changes your sword and your magic together.'},
  {name:'Water',id:'water',el:'#55cfff',alt:'A swordsman sweeps a blade of water at a wolf demon in the rain',text:'A long, sweeping cut that follows your blade like a wave.'},
  {name:'Lightning',id:'lightning',el:'#8fc4ff',alt:'Lightning bursts from two crossed swords',text:'Bright, forked and sudden. Ice is the fifth element, for when you want the cold instead.'},
  {name:'Arcane',id:'arcane',el:'#b79aff',alt:'Violet rings of magic circle a swordsman in mid-swing',text:'Violet light drawn straight from your focus.'},
  {name:'Healing',id:'mend',el:'#ffe08a',alt:'Ribbons of golden light rise around a young man in a forest',text:'Mend closes wounds over two seconds. Dawn Surge brings back most of your strength at once, if you have the focus for it.'},
  {name:'Radiant Shield',id:'shield',el:'#ffe6b0',alt:'A glowing sphere of runes stops a knight’s blow',text:'A sphere of light that soaks up blows for eight seconds. Healing and shield both grow stronger the more you use them.'}
];
const power=p=>{
  if(!seen[p.id]){
    const im=new Image();im.alt=p.alt;im.sizes='100vw';
    im.srcset=`img/${p.id}-900.webp 900w, img/${p.id}-1920.webp 1920w`;im.src=`img/${p.id}-1920.webp`;
    stage.append(im);seen[p.id]=im;
  }
  const on=seen[p.id];
  const show=()=>{for(const k in seen){seen[k].classList.toggle('on',seen[k]===on);seen[k].setAttribute('aria-hidden',seen[k]!==on)}};
  on.decode().then(()=>{if(stage.dataset.now===p.id)show()},show);
  stage.dataset.now=p.id;
  $('#blades').style.setProperty('--el',p.el);
  $('#elementText').textContent=p.text;
};
pick($('#elements'),powers,power);
$('#elementText').textContent=powers[0].text;

// Enlarged pictures
const view=$('#view');
document.addEventListener('click',e=>{
  const z=e.target.closest('.zoom');
  if(z){
    const im=z.querySelector('img'),v=view.querySelector('img');
    v.src=im.getAttribute('src');v.alt=im.alt;
    view.querySelector('p').textContent=(im.getAttribute('src').includes('game-')?'Taken in the game: ':'Concept art: ')+z.getAttribute('aria-label').replace('Enlarge: ','');
    view.showModal();
  }else if(view.open&&e.target.closest('dialog'))view.close();
});

const nav=$('#nav'),bar=()=>nav.classList.toggle('on',scrollY>80);
addEventListener('scroll',bar,{passive:true});bar();

// Sparks drifting off the crossed blades
const c=$('#sparks'),g=c.getContext('2d');
if(!still){
  let w,h,run=false,last=0;const hue=['#ffb15c','#ffd9a0','#8edcff','#c3a6ff'];
  const size=()=>{w=c.width=c.clientWidth;h=c.height=c.clientHeight};
  const born=(p={})=>Object.assign(p,{x:w*(.3+Math.random()*.55),y:h*(.2+Math.random()*.55),vx:(Math.random()-.35)*26,vy:-8-Math.random()*26,r:.7+Math.random()*1.7,t:0,life:2.5+Math.random()*4,c:hue[Math.random()*4|0]});
  size();addEventListener('resize',size);
  const all=Array.from({length:innerWidth<700?24:52},()=>{const p=born();p.t=Math.random()*p.life;return p});
  const draw=now=>{
    if(!run)return;
    const dt=Math.min(.05,(now-last)/1000);last=now;g.clearRect(0,0,w,h);
    for(const p of all){
      p.t+=dt;if(p.t>p.life)born(p);
      p.x+=(p.vx+Math.sin(p.t*2+p.r*9)*9)*dt;p.y+=p.vy*dt;
      g.globalAlpha=Math.sin(Math.PI*p.t/p.life)**2*.85;g.fillStyle=p.c;
      g.beginPath();g.arc(p.x,p.y,p.r,0,7);g.fill();
    }
    requestAnimationFrame(draw);
  };
  const eye=new IntersectionObserver(([e])=>{const was=run;run=e.isIntersecting;if(run&&!was){last=performance.now();requestAnimationFrame(draw)}});
  eye.observe(c);
}
}
