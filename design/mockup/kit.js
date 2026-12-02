(function(){
const clamp=(v,a=0,b=1)=>Math.min(b,Math.max(a,v));
const f1=n=>n.toFixed(1);
const sv=inner=>`<svg viewBox="0 0 100 100" fill="none" stroke-linecap="round" stroke-linejoin="round">${inner}</svg>`;
const NM='__NM_LOGO__';

/* Icons. Each one redraws from its value, 0 to 1, and keeps changing over the whole range. */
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
    /* The outer wall is always there, as big as the horn. Echo lines fill it in as the level rises. */
    let s=`<rect x="14" y="14" width="72" height="72" rx="14" stroke="${col}" stroke-width="4.5"/>`;
    for(let k=0;k<3;k++){
      const t=clamp(v*3-k); if(t<=0) continue;
      const size=54-k*16, x=50-size/2;
      s+=`<rect x="${x}" y="${x}" width="${size}" height="${size}" rx="${f1(10-k*2.5)}" stroke="${col}" stroke-width="4" opacity="${(0.25+0.75*t).toFixed(2)}"/>`;
    }
    return sv(s+`<circle cx="50" cy="50" r="4" fill="${col}"/>`);
  },
  inp(v,col='var(--ink)'){
    /* Arrows going into a line. Each arrow grows with the value, so the icon never stands still. */
    let s=`<line x1="82" y1="22" x2="82" y2="78" stroke="${col}" stroke-width="5"/>`;
    const q=[clamp((v-0.4)/0.6), clamp(v/0.6), 1], h=[6+13*q[0], 6+13*q[1], 12+7*v];
    [18,38,58].forEach((x,i)=>{ if(q[i]<=0.02) return;
      s+=`<path d="M${x} ${f1(50-h[i])} L${x+13} 50 L${x} ${f1(50+h[i])}" stroke="${col}" stroke-width="5" opacity="${(0.3+0.7*q[i]).toFixed(2)}"/>`;});
    return sv(s);
  },
  drive(v,col='var(--ink)'){
    /* A wave that is round at low drive, a little flattened at 0 dB, and square at the top. */
    const g=0.35+9*v*v*v, n=Math.tanh(g); let d='';
    for(let i=0;i<=80;i++){const x=12+76*i/80,y=50-30*Math.tanh(g*Math.sin(i/80*Math.PI*4))/n; d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  out(v,col='var(--ink)'){
    const p=[.45,.72,1,.72,.45]; let s='';
    p.forEach((q,i)=>{const h=6+58*v*q,x=26+i*12; s+=`<line x1="${x}" y1="${f1(50+h/2)}" x2="${x}" y2="${f1(50-h/2)}" stroke="${col}" stroke-width="6"/>`;});
    return sv(s);
  },
  tilt(v,col='var(--ink)'){
    /* A shelf that tips around a pivot. Right side up is brighter. Level means flat. */
    const t=(v-0.5)*2, y1=50+t*20, y2=50-t*20;
    return sv(`<line x1="14" y1="50" x2="86" y2="50" stroke="${col}" stroke-width="2" opacity=".3" stroke-dasharray="3 6"/><path d="M14 ${f1(y1)} C 42 ${f1(y1)}, 58 ${f1(y2)}, 86 ${f1(y2)}" stroke="${col}" stroke-width="4.5"/><circle cx="50" cy="50" r="5" fill="${col}"/>`);
  },
  cab(n,col='var(--ink)'){
    /* A speaker cabinet. 0 is off, then one, two or four speakers. */
    const sp=(cx,cy,r)=>`<circle cx="${cx}" cy="${cy}" r="${r}" stroke="${col}" stroke-width="4"/><circle cx="${cx}" cy="${cy}" r="${f1(r*0.28)}" fill="${col}"/>`;
    let s=`<rect x="14" y="14" width="72" height="72" rx="13" stroke="${col}" stroke-width="4.5"${n===0?' stroke-dasharray="6 7"':''}/>`;
    if(n===1) s+=sp(50,50,21);
    if(n===2) s+=sp(33,50,13)+sp(67,50,13);
    if(n===3) s+=sp(34,34,11.5)+sp(66,34,11.5)+sp(34,66,11.5)+sp(66,66,11.5);
    return sv(s);
  },
  decay(v,col='var(--ink)'){
    /* The room's tail. It takes longer to fall as the value rises. */
    const tau=6+48*v; let d='';
    for(let i=0;i<=40;i++){const x=16+70*i/40, y=80-58*Math.exp(-(x-16)/tau); d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<line x1="16" y1="80" x2="86" y2="80" stroke="${col}" stroke-width="2" opacity=".3"/><line x1="16" y1="22" x2="16" y2="80" stroke="${col}" stroke-width="4.5"/><path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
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
function gear(){
  /* A gear with eight teeth, so it cannot be read as a sun. */
  const n=8, ro=10, ri=7.4, w=Math.PI/n; let d='';
  for(let i=0;i<n;i++){const a=i/n*2*Math.PI;
    [[ri,a-w*0.52],[ro,a-w*0.3],[ro,a+w*0.3],[ri,a+w*0.52]].forEach((p,j)=>{d+=(i===0&&j===0?'M':'L')+f1(12+p[0]*Math.cos(p[1]))+' '+f1(12+p[0]*Math.sin(p[1]))+' ';});}
  return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"><path d="${d}Z"/><circle cx="12" cy="12" r="3"/></svg>`;
}
const ln=d=>`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="${d}"/></svg>`;
const UI={
  gear:gear(),
  info:`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"><circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7.6v.01"/></svg>`,
  left:ln('M15 5l-7 7 7 7'), right:ln('M9 5l7 7-7 7'), down:ln('M6 9l6 6 6-6'), into:ln('M12 4v15M6 13l6 6 6-6')
};

/* Built-in sounds (working names), and example plugins from one computer. */
const B={
  amp:[{name:'Tweed combo',note:'Warm, breaks up early'},{name:'Black panel clean',note:'Bright, with lots of headroom'},{name:'British crunch',note:'Mid-heavy rock crunch'},{name:'Chime top boost',note:'Jangly, with a sharp edge'},{name:'High gain stack',note:'Thick and heavy'},{name:'Bass tube head',note:'Round low end for bass synths'}],
  room:[{name:'Small studio',note:'Tight and close'},{name:'Wood room',note:'Warm, medium size'},{name:'Tiled room',note:'Bright and hard'},{name:'Garage',note:'Boxy and raw'},{name:'Large hall',note:'Long and wide'},{name:'Stairwell',note:'Tall, ringing echo'}]
};
const PLUG=[['Crystalline','Baby Audio',0],['Decimort 2','D16 Group',0],['Dirt','Baby Audio',0],['Guitar Rig 7','Native Instruments',2.9],['Obliterate','Newfangled Audio',0],['Raum','Native Instruments',0],['Saturate','Newfangled Audio',1.5],['SpaceBlender','Soundtoys',0],['Spectre','Wavesfactory',0],['SSL Native FlexVerb','Solid State Logic',0],['UADx Pure Plate Reverb','Universal Audio',0.6],['UADx Showtime 64 Tube Amp','Universal Audio',0.7]].map(p=>({name:p[0],maker:p[1],lat:p[2]}));
const RECENT={amp:['UADx Showtime 64 Tube Amp','Guitar Rig 7'],room:['Crystalline','SpaceBlender']};
const FACTORY=[['Warm tweed, small room',false],['Clean with a little air',false],['Big amp, big hall',false],['Dry amp only',true],['Synth through a combo',true]];
const LICENSES=[['JUCE 9','The plugin framework','AGPLv3'],['Neural Amp Modeler Core','The built-in amp engine','MIT'],['Eigen','Math for the amp engine','MPL 2.0'],['VST3 SDK','The VST3 format','MIT'],['CLAP','The CLAP format','MIT'],['Outfit and Unbounded','The fonts','SIL Open Font License']];
const KNOBNAMES=['Gain','Bass','Middle','Treble','Presence','Master','Bright','Mic distance'];
const KEYS=['clean','amp','room'];
const NAME={clean:'Clean',amp:'Amp',room:'Room'};
const CABS=['Off','1×12','2×12','4×12'];
const fmtPct=v=>Math.round(v*100)+'%';
const fmtDb=d=>d<-80?'Silent':(d>0.05?'+':'')+(Math.abs(d)<0.05?'0.0':d.toFixed(1).replace('-','−'))+' dB';
const inDb=v=>-24+48*v, outDbOf=v=>-24+36*v;
const toneText=v=>{const n=Math.round((v-0.5)*200); return n===0?'Flat':n>0?'Bright '+n:'Dark '+(-n);};
const distText=v=>{const ms=Math.round(v*60), m=ms*0.343; return (m<10?m.toFixed(1):Math.round(m))+' m, '+ms+' ms';};
const builtin=(k,i)=>({src:'builtin',i,name:B[k][i].name,note:B[k][i].note,lat:0,on:true,state:'loaded'});

/* Every tile: its label, its icon, its value text, its default and one small step. */
const T={
  input:{label:'Input',icon:v=>IC.inp(v),text:v=>fmtDb(inDb(v)),def:.5,fine:0.5/48},
  output:{label:'Output',icon:v=>IC.out(v),text:v=>fmtDb(outDbOf(v)),def:2/3,fine:0.5/36},
  drive:{label:'Drive',aria:'Amp drive',icon:v=>IC.drive(v,'var(--amp)'),text:v=>fmtDb(inDb(v)),def:.5,fine:0.5/48},
  atone:{label:'Tone',aria:'Amp tone',icon:v=>IC.tilt(v,'var(--amp)'),text:toneText,def:.5,fine:.01},
  cab:{label:'Cab',aria:'Cabinet',steps:CABS,icon:v=>IC.cab(Math.round(v*3),'var(--amp)'),text:v=>CABS[Math.round(v*3)],def:2/3,fine:1/3},
  size:{label:'Size',aria:'Room size',icon:v=>IC.decay(v,'var(--room-line)'),text:fmtPct,def:.5,fine:.01},
  dist:{label:'Distance',aria:'Room distance',icon:v=>IC.dist(v,'var(--room-line)'),text:distText,def:.15,fine:1/60},
  rtone:{label:'Tone',aria:'Room tone',icon:v=>IC.tilt(v,'var(--room-line)'),text:toneText,def:.5,fine:.01}
};
const DEF={clean:.7,amp:.6,room:.35};
const UNIT={amp:{title:'Amp',tiles:['drive','atone','cab'],pick:'Choose an amp',what:'amp'},room:{title:'Room',tiles:['size','dist','rtone'],pick:'Choose a room',what:'room'}};
const ALLKEYS=KEYS.concat(Object.keys(T));

function initState(){
  const S={theme:'light',themeMode:'light',lv:{clean:DEF.clean,amp:DEF.amp,room:DEF.room},
    mute:{clean:false,amp:false,room:false},solo:{clean:false,amp:false,room:false},
    match:true,clip:{in:false,out:false},
    slots:{amp:builtin('amp',0),room:builtin('room',0)},cabKeep:null,
    presets:FACTORY.map(p=>({name:p[0],own:p[1]})),preset:0,dirty:{},
    outs:{clean:false,amp:false,room:false},feed:0,size_ui:1,
    midi:{},learn:null,links:{amp:Array(8).fill(null),room:Array(8).fill(null)},linking:null,
    scan:false,q:''};
  Object.keys(T).forEach(k=>S[k]=T[k].def);
  return S;
}

const ctlTpl=(k,live)=>`<div class="ctl" data-k="${k}"><div class="tile" tabindex="${live?0:-1}" role="slider" aria-label="${T[k].aria||T[k].label}"><div class="ic"></div><div class="bub"></div></div><div class="lab">${T[k].label}<small></small></div></div>`;
function paintCtl(c,S,note){const k=c.dataset.k, v=S[k], t=note||T[k].text(v);
  c.querySelector('.ic').innerHTML=T[k].icon(v); c.querySelector('small').textContent=t; c.querySelector('.tile').setAttribute('aria-valuetext',t);}

/* One panel for the amp and one for the room: what is loaded, and three controls. */
const unitTpl=(k,live)=>`<section class="panel unit ${k}" data-s="${k}">
  <div class="ph"><h3><i class="dot"></i>${UNIT[k].title}</h3><span class="meta"></span><button class="sw pwr" role="switch" aria-label="Turn the ${k} on or off"><i></i></button></div>
  <div class="sel"><button class="step raised" data-a="prev" aria-label="Previous built-in ${k}">${UI.left}</button><button class="uname raised" data-a="chg" aria-label="Choose the ${k}"><span></span>${UI.down}</button><button class="step raised" data-a="next" aria-label="Next built-in ${k}">${UI.right}</button><button class="open raised" data-a="open">Open plugin</button></div>
  <div class="row3">${UNIT[k].tiles.map(t=>ctlTpl(t,live)).join('')}</div>
</section>`;
function paintUnit(u,S){const k=u.dataset.s, s=S.slots[k], ok=s.state==='loaded', live=ok&&s.on;
  u.classList.toggle('quiet',!live); ['empty','missing','failed'].forEach(c=>u.classList.toggle(c,s.state===c));
  const pw=u.querySelector('.pwr'); pw.classList.toggle('on',live); pw.setAttribute('aria-checked',live);
  u.querySelector('.uname span').textContent=s.state==='empty'?UNIT[k].pick:s.state==='failed'?'Could not load '+s.name:s.name;
  u.querySelector('.meta').textContent=s.state==='empty'?'':s.state==='missing'?'Not installed on this computer':s.state==='failed'?'It did not load':!s.on?'Off':
    s.src==='builtin'?'Built in':s.src==='file'?'From a file':(s.maker+(s.lat?`, adds ${s.lat} ms`:''));
  const bi=ok&&s.src==='builtin';
  u.querySelectorAll('.step').forEach(b=>b.style.display=bi?'':'none');
  u.querySelector('.open').style.display=(ok&&s.src==='plugin')?'':'none';
  u.querySelectorAll('.ctl').forEach(c=>{const inPlugin=c.dataset.k==='size'&&ok&&s.src==='plugin';
    paintCtl(c,S,inPlugin?'In plugin':null); c.classList.toggle('dis',inPlugin);});
}

function plugin(el,opt={}){
  const S=initState();
  if(opt.state){const st=opt.state; Object.keys(st).forEach(k=>{
    if(['lv','mute','solo','outs','midi','dirty'].includes(k)) Object.assign(S[k],st[k]);
    else if(k==='slots') Object.keys(st.slots).forEach(j=>{S.slots[j]=Object.assign({},S.slots[j],st.slots[j]);});
    else if(k==='links') Object.keys(st.links).forEach(j=>{S.links[j]=st.links[j].concat(Array(8).fill(null)).slice(0,8);});
    else S[k]=st[k]; });}
  if(S.slots.amp.src==='plugin'&&!(opt.state&&'cab' in opt.state)){ S.cabKeep=S.cab; S.cab=0; }
  const live=!!opt.interactive;

  const vm=`<button class="vm" aria-label="Level meter. Tap to clear the clip light."><i class="clip"></i><div class="pair"><div class="groove"><div class="fill"></div></div><div class="groove"><div class="fill"></div></div></div></button>`;
  const bar=k=>`<div class="barc" data-k="${k}"><div class="tile bt"><div class="track"><div class="fill"></div></div><div class="ic"></div><div class="bub"></div><div class="hit" tabindex="${live?0:-1}" role="slider" aria-label="${NAME[k]} level"></div></div><button class="lab" aria-label="${NAME[k]}. Double tap to reset. Press and hold for exact steps.">${NAME[k]}<small></small></button><div class="ms"><button class="m raised" aria-label="Mute ${NAME[k]}">Mute</button><button class="s raised" aria-label="Solo ${NAME[k]}">Solo</button></div></div>`;
  el.innerHTML=`<div class="pl th-${S.theme}">
  <header class="hd">
    <div class="left"><button class="nm raised" aria-label="Switch between light and dark" title="Switch between light and dark"><img alt="Noise Meld" src="${NM}"></button><div class="wm">${IC.logo()}<span>split mix</span></div></div>
    <div class="preset inset"><button class="chev prev" aria-label="Previous preset">${UI.left}</button><button class="pname" aria-label="Open the preset list"><i class="ed"></i><span></span>${UI.down}</button><button class="chev next" aria-label="Next preset">${UI.right}</button></div>
    <div class="hicons"><button class="ib txt raised sv">Save</button><button class="ib raised info" aria-label="About">${UI.info}</button><button class="ib raised gear" aria-label="Settings">${UI.gear}</button></div>
  </header>
  <main class="grid">
    <section class="panel io in"><h3>In</h3>${ctlTpl('input',live)}${vm}<div class="read"></div></section>
    <div class="rigcol">${unitTpl('amp',live)}<button class="feed raised" aria-label="Choose what the room hears"><span class="ft"></span><span class="pre"></span></button>${unitTpl('room',live)}</div>
    <section class="panel mix"><div class="ph"><h3>Mix</h3><button class="match" role="switch"><span class="mg"></span><span>Level match</span><span class="sw"><i></i></span></button></div>
      <div class="bars" role="group" aria-label="Mix bars">${KEYS.map(bar).join('')}</div></section>
    <section class="panel io out"><h3>Out</h3>${ctlTpl('output',live)}${vm}<div class="read"></div></section>
  </main>
  <div class="sheet-wrap"><div class="sheet"></div></div>
  <div class="toast" role="status"></div>
</div>`;
  const root=el.firstElementChild, $=s=>root.querySelector(s), $$=s=>[...root.querySelectorAll(s)];

  const anySolo=()=>KEYS.some(k=>S.solo[k]);
  const audible=k=>!S.mute[k]&&(!anySolo()||S.solo[k]);
  const slotOn=k=>S.slots[k].on&&S.slots[k].state==='loaded';
  const curName=()=>S.presets[S.preset].name;
  const dirty=()=>{S.dirty[curName()]=true;};
  /* A stand-in for the real loudness.
     Level match makes up for the bars, the Drive and a panel that is switched off, so the mix is as loud as the trimmed input.
     It never touches Input or Output. It holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix. */
  function levels(){
    const on=k=>k==='clean'||slotOn(k)?1:0;
    const gd=Math.pow(10,inDb(S.drive)*0.35/20);
    const sum=(c,a,r)=>Math.sqrt(c*c+Math.pow(a*1.9*gd,2)+Math.pow(r*0.8,2));
    const full=sum(S.lv.clean,S.lv.amp*on('amp'),S.lv.room*on('room'));
    const lv=k=>audible(k)?S.lv[k]*on(k):0;
    const heard=sum(lv('clean'),lv('amp'),lv('room'));
    const inLevel=-18+inDb(S.input);
    if(full<1e-4) return {inLevel,out:-90,gain:null};
    const gain=-20*Math.log10(full);
    if(heard<1e-4) return {inLevel,out:-90,gain};
    return {inLevel, out:inLevel+20*Math.log10(heard)+(S.match?gain:0)+outDbOf(S.output), gain};
  }
  /* One way to read and change any control, for the bars, the tiles and the control sheet. */
  const isLayer=k=>KEYS.includes(k);
  const cget=k=>isLayer(k)?S.lv[k]:S[k];
  const textAt=(k,v)=>isLayer(k)?fmtPct(v):T[k].text(v);
  const clabel=k=>isLayer(k)?NAME[k]+' level':(T[k].aria||T[k].label);
  const cdef=k=>isLayer(k)?DEF[k]:T[k].def;
  const cfine=k=>isLayer(k)?.01:T[k].fine;
  function cset(k,v){ v=clamp(v);
    if(!isLayer(k)&&T[k].steps){const n=T[k].steps.length-1; v=Math.round(v*n)/n;}
    if(isLayer(k)) S.lv[k]=v; else S[k]=v; dirty(); }
  const meter=(sel,d)=>{ const h=clamp((d+60)/66)*100, key=sel.slice(1), box=$(sel);
    box.querySelectorAll('.fill').forEach((f,j)=>{const hh=Math.max(0,h-(j?1.4:0)); f.style.clipPath=`inset(${(100-hh).toFixed(1)}% 0 0 0 round 4px)`;});
    if(d>0) S.clip[key]=true; box.classList.toggle('clipd',S.clip[key]);
    box.querySelector('.read').textContent=fmtDb(d); };

  function paint(){
    root.className='pl th-'+S.theme;
    $$('.io .ctl').forEach(c=>paintCtl(c,S));
    $$('.unit').forEach(u=>paintUnit(u,S));
    $$('.barc').forEach(c=>{const k=c.dataset.k, v=S.lv[k], off=k!=='clean'&&!slotOn(k);
      c.classList.toggle('muted',!off&&!audible(k)); c.classList.toggle('poff',off);
      c.querySelector('.fill').style.height=(off?Math.max(v,.04):v)*100+'%';
      c.querySelector('.ic').innerHTML=IC[k](v);
      c.querySelector('small').textContent=off?'Off':fmtPct(v);
      c.querySelector('.hit').setAttribute('aria-valuetext',fmtPct(v));
      c.querySelector('.m').classList.toggle('on',S.mute[k]); c.querySelector('.m').setAttribute('aria-pressed',S.mute[k]);
      c.querySelector('.s').classList.toggle('on',S.solo[k]); c.querySelector('.s').setAttribute('aria-pressed',S.solo[k]);
    });
    const L=levels();
    $('.match .sw').classList.toggle('on',S.match); $('.match').setAttribute('aria-checked',S.match);
    $('.match .mg').textContent=S.match&&L.gain!=null?fmtDb(L.gain):'';
    meter('.in',L.inLevel); meter('.out',L.out);
    const fd=$('.feed'), roomOn=slotOn('room');
    fd.classList.toggle('dis',!roomOn);
    fd.querySelector('.ft').innerHTML=UI.into+'<span>'+(!roomOn?'The room is off':!slotOn('amp')?'Room hears the clean sound':S.feed?'Room hears the amp and the clean sound':'Room hears the amp')+'</span>';
    fd.querySelector('.pre').textContent=roomOn&&slotOn('amp')?'pre-fader':'';
    $('.pname span').textContent=curName();
    $('.preset').classList.toggle('edited',!!S.dirty[curName()]);
  }

  let tt; function toast(m){const t=$('.toast'); t.textContent=m; t.classList.add('show'); clearTimeout(tt); tt=setTimeout(()=>t.classList.remove('show'),5000);}

  /* Sheets. Each one has the same size and the same top, and stays open until Done. */
  const wrap=$('.sheet-wrap'), sheet=$('.sheet');
  function close(){wrap.classList.remove('open'); S.learn=null; S.linking=null;}
  function show(title,body,foot,cls){
    sheet.className='sheet '+(cls||'');
    sheet.innerHTML=`<div class="sh-top"><b>${title}</b><button class="done raised">Done</button></div>${body}${foot?`<div class="foot">${foot}</div>`:''}`;
    wrap.classList.add('open'); sheet.querySelector('.done').onclick=close;
    const b=sheet.querySelector('.body'); if(b){const more=()=>b.classList.toggle('more',b.scrollTop+b.clientHeight<b.scrollHeight-2); b.addEventListener('scroll',more); more();}
  }
  const rowp=(name,sub,right,sel,data)=>`<button class="rowp ${sel?'sel':''}" ${data}><div><b>${name}</b><span>${sub}</span></div><span>${right||''}</span><span class="ck">${sel?'✓':''}</span></button>`;

  function setSlot(k,next){
    const prev=S.slots[k];
    if(k==='amp'){ /* Loading your own amp plugin turns Cab off. Leaving it brings Cab back to what it was. */
      if(next.src==='plugin'&&prev.src!=='plugin'){S.cabKeep=S.cab; S.cab=0;}
      else if(next.src!=='plugin'&&prev.src==='plugin'&&S.cabKeep!=null){S.cab=S.cabKeep; S.cabKeep=null;}
    }
    S.slots[k]=next; dirty();
  }
  function picker(k,tab){
    const what=UNIT[k].what, cur=()=>S.slots[k];
    tab=tab==null?(cur().src==='plugin'?1:cur().src==='file'?2:0):tab;
    const is=(src,name)=>cur().state==='loaded'&&cur().src===src&&cur().name===name;
    const plugRows=()=>{const q=S.q.trim().toLowerCase(), hit=p=>!q||(p.name+' '+p.maker).toLowerCase().includes(q);
      const row=p=>rowp(p.name,p.maker,p.lat?'adds '+p.lat+' ms':'',is('plugin',p.name),`data-p="${p.name}"`);
      const rec=PLUG.filter(p=>RECENT[k].includes(p.name)&&hit(p)), all=PLUG.filter(hit);
      if(!all.length) return `<p class="note" style="padding:16px 14px">No plugin has that name.</p>`;
      return (rec.length&&!q?`<div class="grp-t">Used lately</div><div class="list">${rec.map(row).join('')}</div>`:'')+`<div class="grp-t">All plugins</div><div class="list">${all.map(row).join('')}</div>`;};
    let body='';
    if(tab===0) body=`<div class="list" style="margin-top:10px">${B[k].map((p,i)=>rowp(p.name,p.note,'',is('builtin',p.name),`data-i="${i}"`)).join('')}</div>`;
    else if(tab===1) body=S.scan?`<div class="scan">Looking for the plugins on this computer. 124 of 310 checked.<div class="pb inset"><i></i></div><p class="note" style="padding:12px 0 0">A plugin that crashes while it is checked is skipped, and your DAW stays up.</p></div>`
      :`<input class="search inset" type="search" placeholder="Search your plugins" value="${S.q.replace(/"/g,'&quot;')}"><div class="plugs">${plugRows()}</div>`;
    else body=`<div class="list" style="margin-top:10px">${cur().src==='file'&&cur().state==='loaded'?rowp(cur().name,'Loaded from a file','',true,''):''}${rowp(k==='amp'?'Choose an amp capture file':'Choose a room recording file',k==='amp'?'A .nam file. Many free ones are shared online.':'An impulse response, as a .wav file.','',false,'data-f="1"')}</div>`;
    const hasPlug=cur().src==='plugin'&&cur().state==='loaded';
    show(`Choose the ${what}`,
      `<div class="seg inset">${['Built in','Your plugins','From a file'].map((n,i)=>`<button class="${i===tab?'on':''}" data-t="${i}">${n}</button>`).join('')}</div><div class="body">${body}</div>`,
      `<button class="link" data-a="none">Remove the ${what}</button>${tab===1&&!S.scan?`<button class="link" data-a="scan">Look for plugins again</button>`:''}${hasPlug?`<button class="link" data-a="knobs">Knobs for the DAW</button>`:''}`,'pick-'+k);
    sheet.querySelectorAll('.seg button').forEach(b=>b.onclick=()=>picker(k,+b.dataset.t));
    const wire=()=>sheet.querySelectorAll('.rowp').forEach(b=>b.onclick=()=>{
      if(b.dataset.i!=null) setSlot(k,builtin(k,+b.dataset.i));
      else if(b.dataset.p){const p=PLUG.find(x=>x.name===b.dataset.p), was=cur().src; setSlot(k,Object.assign({src:'plugin',on:true,state:'loaded'},p));
        if(k==='amp'&&was!=='plugin') toast('Cab is now off, because most amp plugins have their own cabinet. Tap Cab to turn it back on.');}
      else if(b.dataset.f) setSlot(k,{src:'file',name:k==='amp'?'my-amp-capture.nam':'my-room.wav',lat:0,on:true,state:'loaded'});
      else return;
      paint(); picker(k,tab);});
    wire();
    const q=sheet.querySelector('.search');
    if(q) q.oninput=()=>{S.q=q.value; sheet.querySelector('.plugs').innerHTML=plugRows(); wire();};
    sheet.querySelectorAll('.foot .link').forEach(b=>b.onclick=()=>{const a=b.dataset.a;
      if(a==='none'){setSlot(k,{src:'none',name:'',lat:0,on:true,state:'empty'}); paint(); picker(k,tab);}
      else if(a==='scan'){S.scan=true; picker(k,1); setTimeout(()=>{S.scan=false; if(wrap.classList.contains('open')&&sheet.classList.contains('pick-'+k)) picker(k,1);},2600);}
      else if(a==='knobs') knobs(k);});
  }

  function presets(){
    const row=(p,i)=>`<div class="tg ${i===S.preset?'rowk learn':'rowk'}"><button class="link" style="text-decoration:none;color:var(--ink)!important;flex:1;text-align:left" data-load="${i}"><b>${i===S.preset?'✓ ':''}${p.name}</b>${S.dirty[p.name]?' <span style="display:inline">Edited</span>':''}</button>${p.own?`<div class="acts"><button class="link" data-ren="${i}">Rename</button><button class="link" data-del="${i}">Delete</button></div>`:''}</div>`;
    const own=S.presets.map((p,i)=>[p,i]).filter(x=>x[0].own), fac=S.presets.map((p,i)=>[p,i]).filter(x=>!x[0].own);
    show('Presets',`<div class="body"><div class="set">
      <div class="grp"><b>Yours</b>${own.length?own.map(x=>row(x[0],x[1])).join(''):'<p class="note">You have no presets yet. Tap Save as new to keep the sound you hear now.</p>'}</div>
      <div class="grp"><b>Built in</b>${fac.map(x=>row(x[0],x[1])).join('')}</div>
      <p class="note">A change you make is kept with its preset until you close the project, even when you step to another preset and back. Save keeps it for good.</p></div></div>`,
      `<button class="val raised" style="height:44px;padding:0 20px;border-radius:22px" data-a="save">Save</button><button class="val raised" style="height:44px;padding:0 20px;border-radius:22px" data-a="saveas">Save as new</button><span style="flex:1"></span>`);
    sheet.querySelectorAll('[data-load]').forEach(b=>b.onclick=()=>{S.preset=+b.dataset.load; paint(); presets();});
    sheet.querySelectorAll('[data-ren]').forEach(b=>b.onclick=()=>toast('A box opens where you type the new name.'));
    sheet.querySelectorAll('[data-del]').forEach(b=>b.onclick=()=>{const i=+b.dataset.del, n=S.presets[i].name; S.presets.splice(i,1); if(S.preset>=i) S.preset=Math.max(0,S.preset-1); paint(); presets(); toast('Deleted "'+n+'". Tap here to bring it back.');});
    sheet.querySelector('[data-a="save"]').onclick=()=>{save(); presets();};
    sheet.querySelector('[data-a="saveas"]').onclick=()=>{saveAs(); presets();};
  }
  function saveAs(){const base=curName().replace(/ \d+$/,''); let n=2; while(S.presets.some(p=>p.name===base+' '+n)) n++;
    const old=curName(); S.presets.push({name:base+' '+n,own:true}); delete S.dirty[old]; S.preset=S.presets.length-1; paint(); toast('Saved as "'+curName()+'". Rename it in the preset list.');}
  function save(){ if(!S.presets[S.preset].own){saveAs(); return;} delete S.dirty[curName()]; paint(); toast('Saved "'+curName()+'"'); }

  /* The sheet for one control: exact steps, reset and MIDI learn. Press and hold a control, or right click it. */
  function ctlSheet(k){
    const cc=S.midi[k], learning=S.learn===k;
    show(clabel(k),`<div class="body"><div class="cs">
      <div class="big">${textAt(k,cget(k))}</div>
      <div class="stp"><button class="raised" data-d="-1" aria-label="A little less">−</button><button class="raised" data-d="1" aria-label="A little more">+</button></div>
      <button class="link" data-a="reset">Reset to ${textAt(k,cdef(k))}</button>
      <div class="set wide"><div class="grp"><b>MIDI</b><div class="tg rowk ${learning?'learn':''}"><div><b>${cc!=null?'Linked to CC '+cc:'Not linked'}</b><span>${learning?'Now move a knob or a fader on your controller.':'Link this control to a knob on your controller.'}</span></div>
        <div class="acts">${cc!=null&&!learning?`<button class="link" data-a="clear">Clear</button>`:''}<button class="val raised" data-a="learn">${learning?'Cancel':'Learn'}</button></div></div></div></div>
    </div></div>`);
    sheet.querySelectorAll('[data-d]').forEach(b=>b.onclick=()=>{cset(k,cget(k)+(+b.dataset.d)*cfine(k)); paint(); ctlSheet(k);});
    sheet.querySelector('[data-a="reset"]').onclick=()=>{cset(k,cdef(k)); paint(); ctlSheet(k);};
    const cl=sheet.querySelector('[data-a="clear"]'); if(cl) cl.onclick=()=>{delete S.midi[k]; ctlSheet(k);};
    sheet.querySelector('[data-a="learn"]').onclick=()=>{ if(learning){S.learn=null; ctlSheet(k); return;}
      S.learn=k; ctlSheet(k); setTimeout(()=>{ if(S.learn===k){S.midi[k]=20+ALLKEYS.indexOf(k); S.learn=null; if(wrap.classList.contains('open')) ctlSheet(k);} },1600);};
  }

  /* Eight knobs that let the DAW reach inside a plugin you loaded. */
  function knobs(k){
    const s=S.slots[k], has=s.src==='plugin'&&s.state==='loaded', T2=UNIT[k].title;
    const rows=S.links[k].map((n,i)=>{const on=S.linking&&S.linking[0]===k&&S.linking[1]===i;
      return `<div class="tg rowk ${on?'learn':''}"><div><b>${T2} knob ${i+1}</b><span>${on?'Now move a control in the plugin\'s window.':n?'Turns "'+n+'" in '+s.name:'Not linked'}</span></div><div class="acts">${n&&!on?`<button class="link" data-c="${i}">Clear</button>`:''}<button class="val raised" data-l="${i}">${on?'Cancel':'Link'}</button></div></div>`;}).join('');
    show(`Knobs for the ${UNIT[k].what} plugin`,`<div class="body"><div class="set">${has
      ?`<p class="note">A DAW cannot see inside ${s.name}. Link a knob to a control in the plugin, and the DAW can then automate it as "${T2} knob 1" to "${T2} knob 8".</p><div class="grp">${rows}</div>`
      :`<p class="note" style="padding-top:12px">Load your own plugin in the ${T2} panel first. The built-in sounds need no linking, because their controls are already in the DAW.</p>`}</div></div>`,
      has?`<button class="link" data-a="open">Open plugin</button>`:'');
    sheet.querySelectorAll('[data-l]').forEach(b=>b.onclick=()=>{const i=+b.dataset.l;
      if(S.linking&&S.linking[1]===i){S.linking=null; knobs(k); return;}
      S.linking=[k,i]; knobs(k); setTimeout(()=>{ if(S.linking&&S.linking[0]===k&&S.linking[1]===i){S.links[k][i]=KNOBNAMES[i]; S.linking=null; if(wrap.classList.contains('open')) knobs(k);} },1700);});
    sheet.querySelectorAll('[data-c]').forEach(b=>b.onclick=()=>{S.links[k][+b.dataset.c]=null; knobs(k);});
    const o=sheet.querySelector('[data-a="open"]'); if(o) o.onclick=()=>toast('Opens the '+s.name+' window');
  }

  function settings(){
    const lat=slotOn('amp')?S.slots.amp.lat:0;
    const sw=(k,t)=>`<div class="tg"><span>${t}</span><button class="sw ${S.outs[k]?'on':''}" data-o="${k}" role="switch" aria-label="${t}"><i></i></button></div>`;
    const seg=(key,opts,sel)=>`<div class="seg inset" data-g="${key}">${opts.map((n,i)=>`<button class="${i===sel?'on':''}" data-v="${i}">${n}</button>`).join('')}</div>`;
    const dev=(a,b)=>`<div class="tg"><span>${a}</span><button class="val raised" data-dev="1">${b}</button></div>`;
    const linked=Object.keys(S.midi);
    show('Settings',`<div class="body"><div class="set">
      ${opt.standalone?`<div class="grp"><b>Sound and MIDI devices</b>${dev('Sound comes in from','Inputs 1 and 2')}${dev('Sound goes out to','Outputs 1 and 2')}${dev('Sound device','Audio interface')}${dev('Quality (sample rate)','48 kHz')}${dev('Response time (buffer)','128 samples, 2.7 ms')}${dev('MIDI comes in from','All controllers')}<p class="note">These show only in the standalone app. In a DAW, the DAW sets them.</p></div>`:''}
      <div class="grp"><b>Window size</b>${seg('size_ui',['75%','100%','125%','150%','200%'],S.size_ui)}<p class="note" style="margin-top:6px">Only the sizes that fit on your screen are offered. On a touch screen, 125% or more is easier to hit.</p></div>
      <div class="grp"><b>Theme</b>${seg('theme',['Light','Dark','Follow the computer'],S.themeMode==='system'?2:S.theme==='light'?0:1)}<p class="note" style="margin-top:6px">A tap on the Noise Meld logo also switches light and dark.</p></div>
      <div class="grp"><b>The room hears</b>${seg('feed',['The amp','The amp and the clean sound'],S.feed)}<p class="note" style="margin-top:6px">The room is fed before the Amp bar (pre-fader), so the Amp bar and Amp Mute do not change it.</p></div>
      <div class="grp"><b>Extra outputs</b>${sw('clean','Clean on outputs 3 and 4')}${sw('amp','Amp on outputs 5 and 6')}${sw('room','Room on outputs 7 and 8')}<p class="note">The main mix is always on outputs 1 and 2. Some DAWs, such as Logic and Live, only show the main mix.</p></div>
      <div class="grp"><b>MIDI control</b>${linked.length?linked.map(k=>`<div class="tg rowk"><div><b>${clabel(k)}</b><span>CC ${S.midi[k]}</span></div><button class="link" data-m="${k}">Clear</button></div>`).join('')+`<button class="link" data-m="*">Clear all</button>`:''}
        <p class="note">${linked.length?'':'Nothing is linked yet. '}To link a control, press and hold it (or right click it), then tap Learn. Every control is also a plugin parameter, so your DAW can automate and map it.</p></div>
      <div class="grp"><b>Knobs for your own plugins</b><div class="tg"><span>Amp plugin</span><button class="val raised" data-kn="amp">8 knobs</button></div><div class="tg"><span>Room plugin</span><button class="val raised" data-kn="room">8 knobs</button></div></div>
      <p class="note">${lat?`The clean sound waits ${lat} ms so it lines up with the amp. The DAW is told about the delay.`:'The amp adds no delay, so the clean sound plays as is.'}</p>
    </div></div>`);
    sheet.querySelectorAll('.tg .sw').forEach(b=>b.onclick=()=>{const k=b.dataset.o; S.outs[k]=!S.outs[k]; b.classList.toggle('on',S.outs[k]);});
    sheet.querySelectorAll('[data-dev]').forEach(b=>b.onclick=()=>toast('Opens the list of choices'));
    sheet.querySelectorAll('[data-m]').forEach(b=>b.onclick=()=>{ if(b.dataset.m==='*') S.midi={}; else delete S.midi[b.dataset.m]; settings();});
    sheet.querySelectorAll('[data-kn]').forEach(b=>b.onclick=()=>knobs(b.dataset.kn));
    sheet.querySelectorAll('.seg').forEach(g=>g.querySelectorAll('button').forEach(b=>b.onclick=()=>{
      const key=g.dataset.g, v=+b.dataset.v; g.querySelectorAll('button').forEach(x=>x.classList.toggle('on',x===b));
      if(key==='feed'){S.feed=v; dirty(); paint();} else if(key==='size_ui') S.size_ui=v;
      else if(key==='theme'){ S.themeMode=['light','dark','system'][v]; if(v<2) S.theme=S.themeMode; paint(); }
    }));
  }
  function licenses(){
    show('Licenses and credits',`<div class="body"><div class="set"><div class="grp">${LICENSES.map(l=>`<div class="tg rowk"><div><b>${l[0]}</b><span>${l[1]}</span></div><span class="s12">${l[2]}</span></div>`).join('')}</div>
      <p class="note">Split Mix itself is open source under the AGPLv3 license. Each built-in amp, cabinet and room is listed here with its maker.</p></div></div>`,
      `<button class="link" data-a="back">Back to About</button>`);
    sheet.querySelector('[data-a="back"]').onclick=about;
  }
  function about(){
    show('About',`<div class="body"><div class="about"><span class="alogo">${IC.logo()}</span>
        <p class="aname">split mix<small>Version 1.0, by Noise Meld</small></p>
        <p class="note">One synth, three ways: clean, amp and room. Split Mix is free, and its code is open.</p>
        <button class="pill raised support">Support Split Mix</button>
        <p class="note">If Split Mix helps your music, a small gift keeps it free.</p>
        <button class="link lic">Licenses and credits</button></div></div>`);
    sheet.querySelector('.support').onclick=()=>toast('Opens the support page in your web browser');
    sheet.querySelector('.lic').onclick=licenses;
  }

  paint();
  const api={S,paint,picker,settings,about,presets,ctlSheet,knobs,licenses,toast};
  if(!live) return api;

  /* Press and hold (or right click) opens the control sheet. */
  function holdable(el,fn){ let t=null,sx=0,sy=0; const stop=()=>{clearTimeout(t); t=null;};
    el.addEventListener('pointerdown',e=>{ if(e.button>0) return; sx=e.clientX; sy=e.clientY; stop(); t=setTimeout(()=>{t=null; el._held=true; fn();},550); });
    el.addEventListener('pointermove',e=>{ if(t&&Math.hypot(e.clientX-sx,e.clientY-sy)>6) stop(); });
    ['pointerup','pointercancel'].forEach(n=>el.addEventListener(n,stop));
    el.addEventListener('contextmenu',e=>{e.preventDefault(); stop(); fn();});
  }

  /* Tiles: drag up or down, scroll, or use the arrow keys. A double tap resets. A stepped tile, like Cab, moves one step per tap. */
  $$('.ctl').forEach(c=>{
    const k=c.dataset.k, cfg=T[k], tile=c.querySelector('.tile'), bub=c.querySelector('.bub'), n=cfg.steps?cfg.steps.length-1:0;
    let sy=0,sv0=0,drag=false,lastTap=0,moved=false,hide;
    const show=()=>{bub.textContent=cfg.text(S[k]); bub.classList.add('show'); clearTimeout(hide); hide=setTimeout(()=>bub.classList.remove('show'),900);};
    holdable(tile,()=>{drag=false; tile.classList.remove('press'); ctlSheet(k);});
    tile.addEventListener('pointerdown',e=>{ if(e.button>0) return; drag=true;moved=false;tile._held=false;sy=e.clientY;sv0=S[k];tile.setPointerCapture(e.pointerId);tile.classList.add('press');show();});
    tile.addEventListener('pointermove',e=>{if(!drag)return; const dy=sy-e.clientY; if(Math.abs(dy)>3) moved=true; if(moved){cset(k,sv0+dy/220*(e.shiftKey?0.25:1)); paint(); show();}});
    const up=()=>{ if(!drag){tile.classList.remove('press'); return;} drag=false; tile.classList.remove('press'); if(moved||tile._held) return;
      const now=Date.now();
      if(n){ cset(k,(Math.round(S[k]*n)+1)%(n+1)/n); paint(); show(); }
      else if(now-lastTap<320){ cset(k,cfg.def); paint(); show(); lastTap=0; } else lastTap=now; };
    tile.addEventListener('pointerup',up); tile.addEventListener('pointercancel',up);
    tile.addEventListener('wheel',e=>{e.preventDefault(); cset(k,n?S[k]-Math.sign(e.deltaY)/n:S[k]-e.deltaY*0.0012); paint(); show();},{passive:false});
    tile.addEventListener('keydown',e=>{const big=n?1/n:.1, small=n?1/n:.02;
      const st={ArrowUp:small,ArrowRight:small,ArrowDown:-small,ArrowLeft:-small,PageUp:big,PageDown:-big}[e.key];
      if(st!=null){e.preventDefault(); cset(k,S[k]+st);} else if(e.key==='Home') cset(k,0); else if(e.key==='End') cset(k,1); else return; paint(); show();});
  });

  /* Mix bars.
     Only the track takes a touch (plus 12 above and below it). The first 10 of movement decide the gesture:
     mostly up or down keeps the finger on that one bar until it lifts; mostly sideways is a sweep across the bars. */
  const bts=()=>$$('.barc .bt');
  const valAt=(i,y)=>{const tr=bts()[i].querySelector('.track').getBoundingClientRect(); return clamp(1-(y-tr.top)/tr.height);};
  const barAt=x=>{let best=0,bd=1e9; bts().forEach((t,i)=>{const r=t.getBoundingClientRect(), d=Math.abs(x-(r.left+r.right)/2); if(d<bd){bd=d;best=i;}}); return best;};
  const bub=i=>{const b=$$('.barc')[i].querySelector('.bub'); b.textContent=fmtPct(S.lv[KEYS[i]]); b.classList.add('show'); clearTimeout(b._h); b._h=setTimeout(()=>b.classList.remove('show'),900);};
  const press=i=>bts().forEach((t,j)=>t.classList.toggle('press',j===i));
  let g=null;
  $$('.barc').forEach((c,i)=>{const k=KEYS[i], h=c.querySelector('.hit'), lab=c.querySelector('.lab');
    h.addEventListener('pointerdown',e=>{ if(e.button>0) return; h.setPointerCapture(e.pointerId);
      g={i0:i,x0:e.clientX,y0:e.clientY,mode:null,lastI:i,lastV:valAt(i,e.clientY)}; cset(k,g.lastV); press(i); bub(i); paint();});
    h.addEventListener('pointermove',e=>{ if(!g) return; const dx=e.clientX-g.x0, dy=e.clientY-g.y0;
      if(!g.mode&&Math.hypot(dx,dy)>=10) g.mode=Math.abs(dx)>Math.abs(dy)?'sweep':'lock';
      const j=g.mode==='sweep'?barAt(e.clientX):g.i0, v=valAt(j,e.clientY);
      if(g.mode==='sweep'&&Math.abs(j-g.lastI)===2){const m=(j+g.lastI)/2; cset(KEYS[m],(v+g.lastV)/2); bub(m);}
      cset(KEYS[j],v); bub(j); press(j); g.lastI=j; g.lastV=v; paint();});
    const end=()=>{g=null; press(-1);};
    h.addEventListener('pointerup',end); h.addEventListener('pointercancel',end);
    h.addEventListener('wheel',e=>{e.preventDefault(); cset(k,S.lv[k]-e.deltaY*0.0012); paint(); bub(i);},{passive:false});
    h.addEventListener('keydown',e=>{const st={ArrowUp:.02,ArrowRight:.02,ArrowDown:-.02,ArrowLeft:-.02,PageUp:.1,PageDown:-.1}[e.key];
      if(st!=null){e.preventDefault(); cset(k,S.lv[k]+st);} else if(e.key==='Home') cset(k,0); else if(e.key==='End') cset(k,1);
      else if(e.key==='m'||e.key==='M'){S.mute[k]=!S.mute[k]; dirty();} else if(e.key==='s'||e.key==='S'){S.solo[k]=!S.solo[k]; dirty();} else return; paint(); bub(i);});
    h.addEventListener('contextmenu',e=>{e.preventDefault(); g=null; press(-1); ctlSheet(k);});
    /* The name under the bar: a double tap resets the level, and press and hold opens the control sheet. */
    let lastTap=0; holdable(lab,()=>ctlSheet(k));
    lab.addEventListener('click',()=>{ if(lab._held){lab._held=false; return;} const now=Date.now(); if(now-lastTap<350){cset(k,DEF[k]); paint(); bub(i); lastTap=0;} else lastTap=now; });
    c.querySelector('.m').onclick=()=>{S.mute[k]=!S.mute[k]; dirty(); paint();};
    c.querySelector('.s').onclick=()=>{S.solo[k]=!S.solo[k]; dirty(); paint();};
  });

  ['in','out'].forEach(k=>{$('.'+k+' .vm').onclick=()=>{S.clip[k]=false; paint();};});
  $('.feed').onclick=()=>{ if(!slotOn('room')) return; if(!slotOn('amp')){toast('The amp is off, so the room hears the clean sound.'); return;} S.feed=S.feed?0:1; dirty(); paint();};
  $('.nm').onclick=()=>{S.theme=S.theme==='light'?'dark':'light'; S.themeMode=S.theme; paint();};
  $('.match').onclick=()=>{S.match=!S.match; dirty(); paint(); toast(S.match?'Level match is on. The mix stays as loud as the input.':'Level match is off. Higher bars and more Drive make a louder mix.');};
  $('.prev').onclick=()=>{S.preset=(S.preset+S.presets.length-1)%S.presets.length; paint();};
  $('.next').onclick=()=>{S.preset=(S.preset+1)%S.presets.length; paint();};
  $('.pname').onclick=presets;
  $('.sv').onclick=save;
  $('.info').onclick=about;
  $('.gear').onclick=settings;
  wrap.addEventListener('pointerdown',e=>{if(e.target===wrap) close();});
  $$('.unit').forEach(u=>{const k=u.dataset.s;
    u.addEventListener('click',e=>{const b=e.target.closest('button'); if(!b) return; const s=S.slots[k];
      if(b.classList.contains('pwr')){ if(s.state!=='loaded'){picker(k); return;} s.on=!s.on; dirty(); paint();
        toast(k==='amp'?(s.on?'The amp is on.':'The amp is off. The room now hears the clean sound.'):(s.on?'The room is on.':'The room is off, so that layer is silent.')); return;}
      const a=b.dataset.a;
      if(a==='chg') picker(k);
      else if(a==='open') toast('Opens the '+s.name+' window');
      else if(a==='prev'||a==='next'){const n=B[k].length, i=(s.i+(a==='next'?1:n-1))%n, on=s.on; S.slots[k]=builtin(k,i); S.slots[k].on=on; dirty(); paint();}
    });
  });
  return api;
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
/* One sheet by itself, cut out of a full plugin, for the design pages. */
function sheetDemo(box,open,opt={}){
  const s=opt.scale||1, crop=document.createElement('div'), sc=document.createElement('div');
  crop.className='crop'; crop.style.width=(600*s)+'px'; crop.style.height=(520*s)+'px';
  sc.className='scaler'; sc.style.transform=`scale(${s})`; sc.style.left=(-180*s)+'px'; sc.style.top=(-62*s)+'px';
  crop.appendChild(sc); box.appendChild(crop);
  const api=plugin(sc,Object.assign({interactive:true},opt)); open(api); return api;
}
/* The states of a mix bar, for the design pages: normal, muted and switched off. */
function barDemo(box,theme){
  const one=(k,v,cls,name,val)=>`<div class="barc ${cls}" data-k="${k}"><div class="tile bt"><div class="track"><div class="fill" style="height:${v*100}%"></div></div><div class="ic">${IC[k](v)}</div></div><div class="lab">${name}<small>${val}</small></div></div>`;
  box.innerHTML=`<div class="pl demo th-${theme||'light'}"><div class="bars">${one('amp',.6,'','Playing','60%')}${one('amp',.6,'muted','Muted','60%')}${one('amp',.6,'poff','Switched off','Off')}</div></div>`;
}
window.TM={IC,UI,NM,T,mount,plugin,unitDemo,sheetDemo,barDemo,B,PLUG};
})();
