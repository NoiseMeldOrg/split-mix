(function(){
const clamp=(v,a=0,b=1)=>Math.min(b,Math.max(a,v));
const f1=n=>n.toFixed(1);
const sv=inner=>`<svg viewBox="0 0 100 100" fill="none" stroke-linecap="round" stroke-linejoin="round">${inner}</svg>`;
const NM='__NM_LOGO__';
/* The window at 100%. The display across the top adds 108 to the 628 of phase 3. */
const WIN_W=960, WIN_H=736;

/* The Filter, one knob like a DJ filter. The middle (a small dead zone) is flat.
   Above it, a low cut from 20 to 500 Hz. Below it, a high cut from 20 kHz down to 1 kHz. */
const F_DEAD=0.04;
const fSide=v=>{const t=(v-0.5)*2; return Math.abs(t)<F_DEAD?0:t>0?1:-1;};
const fAmt=v=>clamp((Math.abs((v-0.5)*2)-F_DEAD)/(1-F_DEAD));
const filtText=v=>{ const s=fSide(v); if(!s) return 'Off'; const a=fAmt(v);
  if(s>0){ const hz=20*Math.pow(25,a); return (hz<100?Math.round(hz):Math.round(hz/5)*5)+' Hz'; }
  const hz=20000*Math.pow(1/20,a); return hz>=9950?Math.round(hz/1000)+' kHz':(hz/1000).toFixed(1)+' kHz'; };
const filtName=v=>{const s=fSide(v); return !s?'Filter':s>0?'Low cut':'High cut';};

/* Icons. Each one redraws from its value, 0 to 1, and keeps changing over the whole range. */
const IC={
  clean(v,col='var(--clean)'){
    /* A sine wave that grows with the level. At 0 it is a flat line. */
    const A=34*v; let d='';
    for(let i=0;i<=60;i++){const x=12+76*i/60,y=50-A*Math.sin(i/60*Math.PI*3); d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  amp(v,col='var(--amp)'){
    /* A guitar amp (2026-12-04; it was a horn): a box with a handle, a strip of knobs and a speaker.
       Its sound waves grow and spread as the value rises. */
    let s=`<path d="M27 24 V20 a4 4 0 0 1 4 -4 H41 a4 4 0 0 1 4 4 V24" stroke="${col}" stroke-width="4"/><rect x="10" y="24" width="52" height="58" rx="9" stroke="${col}" stroke-width="4.5"/><line x1="10" y1="41" x2="62" y2="41" stroke="${col}" stroke-width="3.5"/>`
      +[22,32,42].map(x=>`<circle cx="${x}" cy="32.5" r="2.6" fill="${col}"/>`).join('')
      +`<circle cx="36" cy="62" r="13" stroke="${col}" stroke-width="4"/><circle cx="36" cy="62" r="3.6" fill="${col}"/>`;
    for(let i=0;i<3;i++){
      const t=clamp(v*3-i); if(t<=0) continue;
      const r=36+i*9, a=Math.PI/6.5*(0.6+0.4*t);   /* around the speaker */
      const x1=36+r*Math.cos(-a),y1=62+r*Math.sin(-a),x2=36+r*Math.cos(a),y2=62+r*Math.sin(a);
      s+=`<path d="M${f1(x1)} ${f1(y1)} A${r} ${r} 0 0 1 ${f1(x2)} ${f1(y2)}" stroke="${col}" stroke-width="4.5" opacity="${(0.25+0.75*t).toFixed(2)}"/>`;
    }
    return sv(s);
  },
  room(v,col='var(--room-line)'){
    /* The outer wall is always there, as big as the amp. Echo lines fill it in as the level rises. */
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
    if(n===4) s+=`<path d="M30 50 L38 36 L46 62 L54 40 L62 58 L70 50" stroke="${col}" stroke-width="4"/>`;
    return sv(s);
  },
  filt(v,col='var(--ink)'){
    /* What is left of the sound from low notes (left) to high notes (right).
       The middle is flat. Above it a low cut moves right; below it a high cut moves left. */
    const s=fSide(v);
    if(!s) return sv(`<line x1="12" y1="40" x2="88" y2="40" stroke="${col}" stroke-width="4.5"/><circle cx="50" cy="40" r="5" fill="${col}"/>`);
    const a=fAmt(v);
    if(s>0){ const x=24+44*a;
      return sv(`<line x1="12" y1="40" x2="${f1(x)}" y2="40" stroke="${col}" stroke-width="2" opacity=".3" stroke-dasharray="3 6"/><path d="M${f1(x-14)} 80 C ${f1(x-4)} 80, ${f1(x-6)} 40, ${f1(x+10)} 40 L 88 40" stroke="${col}" stroke-width="4.5"/>`); }
    const x=76-44*a;
    return sv(`<line x1="${f1(x)}" y1="40" x2="88" y2="40" stroke="${col}" stroke-width="2" opacity=".3" stroke-dasharray="3 6"/><path d="M12 40 L ${f1(x-10)} 40 C ${f1(x+6)} 40, ${f1(x+4)} 80, ${f1(x+14)} 80" stroke="${col}" stroke-width="4.5"/>`);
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
  stretch(v,col='var(--ink)'){
    /* A room wave between two vertical bars. The bars and wave stretch wider from 50% to 200%. */
    const half=16+20*v, x0=50-half, x1=50+half, w0=x0+7, w1=x1-7;
    let d='';
    for(let i=0;i<=48;i++){const t=i/48, x=w0+(w1-w0)*t, y=50-18*Math.sin(t*Math.PI*4); d+=(i?'L':'M')+f1(x)+' '+f1(y);}
    return sv(`<line x1="12" y1="50" x2="88" y2="50" stroke="${col}" stroke-width="2" opacity=".25" stroke-dasharray="3 6"/><line x1="${f1(x0)}" y1="26" x2="${f1(x0)}" y2="74" stroke="${col}" stroke-width="4.5"/><line x1="${f1(x1)}" y1="26" x2="${f1(x1)}" y2="74" stroke="${col}" stroke-width="4.5"/><path d="${d}" stroke="${col}" stroke-width="4.5"/>`);
  },
  logo(small){
    /* The Split Mix logo (2026-12-04): a loudspeaker dish seen from the side, with a notch for its throat,
       and three sound waves, one per layer. All of it is the Noise Meld orange. `--logo` lets a bypassed
       header turn the whole mark gray. The dish is one outline: an ellipse (centre 26.5, 50; 15 by 40)
       that the notch cuts into at 11.85, 41.42 and 11.85, 58.58.
       `small` is the drawing for 32 pixels and less (the app icon in a file list): two thicker waves. */
    const col='var(--logo,#DF5F2F)';
    const arc=(cx,r,deg,w)=>{const a=deg*Math.PI/180, x=cx+r*Math.cos(a), y=r*Math.sin(a);
      return `<path d="M${(x).toFixed(2)} ${(50-y).toFixed(2)} A${r} ${r} 0 0 1 ${(x).toFixed(2)} ${(50+y).toFixed(2)}" stroke="${col}" stroke-width="${w}"/>`;};
    const dish=x=>`<path d="M${x+11.85} 41.42 L${x+28.5} 43.5 V56.5 L${x+11.85} 58.58 A15 40 0 1 0 ${x+11.85} 41.42 Z" fill="${col}"/>`;
    if(small) return sv(dish(4)+arc(28.5,31,34,9.5)+arc(28.5,51,36,9.5));
    return sv(dish(0)+arc(24.5,29,33,7.6)+arc(24.5,44.5,35,7.6)+arc(24.5,60,36.5,7.6));
  },
  appIcon(small,full){
    /* The app's icon: the logo on a dark tile. The tile leaves the margin Apple's icon grid asks for
       (824 of 1024). `small` is the drawing for 32 pixels and less. `full` fills the whole square, for a store page.
       design/assets/make_icons.py makes the picture files from this. */
    const id='ai'+(small?'s':'b')+(full?'f':''), t=full?[0,0,100,0]:[9.8,9.8,80.4,18.1], k=small?.66:full?.62:.58, o=(50-50*k).toFixed(2);
    return `<svg viewBox="0 0 100 100" fill="none" stroke-linecap="round" stroke-linejoin="round" style="--logo:#DF5F2F"><defs><linearGradient id="${id}" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#22242C"/><stop offset="1" stop-color="#0E0F12"/></linearGradient></defs><rect x="${t[0]}" y="${t[1]}" width="${t[2]}" height="${t[2]}" rx="${t[3]}" fill="url(#${id})"/><g transform="translate(${o} ${o}) scale(${k})">${IC.logo(small).replace(/^<svg[^>]*>|<\/svg>$/g,'')}</g></svg>`;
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
  left:ln('M15 5l-7 7 7 7'), right:ln('M9 5l7 7-7 7'), down:ln('M6 9l6 6 6-6'), into:ln('M12 4v15M6 13l6 6 6-6'),
  undo:ln('M9 6L4 11l5 5M4 11h10a5 5 0 0 1 0 10h-3'), redo:ln('M15 6l5 5-5 5M20 11H10a5 5 0 0 0 0 10h3'), power:ln('M12 3v8M6.6 6.6a7.6 7.6 0 1 0 10.8 0')
};

/* Built-in sounds (working names), and example plugins from one computer. */
const B={
  amp:[{name:'Tweed combo',note:'Warm, breaks up early'},{name:'Black panel clean',note:'Bright, with lots of headroom'},{name:'British crunch',note:'Mid-heavy rock crunch'},{name:'Chime top boost',note:'Jangly, with a sharp edge'},{name:'High gain stack',note:'Thick and heavy'},{name:'Bass tube head',note:'Round low end for bass synths'}],
  room:[{name:'Small studio',note:'Tight and close'},{name:'Wood room',note:'Warm, medium size'},{name:'Tiled room',note:'Bright and hard'},{name:'Garage',note:'Boxy and raw'},{name:'Large hall',note:'Long and wide'},{name:'Stairwell',note:'Tall, ringing echo'}]
};
const PLUG=[['Crystalline','Baby Audio',0],['Decimort 2','D16 Group',0],['Dirt','Baby Audio',0],['Guitar Rig 7','Native Instruments',2.9],['Obliterate','Newfangled Audio',0],['Raum','Native Instruments',0],['Saturate','Newfangled Audio',1.5],['SpaceBlender','Soundtoys',0],['Spectre','Wavesfactory',0],['SSL Native FlexVerb','Solid State Logic',0],['UADx Pure Plate Reverb','Universal Audio',0.6],['UADx Showtime 64 Tube Amp','Universal Audio',0.7]].map(p=>({name:p[0],maker:p[1],lat:p[2]}));
const RECENT={amp:['UADx Showtime 64 Tube Amp','Guitar Rig 7'],room:['Crystalline','SpaceBlender']};
const SKIPPED=['Old Fuzz','Broken Verb'];
const FACTORY=[['Warm tweed, small room',false],['Clean with a little air',false],['Big amp, big hall',false],['Dry amp only',true],['Synth through a combo',true]];
const LICENSES=[['JUCE 9','The plugin framework','AGPLv3'],['Neural Amp Modeler Core','The built-in amp engine','MIT'],['Eigen','Math for the amp engine','MPL 2.0'],['VST3 SDK','The VST3 format','MIT'],['CLAP','The CLAP format','MIT'],['Outfit and Unbounded','The fonts','SIL Open Font License']];
const KNOBNAMES=['Gain','Bass','Middle','Treble','Presence','Master','Bright','Mic distance'];
const KEYS=['clean','amp','room'];
const NAME={clean:'Clean',amp:'Amp',room:'Room'};
const CABS=[['Off','No cabinet. For an amp sound that already has one.'],['1×12','One speaker. Tight and focused.'],['2×12','Two speakers. Balanced.'],['4×12','Four speakers. Big and deep.']];
const fmtPct=v=>Math.round(v*100)+'%';
const fmtDb=d=>d<-80?'Silent':(d>0.05?'+':'')+(Math.abs(d)<0.05?'0.0':d.toFixed(1).replace('-','−'))+' dB';
const inDb=v=>-24+48*v, outDbOf=v=>-24+36*v;
const toneText=v=>{const n=Math.round((v-0.5)*200); return n===0?'Flat':n>0?'Bright '+n:'Dark '+(-n);};
const distText=v=>{const ms=Math.round(v*60), m=ms*0.343; return (m<10?m.toFixed(1):Math.round(m))+' m, '+ms+' ms';};
const panText=v=>{const n=Math.round(Math.abs(v)*100); return n===0?'Center':(v<0?'Left ':'Right ')+n;};
const widText=v=>{const n=Math.round(v*100); return n===0?'Mono':n+'%';};
const stretchText=v=>Math.round(50*Math.pow(4,v))+'%';
const builtin=(k,i)=>({src:'builtin',i,name:B[k][i].name,note:B[k][i].note,lat:0,on:true,state:'loaded'});

/* Every tile: its label, its icon, its value text, its default and one small step. */
const T={
  input:{label:'Input',icon:v=>IC.inp(v,'var(--clean)'),text:v=>fmtDb(inDb(v)),def:.5,fine:0.5/48},
  output:{label:'Output',icon:v=>IC.out(v),text:v=>fmtDb(outDbOf(v)),def:2/3,fine:0.5/36},
  afilt:{label:'Filter',name:filtName,aria:'Amp filter',icon:v=>IC.filt(v,'var(--amp)'),text:filtText,def:.5,fine:.01},
  drive:{label:'Drive',aria:'Amp drive',icon:v=>IC.drive(v,'var(--amp)'),text:v=>fmtDb(inDb(v)),def:.5,fine:0.5/48},
  atone:{label:'Tone',aria:'Amp tone',icon:v=>IC.tilt(v,'var(--amp)'),text:toneText,def:.5,fine:.01},
  cab:{label:'Cab',aria:'Cabinet',steps:4,icon:v=>IC.cab(Math.round(v*3),'var(--amp)'),text:v=>CABS[Math.round(v*3)][0],def:2/3,fine:1/3},
  size:{label:'Size',aria:'Room size',icon:v=>IC.decay(v,'var(--room-line)'),text:fmtPct,def:.5,fine:.01},
  dist:{label:'Distance',aria:'Room distance',icon:v=>IC.dist(v,'var(--room-line)'),text:distText,def:.15,fine:1/60},
  rtone:{label:'Tone',aria:'Room tone',icon:v=>IC.tilt(v,'var(--room-line)'),text:toneText,def:.5,fine:.01},
  stretch:{label:'Stretch',aria:'Room stretch',icon:v=>IC.stretch(v,'var(--room-line)'),text:stretchText,def:.5,fine:.01},
  rfilt:{label:'Filter',name:filtName,aria:'Room filter',icon:v=>IC.filt(v,'var(--room-line)'),text:filtText,def:.5,fine:.01},
  send_clean:{label:'Clean',aria:'Room send clean',icon:()=>'',text:fmtPct,def:0,fine:.01},
  send_amp:{label:'Amp',aria:'Room send amp',icon:()=>'',text:fmtPct,def:1,fine:.01},
  abm:{label:'A/B morph',aria:'A/B morph',icon:()=>'',text:v=>v<=0.004?'A':v>=0.996?'B':Math.round(v*100)+'%',def:0,fine:.01}
};
const DEF={clean:.7,amp:.6,room:.35};
const UNIT={amp:{title:'Amp',tiles:['afilt','drive','atone','cab'],pick:'Choose an amp',what:'amp'},room:{title:'Room',tiles:['rfilt','size','dist','stretch'],pick:'Choose a room',what:'room'}};
const ALLKEYS=KEYS.concat(Object.keys(T),['pan_clean','pan_amp','pan_room','wid_clean','wid_amp','wid_room','mute_clean','mute_amp','mute_room','solo_clean','solo_amp','solo_room']);

/* What each thing does, in one or two plain sentences. Help mode shows these. */
const H={
  nm:'The Noise Meld logo. Tap it to switch between light and dark.',
  wm:'Split Mix. Tap for the version, the licenses, updates and the support link.',
  preset:'The preset. The arrows step to the next one. Tap the name for the list, and to save. To save at once, hold Option or Alt and click the name.',
  undo:'Undo takes back your last change.',
  redo:'Redo brings that change back.',
  ab:'A and B hold two full settings, including different plugins. Tap A or B to jump between them and compare. B starts as a copy of A.',
  abm:'A/B morph slides smoothly from A to B. Controls glide; different amps or rooms crossfade at equal power, and only run together while the fader is between the ends. Right click or hold for exact steps and MIDI learn.',
  help:'Help. While it is on, tap or point at anything to read what it does. Tap it again to leave.',
  gear:'Settings: window size, theme, style, extra outputs, MIDI and About.',
  byp:'Bypass. Off lets the sound pass through unchanged. It stays in time, and it does not click.',
  input:'Input trims the level of the whole plugin, before the sound splits three ways. Drag the handle up or down: it moves with your finger and never jumps. The glow is the level coming in, after Input: green is fine, yellow is loud, red is too hot. The line holds the loudest moment, and the number under the name shows it. The light stays red after a clip: tap the bar to clear it.',
  output:'Output is the last volume, after Level match. Drag the handle up or down: it moves with your finger and never jumps. The glow is the level going out: green is fine, yellow is loud, red is too hot. The line holds the loudest moment, and the number under the name shows it. The light stays red after a clip: tap the bar to clear it.',
  lab_io:'Tap for exact steps, a reset and MIDI learn.',
  band:'The display. Scope shows the wave of each layer and, in white, the sound going out. Blend shows the last 8 seconds, split into the three layers. Tap to switch.',
  pwr_amp:'Turns the amp off or on. With the amp off, the Amp throw dims and only the Clean throw feeds the room.',
  pwr_room:'Turns the room off or on.',
  flip_amp:'Flip turns the amp sound upside down. Try it when the blend with Clean sounds thin or hollow.',
  flip_room:'Flip turns the room sound upside down. Try it when the blend sounds thin or hollow.',
  name_amp:'The amp. Tap to choose a built-in amp, your own plugin or a capture file, and mono or stereo.',
  name_room:'The room. Tap to choose a built-in room, your own reverb plugin or a room file.',
  step:'Steps to the next built-in sound.',
  open:"Opens the plugin's own window.",
  afilt:'Filter. Turn it up to cut the lows before the amp, so the amp stays tight. Turn it down to cut the highs after the amp, to tame its fizz. The middle is off.',
  drive:'Drive sets how hard the sound hits the amp. More gives more crunch. The clean sound does not change.',
  atone:'Tone makes the amp layer darker or brighter.',
  cab:'Cab is the speaker cabinet after the amp. Tap to step. Press and hold to load your own cab file.',
  size:'Size sets how long the room rings.',
  dist:'Distance moves the microphone away from the amp.',
  rtone:'Tone makes the room layer darker or brighter.',
  stretch:'Stretch plays the room recording slower or faster, from 50% to 200%. Slower makes it bigger and darker; faster makes it smaller and brighter.',
  rfilt:'Filter. Turn it up to cut the lows of the room, or down to cut its highs. The middle is off.',
  send_clean:'How much of the clean sound feeds the room, before the Clean bar (pre-fader). Drag or tap to throw into the room. Double-click resets to 0%. Tap the value or right click for exact steps and MIDI learn.',
  send_amp:'How much of the amp sound feeds the room, before the Amp bar (pre-fader). Drag or tap to throw into the room. Double-click resets to 100%. Tap the value or right click for exact steps and MIDI learn.',
  match:'Level match keeps the mix as loud as the input while you move the bars, the amp and the room. The number shows what it adds. Switch it off, and Output takes over that gain, so the level does not jump. Switch it on, and Output gives it back.',
  bar_clean:'How much clean synth is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three.',
  bar_amp:'How much amp is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three.',
  bar_room:'How much room is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three.',
  mute:'M is Mute. It takes this layer out of the mix. The layer keeps running, so the room still hears a muted amp.',
  solo:'S is Solo. It plays only this layer, at its real level in the mix. You can solo more than one.',
  lab:'Tap for exact steps, pan, width, reset and MIDI learn for this layer.'
};
const HELP0='Help is on. Tap or point at anything to read what it does. Tap ? again to leave.';
/* The first start on a computer: this text shows one time, for ten seconds. The controls work at once. */
const HINT0='New here? Tap ? and point at anything to read what it does.';

function initState(){
  const S={theme:'dark',themeMode:'dark',lv:{clean:DEF.clean,amp:DEF.amp,room:DEF.room},
    pan:{clean:0,amp:0,room:0},wid:{clean:1,amp:1,room:1},
    mute:{clean:false,amp:false,room:false},solo:{clean:false,amp:false,room:false},flip:{amp:false,room:false},
    match:true,clip:{in:false,out:false},bypass:false,help:false,ab:'A',abm:0,otherSlots:null,chIn:2,chOut:2,
    slots:{amp:builtin('amp',0),room:builtin('room',0)},ampStereo:false,cabFile:null,cabFromFile:false,cabKeep:null,
    presets:FACTORY.map(p=>({name:p[0],own:p[1]})),preset:0,dirty:{},
    outs:{clean:false,amp:false,room:false},size_ui:1,style:'screen',view:'scope',
    midi:{},learn:null,learnHint:false,links:{amp:Array(8).fill(null),room:Array(8).fill(null)},linking:null,
    folders:[],localControl:false,renaming:null,
    scan:false,q:''};
  Object.keys(T).forEach(k=>S[k]=T[k].def);
  return S;
}
/* The sound settings. Undo, redo, and A and B work on these. */
const SOUND=['lv','pan','wid','mute','solo','flip','match','ampStereo','slots','cabFile','cabFromFile','cabKeep'].concat(Object.keys(T));

const tileText=(k,S)=>k==='cab'&&S.cabFromFile?'File':T[k].text(S[k]);
const ctlTpl=(k,live)=>`<div class="ctl" data-k="${k}"><div class="tile" data-help="${k}" tabindex="${live?0:-1}" role="slider" aria-label="${T[k].aria||T[k].label}"><div class="ic"></div><div class="bub"></div></div><div class="lab"><span class="ln">${T[k].label}</span><small></small></div></div>`;
function paintCtl(c,S,note){const k=c.dataset.k, t=note||tileText(k,S);
  /* The Filter's name follows its side: Filter in the middle, Low cut above it, High cut below it. */
  if(T[k].name) c.querySelector('.ln').textContent=T[k].name(S[k]);
  c.querySelector('.ic').innerHTML=k==='cab'&&S.cabFromFile?IC.cab(4,'var(--amp)'):T[k].icon(S[k]);
  c.querySelector('small').textContent=t; c.querySelector('.tile').setAttribute('aria-valuetext',t);}

/* One panel for the amp and one for the room: what is loaded, and its controls. */
const unitTpl=(k,live)=>`<section class="panel unit ${k}" data-s="${k}">
  <div class="ph"><h3><i class="dot"></i>${UNIT[k].title}</h3><span class="meta"></span><button class="flip raised" data-help="flip_${k}" aria-label="Flip the ${k} sound upside down">Flip</button><button class="sw pwr" role="switch" data-help="pwr_${k}" aria-label="Turn the ${k} on or off"><i></i></button></div>
  <div class="sel"><button class="step raised" data-a="prev" data-help="step" aria-label="Previous built-in ${k}">${UI.left}</button><button class="uname raised" data-a="chg" data-help="name_${k}" aria-label="Choose the ${k}"><span></span>${UI.down}</button><button class="step raised" data-a="next" data-help="step" aria-label="Next built-in ${k}">${UI.right}</button><button class="open raised" data-a="open" data-help="open">Open plugin</button></div>
  <div class="row3">${UNIT[k].tiles.map(t=>ctlTpl(t,live)).join('')}</div>
</section>`;
function paintUnit(u,S,morphOther){const k=u.dataset.s, s=S.slots[k], ok=s.state==='loaded', live=ok&&s.on;
  u.classList.toggle('quiet',!live); ['empty','missing','failed'].forEach(c=>u.classList.toggle(c,s.state===c));
  const pw=u.querySelector('.pwr'); pw.classList.toggle('on',live); pw.setAttribute('aria-checked',live);
  const fl=u.querySelector('.flip'); fl.classList.toggle('on',S.flip[k]); fl.setAttribute('aria-pressed',S.flip[k]);
  u.querySelector('.uname span').textContent=s.state==='empty'?UNIT[k].pick:s.state==='failed'?'Could not load '+s.name:s.name;
  const st=k==='amp'&&S.ampStereo?', stereo':'';
  const baseMeta=s.state==='empty'?'':s.state==='missing'?'Not installed':s.state==='failed'?'It did not load':!s.on?'Off':
    s.src==='builtin'?'Built in'+st:s.src==='file'?'From a file'+st:(s.maker+(s.lat?`, adds ${s.lat} ms`:''));
  u.querySelector('.meta').textContent=morphOther&&morphOther!==s.name?'with '+morphOther:baseMeta;
  const bi=ok&&s.src==='builtin';
  u.querySelectorAll('.step').forEach(b=>b.style.display=bi?'':'none');
  u.querySelector('.open').style.display=(ok&&s.src==='plugin')?'':'none';
  u.querySelectorAll('.ctl').forEach(c=>{const inPlugin=(c.dataset.k==='size'||c.dataset.k==='stretch')&&ok&&s.src==='plugin';
    paintCtl(c,S,inPlugin?'In plugin':null); c.classList.toggle('dis',inPlugin);});
}

/* ---------- A made-up sound ----------
   No audio plays in these pages. This stand-in drives the meters of the five bars,
   the logo's waves and the display, so the look can be judged while "sound" moves. */
const PAT=[1,0,0,.6,0,0,.8,0,.9,0,0,.5,0,.7,0,0,1,0,.6,0,0,.8,0,0,.9,0,0,0,0,0,0,0], STEP=0.15;
function env(t){ const n=Math.floor(t/STEP); let v=0;
  for(let j=0;j<12;j++){ const i=n-j, vel=PAT[((i%32)+32)%32]; if(!vel) continue;
    const d=t-i*STEP, a=d<0.008?d/0.008:Math.exp(-(d-0.008)/0.30); if(vel*a>v) v=vel*a; }
  return v; }
const dbOf=a=>20*Math.log10(Math.max(a,1e-5));
const cw=(p,t)=>0.62*Math.sin(2*Math.PI*p)+0.26*Math.sin(4*Math.PI*p+0.6+0.5*Math.sin(t*0.9))+0.12*Math.sin(6*Math.PI*p+t*0.6);
const aw=(p,t,k)=>Math.tanh(k*cw(p,t))/Math.tanh(k);
const rw=(p,t)=>0.5*cw(p-0.11-0.03*Math.sin(t*0.7),t-0.2)+0.33*cw(p-0.29+0.04*Math.sin(t*0.5),t-0.5)+0.22*cw(p-0.47,t-0.9);
/* How much a Filter takes away from a layer's level, roughly. */
const fCut=v=>fSide(v)?0.55*fAmt(v):0;

function newSound(){ return {er:0,pIn:0.02,pFull:0.02,g:1,lc:0,la:0,lr:0,k:3,
  /* the meters of the five bars: the level now, the held peak, and when it was reached */
  m:{in:[-90,-90],out:[-90,-90],clean:[-90,-90],amp:[-90,-90],room:[-90,-90]},
  pk:{in:[-90,-90],out:[-90,-90],clean:[-90,-90],amp:[-90,-90],room:[-90,-90]},
  pt:{in:[0,0],out:[0,0],clean:[0,0],amp:[0,0],room:[0,0]},hist:[]}; }

function tickSound(S,st,t,dt){
  const on=k=>k==='clean'||(S.slots[k].on&&S.slots[k].state==='loaded');
  const anySolo=S.solo.clean||S.solo.amp||S.solo.room;
  const aud=k=>on(k)&&!S.mute[k]&&(!anySolo||S.solo[k])?1:0;
  const inG=Math.pow(10,inDb(S.input)/20), drG=Math.pow(10,inDb(S.drive)/20), outG=Math.pow(10,outDbOf(S.output)/20);
  const e=0.42*env(t)*inG;
  const ea=on('amp')?0.5*Math.tanh(3*e*drG)*(1-fCut(S.afilt)):0;
  const src=(on('amp')?ea*S.send_amp:0)+e*S.send_clean;
  const tgt=on('room')?0.8*src*(1-fCut(S.rfilt)):0, rel=0.25+1.6*S.size;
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
  /* The peak line holds for 1.4 seconds, then falls 30 dB a second. */
  const hold=(key,i)=>{ const m=st.m[key], pk=st.pk[key], tt=st.pt[key];
    if(m[i]>=pk[i]){pk[i]=m[i]; tt[i]=t;} else if(t-tt[i]>1.4) pk[i]=Math.max(m[i],pk[i]-30*dt); };
  for(let i=0;i<2;i++){
    st.m.in[i]=fall(st.m.in[i],dbOf(e)-(i?0.9:0)); st.m.out[i]=fall(st.m.out[i],dbOf(o)-(i?0.7:0));
    hold('in',i); hold('out',i); }
  /* Each mix bar's meter: how loud its layer is in the mix right now, after its bar, Mute, Solo, Level match and
     Output. Nothing while the layer is silent in the mix. */
  [['clean',st.lc],['amp',st.la],['room',st.lr]].forEach(([k,l])=>{
    /* A layer that comes back starts from nothing: no old line from before it was silenced. */
    if(S.bypass||!aud(k)){ st.m[k]=[-90,-90]; st.pk[k]=[-90,-90]; return; }
    for(let i=0;i<2;i++){ st.m[k][i]=fall(st.m[k][i],dbOf(l)-(i?0.8:0)); hold(k,i); } });
  st.hist.push({c:st.lc,a:st.la,r:st.lr,j:0.8+0.2*Math.sin(t*37.1)}); if(st.hist.length>520) st.hist.shift();
}
/* A still page shows nine seconds of made-up sound, always the same nine. */
function warmSound(S,snd){ snd.st=newSound(); for(let i=0;i<520;i++) tickSound(S,snd.st,1+i/60,1/60); snd.t=1+520/60; }

/* The display's colors come from the style and the theme, in kit.css. */
function bandColors(root){ const cs=getComputedStyle(root), g=n=>cs.getPropertyValue(n).trim();
  return {grid:g('--scr-grid'),clean:g('--scr-clean'),amp:g('--scr-amp'),room:g('--scr-room'),out:g('--scr-out'),clip:g('--lamp'),glow:g('--scr-glow')==='1'}; }

function drawScope(snd,t){
  const cv=snd.cv, x=snd.ctx, W=cv.width, Hh=cv.height, d=snd.dpr, mid=Hh/2, A=(Hh/2-6*d), st=snd.st, CY=3.5, col=snd.col;
  const sh=v=>Math.sign(v)*Math.min(1,1.9*Math.pow(Math.abs(v),0.6)); /* quiet sound still shows */
  x.clearRect(0,0,W,Hh); x.lineWidth=1*d; x.strokeStyle=col.grid; x.beginPath();
  for(let i=1;i<24;i++){ const gx=Math.round(W*i/24)+.5; x.moveTo(gx,0); x.lineTo(gx,Hh); } x.stroke();
  const tr=[['room',st.lr,p=>rw(p,t)],['amp',st.la,p=>aw(p,t,st.k)],['clean',st.lc,p=>cw(p,t)]];
  if(col.glow) x.globalCompositeOperation='lighter';
  x.lineJoin='round';
  tr.forEach(([k,l,f])=>{ if(l<0.002) return; x.beginPath();
    for(let px=0;px<=W;px+=3){ const y=mid-A*sh(l*f(px/W*CY)); px?x.lineTo(px,y):x.moveTo(px,y); }
    x.strokeStyle=col[k]; x.lineWidth=2.6*d; x.shadowColor=col[k]; x.shadowBlur=col.glow?7*d:0; x.stroke(); });
  x.globalCompositeOperation='source-over'; x.shadowBlur=0; x.beginPath();
  for(let px=0;px<=W;px+=3){ const p=px/W*CY, y=mid-A*sh((st.lc*cw(p,t)+st.la*aw(p,t,st.k)+st.lr*rw(p,t))*0.8); px?x.lineTo(px,y):x.moveTo(px,y); }
  x.strokeStyle=col.out; x.lineWidth=1.3*d; x.stroke();
}
function drawHist(snd){
  const cv=snd.cv, x=snd.ctx, W=cv.width, Hh=cv.height, d=snd.dpr, mid=Hh/2, A=(Hh/2-7*d), h=snd.st.hist, n=h.length, cw2=2*d, GAIN=1.5, col=snd.col;
  x.clearRect(0,0,W,Hh);
  x.setLineDash([5*d,5*d]); x.strokeStyle=col.clip; x.lineWidth=1*d; x.beginPath();
  x.moveTo(0,mid-A); x.lineTo(W,mid-A); x.moveTo(0,mid+A); x.lineTo(W,mid+A); x.stroke(); x.setLineDash([]);
  const cols=Math.min(n,Math.ceil(W/cw2));
  [['room',o=>o.c+o.a+o.r],['amp',o=>o.c+o.a],['clean',o=>o.c]].forEach(([k,f])=>{
    x.fillStyle=col[k]; x.beginPath();
    for(let i=0;i<cols;i++){ const o=h[n-1-i], y=A*clamp(GAIN*f(o)*o.j), px=W-i*cw2; i?x.lineTo(px,mid-y):x.moveTo(px,mid-y); }
    for(let i=cols-1;i>=0;i--){ const o=h[n-1-i], y=A*clamp(GAIN*f(o)*o.j), px=W-i*cw2; x.lineTo(px,mid+y); }
    x.closePath(); x.fill(); });
}

function showSound(root,S,snd){
  const st=snd.st;
  /* The meter of each of the five bars, on a scale of -60 to +6 dB. `cap` is the place of the bar's handle, 0 to 100.
     Returns the loudest held peak. */
  const meter=(box,key,cap)=>{ let top=-90;
    box.querySelectorAll('.groove').forEach((g,i)=>{ const m=st.m[key][i], pk=st.pk[key][i];
      const hh=clamp((m+60)/66)*100, ph=clamp((pk+60)/66)*100, lit=g.querySelectorAll('.lit');
      /* Two layers: the whole lit part, and on top of it the brighter part under the handle. */
      lit[0].style.clipPath=`inset(${(100-hh).toFixed(1)}% 0 0 0)`;
      lit[1].style.clipPath=`inset(${(100-Math.min(hh,cap)).toFixed(1)}% 0 0 0)`;
      const line=g.querySelector('.pk'); line.style.display=pk<-58?'none':'block';
      line.style.bottom=`calc(${ph.toFixed(1)}% - 1px)`; line.dataset.z=pk>-3?'r':pk>-12?'y':'g';
      if(pk>top) top=pk; });
    return top; };
  /* In and Out: green, yellow from -12 dB, red from -3 dB, with a clip light and the held peak as a number. */
  ['in','out'].forEach(key=>{ const box=root.querySelector('.io.'+key), top=meter(box,key,S[key==='in'?'input':'output']*100);
    if(top>0) S.clip[key]=true; box.classList.toggle('clipd',!!S.clip[key]);
    const r=box.querySelector('.read'), txt=fmtDb(Math.round(top*2)/2); if(r.textContent!==txt) r.textContent=txt; });
  /* The mix bars: the same meter, in the layer's color. */
  root.querySelectorAll('.barc').forEach(b=>meter(b,b.dataset.k,S.lv[b.dataset.k]*100));
  /* The logo's three waves pulse with the three layers: Clean, Amp and Room, from the dish outward.
     Each rests at 45% and reaches 100% as its layer gets loud. */
  [...root.querySelectorAll('.wm svg path')].filter(p=>p.getAttribute('stroke')).forEach((p,i)=>{
    p.style.opacity=(0.45+0.55*clamp([st.lc,st.la,st.lr][i]*3.2)).toFixed(2); });
  if(snd.col) S.view==='hist'?drawHist(snd):drawScope(snd,snd.t);
}

/* Copies with live:true keep the made-up sound running, while they are on screen. */
const LIVE=[]; let liveLast=0, liveOn=false;
function startLive(root,S,snd){
  const c={root,S,snd,vis:true}; warmSound(S,snd); LIVE.push(c);
  if('IntersectionObserver' in window) new IntersectionObserver(es=>{ c.vis=es[0].isIntersecting; }).observe(root);
  if(liveOn) return; liveOn=true; liveLast=performance.now();
  const frame=now=>{ const dt=Math.min(0.05,Math.max(0.001,(now-liveLast)/1000)); liveLast=now;
    LIVE.forEach(c=>{ if(!c.vis) return; c.snd.t+=dt; tickSound(c.S,c.snd.st,c.snd.t,dt); showSound(c.root,c.S,c.snd); });
    requestAnimationFrame(frame); };
  requestAnimationFrame(frame);
}

function plugin(el,opt={}){
  const S=initState();
  if(opt.state){const st=opt.state; Object.keys(st).forEach(k=>{
    if(['lv','pan','wid','mute','solo','flip','outs','midi','dirty'].includes(k)) Object.assign(S[k],st[k]);
    else if(k==='slots') Object.keys(st.slots).forEach(j=>{S.slots[j]=Object.assign({},S.slots[j],st.slots[j]);});
    else if(k==='links') Object.keys(st.links).forEach(j=>{S.links[j]=st.links[j].concat(Array(8).fill(null)).slice(0,8);});
    else S[k]=st[k]; });}
  if(S.slots.amp.src==='plugin'&&!(opt.state&&'cab' in opt.state)){ S.cabKeep={cab:S.cab,file:S.cabFromFile}; S.cab=0; S.cabFromFile=false; }
  if(opt.style) S.style=opt.style;
  const live=!!opt.interactive;

  /* Input and Output: one bar each (2026-12-04; it was a slim fader beside a meter). The meter fills the track: one
     column for a mono sound, two for stereo. The fader is a handle across it. Under the handle the track is filled and
     the meter is brighter, as on every bar. The name under the bar opens its sheet. */
  const cols=n=>`<div class="pair">${'<div class="groove"><div class="lit"></div><div class="lit u"></div><i class="pk"></i></div>'.repeat(n)}</div>`;
  const fader=(k,n)=>`<div class="fad" data-k="${k}"><div class="tile ft" data-help="${k}"><i class="clip"></i><div class="ic"></div><div class="track"><div class="fill"></div>${cols(n)}<i class="zero"></i><i class="cap"></i></div><div class="bub"></div><div class="hit" tabindex="${live?0:-1}" role="slider" aria-label="${T[k].label}"></div></div></div>`;
  const ioLab=k=>`<button class="lab iolab" data-help="lab_io" aria-label="${T[k].label}: steps, reset and MIDI learn"><span>${T[k].label}${UI.down}</span><small></small></button>`;
  /* A mix bar is drawn like the In and Out bars (Michael, 2026-12-04: "I want consistency"): a meter in the track,
     a handle for the level you set, and a brighter shade and a brighter meter under the handle. The touch is its own:
     a touch on the track sets the level at once, and a slide across sets all three. */
  const bar=k=>`<div class="barc" data-k="${k}"><div class="tile bt" data-help="bar_${k}"><div class="track"><div class="fill"></div>${cols(S.chOut)}<i class="cap"></i></div><div class="ic"></div><div class="bub"></div><div class="hit" tabindex="${live?0:-1}" role="slider" aria-label="${NAME[k]} level"></div></div><button class="lab" data-help="lab" aria-label="${NAME[k]}: steps, pan, width and reset"><span><b class="lbn">${NAME[k]}</b>${UI.down}</span><small></small></button><div class="ms"><button class="m raised" data-help="mute" aria-label="Mute ${NAME[k]}">M</button><button class="s raised" data-help="solo" aria-label="Solo ${NAME[k]}">S</button></div></div>`;
  el.innerHTML=`<div class="pl th-${S.theme} st-${S.style}">
  <header class="hd">
    <div class="left"><button class="wm" data-help="wm" aria-label="About Split Mix">${IC.logo()}<span>split mix</span></button></div>
    <div class="preset inset" data-help="preset"><button class="chev prev" aria-label="Previous preset">${UI.left}</button><button class="pname" aria-label="Open the preset list"><i class="ed"></i><span></span>${UI.down}</button><button class="chev next" aria-label="Next preset">${UI.right}</button></div>
    <div class="hicons">
      <div class="pairb"><button class="ib raised undo" data-help="undo" aria-label="Undo">${UI.undo}</button><button class="ib raised redo" data-help="redo" aria-label="Redo">${UI.redo}</button></div>
      <div class="pairb"><button class="ib raised helpb" data-help="help" aria-label="Help">?</button><button class="ib raised gear" data-help="gear" aria-label="Settings">${UI.gear}</button></div>
      <button class="ib raised bypb" data-help="byp" aria-label="Bypass">${UI.power}</button>
      <button class="nm raised" data-help="nm" aria-label="Switch between light and dark"><img alt="Noise Meld" src="${NM}"></button>
    </div>
  </header>
  <main class="grid">
    <section class="panel io in"><div class="ph"><h3>In</h3></div><div class="iorow">${fader('input',S.chIn)}</div>${ioLab('input')}<div class="read" data-help="input"></div></section>
    <div class="col-mid">
      <section class="panel abm" aria-label="A/B Morph">
        <div class="ph"><h3>A/B Morph</h3><button class="mval" data-help="abm" aria-label="A/B morph: exact steps and MIDI learn"><small></small></button></div>
        <div class="abm-body">
          <button class="abb raised" data-ab="A" data-help="ab" aria-label="Select A">A</button>
          <div class="mfad" data-help="abm" tabindex="${live?0:-1}" role="slider" aria-label="A/B morph"><div class="mtrack"><div class="mfill"></div><i class="mmid"></i></div><i class="mcap"></i><div class="bub"></div></div>
          <button class="abb raised" data-ab="B" data-help="ab" aria-label="Select B">B</button>
        </div>
      </section>
      <div class="rigcol">${unitTpl('amp',live)}<section class="panel rsend" aria-label="Room send">
        <div class="ph"><h3>${UI.into}Room send</h3><span class="meta">pre-fader</span></div>
        <div class="rsend-bars">
          <div class="tsend" data-k="send_clean"><div class="tsend-top"><span class="tsend-lbl"><i class="dot"></i>Clean</span><button class="tval" data-help="send_clean" aria-label="Room send clean: exact steps and MIDI learn"><small></small></button></div><div class="tfad" data-help="send_clean" tabindex="${live?0:-1}" role="slider" aria-label="Room send clean"><div class="ttrack"><div class="tfill"></div></div><i class="tcap"></i><div class="bub"></div></div></div>
          <div class="tsend" data-k="send_amp"><div class="tsend-top"><span class="tsend-lbl"><i class="dot"></i>Amp</span><button class="tval" data-help="send_amp" aria-label="Room send amp: exact steps and MIDI learn"><small></small></button></div><div class="tfad" data-help="send_amp" tabindex="${live?0:-1}" role="slider" aria-label="Room send amp"><div class="ttrack"><div class="tfill"></div></div><i class="tcap"></i><div class="bub"></div></div></div>
        </div>
      </section>${unitTpl('room',live)}</div>
    </div>
    <div class="col-mid">
      <div class="band" data-help="band" role="button" aria-label="The display. Tap to switch between the scope and the blend."><canvas></canvas><span class="bl"></span></div>
      <section class="panel mix"><div class="ph"><h3>Mix</h3><button class="match" role="switch" data-help="match"><span class="mg"></span><span>Level match</span><span class="sw"><i></i></span></button></div>
        <div class="bars" role="group" aria-label="Mix bars">${KEYS.map(bar).join('')}</div></section>
    </div>
    <section class="panel io out"><div class="ph"><h3>Out</h3></div><div class="iorow">${fader('output',S.chOut)}</div>${ioLab('output')}<div class="read" data-help="output"></div></section>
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

  /* Undo and redo. mark() is called just before a change. */
  const snap=()=>JSON.stringify(SOUND.map(k=>S[k]));
  const restore=s=>{JSON.parse(s).forEach((v,i)=>{S[SOUND[i]]=v;});};
  const hist=[], fut=[], abStore={A:null,B:null};
  const mark=()=>{const s=snap(); if(hist[hist.length-1]!==s){hist.push(s); if(hist.length>60) hist.shift();} fut.length=0;};
  const canUndo=()=>{const c=snap(); return hist.some(h=>h!==c);};
  function undo(){const c=snap(); while(hist.length&&hist[hist.length-1]===c) hist.pop(); if(!hist.length) return; fut.push(c); restore(hist.pop()); dirty(); paint();}
  function redo(){ if(!fut.length) return; hist.push(snap()); restore(fut.pop()); dirty(); paint();}
  function setAB(x){
    const targetM=x==='B'?1:0;
    if(x===S.ab){
      if(Math.abs(S.abm-targetM)>0.004){ mark(); S.abm=targetM; dirty(); paint(); return; }
      x=x==='A'?'B':'A';
    }
    mark(); abStore[S.ab]=snap(); if(abStore[x]) restore(abStore[x]); S.ab=x; S.abm=x==='B'?1:0; paint();
  }
  function morphDisplay(){
    const m=S.abm;
    const otherKey=S.ab==='A'?'B':'A';
    if(m<=0.004||m>=0.996||!abStore[otherKey]) return {D:S, otherSlots:S.otherSlots};
    const raw=JSON.parse(abStore[otherKey]), O={};
    SOUND.forEach((k,i)=>{O[k]=raw[i];});
    const A=S.ab==='A'?S:O, Bside=S.ab==='B'?S:O;
    const lerp=(a,b)=>a+(b-a)*m;
    const D=Object.assign({},S,{lv:{clean:lerp(A.lv.clean,Bside.lv.clean),amp:lerp(A.lv.amp,Bside.lv.amp),room:lerp(A.lv.room,Bside.lv.room)}});
    ['input','output','afilt','drive','atone','rfilt','size','dist','stretch','send_clean','send_amp'].forEach(k=>{D[k]=lerp(A[k],Bside[k]);});
    return {D, otherSlots:O.slots};
  }

  /* A stand-in for the real loudness.
     Level match makes up for the bars, the Drive and a panel that is switched off, so the mix is as loud as the trimmed input.
     It never touches Input or Output. It holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix. */
  function levels(){
    const inLevel=-18+inDb(S.input);
    if(S.bypass) return {inLevel,out:-18,gain:null};
    const on=k=>k==='clean'||slotOn(k)?1:0;
    const gd=Math.pow(10,inDb(S.drive)*0.35/20);
    const sum=(c,a,r)=>Math.sqrt(c*c+Math.pow(a*1.9*gd,2)+Math.pow(r*0.8,2));
    const full=sum(S.lv.clean,S.lv.amp*on('amp'),S.lv.room*on('room'));
    const lv=k=>audible(k)?S.lv[k]*on(k):0;
    const heard=sum(lv('clean'),lv('amp'),lv('room'));
    if(full<1e-4) return {inLevel,out:-90,gain:null};
    const gain=-20*Math.log10(full);
    if(heard<1e-4) return {inLevel,out:-90,gain};
    return {inLevel, out:inLevel+20*Math.log10(heard)+(S.match?gain:0)+outDbOf(S.output), gain};
  }
  /* One way to read and change any control: a layer level, a layer's pan or width, Mute/Solo, or a tile. */
  const isLayer=k=>KEYS.includes(k);
  const kind=k=>isLayer(k)?'lv':k.slice(0,4)==='pan_'?'pan':k.slice(0,4)==='wid_'?'wid':k.slice(0,5)==='mute_'?'mute':k.slice(0,5)==='solo_'?'solo':'tile';
  const lay=k=>k.slice(4);
  const cget=k=>({lv:()=>S.lv[k],pan:()=>S.pan[lay(k)],wid:()=>S.wid[lay(k)],mute:()=>S.mute[k.slice(5)],solo:()=>S.solo[k.slice(5)],tile:()=>S[k]})[kind(k)]();
  const textAt=(k,v)=>({lv:fmtPct,pan:panText,wid:widText,mute:x=>x?'On':'Off',solo:x=>x?'On':'Off',tile:x=>k==='cab'&&S.cabFromFile?'File':T[k].text(x)})[kind(k)](v);
  const clabel=k=>({lv:()=>NAME[k]+' level',pan:()=>NAME[lay(k)]+' pan',wid:()=>NAME[lay(k)]+' width',mute:()=>NAME[k.slice(5)]+' mute',solo:()=>NAME[k.slice(5)]+' solo',tile:()=>T[k].aria||T[k].label})[kind(k)]();
  const cdef=k=>({lv:()=>DEF[k],pan:()=>0,wid:()=>1,tile:()=>T[k].def})[kind(k)]();
  const cfine=k=>({lv:()=>.01,pan:()=>.05,wid:()=>.05,tile:()=>T[k].fine})[kind(k)]();
  function cset(k,v){ const t=kind(k);
    if(t==='lv') S.lv[k]=clamp(v);
    else if(t==='pan'){v=clamp(v,-1,1); S.pan[lay(k)]=Math.abs(v)<0.02?0:v;}
    else if(t==='wid') S.wid[lay(k)]=clamp(v,0,1.5);
    else { v=clamp(v); if(T[k].steps){const n=T[k].steps-1; v=Math.round(v*n)/n;} S[k]=v; if(k==='cab') S.cabFromFile=false; }
    dirty(); }

  function paint(){
    const md=morphDisplay(), D=md.D, mid=S.abm>0.004&&S.abm<0.996;
    root.className='pl th-'+S.theme+' st-'+S.style+(S.bypass?' bypd':'')+(S.help?' helping':'');
    $$('.fad').forEach(f=>{const k=f.dataset.k, v=D[k];
      f.querySelector('.fill').style.height=(v*100)+'%';
      f.querySelector('.cap').style.bottom=`calc(${(v*100).toFixed(2)}% - 5px)`;
      f.querySelector('.zero').style.bottom=`calc(${(T[k].def*100).toFixed(2)}% - 1px)`;
      f.querySelector('.ic').innerHTML=T[k].icon(v);
      f.querySelector('.hit').setAttribute('aria-valuetext',T[k].text(v));
      f.closest('.io').querySelector('.iolab small').textContent=T[k].text(v);});
    $$('.unit').forEach(u=>{const k=u.dataset.s, os=mid&&md.otherSlots&&md.otherSlots[k]?md.otherSlots[k].name:null; paintUnit(u,D,os);});
    $$('.barc').forEach(c=>{const k=c.dataset.k, v=D.lv[k], off=k!=='clean'&&!slotOn(k);
      c.classList.toggle('muted',!off&&(S.bypass||!audible(k))); c.classList.toggle('poff',off);
      c.querySelector('.fill').style.height=(off?Math.max(v,.04):v)*100+'%';
      c.querySelector('.cap').style.bottom=`calc(${(v*100).toFixed(2)}% - 5px)`;
      c.querySelector('.ic').innerHTML=IC[k](v);
      /* With the user's own plugin in a slot, the name under its bar is the plugin's, cut short with dots.
         The panel title stays Amp or Room, as the DAW's parameter names do. */
      const sl=S.slots[k], own=k!=='clean'&&sl&&sl.src==='plugin'&&sl.state==='loaded';
      c.querySelector('.lbn').textContent=own?sl.name:NAME[k]; c.querySelector('.lab').title=own?sl.name:'';
      c.querySelector('small').textContent=off?'Off':fmtPct(v)+(S.pan[k]?', '+panText(S.pan[k]):'');
      c.querySelector('.hit').setAttribute('aria-valuetext',fmtPct(v));
      c.querySelector('.m').classList.toggle('on',S.mute[k]); c.querySelector('.m').setAttribute('aria-pressed',S.mute[k]);
      c.querySelector('.s').classList.toggle('on',S.solo[k]); c.querySelector('.s').setAttribute('aria-pressed',S.solo[k]);
    });
    const L=levels();
    $('.match .sw').classList.toggle('on',S.match); $('.match').setAttribute('aria-checked',S.match);
    $('.match .mg').textContent=S.match&&L.gain!=null?fmtDb(L.gain):'';
    $('.band .bl').textContent=S.view==='hist'?'Blend, last 8 seconds':'Scope';
    const rs=$('.rsend'), roomOn=slotOn('room'), ampOn=slotOn('amp');
    rs.classList.toggle('dis',!roomOn);
    rs.querySelector('.meta').textContent=roomOn?'pre-fader':'Room is off';
    $$('.tsend').forEach(ts=>{const k=ts.dataset.k, v=clamp(D[k]), dis=!roomOn||(k==='send_amp'&&!ampOn);
      ts.classList.toggle('dis',dis);
      ts.querySelector('.tval small').textContent=fmtPct(v);
      ts.querySelector('.tfill').style.width=v<=0.001?'0%':`calc(${(v*100).toFixed(2)}% - ${(v*12-6).toFixed(2)}px)`;
      ts.querySelector('.tcap').style.left=`calc(${(v*100).toFixed(2)}% - ${(v*12).toFixed(2)}px)`;
      ts.querySelector('.tfad').setAttribute('aria-valuetext',fmtPct(v));
    });
    $('.pname span').textContent=curName();
    $('.preset').classList.toggle('edited',!!S.dirty[curName()]);
    $('.undo').classList.toggle('off',!canUndo()); $('.redo').classList.toggle('off',!fut.length);
    $$('.abm-body .abb').forEach(b=>b.classList.toggle('on',b.dataset.ab===S.ab));
    const m=clamp(S.abm);
    $('.mval small').textContent=T.abm.text(m);
    $('.mfill').style.width=m<=0.001?'0%':`calc(${(m*100).toFixed(2)}% - ${(m*12-6).toFixed(2)}px)`;
    $('.mcap').style.left=`calc(${(m*100).toFixed(2)}% - ${(m*12).toFixed(2)}px)`;
    $('.mfad').setAttribute('aria-valuetext',T.abm.text(m));
    $('.helpb').classList.toggle('lit',S.help);
    $('.bypb').classList.toggle('on',!S.bypass); $('.bypb').setAttribute('aria-pressed',S.bypass);
    /* The meters of the five bars, the logo and the display follow the made-up sound. */
    snd.col=bandColors(root);
    if(!opt.live) warmSound(D,snd);
    showSound(root,D,snd);
  }
  const snd={st:newSound(),t:1,cv:$('.band canvas')};
  snd.ctx=snd.cv.getContext('2d'); snd.dpr=Math.min(2,window.devicePixelRatio||1);
  snd.cv.width=330*snd.dpr; snd.cv.height=90*snd.dpr;
  if(opt.live) startLive(root,S,snd);

  let tt; const tEl=$('.toast');
  function toast(m,onTap,ms){ if(S.help) return; tEl.textContent=m; tEl.classList.add('show'); tEl.classList.toggle('act',!!onTap);
    tEl.onclick=onTap?()=>{tEl.classList.remove('show','act'); tEl.onclick=null; onTap();}:null;
    clearTimeout(tt); tt=setTimeout(()=>{tEl.classList.remove('show','act'); tEl.onclick=null;},ms||5000);}
  function firstStart(){ toast(HINT0,null,10000); }
  /* Help mode: every tap explains, and nothing changes. */
  function hint(target){ const h=target&&target.closest?target.closest('[data-help]'):null;
    $$('.helpt').forEach(x=>x.classList.remove('helpt')); if(h) h.classList.add('helpt');
    clearTimeout(tt); tEl.textContent=h?H[h.dataset.help]:HELP0; tEl.classList.add('show'); }
  function setHelp(on,key){ S.help=on; close(); paint(); if(on) hint(key?$(`[data-help="${key}"]`):null); else { $$('.helpt').forEach(x=>x.classList.remove('helpt')); tEl.classList.remove('show'); } }

  /* Sheets. Each one has the same size and the same top, and stays open until Done. */
  const wrap=$('.sheet-wrap'), sheet=$('.sheet');
  function close(){wrap.classList.remove('open'); S.learn=null; S.learnHint=false; S.linking=null; S.renaming=null;}
  function show(title,body,foot,cls){
    sheet.className='sheet '+(cls||'');
    sheet.innerHTML=`<div class="sh-top"><b>${title}</b><button class="done raised">Done</button></div>${body}${foot?`<div class="foot">${foot}</div>`:''}`;
    wrap.classList.add('open'); sheet.querySelector('.done').onclick=close;
    const b=sheet.querySelector('.body'); if(b){const more=()=>b.classList.toggle('more',b.scrollTop+b.clientHeight<b.scrollHeight-2); b.addEventListener('scroll',more); more();}
  }
  const rowp=(name,sub,right,sel,data)=>`<button class="rowp ${sel?'sel':''}" ${data}><div><b>${name}</b><span>${sub}</span></div><span>${right||''}</span><span class="ck">${sel?'✓':''}</span></button>`;
  const segs=(key,opts,sel)=>`<div class="seg inset" data-g="${key}">${opts.map((n,i)=>`<button class="${i===sel?'on':''}" data-v="${i}">${n}</button>`).join('')}</div>`;
  /* One row of a control sheet: the value, a minus and a plus, and MIDI learn. */
  const LEARN_HINT='No MIDI reached Split Mix yet. Send your controller to this track in your DAW.';
  function prow(k,again,note){ const cc=S.midi[k], ln=S.learn===k;
    return `<div class="tg rowk ${ln?'learn':''}"><div><b>${clabel(k).replace(/^(Clean|Amp|Room) /,'').replace(/^./,c=>c.toUpperCase())}: ${textAt(k,cget(k))}</b><span>${note||(ln?(S.learnHint?LEARN_HINT:'Now move a knob on your controller.'):cc!=null?'Linked to CC '+cc:'Not linked to MIDI')}</span></div>
      <div class="acts"><button class="pm raised" data-k="${k}" data-d="-1" aria-label="A little less">−</button><button class="pm raised" data-k="${k}" data-d="1" aria-label="A little more">+</button><button class="link" data-learn="${k}">${ln?'Cancel':cc!=null?'Clear':'Learn'}</button></div></div>`; }
  function midiOnlyRow(k,title){ const cc=S.midi[k], ln=S.learn===k;
    return `<div class="tg rowk ${ln?'learn':''}"><div><b>${title}</b><span>${ln?(S.learnHint?LEARN_HINT:'Now press a button or key on your controller.'):cc!=null?'Linked to CC '+cc:'Not linked to MIDI'}</span></div>
      <div class="acts"><button class="link" data-learn="${k}">${ln?'Cancel':cc!=null?'Clear':'Learn'}</button></div></div>`; }
  function wireRows(again){
    sheet.querySelectorAll('.pm').forEach(b=>b.onclick=()=>{const k=b.dataset.k; mark(); cset(k,cget(k)+(+b.dataset.d)*cfine(k)); paint(); again();});
    sheet.querySelectorAll('[data-learn]').forEach(b=>b.onclick=()=>{const k=b.dataset.learn;
      if(S.learn===k){S.learn=null; S.learnHint=false; again(); return;} if(S.midi[k]!=null){delete S.midi[k]; again(); return;}
      S.learn=k; S.learnHint=false; again(); setTimeout(()=>{ if(S.learn===k){S.midi[k]=20+ALLKEYS.indexOf(k); S.learn=null; S.learnHint=false; if(wrap.classList.contains('open')) again();} },1600);});
  }

  function setSlot(k,next){
    const prev=S.slots[k]; mark();
    if(k==='amp'){ /* Loading your own amp plugin turns Cab off. Leaving it brings Cab back to what it was. */
      if(next.src==='plugin'&&prev.src!=='plugin'){S.cabKeep={cab:S.cab,file:S.cabFromFile}; S.cab=0; S.cabFromFile=false;}
      else if(next.src!=='plugin'&&prev.src==='plugin'&&S.cabKeep){S.cab=S.cabKeep.cab; S.cabFromFile=S.cabKeep.file; S.cabKeep=null;}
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
      /* A plugin that crashed while it was checked is skipped and remembered. Look for plugins again tries it once more. */
      const skip=SKIPPED.length&&!q?`<p class="note skipped">${SKIPPED.length===1?'1 plugin was':SKIPPED.length+' plugins were'} skipped, because ${SKIPPED.length===1?'it':'they'} crashed while ${SKIPPED.length===1?'it was':'they were'} checked: ${SKIPPED.join(', ')}. Look for plugins again tries ${SKIPPED.length===1?'it':'them'} once more.</p>`:'';
      return (rec.length&&!q?`<div class="grp-t">Used lately</div><div class="list">${rec.map(row).join('')}</div>`:'')+`<div class="grp-t">All plugins</div><div class="list">${all.map(row).join('')}</div>`+skip;};
    let body='';
    if(tab===0) body=`<div class="list" style="margin-top:10px">${B[k].map((p,i)=>rowp(p.name,p.note,'',is('builtin',p.name),`data-i="${i}"`)).join('')}</div>`;
    else if(tab===1) body=S.scan?`<div class="scan">Looking for the plugins on this computer. 124 of 310 checked.<div class="pb inset"><i></i></div><p class="note" style="padding:12px 0 0">A plugin that crashes while it is checked is skipped, and your DAW stays up.</p></div>`
      :`<div class="plugs">${plugRows()}</div>`;
    else body=`<div class="list" style="margin-top:10px">${cur().src==='file'&&cur().state==='loaded'?rowp(cur().name,'Loaded from a file','',true,''):''}${rowp(k==='amp'?'Choose an amp capture file':'Choose a room recording file',k==='amp'?'A .nam file. Many free ones are shared online.':'An impulse response, as a .wav file.','',false,'data-f="1"')}</div>`;
    /* The search box stays in place above the list (2026-12-04). It used to scroll away with the list. */
    const search=tab===1&&!S.scan?`<input class="search pinned inset" type="search" placeholder="Search your plugins" value="${S.q.replace(/"/g,'&quot;')}">`:'';
    const hasPlug=cur().src==='plugin'&&cur().state==='loaded';
    show(`Choose the ${what}`,
      `<div class="seg inset">${['Built in','Your plugins','From a file'].map((n,i)=>`<button class="${i===tab?'on':''}" data-t="${i}">${n}</button>`).join('')}</div>${search}<div class="body">${body}</div>
       ${k==='amp'?`<div class="tg runs"><div class="rowk"><b>The amp runs in</b><span>Stereo keeps a stereo synth wide. It uses two amps, so twice the computer power.</span></div>${segs('st',['Mono','Stereo'],S.ampStereo?1:0)}</div>`:''}`,
      `<button class="link" data-a="none">Remove the ${what}</button>${tab===1&&!S.scan?`<button class="link" data-a="scan">Look for plugins again</button>`:''}${hasPlug?`<button class="link" data-a="knobs">Knobs for the DAW</button>`:''}`,'pick-'+k);
    sheet.querySelectorAll('.sh-top + .seg button').forEach(b=>b.onclick=()=>picker(k,+b.dataset.t));
    sheet.querySelectorAll('[data-g="st"] button').forEach(b=>b.onclick=()=>{mark(); S.ampStereo=b.dataset.v==='1'; dirty(); paint(); picker(k,tab);});
    const wire=()=>sheet.querySelectorAll('.rowp').forEach(b=>b.onclick=()=>{
      if(b.dataset.i!=null) setSlot(k,builtin(k,+b.dataset.i));
      else if(b.dataset.p){const p=PLUG.find(x=>x.name===b.dataset.p), was=cur().src; setSlot(k,Object.assign({src:'plugin',on:true,state:'loaded'},p));
        if(k==='amp'&&was!=='plugin') toast('Cab is now off, because most amp plugins have their own cabinet. Tap Cab to turn it back on.');}
      else if(b.dataset.f) setSlot(k,{src:'file',name:k==='amp'?'my-amp-capture.nam':'my-room.wav',lat:0,on:true,state:'loaded'});
      else return;
      paint(); picker(k,tab);});
    wire();
    const q=sheet.querySelector('.search');
    if(q) q.oninput=()=>{S.q=q.value; sheet.querySelector('.plugs').innerHTML=plugRows(); sheet.querySelector('.body').scrollTop=0; wire();};
    sheet.querySelectorAll('.foot .link').forEach(b=>b.onclick=()=>{const a=b.dataset.a;
      if(a==='none'){setSlot(k,{src:'none',name:'',lat:0,on:true,state:'empty'}); paint(); picker(k,tab);}
      else if(a==='scan'){S.scan=true; picker(k,1); setTimeout(()=>{S.scan=false; if(wrap.classList.contains('open')&&sheet.classList.contains('pick-'+k)) picker(k,1);},2600);}
      else if(a==='knobs') knobs(k);});
  }
  /* The cabinet: the built-in ones, or your own cab file. */
  function cabSheet(){
    const i=Math.round(S.cab*3), again=cabSheet;
    show('Choose the cabinet',`<div class="body"><div class="list" style="margin-top:4px">
      ${CABS.map((c,n)=>rowp(c[0],c[1],'',!S.cabFromFile&&i===n,`data-c="${n}"`)).join('')}
      ${S.cabFile?rowp(S.cabFile,'Your cab file','',S.cabFromFile,'data-c="file"'):''}
      ${rowp(S.cabFile?'Choose another cab file':'Choose a cab file','An impulse response of a speaker cabinet, as a .wav file.','',false,'data-c="pick"')}</div>
      <div class="set" style="margin-top:12px"><div class="grp"><b>MIDI</b>${prow('cab',again,S.learn==='cab'?null:S.midi.cab!=null?null:'Steps through the built-in cabinets')}</div></div></div>`,'','pick-amp');
    sheet.querySelectorAll('.rowp').forEach(b=>b.onclick=()=>{const c=b.dataset.c; mark();
      if(c==='pick'){S.cabFile='my-cab.wav'; S.cabFromFile=true;} else if(c==='file') S.cabFromFile=true; else {S.cab=(+c)/3; S.cabFromFile=false;}
      dirty(); paint(); cabSheet();});
    wireRows(again);
  }
  /* One layer: exact steps for its level, its pan and its width, plus Mute and Solo MIDI learn. */
  function layerSheet(k){
    const again=()=>layerSheet(k), mono=k==='amp'&&!S.ampStereo;
    show(NAME[k]+' layer',`<div class="body"><div class="set"><div class="grp">
        ${prow(k,again)}${prow('pan_'+k,again)}${prow('wid_'+k,again,mono?'The amp runs in mono, so Width does nothing. Choose Stereo in the amp list.':null)}
        ${midiOnlyRow('mute_'+k,'Mute')}${midiOnlyRow('solo_'+k,'Solo')}
      </div><p class="note">Pan moves the layer left or right. Width makes it narrower or wider. On a mono track, Pan and Width do nothing.</p></div></div>`,
      `<button class="link" data-a="reset">Reset this layer</button>`);
    wireRows(again);
    sheet.querySelector('[data-a="reset"]').onclick=()=>{mark(); cset(k,DEF[k]); cset('pan_'+k,0); cset('wid_'+k,1); paint(); again();};
  }
  /* One tile: exact steps, reset and MIDI learn. Press and hold a tile, or right click it. */
  function ctlSheet(k){
    if(isLayer(k)) return layerSheet(k);
    if(k==='cab') return cabSheet();
    const again=()=>ctlSheet(k), cc=S.midi[k], learning=S.learn===k;
    show(clabel(k),`<div class="body"><div class="cs">
      <div class="big">${textAt(k,cget(k))}</div>
      <div class="stp"><button class="pm raised" data-k="${k}" data-d="-1" aria-label="A little less">−</button><button class="pm raised" data-k="${k}" data-d="1" aria-label="A little more">+</button></div>
      <button class="link" data-a="reset">Reset to ${textAt(k,cdef(k))}</button>
      <div class="set wide"><div class="grp"><b>MIDI</b><div class="tg rowk ${learning?'learn':''}"><div><b>${cc!=null?'Linked to CC '+cc:'Not linked'}</b><span>${learning?(S.learnHint?LEARN_HINT:'Now move a knob or a fader on your controller.'):'Link this control to a knob on your controller.'}</span></div>
        <div class="acts"><button class="val raised" data-learn="${k}">${learning?'Cancel':cc!=null?'Clear':'Learn'}</button></div></div></div></div>
    </div></div>`);
    wireRows(again);
    sheet.querySelector('[data-a="reset"]').onclick=()=>{mark(); cset(k,cdef(k)); paint(); again();};
  }

  function presets(){
    const row=(p,i)=>{
      if(S.renaming===i) return `<div class="tg rowk"><input class="search inset renbox" type="text" value="${p.name.replace(/"/g,'&quot;')}" aria-label="Preset name"><div class="acts"><button class="val raised" data-rensave="${i}">Save</button><button class="link" data-rencancel="1">Cancel</button></div></div>`;
      return `<div class="tg ${i===S.preset?'rowk learn':'rowk'}"><button class="link" style="text-decoration:none;color:var(--ink)!important;flex:1;text-align:left" data-load="${i}"><b>${i===S.preset?'✓ ':''}${p.name}</b>${S.dirty[p.name]?' <span style="display:inline">Edited</span>':''}</button>${p.own?`<div class="acts"><button class="link" data-ren="${i}">Rename</button><button class="link" data-del="${i}">Delete</button></div>`:''}</div>`;
    };
    const own=S.presets.map((p,i)=>[p,i]).filter(x=>x[0].own), fac=S.presets.map((p,i)=>[p,i]).filter(x=>!x[0].own);
    show('Presets',`<div class="body"><div class="set">
      <div class="grp"><b>Yours</b>${own.length?own.map(x=>row(x[0],x[1])).join(''):'<p class="note">You have no presets yet. Tap Save as new to keep the sound you hear now.</p>'}</div>
      <div class="grp"><b>Built in</b>${fac.map(x=>row(x[0],x[1])).join('')}</div>
      <p class="note">A change you make is kept with its preset until you close the project, even when you step to another preset and back. Save keeps it for good. Each of your presets is one file, so you can copy and share it.</p></div></div>`,
      `<button class="val raised" data-a="save">Save</button><button class="val raised" data-a="saveas">Save as new</button><span style="flex:1"></span><button class="link" data-a="folder">Show the preset folder</button>`);
    sheet.querySelectorAll('[data-load]').forEach(b=>b.onclick=()=>{S.renaming=null; S.preset=+b.dataset.load; paint(); presets();});
    sheet.querySelectorAll('[data-ren]').forEach(b=>b.onclick=()=>{S.renaming=+b.dataset.ren; presets(); const inp=sheet.querySelector('.renbox'); if(inp){inp.focus(); inp.select();}});
    sheet.querySelectorAll('[data-rensave]').forEach(b=>b.onclick=()=>{const i=+b.dataset.rensave, inp=sheet.querySelector('.renbox'), nv=(inp?inp.value:'').trim();
      if(nv){const old=S.presets[i].name; S.presets[i].name=nv; if(S.dirty[old]){S.dirty[nv]=true; delete S.dirty[old];}} S.renaming=null; paint(); presets();});
    sheet.querySelectorAll('[data-rencancel]').forEach(b=>b.onclick=()=>{S.renaming=null; presets();});
    sheet.querySelectorAll('[data-del]').forEach(b=>b.onclick=()=>{const i=+b.dataset.del, item=S.presets[i], n=item.name; S.renaming=null; S.presets.splice(i,1); if(S.preset>=i) S.preset=Math.max(0,S.preset-1); paint(); presets();
      toast('Deleted "'+n+'". Tap here to bring it back.',()=>{S.presets.splice(i,0,item); S.preset=i; paint(); if(wrap.classList.contains('open')) presets();});});
    sheet.querySelector('[data-a="save"]').onclick=()=>{S.renaming=null; save(); presets();};
    sheet.querySelector('[data-a="saveas"]').onclick=()=>{S.renaming=null; saveAs(); presets();};
    sheet.querySelector('[data-a="folder"]').onclick=()=>toast('Opens the folder on your disk where the preset files are.');
  }
  function saveAs(){const base=curName().replace(/ \d+$/,''); let n=2; while(S.presets.some(p=>p.name===base+' '+n)) n++;
    const old=curName(); S.presets.push({name:base+' '+n,own:true}); delete S.dirty[old]; S.preset=S.presets.length-1; paint(); toast('Saved as "'+curName()+'". Rename it in the preset list.');}
  function save(){ if(!S.presets[S.preset].own){saveAs(); return;} delete S.dirty[curName()]; paint(); toast('Saved "'+curName()+'"'); }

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
    const dev=(a,b)=>`<div class="tg"><span>${a}</span><button class="val raised" data-dev="1">${b}</button></div>`;
    const linked=Object.keys(S.midi);
    show('Settings',`<div class="body"><div class="set">
      ${opt.standalone?`<div class="grp"><b>Sound and MIDI devices</b>${dev('Sound comes in from','Inputs 1 and 2')}${dev('Sound goes out to','Outputs 1 and 2')}${dev('Sound device','Audio interface')}${dev('Quality (sample rate)','48 kHz')}${dev('Response time (buffer)','128 samples, 2.7 ms')}${dev('MIDI comes in from','All controllers')}<p class="note">These show only in the standalone app. In a DAW, the DAW sets them.</p></div>`:''}
      <div class="grp"><b>Window size</b>${segs('size_ui',['75%','100%','125%','150%','200%'],S.size_ui)}<p class="note" style="margin-top:6px">Only the sizes that fit on your screen are offered. On a touch screen, 125% or more is easier to hit.</p></div>
      <div class="grp"><b>Theme</b>${segs('theme',['Light','Dark','Follow the computer'],S.themeMode==='system'?2:S.theme==='light'?0:1)}<p class="note" style="margin-top:6px">A tap on the Noise Meld logo also switches light and dark.</p></div>
      <div class="grp"><b>Style</b>${segs('style',['Screen','Soft'],S.style==='soft'?1:0)}<p class="note" style="margin-top:6px">Screen has hard edges and dark screens where the layers glow. Soft has raised tiles with soft shadows. The layout stays the same.</p></div>
      <div class="grp"><b>Extra outputs</b>${sw('clean','Clean on outputs 3 and 4')}${sw('amp','Amp on outputs 5 and 6')}${sw('room','Room on outputs 7 and 8')}<p class="note">The main mix is always on outputs 1 and 2. Your DAW must show the extra outputs too. Some DAWs, such as Logic and Live, only show the main mix.</p></div>
      <div class="grp"><b>MIDI control</b>${linked.length?linked.map(k=>`<div class="tg rowk"><div><b>${clabel(k)}</b><span>CC ${S.midi[k]}</span></div><button class="link" data-m="${k}">Clear</button></div>`).join('')+`<button class="link" data-m="*">Clear all</button>`:''}
        <p class="note">${linked.length?'':'Nothing is linked yet. '}To link a tile, press and hold it (or right click it), then tap Learn. To link a mix bar, tap its name. Every control is also a plugin parameter, so your DAW can automate and map it.</p></div>
      <div class="grp"><b>Knobs for your own plugins</b><div class="tg"><span>Amp plugin</span><button class="val raised" data-kn="amp">8 knobs</button></div><div class="tg"><span>Room plugin</span><button class="val raised" data-kn="room">8 knobs</button></div></div>
      <div class="grp"><b>Plugin folders</b>${S.folders.map((f,i)=>`<div class="tg rowk"><div><b>${f}</b><span>Extra VST3 folder</span></div><button class="link" data-rf="${i}">Remove</button></div>`).join('')}<div class="tg"><span>Add another folder for VST3 plugins</span><button class="val raised" data-af="1">Add a folder</button></div><p class="note">Split Mix looks in the system's usual VST3 folders plus any folders you add here. The next scan checks them too.</p></div>
      <div class="grp"><b>Local control</b><div class="tg"><span>Allow local CLI and AI control</span><button class="sw ${S.localControl?'on':''}" data-lc="1" role="switch" aria-label="Allow local CLI and AI control"><i></i></button></div><p class="note">Lets splitmix-ctl and local AI agents read meters and control Split Mix on this computer. Never goes online.</p></div>
      <div class="grp"><b>About</b><div class="tg"><span>Version, licenses, updates and support</span><button class="val raised" data-about="1">About Split Mix</button></div></div>
      <p class="note">${lat?`The clean sound waits ${lat} ms so it lines up with the amp. The DAW is told about the delay.`:'The amp adds no delay, so the clean sound plays as is.'}</p>
    </div></div>`);
    sheet.querySelectorAll('.tg .sw[data-o]').forEach(b=>b.onclick=()=>{const k=b.dataset.o; S.outs[k]=!S.outs[k]; b.classList.toggle('on',S.outs[k]);});
    sheet.querySelector('[data-lc]').onclick=e=>{S.localControl=!S.localControl; e.currentTarget.classList.toggle('on',S.localControl);};
    sheet.querySelectorAll('[data-dev]').forEach(b=>b.onclick=()=>toast('Opens the list of choices'));
    sheet.querySelectorAll('[data-m]').forEach(b=>b.onclick=()=>{ if(b.dataset.m==='*') S.midi={}; else delete S.midi[b.dataset.m]; settings();});
    sheet.querySelectorAll('[data-kn]').forEach(b=>b.onclick=()=>knobs(b.dataset.kn));
    sheet.querySelectorAll('[data-rf]').forEach(b=>b.onclick=()=>{S.folders.splice(+b.dataset.rf,1); settings();});
    sheet.querySelector('[data-af]').onclick=()=>{S.folders.push('/Users/michael/Plugins/VST3'); settings();};
    sheet.querySelector('[data-about]').onclick=about;
    sheet.querySelectorAll('.seg').forEach(g=>g.querySelectorAll('button').forEach(b=>b.onclick=()=>{
      const key=g.dataset.g, v=+b.dataset.v; g.querySelectorAll('button').forEach(x=>x.classList.toggle('on',x===b));
      if(key==='size_ui') S.size_ui=v;
      else if(key==='theme'){ S.themeMode=['light','dark','system'][v]; if(v<2) S.theme=S.themeMode; paint(); }
      else if(key==='style'){ S.style=['screen','soft'][v]; paint(); }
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
        <div><button class="link upd">Check for updates</button><button class="link lic">Licenses and credits</button></div></div></div>`);
    sheet.querySelector('.support').onclick=()=>toast('Opens the support page in your web browser');
    sheet.querySelector('.upd').onclick=()=>toast('Opens the Split Mix page in your web browser. Split Mix never goes online by itself.');
    sheet.querySelector('.lic').onclick=licenses;
  }

  paint();
  const api={S,paint,picker,settings,about,presets,ctlSheet,layerSheet,cabSheet,knobs,licenses,toast,setHelp,firstStart,undo,redo,setAB};
  if(opt.help) setHelp(true,opt.help===true?null:opt.help);
  if(opt.firstStart) firstStart();
  if(!live) return api;

  /* Help mode takes every touch before the controls see it. */
  ['pointerdown','pointerup','click','contextmenu','wheel','keydown'].forEach(n=>root.addEventListener(n,e=>{
    if(!S.help||(e.target.closest&&e.target.closest('.helpb'))) return;
    e.stopPropagation(); e.preventDefault(); if(n==='pointerdown') hint(e.target); },{capture:true,passive:false}));
  root.addEventListener('pointermove',e=>{ if(S.help&&e.pointerType==='mouse') hint(e.target); },true);

  /* Press and hold (touch/pen) or right click opens the sheet for a tile. */
  function holdable(el,fn){ let t=null,sx=0,sy=0; const stop=()=>{clearTimeout(t); t=null;};
    el.addEventListener('pointerdown',e=>{ if(e.button>0||e.pointerType==='mouse') return; sx=e.clientX; sy=e.clientY; stop(); t=setTimeout(()=>{t=null; el._held=true; fn();},550); });
    el.addEventListener('pointermove',e=>{ if(t&&Math.hypot(e.clientX-sx,e.clientY-sy)>6) stop(); });
    ['pointerup','pointercancel'].forEach(n=>el.addEventListener(n,stop));
    el.addEventListener('contextmenu',e=>{e.preventDefault(); stop(); fn();});
  }

  /* Tiles: drag up or down, scroll, or use the arrow keys. A double tap resets. Cab moves one step per tap. */
  $$('.ctl').forEach(c=>{
    const k=c.dataset.k, cfg=T[k], tile=c.querySelector('.tile'), bub=c.querySelector('.bub'), n=cfg.steps?cfg.steps-1:0;
    let sy=0,ly=0,cur=0,drag=false,lastTap=0,moved=false,hide;
    const show=()=>{bub.textContent=tileText(k,S); bub.classList.add('show'); clearTimeout(hide); hide=setTimeout(()=>bub.classList.remove('show'),900);};
    holdable(tile,()=>{drag=false; tile.classList.remove('press'); ctlSheet(k);});
    tile.addEventListener('pointerdown',e=>{ if(e.button>0) return; mark(); drag=true;moved=false;tile._held=false;sy=ly=e.clientY;cur=S[k];tile.setPointerCapture(e.pointerId);tile.classList.add('press');show();});
    tile.addEventListener('pointermove',e=>{if(!drag)return; if(!moved){if(Math.abs(sy-e.clientY)<=3) return; moved=true; ly=sy;} const step=ly-e.clientY; ly=e.clientY; cur=clamp(cur+step/220*(e.shiftKey?0.25:1)); cset(k,cur); paint(); show();});
    const up=()=>{ if(!drag){tile.classList.remove('press'); return;} drag=false; tile.classList.remove('press'); if(moved||tile._held) return;
      const now=Date.now();
      if(k==='cab'){ /* Off, 1x12, 2x12, 4x12, then your file if you loaded one */
        if(S.cabFromFile){S.cabFromFile=false; S.cab=0;} else {const i=Math.round(S.cab*3); if(i===3&&S.cabFile) S.cabFromFile=true; else S.cab=((i+1)%4)/3;}
        dirty(); paint(); show(); }
      else if(now-lastTap<320){ cset(k,cfg.def); paint(); show(); lastTap=0; } else lastTap=now; };
    tile.addEventListener('pointerup',up); tile.addEventListener('pointercancel',up);
    tile.addEventListener('wheel',e=>{e.preventDefault(); mark(); cset(k,n?S[k]-Math.sign(e.deltaY)/n:S[k]-e.deltaY*0.0012); paint(); show();},{passive:false});
    tile.addEventListener('keydown',e=>{const big=n?1/n:.1, small=n?1/n:.02;
      const st={ArrowUp:small,ArrowRight:small,ArrowDown:-small,ArrowLeft:-small,PageUp:big,PageDown:-big}[e.key];
      if(st==null&&e.key!=='Home'&&e.key!=='End') return; e.preventDefault(); mark();
      cset(k,st!=null?S[k]+st:e.key==='Home'?0:1); paint(); show();});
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
  $$('.barc').forEach((c,i)=>{const k=KEYS[i], h=c.querySelector('.hit');
    h.addEventListener('pointerdown',e=>{ if(e.button>0) return; mark(); h.setPointerCapture(e.pointerId);
      g={i0:i,x0:e.clientX,y0:e.clientY,mode:null,lastI:i,lastV:valAt(i,e.clientY)}; cset(k,g.lastV); press(i); bub(i); paint();});
    h.addEventListener('pointermove',e=>{ if(!g) return; const dx=e.clientX-g.x0, dy=e.clientY-g.y0;
      if(!g.mode&&Math.hypot(dx,dy)>=10) g.mode=Math.abs(dx)>Math.abs(dy)?'sweep':'lock';
      const j=g.mode==='sweep'?barAt(e.clientX):g.i0, v=valAt(j,e.clientY);
      if(g.mode==='sweep'&&Math.abs(j-g.lastI)===2){const m=(j+g.lastI)/2; cset(KEYS[m],(v+g.lastV)/2); bub(m);}
      cset(KEYS[j],v); bub(j); press(j); g.lastI=j; g.lastV=v; paint();});
    const end=()=>{g=null; press(-1);};
    h.addEventListener('pointerup',end); h.addEventListener('pointercancel',end);
    h.addEventListener('wheel',e=>{e.preventDefault(); mark(); cset(k,S.lv[k]-e.deltaY*0.0012); paint(); bub(i);},{passive:false});
    h.addEventListener('keydown',e=>{const st={ArrowUp:.02,ArrowRight:.02,ArrowDown:-.02,ArrowLeft:-.02,PageUp:.1,PageDown:-.1}[e.key];
      const key=e.key.toLowerCase(); if(st==null&&!['home','end','m','s'].includes(key)) return; e.preventDefault(); mark();
      if(st!=null) cset(k,S.lv[k]+st); else if(key==='home') cset(k,0); else if(key==='end') cset(k,1);
      else if(key==='m'){S.mute[k]=!S.mute[k]; dirty();} else {S.solo[k]=!S.solo[k]; dirty();}
      paint(); bub(i);});
    h.addEventListener('contextmenu',e=>{e.preventDefault(); g=null; press(-1); layerSheet(k);});
    c.querySelector('.lab').onclick=()=>layerSheet(k);
    c.querySelector('.m').onclick=()=>{mark(); S.mute[k]=!S.mute[k]; dirty(); paint();};
    c.querySelector('.s').onclick=()=>{mark(); S.solo[k]=!S.solo[k]; dirty(); paint();};
  });

  /* Input and Output faders. Unlike a mix bar, a touch never jumps the level: the fader moves with the finger
     from where it is, so a tap can never make the sound suddenly loud. */
  $$('.fad').forEach(f=>{const k=f.dataset.k, h=f.querySelector('.hit'), tr=f.querySelector('.track'), bub=f.querySelector('.bub');
    const show=()=>{bub.textContent=T[k].text(S[k]); bub.classList.add('show'); clearTimeout(bub._h); bub._h=setTimeout(()=>bub.classList.remove('show'),900);};
    let d=null;
    h.addEventListener('pointerdown',e=>{ if(e.button>0) return; mark(); h.setPointerCapture(e.pointerId); d={y:e.clientY,ly:e.clientY,v:S[k],moved:false}; f.querySelector('.ft').classList.add('press'); show();});
    /* The first 3 points are a dead zone: a finger that wobbles moves nothing. Subsequent moves accumulate incrementally so Shift never jumps. */
    h.addEventListener('pointermove',e=>{ if(!d) return; if(!d.moved){ if(Math.abs(d.y-e.clientY)<=3) return; d.moved=true; d.ly=d.y+(e.clientY<d.y?-3:3); }
      const step=d.ly-e.clientY; d.ly=e.clientY; const r=tr.getBoundingClientRect(); d.v=clamp(d.v+step/r.height*(e.shiftKey?0.25:1)); cset(k,d.v); paint(); show();});
    /* A tap changes no level (the handle never jumps), so a tap clears the clip light. */
    const end=()=>{ if(d&&!d.moved){S.clip[k==='input'?'in':'out']=false; paint();} d=null; f.querySelector('.ft').classList.remove('press');};
    h.addEventListener('pointerup',end); h.addEventListener('pointercancel',end);
    h.addEventListener('wheel',e=>{e.preventDefault(); mark(); cset(k,S[k]-e.deltaY*0.0012); paint(); show();},{passive:false});
    h.addEventListener('keydown',e=>{const st={ArrowUp:T[k].fine*4,ArrowRight:T[k].fine*4,ArrowDown:-T[k].fine*4,ArrowLeft:-T[k].fine*4,PageUp:.1,PageDown:-.1}[e.key];
      /* Enter or the space bar clears the clip light, as a tap does. */
      if(e.key==='Enter'||e.key===' '){e.preventDefault(); S.clip[k==='input'?'in':'out']=false; paint(); return;}
      if(st==null) return; e.preventDefault(); mark(); cset(k,S[k]+st); paint(); show();});
    h.addEventListener('contextmenu',e=>{e.preventDefault(); d=null; ctlSheet(k);});
    f.closest('.io').querySelector('.iolab').onclick=()=>ctlSheet(k);
  });
  /* Room send throw faders (Clean and Amp): direct drag for fast throws, Shift for fine steps, double-click resets, right-click or value pill opens sheet. */
  $$('.tsend').forEach(ts=>{const k=ts.dataset.k, tf=ts.querySelector('.tfad'), tr=ts.querySelector('.ttrack'), bub=tf.querySelector('.bub');
    let drag=false, lastX=0, lastTap=0, moved=false, hide;
    const show=()=>{bub.textContent=fmtPct(S[k]); bub.classList.add('show'); clearTimeout(hide); hide=setTimeout(()=>bub.classList.remove('show'),900);};
    const atX=x=>{const r=tr.getBoundingClientRect(); return clamp((x-r.left-6)/Math.max(1,r.width-12));};
    holdable(tf,()=>{drag=false; ctlSheet(k);});
    tf.addEventListener('pointerdown',e=>{if(e.button>0) return; mark(); drag=true; moved=false; tf._held=false; lastX=e.clientX;
      tf.setPointerCapture(e.pointerId); if(!e.shiftKey){cset(k,atX(e.clientX)); paint();} show();});
    tf.addEventListener('pointermove',e=>{if(!drag) return; if(!moved&&Math.abs(e.clientX-lastX)>3) moved=true;
      const r=tr.getBoundingClientRect();
      if(e.shiftKey) cset(k,S[k]+(e.clientX-lastX)/Math.max(1,r.width-12)*0.25);
      else cset(k,atX(e.clientX));
      lastX=e.clientX; paint(); show();});
    const end=()=>{if(!drag) return; drag=false; if(tf._held) return;
      if(!moved){const now=Date.now(); if(now-lastTap<320){cset(k,T[k].def); paint(); show(); lastTap=0; return;} lastTap=now;}};
    tf.addEventListener('pointerup',end); tf.addEventListener('pointercancel',end);
    tf.addEventListener('contextmenu',e=>{e.preventDefault(); drag=false; ctlSheet(k);});
    tf.addEventListener('wheel',e=>{e.preventDefault(); mark(); cset(k,S[k]-e.deltaY*0.0012); paint(); show();},{passive:false});
    tf.addEventListener('keydown',e=>{const st={ArrowRight:.02,ArrowUp:.02,ArrowLeft:-.02,ArrowDown:-.02,PageUp:.1,PageDown:-.1}[e.key];
      if(st==null&&e.key!=='Home'&&e.key!=='End') return; e.preventDefault(); mark();
      cset(k,st!=null?S[k]+st:e.key==='Home'?0:1); paint(); show();});
    ts.querySelector('.tval').onclick=()=>ctlSheet(k);
  });
  $('.nm').onclick=()=>{S.theme=S.theme==='light'?'dark':'light'; S.themeMode=S.theme; paint();};
  $('.wm').onclick=about;
  $('.band').onclick=()=>{S.view=S.view==='hist'?'scope':'hist'; paint();};
  /* A tap on Level match hands its gain to Output (off) or takes it back (on), so the level does not jump.
     Only a tap does this. A DAW that automates the switch just switches. */
  $('.match').onclick=()=>{ mark();
    const g=levels().gain||0, was=outDbOf(S.output), off=S.match;
    const want=off?was+g:was-g, got=Math.max(-24,Math.min(12,want));
    S.output=(got+24)/36; S.match=!S.match; dirty(); paint();
    const head=off?'Level match is off. Output took over its '+fmtDb(g):'Level match is on. Output gave back '+fmtDb(g);
    toast(Math.abs(want-got)>0.05?head+'. Output reached its limit, so the level changes by '+Math.abs(want-got).toFixed(1)+' dB.'
                                 :head+', so the level stays the same.'); };
  $('.prev').onclick=()=>{S.preset=(S.preset+S.presets.length-1)%S.presets.length; paint();};
  $('.next').onclick=()=>{S.preset=(S.preset+1)%S.presets.length; paint();};
  /* The quick save: Option or Cmd with a click (Alt or Ctrl on Windows and Linux) saves at once, as Save in the sheet does. A touch has no held key, so it opens the list. */
  $('.pname').onclick=e=>{ if(e.altKey||e.metaKey||e.ctrlKey) save(); else presets(); };
  $('.undo').onclick=undo; $('.redo').onclick=redo;
  $$('.abm-body .abb').forEach(b=>b.onclick=()=>setAB(b.dataset.ab));
  $('.mval').onclick=()=>ctlSheet('abm');
  /* A/B Morph crossfader: direct drag across the track, Shift for fine steps, double-click resets to A, right-click or touch-hold opens sheet. */
  {
    const mf=$('.mfad'), tr=$('.mtrack'), bub=mf.querySelector('.bub');
    let drag=false, lastX=0, lastTap=0, moved=false, hide;
    const show=()=>{bub.textContent=T.abm.text(S.abm); bub.classList.add('show'); clearTimeout(hide); hide=setTimeout(()=>bub.classList.remove('show'),900);};
    const atX=x=>{const r=tr.getBoundingClientRect(); return clamp((x-r.left-6)/Math.max(1,r.width-12));};
    holdable(mf,()=>{drag=false; ctlSheet('abm');});
    mf.addEventListener('pointerdown',e=>{if(e.button>0) return; mark(); drag=true; moved=false; mf._held=false; lastX=e.clientX;
      mf.setPointerCapture(e.pointerId); if(!e.shiftKey){S.abm=atX(e.clientX); dirty(); paint();} show();});
    mf.addEventListener('pointermove',e=>{if(!drag) return; if(!moved&&Math.abs(e.clientX-lastX)>3) moved=true;
      const r=tr.getBoundingClientRect();
      if(e.shiftKey) S.abm=clamp(S.abm+(e.clientX-lastX)/Math.max(1,r.width-12)*0.25);
      else S.abm=atX(e.clientX);
      lastX=e.clientX; dirty(); paint(); show();});
    const end=()=>{if(!drag) return; drag=false; if(mf._held) return;
      if(!moved){const now=Date.now(); if(now-lastTap<320){S.abm=0; dirty(); paint(); show(); lastTap=0; return;} lastTap=now;}
      if(S.abm<=0.004&&S.ab!=='A'){abStore[S.ab]=snap(); if(abStore.A) restore(abStore.A); S.ab='A'; S.abm=0; paint();}
      else if(S.abm>=0.996&&S.ab!=='B'){abStore[S.ab]=snap(); if(abStore.B) restore(abStore.B); S.ab='B'; S.abm=1; paint();}};
    mf.addEventListener('pointerup',end); mf.addEventListener('pointercancel',end);
    mf.addEventListener('wheel',e=>{e.preventDefault(); mark(); S.abm=clamp(S.abm-e.deltaY*0.0012); dirty(); paint(); show();},{passive:false});
    mf.addEventListener('keydown',e=>{const st={ArrowRight:.02,ArrowUp:.02,ArrowLeft:-.02,ArrowDown:-.02,PageUp:.1,PageDown:-.1}[e.key];
      if(st==null&&e.key!=='Home'&&e.key!=='End') return; e.preventDefault(); mark();
      S.abm=clamp(st!=null?S.abm+st:e.key==='Home'?0:1); dirty(); paint(); show();});
  }
  $('.helpb').onclick=()=>setHelp(!S.help);
  $('.gear').onclick=settings;
  $('.bypb').onclick=()=>{S.bypass=!S.bypass; paint(); toast(S.bypass?'Bypassed. The sound passes through unchanged, and stays in time.':'Split Mix is on.');};
  wrap.addEventListener('pointerdown',e=>{if(e.target===wrap) close();});
  $$('.unit').forEach(u=>{const k=u.dataset.s;
    u.addEventListener('click',e=>{const b=e.target.closest('button'); if(!b) return; const s=S.slots[k];
      if(b.classList.contains('pwr')){ if(s.state!=='loaded'){picker(k); return;} mark(); s.on=!s.on; dirty(); paint();
        toast(k==='amp'?(s.on?'The amp is on.':'The amp is off.'):(s.on?'The room is on.':'The room is off, so that layer is silent.')); return;}
      if(b.classList.contains('flip')){ mark(); S.flip[k]=!S.flip[k]; dirty(); paint(); return; }
      const a=b.dataset.a;
      if(a==='chg') picker(k);
      else if(a==='open') toast('Opens the '+s.name+' window');
      else if(a==='prev'||a==='next'){mark(); const n=B[k].length, i=(s.i+(a==='next'?1:n-1))%n, on=s.on; S.slots[k]=builtin(k,i); S.slots[k].on=on; dirty(); paint();}
    });
  });
  return api;
}

/* Put a plugin in a box and scale it to the box width. */
function mount(box,opt={}){
  box.classList.add('stage');
  const sc=document.createElement('div'); sc.className='scaler'; box.appendChild(sc);
  const api=plugin(sc,opt);
  const fit=()=>{const s=opt.scale||Math.min(1,box.clientWidth/WIN_W); sc.style.transform=`scale(${s})`; box.style.height=(WIN_H*s)+'px';};
  fit(); if(!opt.scale) new ResizeObserver(fit).observe(box);
  return api;
}
/* One Amp or Room panel by itself, for the design pages. */
function unitDemo(box,k,slot,theme,more){
  const S=Object.assign(initState(),more||{}); S.slots[k]=Object.assign({},S.slots[k],slot||{});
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
/* The states of a mix bar, for the design pages: playing, muted and switched off. */
function barDemo(box,theme,style){
  /* lvl: the meter's height, 0 to 100 of the track. */
  const col=(h,v)=>`<div class="groove"><div class="lit" style="clip-path:inset(${100-Math.max(0,h)}% 0 0 0)"></div><div class="lit u" style="clip-path:inset(${100-Math.max(0,Math.min(h,v*100))}% 0 0 0)"></div></div>`;
  const one=(k,v,cls,name,val,lvl)=>`<div class="barc ${cls}" data-k="${k}"><div class="tile bt"><div class="track"><div class="fill" style="height:${v*100}%"></div><div class="pair">${col(lvl,v)}${col(lvl-3,v)}</div><i class="cap" style="bottom:calc(${v*100}% - 5px)"></i></div><div class="ic">${IC[k](v)}</div></div><div class="lab"><span>${name}</span><small>${val}</small></div></div>`;
  box.innerHTML=`<div class="pl demo th-${theme||'light'} st-${style||'screen'}"><div class="bars">${one('amp',.6,'','Playing','60%',72)}${one('amp',.6,'','Silent','60%',0)}${one('amp',.6,'muted','Muted','60%',0)}${one('amp',.6,'poff','Switched off','Off',0)}</div></div>`;
}
window.TM={IC,UI,NM,T,H,mount,plugin,unitDemo,sheetDemo,barDemo,B,PLUG};
})();
