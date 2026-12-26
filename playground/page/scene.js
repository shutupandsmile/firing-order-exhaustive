// The stage: road, weather and the car with its working parts. States arrive about 30 times a second; drawing runs a moment
// behind and blends between them.
const frames=[],still=matchMedia('(prefers-reduced-motion:reduce)').matches,puffs=[],drops=[...Array(90)].map(()=>[Math.random(),Math.random(),.5+Math.random()]);
let camera=null,turned=0,slipped=0,lastDraw=0,gasNow=0,spots={};
const SOIL=['#8a6a45','#6b655c','#746c60','#8a6a45','#8f734d','#b98f56','#7a624b','#8a6a45'],SKY=[['#b9c0b0','#dcc79c'],['#7f8c8e','#a9ab9c'],['#97998c','#b5a78a'],['#aeb9bf','#dfe3e1'],['#b98f56','#d3a868']];
// Where each part sits on the car, in metres from the middle of the axle line, y up.
const partPlaces=b=>{const bay=b.bay??1.28,cab=b.bay?-.55:.30;return{engine:[bay,.62],air:[bay+(b.bay?.62:.66),.42],gearbox:[cab,.13],fuel:[-.62,.16],exhaust:[-1.75,.0],body:[1.3,-.05]}};
// Labels stay put while the car moves: [part, metres from the car's middle, share of the stage's height].
const LABELS=[['exhaust','Exhaust',-3.15,.50],['fuel','Fuel and wiring',-1.95,.17],['gearbox','Gearbox',-.25,.05],['engine','Engine',1.15,.05],['air','Turbo, supercharger',2.35,.24],['body','Wheels and body',3.35,.50],['road','Road',4.45,.64]];
const tags=Object.fromEntries(LABELS.map(([k,name])=>{const b=el('button',{className:'tag',textContent:name,onclick:()=>openPanel(k)});$('stage').append(b);return[k,b]}));
const view=()=>{const W=$('scene').clientWidth,H=$('scene').clientHeight;return{W,H,S:clamp(Math.min(H/2.95,W/8.2),52,170)*(slots.A&&cur().wheels?.84:1),cx:W*.47}};
function placeTags(){const{W,H,S,cx}=view();for(const[k,,dx,y]of LABELS){const t=tags[k],w=t.offsetWidth;t.style.left=clamp(cx+dx*S-w/2,6,W-w-6)+'px';t.style.top=Math.round(H*y)+'px'}}

function drawParts(c,S,b,e,lift){const a=air(),p=partPlaces(b),m=(x,y,w,h,r=.03)=>{c.beginPath();c.roundRect(x*S,-(y+h)*S,w*S,h*S,r*S);c.fill();c.stroke()},mark=(k,color)=>{c.fillStyle=color;const on=panel===k;c.strokeStyle=on?'#f3c433':'#231e1acc';c.lineWidth=on?4:1.5};
  c.save();c.translate(0,-lift*S);
  mark('fuel','#5d6b62');m(p.fuel[0]-.3,p.fuel[1]-.14,.6,.26,.07);
  c.save();c.translate(-.6*S,-.03*S);c.rotate(.02+.10*e[2]);mark('exhaust','#8a8073');m(-1.55,-.05,2.2,.08);m(-1.2,-.11,.62,.20,.06);c.restore();
  mark('gearbox','#7d776c');m(p.gearbox[0]-.32,p.gearbox[1]-.10,.42,.24,.05);m(p.gearbox[0]+.10,p.gearbox[1]-.15,.22,.33,.05);
  c.save();c.translate(p.engine[0]*S,-(p.engine[1]+.17*e[0])*S);c.rotate(.20*e[1]);const eg=eng(),n=eg.cyl>5?eg.cyl/2:eg.cyl,w=clamp(.17*n+.1,.5,.95);
  mark('air','#6d7f86');const ax=p.air[0]-p.engine[0];
  if(a.roots){m(-w*.36,.36,w*.72,.20,.05);c.fillStyle='#4c5a60';for(let i=0;i<4;i++)c.fillRect((-w*.30+i*w*.17)*S,-.53*S,.03*S,.14*S)}
  else{if(!a.turbo){c.globalAlpha=.45;c.setLineDash([5,5]);c.fillStyle='#0000'}c.beginPath();c.arc(ax*S,-(p.air[1]-p.engine[1])*S,.17*S,0,7);c.fill();c.stroke();if(a.turbo){c.fillStyle='#33413c';c.beginPath();c.arc(ax*S,-(p.air[1]-p.engine[1])*S,.07*S,0,7);c.fill()}c.globalAlpha=1;c.setLineDash([])}
  mark('engine','#9a9184');m(-w/2,-.30,w,.56);c.fillStyle='#c9bfae';for(let i=0;i<n;i++)m(-w/2+.05+i*(w-.1)/n,.26,(w-.1)/n*.7,.10,.02);c.fillStyle='#b5482a';c.fillRect(-w*.42*S,-.18*S,w*.84*S,.06*S);c.restore();
  c.restore();return p}

function weatherOver(c,W,H,S,d,dt,kind){if(!kind||kind===2||still)return;const fast=d.kmh/3.6*S;c.strokeStyle='#e8eef077';c.fillStyle=kind===3?'#ffffffcc':'#e6c48b66';c.lineWidth=1.2;
  for(const p of drops){p[1]+=dt*(kind===1?4.2:kind===3?.35:.05)*p[2];p[0]-=dt*(fast*.5+(kind===4?500:40))*p[2]/W;if(p[1]>1)p[1]=0;p[0]-=Math.floor(p[0]);const x=p[0]*W,y=p[1]*H;
    if(kind===1){c.beginPath();c.moveTo(x,y);c.lineTo(x+3+fast*.008,y-15);c.stroke()}else if(kind===4)c.fillRect(x,y,30*p[2],2);else{c.beginPath();c.arc(x,y,1.5*p[2]+.7,0,7);c.fill()}}
  if(kind===4){c.fillStyle='#b98f5533';c.fillRect(0,0,W,H)}}

function smoke(c,X,Y,S,dt,d,weather){for(let k=puffs.length;k--;){const p=puffs[k];p.x+=p.vx*dt;p.y+=p.vy*dt;p.s+=dt*.5;p.a-=dt*.45;if(p.a<=0||puffs.length>140&&k===0){puffs.splice(k,1);continue}c.globalAlpha=p.a;c.fillStyle=p.dust?(weather===3?'#f4f7f8':weather===2?'#6b523a':'#cdb182'):'#6f6a66';c.beginPath();c.arc(X(p.x),Y(p.y),p.s*S,0,7);c.fill()}c.globalAlpha=1}

function scene(t){requestAnimationFrame(scene);const cv=$('scene'),dpr=devicePixelRatio||1,{W,H,S,cx}=view();if(!W||document.hidden||frames.length<2)return;
  if(cv.width!==Math.round(W*dpr)||cv.height!==Math.round(H*dpr)){cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);placeTags()}
  const now=t-75;let i=frames.length-2;while(i>0&&frames[i].t>now)i--;const a=frames[i],b=frames[i+1],u=clamp((now-a.t)/Math.max(1,b.t-a.t),0,1.5),mix=(p,q)=>p+(q-p)*u;
  const d=b.d,far=Math.abs(d.x-a.d.x)>20,x=far?d.x:mix(a.d.x,d.x),z=mix(a.d.z,d.z),pitch=mix(a.d.p,d.p),w=[0,1].map(k=>mix(a.d.w[k],d.w[k])),e=[0,1,2].map(k=>mix(a.d.e[k],d.e[k])),dt=Math.min(.1,(t-lastDraw)/1000);lastDraw=t;
  const kind=glob.road.kind,weather=kind?glob.road.weather:0,s=cur(),body=BODIES[s.body],big=s.wheels>0,R=big?WHEEL.big:WHEEL.small,lift=big?WHEEL.lift:0,c=cv.getContext('2d');
  camera=camera===null||far?z:camera+(z-camera)*Math.min(1,dt*3.5);camera=clamp(camera,z-.9,z+.35);const X=m=>cx+(m-x)*S,Y=m=>H*.81-(m-camera)*S;
  c.setTransform(dpr,0,0,dpr,0,0);const sky=c.createLinearGradient(0,0,0,H*.75);sky.addColorStop(0,SKY[weather][0]);sky.addColorStop(1,SKY[weather][1]);c.fillStyle=sky;c.fillRect(0,0,W,H);
  for(const[share,color,high,tall]of[[.05,'#8d8a6e44',.50,26],[.14,'#7d765c55',.62,18]]){c.fillStyle=color;c.beginPath();c.moveTo(0,H);for(let p=0;p<=W+12;p+=12){const m=(p+x*S*share)/210;c.lineTo(p,H*high-tall*Math.sin(m)-tall*.5*Math.sin(m*2.3+1))}c.lineTo(W,H);c.fill()}
  const g=d.h,left=d.i*.25;c.beginPath();c.moveTo(X(left),H+400);for(let k=0;k<g.length;k++)c.lineTo(X(left+k*.25),Y(g[k]/100));c.lineTo(X(left+(g.length-1)*.25),H+400);c.fillStyle=weather===3?'#c9d0d2':weather===2?'#5d452f':SOIL[kind];c.fill();
  c.beginPath();for(let k=0;k<g.length;k++)c.lineTo(X(left+k*.25),Y(g[k]/100));c.lineWidth=weather===3?8:4;c.strokeStyle=panel==='road'?'#f3c433':weather===3?'#f7f9f9':weather===2?'#3f2d1d':weather===1?'#8b9a9f':'#5d452c';c.stroke();
  c.fillStyle='#231e1a30';for(let m=Math.ceil(left/4)*4;m<left+g.length*.25;m+=4){const k=Math.round((m-left)*4);if(k<g.length)c.fillRect(X(m),Y(g[k]/100)+12+(m*7%5)*5,14+m%3*5,4)}
  if(!still){if(d.state&&Math.random()<dt*(6+50*gasNow))puffs.push({x:x-2.15,y:z+R+.02+lift-2.1*pitch,s:.07+.1*gasNow,a:.42,vx:-1.2-2*gasNow,vy:.3});if(kind>2&&d.kmh>15&&!d.air&&Math.random()<dt*(d.kmh*.5+d.spin))puffs.push({x:x-1.5,y:w[0]+.05,s:.12,a:.4,vx:-1-Math.random(),vy:.6+Math.random(),dust:1})}
  smoke(c,X,Y,S,dt,d,weather);
  const cy=Y(z+R),tilt=-Math.atan(pitch);turned+=d.kmh/3.6/R*dt;slipped+=(d.kmh+d.spin)/3.6/R*dt;
  c.save();c.translate(cx,cy);c.rotate(tilt);drawBody(c,body,S,lift);const p=drawParts(c,S,body,e,lift);c.restore();
  const axles=body.axles??[-1.3,1.3];if(big){c.strokeStyle='#4b3a31';c.lineWidth=.07*S;c.beginPath();for(const q of axles){c.moveTo(X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R));c.lineTo(X(x+q*.35),cy-(SILL+lift-.05)*S)}c.stroke()}
  for(const q of axles)drawWheel(c,X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R),R*S,q<0?slipped:turned,big);
  if(panel==='body'){c.strokeStyle='#f3c433';c.lineWidth=4;for(const q of axles){c.beginPath();c.arc(X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R),R*S,0,7);c.stroke()}}
  spots={};for(const k in p){const[px,py]=p[k],h=py+(k==='body'?0:lift);spots[k]=[cx+(px*Math.cos(tilt)+h*Math.sin(tilt))*S,cy+(px*Math.sin(tilt)-h*Math.cos(tilt))*S]}
  const ahead=(tags.road.offsetLeft+tags.road.offsetWidth/2-cx)/S;spots.road=[cx+ahead*S,Math.min(H-6,Y(g[clamp(Math.round((x+ahead-left)*4),0,g.length-1)]/100))];
  c.strokeStyle='#231e1a';c.lineWidth=1.5;c.beginPath();for(const k in tags){const g=tags[k],gx=g.offsetLeft+g.offsetWidth/2,gy=g.offsetTop+g.offsetHeight,[sx,sy]=spots[k];c.moveTo(gx,gy);c.lineTo(sx,sy);}c.stroke();c.fillStyle='#231e1a';for(const k in tags){c.beginPath();c.arc(...spots[k],3.5,0,7);c.fill()}
  weatherOver(c,W,H,S,d,dt,weather)}
// Clicking a part itself works like clicking its label.
$('scene').onclick=ev=>{const q=$('scene').getBoundingClientRect(),near=Object.entries(spots).map(([k,[x,y]])=>[Math.hypot(x-ev.clientX+q.left,y-ev.clientY+q.top),k]).sort((a,b)=>a[0]-b[0])[0];if(near&&near[0]<view().S*.55)openPanel(near[1]);else if(ev.clientY-q.top>view().H*.81)openPanel('road')};
