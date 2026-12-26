// Starts the engine and the sound output, each in a thread of its own where the browser allows it. Browsers only allow sound after a click, so start() is called from one.
const Sound=(()=>{let bytes,worker,ctx,out,ready=false;const waiting=new Map;
  const lines=o=>Object.entries(o).map(([k,v])=>k+'='+v).join('\n');
  const links=code=>[()=>URL.createObjectURL(new Blob([code],{type:'text/javascript'})),()=>'data:text/javascript,'+encodeURIComponent(code)];       // Chromium refuses blob links for the queue when the page is a local file
  // Sandboxed previews forbid workers. The same code then runs on the page itself.
  const onPage=()=>{const w={postMessage:m=>queueMicrotask(()=>host.onmessage({data:m})),terminate(){}},host={postMessage:m=>queueMicrotask(()=>w.onmessage({data:m}))};engineCode(host);Sound.limited=true;return w};
  async function spawn(on,failed){let why;for(const make of[...links('('+engineCode+')(self)').map(link=>()=>new Worker(link())),onPage]){let w;try{w=make();
      const{engines}=await new Promise((ok,no)=>{w.onmessage=e=>e.data.failed?no(Error(e.data.failed)):ok(e.data);w.onerror=e=>{e.preventDefault();no(Error('no background worker'))};w.postMessage({wasm:bytes})});
      w.onmessage=e=>e.data.failed?failed(e.data.failed):on(e.data);w.onerror=e=>failed(e.message||'unknown error');return{w,engines}}catch(e){w?.terminate();why=e}}throw why}
  const flush=()=>{if(!ready||!waiting.size)return;worker.postMessage({set:lines(Object.fromEntries(waiting))});waiting.clear()};
  async function queueNode(){for(const link of links('('+queueCode+')(AudioWorkletProcessor,registerProcessor)'))try{await ctx.audioWorklet.addModule(link());return new AudioWorkletNode(ctx,'queue',{numberOfInputs:0,outputChannelCount:[2]})}catch{}
    Sound.limited=true;let port,queue;const node=ctx.createScriptProcessor(2048,0,2);queueCode(class{constructor(){const pipe=new MessageChannel;this.port=pipe.port1;port=pipe.port2}},(_,Queue)=>queue=new Queue);queue.want=6144;
    node.onaudioprocess=e=>queue.process(0,[[e.outputBuffer.getChannelData(0),e.outputBuffer.getChannelData(1)]]);return{port,node,connect:to=>node.connect(to)}}
  return{
    async load(onState){const packed=Uint8Array.from(atob($('wasm').textContent.trim()),c=>c.charCodeAt(0));bytes=await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
      const made=await spawn(m=>onState(JSON.parse(m.state),m.busy),why=>say('The engine stopped working: '+why+'. Reload the page.',1));worker=made.w;ready=true;flush();return made.engines},
    // Newest value of every setting wins; one message per moment.
    send(o){const first=!waiting.size;for(const k in o)waiting.set(k,o[k]);if(first)queueMicrotask(flush)},
    async start(){if(ctx)return ctx.resume();ctx=new AudioContext({sampleRate:48000,latencyHint:'interactive'});const wake=ctx.resume();out=await queueNode();
      const pipe=new MessageChannel;out.port.postMessage(pipe.port1,[pipe.port1]);worker.postMessage({queue:pipe.port2},[pipe.port2]);out.port.onmessage=e=>Sound.longest=e.data;out.connect(ctx.destination);await wake},
    record:o=>new Promise((done,fail)=>{let made;spawn(m=>{made.w.terminate();done(new Blob([m.wav],{type:'audio/wav'}))},fail).then(m=>{made=m;m.w.postMessage({record:lines(o)})},fail)}),
    get running(){return ctx?.state==='running'}, longest:0, limited:false}})();
