// Runs the engine, normally as a worker. The page sends settings, the sound card's queue asks for frames, the state goes back to the page.
function engineCode(host){
  let x,queue,since=0,busy=0;
  const text=p=>new TextDecoder().decode(new Uint8Array(x.memory.buffer,p,x.size())), put=s=>{const b=new TextEncoder().encode(s),p=x.input(b.length);new Uint8Array(x.memory.buffer,p,b.length).set(b)};
  function feed(frames){for(;frames>0;frames-=512){const t=performance.now(),p=x.fill(512),block=new Float32Array(x.memory.buffer,p,1024).slice();busy+=((performance.now()-t)/(512/48)-busy)*.02;queue.postMessage(block,[block.buffer]);since+=512}
    if(since>=1536){since=0;host.postMessage({state:text(x.state()),busy})}}
  async function take(m){
    if(m.wasm){const module=await WebAssembly.compile(m.wasm),env={};for(const i of WebAssembly.Module.imports(module))(env[i.module]??={})[i.name]=()=>0;
      x=(await WebAssembly.instantiate(module,env)).exports;x._initialize();host.postMessage({engines:JSON.parse(text(x.engines()))})}
    if(m.queue){queue=m.queue;queue.onmessage=e=>feed(e.data)}
    if(m.set){put(m.set);x.set()}
    if(m.record){put(m.record);const p=x.record(),wav=new Uint8Array(x.memory.buffer,p,x.size()).slice().buffer;host.postMessage({wav},[wav])}}
  host.onmessage=e=>take(e.data).catch(e=>host.postMessage({failed:e.message}))}
