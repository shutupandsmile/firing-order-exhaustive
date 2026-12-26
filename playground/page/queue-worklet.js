// Plays what the engine worker sends and asks for more in time. If it ever runs dry it keeps a longer queue from then on.
function queueCode(Base,register){register('queue',class extends Base{
  constructor(){super();this.blocks=[];this.at=0;this.held=0;this.asked=0;this.want=2048;this.started=false;this.last=[0,0];
    this.port.onmessage=e=>{this.worker=e.data;this.worker.onmessage=m=>{const n=m.data.length/2;this.blocks.push(m.data);this.held+=n;this.asked=Math.max(0,this.asked-n)}}}
  process(_,[[left,right=left]]){const n=left.length;
    if(!this.started&&this.held>=this.want*.75)this.started=true;
    for(let i=0;i<n;i++){const b=this.blocks[0];
      if(!this.started||!b){if(this.started){this.started=false;this.want=Math.min(9600,this.want*1.5);this.port.postMessage(this.want)}this.last[0]*=.98;this.last[1]*=.98}      // fade rather than click
      else{this.last[0]=b[this.at++];this.last[1]=b[this.at++];this.held--;if(this.at>=b.length){this.blocks.shift();this.at=0}}
      left[i]=this.last[0];right[i]=this.last[1]}
    const need=this.want-this.held-this.asked;if(this.worker&&need>=512){const ask=Math.ceil(need/512)*512;this.asked+=ask;this.worker.postMessage(ask)}return true}});}
