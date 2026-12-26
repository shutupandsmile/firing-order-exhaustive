// Settings: what a setup is, how it is checked, undone, remembered and sent to the engine.
const $=id=>document.getElementById(id), D=JSON.parse($('data').textContent);
const el=(t,p={},...c)=>{const e=Object.assign(document.createElement(t),p);e.append(...c);return e}, clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
const press=(b,on)=>b.setAttribute('aria-pressed',!!on);
const SW=D.rounds.flatMap(r=>r.sw.map(s=>({k:s[0],name:s[1],need:s[3],n:r.n,on:s[4]!==0}))), ALL=SW.map(s=>s.k), AMS=D.sliders.flatMap(g=>g[1]);
const swOf=k=>SW.find(s=>s.k===k), amOf=k=>AMS.find(a=>a[0]===k), base=k=>amOf(k)[2]??1;
// Rounds stack; round 8 and 9 leave out round 7, which still needs work.
const ids=n=>SW.filter(s=>s.on&&s.n<=n&&!(n>7&&s.n===7)).map(s=>s.k);
const MIX=[['crackle','Crackle volume'],['edge','Rasp edge'],['exhaust','Exhaust volume'],['intake','Intake volume'],['mech','Mechanical volume'],['blow','Turbo, supercharger volume']];
const EQ=['90 Hz','250 Hz','800 Hz','2.5 kHz','7 kHz','4.5 kHz'], EQ_ORDER=[0,1,2,3,5,4];      // saved setups keep the first five in their old places
// key, name, default, min, max, step, shown value
const PART=[['litres','Size',1,.5,2,.01,e=>v=>(e.litres*v).toFixed(1)+' L'],['redline','Highest revs',1,.6,1.5,.01,e=>v=>Math.round(e.redline*v/10)*10],['idle','Idle revs',1,.5,1.8,.01,e=>v=>Math.round(e.idle*v/10)*10],['compression','Compression',1,.6,1.4,.01,e=>v=>(e.compression*v).toFixed(1)],['uneven','Uneven burning',1,0,2.5,.05],['timing','Valve timing',0,-40,40,1,()=>v=>(v>0?'+':'')+v+'°'],['pipes','Pipe width',1,.5,2,.01],['runner','Intake length',1,.5,2,.01]];
const ROADS=['Test bench','Highway','Cracked asphalt','Gravel','Washboard','Dunes','Rocky trail','Jump track'], WEATHER=['Dry','Rain','Mud','Snow','Dust storm'];
const stockBuild=()=>({air:0,size:0,rotor:-1,boost:1,...Object.fromEntries(PART.map(p=>[p[0],p[2]]))}), stockGear=car=>({ratios:null,fin:0,up:.93,down:.33,pull:1,...structuredClone(car?.gear)}), stockRoad=()=>({kind:0,weather:0,rough:1,hills:1,jumps:0,uneven:0,skin:1});
const PACK=D.pack;                        // cars and engines from pack/, or an empty one
const setup=(o={})=>{const on=ids(o.rounds??8),sw={},am={};ALL.forEach(k=>sw[k]=(on.includes(k)||o.on?.includes(k))&&!o.off?.includes(k)?1:0);if(o.engine&&packed(o.engine))Object.assign(sw,look(o.engine,'vanilla'));AMS.forEach(a=>am[a[0]]=o.am?.[a[0]]??base(a[0]));
  return{title:o.name??'',body:o.body??'hatch',wheels:0,engine:o.engine??'0',valve:o.valve??-1,style:o.style??1,auto:1,hard:0,sw,am,mix:Object.fromEntries(MIX.map(m=>[m[0],1])),eq:EQ.map(()=>0),build:stockBuild(),gear:stockGear(o),mine:''}};
// Engines from a pack switch some things differently. 'vanilla' stays close to the game they come from, 'ours' keeps the additions the game does not have.
const THUMPY={gamepop:1,less:0,tone:0,pops:0,throat:0}, VANILLA=PACK.vanilla, packed=id=>id.includes(':'), flags=(ks=[],v)=>Object.fromEntries(ks.map(k=>[k,v]));
const DIFFERENT=[...new Set(VANILLA?[...VANILLA.on,...VANILLA.off,...Object.values(VANILLA.engines).flat()]:[])];
const look=(id,like)=>({...flags(Object.keys(THUMPY),0),...flags(DIFFERENT,0),...flags(ids(8).filter(k=>k in THUMPY||DIFFERENT.includes(k)),1),...packed(id)?THUMPY:{},...packed(id)&&like==='vanilla'?{...flags(VANILLA?.on,1),...flags(VANILLA?.off,0),...flags(VANILLA?.engines[id],1)}:{}});
const looksLike=(s,like)=>Object.entries(look(s.engine,like)).every(([k,v])=>!!s.sw[k]===!!v);

// Anything from a file, an older version or the browser's memory goes through here: known settings only, numbers kept in range.
const num=(x,d,a,b)=>typeof x==='number'&&isFinite(x)||typeof x==='boolean'?clamp(+x,a,b):d, whole=(...a)=>Math.round(num(...a));
const obj=x=>x&&typeof x==='object'&&!Array.isArray(x)?x:{};
const named=x=>{const n=String(x??'').replace(/[\u0000-\u001f\u007f]/g,'').trim().slice(0,40);return n==='__proto__'?'preset':n};
const cleanGear=g=>{g=obj(g);const r=Array.isArray(g.ratios)?g.ratios.filter(x=>typeof x==='number'&&x>.02&&x<60).slice(0,10):[];return{ratios:r.length?r:null,fin:num(g.fin,0,0,40),up:num(g.up,.93,.4,.985),down:num(g.down,.33,.12,.8),pull:num(g.pull,1,.5,10)}};
const cleanRoad=r=>{r=obj(r);return{kind:whole(r.kind,0,0,7),weather:whole(r.weather,0,0,4),rough:num(r.rough,1,0,2.5),hills:num(r.hills,1,0,2.5),jumps:num(r.jumps,0,0,2),uneven:num(r.uneven,0,0,2),skin:num(r.skin,1,0,2)}};
const clean=raw=>{raw=obj(raw);const s=setup(),sw=obj(raw.sw),am=obj(raw.am),mix=obj(raw.mix),b=obj(raw.build);let id=typeof raw.engine==='string'?raw.engine:'0';
  const recorded=id.startsWith('van:');if(recorded)id=(PACK.cars[0]?.engine??'').split(':')[0]+':'+id.slice(4);s.engine=engines.some(e=>e.id===id)?id:'9';     // the desktop version played recordings here
  s.title=named(raw.title);s.mine=named(raw.mine);s.valve=whole(raw.valve,-1,-1,2);s.style=whole(raw.style,1,0,2);s.auto=whole(raw.auto,1,0,1);s.hard=whole(raw.hard,0,0,1);s.wheels=whole(raw.wheels,0,0,1);
  s.body=Object.hasOwn(BODIES,raw.body)?raw.body:PACK.cars.find(c=>c.engine===s.engine)?.body??'hatch';
  if(raw.sw)ALL.forEach(k=>s.sw[k]=sw[k]?1:0);AMS.forEach(a=>s.am[a[0]]=num(am[a[0]],base(a[0]),0,a[3]??2.5));MIX.forEach(m=>s.mix[m[0]]=num(mix[m[0]],1,0,2));s.eq=EQ.map((_,i)=>num(raw.eq?.[i],0,-15,15));
  PART.forEach(p=>s.build[p[0]]=num(b[p[0]],p[2],p[3],p[4]));s.build.air=whole(b.air,0,0,3);s.build.size=whole(b.size,0,0,4);s.build.rotor=whole(b.rotor,-1,-1,2);s.build.boost=num(b.boost,1,.2,2);s.gear=cleanGear(raw.gear);
  if(recorded&&PACK.cars[0]){s.sw=setup({engine:s.engine}).sw;if(raw.fitted)s.build.air=2}return s};
const cleanAll=(x,f)=>Object.fromEntries(Object.entries(obj(x)).map(([k,v])=>[named(k),f(v)]).filter(([k])=>k));
const engineOnly=s=>({engine:s.engine,valve:s.valve,mix:s.mix,eq:s.eq,build:s.build,gear:s.gear});

let engines=[],slot='A',slots={},glob={mic:3,volume:.6,demo:0,neutral:0,hold:0,revs:0,load:.25,rec:3,mph:0,road:stockRoad()},mine={},myEngines={},myGearings={},kept=null,canStore=true;
const other=()=>slot==='A'?'B':'A', cur=()=>slots[slot], eng=(s=cur())=>engines.find(e=>e.id===s.engine)??engines[0];
const air=(s=cur())=>{const e=eng(s),a=s.build.air,turbo=a===2||a===0&&e.turbo>0,roots=a===3||a===0&&e.roots>0;return{turbo,roots,valve:turbo?(s.valve>=0?s.valve:e.turbo&&a!==1?(e.turbo===3?0:e.turbo):1):0}};
const ratios=(s=cur())=>s.gear.ratios||eng(s).ratios, fin=(s=cur())=>s.gear.fin||eng(s).fin||3.5, red=(s=cur())=>eng(s).redline*s.build.redline;
const carOf=(s=cur())=>PACK.cars.find(c=>c.name===s.title&&c.engine===s.engine)??PACK.cars.find(c=>c.engine===s.engine);      // whose gears an engine comes with
const topSpeed=(ratio,s=cur())=>red(s)*Math.PI/30/ratio/fin(s)*(eng(s).radius||.33)*3.6;
const carName=s=>s.mine||s.title||eng(s).name;

const heldRevs=()=>glob.revs?Math.max(eng().idle,Math.round(glob.revs*.95*red()/50)*50):0;      // glob.revs: 0 off, 1 just under the limit
function message(s){const o={engine:s.engine,valve:s.valve,style:s.style,auto:s.auto,hard:s.hard,mic:glob.mic,volume:glob.volume,demo:glob.demo,neutral:glob.neutral,hold:glob.hold,revs:heldRevs(),load:glob.load,ratios:(s.gear.ratios||[]).map(r=>r.toFixed(4)).join(','),'g.fin':s.gear.fin,'g.up':s.gear.up,'g.down':s.gear.down,'g.pull':s.gear.pull,'b.valve':s.valve};
  for(const k of ALL)o['sw.'+k]=s.sw[k];for(const a of AMS)o['am.'+a[0]]=s.am[a[0]];for(const k in s.mix)o['mx.'+k]=s.mix[k];s.eq.forEach((v,i)=>o['eq.'+i]=v);for(const k in s.build)o['b.'+k]=s.build[k];for(const k in glob.road)o['r.'+k]=glob.road[k];o['r.gravity']=PACK.gravity;return o}
const remember=()=>{try{localStorage.enginePlayground=JSON.stringify({slots,slot,glob,mine,myEngines,myGearings})}catch{canStore=false}};
function push(extra){Sound.send({...message(cur()),...extra});remember();draw()}

// Undo. A drag of one slider is one step: `what` names it until the slider is let go.
let past=[],moving='';
const snapshot=()=>JSON.stringify([slots,slot,glob.road,glob.mic]);
function change(f,what=''){if(!what||moving!==what){past.push(snapshot());if(past.length>100)past.shift()}moving=what;f();push()}
function undo(){if(!past.length)return;const[s,k,r,m]=JSON.parse(past.pop());slots=s;slot=k;glob.road=r;glob.mic=m;moving='';push()}

// Why a change does nothing right now, or '' when it works.
const NEEDS={big:'a big V8',roots:'a supercharger',turbo:'a turbo',diesel:'a diesel engine',petrol:'a petrol engine',gears:'a gearbox',flutter:'a turbo with a flutter valve',blowoff:'a turbo with a blow-off valve',road:'a road',weather:'bad weather on a road'};
const has=(need,s=cur())=>{const e=eng(s),a=air(s);return!need||{big:e.cyl===8&&e.litres*s.build.litres>4.4,roots:a.roots,turbo:a.turbo,diesel:e.diesel,petrol:!e.diesel,gears:ratios(s).length>0,flutter:a.turbo&&a.valve===2,blowoff:a.turbo&&a.valve===1,road:glob.road.kind>0,weather:glob.road.kind>0&&glob.road.weather>0}[need]};
const covered=(k,s=cur())=>{for(const f of D.covers){const i=f.indexOf(k);if(i>0){const b=f.slice(0,i).find(x=>s.sw[x]);if(b)return swOf(b).name}}return''};
