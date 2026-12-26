// What each engine looks like: [layout, color of the valve cover, intake]. Engines that are not listed are drawn by their
// number of cylinders. A pack can add its own as `motors`.
const MOTORS={0:['v','#c8502c','filter'],agg:['v','#2f2b28','filter'],1:['v','#b8321f','box'],2:['v','#b02418','box'],3:['v','#2f2b28','box'],4:['v','#8e2f25','box'],5:['v','#2f2b28','stacks'],6:['flat','#4a4541','fan'],
  7:['line','#8d959a','box'],8:['line','#b8321f','box'],9:['line','#b8321f','box'],10:['flat','#3f6f8f','box'],11:['rotary','#9aa1a3','stacks'],12:['twin','#b9b0a2'],13:['line','#2f2b28','stacks'],14:['single','#c8502c'],15:['line','#c9a23a','box'],
  16:['radial','#4a4541'],17:['v','#2f2b28','box'],18:['cushion','#d9869a'],19:['line','#2f2b28','box'],20:['v','#2f6aa0','filter'],21:['v','#c8502c','filter'],22:['v','#2f2b28','box'],
  aircooled:['flat','#4a4541','fan'],fartcan:['line','#b8321f','filter'],flathead:['line','#4a4541','filter'],tractor:['flat','#55813f','filter'],smoker:['bike','#4f7a8c','stacks'],flattwin:['flat','#8d959a','fan'],oldbike:['bike','#c9a23a','stacks'],monster:['twin','#b9b0a2'],duke:['bike','#d9702b','box'],...PACK.motors};
const motorOf=e=>MOTORS[e.id]??[e.cyl>5?'v':'line','#b5482a','box'];

// Drawing tools in metres, y up. Shapes are lit from above and get an outline.
function brush(c,S){const b={edge:'#1f1a17dd',wide:1.5,color:'',
  mark(on,color){b.color=color;b.edge=on?'#f3c433':'#1f1a17dd';b.wide=on?2.6:1.5;c.lineWidth=b.wide;c.strokeStyle=b.edge},
  paint(y,h,to=b.color){c.fillStyle=to;c.fill();const g=c.createLinearGradient(0,-(y+h)*S,0,-y*S);g.addColorStop(0,'#ffffff55');g.addColorStop(.35,'#ffffff00');g.addColorStop(1,'#00000066');c.fillStyle=g;c.fill();c.lineWidth=b.wide;c.strokeStyle=b.edge;c.stroke()},
  box(x,y,w,h,r=.03,to){c.beginPath();c.roundRect(x*S,-(y+h)*S,w*S,h*S,r*S);b.paint(y,h,to)},
  shape(pts,to){const ys=pts.map(p=>p[1]),y=Math.min(...ys);c.beginPath();for(const[px,py]of pts)c.lineTo(px*S,-py*S);c.closePath();b.paint(y,Math.max(...ys)-y,to)},
  line(pts,width,to){c.beginPath();for(const[px,py]of pts)c.lineTo(px*S,-py*S);c.lineJoin=c.lineCap='round';c.strokeStyle=b.edge;c.lineWidth=width*S+b.wide*1.6;c.stroke();c.strokeStyle=to;c.lineWidth=width*S;c.stroke()},
  disc(x,y,r,to){c.beginPath();c.arc(x*S,-y*S,r*S,0,7);b.paint(y-r,2*r,to)},
  rib(x,y,h,to='#0004',w=.018){c.fillStyle=to;c.fillRect(x*S,-(y+h)*S,Math.max(1,w*S),h*S)},
  turn(x,y,angle,draw){c.save();c.translate(x*S,-y*S);c.rotate(angle);draw();c.restore()},
  blades(x,y,r,n,angle,to){b.turn(x,y,angle,()=>{c.fillStyle=to;for(let i=0;i<n;i++){c.rotate(2*Math.PI/n);c.beginPath();c.moveTo(0,0);c.quadraticCurveTo(r*.55*S,-r*.4*S,r*S,r*.1*S);c.lineTo(r*.3*S,r*.17*S);c.fill()}})},
  // A cylinder with cooling fins, standing on y.
  finned(x,y,w,h,to){b.box(x-w/2,y,w,h,.015,to);for(let k=1;k<6;k++){c.fillStyle='#0005';c.fillRect((x-w/2-.012)*S,-(y+h*k/6)*S,(w+.024)*S,Math.max(1,.012*S))}}};return b}

// Every layout draws itself around 0,0 and says how long it is, how high the intake sits and whether it has a belt.
const LAYOUTS={
  line(b,n,cover,diesel){const w=clamp(.17*n+.1,.3,.98),top=diesel?.31:.28;b.shape([[-w*.4,-.2],[w*.4,-.2],[w*.32,-.34],[-w*.24,-.34]],'#55504a');b.box(-w/2,-.23,w,.3,.03,diesel?'#6f7468':'#8f877b');
    for(let i=0;i<n;i++)b.rib(-w/2+(i+.9)*w/n,-.21,.25);
    if(diesel){b.box(-w*.32,-.17,w*.5,.1,.02,'#a39b8d');for(let i=0;i<n;i++){const x=-w/2+(i+.5)*w/n;b.line([[-w*.27+i*w*.4/n,-.07],[-w*.27+i*w*.4/n,.0],[x,.04],[x,.13]],.008,'#d2cabb')}}
    else for(let i=0;i<n;i++){const x=-w/2+(i+.5)*w/n;b.line([[x,.06],[x-.02,-.04],[x-.09,-.12]],.035,'#a8644a')}
    b.box(-w/2+.01,.06,w-.02,.12,.02,'#b0a696');
    if(diesel)for(let i=0;i<n;i++)b.box(-w/2+.02+i*w/n,.18,w/n-.04,.13,.03,cover);else{b.box(-w/2+.02,.18,w-.04,.1,.045,cover);for(let i=0;i<n;i++)b.rib(-w/2+(i+.5)*w/n,.2,.06,'#ffffff44')}
    if(diesel){b.box(w/2+.08,-.2,.03,.4,.01,'#c9bfae');b.rib(w/2+.02,-.01,.02,'#26211e',.06)}
    return{w,top,belt:1}},
  v(b,n,cover,diesel){const k=Math.max(1,n/2),w=clamp(.17*k+.1,.44,.98);b.box(-w/2+.05,.17,w-.04,.1,.03,'#5e574f');b.box(-w*.37,.12,w*.74,.15,.02,'#a8a094');
    b.shape([[-w*.42,-.2],[w*.42,-.2],[w*.32,-.34],[-w*.26,-.34]],'#55504a');b.box(-w/2+.02,-.24,w-.04,.22,.03,diesel?'#6f7468':'#8f877b');b.shape([[-w/2,-.06],[w/2,-.06],[w/2-.02,.07],[-w/2+.02,.07]],'#b0a696');
    for(let i=0;i<k;i++){const x=-w/2+(i+.5)*w/k;b.line([[x,-.01],[x+.02,-.09],[x-.05,-.16],[-w*.3,-.2]],.034,'#a8644a')}b.line([[-w*.3,-.2],[-w*.5,-.24]],.055,'#a8644a');
    b.shape([[-w/2+.01,.05],[w/2-.01,.05],[w/2-.05,.19],[-w/2+.05,.19]],cover);for(let i=0;i<k*2;i++)b.rib(-w/2+.08+i*(w-.16)/(k*2-1)-.006,.08,.08,'#ffffff3a',.012);return{w,top:.27,belt:1}},
  flat(b,n,cover,diesel,intake){const k=Math.max(1,n/2),w=.2*k+.14,air=intake==='fan';for(let i=0;i<k;i++){const x=-w/2+(i+.5)*w/k;b.line([[x,-.02],[x,.08],[x*.6,.15]],.045,'#b0a696')}
    b.box(-w/2,-.27,w,.28,.04,'#8f877b');if(air)for(let i=0;i<k;i++)b.finned(-w/2+(i+.5)*w/k,-.12,w/k*.8,.13,'#a39b8d');
    b.box(-w/2+.02,air?-.25:-.22,w-.04,air?.12:.19,.05,cover);for(let i=0;i<=k;i++)for(const y of air?[-.19]:[-.18,-.07])b.disc(clamp(-w/2+.05+i*(w-.1)/k,-w/2+.05,w/2-.05),y,.012,'#c9bfae');
    b.line([[w*.3,-.27],[w*.1,-.32],[-w*.6,-.33]],.05,'#a8644a');
    if(air){b.box(-w*.34,.1,w*.74,.1,.04,'#4a4541');b.disc(-w*.33,.12,.15,'#8d959a');b.disc(-w*.33,.12,.12,'#26211e');b.blades(-w*.33,.12,.115,9,crank*1.4,'#c9bfae');b.disc(-w*.33,.12,.03,'#8d959a')}return{w,top:air?.2:.17,belt:!air}},
  rotary(b,n,cover){for(const x of[-.18,.18]){const ring=(R,e)=>[...Array(48)].map((_,i)=>{const q=i*Math.PI/24;return[x+e*Math.cos(3*q)*.6+R*Math.cos(q)*.95,e*Math.sin(3*q)*.6+R*1.2*Math.sin(q)-.05]});
      b.shape(ring(.19,.012),cover);b.shape(ring(.145,.022),'#26211e');const spin=crank*.5+(x>0?Math.PI/3:0);b.shape([...Array(24)].map((_,i)=>{const q=i*Math.PI/12,r=.112+.014*Math.cos(3*q);return[x+r*Math.cos(q-spin),-.05+r*Math.sin(q-spin)]}),'#b5aa9b');b.disc(x,-.05,.035,'#6d665d')}
    b.line([[-.1,-.26],[-.3,-.31],[-.5,-.31]],.06,'#a8644a');return{w:.72,top:.2,belt:0,n:2}},
  bike(b,n,cover){const w=.15*n+.08;b.box(-w/2-.02,-.3,w+.04,.2,.07,'#8f877b');b.disc(-w*.28,-.2,.07,'#b0a696');for(let i=0;i<n;i++){const x=-w/2+(i+.5)*w/n;b.finned(x,-.12,w/n*.82,.22,'#a39b8d');b.line([[x,.02],[x-.03,-.12],[x-.07,-.33]],.03,'#c9bfae')}b.box(-w/2,.1,w,.09,.03,cover);return{w,top:.18,n}},
  twin(b,n,cover){b.line([[-.1,.08],[-.24,-.1],[-.55,-.24]],.05,'#c9bfae');b.line([[.16,.08],[.12,-.2],[-.5,-.31]],.05,'#c9bfae');b.box(-.3,-.32,.56,.2,.08,'#8f877b');
    for(const a of[-.4,.4])b.turn(0,-.2,a,()=>{b.finned(0,.1,.17,.24,'#a39b8d');b.box(-.1,.34,.2,.08,.035,cover)});b.disc(.02,-.2,.11,'#b0a696');b.disc(.02,-.2,.05,'#8f877b');b.disc(0,.1,.075,'#4a4541');b.disc(0,.1,.045,'#b9b0a2');return{w:.5,top:0}},
  single(b,n,cover){b.shape([[.1,.02],[.24,-.06],[.2,-.3],[0,-.35],[-.3,-.28],[-.48,-.13],[-.56,-.1],[-.56,-.13],[-.44,-.22],[-.28,-.38],[.03,-.42],[.28,-.34],[.31,-.03],[.12,.08]],'#a8644a');b.box(-.24,-.27,.4,.2,.08,'#8f877b');b.finned(.02,-.08,.2,.24,'#a39b8d');b.box(-.07,.16,.18,.06,.02,cover);b.line([[.02,.22],[.02,.27]],.03,'#ece7dd');
    b.box(-.2,.02,.12,.08,.02,'#b0a696');b.disc(-.25,.06,.065,'#4a4541');b.disc(-.12,-.17,.07,'#b0a696');b.blades(-.12,-.17,.06,3,crank,'#4a433e');return{w:.4,top:0}},
  radial(b,n,cover){for(let i=0;i<n;i++)b.turn(0,-.03,i*2*Math.PI/n,()=>{b.finned(0,.1,.1,.17,'#a39b8d');b.box(-.055,.27,.11,.045,.02,cover)});b.disc(0,-.03,.14,'#8d959a');b.disc(0,-.03,.09,'#b0a696');
    for(let i=0;i<3;i++)b.turn(0,-.03,crank*.6+i*2.0944,()=>b.shape([[-.02,.04],[-.04,.2],[-.03,.44],[.02,.45],[.035,.2],[.02,.04]],'#5d4a3a'));b.disc(0,-.03,.045,'#c9a23a');return{w:.6,top:0}},
  cushion(b,n,cover){const f=.02*Math.sin(crank*9),puff=.17+.012*Math.sin(crank*3);b.shape([[.2,.0],[.44,.07+f],[.45,.02+f*.4],[.2,-.07]],'#b5647a');b.shape([[.2,-.05],[.45,-.03-f*.4],[.44,-.08-f],[.2,-.14]],'#b5647a');
    b.shape([...Array(40)].map((_,i)=>{const q=i*Math.PI/20;return[-.06+.3*Math.cos(q),-.06+puff*Math.sin(q)]}),cover);b.line([[-.24,.0],[-.16,.05],[-.04,.07]],.018,'#f3c3cf');return{w:.5,top:0}}};

function drawMotor(b,e,a,panelOn){const[layout,cover,intake]=motorOf(e);b.mark(panelOn,'#8f877b');const m=LAYOUTS[layout](b,e.cyl,cover,e.diesel,intake),{w,top}=m,px=w/2+.035,n=m.n??(layout==='line'?e.cyl:Math.max(1,Math.round(e.cyl/2)));
  if(m.belt){const low=layout==='flat'?-.17:-.14,high=layout==='flat'?.04:.12;b.line([[px-.05,low],[px-.03,high],[px+.03,high],[px+.05,low]],.012,'#26211e');for(const[y,r]of[[low,.085],[high,.05]]){b.disc(px,y,r,'#6d665d');b.blades(px,y,r*.75,3,crank*.085/r,'#26211e')}}
  if(!top||a.roots)return m;
  if(intake==='filter'){b.box(-w*.12,top,w*.24,.06,.01,'#b0a696');b.box(-w*.3,top+.05,w*.6,.085,.035,'#4a4541');b.box(-w*.33,top+.13,w*.66,.028,.012,'#c9bfae')}
  else if(intake==='stacks')for(let i=0;i<n;i++){const x=-w/2+(i+.5)*w/n,q=Math.min(.05,w/n*.4);b.shape([[x-q*.55,top],[x+q*.55,top],[x+q*.6,top+.07],[x+q,top+.12],[x-q,top+.12],[x-q*.6,top+.07]],'#c9bfae')}
  else if(intake==='box'){for(let i=0;i<n;i++)b.box(-w/2+.06+i*(w-.12)/n,top-.01,(w-.12)/n*.55,.05,.01,'#b0a696');b.box(-w*.4,top+.03,w*.78,.085,.035,e.diesel?'#5d6b62':'#8d959a');b.disc(w*.4,top+.072,.036,'#4a4541')}
  return m}
