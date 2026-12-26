// The land behind the car and the road below it. Anything scattered about is placed by its position along the road,
// so it stays put while the car drives past.
const SKY=[['#b9c0b0','#e6cfa0'],['#7f8c8e','#a9ab9c'],['#97998c','#b5a78a'],['#aeb9bf','#dfe3e1'],['#b98f56','#d3a868']];
const DIRT=['#94714a','#7f6748','#7f6748','#8d7452','#97764f','#c49a5e','#7d674f','#8f6d47'], LAND=['#8d8a6e','#7d8078','#7f7a66','#c3cbcd','#b08a56'];
const chance=(n,k)=>{const v=Math.sin(n*127.1+k*311.7)*43758.5453;return v-Math.floor(v)};
const scatter=(from,to,step,share,draw)=>{for(let n=Math.floor(from/step);n<=to/step;n++)if(chance(n,step*7)<share)draw((n+chance(n,1))*step,n)};

function drawBackdrop(c,W,H,S,x,weather){const sky=c.createLinearGradient(0,0,0,H*.75);sky.addColorStop(0,SKY[weather][0]);sky.addColorStop(1,SKY[weather][1]);c.fillStyle=sky;c.fillRect(0,0,W,H);
  if(weather===0||weather===4){c.fillStyle='#fff3cf66';c.beginPath();c.arc(W*.8,H*.2,H*.075,0,7);c.fill();c.fillStyle='#fff3cf2e';c.beginPath();c.arc(W*.8,H*.2,H*.12,0,7);c.fill()}
  c.fillStyle=LAND[weather];c.globalAlpha=.38;let off=x*S*.02;scatter(off-300,off+W+300,260,.75,(p,n)=>{const w=70+chance(n,2)*110,h=H*(.07+chance(n,3)*.12),y=H*.56,q=p-off;c.beginPath();c.moveTo(q-w,y);c.lineTo(q-w*.62,y-h*.45);c.lineTo(q-w*.5,y-h);c.lineTo(q+w*.35,y-h*.94);c.lineTo(q+w*.52,y-h*.5);c.lineTo(q+w,y);c.fill()});
  for(const[share,alpha,high,tall]of[[.05,.55,.53,22],[.14,.8,.63,16]]){c.globalAlpha=alpha;c.beginPath();c.moveTo(0,H);for(let p=0;p<=W+12;p+=12){const m=(p+x*S*share)/210;c.lineTo(p,H*high-tall*Math.sin(m)-tall*.5*Math.sin(m*2.3+1))}c.lineTo(W,H);c.fill()}
  c.globalAlpha=.5;off=x*S*.3;const top=H*.36,foot=H*.72;c.strokeStyle='#4b433a';c.fillStyle='#4b433a';for(let n=Math.floor(off/430)-1;n*430<off+W+430;n++){const q=n*430-off;c.lineWidth=3;c.beginPath();c.moveTo(q,foot);c.lineTo(q+3,top);c.moveTo(q-15,top+9);c.lineTo(q+20,top+8);c.stroke();c.lineWidth=1;for(const k of[-13,18]){c.beginPath();c.moveTo(q+k,top+8);c.quadraticCurveTo(q+k+215,top+38,q+k+430,top+8);c.stroke()}}
  off=x*S*.45;c.globalAlpha=.55;scatter(off-40,off+W+40,75,.55,(p,n)=>{const q=p-off,r=5+chance(n,2)*9;c.beginPath();c.ellipse(q,H*.73,r*1.6,r,0,0,7);c.ellipse(q+r,H*.735,r*1.1,r*.7,0,0,7);c.fill()});c.globalAlpha=1}

// x is the car's place, X and Y turn metres into pixels, d is the newest state with the road heights around the car.
function drawGround(c,W,H,S,X,Y,x,d,kind,weather){
  const g=d.h,left=d.i*.25,at=m=>{const k=clamp((m-left)*4,0,g.length-1),i=Math.floor(k);return(g[i]+((g[i+1]??g[i])-g[i])*(k-i))/100};
  const from=x-(X(x)+40)/S,to=x+(W-X(x)+40)/S,snow=weather===3,mud=weather===2,paved=kind===1||kind===2,dirt=snow?'#c9d0d2':mud?'#5d452f':DIRT[kind];
  const run=(drop,wave=0)=>{c.lineTo(X(from),Y(at(from)-drop));for(let k=0;k<g.length;k++){const m=left+k*.25;if(m>from&&m<to)c.lineTo(X(m),Y(g[k]/100-drop-wave*Math.sin(m*.9+drop*9)))}c.lineTo(X(to),Y(at(to)-drop))};
  const fill=(drop,color)=>{c.beginPath();run(drop);c.lineTo(W+60,H+400);c.lineTo(-60,H+400);c.closePath();c.fillStyle=color;c.fill()},stroke=(drop,width,color,wave)=>{c.beginPath();run(drop,wave);c.lineWidth=width;c.strokeStyle=color;c.stroke()};
  c.lineJoin='round';fill(0,dirt);
  for(const[drop,alpha]of[[.34,.13],[.7,.16],[1.15,.2]]){c.globalAlpha=alpha;c.beginPath();run(drop,.05);c.lineTo(W+60,H+400);c.lineTo(-60,H+400);c.closePath();c.fillStyle='#1f1206';c.fill()}c.globalAlpha=1;
  scatter(from,to,.22,.5,(m,n)=>{const r=.02+chance(n,2)**2*.075,y=at(m)-.2-chance(n,3)*1.5;c.fillStyle=chance(n,4)<.5?'#ffffff2b':'#1f12062e';c.beginPath();c.ellipse(X(m),Y(y),r*S*1.3,r*S*.8,chance(n,5)*3,0,7);c.fill()});
  if(paved){c.save();c.beginPath();run(0);for(let k=g.length;k--;){const m=left+k*.25;if(m>from&&m<to)c.lineTo(X(m),Y(g[k]/100-.2))}c.lineTo(X(from),Y(at(from)-.2));c.closePath();c.fillStyle=kind===1?'#55534f':'#625c55';c.fill();c.restore();stroke(.24,.08*S,'#a3947a');
    if(!snow&&!mud){c.lineWidth=.045*S;c.strokeStyle='#e8dfc6';for(let n=Math.floor(from/3);n*3<to;n++)if(kind===1||chance(n,6)<.6){c.beginPath();for(let q=0;q<=1.5;q+=.25)c.lineTo(X(n*3+q),Y(at(n*3+q)-.06));c.stroke()}}
    if(kind===2){c.lineWidth=1.8;c.strokeStyle='#2a2522';scatter(from,to,.55,.6,(m,n)=>{c.beginPath();c.moveTo(X(m),Y(at(m)));c.lineTo(X(m+.05-chance(n,2)*.1),Y(at(m)-.07));c.lineTo(X(m+.08-chance(n,3)*.16),Y(at(m)-.19));c.stroke()})}}
  else stroke(.05,.1*S,snow?'#e9eeef':mud?'#4a3422':'#ffffff1f');
  if(!snow){if(kind===3||kind===6)scatter(from,to,kind===3?.11:.34,.7,(m,n)=>{const r=(kind===3?.018:.045)+chance(n,2)**2*(kind===3?.025:.1);c.fillStyle=['#b3a68f','#8b8070','#6f6558'][Math.floor(chance(n,3)*3)];c.beginPath();c.ellipse(X(m),Y(at(m)+(kind===3?r*.3:-r*.35)),r*S*1.2,r*S*.85,0,0,7);c.fill()});
    if(kind===5){c.lineWidth=1.5;c.strokeStyle='#8f6a3866';for(const drop of[.12,.2,.29])stroke(drop,1.5,'#8f6a3855',.04)}
    if(!paved&&kind!==5||kind===2)scatter(from,to,.8,mud?.2:.42,(m,n)=>{const y=Y(at(m)),t=(.09+chance(n,2)*.16)*S;c.lineWidth=1.8;c.strokeStyle=chance(n,3)<.5?'#7d7440':'#9a8648';c.beginPath();for(const q of[-.7,-.25,.2,.65]){c.moveTo(X(m)+q*3,y+1);c.quadraticCurveTo(X(m)+q*5,y-t*.6,X(m)+q*t*.8,y-t*(1-.35*Math.abs(q)))}c.stroke()})}
  if(snow)stroke(-.01,.07*S,'#f7f9f9');else stroke(0,3,mud?'#3f2d1d':weather===1?'#8b9a9f':paved?'#38332f':'#5d452c');
  if(panel==='road')stroke(0,4,'#f3c433');return at}

// A soft shadow on the road below the car. It fades when the car is in the air.
function drawShadow(c,S,X,Y,x,at,half,height){c.lineCap='round';for(const[share,width]of[[1,7]]){c.beginPath();for(let q=-half*share;q<=half*share;q+=.2)c.lineTo(X(x+q),Y(at(x+q)-.03));c.lineWidth=width;c.strokeStyle=`rgba(20,14,10,${clamp(.3-height*.5,.05,.3)})`;c.stroke()}c.lineCap='butt'}
