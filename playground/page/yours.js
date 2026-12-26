// Picking a car, saving, files, recordings, comparing A and B, and the full list of changes.
const store=()=>{remember();if(!canStore)say('This browser does not keep data for this page. Save to a file instead.',1);drawMine();benchKey='';draw()};
const load=(s,n)=>{change(()=>slots[slot]=s);$('pick').close();say(n+' is in slot '+slot+'.')};

// ---- the car picker
const card=(name,text,body,use,remove)=>{const b=el('button',{className:'card',onclick:use},carPicture(body),el('b',{textContent:name}),el('span',{textContent:text}));return remove?el('div',{className:'own'},b,el('button',{className:'x',textContent:'×',ariaLabel:'Delete '+name,title:'Delete '+name,onclick:remove})):b};
const useCar=(c,rounds)=>()=>{const old=cur();change(()=>{slots[slot]={...setup({...c,rounds}),auto:old.auto,hard:old.hard,wheels:old.wheels};if(c.road)glob.road={...stockRoad(),...c.road}});$('pick').close();say(c.name+' is in slot '+slot+'.')};
function fillPicker(){const part=(title,note,list)=>$('cars').append(el('h2',{},title,el('small',{textContent:note})),el('div',{className:'cards'},...list));
  $('cars').replaceChildren(el('div',{id:'mineCars'}));if(PACK.cars.length)part(PACK.carsTitle,PACK.carsNote,PACK.cars.map(c=>card(c.name,c.say,c.body,useCar(c,8))));part('Shitboxes','each comes with its own road',D.shitboxes.map(c=>card(c.name,c.say,c.body,useCar(c,9))));
  part('In good shape','no faults at all',D.cars.map(c=>card(c.name,c.say,c.body,useCar(c,8))));part('Older beater sounds','an earlier try at worn engines, still rough',D.beaters.map(c=>card(c.name,c.say,c.body,useCar(c,7))))}
const erase=(all,n)=>()=>{if(confirm('Delete "'+n+'"?')){delete all[n];store()}};
function drawMine(){const names=Object.keys(mine);$('mineCars').replaceChildren(...names.length?[el('h2',{textContent:'Yours'}),el('div',{className:'cards'},...names.map(n=>card(n,eng(mine[n]).name,mine[n].body,()=>load({...structuredClone(mine[n]),mine:n},n),erase(mine,n))))]:[]);
  const rows=[[mine,'setup'],[myEngines,'engine'],[myGearings,'gearing']].flatMap(([all,kind])=>Object.keys(all).map(n=>el('div',{className:'row'},el('span',{textContent:n+' ('+kind+')'}),el('button',{textContent:'Load',ariaLabel:'Load '+n,onclick:()=>kind==='setup'?load({...structuredClone(all[n]),mine:n},n):change(()=>kind==='engine'?Object.assign(cur(),structuredClone(all[n]),{mine:n}):cur().gear=structuredClone(all[n]))}),el('button',{textContent:'Delete',onclick:erase(all,n)}))));$('mineParts').replaceChildren(...rows.length?rows:[el('p',{className:'quiet',textContent:'Nothing saved yet.'})])}

// ---- saving and files
const nameIt=all=>{const n=named($('name').value);if(!n){$('name').focus();$('saveNote').textContent='Type a name first.';return''}return all[n]&&!confirm('Replace "'+n+'"?')?'':n};
const keep=(all,make,what)=>()=>{const n=nameIt(all);if(!n)return;all[n]=structuredClone(make(n));$('name').value='';$('saveNote').textContent=n+what;store()};
const wireSaving=()=>{$('save').onclick=keep(mine,n=>{cur().mine=n;return cur()},' is saved. You can load it here or when you pick a car.');$('saveEngine').onclick=keep(myEngines,n=>{cur().mine=n;return engineOnly(cur())},' is saved. It is in the engine list now.');$('saveGearing').onclick=keep(myGearings,()=>({...G(),ratios:[...ratios()],fin:fin()}),' is saved. It is in the gearing presets now.')};
const fileName=n=>n.replace(/[^\p{L}\p{N} _-]/gu,'').trim()||'engine';
const download=(blob,name)=>{const a=el('a',{href:URL.createObjectURL(blob),download:name});document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),60000)}, json=x=>new Blob([JSON.stringify(x,null,1)],{type:'application/json'});
$('exportFile').onclick=()=>{const n=named($('name').value)||carName(cur());download(json({type:'engine-sound-setup',version:2,name:n,setup:cur()}),fileName(n)+'.json');$('saveNote').textContent='"'+n+'" is in your downloads.'};
$('exportAll').onclick=()=>{download(json({type:'engine-sound-library',version:2,presets:mine,engines:myEngines,gearings:myGearings}),'my engine playground.json');$('saveNote').textContent='Everything you saved is in your downloads.'};
$('importFile').onclick=()=>$('file').click();
const free=(all,n)=>{const first=n;let i=2;while(Object.hasOwn(all,n))n=first.slice(0,36)+' '+i++;return n};
// Takes a setup, a whole library, or the desktop version's my-presets.json, my-engines.json and my-gearings.json.
function readFile(j){const got=[];let last=null;const add=(all,n,v)=>{n=free(all,named(n)||'Imported');all[n]=v;got.push(n);return n};
  if(j?.type==='engine-sound-setup'&&j.setup?.sw){const s=clean(j.setup);s.mine='';last=add(mine,j.name,s);mine[last].mine=last;return{got,last}}
  const loose=j?.type==='engine-sound-library'?[...Object.entries(obj(j.presets)),...Object.entries(obj(j.engines)),...Object.entries(obj(j.gearings))]:Object.entries(obj(j));
  for(const[n,v]of loose){if(v?.sw)add(mine,n,{...clean(v),mine:named(n)});else if(typeof v?.engine==='string')add(myEngines,n,engineOnly(clean(v)));else if(v&&('fin'in v||Array.isArray(v.ratios)))add(myGearings,n,cleanGear(v))}
  if(!got.length)throw 0;return{got,last}}
$('file').onchange=async()=>{const got=[],bad=[];let last=null;for(const f of $('file').files){try{if(f.size>4e6)throw 0;const r=readFile(JSON.parse(await f.text()));got.push(...r.got);last=r.last??last}catch{bad.push(f.name)}}
  $('file').value='';if(got.length){store();if(last)change(()=>slots[slot]=structuredClone(mine[last]))}$('saveNote').textContent=(got.length?'Added: '+got.join(', ')+'. ':'')+(bad.length?'Not a setup file: '+bad.join(', ')+'.':'')};

// ---- recordings: a second engine plays the same fixed drive for every setup, faster than real time
async function record(list){$('recThis').disabled=$('recBoth').disabled=true;const note=t=>$('recNote').textContent=t;try{for(const k of list){note('Recording slot '+k+'. This takes a few seconds.');download(await Sound.record({...message(slots[k]),recordGears:glob.rec}),fileName(carName(slots[k])+' '+k)+'.wav')}note(list.length>1?'Both recordings are in your downloads.':'The recording is in your downloads.')}catch{note('The recording failed. Reload the page and try again.')}$('recThis').disabled=$('recBoth').disabled=false}
$('recThis').onclick=()=>record([slot]);$('recBoth').onclick=()=>record(['A','B']);for(let i=1;i<11;i++)$('recGears').append(el('option',{value:i,textContent:i}));$('recGears').onchange=ev=>{glob.rec=+ev.target.value;push()};

// ---- A against B
const AIRS=['as built','none','turbo','supercharger'], onOff=v=>v?'on':'off';
function differences(){const a=slots.A,b=slots.B,out=[],add=(name,x,y,show=v=>v)=>{if(x!==y)out.push([name,String(show(x)),String(show(y))])};
  add('Engine',a.engine,b.engine,id=>engines.find(e=>e.id===id).name);add('Air',a.build.air,b.build.air,v=>AIRS[v]);add('Turbo valve',air(a).valve,air(b).valve,v=>['none','blow-off','flutter'][v]);add('Turbo size',a.build.size,b.build.size,v=>['standard','small','','big','two turbos'][v]);add('Supercharger',a.build.rotor,b.build.rotor,v=>['standard','roots','twin screw','centrifugal'][v+1]);add('Boost',a.build.boost,b.build.boost,percent);add('Gearbox',a.style,b.style,v=>['paddle','lever','automatic'][v]);add('Shifts by itself',a.auto,b.auto,onOff);add('Hard rev limiter',a.hard,b.hard,onOff);
  for(const s of SW)add(s.name,a.sw[s.k],b.sw[s.k],onOff);for(const x of AMS)add(x[1]+' amount',a.am[x[0]],b.am[x[0]],percent);for(const[k,n]of MIX)add(n,a.mix[k],b.mix[k],percent);EQ.forEach((n,i)=>add('Equalizer '+n,a.eq[i],b.eq[i],v=>v+' dB'));for(const p of PART)add(p[1],a.build[p[0]],b.build[p[0]],p[0]==='timing'?v=>v+'°':percent);
  add('Gears',ratios(a).map(r=>r.toFixed(2)).join(' '),ratios(b).map(r=>r.toFixed(2)).join(' '));add('Final drive',fin(a),fin(b),v=>v.toFixed(2));add('Shift up',a.gear.up,b.gear.up,percent);add('Shift down',a.gear.down,b.gear.down,percent);add('Pull',a.gear.pull,b.gear.pull,percent);add('Body',a.body,b.body,k=>BODIES[k].name);add('Wheels',a.wheels,b.wheels,v=>v?'big':'normal');return out}
function drawDiff(){const d=differences();$('diff').textContent=d.length?d.length+(d.length===1?' difference':' differences'):'A and B are the same';$('diffList').replaceChildren(...d.map(r=>el('tr',{},...r.map((t,i)=>el(i?'td':'th',{textContent:t})))));$('diffHead').textContent=d.length?'What differs between A and B':'A and B are the same. Change something, then press V to flip between them.';$('copy').textContent='Copy '+slot+' over '+other()}
$('copy').onclick=()=>change(()=>slots[other()]=structuredClone(cur()));

// ---- every change ever made, by round, with the presets
const lines={},groups=[];
const same=(a,b)=>JSON.stringify([a.sw,a.am])===JSON.stringify([b.sw,b.am]);
const roundButtons=[...Array(10).keys()].map(n=>{const p=setup({rounds:n}),b=el('button',{textContent:n?'Round '+n:'Original',onclick:()=>change(()=>{cur().sw={...p.sw};cur().am={...p.am}})});$('rounds').append(b);return{b,p}});
for(const r of[...D.rounds].reverse()){const all=el('input',{type:'checkbox',ariaLabel:'All of round '+r.n,onchange:()=>change(()=>r.sw.forEach(s=>cur().sw[s[0]]=all.checked?1:0))}),only=el('button',{textContent:'Only this',title:'Switch every other round off',onclick:()=>change(()=>{ALL.forEach(k=>cur().sw[k]=0);r.sw.forEach(s=>cur().sw[s[0]]=1)})});
  $('fixes').append(el('tr',{className:'round'},el('td',{},all),el('th',{colSpan:3,scope:'colgroup'},'Round '+r.n+': '+r.title,only)));groups.push({all,r});
  for(const[k,name,text]of r.sw){const box=el('input',{type:'checkbox',id:'sw-'+k,onchange:()=>change(()=>cur().sw[k]=box.checked?1:0)}),now=el('td'),tr=el('tr',{},el('td',{},box),el('td',{},el('label',{htmlFor:'sw-'+k,textContent:name})),el('td',{textContent:text}),now);lines[k]={box,tr,now};$('fixes').append(tr)}}
function drawChanges(){if(!$('changes').open)return;const s=cur();for(const x of SW){const p=lines[x.k],by=covered(x.k),why=has(x.need)?by&&'“'+by+'” replaces this':'needs '+NEEDS[x.need];p.box.checked=!!s.sw[x.k];p.tr.className=!s.sw[x.k]||why?'off':'';p.now.textContent=why||(s.sw[x.k]?'working':'off')}
  for(const{all,r}of groups){const n=r.sw.filter(x=>s.sw[x[0]]).length;all.checked=n===r.sw.length;all.indeterminate=n>0&&n<r.sw.length}roundButtons.forEach(({b,p})=>press(b,same(p,s)));wearRows.forEach(f=>f())}
// Two sliders that cover several of round 7's effects at once.
const wearRows=(()=>{const out=[],was=live;live=out;$('wear').append(...['wear','rattle'].map(k=>tune(k==='wear'?'All of round 7':'Its rattles, ticks and belt',k).make()));live=was;return out})();
