// The stage: road, weather and the car with its working parts. States arrive about 30 times a second; drawing runs a moment
// behind and blends between them.
const frames=[],still=matchMedia('(prefers-reduced-motion:reduce)').matches,puffs=[],drops=[...Array(90)].map(()=>[Math.random(),Math.random(),.5+Math.random()]);
let camera=null,turned=0,slipped=0,lastDraw=0,gasNow=0,spots={};
// Labels stay put while the car moves: [part, metres from the car's middle, share of the stage's height].
const LABELS=[['exhaust','Exhaust',-3.15,.50],['fuel','Fuel and wiring',-1.95,.17],['gearbox','Gearbox',-.25,.05],['engine','Engine',1.15,.05],['air','Turbo, supercharger',2.35,.24],['body','Wheels and body',3.35,.50],['road','Road',4.45,.64]];
const tags=Object.fromEntries(LABELS.map(([k,name])=>{const b=el('button',{className:'tag',textContent:name,onclick:()=>openPanel(k)});$('stage').append(b);return[k,b]}));
const view=()=>{const W=$('scene').clientWidth,H=$('scene').clientHeight;return{W,H,S:clamp(Math.min(H/2.95,W/8.2),52,170)*(slots.A&&cur().wheels?.84:1),cx:W*.47}};
function placeTags(){const{W,H,S,cx}=view();for(const[k,,dx,y]of LABELS){const t=tags[k],w=t.offsetWidth;t.style.left=clamp(cx+dx*S-w/2,6,W-w-6)+'px';t.style.top=Math.round(H*y)+'px'}}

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
  c.setTransform(dpr,0,0,dpr,0,0);drawBackdrop(c,W,H,S,x,weather);const g=d.h,left=d.i*.25,at=drawGround(c,W,H,S,X,Y,x,d,kind,weather);
  if(!still){if(d.state&&Math.random()<dt*(6+50*gasNow))puffs.push({x:x+partPlaces(body).exhaust[0]-.5,y:z+R+.02+lift-2.1*pitch,s:.07+.1*gasNow,a:.42,vx:-1.2-2*gasNow,vy:.3});if(kind>2&&d.kmh>15&&!d.air&&Math.random()<dt*(d.kmh*.5+d.spin))puffs.push({x:x-1.5,y:w[0]+.05,s:.12,a:.4,vx:-1-Math.random(),vy:.6+Math.random(),dust:1})}
  smoke(c,X,Y,S,dt,d,weather);
  const cy=Y(z+R),tilt=-Math.atan(pitch);turned+=d.kmh/3.6/R*dt;if(d.state)crank+=dt*(2+d.rpm*.004);if(!hand)slipped+=(d.kmh+d.spin)/3.6/R*dt;
  drawShadow(c,S,X,Y,x,at,(body.axles?.at(-1)??1.3)+.7,Math.max(0,z-(w[0]+w[1])/2+(d.air?.3:0)));c.save();c.translate(cx,cy);c.rotate(tilt);drawBody(c,body,S,lift);const p=drawParts(c,S,body,e,lift);c.restore();
  const axles=body.axles??[-1.3,1.3];if(big){c.strokeStyle='#4b3a31';c.lineWidth=.07*S;c.beginPath();for(const q of axles){c.moveTo(X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R));c.lineTo(X(x+q*.35),cy-(SILL+lift-.05)*S)}c.stroke();for(const q of axles){const x0=X(x+q),y0=Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R),y1=cy-(SILL+lift+.12)*S;for(const[width,color]of[[.075,'#1f1a17'],[.045,'#c08a2e']]){c.lineWidth=width*S;c.strokeStyle=color;c.beginPath();for(let k=0;k<=8;k++)c.lineTo(x0+(k%2?.07:-.07)*S,y0+(y1-y0)*k/8);c.stroke()}}}
  for(const q of axles)drawWheel(c,X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R),R*S,q<0?slipped:turned,big);
  if(panel==='body'){c.strokeStyle='#f3c433';c.lineWidth=4;for(const q of axles){c.beginPath();c.arc(X(x+q),Y(w[0]+(w[1]-w[0])*(q+1.3)/2.6+R),R*S,0,7);c.stroke()}}
  spots={};for(const k in p){const[px,py]=p[k],h=py+(k==='body'?0:lift);spots[k]=[cx+(px*Math.cos(tilt)+h*Math.sin(tilt))*S,cy+(px*Math.sin(tilt)-h*Math.cos(tilt))*S]}
  const ahead=(tags.road.offsetLeft+tags.road.offsetWidth/2-cx)/S;spots.road=[cx+ahead*S,Math.min(H-6,Y(g[clamp(Math.round((x+ahead-left)*4),0,g.length-1)]/100))];
  c.strokeStyle='#231e1a';c.lineWidth=1.5;c.beginPath();for(const k in tags){const g=tags[k],gx=g.offsetLeft+g.offsetWidth/2,gy=g.offsetTop+g.offsetHeight,[sx,sy]=spots[k];c.moveTo(gx,gy);c.lineTo(sx,sy);}c.stroke();c.fillStyle='#231e1a';for(const k in tags){c.beginPath();c.arc(...spots[k],3.5,0,7);c.fill()}
  weatherOver(c,W,H,S,d,dt,weather)}
// Clicking a part itself works like clicking its label.
$('scene').onclick=ev=>{const q=$('scene').getBoundingClientRect(),near=Object.entries(spots).map(([k,[x,y]])=>[Math.hypot(x-ev.clientX+q.left,y-ev.clientY+q.top),k]).sort((a,b)=>a[0]-b[0])[0];if(near&&near[0]<view().S*.55)openPanel(near[1]);else if(ev.clientY-q.top>view().H*.81)openPanel('road')};
