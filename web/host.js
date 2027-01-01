'use strict';
(() => {
  const host = window.chrome?.webview;
  if (!host) return;
  const panel = document.getElementById('native');
  const output = document.getElementById('dimensions');
  const controls = panel.querySelectorAll('lumen-button');
  panel.hidden = false;
  const send = command => host.postMessage(command);
  const testing = location.search === '?selftest=1';
  const expected = [[1280,720,'grow'],[1408,792,'shrink'],[1280,720,'grow'],
                    [1408,792,'reset'],[1280,720,'verified']];
  host.addEventListener('message', ({data}) => {
    if (data?.type !== 'surface') return;
    const {widthMm, heightMm} = data;
    output.value = widthMm + ' × ' + heightMm + ' mm';
    for (const control of controls) control.disabled = false;
    document.getElementById('panelSize').style.width = (widthMm / 3000 * 100) + '%';
    if (testing) {
      const [width,height,next] = expected.shift();
      if (width !== widthMm || height !== heightMm) throw Error('Unexpected dimensions');
      if (next === 'verified') document.getElementById('preset').click();
      else panel.querySelector('[action="'+next+'"]').click();
    }
  });
  panel.addEventListener('lumen-action',({detail})=>{
    if (['grow','shrink','reset'].includes(detail.action)) send(detail.action);
  });
  send('state');
})();
