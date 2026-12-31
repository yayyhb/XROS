'use strict';
const byId = id => document.getElementById(id);
const value = id => byId(id).value;
const orbit = byId('orbit');
for (let angle = 0; angle < 180; angle += 12) {
  const ring = document.createElementNS(orbit.namespaceURI, 'ellipse');
  for (const [key, val] of Object.entries({cx:200, cy:120, rx:103, ry:42, transform:'rotate('+angle+' 200 120)'}))
    ring.setAttribute(key,val);
  orbit.append(ring);
}
function formatSample() {
  const sample = byId('sample');
  sample.textContent = value('copy') || '\u00a0';
  Object.assign(sample.style, {
    fontFamily:value('family'), color:value('ink'), fontSize:value('size')+'px',
    letterSpacing:value('space')+'px', fontWeight:byId('bold').checked?'700':'400',
    fontStyle:byId('italic').checked?'italic':'normal',
    textDecoration:byId('under').checked?'underline':'none'
  });
  byId('px').value = value('size')+' px';
  byId('spacing').value = value('space')+' px';
}
let animation;
function stop() {
  animation?.cancel();
  animation = undefined;
  byId('play').textContent = 'Start';
}
function start() {
  stop();
  const mode = value('effect');
  const target = mode === 'Umlauf' ? orbit : byId('motion');
  const frames = {
    Umlauf:['rotate(0deg)','rotate(360deg)'],
    Schweben:['translateY(0)','translateY(-16px)','translateY(0)'],
    Pulsieren:['scale(1)','scale(1.09)','scale(1)']
  };
  animation = target.animate({transform:frames[mode]}, {
    duration:mode === 'Umlauf'?24000:2200,iterations:Infinity,
    easing:mode === 'Umlauf'?'linear':'ease-in-out'
  });
  animation.playbackRate = Number(value('speed'));
  byId('play').textContent = 'Pause';
}
byId('play').onclick = () => {
  if (!animation) return start();
  if (animation.playState === 'paused') {
    animation.play();
    byId('play').textContent = 'Pause';
  } else {
    animation.pause();
    byId('play').textContent = 'Weiter';
  }
};
byId('settings').oninput = formatSample;
byId('settings').onreset = () => {stop();queueMicrotask(formatSample)};
byId('effect').onchange = () => animation?.playState === 'running' ? start() : stop();
byId('speed').onchange = () => {if(animation) animation.playbackRate=Number(value('speed'))};
formatSample();
byId('openDialog').onclick = () => byId('modal').showModal();
customElements.define('xoros-badge',class extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode:'open'}).append(byId('badge').content.cloneNode(true));
  }
});
const types = 'hidden text search tel url email password date month week time datetime-local number range color checkbox radio file submit image reset button'.split(' ');
for (const type of types) {
  const label = document.createElement('label');
  label.textContent = type === 'hidden'?'hidden · unsichtbares Feld':type;
  const input = document.createElement('input');
  input.setAttribute('type',type);
  if (type === 'image') {input.src='tile.svg';input.alt='Bildschaltfläche';input.style.width='120px'}
  if (type === 'button') {input.value='Test';input.onclick=()=>byId('feedback').value='Schaltfläche aktiviert'}
  label.append(input);
  byId('types').append(label);
}
byId('fields').onsubmit = e => {e.preventDefault();byId('feedback').value='Lokal geprüft. Keine Übertragung.'};
byId('fields').onreset = () => {byId('feedback').value=''};
const wave = byId('wave');
const ctx = wave.getContext('2d');
function draw(t) {
  ctx.fillStyle='#0b111c';
  ctx.fillRect(0,0,480,144);
  for(let n=0;n<9;n++){
    ctx.beginPath();
    ctx.strokeStyle=n%2?'#75f4d0':'#b5acff';
    for(let x=0;x<480;x++) ctx.lineTo(x,72+Math.sin(x/35+t+n*.25)*Math.sin(Math.PI*x/480)*56);
    ctx.stroke();
  }
}
draw(0);
// Short nonmusical noise impulse in a mono PCM WAV container.
const wav = new Uint8Array(44+1600);
const data = new DataView(wav.buffer);
for (const [at,s] of [[0,'RIFF'],[8,'WAVEfmt '],[36,'data']]) wav.set(new TextEncoder().encode(s),at);
for (const [at,n] of [[4,wav.length-8],[16,16],[24,16000],[28,16000],[40,1600]]) data.setUint32(at,n,true);
for (const [at,n] of [[20,1],[22,1],[32,1],[34,8]]) data.setUint16(at,n,true);
for(let i=0;i<1600;i++) wav[44+i]=128+(Math.random()-.5)*60*Math.exp(-i/300);
byId('audio').src=URL.createObjectURL(new Blob([wav],{type:'audio/wav'}));
document.querySelector('track').src=URL.createObjectURL(new Blob(['WEBVTT\n\n00:00.000 --> 00:03.000\nWellenbewegung\n'],{type:'text/vtt'}));
let clip;
byId('record').onclick = () => {
  const status=byId('status');
  let stream;
  try {
    stream=wave.captureStream(30);
    const recorder=new MediaRecorder(stream);
    const chunks=[];
    recorder.ondataavailable=e=>chunks.push(e.data);
    recorder.onstop=()=>{
      stream.getTracks().forEach(track=>track.stop());
      if(clip) URL.revokeObjectURL(clip);
      clip=URL.createObjectURL(new Blob(chunks,{type:recorder.mimeType}));
      byId('video').src=clip;
      byId('record').disabled=false;
      status.value='Video bereit. Wiedergabe über die Videosteuerung.';
    };
    recorder.start();
    byId('record').disabled=true;
    status.value='Erzeuge drei Sekunden Video aus der Grafik …';
    const begin=performance.now();
    function frame(time) {
      draw((time-begin)/300);
      if(time-begin<3000) requestAnimationFrame(frame);
      else recorder.stop();
    }
    requestAnimationFrame(frame);
  } catch {
    stream?.getTracks().forEach(track=>track.stop());
    status.value='Canvas-Aufnahme ist in diesem Browser nicht verfügbar.';
  }
};
// WHATWG Elements index, plus SVG, MathML and our custom element.
const names = ('a abbr address area article aside audio b base bdi bdo blockquote body br button canvas caption cite code col colgroup data datalist dd del details dfn dialog div dl dt em embed fieldset figcaption figure footer form h1 h2 h3 h4 h5 h6 head header hgroup hr html i iframe img input ins kbd label legend li link main map mark menu meta meter nav noscript object ol optgroup option output p picture pre progress q rp rt ruby s samp script search section select selectedcontent slot small source span strong style sub summary sup table tbody td template textarea tfoot th thead time title tr track u ul var video wbr svg math xoros-badge').split(' ');
let found=0;
const badge=document.querySelector('xoros-badge');
const contexts={slot:badge,template:badge,area:document.querySelector('figure'),map:document.querySelector('figure'),source:document.querySelector('figure'),track:byId('video'),datalist:byId('fields'),dialog:byId('openDialog'),selectedcontent:byId('room'),optgroup:byId('room'),option:byId('room')};
for(const name of names) {
  const node=name==='slot'?badge.shadowRoot.querySelector('slot'):document.querySelector(name);
  if(node) found++;
  const button=document.createElement('button');
  const unknown=node instanceof HTMLUnknownElement || (name==='selectedcontent' && !window.HTMLSelectedContentElement);
  button.textContent=name+(!node?' fehlt':unknown?' ?':'');
  if (!node || unknown) button.className='warning';
  button.onclick=()=>{
    let target=contexts[name]||node;
    if(name==='dialog') byId('modal').showModal();
    if (!target?.getClientRects().length) target=target?.closest('p,table,article')||byId('studio');
    target.scrollIntoView({block:'center'});
    target.classList.add('highlight');
    setTimeout(()=>target.classList.remove('highlight'),1500);
  };
  byId('tags').append(button);
}
const supported=types.filter(type=>document.querySelector('#types input[type="'+type+'"]').type===type);
byId('count').textContent=found+' / '+names.length+' Elemente im DOM · '+supported.length+' / '+types.length+' Eingabetypen erkannt (inkl. hidden)';
byId('filter').oninput=()=>{
  for(const button of byId('tags').children) button.hidden=!button.textContent.includes(value('filter').toLowerCase().trim());
};
