// The parts you can click, drawn over the car.
// Where each part sits on the car, in metres from the middle of the axle line, y up.
const partPlaces=b=>{const bay=b.bay??1.28,cab=b.bay?.05:.30;return{engine:[bay,.62],air:[bay+(b.bay?.62:.66),.42],gearbox:[cab,.13],fuel:[-.62,.16],exhaust:[-1.75,.0],body:[b.axles?.at(-1)??1.3,-.05],...b.parts}};
let crank=0;                                             // turns the pulleys and the turbo

// S pixels per metre, b the body, e how the engine moves on its mounts.
function drawParts(c,S,b,e,lift){const a=air(),p=partPlaces(b),eg=eng(),q=brush(c,S),mark=(k,color)=>q.mark(panel===k,color);
  c.save();c.translate(0,-lift*S);

  mark('','');q.line([[p.gearbox[0]-.3,p.gearbox[1]],[(b.axles?.[0]??-1.3)+.1,-.06]],.045,'#5b544d');
  const[fx,fy]=p.fuel;mark('fuel','#5d6b62');q.box(fx-.3,fy-.14,.6,.26,.07);for(const s of[-.2,.17]){q.rib(fx+s,fy-.14,.26,'#2f3832');q.rib(fx+s+.018,fy-.14,.26,'#ffffff22')}q.box(fx-.04,fy+.12,.1,.035,.01,'#8f3a2a');

  c.save();c.translate((p.exhaust[0]+1.15)*S,-.03*S);c.rotate(.02+.10*e[2]);mark('exhaust','#8a8073');q.line([[-1.52,-.01],[.65,-.01]],.055,'#8d7f70');
  q.box(-1.2,-.11,.62,.2,.07);for(const s of[-1.14,-.67])q.rib(s,-.11,.2);q.box(-1.02,-.055,.26,.08,.02,'#7a5a43');q.box(-1.62,-.055,.16,.09,.015,'#b3a898');q.rib(-1.62,-.028,.05,'#1f1a17',.03);c.restore();

  const[gx,gy]=p.gearbox;mark('gearbox','#857c71');q.shape([[gx+.08,gy-.1],[gx+.08,gy+.12],[gx+.26,gy+.19],[gx+.34,gy+.19],[gx+.34,gy-.17],[gx+.26,gy-.17]]);q.box(gx-.24,gy-.10,.34,.23,.04);
  q.box(gx-.34,gy-.055,.11,.13,.02,'#6f675e');for(let i=0;i<4;i++)q.rib(gx-.19+i*.07,gy-.08,.18);q.box(gx-.1,gy+.13,.08,.04,.01,'#5f574f');

  c.save();c.translate(p.engine[0]*S,-(p.engine[1]+.17*e[0])*S);c.rotate(.20*e[1]);const ax=p.air[0]-p.engine[0],ay=p.air[1]-p.engine[1];
  if(a.turbo&&!a.roots){mark('air','');q.line([[ax-.06,ay+.13],[ax-.1,.3],[.1,.32]],.075,'#8b989c')}
  const m=drawMotor(q,eg,a,panel==='engine');mark('air','#6d7f86');
  if(a.roots)drawBlower(q,m.w,m.top||.27);
  else if(a.turbo){q.box(ax-.12,ay+.03,.11,.15,.02);q.disc(ax,ay,.17);q.disc(ax,ay,.105,'#26302f');q.blades(ax,ay,.095,7,crank*2.3,'#b9c4c6');q.disc(ax,ay,.026,'#d9d2c4')}
  else{c.globalAlpha=.45;c.setLineDash([5,5]);c.beginPath();c.arc(ax*S,-ay*S,.17*S,0,7);c.stroke();c.globalAlpha=1;c.setLineDash([])}
  c.restore();c.restore();return p}
function drawBlower(q,w,y){q.box(-w*.36,y,w*.72,.17,.05);for(let i=0;i<6;i++)q.rib(-w*.29+i*w*.11,y+.02,.13);q.shape([[-w*.22,y+.17],[w*.2,y+.17],[w*.28,y+.31],[-w*.16,y+.31]],'#59686e');q.shape([[w*.12,y+.19],[w*.205,y+.19],[w*.265,y+.295],[w*.17,y+.295]],'#1f1a17');q.disc(w*.36+.03,y+.085,.06,'#6d665d')}
