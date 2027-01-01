'use strict';
(() => {
  // Only bundled project SVGs are trusted. Never insert parameter values as markup.
  const cache = new Map();
  const token = /\[\[[ \t]*([A-Z][A-Z0-9_]*)[ \t]*\]\]/g;
  function compile({svg, fields}) {
    const doc = new DOMParser().parseFromString(svg, 'image/svg+xml');
    const root = doc.documentElement;
    if (root.localName !== 'svg' || root.namespaceURI !== 'http://www.w3.org/2000/svg' ||
        doc.querySelector('parsererror,script,foreignObject')) throw Error('Ungültige SVG-Vorlage');
    const bindings = [];
    const visit = (node,path) => {
      function bind(attr,content) {
        const parts = content.split(token);
        if (parts.length === 1) return;
        if (attr && /^(on|style$|href$|xlink:href$)/i.test(attr)) throw Error('Gesperrtes Attribut: '+attr);
        const keys = parts.filter((_,i)=>i%2).map(key=>fields[key].name);
        if (attr && keys.some(key=>Object.values(fields).some(f=>f.name===key && f.type==='text')))
          throw Error('Textvariablen sind nur in Textknoten erlaubt');
        bindings.push({path,attr,parts,keys});
      }
      if (node.nodeType === Node.TEXT_NODE) bind(null,node.data);
      for (const attr of node.attributes || []) bind(attr.name,attr.value);
      node.childNodes.forEach((child,i)=>visit(child,[...path,i]));
    };
    visit(root,[]);
    return {root,bindings,users:0};
  }

  function validate(fields,values) {
    const rules = Object.values(fields);
    for (const key of Object.keys(values))
      if (!rules.some(rule=>rule.name===key)) throw TypeError('Unbekanntes Feld: '+key);
    for (const {name,type,min,max,choices} of rules) {
      const v=values[name];
      if (type==='number' ? !Number.isFinite(v) || v<min || v>max :
          type==='color' ? typeof v!=='string' || !/^#[0-9a-f]{6}$/i.test(v) :
          type==='choice' ? !choices.includes(v) :
          type!=='text' || typeof v!=='string') throw TypeError('Ungültiger Wert für '+name);
    }
  }

  class SvgInstance extends HTMLElement {
    #asset;
    #values;
    #bindings;
    constructor(asset,initial) {
      super();
      this.#asset=asset;
      this.attachShadow({mode:'open'});
      this.setParams(initial);
    }
    connectedCallback() {
      if (this.#bindings) return;
      const entry=cache.get(this.#asset) ?? compile(this.#asset);
      const svg=document.importNode(entry.root,true);
      this.#bindings=entry.bindings.map(binding=>({
        ...binding, node:binding.path.reduce((node,i)=>node.childNodes[i],svg)
      }));
      this.#render({});
      this.shadowRoot.replaceChildren(svg);
      entry.users++;
      cache.set(this.#asset,entry);
    }
    disconnectedCallback() {
      if (!this.#bindings) return;
      const entry=cache.get(this.#asset);
      if (--entry.users===0) cache.delete(this.#asset);
      this.#bindings=null;
      this.shadowRoot.replaceChildren();
    }
    get params() {return {...this.#values}}
    setParams(changes) {
      const next={...this.#values,...changes};
      validate(this.#asset.fields,next);
      const previous=this.#values;
      this.#values=next;
      if (this.#bindings) this.#render(previous);
    }
    #render(previous) {
      for (const {node,attr,parts,keys} of this.#bindings) {
        if (keys.every(key=>previous[key]===this.#values[key])) continue;
        const text=parts.map((part,i)=>i%2 ? this.#values[keys[(i-1)/2]] : part).join('');
        if (attr) node.setAttribute(attr,text);
        else node.data=text;
      }
    }
  }
  customElements.define('xoros-volume',class extends SvgInstance {
    constructor() {super(lumenTemplates.Volume,{volume_width_t:72,fill_color_t:'#58eac9'})}
  });

  const settings=document.getElementById('signSettings');
  const labels={normal:'Normal',italic:'Kursiv','system-ui':'System'};
  const signFields=Object.values(lumenTemplates.Sign.fields);
  for (const field of signFields) {
    const control=settings.elements.namedItem(field.name);
    if (field.type==='choice') {
      for (const choice of field.choices) control.add(new Option(labels[choice] || choice,choice));
    } else if (field.type==='number') {
      control.min=field.min;
      control.max=field.max;
      control.value=control.defaultValue;
    }
  }
  function readSign() {
    const values={};
    for (const field of signFields) {
      const control=settings.elements.namedItem(field.name);
      if (field.type==='number') {
        values[field.name]=control.valueAsNumber;
        const unit=field.name==='rotation_t'?'°':field.name==='scale_t'?' ×':'';
        control.previousElementSibling.value=control.value.replace('.',',')+unit;
      } else values[field.name]=control.value;
    }
    return values;
  }
  const defaults=readSign();
  customElements.define('xoros-sign',class extends SvgInstance {
    #float;
    connectedCallback() {
      super.connectedCallback();
      this.fitName();
    }
    constructor() {super(lumenTemplates.Sign,defaults)}
    fitName() {
      const name=this.shadowRoot.getElementById('name');
      if (!name) return;
      name.removeAttribute('textLength');
      if (name.getComputedTextLength()>234) {
        name.setAttribute('lengthAdjust','spacingAndGlyphs');
        name.setAttribute('textLength','234');
      }
    }
    setParams(values) {
      super.setParams(values);
      if (this.isConnected) this.fitName();
    }
    toggleMotion(rate) {
      if (!this.#float) {
        const group=this.shadowRoot.getElementById('motion');
        this.#float=group.animate({transform:['translateY(0px)','translateY(-10px)','translateY(0px)']},
          {duration:3200,iterations:Infinity,easing:'ease-in-out'});
      } else if (this.#float.playState==='paused') this.#float.play();
      else this.#float.pause();
      this.#float.playbackRate=rate;
      return this.#float.playState;
    }
    setSpeed(rate) {if (this.#float) this.#float.playbackRate=rate}
    stopMotion() {this.#float?.cancel();this.#float=null}
    disconnectedCallback() {this.stopMotion();super.disconnectedCallback()}
  });
  const sign=document.querySelector('#signLab xoros-sign');
  const floatButton=document.getElementById('floatSign');
  const speed=document.getElementById('signSpeed');
  settings.onsubmit=e=>e.preventDefault();
  settings.oninput=()=>sign.setParams(readSign());
  floatButton.onclick=()=>{
    const state=sign.toggleMotion(Number(speed.value));
    floatButton.textContent=state==='paused'?'Fortsetzen':'Pause';
  };
  speed.onchange=()=>sign.setSpeed(Number(speed.value));
  document.getElementById('resetSign').onclick=()=>{
    sign.stopMotion();
    speed.value='1';
    floatButton.textContent='Schweben starten';
    settings.reset();
    sign.setParams(readSign());
  };

  const cards=[...document.querySelectorAll('#svgLab article')];
  const count=document.getElementById('templateCount');
  function report() {
    const users=cache.get(lumenTemplates.Volume)?.users || 0;
    count.value=(users?'1 Vorlage':'0 Vorlagen')+' · '+users+(users===1?' Instanz':' Instanzen');
  }
  function update(card,params) {
    const bar=card.querySelector('xoros-volume');
    bar.setParams(params);
    const {volume_width_t,fill_color_t}=bar.params;
    card.querySelector('output').value=volume_width_t+' %';
    card.querySelector('[type=range]').value=volume_width_t;
    card.querySelector('[type=color]').value=fill_color_t;
  }
  for(const card of cards) {
    const bar=card.querySelector('xoros-volume');
    const toggle=card.querySelector('button');
    card.oninput=()=>update(card,{
      volume_width_t:card.querySelector('[type=range]').valueAsNumber,
      fill_color_t:card.querySelector('[type=color]').value
    });
    toggle.onclick=()=>{
      if(bar.isConnected) bar.remove();
      else card.querySelector('.bar').append(bar);
      card.querySelector('fieldset').disabled=!bar.isConnected;
      toggle.textContent=bar.isConnected?'Entfernen':'Einfügen';
      report();
    };
    update(card,{});
  }
  report();
  const host=window.chrome?.webview;
  const preset=document.getElementById('preset');
  if (host) {
    preset.hidden=false;
    preset.onclick=()=>host.postMessage('volume-preset');
    host.addEventListener('message',({data})=>{
      if (data?.type!=='volume') return;
      if (!cards[0].querySelector('xoros-volume')) cards[0].querySelector('button').click();
      update(cards[0],data.params);
      if (location.search==='?selftest=1') selfTest();
    });
  }

  function selfTest() {
    function check(ok) {if(!ok) throw Error('SVG self-test failed')}
    const [a,b]=cards.map(card=>card.querySelector('xoros-volume'));
    const rect=bar=>bar.shadowRoot.querySelector('rect:last-child');
    const entry=cache.get(lumenTemplates.Volume);
    check(entry.users===2 && rect(a).getAttribute('width')==='40' && rect(a).getAttribute('fill')==='#ffb454');
    check(rect(b).getAttribute('width')==='72');
    const slider=cards[1].querySelector('[type=range]');
    slider.value=41;
    slider.dispatchEvent(new Event('input',{bubbles:true}));
    check(rect(b).getAttribute('width')==='41' && rect(a).getAttribute('width')==='40');
    for (const params of [{volume_width_t:101,fill_color_t:'#abcdef'},{fill_color_t:'red'},{missing:1}]) {
      let rejected=false;
      try {a.setParams(params)} catch(e) {rejected=e instanceof TypeError}
      check(rejected && a.params.volume_width_t===40 && rect(a).getAttribute('fill')==='#ffb454');
    }
    const [left,right]=cards.map(card=>card.querySelector('button'));
    left.click();
    check(entry.users===1 && !a.shadowRoot.firstChild);
    right.click();
    check(!cache.has(lumenTemplates.Volume) && cache.size===1);
    left.click();
    right.click();
    check(cache.size===2 && rect(b).getAttribute('width')==='41');
    const root=sign.shadowRoot;
    const title='Büro & <Test>';
    settings.elements.room_name_t.value=title;
    settings.elements.rotation_t.value='15';
    settings.elements.font_family_t.value='Georgia';
    settings.dispatchEvent(new Event('input'));
    check(root.querySelector('title').textContent===title && root.getElementById('name').textContent===title);
    check(root.getElementById('name').getAttribute('font-family')==='Georgia');
    check(root.getElementById('plate').getAttribute('transform')==='translate(0 0) rotate(15) scale(1)');
    let invalid=false;
    try { sign.setParams({font_family_t:'url(test)',rotation_t:3}) } catch(e) {invalid=e instanceof TypeError}
    check(invalid && sign.params.rotation_t===15);
    floatButton.click();
    const motion=root.getElementById('motion').getAnimations()[0];
    speed.value='2';
    speed.dispatchEvent(new Event('change'));
    floatButton.click();
    check(motion.playState==='paused' && motion.playbackRate===2);
    floatButton.click();
    check(motion.playState==='running');
    document.getElementById('resetSign').click();
    check(motion.playState==='idle' && sign.params.rotation_t===0 && sign.params.room_name_t==='Studio');
    sign.remove();
    check(!cache.has(lumenTemplates.Sign));
    left.click();
    right.click();
    check(cache.size===0);
    host.postMessage('verified');
  }
})();
