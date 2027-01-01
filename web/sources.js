'use strict';
(() => {
  const host=window.chrome?.webview;
  if(!host) return;
  const get=id=>document.getElementById(id);
  const panel=get('sources'),dialog=get('sourcePicker');
  const list=dialog.querySelector('select'),share=get('shareSource');
  const rows=[...panel.querySelectorAll('.sourcePair .row')];
  const send=message=>host.postMessage(message);
  const labels={
    svg:'SVG', waiting:'Warte auf Bild …', live:'Live', minimized:'Minimiert · Bild ausgeblendet',
    closed:'Fenster geschlossen · SVG', changed:'Fenster geändert · neu wählen',
    unavailable:'Aufnahme nicht verfügbar', error:'Aufnahme fehlgeschlagen · SVG'
  };
  let target=-1,generation=0;
  panel.hidden=false;

  function display(index,state) {
    const row=rows[index],button=row.querySelector('lumen-button');
    const active=['waiting','live','minimized'].includes(state);
    row.toggleAttribute('data-active',active);
    row.querySelector('output').textContent=labels[state]??labels.error;
    button.textContent=active?'Freigabe beenden':'Fenster wählen';
    button.disabled=false;
  }
  function request(index) {
    target=index;
    share.disabled=true;
    list.replaceChildren();
    get('noSources').hidden=true;
    get('pickerHeading').textContent='Fenster für '+(index?'rechts':'links')+' wählen';
    if(!dialog.open) dialog.showModal();
    send('source:list '+index);
  }
  function clear() {
    target=-1;
    list.replaceChildren();
    if(dialog.open) dialog.close();
  }
  function cancel() {
    if(target>=0) send('source:cancel');
    clear();
  }
  rows.forEach((row,index)=>{
    const button=row.querySelector('lumen-button');
    button.addEventListener('lumen-action',()=>{
      if(!row.hasAttribute('data-active')) return request(index);
      button.disabled=true;
      send('source:stop '+index);
    });
  });
  get('reloadSources').addEventListener('lumen-action',()=>request(target));
  get('dismissSources').addEventListener('lumen-action',cancel);
  dialog.addEventListener('cancel',cancel);
  list.onchange=()=>{share.disabled=list.selectedIndex<0};
  share.addEventListener('lumen-action',()=>{
    if(target<0 || list.selectedIndex<0) return;
    rows[target].querySelector('lumen-button').disabled=true;
    send(['source:start',target,generation,list.selectedIndex].join(' '));
    clear();
  });
  host.addEventListener('message',({data})=>{
    if(data?.type==='windows' && target===data.index && dialog.open) {
      generation=data.generation;
      list.replaceChildren(...data.titles.map(title=>new Option(title)));
      list.selectedIndex=-1;
      share.disabled=true;
      get('noSources').hidden=!!list.length;
      if(list.length) list.focus();
    }
    if(data?.type==='sources') data.states.forEach((state,i)=>display(i,state));
    if((data?.type==='graphics' || data?.type==='room') && !data.active) {
      clear();
      rows.forEach((row,i)=>display(i,'svg'));
    }
  });
})();
