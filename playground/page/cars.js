// Side views, drawn by hand as flat shapes: just enough to tell which car it is. Points are in a 515 x 280 box, nose to the right.
// c: middle between the axles, s: height of the sill, k: points per metre, shape: outline, paint: shapes cut off at that outline,
// glass: windows, over: parts that stick out.
const BODIES={
  hatch:{name:'Hatchback',c:258,s:194,base:'#c58a3a',shape:'62,190 60,140 82,120 112,72 285,70 335,120 440,132 458,150 456,188 330,194 190,194',paint:[['#8f5f26','55,164 462,164 462,196 55,196']],glass:['110,117 131,82 205,82 205,118','215,82 278,82 318,119 215,119'],over:[['#2b2829','440,168 464,168 464,184 440,184'],['#2b2829','54,168 74,168 74,184 54,184']]},
  pickup:{name:'Pickup',c:258,s:194,base:'#5d7a80',shape:'25,190 25,128 225,126 234,70 330,70 362,122 465,130 484,148 482,186 330,194 185,194',paint:[['#e5ddcc','20,150 486,150 486,164 20,164']],glass:['246,80 322,80 347,121 246,121'],over:[['#3f3a37','20,122 226,120 226,129 20,131'],['#8d8d88','470,168 490,168 490,182 470,182']]},
  coupe:{name:'Coupe',c:258,s:192,base:'#3f6f8f',shape:'28,186 30,150 70,130 150,122 215,86 285,86 345,127 470,150 488,168 484,186 330,192 185,192',paint:[['#e5ddcc','170,196 230,80 262,80 202,196']],glass:['165,121 218,93 244,93 244,123','253,93 283,93 326,125 253,123'],over:[['#2b2829','24,118 80,116 84,124 60,132 26,126']]},
  van:{name:'Van',c:258,s:196,base:'#b5b09f',shape:'30,190 30,58 46,52 335,54 352,62 388,118 470,128 482,150 480,188 330,196 185,196',paint:[['#7a4b34','25,140 486,140 486,158 25,158']],glass:['318,70 344,70 374,117 318,117'],over:[['#6b4538','60,44 290,44 290,52 60,52']]},
  muscle:{name:'Muscle coupe',c:255,s:193,base:'#35543f',shape:'20,186 22,140 60,128 150,122 200,85 285,85 330,125 460,132 482,150 480,185 330,193 180,193',paint:[['#1f2422','20,164 482,164 482,173 20,173'],['#1f2422','396,120 482,128 482,142 396,136']],glass:['172,122 206,92 238,92 238,124','246,92 280,92 312,124 246,124'],over:[['#8d8d88','474,166 490,166 490,180 474,180'],['#8d8d88','12,166 26,166 26,180 12,180']]}};
// Turns the point lists into paths. Runs once, after a pack has added its own cars.
function prepareBodies(){for(const b of Object.values(BODIES)){const p=t=>{const q=new Path2D;t.split(' ').forEach(s=>q.lineTo(...s.split(',')));q.closePath();return q};b.k??=92;b.outline=p(b.shape);for(const k of['paint','over','under'])b[k]=(b[k]??[]).map(([color,t])=>[color,p(t)]);b.windows=b.glass.map(p)}}
const WHEEL={small:.36,big:.52,lift:.27}, SILL=.12;       // metres; SILL is how far the sill sits above the axles

// Draws a body with the origin on the axle line, S pixels per metre, y down.
function drawBody(c,b,S,lift=0){c.save();c.scale(S/b.k,S/b.k);c.translate(-b.c,-b.s-(SILL+lift)*b.k);
  for(const[color,p]of b.under){c.fillStyle=color;c.fill(p)}
  c.fillStyle=b.base;c.fill(b.outline);c.save();c.clip(b.outline);for(const[color,p]of b.paint){c.fillStyle=color;c.fill(p)}
  c.fillStyle='#2a2423';for(const a of b.axles??[-1.3,1.3]){const x=b.c+a*b.k,w=.5*b.k,y=b.s-.34*b.k;c.beginPath();c.moveTo(x-w,b.s+4);c.lineTo(x-w*.62,y);c.lineTo(x+w*.62,y);c.lineTo(x+w,b.s+4);c.fill()}c.restore();
  c.fillStyle='#26323a';for(const w of b.windows)c.fill(w);for(const[color,p]of b.over){c.fillStyle=color;c.fill(p)}
  c.lineWidth=2;c.lineJoin='round';c.strokeStyle='#2a242399';c.stroke(b.outline);c.restore()}
function drawWheel(c,x,y,r,turn,big){c.save();c.translate(x,y);c.rotate(turn);c.fillStyle='#211d1b';c.beginPath();
  if(big)for(let i=0;i<36;i++){const a=i*Math.PI/18,q=i%2?r:r*.93;c.lineTo(q*Math.cos(a),q*Math.sin(a));c.lineTo(q*Math.cos(a+.17),q*Math.sin(a+.17))}else c.arc(0,0,r,0,7);c.fill();
  c.fillStyle='#a1968a';c.beginPath();c.arc(0,0,r*.5,0,7);c.fill();c.fillStyle='#4a433e';for(let i=0;i<5;i++){c.beginPath();c.arc(r*.3*Math.cos(i*1.257),r*.3*Math.sin(i*1.257),r*.085,0,7);c.fill()}c.beginPath();c.arc(0,0,r*.12,0,7);c.fill();c.restore()}
// A still picture for the car picker.
function carPicture(key){const b=BODIES[key],cv=el('canvas',{width:400,height:176}),c=cv.getContext('2d'),S=b.k<92?60:70;cv.setAttribute('aria-hidden','true');c.translate(200,176-WHEEL.small*S-6);drawBody(c,b,S);for(const a of b.axles??[-1.3,1.3])drawWheel(c,a*S,0,WHEEL.small*S,.3);return cv}
