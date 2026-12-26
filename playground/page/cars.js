// Side views, drawn by hand as flat shapes: just enough to tell which car it is. Points are in a 515 x 280 box, nose to the right.
// c: middle between the axles, s: height of the sill, k: points per metre, shape: outline, paint: shapes cut off at that outline,
// glass: windows, over: parts that stick out, under: parts behind the body, bars: racks and pipes as [color, width, line],
// lines: door edges, sign: text on the side as [text, x, y, size, color, slant], axles: where the wheels are, in metres from the
// middle, parts: where scene.js draws the engine and the rest, if the usual places do not fit.
const BODIES={
  hatch:{name:'Hatchback',c:258,s:194,base:'#c58a3a',shape:'62,190 60,140 82,120 112,72 285,70 335,120 440,132 458,150 456,188 330,194 190,194',paint:[['#8f5f26','55,164 462,164 462,196 55,196']],glass:['110,117 131,82 205,82 205,118','215,82 278,82 318,119 215,119'],over:[['#ecd06a','446,140 458,150 458,162 448,160'],['#b8321f','60,140 67,134 67,158 61,158'],['#2b2829','440,168 464,168 464,184 440,184'],['#2b2829','54,168 74,168 74,184 54,184']],lines:['210,118 208,186','320,122 334,150 326,186']},
  pickup:{name:'Pickup',c:258,s:194,base:'#5d7a80',shape:'25,190 25,128 225,126 234,70 330,70 362,122 465,130 484,148 482,186 330,194 185,194',paint:[['#e5ddcc','20,150 486,150 486,164 20,164']],glass:['246,80 322,80 347,121 246,121'],over:[['#ecd06a','470,136 482,148 482,162 470,160'],['#b8321f','25,134 32,134 32,158 25,158'],['#3f3a37','20,122 226,120 226,129 20,131'],['#8d8d88','470,168 490,168 490,182 470,182']],lines:['232,130 236,190','360,126 362,186']},
  coupe:{name:'Coupe',c:258,s:192,base:'#3f6f8f',shape:'28,186 30,150 70,130 150,122 215,86 285,86 345,127 470,150 488,168 484,186 330,192 185,192',paint:[['#e5ddcc','170,196 230,80 262,80 202,196']],glass:['165,121 218,93 244,93 244,123','253,93 283,93 326,125 253,123'],over:[['#ecd06a','470,152 485,166 484,174 470,170'],['#b8321f','29,150 38,146 38,164 29,166'],['#2b2829','24,118 80,116 84,124 60,132 26,126']],lines:['248,124 246,186','336,130 346,186']},
  van:{name:'Van',c:258,s:196,base:'#b5b09f',shape:'30,190 30,58 46,52 335,54 352,62 388,118 470,128 482,150 480,188 330,196 185,196',paint:[['#7a4b34','25,140 486,140 486,158 25,158']],glass:['318,70 344,70 374,117 318,117'],over:[['#ecd06a','470,132 481,150 481,164 470,162'],['#b8321f','30,140 37,140 37,166 30,166'],['#6b4538','60,44 290,44 290,52 60,52']],lines:['310,62 312,190','380,122 380,188','190,60 190,188']},
  muscle:{name:'Muscle coupe',c:255,s:193,base:'#35543f',shape:'20,186 22,140 60,128 150,122 200,85 285,85 330,125 460,132 482,150 480,185 330,193 180,193',paint:[['#1f2422','20,164 482,164 482,173 20,173'],['#1f2422','396,120 482,128 482,142 396,136']],glass:['172,122 206,92 238,92 238,124','246,92 280,92 312,124 246,124'],over:[['#ecd06a','470,142 482,150 482,162 470,160'],['#b8321f','21,144 30,142 30,160 21,160'],['#8d8d88','474,166 490,166 490,180 474,180'],['#8d8d88','12,166 26,166 26,180 12,180']],lines:['242,126 240,188','328,128 344,186']}};
// Turns the point lists into paths. Runs once, after a pack has added its own cars.
function prepareBodies(){for(const b of Object.values(BODIES)){const line=t=>{const q=new Path2D;t.split(' ').forEach(s=>q.lineTo(...s.split(',')));return q},p=t=>{const q=line(t);q.closePath();return q};
  b.k??=92;b.top=Math.min(...b.shape.split(' ').map(s=>+s.split(',')[1]));b.outline=p(b.shape);for(const k of['paint','over','under'])b[k]=(b[k]??[]).map(([color,t])=>[color,p(t)]);
  b.windows=new Path2D;for(const g of b.glass)b.windows.addPath(p(g));b.bars=(b.bars??[]).map(([color,w,t])=>[color,w,line(t)]);b.lines=(b.lines??[]).map(line);b.rust=rustSpots(b)}}
// Rust along the bottom edge. The name decides where, so a car always looks the same.
function rustSpots(b){let n=[...b.name].reduce((a,c)=>a*31+c.charCodeAt(0)|0,7);const any=()=>(n=Math.imul(n,1103515245)+12345|0,(n>>>8&0xffff)/65536),q=new Path2D;
  for(let i=0;i<34;i++){const x=20+any()*480,y=b.s-any()**2*52,r=2+any()*5;for(let k=0;k<6;k++)q[k?'lineTo':'moveTo'](x+Math.cos(k*1.05)*r*(1+any()*1.4),y+Math.sin(k*1.05)*r*(.5+any()*.6));q.closePath()}return q}
const WHEEL={small:.36,big:.52,lift:.27}, SILL=.12;       // metres; SILL is how far the sill sits above the axles

// Draws a body with the origin on the axle line, S pixels per metre, y down.
function drawBody(c,b,S,lift=0){c.save();c.scale(S/b.k,S/b.k);c.translate(-b.c,-b.s-(SILL+lift)*b.k);c.lineJoin=c.lineCap='round';
  const fill=([color,p])=>{c.fillStyle=color;c.fill(p)},shade=(stops,x0,y0,x1,y1)=>{const g=c.createLinearGradient(x0,y0,x1,y1);for(const[at,color]of stops)g.addColorStop(at,color);return g};
  b.under.forEach(fill);c.fillStyle=b.base;c.fill(b.outline);c.save();c.clip(b.outline);b.paint.forEach(fill);c.globalAlpha=.4;fill(['#6d3b22',b.rust]);c.globalAlpha=1;
  for(const[text,x,y,size,color,slant=0]of b.sign??[]){c.save();c.transform(1,0,-slant,1,x,y);c.font=`900 ${size}px Bahnschrift,"Arial Narrow",sans-serif`;c.textAlign='center';c.textBaseline='middle';c.fillStyle=color;c.fillText(text,0,0);c.restore()}
  c.fillStyle=shade([[0,'#fff4'],[.38,'#fff0'],[.6,'#0000'],[1,'#0006']],0,b.top,0,b.s);c.fill(b.outline);
  c.lineWidth=1.6;c.strokeStyle='#1a151277';for(const l of b.lines)c.stroke(l);
  for(const a of b.axles??[-1.3,1.3]){const x=b.c+a*b.k,w=.5*b.k,y=b.s-.34*b.k;c.beginPath();c.moveTo(x-w,b.s+9);c.lineTo(x-w*.62,y);c.lineTo(x+w*.62,y);c.lineTo(x+w,b.s+9);c.fillStyle='#1d1817';c.fill();c.lineWidth=4;c.strokeStyle='#0005';c.stroke()}c.restore();
  c.fillStyle=shade([[0,'#4d626c'],[1,'#1c262c']],0,b.top,0,b.top+.6*b.k);c.fill(b.windows);c.save();c.clip(b.windows);c.fillStyle='#ffffff26';c.beginPath();for(let x=60;x<520;x+=88){c.moveTo(x,b.s);c.lineTo(x+110,b.top);c.lineTo(x+130,b.top);c.lineTo(x+20,b.s);c.moveTo(x+28,b.s);c.lineTo(x+138,b.top);c.lineTo(x+144,b.top);c.lineTo(x+34,b.s)}c.fill();c.restore();
  c.lineWidth=1.6;c.strokeStyle='#1a1512aa';c.stroke(b.windows);c.lineWidth=2;c.strokeStyle='#2a2423aa';c.stroke(b.outline);
  for(const[color,w,l]of b.bars){c.strokeStyle='#1a1512aa';c.lineWidth=w+2;c.stroke(l);c.strokeStyle=color;c.lineWidth=w;c.stroke(l)}
  c.lineWidth=1.2;c.strokeStyle='#1a151299';for(const o of b.over){fill(o);c.stroke(o[1])}c.restore()}
function drawWheel(c,x,y,r,turn,big){const disc=(q,color)=>{c.fillStyle=color;c.beginPath();c.arc(0,0,r*q,0,7);c.fill()},ring=(q,width,color)=>{c.strokeStyle=color;c.lineWidth=r*width;c.beginPath();c.arc(0,0,r*q,0,7);c.stroke()};
  const lugs=(n,out,into,w,color)=>{c.fillStyle=color;c.beginPath();for(let i=0;i<n;i++){const a=i*2*Math.PI/n;c.moveTo(r*into*Math.cos(a),r*into*Math.sin(a));c.lineTo(r*out*Math.cos(a),r*out*Math.sin(a));c.lineTo(r*out*Math.cos(a+w),r*out*Math.sin(a+w));c.lineTo(r*into*Math.cos(a+w*.8),r*into*Math.sin(a+w*.8))}c.fill()};
  c.save();c.translate(x,y);c.save();c.rotate(turn);
  if(big){disc(.93,'#1d1917');lugs(22,1,.7,.17,'#2b2623');ring(.7,.03,'#37312d')}else{disc(1,'#1d1917');lugs(40,1,.93,.09,'#35302c');ring(.8,.035,'#37312d')}
  disc(.6,'#2a2522');disc(.56,'#b5aa9b');disc(.48,'#8a8075');ring(.52,.015,'#6a6157');
  c.fillStyle='#2a2522';for(let i=0;i<5;i++){c.rotate(1.2566);c.beginPath();c.moveTo(r*.17,-r*.045);c.lineTo(r*.4,-r*.13);c.quadraticCurveTo(r*.46,0,r*.4,r*.13);c.lineTo(r*.17,r*.045);c.fill()}
  disc(.17,'#a79c8d');c.fillStyle='#4a433e';for(let i=0;i<5;i++){c.rotate(1.2566);c.beginPath();c.arc(r*.11,0,r*.022,0,7);c.fill()}disc(.055,'#5e564e');c.restore();
  // Light from above stays put while the wheel turns.
  const g=c.createLinearGradient(0,-r,0,r);g.addColorStop(0,'#ffffff30');g.addColorStop(.45,'#ffffff00');g.addColorStop(1,'#00000059');c.fillStyle=g;c.beginPath();c.arc(0,0,r*(big?.93:1),0,7);c.fill();c.restore()}
// A still picture for the car picker.
function carPicture(key){const b=BODIES[key],cv=el('canvas',{width:400,height:176}),c=cv.getContext('2d'),S=b.k<92?60:70;cv.setAttribute('aria-hidden','true');c.translate(200,176-WHEEL.small*S-6);drawBody(c,b,S);for(const a of b.axles??[-1.3,1.3])drawWheel(c,a*S,0,WHEEL.small*S,.3);return cv}
