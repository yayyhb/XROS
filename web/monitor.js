'use strict';

function monitorResources(cache) {
  const host=window.chrome?.webview;
  const get=id=>document.getElementById(id);
  const number=new Intl.NumberFormat('de-DE',{maximumFractionDigits:1});
  const memory=bytes=>bytes>0 ? number.format(bytes/1048576)+' MiB' : '–';
  let paused=false, frameId, timer, start, frames;
  const rows=get('cacheRows');
  const button=get('pauseMonitor');

  function refreshCache() {
    if (paused || document.hidden) return;
    const {templates,variants,instances}=cache.stats();
    get('templateTotal').textContent=templates;
    get('variantTotal').textContent=variants;
    get('instanceTotal').textContent=instances;
    if (!rows.closest('details').open) return;
    rows.replaceChildren();
    for (const [name,asset] of Object.entries(lumenTemplates)) {
      const stats=cache.stats(asset);
      if (!stats.instances) continue;
      const row=rows.insertRow();
      for (const value of [name.toLowerCase()+'.svg',stats.variants,stats.instances])
        row.insertCell().textContent=value;
    }
  }
  cache.addEventListener('change',refreshCache);
  rows.closest('details').addEventListener('toggle',refreshCache);
  function frame(now) {
    if (start===undefined) start=now;
    else frames++;
    if (now-start>=1000) {
      get('frameRate').textContent=Math.round(1000*frames/(now-start))+' FPS';
      frames=0;
      start=now;
    }
    frameId=requestAnimationFrame(frame);
  }
  if (host) {
    get('memoryNote').textContent='Privater Prozessspeicher wird ermittelt …';
    host.addEventListener('message',({data})=>{
      if (data?.type!=='memory' || paused || document.hidden) return;
      get('hostBytes').textContent=memory(data.host);
      get('webBytes').textContent=memory(data.web);
      const note=data.total ? data.measured+' von '+data.total+' WebView2-Prozessen erfasst.' :
        'WebView2-Prozessliste nicht verfügbar.';
      get('memoryNote').textContent='Privater Prozessspeicher · '+note;
    });
  }
  function sync() {
    cancelAnimationFrame(frameId);
    clearInterval(timer);
    get('monitorStatus').textContent=paused?'Pausiert':'Live';
    button.textContent=paused?'Messung fortsetzen':'Messung pausieren';
    if (paused || document.hidden) return;
    refreshCache();
    start=undefined;
    frames=0;
    get('frameRate').textContent='–';
    frameId=requestAnimationFrame(frame);
    if (host && location.search!=='?selftest=1') {
      host.postMessage('memory');
      timer=setInterval(()=>host.postMessage('memory'),2000);
    }
  }
  button.onclick=()=>{paused=!paused;sync()};
  document.addEventListener('visibilitychange',sync);
  sync();
}
