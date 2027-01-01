'use strict';
// Each connected SVG owns exactly one lease. Only resolved strings are shared,
// never the mutable DOM, transient animation state or user input controls.
class SvgCache extends EventTarget {
  #entries=new Map();
  #compile;
  #pending=false;
  constructor(compile) {
    super();
    this.#compile=compile;
  }
  #notify() {
    if (this.#pending) return;
    this.#pending=true;
    queueMicrotask(()=>{
      this.#pending=false;
      this.dispatchEvent(new Event('change'));
    });
  }
  stats(asset) {
    let templates=0,variants=0,instances=0;
    for (const [source,entry] of this.#entries) {
      if (asset && source!==asset) continue;
      templates++;
      variants+=entry.variants.size;
      instances+=entry.users;
    }
    return {templates,variants,instances};
  }
  acquire(asset,values) {
    let entry=this.#entries.get(asset);
    if (!entry) {
      entry={...this.#compile(asset),users:0,variants:new Map(),
        fields:Object.values(asset.fields)};
    }
    // Normalise in schema order, independently of the caller's property order.
    const normalized=entry.fields.map(({type,name})=>
      type==='color'?values[name].toLowerCase():values[name]);
    const key=JSON.stringify(normalized);
    let variant=entry.variants.get(key);
    if (!variant) {
      const params=Object.fromEntries(entry.fields.map(({name},i)=>[name,normalized[i]]));
      const strings=entry.bindings.map(({parts,keys})=>
        parts.map((part,i)=>i%2 ? params[keys[(i-1)/2]] : part).join(''));
      variant={users:0,strings:Object.freeze(strings)};
      entry.variants.set(key,variant);
    }
    this.#entries.set(asset,entry);
    entry.users++;
    variant.users++;
    this.#notify();
    let released=false;
    return {
      root:entry.root, bindings:entry.bindings, strings:variant.strings,
      release:()=>{
        if (released) return;
        released=true;
        if (--variant.users===0) entry.variants.delete(key);
        if (--entry.users===0) this.#entries.delete(asset);
        this.#notify();
      }
    };
  }
}
