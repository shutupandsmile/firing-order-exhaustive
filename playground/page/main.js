// Pedals, keys, the top bar and the start of it all.
let sayT,state=2,act=0,gas=0,brk=0,hand=0,startedOnce=false;
function say(t,bad){clearTimeout(sayT);$('say').textContent=t;$('say').className=bad?'bad':'';sayT=setTimeout(()=>$('say').textContent='',bad?12000:5000)}
function draw(){const s=cur();for(const k in tags){tags[k].classList.toggle('sel',panel===k);press(tags[k],panel===k)}press($('mixb'),panel==='mix');bench();
  $('car').replaceChildren(el('b',{textContent:carName(s)}),' '+(carName(s)===eng().name?'':eng().name));press($('slotA'),slot==='A');press($('slotB'),slot==='B');$('undo').disabled=!past.length;$('vanillaBox').hidden=!VANILLA||!packed(s.engine);$('vanilla').checked=looksLike(s,'vanilla');drawDiff();drawChanges();
  placeTags();$('volume').value=glob.volume;$('revs').value=glob.revs;$('hold').value=glob.revs?glob.load:glob.hold;$('revsName').textContent=glob.revs?'Load test '+heldRevs()+' rpm':'Load test: off';$('holdName').textContent=glob.revs?'Load '+percent(glob.load):'Hold gas';$('recGears').value=glob.rec;press($('neutral'),glob.neutral);press($('drive'),glob.demo);$('unit').textContent=glob.mph?'mph':'km/h'}

// ---- top bar
const flip=()=>{slot=other();moving='';push({gas,brake:brk})};
$('slotA').onclick=()=>slot==='A'||flip();$('slotB').onclick=()=>slot==='B'||flip();$('undo').onclick=undo;
if(VANILLA)$('vanillaBox').title=VANILLA.say;
$('vanilla').onchange=()=>{const like=$('vanilla').checked?'vanilla':'ours';change(()=>Object.assign(cur().sw,look(cur().engine,like)));say(like==='vanilla'?VANILLA.onSay:VANILLA.offSay)};
$('stock').onclick=()=>change(()=>{const s=cur(),car=[...PACK.cars.map(c=>[c,8]),...D.shitboxes.map(c=>[c,9]),...D.cars.map(c=>[c,8]),...D.beaters.map(c=>[c,7])].find(([c])=>c.name===s.title&&c.engine===s.engine),fresh=car?setup({...car[0],rounds:car[1]}):setup({engine:s.engine,body:s.body,gear:carOf(s)?.gear});slots[slot]={...fresh,wheels:s.wheels,auto:s.auto}});
$('car').onclick=()=>{drawMine();$('pick').showModal()};$('changesB').onclick=()=>{$('changes').showModal();drawChanges()};
// A click outside a dialog closes it.
for(const d of document.querySelectorAll('dialog')){let outside=false;const out=ev=>{const q=d.getBoundingClientRect();return ev.target===d&&(ev.clientX<q.left||ev.clientX>q.right||ev.clientY<q.top||ev.clientY>q.bottom)};d.onpointerdown=ev=>outside=out(ev);d.onclick=ev=>{if(outside&&out(ev))d.close()};d.querySelector('.close').onclick=()=>d.close()}
// A button with an open menu stays lit and its arrow points up.
for(const b of document.querySelectorAll('[popovertarget]'))$(b.getAttribute('popovertarget')).addEventListener('toggle',ev=>b.classList.toggle('open',ev.newState==='open'));
$('pick').onclose=begin;

// ---- driving
const turnKey=()=>Sound.send({ignition:state?0:1}), shift=d=>Sound.send({shift:d}), toggle=k=>{glob[k]=glob[k]?0:1;push()};
const pedal=(k,v)=>{if(k==='gas'){if(gas===v)return;gas=v}else if(k==='hand'){if(hand===v)return;hand=v}else{if(brk===v)return;brk=v}if(v&&glob.demo){glob.demo=0;push()}$(k).classList.toggle('down',!!v);Sound.send(v&&act?{[k]:v,act:0}:{[k]:v})};
for(const k of['gas','brake','hand']){const b=$(k);b.onpointerdown=ev=>{b.setPointerCapture(ev.pointerId);pedal(k,1)};b.onpointerup=b.onpointercancel=()=>pedal(k,0)}
$('key').onclick=turnKey;$('up').onclick=()=>shift(1);$('down').onclick=()=>shift(-1);$('neutral').onclick=()=>toggle('neutral');$('drive').onclick=()=>toggle('demo');$('mixb').onclick=()=>openPanel('mix');$('unit').onclick=()=>toggle('mph');
$('volume').oninput=ev=>{glob.volume=+ev.target.value;push()};$('hold').oninput=ev=>{glob[glob.revs?'load':'hold']=+ev.target.value;push()};$('hold').ondblclick=()=>{glob[glob.revs?'load':'hold']=0;push()};
$('revs').oninput=ev=>{glob.revs=+ev.target.value;glob.demo=0;push()};$('revs').ondblclick=()=>{glob.revs=0;push()};
const RUNS=[['0 to top speed',3,'Full gas from standstill through every gear','G'],['Blip',2,'A quick stab of gas'],['Rev',1,'Rev it up in neutral and let go'],['Cruise',4,'Steady driving at about 90 km/h, or as fast as the car can'],['Engine braking',6,'Off the gas in gear until it is nearly idling'],['Limiter',5,'Four seconds flat out in neutral']];
const run=n=>{if(glob.demo||glob.revs){glob.demo=glob.revs=0;push()}Sound.send({act:act===n?0:n})},showRun=()=>{for(const b of $('runs').children)b.setAttribute('aria-pressed',+b.dataset.run===act)};
for(const[textContent,n,title,key]of RUNS){const b=el('button',{textContent,title:title+'. Press again to stop.',onclick:()=>run(n)});b.dataset.run=n;if(key)b.append(el('kbd',{textContent:key}));$('runs').append(b)}
const HOLD={KeyW:'gas',ArrowUp:'gas',Space:'hand',KeyS:'brake',ArrowDown:'brake'},PRESS={KeyE:()=>shift(1),KeyQ:()=>shift(-1),KeyD:()=>toggle('demo'),KeyG:()=>run(3),KeyN:()=>toggle('neutral'),KeyV:flip,KeyI:turnKey,KeyP:()=>Sound.send({feature:1}),KeyJ:()=>Sound.send({feature:2})};
addEventListener('keydown',ev=>{const t=ev.target,typing=t.type==='text';if((ev.ctrlKey||ev.metaKey)&&ev.code==='KeyZ'&&!typing){ev.preventDefault();return undo()}
  if(typing||ev.ctrlKey||ev.altKey||ev.metaKey||document.querySelector('dialog[open]')||/^Arrow|Space/.test(ev.code)&&(t.type==='range'||/^(SELECT|BUTTON|SUMMARY)$/.test(t.tagName)||t.type==='checkbox'))return;if(HOLD[ev.code]){ev.preventDefault();pedal(HOLD[ev.code],1)}else if(PRESS[ev.code]){ev.preventDefault();if(!ev.repeat)PRESS[ev.code]()}});
addEventListener('keyup',ev=>{if(HOLD[ev.code])pedal(HOLD[ev.code],0)});
addEventListener('click',ev=>{if(ev.detail&&ev.target.closest('button'))ev.target.closest('button').blur()});      // so Space stays the handbrake after a mouse click
addEventListener('blur',()=>{pedal('gas',0);pedal('brake',0);pedal('hand',0)});addEventListener('resize',()=>{placeTags();if(panel==='gearbox')drawGears()});

// ---- what the engine reports back
let lateSince=0;
function onState(d,busy){frames.push({t:performance.now(),d});if(frames.length>8)frames.shift();gasNow=Math.max(gas,glob.revs?glob.load:glob.hold,d.act||glob.demo?.6:0);liveCar=d;
  $('needle').style.transform='scaleX('+Math.min(1,d.rpm/d.red)+')';$('rpm').textContent=d.state===0&&d.rpm<30?'off':d.state===1?'starting':d.rpm+' rpm';$('gear').textContent=d.gear||'N';$('speed').textContent=Math.round(d.kmh/(glob.mph?1.609:1));$('boost').textContent=air().turbo?'Turbo '+percent(d.boost):'';
  $('carNote').textContent=[d.air?'in the air':'',d.spin>5?'wheels spinning':'',d.warm<.97?'warming up, '+percent(d.warm):'',d.clog>.1?'filter '+percent(d.clog)+' blocked':''].filter(Boolean).join(', ');
  if(state!==d.state||!startedOnce){state=d.state;startedOnce=true;$('key').firstChild.textContent=state?'Stop engine':'Start engine'}if(act!==d.act){act=d.act;showRun()}if(panel==='gearbox')drawGears();
  if(busy>.8){if(!lateSince)lateSince=performance.now();else if(performance.now()-lateSince>3000){say('This computer is too busy for this engine, so the sound may stutter. A smaller engine helps.',1);lateSince=performance.now()+30000}}else lateSince=0}
async function begin(){$('wake').hidden=true;try{await Sound.start();if(Sound.limited)say('This preview limits the page, so the sound may stutter. Open the file in a browser for the real thing.')}catch(e){say('The sound could not start: '+e.message,1)}}
$('wake').onclick=begin;

(async()=>{try{if(!('DecompressionStream'in window&&'popover'in HTMLElement.prototype))throw Error('this browser is too old');engines=await Sound.load(onState)}catch(e){$('stage').append(el('p',{id:'broken',textContent:'The engine could not load here. Save the file and open it in Edge, Chrome or Firefox. ('+e.message+')'}));return}
  try{kept=JSON.parse(localStorage.enginePlayground)}catch{}
  slots={A:setup({...PACK.cars[0]??D.cars[0],rounds:8}),B:setup({...D.shitboxes[5],rounds:9})};kept=obj(kept);mine=cleanAll(kept.mine,clean);myEngines=cleanAll(kept.myEngines,e=>engineOnly(clean(e)));myGearings=cleanAll(kept.myGearings,cleanGear);
  if(kept.slots?.A?.sw&&kept.slots.B?.sw){slots={A:clean(kept.slots.A),B:clean(kept.slots.B)};slot=kept.slot==='B'?'B':'A';const g=obj(kept.glob);Object.assign(glob,{mic:whole(g.mic,3,0,3),volume:num(g.volume,.6,0,1),rec:whole(g.rec,3,1,10),mph:whole(g.mph,0,0,1),road:cleanRoad(g.road)})}
  const parked={rpm:0,red:1,kmh:0,gear:1,boost:0,state:0,warm:1,clog:0,spin:0,air:0,x:0,z:0,p:0,w:[0,0],e:[0,0,0],i:0,h:Array(240).fill(0)};frames.push({t:0,d:parked},{t:1,d:parked});      // the car is there before the sound starts
  prepareBodies();$('aboutPack').replaceChildren(...PACK.about.map(textContent=>el('p',{textContent})));wireSaving();fillPicker();drawMine();push({gas:0,brake:0,seed:Date.now()%1e6});placeTags();requestAnimationFrame(scene);$('keepCar').textContent='Keep '+carName(cur());$('pick').showModal()})();
