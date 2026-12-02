/* Split Mix look ideas, 2026-12-02. Runs after the locked kit.js and changes nothing in it on disk.
   It makes live copies of the real mockup and adds the ideas on top. The sound is made up: no audio plays. */
(function(){
'use strict';

/* ---------- 1. One Filter knob (Michael's call, 2026-12-02) ---------- */
/* Middle is off. Right of the middle is a low cut, 20 to 500 Hz. Left of the middle is a high cut, 20 kHz down to 1 kHz. */
const DEAD=0.04;
const side=v=>{const t=(v-0.5)*2; return Math.abs(t)<DEAD?0:t>0?1:-1;};
const amount=v=>(Math.abs((v-0.5)*2)-DEAD)/(1-DEAD);
const filtText=v=>{ const s=side(v); if(!s) return 'Off'; const a=amount(v);
  if(s>0){ const hz=20*Math.pow(25,a); return (hz<100?Math.round(hz):Math.round(hz/5)*5)+' Hz'; }
  const hz=20000*Math.pow(1/20,a); return hz>=9950?Math.round(hz/1000)+' kHz':(hz/1000).toFixed(1)+' kHz'; };
const filtName=v=>{const s=side(v); return !s?'Filter':s>0?'Low cut':'High cut';};
function filtIcon(v,col){
  const s=side(v);
  if(!s) return sv(`<line x1="12" y1="40" x2="88" y2="40" stroke="${col}" stroke-width="4.5"/><circle cx="50" cy="40" r="5" fill="${col}"/>`);
  const a=amount(v);
  if(s>0){ const x=24+44*a;
    return sv(`<line x1="12" y1="40" x2="${f1(x)}" y2="40" stroke="${col}" stroke-width="2" opacity=".3" stroke-dasharray="3 6"/><path d="M${f1(x-14)} 80 C ${f1(x-4)} 80, ${f1(x-6)} 40, ${f1(x+10)} 40 L 88 40" stroke="${col}" stroke-width="4.5"/>`); }
  const x=76-44*a;
  return sv(`<line x1="${f1(x)}" y1="40" x2="88" y2="40" stroke="${col}" stroke-width="2" opacity=".3" stroke-dasharray="3 6"/><path d="M12 40 L ${f1(x-10)} 40 C ${f1(x+6)} 40, ${f1(x+4)} 80, ${f1(x+14)} 80" stroke="${col}" stroke-width="4.5"/>`);
}
T.lowcut={label:'Filter',aria:'Amp filter',icon:v=>filtIcon(v,'var(--amp)'),text:filtText,def:.5,fine:.01};
T.rfilt={label:'Filter',aria:'Room filter',icon:v=>filtIcon(v,'var(--room-line)'),text:filtText,def:.5,fine:.01};
UNIT.room.tiles=['rfilt','size','dist','rtone'];
H.lowcut='Filter. Right of the middle cuts the lows before the amp. Left of the middle cuts the highs after the amp. The middle is off.';
H.rfilt='Filter. Right of the middle cuts the lows of the room. Left of the middle cuts the highs. The middle is off.';
H.band='The display shows the three layers as they go to the output. Tap it to change the view.';
/* Green for the input */
T.input.icon=v=>IC.inp(v,'var(--clean)');

/* ---------- 2. A made-up sound, so the meters and displays have something to show ---------- */
const PAT=[1,0,0,.6,0,0,.8,0,.9,0,0,.5,0,.7,0,0,1,0,.6,0,0,.8,0,0,.9,0,0,0,0,0,0,0], STEP=0.15;
function env(t){ const n=Math.floor(t/STEP); let v=0;
  for(let j=0;j<12;j++){ const i=n-j, vel=PAT[((i%32)+32)%32]; if(!vel) continue;
    const d=t-i*STEP, a=d<0.008?d/0.008:Math.exp(-(d-0.008)/0.30); if(vel*a>v) v=vel*a; }
  return v; }
const db=a=>20*Math.log10(Math.max(a,1e-5));
const cw=(p,t)=>0.62*Math.sin(2*Math.PI*p)+0.26*Math.sin(4*Math.PI*p+0.6+0.5*Math.sin(t*0.9))+0.12*Math.sin(6*Math.PI*p+t*0.6);
const aw=(p,t,k)=>Math.tanh(k*cw(p,t))/Math.tanh(k);
const rw=(p,t)=>0.5*cw(p-0.11-0.03*Math.sin(t*0.7),t-0.2)+0.33*cw(p-0.29+0.04*Math.sin(t*0.5),t-0.5)+0.22*cw(p-0.47,t-0.9);

function newSound(){ return {er:0,pIn:0.02,pFull:0.02,g:1,lc:0,la:0,lr:0,k:3,
  mIn:[-90,-90],mOut:[-90,-90],pkIn:[-90,-90],pkOut:[-90,-90],tIn:[0,0],tOut:[0,0],
  live:{clean:0,amp:0,room:0},hist:[]}; }

function tick(c,t,dt){
  const S=c.S, st=c.st;
  const on=k=>k==='clean'||(S.slots[k].on&&S.slots[k].state==='loaded');
  const anySolo=S.solo.clean||S.solo.amp||S.solo.room;
  const aud=k=>on(k)&&!S.mute[k]&&(!anySolo||S.solo[k])?1:0;
  const inG=Math.pow(10,(-24+48*S.input)/20), drG=Math.pow(10,(-24+48*S.drive)/20), outG=Math.pow(10,(-24+36*S.output)/20);
  const e=0.42*env(t)*inG;
  const ea=on('amp')?0.5*Math.tanh(3*e*drG):0;
  const src=on('amp')?ea+(S.feed?e:0):e;
  const tgt=on('room')?0.8*src:0, rel=0.25+1.6*S.size;
  st.er+=(tgt-st.er)*Math.min(1,dt/(tgt>st.er?0.03:rel));
  st.k=2+8*clamp(S.drive*1.2);
  /* Level match looks at the whole mix and holds still for Mute and Solo. */
  const full=Math.pow(e*S.lv.clean,2)+Math.pow(ea*S.lv.amp,2)+Math.pow(st.er*S.lv.room,2);
  const kk=Math.min(1,dt/1.5); st.pIn+=(e*e-st.pIn)*kk; st.pFull+=(full-st.pFull)*kk;
  const g=S.bypass?1:(S.match?clamp(Math.sqrt(st.pIn/Math.max(st.pFull,1e-7)),0.2,6):1)*outG;
  st.g+=(g-st.g)*Math.min(1,dt/0.08);
  if(S.bypass){ st.lc=e; st.la=0; st.lr=0; }
  else { st.lc=e*S.lv.clean*aud('clean')*st.g; st.la=ea*S.lv.amp*aud('amp')*st.g; st.lr=st.er*S.lv.room*aud('room')*st.g; }
  const o=Math.sqrt(st.lc*st.lc+st.la*st.la+st.lr*st.lr);
  const fall=(m,x)=>Math.max(x,m-26*dt);
  const hold=(pk,tt,m,i)=>{ if(m[i]>=pk[i]){pk[i]=m[i]; tt[i]=t;} else if(t-tt[i]>1.4) pk[i]=Math.max(m[i],pk[i]-30*dt); };
  for(let i=0;i<2;i++){
    st.mIn[i]=fall(st.mIn[i],db(e)-(i?0.9:0)); st.mOut[i]=fall(st.mOut[i],db(o)-(i?0.7:0));
    hold(st.pkIn,st.tIn,st.mIn,i); hold(st.pkOut,st.tOut,st.mOut,i);
  }
  const lv={clean:aud('clean')?e/(0.42*Math.max(inG,.05)):0, amp:aud('amp')?ea/0.45:0, room:aud('room')?st.er/0.36:0};
  KEYS.forEach(k=>{ const x=S.bypass&&k!=='clean'?0:clamp(lv[k]); st.live[k]+=(x-st.live[k])*Math.min(1,dt/(x>st.live[k]?0.02:0.12)); });
  st.hist.push({c:st.lc,a:st.la,r:st.lr,j:0.7+0.3*Math.random()}); if(st.hist.length>520) st.hist.shift();
}

/* ---------- 3. Show it ---------- */
const COL={clean:'#2CCB98',amp:'#DF5F2F',room:'#5C83F2',out:'#E7E8ED',grid:'rgba(255,255,255,.055)',clip:'#E5484D'};
function drawScope(c,t){
  const cv=c.cv, x=c.ctx, W=cv.width, Hh=cv.height, d=c.dpr, mid=Hh/2, A=(Hh/2-6*d), st=c.st, CY=3.5;
  const sh=v=>Math.sign(v)*Math.min(1,1.9*Math.pow(Math.abs(v),0.6)); /* quiet sound still shows */
  x.clearRect(0,0,W,Hh); x.lineWidth=1*d; x.strokeStyle=COL.grid; x.beginPath();
  for(let i=1;i<24;i++){ const gx=Math.round(W*i/24)+.5; x.moveTo(gx,0); x.lineTo(gx,Hh); } x.stroke();
  const tr=[['room',st.lr,p=>rw(p,t)],['amp',st.la,p=>aw(p,t,st.k)],['clean',st.lc,p=>cw(p,t)]];
  x.globalCompositeOperation='lighter'; x.lineJoin='round';
  tr.forEach(([k,l,f])=>{ if(l<0.002) return; x.beginPath();
    for(let px=0;px<=W;px+=3){ const y=mid-A*sh(l*f(px/W*CY)); px?x.lineTo(px,y):x.moveTo(px,y); }
    x.strokeStyle=COL[k]; x.lineWidth=2.6*d; x.shadowColor=COL[k]; x.shadowBlur=7*d; x.stroke(); });
  x.globalCompositeOperation='source-over'; x.shadowBlur=0; x.beginPath();
  for(let px=0;px<=W;px+=3){ const p=px/W*CY, y=mid-A*sh((st.lc*cw(p,t)+st.la*aw(p,t,st.k)+st.lr*rw(p,t))*0.8); px?x.lineTo(px,y):x.moveTo(px,y); }
  x.strokeStyle=COL.out; x.lineWidth=1.3*d; x.stroke();
}
function drawHist(c){
  const cv=c.cv, x=c.ctx, W=cv.width, Hh=cv.height, d=c.dpr, mid=Hh/2, A=(Hh/2-7*d), h=c.st.hist, n=h.length, cw2=2*d, GAIN=1.5;
  x.clearRect(0,0,W,Hh);
  x.setLineDash([5*d,5*d]); x.strokeStyle=COL.clip; x.lineWidth=1*d; x.beginPath();
  x.moveTo(0,mid-A); x.lineTo(W,mid-A); x.moveTo(0,mid+A); x.lineTo(W,mid+A); x.stroke(); x.setLineDash([]);
  const cols=Math.min(n,Math.ceil(W/cw2));
  [['room',o=>o.c+o.a+o.r],['amp',o=>o.c+o.a],['clean',o=>o.c]].forEach(([k,f])=>{
    x.fillStyle=COL[k]; x.beginPath();
    for(let i=0;i<cols;i++){ const o=h[n-1-i], y=A*clamp(GAIN*f(o)*o.j), px=W-i*cw2; i?x.lineTo(px,mid-y):x.moveTo(px,mid-y); }
    for(let i=cols-1;i>=0;i--){ const o=h[n-1-i], y=A*clamp(GAIN*f(o)*o.j), px=W-i*cw2; x.lineTo(px,mid+y); }
    x.closePath(); x.fill(); });
}
function apply(c,t){
  const st=c.st, S=c.S;
  const mtr=(m,pk,key)=>{ const el=c.m[key]; let top=-90;
    el.g.forEach((g,i)=>{ const hh=clamp((m[i]+60)/66)*100, ph=clamp((pk[i]+60)/66)*100;
      g.f.style.clipPath=`inset(${(100-hh).toFixed(1)}% 0 0 0 round 4px)`;
      g.p.style.display=pk[i]<-58?'none':'block'; g.p.style.bottom=`calc(${ph.toFixed(1)}% - 1px)`; g.p.dataset.z=pk[i]>-3?'r':'g';
      if(pk[i]>top) top=pk[i]; });
    if(top>0&&!S.clip[key]){ S.clip[key]=true; el.box.classList.add('clipd'); }
    const txt=fmtDb(Math.round(top*2)/2); if(el.read.textContent!==txt) el.read.textContent=txt; };
  mtr(st.mIn,st.pkIn,'in'); mtr(st.mOut,st.pkOut,'out');
  c.names.forEach(nm=>{ const s=filtName(S[nm.k]); if(nm.node.nodeValue!==s) nm.node.nodeValue=s; });
  if(c.live) KEYS.forEach(k=>{ c.live[k].style.height=(st.live[k]*100).toFixed(1)+'%'; });
  [st.lc,st.la,st.lr].forEach((l,i)=>{ if(c.arcs[i]) c.arcs[i].style.opacity=(0.3+0.7*clamp(l*3.2)).toFixed(2); });
  if(c.cv){ c.mode==='hist'?drawHist(c):drawScope(c,t); }
}

/* ---------- 4. Make the copies ---------- */
const copies=[];
function mountIdea(id,opt){
  const box=document.getElementById(id); if(!box) return null;
  box.classList.add('stage','ideas'); if(opt.cls) box.classList.add(opt.cls);
  const sc=document.createElement('div'); sc.className='scaler'; box.appendChild(sc);
  const api=TM.plugin(sc,{interactive:true,state:{theme:opt.theme||'light'}});
  const full=628+(opt.band?108:0);
  const fit=()=>{ const s=Math.min(1,box.clientWidth/960); sc.style.transform='scale('+s+')'; box.style.height=(full*s)+'px'; };
  fit(); new ResizeObserver(fit).observe(box);
  const root=sc.querySelector('.pl'), c={box,root,api,S:api.S,st:newSound(),vis:true,mode:opt.mode||'scope',m:{},names:[]};
  ['in','out'].forEach(key=>{ const b=root.querySelector('.io.'+key), g=[];
    b.querySelectorAll('.groove').forEach(gr=>{ const p=document.createElement('i'); p.className='pk'; gr.appendChild(p); g.push({f:gr.querySelector('.fill'),p}); });
    c.m[key]={box:b,g,read:b.querySelector('.read')}; });
  ['lowcut','rfilt'].forEach(k=>{ const lab=root.querySelector('.ctl[data-k="'+k+'"] .lab'); if(lab) c.names.push({k,node:lab.firstChild}); });
  if(opt.live){ c.live={}; root.querySelectorAll('.barc').forEach(b=>{ const f=b.querySelector('.fill');
    const l=document.createElement('i'); l.className='live'; const s=document.createElement('i'); s.className='seg'; f.appendChild(l); f.appendChild(s); c.live[b.dataset.k]=l; }); }
  c.arcs=[...root.querySelectorAll('.wm svg path')].filter(p=>p.getAttribute('stroke'));
  if(opt.band){ const band=document.createElement('div'); band.className='band'; band.dataset.help='band';
    band.appendChild(document.createElement('canvas')); root.querySelector('.hd').after(band);
    c.cv=band.querySelector('canvas'); c.ctx=c.cv.getContext('2d'); c.dpr=Math.min(2,window.devicePixelRatio||1);
    c.cv.width=912*c.dpr; c.cv.height=96*c.dpr;
    c.setMode=m=>{ c.mode=m;
      document.querySelectorAll('.modes button[data-for="'+id+'"]').forEach(b=>b.classList.toggle('on',b.dataset.m===m)); };
    band.addEventListener('click',()=>{ if(!c.S.help) c.setMode(c.mode==='hist'?'scope':'hist'); });
    document.querySelectorAll('.modes button[data-for="'+id+'"]').forEach(b=>b.addEventListener('click',()=>c.setMode(b.dataset.m)));
    c.setMode(c.mode); }
  if('IntersectionObserver' in window) new IntersectionObserver(es=>{ c.vis=es[0].isIntersecting; }).observe(box);
  copies.push(c); return c;
}
window.SMIdeas={mountIdea,copies};

let last=performance.now();
function frame(now){ const dt=Math.min(0.05,Math.max(0.001,(now-last)/1000)); last=now;
  copies.forEach(c=>{ if(!c.vis) return; tick(c,now/1000,dt); apply(c,now/1000); });
  requestAnimationFrame(frame); }
window.SMIdeas.start=()=>{ /* Run nine seconds of sound first, so the first picture is full. */
  copies.forEach(c=>{ for(let i=0;i<520;i++) tick(c,1+i/60,1/60); apply(c,1+520/60); });
  requestAnimationFrame(frame); };
})();
