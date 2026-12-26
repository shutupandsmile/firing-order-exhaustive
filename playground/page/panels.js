// The bench: one panel per part of the car. A row is a tick box (switches the effect), a name, a slider and its value.
let panel='engine',benchKey='',live=[];
const B=k=>()=>cur().build[k], setB=k=>v=>{cur().build[k]=v}, percent=v=>Math.round(v*100)+'%';

// {name,min,max,step,def,get,set,show,live,sw,also}: sw lists the versions of one effect, newest first; also: switches that go along with it.
function row({name,min=0,max=2.5,step=.05,def=1,get,set,show=percent,live:direct=true,sw,also=[],tip=''}){
  const normal=()=>typeof def==='function'?def():def,on=()=>!sw||sw.some(k=>cur().sw[k]),id='row-'+name.replace(/\W+/g,'-'),turn=v=>{for(const k of[...sw,...also])cur().sw[k]=0;if(v)for(const k of[sw[0],...also])cur().sw[k]=1};
  const box=sw?el('input',{type:'checkbox',id,onchange:()=>change(()=>turn(box.checked))}):el('span'),label=el(sw?'label':'span',{textContent:name,title:tip});if(sw)label.htmlFor=id;
  const r=el('div',{className:'r'},box,label);if(!get){r.classList.add('plain');live.push(()=>{box.checked=on();r.classList.toggle('off',!on())});return r}
  const inp=el('input',{type:'range',min,max,step,ariaLabel:name}),out=el('output'),put=v=>change(()=>{set(v);if(!on())turn(1)},name);
  inp.oninput=()=>{out.textContent=show(+inp.value);if(direct)put(+inp.value)};inp.onchange=()=>{if(!direct)put(+inp.value);moving=''};inp.ondblclick=()=>change(()=>set(normal()));inp.title='Double-click to put it back';
  r.append(inp,out);live.push(()=>{const v=get();inp.value=v;const by=sw&&on()&&covered(sw.find(k=>cur().sw[k]));out.textContent=by?'replaced':show(v);out.title=by?by+' does this now':'';if(sw)box.checked=on();r.classList.toggle('off',!on()||!!by);r.classList.toggle('moved',Math.abs(v-normal())>step/2)});return r}
const what=k=>D.rounds.flatMap(r=>r.sw).find(s=>s[0]===k)[2];
const fix=(name,sw,am,also)=>{sw=[].concat(sw);return{name,sw,need:swOf(sw[0]).need,make:()=>row({name,sw,also,tip:what(sw[0]),max:am?amOf(am)[3]??2.5:0,def:am?base(am):0,get:am&&(()=>cur().am[am]),set:v=>cur().am[am]=v})}};
const tune=(name,am,need)=>({name,need,make:()=>row({name,max:amOf(am)[3]??2.5,def:base(am),get:()=>cur().am[am],set:v=>cur().am[am]=v})});
const volume=(k,name=MIX.find(m=>m[0]===k)[1])=>({name,make:()=>row({name,max:2,get:()=>cur().mix[k],set:v=>cur().mix[k]=v})});
const blowVolume={name:'Turbo volume',need:'any',make:()=>volume('blow',air().turbo?'Turbo volume':'Supercharger volume').make()};
const part=k=>{const[,name,def,min,max,step,show]=PART.find(p=>p[0]===k);return{name,make:()=>row({name,min,max,step,def,live:false,get:B(k),set:setB(k),show:v=>String(show?show(eng())(v):percent(v))})}};
const seg=(label,options,get,set)=>{const box=el('div',{className:'seg'});box.setAttribute('role','group');box.setAttribute('aria-label',label);for(const[v,t]of options){const b=el('button',{textContent:t,onclick:()=>change(()=>set(v))});box.append(b);live.push(()=>press(b,get()===v))}return box};
const choose=(label,options,get,set)=>{const s=el('select',{ariaLabel:label,onchange:()=>change(()=>set(+s.value))},...options.map(([v,t])=>el('option',{value:v,textContent:t})));live.push(()=>s.value=get());return s};
const tick=(name,get,set,title='')=>{const b=el('input',{type:'checkbox',onchange:()=>change(()=>set(+b.checked))});live.push(()=>b.checked=!!get());return el('label',{className:'opt',title},b,name)};

function useEngine(id){const s=cur(),like=looksLike(s,'vanilla')?'vanilla':looksLike(s,'ours')&&'ours';s.engine=id;s.valve=-1;s.build=stockBuild();s.gear=stockGear(carOf(s));s.mine='';
  if(like)Object.assign(s.sw,look(id,like))}      // untouched switches follow the kind of engine
function enginePicker(){const s=el('select',{ariaLabel:'Engine',onchange:()=>change(()=>{const v=s.value;v.startsWith('my:')?Object.assign(cur(),structuredClone(myEngines[v.slice(3)]),{mine:v.slice(3)}):useEngine(v)})});
  const group=(label,list)=>list.length&&s.append(el('optgroup',{label},...list.map(([value,textContent])=>el('option',{value,textContent}))));
  group('Your engines',Object.keys(myEngines).map(n=>['my:'+n,n]));group(PACK.enginesTitle,engines.filter(e=>e.group==='pack').map(e=>[e.id,e.name]));group('Small and rough',engines.filter(e=>e.group==='small').map(e=>[e.id,e.name]));group('Other engines',engines.filter(e=>e.group==='sim').map(e=>[e.id,e.name]));
  live.push(()=>s.value=myEngines[cur().mine]?'my:'+cur().mine:cur().engine);return el('label',{className:'opt'},'Fitted:',s)}
const setAir=v=>{const s=cur(),e=eng(),stock=e.turbo?2:e.roots?3:1;s.build.air=v===stock?0:v;s.valve=-1};
const stockBoost=()=>{const e=eng(),a=cur().build.air;return a===2&&!e.turbo?1.1:a===3&&!e.roots?.8:e.boost};
const boost={name:'Boost',make:()=>row({name:'Boost',min:.2,max:2,live:false,get:B('boost'),set:setB('boost'),show:v=>(stockBoost()*v).toFixed(2)+' bar'})};

const SOUND='Sound', BROKEN="What's broken", BUILD='Build';
const PANELS={
  engine:{title:'Engine',head:()=>[enginePicker()],cols:[[SOUND,volume('mech'),fix('Uneven firing','uneven','uneven',['wobble']),fix('Big-block growl','growl','growl',['clean']),fix('Piston thumps','gamepop','gamepop'),fix('Mechanical noise','mech','mech'),fix('Diesel knock','diesel8','knock'),fix('Engine whir','hum','hum')],
    [BROKEN,fix('Loose mounts','mounts','mounts'),fix('Cold and grumpy','cold','cold'),fix('Misfires','miss','miss'),fix('Tired cylinders','beat'),fix('Ticking valves','tick'),fix('Heavy damage','hurt','hurt')],[BUILD,part('litres'),part('redline'),part('idle'),part('compression'),part('uneven')]]},
  exhaust:{title:'Exhaust',cols:[[SOUND,volume('exhaust'),volume('crackle'),volume('edge'),fix('Pops',['pops8','pops'],'pops'),fix('Rasp','rasp','rasp'),tune('Hiss','hiss'),fix('Less drone','drone8','drone'),fix('Opens up with gas','throat')],[BROKEN,fix('Knocks on the floor','floor','floor'),fix('Leaking gasket','leak'),fix('Clogged with dust','dust','dust')],[BUILD,part('pipes'),part('timing')]]},
  air:{title:'Turbo, supercharger',head:()=>{const a=air();return[seg('What pushes air in',[[1,'None'],[2,'Turbo'],[3,'Supercharger']],()=>{const q=air();return q.turbo?2:q.roots?3:1},setAir),
      ...a.turbo?[choose('Turbo size',[[0,'Standard turbo'],[1,'Small, quick turbo'],[3,'Big, lazy turbo'],[4,'Two turbos']],B('size'),setB('size')),seg('Turbo valve',[[2,'Flutter'],[1,'Blow-off'],[0,'No valve']],()=>air().valve,v=>cur().valve=v)]:[],...a.roots?[choose('Kind of supercharger',[[-1,'Standard rotors'],[0,'Roots, old hot rod'],[1,'Twin screw, modern'],[2,'Centrifugal, turbo-like']],B('rotor'),setB('rotor'))]:[]]},
    cols:[[SOUND,volume('intake'),blowVolume,fix('Whistle',['whistle8','tone'],'tone'),fix('Flutter',['flutter8','flutter6','flutter5','flutter4','flutter2','flutter1'],'flut'),tune('Flutter speed','rate','flutter'),tune('Flutter length','len','flutter'),tune('Flutter pitch','pitch','flutter'),fix('Blow-off',['blowoff8','blowoff6','blowoff3'],'breath'),tune('Blow-off length','blen','blowoff'),tune('Blow-off pitch','bpitch','blowoff'),fix('Rotor whine',['blower8','blower'],'whine')],
      [BROKEN,fix('Squealing belt','belt'),fix('Wet belt, dirty filter','wet','wet')],[BUILD,{...boost,need:'any'},fix('Kicks in late','kick','kick'),tune('Spool time','spool','turbo'),part('runner')]]},
  gearbox:{title:'Gearbox',head:()=>[choose('Kind of gearbox',[[0,'Paddle shift'],[1,'Manual lever'],[2,'Automatic']],()=>cur().style,v=>cur().style=v),tick('Shifts by itself',()=>cur().auto,v=>cur().auto=v),tick('Hard rev limiter',()=>cur().hard,v=>cur().hard=v,'On: the engine cuts in and out at the limit. Off: it eases up to it.'),...gearTools()],
    cols:[[SOUND,fix('Clunks',['shifter5','shifter4'],'box'),fix('Driveline clunk','lash8','lash'),fix('Gear whine','gearwhine','gw'),fix('Rev whine','revwhine','rw'),fix('Sound in shifts','fill','fill')],[BUILD,...GEAR_ROWS],['Drag a dot to set how fast a gear goes',{name:'graph',make:()=>gearGraph}]],after:()=>ratios().length?[gearDetails()]:[]},
  fuel:{title:'Fuel and wiring',cols:[[BROKEN,fix('Nearly empty tank','slosh','slosh'),fix('Fuel starvation','starve8','starve'),fix('Bad wiring','wires','wires'),fix('Bad starts','badstart','badstart')]]},
  body:{title:'Wheels and body',head:()=>[(()=>{const s=el('select',{ariaLabel:'Body',onchange:()=>change(()=>cur().body=s.value)},...Object.entries(BODIES).map(([k,b])=>el('option',{value:k,textContent:b.name})));live.push(()=>s.value=cur().body);return el('label',{className:'opt'},'Body:',s)})(),seg('Wheels',[[0,'Normal wheels'],[1,'Big wheels']],()=>cur().wheels,v=>cur().wheels=v),el('span',{className:'quiet',textContent:'Body and wheels only change the picture, not the sound.'})],
    cols:[[SOUND,fix('Road noise','tyres','tyres'),fix('Suspension thumps','thump','thump')],[BROKEN,fix('Loose junk','junk','junk'),fix('Rattling panels','rattle','rattle')]]},
  road:{title:'Road and weather',head:()=>has('road')?[el('button',{className:'big',innerHTML:'Hit a pothole<kbd>P</kbd>',onclick:()=>Sound.send({feature:1})}),el('button',{className:'big',innerHTML:'Jump<kbd>J</kbd>',title:'Needs some speed',onclick:()=>Sound.send({feature:2})})]:[el('span',{className:'quiet',textContent:'The car runs in place on the test bench. Pick a road for weather, bumps and jumps.'})],
    cols:[['Road',{name:'Road',make:()=>seg('Road',ROADS.map((t,v)=>[v,t]),()=>glob.road.kind,v=>glob.road.kind=v)}],['Weather',{name:'Weather',need:'road',make:()=>seg('Weather',WEATHER.map((t,v)=>[v,t]),()=>glob.road.weather,v=>glob.road.weather=v)}],
      ['How rough it is',...[['Rough surface','skin',2,1],['Bumps','rough',2.5,1],['Uneven ground','uneven',2,0],['Hills','hills',2.5,1],['Jumps','jumps',2,0]].map(([name,k,max,def])=>({name,need:'road',make:()=>row({name,max,def,get:()=>glob.road[k],set:v=>glob.road[k]=v})}))]]},
  mix:{title:'EQ / Options',head:()=>[seg('Where the microphone is',[[3,'At the exhaust'],[0,'Outside'],[1,'Engine bay'],[2,'Inside']],()=>glob.mic,v=>glob.mic=v)],
    cols:[['Equalizer',...EQ_ORDER.map(i=>({name:EQ[i],make:()=>row({name:EQ[i],min:-15,max:15,step:.5,def:0,get:()=>cur().eq[i],set:v=>cur().eq[i]=v,show:v=>(v>0?'+':'')+v+' dB'})})),{name:'flat',make:()=>el('button',{className:'quiet',textContent:'Flat again',onclick:()=>change(()=>cur().eq=EQ.map(()=>0))})}],['Space',tune('Distance','dist'),fix('More dynamics','loud')]]}};

const FITS={turbo:['Fit a turbo',()=>setAir(2)],roots:['Fit a supercharger',()=>setAir(3)],flutter:['Fit a flutter valve',()=>{if(!air().turbo)setAir(2);cur().valve=2}],blowoff:['Fit a blow-off valve',()=>{if(!air().turbo)setAir(2);cur().valve=1}]};
function bench(){const P=PANELS[panel],s=cur(),a=air(),missing={},key=JSON.stringify([panel,s.engine,a,has('big'),ratios().length,has('road'),has('weather'),Object.keys(myEngines),Object.keys(myGearings)]);
  if(key!==benchKey){benchKey=key;live=[];const focus=document.activeElement?.ariaLabel,head=el('div',{className:'head'},el('h1',{textContent:P.title}),...P.head?.()??[]),cols=el('div',{className:'cols'}),broken=P.cols.find(c=>c[0]===BROKEN);
    if(broken)head.append(el('button',{className:'quiet push',textContent:'Fix everything here',onclick:()=>change(()=>broken.slice(1).flatMap(f=>f.sw).forEach(k=>cur().sw[k]=0))}));
    for(const[title,...list]of P.cols){const col=el('section',{},el('h2',{textContent:title}));for(const r of list){if(r.need==='any'?a.turbo||a.roots:has(r.need))col.append(r.make());else if(r.sw)(missing[r.need]??=[]).push(r.name)}if(col.children.length>1)cols.append(col)}
    $('bench').replaceChildren(head,cols,...P.after?.()??[],...lacking(missing));if(focus)[...$('bench').querySelectorAll('[aria-label],input')].find(x=>x.ariaLabel===focus)?.focus()}
  live.forEach(f=>f());if(panel==='gearbox')drawGears()}
// Rows that cannot do anything right now shrink to one line that says why, with a button that helps where there is one.
function lacking(missing){const box=el('div',{className:'needs'});if(missing.turbo&&missing.flutter)missing.turbo.push(...missing.flutter,...missing.blowoff),delete missing.flutter,delete missing.blowoff;delete missing.any;
  for(const[need,names]of Object.entries(missing)){const p=el('span',{},names.join(', ')+(names.length>1?' need ':' needs ')+NEEDS[need]+'.');if(FITS[need])p.append(el('button',{textContent:FITS[need][0],onclick:()=>change(FITS[need][1])}));if(need==='road'||need==='weather')p.append(el('button',{textContent:'Pick a road',onclick:()=>openPanel('road')}));box.append(p)}return box.children.length?[box]:[]}
function openPanel(k){panel=k;draw()}
