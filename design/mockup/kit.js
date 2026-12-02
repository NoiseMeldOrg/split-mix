(function(){
const clamp=(v,a=0,b=1)=>Math.min(b,Math.max(a,v));
const f1=n=>n.toFixed(1);
const sv=inner=>`<svg viewBox="0 0 100 100" fill="none" stroke-linecap="round" stroke-linejoin="round">${inner}</svg>`;
const NM='__NM_LOGO__';

/* Icons. Each layer icon redraws from its value, 0 to 1. */
const IC={
  clean(v,col='var(--clean)'){
    const A=3+31*v; let d='';
    for(let i=0;i<=60;i++){const x=12+76*i/60,y=50-A*Math.sin(i/60*Math.PI*3); d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  amp(v,col='var(--amp)'){
    /* A loudspeaker horn. Its sound waves grow and spread as the value rises. */
    let s=`<rect x="10" y="41" width="12" height="18" rx="3" stroke="${col}" stroke-width="4.5"/><path d="M22 44 L50 28 V72 L22 56 Z" stroke="${col}" stroke-width="4.5"/><ellipse cx="50" cy="50" rx="5" ry="22" stroke="${col}" stroke-width="4.5"/><line x1="30" y1="60" x2="27" y2="74" stroke="${col}" stroke-width="4.5"/>`;
    for(let i=0;i<3;i++){
      const t=clamp(v*3-i); if(t<=0) continue;
      const r=16+i*11, a=Math.PI/5*(0.6+0.4*t);
      const x1=52+r*Math.cos(-a),y1=50+r*Math.sin(-a),x2=52+r*Math.cos(a),y2=50+r*Math.sin(a);
      s+=`<path d="M${f1(x1)} ${f1(y1)} A${r} ${r} 0 0 1 ${f1(x2)} ${f1(y2)}" stroke="${col}" stroke-width="4.5" opacity="${(0.25+0.75*t).toFixed(2)}"/>`;
    }
    return sv(s);
  },
  room(v,col='var(--room-line)'){
    let s='';
    for(let k=3;k>=0;k--){
      let op=1; const size=24+k*15*(0.55+0.45*v);
      if(k>0){const t=clamp(v*3-(k-1)); if(t<=0) continue; op=t*(1-0.2*k);}
      const x=50-size/2;
      s+=`<rect x="${f1(x)}" y="${f1(x)}" width="${f1(size)}" height="${f1(size)}" rx="${4+k*3}" stroke="${col}" stroke-width="4.5" opacity="${op.toFixed(2)}"/>`;
    }
    return sv(s+`<circle cx="50" cy="50" r="4" fill="${col}"/>`);
  },
  inp(v,col='var(--ink)'){
    /* Arrows going into a line. More arrows as the level rises. */
    let s=`<line x1="80" y1="24" x2="80" y2="76" stroke="${col}" stroke-width="5"/>`;
    [[20,0.6],[38,0.25],[56,-1]].forEach(([x,th])=>{const t=clamp((v-th)/0.25); if(t<=0) return;
      s+=`<path d="M${x} 34 L${x+14} 50 L${x} 66" stroke="${col}" stroke-width="5" opacity="${(0.25+0.75*t).toFixed(2)}"/>`;});
    return sv(s);
  },
  drive(v,col='var(--ink)'){
    const g=0.35+9*v,n=Math.tanh(g); let d='';
    for(let i=0;i<=80;i++){const x=12+76*i/80,y=50-30*Math.tanh(g*Math.sin(i/80*Math.PI*4))/n; d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  out(v,col='var(--ink)'){
    const p=[.45,.72,1,.72,.45]; let s='';
    p.forEach((q,i)=>{const h=6+58*v*q,x=26+i*12; s+=`<line x1="${x}" y1="${f1(50+h/2)}" x2="${x}" y2="${f1(50-h/2)}" stroke="${col}" stroke-width="6"/>`;});
    return sv(s);
  },
  warn(col='#E5484D'){
    return sv(`<path d="M50 18 L86 80 H14 Z" stroke="${col}" stroke-width="4.5"/><line x1="50" y1="42" x2="50" y2="60" stroke="${col}" stroke-width="5"/><circle cx="50" cy="70" r="3" fill="${col}"/>`);
  },
  tilt(v,col='var(--ink)'){
    /* A shelf that tips: right side up is brighter, right side down is darker. */
    const t=(v-0.5)*2, y1=50+t*20, y2=50-t*20;
    return sv(`<line x1="14" y1="50" x2="86" y2="50" stroke="${col}" stroke-width="2" opacity=".22" stroke-dasharray="3 6"/><path d="M14 ${f1(y1)} C 42 ${f1(y1)}, 58 ${f1(y2)}, 86 ${f1(y2)}" stroke="${col}" stroke-width="4.5"/>`);
  },
  cab(n,col='var(--ink)'){
    /* A speaker cabinet. 0 is off, then one, two or four speakers. */
    const sp=(cx,cy,r)=>`<circle cx="${cx}" cy="${cy}" r="${r}" stroke="${col}" stroke-width="4"/><circle cx="${cx}" cy="${cy}" r="${f1(r*0.28)}" fill="${col}"/>`;
    let s=`<rect x="14" y="14" width="72" height="72" rx="13" stroke="${col}" stroke-width="4.5"${n===0?' stroke-dasharray="6 7" opacity=".45"':''}/>`;
    if(n===1) s+=sp(50,50,21);
    if(n===2) s+=sp(33,50,13)+sp(67,50,13);
    if(n===3) s+=sp(34,34,11.5)+sp(66,34,11.5)+sp(34,66,11.5)+sp(66,66,11.5);
    return sv(s);
  },
  decay(v,col='var(--ink)'){
    /* The room's tail. It takes longer to fall as the value rises. */
    const tau=6+48*v; let d='';
    for(let i=0;i<=40;i++){const x=16+70*i/40, y=80-58*Math.exp(-(x-16)/tau); d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<line x1="16" y1="80" x2="86" y2="80" stroke="${col}" stroke-width="2" opacity=".25"/><line x1="16" y1="22" x2="16" y2="80" stroke="${col}" stroke-width="4.5"/><path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  dist(v,col='var(--ink)'){
    /* A sound source and a microphone. The microphone moves away as the value rises. */
    const x=46+34*v;
    return sv(`<path d="M12 43 L25 35 V65 L12 57 Z" fill="${col}"/><line x1="31" y1="50" x2="${f1(x-12)}" y2="50" stroke="${col}" stroke-width="3" stroke-dasharray="2 6" opacity=".6"/><circle cx="${f1(x)}" cy="46" r="8.5" stroke="${col}" stroke-width="4.5"/><line x1="${f1(x)}" y1="55" x2="${f1(x)}" y2="72" stroke="${col}" stroke-width="4"/>`);
  },
  logo(){
    /* The Split Mix logo: the 1987 horn, with one sound wave per layer. */
    const arc=(r,col)=>{const a=Math.PI/4.2,x1=50+r*Math.cos(-a),y1=50+r*Math.sin(-a),x2=50+r*Math.cos(a),y2=50+r*Math.sin(a);
      return `<path d="M${f1(x1)} ${f1(y1)} A${r} ${r} 0 0 1 ${f1(x2)} ${f1(y2)}" stroke="${col}" stroke-width="5.5"/>`;};
    return sv(`<rect x="6" y="40" width="12" height="20" rx="3" fill="var(--amp)"/><path d="M18 43 L46 26 V74 L18 57 Z" fill="var(--amp)"/><ellipse cx="46" cy="50" rx="5" ry="24" fill="var(--amp)"/><line x1="27" y1="60" x2="23" y2="76" stroke="var(--amp)" stroke-width="5"/>`+arc(16,'var(--clean)')+arc(27,'var(--amp)')+arc(38,'var(--room-line)'));
  }
};
const UI={
  gear:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"><circle cx="12" cy="12" r="3.2"/><path d="M12 2.8v2.6M12 18.6v2.6M2.8 12h2.6M18.6 12h2.6M5.5 5.5l1.8 1.8M16.7 16.7l1.8 1.8M5.5 18.5l1.8-1.8M16.7 7.3l1.8-1.8"/></svg>`,
  info:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"><circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7.6v.01"/></svg>`,
  save:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M12 4v10M7.5 9.5L12 14l4.5-4.5M5 17v2.5h14V17"/></svg>`,
  left:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M15 5l-7 7 7 7"/></svg>`,
  right:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M9 5l7 7-7 7"/></svg>`
};

/* Built-in sounds (working names) and example plugins from the user's computer. */
const B={
  amp:[{name:'Tweed combo',note:'Warm, breaks up early'},{name:'Black panel clean',note:'Bright, with lots of headroom'},{name:'British crunch',note:'Mid-heavy rock crunch'},{name:'Chime top boost',note:'Jangly, with a sharp edge'},{name:'High gain stack',note:'Thick and heavy'},{name:'Bass tube head',note:'Round low end for bass synths'}],
  room:[{name:'Small studio',note:'Tight and close'},{name:'Wood room',note:'Warm, medium size'},{name:'Tiled room',note:'Bright and hard'},{name:'Garage',note:'Boxy and raw'},{name:'Large hall',note:'Long and wide'},{name:'Stairwell',note:'Tall, ringing echo'}]
};
const P={
  amp:[{name:'UADx Showtime 64 Tube Amp',maker:'Universal Audio',lat:0.7},{name:'Guitar Rig 7',maker:'Native Instruments',lat:2.9},{name:'Dirt',maker:'Baby Audio',lat:0}],
  room:[{name:'Crystalline',maker:'Baby Audio',lat:0},{name:'SpaceBlender',maker:'Soundtoys',lat:0},{name:'UADx Pure Plate Reverb',maker:'Universal Audio',lat:0.6},{name:'SSL Native FlexVerb',maker:'Solid State Logic',lat:0}]
};
const PRESETS=['Warm tweed, small room','Clean with a little air','Big amp, big hall','Dry amp only','Synth through a combo'];
const KEYS=['clean','amp','room'];
const NAME={clean:'Clean',amp:'Amp',room:'Room'};
const CABS=['Off','1×12','2×12','4×12'];
const fmtPct=v=>Math.round(v*100)+'%';
const fmtDb=d=>d<-80?'Silent':(d>0.05?'+':'')+(Math.abs(d)<0.05?'0.0':d.toFixed(1).replace('-','−'))+' dB';
const inDb=v=>-24+48*v, outDbOf=v=>-24+36*v;
const toneText=v=>{const n=Math.round((v-0.5)*200); return n===0?'Flat':n>0?'Bright '+n:'Dark '+(-n);};
const builtin=(k,i)=>({src:'builtin',i,name:B[k][i].name,note:B[k][i].note,lat:0,on:true,state:'loaded'});

/* Every tile: its label, its icon, its value text and its default. */
const T={
  input:{label:'Input',icon:v=>IC.inp(v),text:v=>fmtDb(inDb(v)),def:.5},
  output:{label:'Output',icon:v=>IC.out(v),text:v=>fmtDb(outDbOf(v)),def:2/3},
  drive:{label:'Drive',aria:'Amp drive',icon:v=>IC.drive(v,'var(--amp)'),text:v=>fmtDb(inDb(v)),def:.5},
  atone:{label:'Tone',aria:'Amp tone',icon:v=>IC.tilt(v,'var(--amp)'),text:toneText,def:.5},
  cab:{label:'Cab',aria:'Cabinet',steps:CABS,icon:v=>IC.cab(Math.round(v*3),'var(--amp)'),text:v=>CABS[Math.round(v*3)],def:2/3},
  size:{label:'Size',aria:'Room size',icon:v=>IC.decay(v,'var(--room-line)'),text:fmtPct,def:.5},
  dist:{label:'Distance',aria:'Room distance',icon:v=>IC.dist(v,'var(--room-line)'),text:v=>Math.round(v*60)+' ms',def:.15},
  rtone:{label:'Tone',aria:'Room tone',icon:v=>IC.tilt(v,'var(--room-line)'),text:toneText,def:.5}
};
const DEF={clean:.7,amp:.6,room:.35};
const UNIT={amp:{title:'Amp',tiles:['drive','atone','cab'],none:'No amp loaded'},room:{title:'Room',tiles:['size','dist','rtone'],none:'No room loaded'}};

function initState(){
  const S={theme:'light',lv:{clean:DEF.clean,amp:DEF.amp,room:DEF.room},
    mute:{clean:false,amp:false,room:false},solo:{clean:false,amp:false,room:false},
    match:true,clip:{in:false,out:false},
    slots:{amp:builtin('amp',0),room:builtin('room',0)},
    preset:0,outs:{clean:true,amp:true,room:false},feed:0,size_ui:1};
  Object.keys(T).forEach(k=>S[k]=T[k].def);
  return S;
}

const ctlTpl=(k,live)=>`<div class="ctl" data-k="${k}"><div class="tile" tabindex="${live?0:-1}" role="slider" aria-label="${T[k].aria||T[k].label}"><div class="ic"></div><div class="bub"></div></div><div class="lab">${T[k].label}<small></small></div></div>`;
function paintCtl(c,S){const k=c.dataset.k, v=S[k], t=T[k].text(v);
  c.querySelector('.ic').innerHTML=T[k].icon(v); c.querySelector('small').textContent=t; c.querySelector('.tile').setAttribute('aria-valuetext',t);}

/* One panel for the amp and one for the room: what is loaded, and three controls. */
const unitTpl=(k,live)=>`<section class="panel unit ${k}" data-s="${k}">
  <div class="ph"><h3><i class="dot"></i>${UNIT[k].title}</h3><span class="meta"></span><button class="sw pwr" role="switch" aria-label="Turn the ${k} on or off"><i></i></button></div>
  <div class="sel"><div class="bar"><button class="chev" data-a="prev" aria-label="Previous built-in ${k}">${UI.left}</button><button class="uname" data-a="chg" aria-label="Choose the ${k}"></button><button class="chev" data-a="next" aria-label="Next built-in ${k}">${UI.right}</button></div><button class="pill open" data-a="open">Open</button></div>
  <div class="row3">${UNIT[k].tiles.map(t=>ctlTpl(t,live)).join('')}</div>
</section>`;
function paintUnit(u,S){const k=u.dataset.s, s=S.slots[k];
  u.classList.toggle('off',!s.on); u.classList.toggle('empty',s.state==='empty'); u.classList.toggle('missing',s.state==='missing');
  const pw=u.querySelector('.pwr'); pw.classList.toggle('on',s.on&&s.state==='loaded'); pw.setAttribute('aria-checked',s.on&&s.state==='loaded');
  u.querySelector('.uname').textContent=s.state==='empty'?UNIT[k].none:s.name;
  u.querySelector('.meta').textContent=s.state==='empty'?'Tap the name to load one':s.state==='missing'?'Not installed. Tap the name.':!s.on?'Off':
    s.src==='builtin'?'Built in':s.src==='file'?'From a file':(s.maker+(s.lat?`, ${s.lat} ms`:''));
  const bi=s.state==='loaded'&&s.src==='builtin';
  u.querySelectorAll('.chev').forEach(b=>b.style.visibility=bi?'visible':'hidden');
  u.querySelector('.open').style.display=(s.state==='loaded'&&s.src==='plugin')?'':'none';
  u.querySelectorAll('.ctl').forEach(c=>{paintCtl(c,S); c.classList.toggle('dis',c.dataset.k==='size'&&s.state==='loaded'&&s.src==='plugin');});
}

function plugin(el,opt={}){
  const S=initState();
  if(opt.state){const st=opt.state; Object.keys(st).forEach(k=>{
    if(['lv','mute','solo','outs'].includes(k)) Object.assign(S[k],st[k]);
    else if(k==='slots') Object.keys(st.slots).forEach(j=>{S.slots[j]=Object.assign({},S.slots[j],st.slots[j]);});
    else S[k]=st[k]; });}
  const live=!!opt.interactive;

  const vm=`<div class="vm"><button class="clip" aria-label="Clip light. Tap to clear it."></button><div class="pair"><div class="groove"><div class="fill"></div></div><div class="groove"><div class="fill"></div></div></div></div>`;
  const bar=k=>`<div class="barc" data-k="${k}"><div class="tile bt" tabindex="${live?0:-1}" role="slider" aria-label="${NAME[k]} level"><div class="track"><div class="fill"></div></div><div class="ic"></div><div class="bub"></div></div><div class="lab">${NAME[k]}<small></small></div><div class="ms"><button class="m" aria-label="Mute ${NAME[k]}">Mute</button><button class="s" aria-label="Solo ${NAME[k]}">Solo</button></div></div>`;
  el.innerHTML=`<div class="pl th-${S.theme}">
  <header class="hd">
    <div class="left"><button class="nm" aria-label="Switch between light and dark" title="Switch between light and dark"><img alt="Noise Meld" src="${NM}"></button><span class="brand">noise meld</span></div>
    <div class="preset"><button class="chev prev" aria-label="Previous preset">${UI.left}</button><span class="pname"></span><button class="chev next" aria-label="Next preset">${UI.right}</button></div>
    <div class="hicons"><button class="ib sv" aria-label="Save preset">${UI.save}</button><button class="ib info" aria-label="About">${UI.info}</button><button class="ib gear" aria-label="Settings">${UI.gear}</button></div>
  </header>
  <div class="word"><span class="logo">${IC.logo()}</span>split mix</div>
  <main class="grid">
    <section class="panel io in"><h3>In</h3>${ctlTpl('input',live)}${vm}<div class="read"></div></section>
    <div class="rigcol">${unitTpl('amp',live)}<button class="feed" aria-label="Choose what the room hears"><span class="ft"></span><span class="pre">pre-fader</span></button>${unitTpl('room',live)}</div>
    <section class="panel mix"><div class="ph"><h3>Mix</h3><button class="match" role="switch"><span>Level match</span><span class="sw"><i></i></span></button></div>
      <div class="bars" role="group" aria-label="Mix bars">${KEYS.map(bar).join('')}</div></section>
    <section class="panel io out"><h3>Out</h3>${ctlTpl('output',live)}${vm}<div class="read"></div></section>
  </main>
  <div class="sheet-wrap"><div class="sheet"></div></div>
  <div class="toast"></div>
</div>`;
  const root=el.firstElementChild, $=s=>root.querySelector(s), $$=s=>[...root.querySelectorAll(s)];

  const anySolo=()=>KEYS.some(k=>S.solo[k]);
  const audible=k=>!S.mute[k]&&(!anySolo()||S.solo[k]);
  const slotOn=k=>S.slots[k].on&&S.slots[k].state==='loaded';
  /* A stand-in for the real loudness. With Level match on, the output is as loud as the trimmed input. */
  function outDb(){
    const lv=k=>audible(k)?S.lv[k]:0;
    const c=lv('clean'), a=lv('amp')*(slotOn('amp')?1:0), r=lv('room')*(slotOn('room')?1:0);
    if(c+a+r<1e-4) return -90;
    const inLevel=-18+inDb(S.input);
    if(S.match) return inLevel+outDbOf(S.output);
    const gd=Math.pow(10,inDb(S.drive)*0.35/20);
    return inLevel+20*Math.log10(Math.sqrt(c*c+Math.pow(a*1.9*gd,2)+Math.pow(r*0.8,2)))+outDbOf(S.output);
  }
  const setLayer=(k,v)=>{ S.lv[k]=clamp(v); };
  const meter=(sel,d)=>{ const h=clamp((d+60)/66)*100, key=sel.slice(1);
    $$(sel+' .fill').forEach((f,j)=>{const hh=Math.max(0,h-(j?1.4:0)); f.style.clipPath=`inset(${(100-hh).toFixed(1)}% 0 0 0 round 4px)`;});
    if(d>0) S.clip[key]=true; $(sel+' .clip').classList.toggle('on',S.clip[key]);
    $(sel+' .read').textContent=fmtDb(d); };

  function paint(){
    root.className='pl th-'+S.theme;
    $$('.io .ctl').forEach(c=>paintCtl(c,S));
    $$('.unit').forEach(u=>paintUnit(u,S));
    $$('.barc').forEach(c=>{const k=c.dataset.k, v=S.lv[k];
      const off=k!=='clean'&&!slotOn(k);
      c.classList.toggle('muted',!audible(k)); c.classList.toggle('poff',off);
      c.querySelector('.fill').style.height=(v*100)+'%';
      c.querySelector('.ic').innerHTML=IC[k](v);
      c.querySelector('small').textContent=off?'Off':fmtPct(v);
      c.querySelector('.bt').setAttribute('aria-valuetext',fmtPct(v));
      c.querySelector('.m').classList.toggle('on',S.mute[k]); c.querySelector('.m').setAttribute('aria-pressed',S.mute[k]);
      c.querySelector('.s').classList.toggle('on',S.solo[k]); c.querySelector('.s').setAttribute('aria-pressed',S.solo[k]);
    });
    $('.match .sw').classList.toggle('on',S.match); $('.match').setAttribute('aria-checked',S.match);
    meter('.in',-18+inDb(S.input)); meter('.out',outDb());
    $('.feed .ft').innerHTML=`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"><path d="M12 4v15M6 13l6 6 6-6"/></svg>`+(!slotOn('amp')?'Room hears the clean sound':S.feed?'Room hears the amp and the clean sound':'Room hears the amp');
    $('.pname').textContent=PRESETS[S.preset];
  }

  let tt; function toast(m){const t=$('.toast'); t.textContent=m; t.classList.add('show'); clearTimeout(tt); tt=setTimeout(()=>t.classList.remove('show'),2400);}

  /* Sheets */
  const wrap=$('.sheet-wrap'), sheet=$('.sheet');
  function close(){wrap.classList.remove('open');}
  function picker(k,tab){
    const cur=S.slots[k], what=k==='amp'?'amp':'room';
    tab=tab==null?(cur.src==='plugin'?1:cur.src==='file'?2:0):tab;
    const sel=(src,name)=>cur.state==='loaded'&&cur.src===src&&cur.name===name;
    let rows='';
    if(tab===0) rows=B[k].map((p,i)=>`<button class="rowp ${sel('builtin',p.name)?'sel':''}" data-i="${i}"><div><b>${p.name}</b><span>${p.note}</span></div><span></span><span class="ck">${sel('builtin',p.name)?'✓':''}</span></button>`).join('');
    else if(tab===1) rows=P[k].map((p,i)=>`<button class="rowp ${sel('plugin',p.name)?'sel':''}" data-i="${i}"><div><b>${p.name}</b><span>${p.maker}</span></div><span>${p.lat?p.lat+' ms':''}</span><span class="ck">${sel('plugin',p.name)?'✓':''}</span></button>`).join('');
    else rows=`<button class="rowp" data-i="0"><div><b>${k==='amp'?'Choose an amp capture file':'Choose a room recording file'}</b><span>${k==='amp'?'A .nam file. Many free ones are shared online.':'An impulse response, as a .wav file.'}</span></div><span></span><span class="ck"></span></button>`;
    sheet.innerHTML=`<div class="sh-top"><b>Choose the ${what}</b><button class="done">Done</button></div>
      <div class="seg">${['Built in','Your plugins','From a file'].map((n,i)=>`<button class="${i===tab?'on':''}" data-t="${i}">${n}</button>`).join('')}</div>
      <div class="list">${rows}</div>
      <button class="foot">Leave this slot empty</button>`;
    wrap.classList.add('open');
    sheet.querySelector('.done').onclick=close;
    sheet.querySelectorAll('.seg button').forEach(b=>b.onclick=()=>picker(k,+b.dataset.t));
    sheet.querySelector('.foot').onclick=()=>{S.slots[k]={src:'none',name:'',lat:0,on:true,state:'empty'}; paint(); close(); toast('The '+what+' slot is empty');};
    sheet.querySelectorAll('.rowp').forEach(b=>b.onclick=()=>{const i=+b.dataset.i; let msg='';
      if(tab===0){ S.slots[k]=builtin(k,i); if(k==='amp'&&S.cab===0) S.cab=T.cab.def; }
      else if(tab===1){ S.slots[k]=Object.assign({src:'plugin',on:true,state:'loaded'},P[k][i]);
        if(k==='amp'){ S.cab=0; msg='. Cab is now off, because most amp plugins have their own.'; } }
      else S.slots[k]={src:'file',name:k==='amp'?'my-amp-capture.nam':'my-room.wav',lat:0,on:true,state:'loaded'};
      paint(); close(); toast('Loaded '+S.slots[k].name+msg);});
  }
  function settings(){
    const lat=slotOn('amp')?S.slots.amp.lat:0;
    const sw=(k,t)=>`<div class="tg"><span>${t}</span><button class="sw ${S.outs[k]?'on':''}" data-o="${k}" role="switch" aria-label="${t}"><i></i></button></div>`;
    const seg=(key,opts,sel)=>`<div class="seg" data-g="${key}">${opts.map((n,i)=>`<button class="${i===sel?'on':''}" data-v="${i}">${n}</button>`).join('')}</div>`;
    const cc=[['Clean',20],['Amp',21],['Room',22],['Input',23],['Amp drive',24],['Amp tone',25],['Room size',26],['Output',27]];
    sheet.innerHTML=`<div class="sh-top"><b>Settings</b><button class="done">Done</button></div>
      <div class="set">
        <div class="grp"><b>MIDI control</b><div class="midi">${cc.map(c=>`<div><span>${c[0]}</span><button class="cc" data-cc="${c[1]}">CC ${c[1]}</button></div>`).join('')}</div>
          <p class="note" style="margin-top:8px">Tap a number, then move a knob on your controller to learn it. Every other control can be learned too. Each control is also a plugin parameter, so your DAW can automate and map it.</p></div>
        <div class="grp"><b>Knobs for your own plugins</b><p class="note">A DAW cannot see inside a plugin you load here. So Split Mix gives the DAW 8 knobs for the amp plugin and 8 for the room plugin. Open the plugin, tap Link, then touch the control you want.</p></div>
        <div class="grp"><b>Extra outputs</b>${sw('clean','Clean on outputs 3 and 4')}${sw('amp','Amp on outputs 5 and 6')}${sw('room','Room on outputs 7 and 8')}<p class="note">The main mix is always on outputs 1 and 2. Some DAWs, such as Logic and Live, only show the main mix.</p></div>
        <div class="grp"><b>The room hears (pre-fader, before the bars)</b>${seg('feed',['The amp','The amp and the clean synth'],S.feed)}</div>
        <div class="grp"><b>Window size</b>${seg('size_ui',['75%','100%','125%','150%','200%'],S.size_ui)}</div>
        <div class="grp"><b>Theme</b>${seg('theme',['Light','Dark','Follow the system'],S.theme==='light'?0:1)}</div>
        <p class="note">${lat?`The clean sound waits ${lat} ms so it lines up with the amp. The DAW is told about the delay.`:'The amp adds no delay, so the clean sound plays as is.'}</p>
      </div>`;
    wrap.classList.add('open');
    sheet.querySelector('.done').onclick=close;
    sheet.querySelectorAll('.tg .sw').forEach(b=>b.onclick=()=>{const k=b.dataset.o; S.outs[k]=!S.outs[k]; b.classList.toggle('on',S.outs[k]);});
    sheet.querySelectorAll('.cc').forEach(b=>b.onclick=()=>{const on=!b.classList.contains('learn');
      sheet.querySelectorAll('.cc').forEach(x=>{x.classList.remove('learn'); x.textContent='CC '+x.dataset.cc;});
      if(on){b.classList.add('learn'); b.textContent='Move a knob';}});
    sheet.querySelectorAll('.seg').forEach(g=>g.querySelectorAll('button').forEach(b=>b.onclick=()=>{
      const key=g.dataset.g, v=+b.dataset.v; g.querySelectorAll('button').forEach(x=>x.classList.toggle('on',x===b));
      if(key==='feed'){S.feed=v; paint();} else if(key==='size_ui') S.size_ui=v; else if(key==='theme'){ if(v<2){S.theme=v?'dark':'light'; paint();} }
    }));
  }
  function about(){
    sheet.innerHTML=`<div class="sh-top"><b>About</b><button class="done">Done</button></div>
      <div class="about"><span class="alogo">${IC.logo()}</span>
        <p class="aname">split mix<small>Version 1.0, by Noise Meld</small></p>
        <p class="note">One synth, three ways: clean, amp and room. Split Mix is free, and its code is open.</p>
        <button class="pill support">Support Split Mix</button>
        <p class="note">If it helps your music, a small gift helps pay for the signing fees.</p>
        <button class="foot lic">Licenses and credits</button></div>`;
    wrap.classList.add('open');
    sheet.querySelector('.done').onclick=close;
    sheet.querySelector('.support').onclick=()=>toast('Opens the support page in your web browser');
    sheet.querySelector('.lic').onclick=()=>toast('Shows the license of every part');
  }

  paint();
  if(!live) return {S,paint};

  /* Tiles: drag up or down, scroll, or use the arrow keys. A double tap resets. A stepped tile, like Cab, moves one step per tap. */
  $$('.ctl').forEach(c=>{
    const k=c.dataset.k, cfg=T[k], tile=c.querySelector('.tile'), bub=c.querySelector('.bub'), n=cfg.steps?cfg.steps.length-1:0;
    let sy=0,sv0=0,drag=false,lastTap=0,moved=false,hide;
    const set=v=>{v=clamp(v); if(n) v=Math.round(v*n)/n; S[k]=v;};
    const show=()=>{bub.textContent=cfg.text(S[k]); bub.classList.add('show'); clearTimeout(hide); hide=setTimeout(()=>bub.classList.remove('show'),900);};
    tile.addEventListener('pointerdown',e=>{drag=true;moved=false;sy=e.clientY;sv0=S[k];tile.setPointerCapture(e.pointerId);tile.classList.add('press');show();});
    tile.addEventListener('pointermove',e=>{if(!drag)return; const dy=sy-e.clientY; if(Math.abs(dy)>3) moved=true; set(sv0+dy/220*(e.shiftKey?0.25:1)); paint(); show();});
    const up=()=>{if(!drag)return; drag=false; tile.classList.remove('press'); if(moved) return;
      const now=Date.now();
      if(n){ set((Math.round(S[k]*n)+1)%(n+1)/n); paint(); show(); }
      else if(now-lastTap<320){ set(cfg.def); paint(); show(); lastTap=0; } else lastTap=now; };
    tile.addEventListener('pointerup',up); tile.addEventListener('pointercancel',up);
    tile.addEventListener('wheel',e=>{e.preventDefault(); set(n?S[k]-Math.sign(e.deltaY)/n:S[k]-e.deltaY*0.0012); paint(); show();},{passive:false});
    tile.addEventListener('keydown',e=>{const big=n?1/n:.1, small=n?1/n:.02;
      const st={ArrowUp:small,ArrowRight:small,ArrowDown:-small,ArrowLeft:-small,PageUp:big,PageDown:-big}[e.key];
      if(st!=null){e.preventDefault(); set(S[k]+st);} else if(e.key==='Home') set(0); else if(e.key==='End') set(1); else return; paint(); show();});
  });

  /* Mix bars: touch a bar to set it to that height. Slide across to set all three in one move. */
  const barsEl=$('.bars');
  let bdrag=false,lastI=-1,lastV=0,btap={t:0,i:-1},bmoved=false,bx=0,by=0;
  const hit=e=>{const cs=$$('.barc .bt'); let best=0,bd=1e9;
    cs.forEach((t,i)=>{const r=t.getBoundingClientRect(), d=Math.abs(e.clientX-(r.left+r.right)/2); if(d<bd){bd=d;best=i;}});
    const tr=cs[best].querySelector('.track').getBoundingClientRect();
    return [best, clamp(1-(e.clientY-tr.top)/tr.height)];};
  const bub=i=>{const b=$$('.barc')[i].querySelector('.bub'); b.textContent=fmtPct(S.lv[KEYS[i]]); b.classList.add('show'); clearTimeout(b._h); b._h=setTimeout(()=>b.classList.remove('show'),900);};
  const press=i=>$$('.barc .bt').forEach((t,j)=>t.classList.toggle('press',j===i));
  function apply(e){const [i,v]=hit(e);
    if(lastI>=0&&Math.abs(i-lastI)===2){const m=(i+lastI)/2; setLayer(KEYS[m],(v+lastV)/2); bub(m);}
    setLayer(KEYS[i],v); bub(i); press(i); lastI=i; lastV=v; paint();}
  barsEl.addEventListener('pointerdown',e=>{ if(e.target.closest('.ms')) return;
    bdrag=true; bmoved=false; bx=e.clientX; by=e.clientY; barsEl.setPointerCapture(e.pointerId); lastI=-1;
    const [i]=hit(e), now=Date.now();
    if(btap.i===i&&now-btap.t<320){setLayer(KEYS[i],DEF[KEYS[i]]); paint(); bub(i); btap={t:0,i:-1}; bdrag=false; return;}
    btap={t:now,i}; apply(e);});
  barsEl.addEventListener('pointermove',e=>{if(!bdrag)return; if(Math.abs(e.clientX-bx)+Math.abs(e.clientY-by)>4) bmoved=true; apply(e);});
  const bup=()=>{bdrag=false; press(-1); if(bmoved) btap={t:0,i:-1};};
  barsEl.addEventListener('pointerup',bup); barsEl.addEventListener('pointercancel',bup);
  $$('.barc').forEach((c,i)=>{const k=KEYS[i], t=c.querySelector('.bt');
    t.addEventListener('wheel',e=>{e.preventDefault(); setLayer(k,S.lv[k]-e.deltaY*0.0012); paint(); bub(i);},{passive:false});
    t.addEventListener('keydown',e=>{const st={ArrowUp:.02,ArrowRight:.02,ArrowDown:-.02,ArrowLeft:-.02,PageUp:.1,PageDown:-.1}[e.key];
      if(st!=null){e.preventDefault(); setLayer(k,S.lv[k]+st);} else if(e.key==='Home') setLayer(k,0); else if(e.key==='End') setLayer(k,1);
      else if(e.key==='m'||e.key==='M') S.mute[k]=!S.mute[k]; else if(e.key==='s'||e.key==='S') S.solo[k]=!S.solo[k]; else return; paint(); bub(i);});
    c.querySelector('.m').onclick=()=>{S.mute[k]=!S.mute[k]; paint();};
    c.querySelector('.s').onclick=()=>{S.solo[k]=!S.solo[k]; paint();};
  });

  ['in','out'].forEach(k=>{$('.'+k+' .clip').onclick=()=>{S.clip[k]=false; paint();};});
  $('.feed').onclick=()=>{ if(!slotOn('amp')){toast('The amp is off, so the room hears the clean sound'); return;} S.feed=S.feed?0:1; paint(); toast(S.feed?'The room now hears the amp and the clean sound':'The room now hears the amp only');};
  $('.nm').onclick=()=>{S.theme=S.theme==='light'?'dark':'light'; paint();};
  $('.match').onclick=()=>{S.match=!S.match; paint(); toast(S.match?'Level match on: the mix stays at the same loudness':'Level match off: higher bars make a louder mix');};
  $('.prev').onclick=()=>{S.preset=(S.preset+PRESETS.length-1)%PRESETS.length; paint();};
  $('.next').onclick=()=>{S.preset=(S.preset+1)%PRESETS.length; paint();};
  $('.sv').onclick=()=>toast('Saved the preset "'+PRESETS[S.preset]+'"');
  $('.info').onclick=about;
  $('.gear').onclick=settings;
  wrap.addEventListener('pointerdown',e=>{if(e.target===wrap) close();});
  $$('.unit').forEach(u=>{const k=u.dataset.s;
    u.addEventListener('click',e=>{const b=e.target.closest('button'); if(!b) return; const s=S.slots[k];
      if(b.classList.contains('pwr')){ if(s.state!=='loaded'){picker(k); return;} s.on=!s.on; paint();
        toast(k==='amp'?(s.on?'Amp on':'Amp off. The room now hears the clean sound.'):(s.on?'Room on':'Room off, so that layer is silent')); return;}
      const a=b.dataset.a;
      if(a==='chg') picker(k);
      else if(a==='open') toast('Opens the '+s.name+' window');
      else if(a==='prev'||a==='next'){const n=B[k].length, i=(s.i+(a==='next'?1:n-1))%n, on=s.on; S.slots[k]=builtin(k,i); S.slots[k].on=on; paint();}
    });
  });
  return {S,paint,picker,settings,about};
}

/* Put a plugin in a box and scale it to the box width. */
function mount(box,opt={}){
  box.classList.add('stage');
  const sc=document.createElement('div'); sc.className='scaler'; box.appendChild(sc);
  const api=plugin(sc,opt);
  const fit=()=>{const s=opt.scale||Math.min(1,box.clientWidth/960); sc.style.transform=`scale(${s})`; box.style.height=(628*s)+'px';};
  fit(); if(!opt.scale) new ResizeObserver(fit).observe(box);
  return api;
}
/* One Amp or Room panel by itself, for the design pages. */
function unitDemo(box,k,slot,theme){
  const S=initState(); S.slots[k]=Object.assign({},S.slots[k],slot||{});
  if(k==='amp'&&S.slots.amp.src==='plugin') S.cab=0;
  box.innerHTML=`<div class="pl demo th-${theme||'light'}">${unitTpl(k,false)}</div>`;
  paintUnit(box.querySelector('.unit'),S);
}
window.TM={IC,UI,NM,T,mount,plugin,unitDemo,B,P};
})();
