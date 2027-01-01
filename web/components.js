'use strict';
// Self-contained controls. All dynamic captions are set as text.
(() => {
  const base = `
    :host{font:inherit;color:inherit;min-width:0;--ink:var(--accent,#75f4d0)}
    :host([hidden]),[hidden]{display:none!important}
    *{box-sizing:border-box}
    button,select,input{font:inherit;color:inherit;accent-color:var(--ink)}
    button,select{cursor:pointer;background:#0e1828;border:1px solid #39475c;
      padding:9px 14px;border-radius:10px;min-height:42px}
    :is(button,input,select):focus-visible{outline:2px solid var(--ink);outline-offset:3px}
    :is(button,select):enabled:hover{border-color:var(--ink)}
    :disabled{opacity:.5;cursor:default}
    label{display:block;color:#cad6e5;font-size:14px}
  `;
  function shadow(element,css,markup,delegatesFocus=true) {
    const root=element.attachShadow({mode:'open',delegatesFocus});
    root.innerHTML='<style>'+base+css+'</style>'+markup;
    return root;
  }
  function emit(node,name,detail) {
    node.dispatchEvent(new CustomEvent('lumen-'+name,{bubbles:true,composed:true,detail}));
  }

  class Button extends HTMLElement {
    static observedAttributes=['disabled'];
    constructor() {
      super();
      const root=shadow(this,`
        :host{display:inline-block}button{width:100%;font-size:14px}
        :host([primary]) button{color:#0a1f22;background:var(--ink);font-weight:600}
        button:enabled:active{transform:translateY(1px)}
      `,'<button type="button" part="button"><slot></slot></button>');
      this.control=root.querySelector('button');
      this.control.onclick=()=>emit(this,'action',{action:this.getAttribute('action')});
    }
    get disabled() {return this.hasAttribute('disabled')}
    set disabled(value) {this.toggleAttribute('disabled',Boolean(value))}
    attributeChangedCallback() {this.control.disabled=this.disabled}
    click() {this.control.click()}
  }

  class Field extends HTMLElement {
    constructor(type,css) {
      super();
      const root=shadow(this,':host{display:block}'+css,
        '<label><span></span>'+type+'</label>');
      this.control=root.querySelector('input,select');
      for(const name of ['input','change']) this.control.addEventListener(name,()=>{
        this.showValue();
        emit(this,name,{value:this.value});
      });
    }
    showValue() {}
    get disabled() {return this.hasAttribute('disabled')}
    set disabled(value) {this.toggleAttribute('disabled',Boolean(value))}
    get value() {return this.control.value}
    set value(v) {this.control.value=v;this.showValue()}
    attributeChangedCallback(name,old,value) {
      if(name==='label') this.shadowRoot.querySelector('span').textContent=value ?? '';
      else if(name==='disabled') this.control.disabled=this.disabled;
      else if(name==='value') this.value=value ?? '';
      else if(value===null) this.control.removeAttribute(name);
      else this.control.setAttribute(name,value);
      this.showValue();
    }
  }

  class Slider extends Field {
    static observedAttributes=['label','min','max','step','value','unit','disabled'];
    constructor() {
      super('<output></output><input type="range" part="range">',`
        input{display:block;width:100%;height:28px;margin:6px 0;cursor:pointer}
        output{float:right;color:var(--ink);font-variant-numeric:tabular-nums}
      `);
    }
    connectedCallback() {
      if(!this.initialised && this.hasAttribute('value')) this.value=this.getAttribute('value');
      this.initialised=true;
      this.showValue();
    }
    get value() {return this.control.valueAsNumber}
    set value(v) {super.value=v}
    showValue() {
      const unit=this.getAttribute('unit') || '';
      this.control.setAttribute('aria-valuetext',this.value+' '+unit);
      this.shadowRoot.querySelector('output').value=this.value+' '+unit;
    }
  }

  class Menu extends Field {
    static observedAttributes=['label','value','disabled'];
    constructor() {
      super('<select part="select"></select>',
        'select{display:block;width:100%;margin-top:5px;color:#edf4ff}');
      this.observer=new MutationObserver(()=>this.refresh());
    }
    connectedCallback() {
      this.refresh();
      this.observer.observe(this,{childList:true,subtree:true,characterData:true,attributes:true,
        attributeFilter:['value','disabled','label','selected']});
    }
    disconnectedCallback() {this.observer.disconnect()}
    refresh() {
      const previous=this.value;
      const options=[...this.querySelectorAll(':scope > option')].map(option=>option.cloneNode(true));
      this.control.replaceChildren(...options);
      const wanted=previous || this.getAttribute('value');
      if(wanted!==null && options.some(o=>o.value===wanted)) this.value=wanted;
    }
  }

  class Workspace extends HTMLElement {
    constructor() {
      super();
      shadow(this,`
        :host{display:grid;position:relative;isolation:isolate;grid-template-columns:repeat(2,minmax(0,1fr));
          align-items:start;gap:22px;padding:48px 5% 80px;border:1px solid #2c384b;border-radius:20px;
          background:radial-gradient(#314056 1px,transparent 1px) 0 0/24px 24px,#0e1828}
        @media(max-width:820px){:host{grid-template-columns:minmax(0,1fr);padding:16px;gap:16px}}
      `,'<slot></slot>',false);
      this.observer=new ResizeObserver(()=>this.panels.forEach(panel=>panel.fit()));
    }
    get panels() {return [...this.children].filter(el=>el instanceof Panel)}
    connectedCallback() {this.observer.observe(this)}
    disconnectedCallback() {this.observer.disconnect()}
    activate(target) {
      for(const panel of this.panels) panel.toggleAttribute('active',panel===target);
    }
    reset() {
      for(const panel of this.panels) {
        panel.cancelMove();
        panel.collapsed=false;
        panel.moveTo(0,0);
        panel.removeAttribute('active');
      }
    }
  }

  class Panel extends HTMLElement {
    static observedAttributes=['caption','collapsed'];
    #x=0;
    #y=0;
    #drag=null;
    constructor() {
      super();
      const root=shadow(this,`
        :host{display:block;position:relative;border:1px solid #394d66;
          border-radius:17px;background:#131d2b;box-shadow:0 12px 32px #0004}
        :host([active]){z-index:2;border-color:var(--ink)}
        header{display:flex;gap:6px;align-items:center;padding:6px 10px;
          background:#1b2a3d;border-radius:16px 16px 0 0}
        :host([collapsed]) header{border-radius:16px}
        button{border:0;background:transparent;padding:8px;display:flex;gap:12px;
          align-items:center;min-width:42px;justify-content:center}
        button:hover{background:#ffffff0b}
        .handle{flex:1;min-width:0;cursor:grab;user-select:none;touch-action:none;
          justify-content:start;font-weight:600;text-align:left;overflow-wrap:anywhere}
        .handle:active{cursor:grabbing}
        svg{color:var(--ink);flex:none}
        .body{padding:18px 22px 22px}
        @media(max-width:820px){.handle{cursor:default;touch-action:pan-y}.body{padding:16px}}
      `,`<header>
        <button type="button" class="handle" part="handle" title="Ziehen oder mit Pfeiltasten bewegen">
          <svg width="14" height="20" viewBox="0 0 14 20" fill="currentColor" aria-hidden="true">
            <circle cx="4" cy="4" r="1.5"/><circle cx="10" cy="4" r="1.5"/>
            <circle cx="4" cy="10" r="1.5"/><circle cx="10" cy="10" r="1.5"/>
            <circle cx="4" cy="16" r="1.5"/><circle cx="10" cy="16" r="1.5"/>
          </svg><span></span>
        </button>
        <button type="button" aria-controls="content" class="fold" part="fold"></button>
      </header><div class="body" part="body" id="content"><slot></slot></div>`);
      this.handle=root.querySelector('.handle');
      this.fold=root.querySelector('.fold');
      this.fold.onclick=()=>{this.collapsed=!this.collapsed};
      const activate=()=>this.workspace?.activate(this);
      this.addEventListener('pointerdown',activate);
      this.addEventListener('focusin',activate);
      this.handle.onpointerdown=e=>{
        if(e.button!==0 || !e.isPrimary || this.#drag || !this.movable) return;
        this.handle.setPointerCapture(e.pointerId);
        this.handle.focus({preventScroll:true});
        this.#drag={id:e.pointerId,x:this.#x,y:this.#y,startX:e.clientX,startY:e.clientY};
      };
      this.handle.onpointermove=e=>{
        const d=this.#drag;
        if(d && d.id===e.pointerId) this.place(d.x+e.clientX-d.startX,d.y+e.clientY-d.startY);
      };
      this.handle.onpointerup=e=>{
        if(this.#drag?.id!==e.pointerId) return;
        this.handle.onpointermove(e);
        this.#drag=null;
        emit(this,'move',this.position);
      };
      this.handle.onlostpointercapture=this.handle.onpointercancel=e=>{
        if(this.#drag?.id===e.pointerId) this.cancelMove();
      };
      this.handle.onkeydown=e=>{
        if(e.key==='Escape') return this.cancelMove();
        if(this.#drag || !this.movable) return;
        const delta={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];
        if(!delta) return;
        e.preventDefault();
        const step=e.shiftKey?32:8;
        this.moveTo(this.#x+step*delta[0],this.#y+step*delta[1]);
      };
      this.observer=new ResizeObserver(()=>this.fit());
    }
    get workspace() {return this.parentElement instanceof Workspace?this.parentElement:null}
    get movable() {return this.workspace && !this.workspace.hasAttribute('spatial') && !matchMedia('(max-width:820px)').matches}
    get position() {return {x:this.#x,y:this.#y}}
    get collapsed() {return this.hasAttribute('collapsed')}
    set collapsed(value) {this.toggleAttribute('collapsed',Boolean(value))}
    connectedCallback() {this.sync();this.observer.observe(this)}
    disconnectedCallback() {this.observer.disconnect();this.cancelMove()}
    attributeChangedCallback(name) {
      this.sync();
      if(name==='collapsed' && this.isConnected) emit(this,'collapse',{collapsed:this.collapsed});
    }
    sync() {
      const caption=this.getAttribute('caption') || 'Fenster';
      this.handle.querySelector('span').textContent=caption;
      this.shadowRoot.getElementById('content').hidden=this.collapsed;
      this.fold.textContent=this.collapsed?'+':'−';
      this.fold.setAttribute('aria-expanded',String(!this.collapsed));
      this.fold.setAttribute('aria-label',caption+(this.collapsed?' ausklappen':' einklappen'));
    }
    cancelMove() {
      const d=this.#drag;
      if(!d) return;
      this.#drag=null;
      if(this.handle.hasPointerCapture(d.id)) this.handle.releasePointerCapture(d.id);
      this.place(d.x,d.y);
    }
    fit() {this.place(this.#x,this.#y)}
    place(x,y) {
      const area=this.workspace;
      if(!this.movable) x=y=0;
      else {
        x=Math.max(-this.offsetLeft,Math.min(x,area.clientWidth-this.offsetLeft-this.offsetWidth));
        y=Math.max(-this.offsetTop,Math.min(y,area.clientHeight-this.offsetTop-this.offsetHeight));
      }
      this.#x=x;this.#y=y;
      this.style.translate=x+'px '+y+'px';
    }
    moveTo(x,y) {
      if(!Number.isFinite(x)||!Number.isFinite(y)) throw TypeError('Ungültige Position');
      this.place(x,y);
      emit(this,'move',this.position);
    }
  }

  customElements.define('lumen-button',Button);
  customElements.define('lumen-slider',Slider);
  customElements.define('lumen-menu',Menu);
  customElements.define('lumen-workspace',Workspace);
  customElements.define('lumen-window',Panel);
})();
