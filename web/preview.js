'use strict';
// WebView2 owns SVG layout and fonts. Direct3D owns the presentation and pixel cache.
function connectPreview(cache) {
  const host=window.chrome?.webview;
  if (!host) return;
  const panel=document.getElementById('graphics');
  const button=document.getElementById('showGraphics');
  const status=document.getElementById('graphicsStatus');
  const metrics=document.getElementById('graphicsMetrics');
  const testing=location.search==='?selftest=1';
  const send=message=>host.postMessage(message);
  const number=new Intl.NumberFormat('de-DE',{maximumFractionDigits:2});
  const mib=bytes=>number.format(bytes/1048576)+' MiB';
  const slots=[document.querySelector('xoros-sign'),...document.querySelectorAll('xoros-volume')];
  let active=false, scheduled=0, generation=0, last=[], fault='';
  panel.hidden=false;

  async function pixels(svg,index) {
    const [width,height]=index===0?[320,205]:[324,48];
    const copy=svg.cloneNode(true);
    copy.setAttribute('width',width);
    copy.setAttribute('height',height);
    const text=new XMLSerializer().serializeToString(copy);
    const url=URL.createObjectURL(new Blob([text],{type:'image/svg+xml'}));
    try {
      const image=new Image();
      image.src=url;
      await image.decode();
      const canvas=document.createElement('canvas');
      canvas.width=width;
      canvas.height=height;
      const ctx=canvas.getContext('2d',{alpha:false});
      ctx.fillStyle='#0b111c';
      ctx.fillRect(0,0,width,height);
      ctx.drawImage(image,0,0);
      const rgba=ctx.getImageData(0,0,width,height).data;
      let binary='';
      for(let i=0;i<rgba.length;i+=8192)
        binary+=String.fromCharCode(...rgba.subarray(i,i+8192));
      return btoa(binary);
    } finally { URL.revokeObjectURL(url) }
  }

  // Coalesce slider changes. Never queue more than one raster pass at a time.
  let busy=false,dirty=false;
  async function flush() {
    scheduled=0;
    if (!active || busy) return;
    busy=true;
    dirty=false;
    const session=generation;
    try {
      await Promise.all(slots.map(async(element,i)=>{
        const svg=element.shadowRoot.querySelector('svg');
        const key=svg?JSON.stringify(element.params):null;
        if (last[i]===key) return;
        const data=svg?await pixels(svg,i):'';
        if (session!==generation || !active) return;
        // A removed element must not reappear after an asynchronous decode.
        if (svg && (!element.isConnected || element.shadowRoot.firstChild!==svg)) return;
        send('gpu:'+i+':'+data);
        last[i]=key;
      }));
    } catch {
      if (session!==generation) return;
      fault='SVG konnte nicht gezeichnet werden.';
      send('gpu:close');
    } finally {
      busy=false;
      if (active && dirty) schedule();
    }
  }
  function schedule() {
    if (!active) return;
    dirty=true;
    if (busy || scheduled) return;
    // Hidden test windows have no animation clock.
    if (testing) queueMicrotask(flush);
    else scheduled=requestAnimationFrame(flush);
  }
  cache.addEventListener('change',schedule);

  function display(data) {
    const opened=!active && data.active;
    active=Boolean(data.active);
    button.disabled=false;
    button.textContent=active?'Vorschau schließen':'Native Vorschau öffnen';
    if (!active) {
      cancelAnimationFrame(scheduled);
      scheduled=0;
      generation++;
      last=[];
      metrics.textContent='';
      status.textContent=data.error?'Direct3D-Fehler 0x'+data.error.toString(16):fault || 'Vorschau aus';
      return;
    }
    status.textContent=data.warp?'Direct3D 11 · WARP (CPU)':'Direct3D 11 · Hardware';
    if (opened) schedule();
    if (document.getElementById('monitorStatus').textContent==='Pausiert') return;
    const usage=data.measured?'DXGI lokal '+mib(data.local)+' · nicht lokal '+mib(data.nonlocal):
      'DXGI-Speicher nicht verfügbar';
    metrics.textContent=data.slots+' Flächen · '+data.textures+' Texturen · '+mib(data.bytes)+
      ' RGBA · '+data.uploads+' Uploads · '+usage;
  }
  button.onclick=()=>{
    fault='';
    button.disabled=true;
    send(active?'gpu:close':'gpu:open');
  };
  host.addEventListener('message',({data})=>{
    if(data?.type==='graphics') display(data);
  });

  if (!testing) return;
  function waitFor(action,matches) {
    return new Promise(resolve=>{
      function receive({data}) {
        if (!matches(data)) return;
        host.removeEventListener('message',receive);
        resolve(data);
      }
      host.addEventListener('message',receive);
      action();
    });
  }
  return async()=>{
    const check=ok=>{if(!ok) throw Error('Direct3D self-test failed')};
    const right=slots[2],original=right.params;
    const slider=right.closest('article').querySelector('[type=range]');
    const ink=right.closest('article').querySelector('[type=color]');
    const set=(width,color)=>{
      slider.value=width;
      ink.value=color;
      slider.dispatchEvent(new Event('input',{bubbles:true}));
    };
    const populated=data=>data?.type==='graphics' && data.slots===3;
    const toggles=[document.getElementById('toggleSign'),...document.querySelectorAll('#svgLab article button')];
    for(const mode of ['open','warp']) {
      set(40,'#ffb454');
      const same=await waitFor(()=>mode==='open'?button.click():send('gpu:warp'),populated);
      check(same.active && (mode!=='warp'||same.warp));
      check(same.textures===2 && same.uploads===2 && same.bytes===4*(320*205+324*48));
      const split=await waitFor(()=>set(20,'#ffb454'),populated);
      check(split.textures===3 && split.uploads===3);
      const pixelsOk=await waitFor(()=>send('gpu:verify'),data=>data?.type==='pixels');
      check(pixelsOk.ok);
      const merged=await waitFor(()=>set(40,'#ffb454'),populated);
      check(merged.textures===2 && merged.uploads===3);
      const empty=await waitFor(()=>toggles.forEach(toggle=>toggle.click()),
        data=>data?.type==='graphics' && data.slots===0);
      check(empty.textures===0 && empty.bytes===0);
      await waitFor(()=>button.click(),data=>data?.type==='graphics' && !data.active);
      toggles.forEach(toggle=>toggle.click());
    }
    set(original.volume_width_t,original.fill_color_t);
  };
}
