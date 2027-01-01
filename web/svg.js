'use strict';
(() => {
  // Only bundled project SVGs are trusted. Never insert parameter values as markup.
  const cache = new SvgCache(compile);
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
    return {root,bindings};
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
    #lease;
    constructor(asset,initial) {
      super();
      this.#asset=asset;
      this.attachShadow({mode:'open'});
      this.setParams(initial);
    }
    connectedCallback() {
      if (this.#bindings) return;
      const lease=cache.acquire(this.#asset,this.#values);
      try {
        const svg=document.importNode(lease.root,true);
        this.#bindings=lease.bindings.map(({attr,path})=>({
          attr,node:path.reduce((node,i)=>node.childNodes[i],svg)
        }));
        this.#render(lease.strings);
        this.shadowRoot.replaceChildren(svg);
        this.#lease=lease;
      } catch(error) {
        lease.release();
        this.#bindings=null;
        throw error;
      }
    }
    disconnectedCallback() {
      if (!this.#bindings) return;
      this.#lease.release();
      this.#lease=null;
      this.#bindings=null;
      this.shadowRoot.replaceChildren();
    }
    get params() {return {...this.#values}}
    setParams(changes) {
      const next={...this.#values,...changes};
      validate(this.#asset.fields,next);
      if (this.#lease) {
        if (Object.keys(next).every(key=>next[key]===this.#values[key])) return;
        const replacement=cache.acquire(this.#asset,next);
        try {this.#render(replacement.strings)}
        catch(error) {replacement.release();throw error}
        this.#lease.release();
        this.#lease=replacement;
      }
      this.#values=next;
    }
    #render(strings) {
      for (const [i,{node,attr}] of this.#bindings.entries()) {
        const text=strings[i];
        if (this.#lease?.strings[i]===text) continue;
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
      const prev=this.params;
      super.setParams(values);
      if (this.isConnected && ['room_name_t','font_family_t','font_style_t','font_size_t','font_weight_t']
          .some(k=>k in values && values[k]!==prev[k])) this.fitName();
    }
    get motion() {return this.#float}
    toggleMotion(rate) {
      if (!this.#float) {
        const group=this.shadowRoot.getElementById('motion');
        const samples=Array.from({length:65},(_,i)=>
          'translateY('+(-5*(1-Math.cos(i*Math.PI/32)))+'px)');
        this.#float=group.animate({transform:samples},{duration:3200,iterations:Infinity});
      } else if (this.#float.playState==='paused') this.#float.play();
      else this.#float.pause();
      this.#float.playbackRate=rate;
      this.dispatchEvent(new Event('motionchange'));
      return this.#float.playState;
    }
    setSpeed(rate) {
      if (!this.#float) return;
      this.#float.playbackRate=rate;
      this.dispatchEvent(new Event('motionchange'));
    }
    stopMotion() {
      this.#float?.cancel();
      this.#float=null;
      this.dispatchEvent(new Event('motionchange'));
    }
    disconnectedCallback() {this.stopMotion();super.disconnectedCallback()}
  });
  const sign=document.querySelector('#signLab xoros-sign');
  const floatButton=document.getElementById('floatSign');
  const speed=document.getElementById('signSpeed');
  const toggleSign=document.getElementById('toggleSign');
  toggleSign.onclick=()=>{
    if (sign.isConnected) sign.remove();
    else document.getElementById('signSlot').append(sign);
    toggleSign.textContent=sign.isConnected?'Entfernen':'Einfügen';
    floatButton.textContent='Schweben starten';
    for (const control of [...settings.querySelectorAll('fieldset'),speed,floatButton,document.getElementById('resetSign')])
      control.disabled=!sign.isConnected;
  };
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

  const desk=document.getElementById('desk');
  const cards=desk.panels;
  const count=document.getElementById('templateCount');
  const defaultsBar={volume_width_t:72,fill_color_t:'#58eac9'};
  const toggleButton=card=>card.querySelector('[action="toggle"]');

  function report() {
    const users=cache.stats(lumenTemplates.Volume).instances;
    count.value=(users?'1 Vorlage':'0 Vorlagen')+' · '+users+(users===1?' Instanz':' Instanzen');
  }
  function update(card,params) {
    const bar=card.querySelector('xoros-volume');
    bar.setParams(params);
    const {volume_width_t,fill_color_t}=bar.params;
    card.querySelector('lumen-slider').value=volume_width_t;
    card.querySelector('[type=color]').value=fill_color_t;
    const menu=card.querySelector('lumen-menu');
    menu.value=fill_color_t.toLowerCase();
    if (!menu.value) menu.value='custom';
  }
  for(const card of cards) {
    const bar=card.querySelector('xoros-volume');
    const toggle=toggleButton(card);
    const slider=card.querySelector('lumen-slider');
    const menu=card.querySelector('lumen-menu');
    const color=card.querySelector('[type=color]');
    const reset=card.querySelector('[action=reset]');
    slider.addEventListener('lumen-input',e=>update(card,{volume_width_t:e.detail.value}));
    color.oninput=()=>update(card,{fill_color_t:color.value});
    menu.addEventListener('lumen-change',e=>{
      if(e.detail.value==='custom') {
        menu.value=color.value;
        if(!menu.value) menu.value='custom';
        color.focus();
        if(color.showPicker && navigator.userActivation.isActive) color.showPicker();
      } else update(card,{fill_color_t:e.detail.value});
    });
    card.addEventListener('lumen-action',e=>{
      if(e.detail.action==='reset') update(card,defaultsBar);
      if(e.detail.action!=='toggle') return;
      if(bar.isConnected) bar.remove();
      else card.querySelector('.bar').append(bar);
      for(const field of [slider,menu,color,reset]) field.disabled=!bar.isConnected;
      toggle.textContent=bar.isConnected?'Entfernen':'Einfügen';
    });
    update(card,{});
  }
  report();
  cache.addEventListener('change',report);
  const testGraphics=connectPreview(cache);
  monitorResources(cache);
  const host=window.chrome?.webview;
  const preset=document.getElementById('preset');
  if (host) {
    preset.hidden=false;
    preset.addEventListener('lumen-action',()=>host.postMessage('volume-preset'));
    host.addEventListener('message',({data})=>{
      if (data?.type!=='volume') return;
      if (!cards[0].querySelector('xoros-volume')) toggleButton(cards[0]).click();
      update(cards[0],data.params);
      if (location.search==='?selftest=1') selfTest();
    });
  }

  async function selfTest() {
    await testGraphics();
    function check(ok) {if(!ok) throw Error('SVG self-test failed')}
    const [a,b]=cards.map(card=>card.querySelector('xoros-volume'));
    const rect=bar=>bar.shadowRoot.querySelector('rect:last-child');
    const bars=()=>cache.stats(lumenTemplates.Volume);
    check(bars().instances===2 && rect(a).getAttribute('width')==='40' && rect(a).getAttribute('fill')==='#ffb454');
    check(rect(b).getAttribute('width')==='72');
    check(bars().variants===2);
    const panel=cards[1];
    const menu=panel.querySelector('lumen-menu');
    const reset=panel.querySelector('[action=reset]');
    const range=panel.querySelector('lumen-slider');
    menu.value='#a691ff';
    menu.control.dispatchEvent(new Event('change'));
    check(b.params.fill_color_t==='#a691ff' && a.params.fill_color_t==='#ffb454');
    panel.fold.click();
    check(panel.collapsed && bars().instances===2);
    panel.fold.click();
    if(panel.movable) {
      panel.handle.dispatchEvent(new KeyboardEvent('keydown',{key:'ArrowLeft'}));
      check(panel.position.x===-8);
      panel.moveTo(-10000,10000);
      const bounds=desk.getBoundingClientRect();
      const pos=panel.getBoundingClientRect();
      check(pos.left>=bounds.left-1 && pos.bottom<=bounds.bottom+1);
    }
    document.getElementById('arrange').click();
    check(!panel.collapsed && panel.position.x===0 && panel.position.y===0);
    toggleButton(panel).click();
    check(menu.disabled && range.disabled && reset.disabled);
    reset.click();
    toggleButton(panel).click();
    check(!menu.disabled && b.params.fill_color_t==='#a691ff');
    reset.click();
    check(menu.value==='#58eac9' && range.value===72 && a.params.volume_width_t===40);
    b.setParams({fill_color_t:'#FFB454',volume_width_t:40});
    check(bars().variants===1 && bars().instances===2);
    for(let i=0;i<1000;i++) b.setParams({volume_width_t:i%101});
    check(bars().variants===2 && cache.stats().instances===3);
    const slider=cards[1].querySelector('lumen-slider').control;
    slider.value=41;
    slider.dispatchEvent(new Event('input',{bubbles:true}));
    check(rect(b).getAttribute('width')==='41' && rect(a).getAttribute('width')==='40');
    for (const params of [{volume_width_t:101,fill_color_t:'#abcdef'},{fill_color_t:'red'},{missing:1}]) {
      let rejected=false;
      try {a.setParams(params)} catch(e) {rejected=e instanceof TypeError}
      check(rejected && a.params.volume_width_t===40 && rect(a).getAttribute('fill')==='#ffb454');
    }
    const [left,right]=cards.map(toggleButton);
    left.click();
    check(bars().instances===1 && bars().variants===1 && !a.shadowRoot.firstChild);
    right.click();
    check(!bars().templates && cache.stats().templates===1);
    left.click();
    right.click();
    check(cache.stats().templates===2 && rect(b).getAttribute('width')==='41');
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
    floatButton.click();
    const running=root.getElementById('motion').getAnimations()[0];
    toggleSign.click();
    check(!cache.stats(lumenTemplates.Sign).templates && running.playState==='idle');
    toggleSign.click();
    check(sign.isConnected && cache.stats(lumenTemplates.Sign).instances===1);
    toggleSign.click();
    left.click();
    right.click();
    check(Object.values(cache.stats()).every(n=>n===0));
    function verifyMemory({data}) {
      if (data?.type!=='memory') return;
      host.removeEventListener('message',verifyMemory);
      check(data.host>0 && data.measured<=data.total && (data.measured===0 || data.web>0));
      host.postMessage('verified');
    }
    host.addEventListener('message',verifyMemory);
    host.postMessage('memory');
  }
})();
