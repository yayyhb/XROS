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
  let buffer=null,ready=false,timeout;
  const pending=new Map();
  const offsets=[0,320*205*4,(320*205+324*48)*4];
  const lengths=[320*205*4,324*48*4,324*48*4];
  function finishSetup(shared) {
    clearTimeout(timeout);
    buffer=shared;
    ready=true;
    schedule();
  }
  host.addEventListener('sharedbufferreceived',event=>{
    if(event.additionalData?.type!=='rgba') return;
    const shared=event.getBuffer();
    if (!active || ready || shared.byteLength!==offsets[2]+lengths[2]) {
      host.releaseBuffer(shared);
      return;
    }
    finishSetup(shared);
  });
  function syncMotion() {
    if(!active) return;
    const motion=slots[0].motion;
    const rate=motion?.playState==='running'?Math.round(motion.playbackRate*100):0;
    const phase=Math.floor(motion?.currentTime || 0)%3200;
    send('motion:'+String(rate).padStart(3,'0')+':'+String(phase).padStart(4,'0'));
  }
  slots[0].addEventListener('motionchange',syncMotion);
  document.addEventListener('visibilitychange',syncMotion);
  panel.hidden=false;

  async function pixels(svg,index) {
    const [width,height]=index===0?[320,205]:[324,48];
    const copy=svg.cloneNode(true);
    // The dotted editor grid is not part of the floating sign.
    if (index===0) copy.querySelector('rect[fill="url(#grid)"]')?.remove();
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
      if (buffer) return rgba;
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
        if (svg && (!element.isConnected || element.shadowRoot.firstChild!==svg ||
                    JSON.stringify(element.params)!==key)) return;
        if (svg && buffer) {
          new Uint8Array(buffer,offsets[i],lengths[i]).set(data);
          // Don't overwrite this slot until C++ has copied the bytes.
          await new Promise(resolve=>{
            pending.set(i,resolve);
            send('gpu:'+i+':shared');
          });
        } else send('gpu:'+i+':'+data);
        if (session===generation) last[i]=key;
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
    if (!active || !ready) return;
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
      clearTimeout(timeout);
      ready=false;
      if(buffer) host.releaseBuffer(buffer);
      buffer=null;
      for (const resolve of pending.values()) resolve();
      pending.clear();
      cancelAnimationFrame(scheduled);
      scheduled=0;
      generation++;
      last=[];
      metrics.textContent='';
      status.textContent=data.error?'Direct3D-Fehler 0x'+data.error.toString(16):fault || 'Vorschau aus';
      return;
    }
    status.textContent=data.warp?'Direct3D 11 · WARP (CPU)':'Direct3D 11 · Hardware';
    if (opened) {
      if (testing && data.warp && forceFallback) finishSetup(null);
      else {
        timeout=setTimeout(()=>finishSetup(null),1500);
        send('gpu:buffer');
      }
      syncMotion();
    }
    if (document.getElementById('monitorStatus').textContent==='Pausiert') return;
    const usage=data.measured?'DXGI lokal '+mib(data.local)+' · nicht lokal '+mib(data.nonlocal):
      'DXGI-Speicher nicht verfügbar';
    metrics.textContent=data.slots+' Flächen · '+data.textures+' Texturen · '+mib(data.bytes)+
      ' RGBA · '+data.uploads+' Uploads · '+(buffer?'Gemeinsamer Puffer':ready?'Base64':'Verbindung …')+
      ' · '+data.frames+' Bilder · '+usage;
  }
  button.onclick=()=>{
    fault='';
    button.disabled=true;
    send(active?'gpu:close':'gpu:open');
  };
  let forceFallback=false;
  host.addEventListener('message',({data})=>{
    if (data?.type==='fallback' && active && !ready) finishSetup(null);
    if(data?.type==='graphics') {
      pending.get(data.ack)?.();
      pending.delete(data.ack);
      display(data);
    }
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
    const slider=right.closest('lumen-window').querySelector('lumen-slider').control;
    const ink=right.closest('lumen-window').querySelector('[type=color]');
    const set=(width,color)=>{
      ink.value=color;
      ink.dispatchEvent(new Event('input',{bubbles:true}));
      slider.value=width;
      slider.dispatchEvent(new Event('input',{bubbles:true}));
    };
    const populated=data=>data?.type==='graphics' && data.slots===3;
    const toggles=[document.getElementById('toggleSign'),...document.querySelectorAll('#desk [action=toggle]')];
    for(const mode of ['open','warp']) {
      forceFallback=mode==='warp';
      set(40,'#ffb454');
      const same=await waitFor(()=>mode==='open'?button.click():send('gpu:warp'),populated);
      check(same.active && (mode!=='warp'||same.warp));
      check(buffer ? same.shared===3 : same.shared===0);
      check(same.textures===2 && same.uploads===2 && same.bytes===4*(320*205+324*48));
      const split=await waitFor(()=>set(20,'#ffb454'),populated);
      check(split.textures===3 && split.uploads===3);
      const pixelsOk=await waitFor(()=>send('gpu:verify'),data=>data?.type==='pixels');
      check(pixelsOk.ok);
      const room=action=>waitFor(action,data=>data?.type==='room' && data.reply);
      const modeButton=document.getElementById('roomMode');
      const fields=document.querySelectorAll('#poseFields lumen-slider');
      const edit=(index,value)=>room(()=>{
        fields[index].value=value;
        fields[index].control.dispatchEvent(new Event('input'));
      });
      check((await room(()=>modeButton.click())).active);
      check((await waitFor(()=>send('gpu:stereo'),data=>data?.type==='pixels')).ok);
      // Test mode enumerates no real windows. Exercise both pickers, a stale
      // selection and the return to SVG without capturing any desktop data.
      const index=mode==='open'?0:1;
      const source=document.querySelectorAll('.sourcePair [data-share]')[index];
      const denied=await waitFor(()=>send('source:control '+index),data=>data?.type==='sources');
      check(denied.input.every(mode=>mode==='off'));
      check(document.querySelectorAll('.sourcePair [data-mode]')[index].hidden);
      const dialog=document.getElementById('sourcePicker');
      const choices=await waitFor(()=>source.click(),data=>data?.type==='windows');
      check(choices.index===index && !choices.titles.length && dialog.open);
      check(document.getElementById('shareSource').disabled);
      document.getElementById('dismissSources').click();
      check(!dialog.open);
      const stale=await waitFor(()=>send('source:start '+index+' '+choices.generation+' 0'),
        data=>data?.type==='sources');
      check(stale.states[index]==='changed' && stale.states[1-index]==='svg');
      const restoredSources=await waitFor(()=>send('source:stop '+index),data=>data?.type==='sources');
      check(restoredSources.states.every(state=>state==='svg'));
      if(mode==='open') {
        const xr=document.getElementById('roomXR');
        const result=await waitFor(()=>xr.click(),data=>data?.type==='xr');
        check(!result.active && ['test','runtime'].includes(result.state) && !xr.disabled);
        if(result.state==='runtime') check(!document.getElementById('xrStatus').hidden);
      }
      await edit(0,0);
      const turned=await edit(3,25);
      check(turned.poses[0][3]===25 && turned.poses[1][3]===0);
      document.getElementById('saveRoom').click();
      await edit(3,0);
      await room(()=>document.getElementById('roomRight').click());
      await edit(0,0);
      for (const distance of [2400,1500]) {
        const placed=await edit(2,distance);
        check(placed.poses[1][2]===distance && placed.poses[0][2]===1800);
        check((await waitFor(()=>send('gpu:verify'),data=>data?.type==='pixels')).ok);
        if(distance===2400) {
          document.getElementById('cameraMode').click();
          const desk=document.getElementById('desk');
          check(document.activeElement===desk);
          const keyMove=await room(()=>desk.dispatchEvent(new KeyboardEvent('keydown',{key:'d'})));
          check(keyMove.camera[0]===50);
          const cameraFields=document.querySelectorAll('#cameraFields lumen-slider');
          const setCamera=(i,value)=>room(()=>{
            cameraFields[i].value=value;
            cameraFields[i].control.dispatchEvent(new Event('input'));
          });
          const shifted=await setCamera(0,250);
          check(shifted.camera[0]===250 && JSON.stringify(placed.poses)===JSON.stringify(shifted.poses));
          check((await waitFor(()=>send('gpu:verify'),data=>data?.type==='pixels')).ok);
          for(const [i,v] of [[1,-100],[2,150],[3,12],[4,-8],[5,7]])
            check((await setCamera(i,v)).camera[i]===v);
          const invalid=await room(()=>send('room:camera 0 0 0 90 0 0'));
          check(invalid.camera[3]===12 && invalid.camera[5]===7);
          const centered=await room(()=>document.getElementById('centerCamera').click());
          check(centered.camera.every(v=>v===0) && JSON.stringify(placed.poses)===JSON.stringify(centered.poses));
          await room(()=>document.getElementById('roomRight').click());
        }
      }
      const loaded=await room(()=>document.getElementById('loadRoom').click());
      check(loaded.focus===0 && loaded.poses[0][3]===25 && loaded.poses[1][0]===720);
      localStorage.removeItem('lumen.test.room.v1');
      const restored=await room(()=>document.getElementById('arrange').click());
      check(restored.poses[0][0]===-720 && restored.poses[1][0]===720);
      check(!(await room(()=>modeButton.click())).active);
      const motionAck=data=>data?.type==='graphics' && data.ack===3;
      const play=document.getElementById('floatSign');
      const running=await waitFor(()=>play.click(),motionAck);
      check(running.rate===100);
      await new Promise(resolve=>setTimeout(resolve,300));
      const sample=await waitFor(()=>send('memory'),populated);
      check(sample.frames>running.frames+1 && sample.offset>0 &&
            sample.uploads===running.uploads && sample.shared===running.shared);
      const fast=await waitFor(()=>{
        const speed=document.getElementById('signSpeed');
        speed.value='2';
        speed.dispatchEvent(new Event('change'));
      },motionAck);
      check(fast.rate===200);
      const paused=await waitFor(()=>play.click(),motionAck);
      check(paused.rate===0);
      const top=await waitFor(()=>send('motion:000:1600'),motionAck);
      check(top.offset===5000 && top.frames>split.frames && top.uploads===split.uploads);
      check((await waitFor(()=>send('gpu:verify'),data=>data?.type==='pixels')).ok);
      const reset=await waitFor(()=>document.getElementById('resetSign').click(),motionAck);
      check(!reset.offset && !reset.rate && reset.uploads===split.uploads);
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
